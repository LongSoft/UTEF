# SPDX-License-Identifier: BSD-2-Clause
cmake_minimum_required(VERSION 3.10)
project(utef CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(UTEF_IS_MAIN ON)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release CACHE STRING "Kind of build" FORCE)
    endif()
else()
    set(UTEF_IS_MAIN OFF)
endif()

option(UTEF_HARDENED "Use the hardened mode of the standard library, here and in all that is linked with it" ON)
option(UTEF_SANITIZE "Stop at each memory error and each undefined behavior" OFF)
option(UTEF_TESTS "Build the tests" ${UTEF_IS_MAIN})

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(UTEF_SOURCES
    src/utef/fields.cpp src/utef/files.cpp src/utef/finder.cpp src/utef/forms.cpp src/utef/held.cpp src/utef/json.cpp
    src/utef/lines.cpp src/utef/names.cpp src/utef/reader.cpp src/utef/segments.cpp src/utef/sha256.cpp
    src/utef/stream.cpp src/utef/stream_changes.cpp src/utef/stream_outcome.cpp src/utef/stream_run.cpp
    src/utef/stream_tree.cpp src/utef/tree.cpp)

add_library(utef STATIC ${UTEF_SOURCES})
target_include_directories(utef PUBLIC src)

# A wrong index stops the program in every build, instead of reading something else. Each standard library knows one of
# these and ignores the others. All code of a program needs the same mode, as it shares the containers, so they are
# PUBLIC. A project that has chosen a mode of its own keeps it: if its flags or definitions name one of these, or with
# UTEF_HARDENED=OFF
set(UTEF_HARDENING
    _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE _GLIBCXX_ASSERTIONS _MSVC_STL_HARDENING=1)
get_directory_property(UTEF_OUTER_DEFINITIONS COMPILE_DEFINITIONS)
get_directory_property(UTEF_OUTER_OPTIONS COMPILE_OPTIONS)
if(UTEF_HARDENED)
    foreach(definition ${UTEF_HARDENING})
        string(REGEX REPLACE "=.*" "" name "${definition}")
        if(NOT "${CMAKE_CXX_FLAGS} ${UTEF_OUTER_DEFINITIONS} ${UTEF_OUTER_OPTIONS}" MATCHES "${name}")
            target_compile_definitions(utef PUBLIC ${definition})
        endif()
    endforeach()
endif()

if(MSVC)
    target_compile_options(utef PRIVATE /W4)
else()
    set(UTEF_WARNINGS -Wall -Wextra -Wpedantic -Wconversion)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        list(APPEND UTEF_WARNINGS -Wshadow)  # That of GCC also objects to the names in an `enum class`
    endif()
    target_compile_options(utef PRIVATE ${UTEF_WARNINGS})
endif()
if(UTEF_SANITIZE)
    set(UTEF_SANITIZERS -fsanitize=address,undefined -fno-sanitize-recover=undefined)
    target_compile_options(utef PUBLIC ${UTEF_SANITIZERS} -fno-omit-frame-pointer -g)
    target_link_libraries(utef PUBLIC ${UTEF_SANITIZERS})
endif()

add_executable(utef-check tool/utef_check.cpp)
target_link_libraries(utef-check PRIVATE utef)
target_compile_options(utef-check PRIVATE ${UTEF_WARNINGS})

set(UTEF_TEST_SOURCES
    tests/helpers.cpp tests/main.cpp tests/test_changes.cpp tests/test_forms.cpp tests/test_hardening.cpp
    tests/test_held.cpp tests/test_json.cpp tests/test_limits.cpp tests/test_new_names.cpp tests/test_outcome.cpp
    tests/test_places.cpp tests/test_run.cpp tests/test_split_items.cpp tests/test_streams.cpp tests/test_tree.cpp)

if(UTEF_TESTS)
    enable_testing()
    add_executable(utef-tests ${UTEF_TEST_SOURCES})
    target_link_libraries(utef-tests PRIVATE utef)
    target_compile_options(utef-tests PRIVATE ${UTEF_WARNINGS})
    add_test(NAME units COMMAND utef-tests)
    set(UTEF_ALL_TESTS units)

    find_program(UTEF_PYTHON NAMES python3 python py)
    if(UTEF_PYTHON)
        add_test(NAME names-fit-the-schema
                 COMMAND ${UTEF_PYTHON} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/make_names.py --check)
        add_test(NAME names-of-a-later-schema
                 COMMAND ${UTEF_PYTHON} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_make_names.py)
        list(APPEND UTEF_ALL_TESTS names-fit-the-schema names-of-a-later-schema)
        # tests/run.py starts the program in cpp/build, so it says nothing about a build elsewhere
        if(CMAKE_CURRENT_BINARY_DIR STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/build")
            add_test(NAME examples COMMAND ${UTEF_PYTHON} -I ${CMAKE_CURRENT_SOURCE_DIR}/../tests/run.py cpp)
            list(APPEND UTEF_ALL_TESTS examples)
        endif()
    else()
        message(WARNING "No Python, so no test compares the names with the schema")
    endif()

    # GCC's sanitizer gets far too slow if it also looks for the use of a variable whose function has returned
    if(UTEF_SANITIZE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set_tests_properties(${UTEF_ALL_TESTS} PROPERTIES
                             ENVIRONMENT "ASAN_OPTIONS=detect_stack_use_after_return=0")
    endif()
endif()

# The static analyzer of clang over all files. A finding is an error
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
    set(UTEF_ANALYSES)
    foreach(source ${UTEF_SOURCES} tool/utef_check.cpp ${UTEF_TEST_SOURCES} fuzz/fuzz_reader.cpp)
        string(REPLACE "/" "-" name "analyzed-${source}")
        add_custom_command(OUTPUT ${name}
            COMMAND ${CMAKE_CXX_COMPILER} -std=c++11 --analyze -Xanalyzer -analyzer-output=text
                    -Xanalyzer -analyzer-werror ${UTEF_WARNINGS} -I${CMAKE_CURRENT_SOURCE_DIR}/src
                    ${CMAKE_CURRENT_SOURCE_DIR}/${source}
            COMMAND ${CMAKE_COMMAND} -E touch ${name}
            DEPENDS ${source} COMMENT "Analyzing ${source}")
        list(APPEND UTEF_ANALYSES ${name})
    endforeach()
    add_custom_target(analyze DEPENDS ${UTEF_ANALYSES})
endif()

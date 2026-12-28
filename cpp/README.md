# UTEF reader in C++11

A library that reads UTEF, version 1, and the command `utef-check` that `../tests/README.md` describes. It needs a
compiler for C++11 with its standard library, and nothing else. Nothing throws across its interface, and it needs no
RTTI.

## Build

    cmake -S . -B build
    cmake --build build --config Release
    cd build && ctest -C Release

Without CMake, one command makes the program:

    c++ -std=c++11 -O2 -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE -D_GLIBCXX_ASSERTIONS \
        -D_MSVC_STL_HARDENING=1 -Isrc src/utef/*.cpp tool/utef_check.cpp -o utef-check

The three definitions turn on the hardened mode of the standard library, so that an index out of bounds, should there
be a fault in the code, stops the program instead of reading or writing somewhere else. Each standard library knows one
of them and ignores the others. All code of a program has to be built with the same mode. In C++11 the library of GCC
leaves out one check, that of an index into a constant `std::array`. The reader has such arrays only for tables of its
own, and takes no index into them from its input.

## Use in a program

    #include "utef/files.h"
    #include "utef/reader.h"

    #include <cstdio>

    int main(int count, char** names) {
        utef::File file;
        if (count != 2 || !file.open(names[1])) {
            return 2;
        }
        const utef::Held held;  // Nothing besides the stream
        utef::Reader reader(file, held);
        utef::Result result;
        utef::Reader::Status status;
        while ((status = reader.next(result)) == utef::Reader::Status::Stream) {
            std::printf("%s\n", result.is_accepted ? "accepted" : result.reason.c_str());
        }
        return status == utef::Reader::Status::Failed ? 2 : 0;
    }

- `add_subdirectory(cpp)` and `target_link_libraries(program utef)` are enough in a project with CMake. It gets the
  hardened mode along. If its own flags or definitions already choose a mode before that, they stay, and
  `UTEF_HARDENED=OFF` sets none.
- `utef::Held` has what the reader needs for more than the shape of a stream: the image, a `Finder` for a tree of it
  (`read_tree`), the list that an outcome answers (`read_list`) and the name of the data file.
- `utef::Result` has the tree, or the items that each line ends at. For everything else, a `utef::Listener` is given
  each line as `json::Document`. Whether the stream is accepted is only known at its end, so do nothing for good before.
- The reader never opens a payload file and never applies a change.

## Decisions

- Items refer to each other by indexes into one list. Nothing but the JSON parser calls itself, at most 64 deep.
- Containers that an input fills are sorted or ordered by comparison. No input can make a hash table slow.
- The bytes of an input are read through `View` and `ByteReader`, which check each index. A wrong one stops the program,
  and no input may come to that.
- Names of files that aren't in NFC, or have invisible characters, are accepted. The standard library has no tables for
  that, and the text only asks writers for it.
- `names.h` and `names.cpp` come from `../schema/utef.schema.json`. After a change there, run
  `python3 -I scripts/make_names.py`. A test fails if they don't fit.

## Checks

    cmake -S . -B build/sanitized -DUTEF_SANITIZE=ON   # stops at each memory error and undefined behavior
    cmake --build build --target analyze               # the static analyzer of clang, over all files

`fuzz/fuzz_reader.cpp` is for libFuzzer, and not a part of the normal build. In the folder above this one:

    clang++ -std=c++11 -g -O2 -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE -D_GLIBCXX_ASSERTIONS \
        -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -Icpp/src cpp/src/utef/*.cpp \
        cpp/fuzz/fuzz_reader.cpp -o cpp/build/fuzz-reader
    mkdir -p cpp/build/corpus
    cpp/build/fuzz-reader -max_total_time=20 -max_len=20000 cpp/build/corpus examples examples/refused

// SPDX-License-Identifier: BSD-2-Clause
// Shows that a wrong index really stops the program, in the containers of the standard library and in View
#include "helpers.h"

#include "utef/byte_reader.h"

#include <array>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace utef;

namespace {

std::size_t hidden(std::size_t value) {  // From the compiler, which would warn or leave the access out
    volatile std::size_t kept = value;
    return kept;
}

void index_vector() {
    std::vector<int> some;
    some.reserve(8);  // So the memory is there, and only the check of the index can object
    some.push_back(1);
    volatile int got = some[hidden(1)];
    static_cast<void>(got);
}
void index_deque() {
    const std::deque<int> some(3, 1);
    volatile int got = some[hidden(3)];
    static_cast<void>(got);
}
void index_string() {
    const std::string some = "abc";
    volatile char got = some[hidden(4)];
    static_cast<void>(got);
}
void index_array() {
    std::array<int, 4> some = {{1, 2, 3, 4}};
    volatile int got = some[hidden(4)];
    static_cast<void>(got);
}
void index_constant_array() {
    const std::array<int, 4> some = {{1, 2, 3, 4}};
    volatile int got = some[hidden(4)];
    static_cast<void>(got);
}
void index_view() {
    const std::string some = "abc";
    volatile char got = view_of(some)[hidden(3)];
    static_cast<void>(got);
}
void part_of_view() {
    const std::string some = "abc";
    volatile std::size_t got = view_of(some).part(hidden(2), hidden(2)).size();
    static_cast<void>(got);
}
void part_that_wraps_around() {
    const std::string some = "abc";
    volatile std::size_t got = view_of(some).part(hidden(1), hidden(static_cast<std::size_t>(-1))).size();
    static_cast<void>(got);
}
void take_behind_the_end() {
    const std::string some = "a";
    ByteReader bytes(view_of(some));
    bytes.take();
    volatile unsigned char got = bytes.take();
    static_cast<void>(got);
}
void ask_a_missing_value() {
    volatile bool got = json::Value().number() != 0;
    static_cast<void>(got);
}
void do_nothing_wrong() {
    const std::vector<int> some(3, 1);
    volatile int got = some[hidden(2)];
    static_cast<void>(got);
}

#ifndef _WIN32
// Whether a process of its own is ended by a signal, which is neither a normal end nor that of a sanitizer
bool is_stopped(void (*run)()) {
    std::fflush(stdout);
    const pid_t child = fork();
    if (!child) {
        // A sanitizer would report the signal at length, so it gets what the system does with it
        std::signal(SIGTRAP, SIG_DFL);
        std::signal(SIGILL, SIG_DFL);
        std::signal(SIGABRT, SIG_DFL);
        run();
        _exit(0);
    }
    int status = 0;
    return child > 0 && waitpid(child, &status, 0) == child && WIFSIGNALED(status)
        && (WTERMSIG(status) == SIGTRAP || WTERMSIG(status) == SIGILL || WTERMSIG(status) == SIGABRT);
}
#endif

}  // namespace

void test_hardening() {
    // The library in use, and its mode
#if defined(_LIBCPP_VERSION)
    CHECK(_LIBCPP_HARDENING_MODE == _LIBCPP_HARDENING_MODE_EXTENSIVE);
#elif defined(__GLIBCXX__)
#ifdef _GLIBCXX_ASSERTIONS
    CHECK(true);
#else
    check(false, "_GLIBCXX_ASSERTIONS is not defined", __FILE__, __LINE__);
#endif
#elif defined(_MSVC_STL_VERSION)
#if defined(_MSVC_STL_HARDENING) && _MSVC_STL_HARDENING
    CHECK(true);
#else
    check(false, "_MSVC_STL_HARDENING is not 1", __FILE__, __LINE__);
#endif
#endif

#ifndef _WIN32
    CHECK(!is_stopped(do_nothing_wrong));
    CHECK(is_stopped(index_vector));
    CHECK(is_stopped(index_deque));
    CHECK(is_stopped(index_string));
    CHECK(is_stopped(index_array));
    // In C++11 the library of GCC doesn't check the index into a constant array
#if !defined(__GLIBCXX__) || __cplusplus >= 201402L
    CHECK(is_stopped(index_constant_array));
#else
    static_cast<void>(index_constant_array);
#endif
    CHECK(is_stopped(index_view));
    CHECK(is_stopped(part_of_view));
    CHECK(is_stopped(part_that_wraps_around));
    CHECK(is_stopped(take_behind_the_end));
    CHECK(is_stopped(ask_a_missing_value));
#endif
}

// SPDX-License-Identifier: BSD-2-Clause
// What all tests use: checks that are counted, and streams made of short pieces
#ifndef UTEF_TESTS_HELPERS_H
#define UTEF_TESTS_HELPERS_H

#include "utef/reader.h"

#include <string>
#include <vector>

// Counts a check, and says where it is if it fails
#define CHECK(condition) check((condition), #condition, __FILE__, __LINE__)
// Checks that a stream is accepted, or that it is refused for the reason that the test is about
#define ACCEPTS(text) check(reason_for(text).empty(), reason_for(text), __FILE__, __LINE__)
#define REFUSES(text, reason) check_reason(reason_for(text), reason, __FILE__, __LINE__)
#define ACCEPTS_WITH(held, text) check(reason_for(text, held).empty(), reason_for(text, held), __FILE__, __LINE__)
#define REFUSES_WITH(held, text, reason) check_reason(reason_for(text, held), reason, __FILE__, __LINE__)

void check(bool is_right, const std::string& what, const char* file, int line);
void check_reason(const std::string& reason, const std::string& wanted, const char* file, int line);
unsigned count_of_checks();
unsigned count_of_failures();

// What a reader says about an input
struct Said {
    std::vector<utef::Result> streams;
    bool has_behind = false;
};
Said read(const std::string& text, const utef::Held& held = utef::Held());
// Why the only stream in a text is refused, or nothing if it is accepted
std::string reason_for(const std::string& text, const utef::Held& held = utef::Held());
// Reads a tree that has to be right, and holds it together with its image
utef::Held hold(const std::string& tree);
// `line: paths` for each entry of `found` in the only stream, joined by `; `
std::string found_in(const std::string& text, const utef::Held& held);

// Pieces of streams. The image has 1000 bytes, and a hash that nobody checks without a data file
const char* const ZEROS = "0000000000000000000000000000000000000000000000000000000000000000";
std::string repeated(const std::string& piece, std::size_t times);
std::string replaced(std::string text, const std::string& from, const std::string& to);
std::string image(std::uint64_t size = 1000);
std::string start(const std::string& content, const std::string& more = "," + image());
std::string message(const std::string& more);
extern const std::string DONE;  // The `end` of a report

struct At {
    std::uint64_t at, size;
    At(std::uint64_t begin, std::uint64_t bytes) : at(begin), size(bytes) {}
};
std::string ranges(const std::vector<At>& all);
std::string pointing(const std::vector<At>& place, const std::string& type, const std::string& more = "");
// An item with the place that belongs to it. `kind` is its type, with more fields if it needs some
std::string item(const std::string& path, const std::string& kind, std::uint64_t at, std::uint64_t header,
                 std::uint64_t body, const std::vector<At>& place, const std::string& more = "");
std::string root(std::uint64_t size = 1000);
std::string tree(const std::string& items, std::uint64_t size = 1000);

void test_changes();
void test_forms();
void test_hardening();
void test_held();
void test_json();
void test_limits();
void test_new_names();
void test_outcome();
void test_places();
void test_run();
void test_split_items();
void test_streams();
void test_tree();

#endif

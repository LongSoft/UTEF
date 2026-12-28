// SPDX-License-Identifier: BSD-2-Clause
// A parser for one line of JSON with the token rules of UTEF: whole numbers from 0 to 2^53 - 1, no field twice in an
// object, valid UTF-8 without half characters, space and tab as the only white space, and nothing deeper than 64.
#ifndef UTEF_JSON_H
#define UTEF_JSON_H

#include "view.h"

#include <cstdint>
#include <string>
#include <vector>

namespace utef {
namespace json {

enum class Type : unsigned char { Null, False, True, Number, String, Array, Object };

class Document;
struct Node;

// A value in a document. It holds until the document parses its next line. Asking one that doesn't exist for anything
// but exists() and is() stops the program, like a wrong index
class Value {
public:
    Value() noexcept {}

    bool exists() const noexcept { return document_ != nullptr; }
    Type type() const noexcept;
    bool is(Type wanted) const noexcept { return exists() && type() == wanted; }
    // The value of a number, or how many values an array or an object has
    std::uint64_t number() const noexcept;
    // The characters of a string, with its escapes resolved
    View<char> text() const noexcept;
    // The name that this value has in its object
    View<char> key() const noexcept;

    // The first value in an array or an object, and the one behind this one. They don't exist if there is none
    Value first() const noexcept;
    Value next() const noexcept;
    // The value of a field of an object
    Value find(View<char> key) const noexcept;

    // The place in the document, with which Document::at() finds it again
    std::uint32_t place() const noexcept { return place_; }

private:
    friend class Document;
    Value(const Document* document, std::uint32_t place) noexcept : document_(document), place_(place) {}
    const Node& node() const noexcept;

    const Document* document_ = nullptr;
    std::uint32_t place_ = 0;
};

// The values refer to each other and to their texts by places, as both containers grow while they are filled. The first
// value in an array or an object is the node behind it
struct Node {
    std::uint64_t number = 0;
    std::uint32_t key_at = 0, key_size = 0;
    std::uint32_t text_at = 0, text_size = 0;
    std::uint32_t next = 0;  // 0 for the last one, as the root is behind nothing
    Type type = Type::Null;
};

class Document {
public:
    Document() noexcept {}

    // Reads a line without its line feed. Says in `why` what is wrong with it otherwise
    bool parse(View<char> line, std::string& why);

    // The object that the line is. Only after parse() was successful. A temporary document would be gone too early
    Value root() const& noexcept { return Value(this, 0); }
    Value root() const&& = delete;
    Value at(std::uint32_t place) const& noexcept { return Value(this, place); }
    Value at(std::uint32_t place) const&& = delete;

private:
    friend class Value;
    friend class Parser;

    std::vector<Node> nodes_;
    std::string texts_;  // All strings, one behind the other
};

}  // namespace json
}  // namespace utef

#endif

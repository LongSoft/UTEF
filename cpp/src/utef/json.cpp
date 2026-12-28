// SPDX-License-Identifier: BSD-2-Clause
#include "json.h"

#include "byte_reader.h"
#include "forms.h"
#include "bounds.h"

#include <algorithm>
#include <array>

namespace utef {
namespace json {

const Node& Value::node() const noexcept {
    if (!document_) {
        stop();
    }
    return document_->nodes_[place_];
}

Type Value::type() const noexcept { return node().type; }

std::uint64_t Value::number() const noexcept { return node().number; }

View<char> Value::text() const noexcept {
    const Node& self = node();
    return view_of(document_->texts_).part(self.text_at, self.text_size);
}

View<char> Value::key() const noexcept {
    const Node& self = node();
    return view_of(document_->texts_).part(self.key_at, self.key_size);
}

Value Value::first() const noexcept {
    const Node& self = node();
    const bool has_values = (self.type == Type::Array || self.type == Type::Object) && self.number;
    return has_values ? Value(document_, place_ + 1) : Value();
}

Value Value::next() const noexcept {
    const std::uint32_t next = node().next;
    return next ? Value(document_, next) : Value();
}

Value Value::find(View<char> key) const noexcept {
    for (Value value = first(); value.exists(); value = value.next()) {
        if (value.key() == key) {
            return value;
        }
    }
    return Value();
}

// Goes down one call for each level, and MAX_DEPTH bounds the levels
class Parser {
public:
    Parser(View<char> line, Document& document, std::string& why)
        : bytes_(line), nodes_(document.nodes_), texts_(document.texts_), why_(why) {}

    bool line() {
        nodes_.clear();
        texts_.clear();
        if (bytes_.at_end() || bytes_.peek() != '{') {
            return fail("a line has to be an object");
        }
        return value(0, 0, 1) && (bytes_.at_end() || fail("something is behind the object"));
    }

private:
    struct Place {
        std::uint32_t at = 0, size = 0;
    };

    bool fail(const char* why) {
        why_ = why;
        return false;
    }
    std::uint32_t end_of_texts() const noexcept { return static_cast<std::uint32_t>(texts_.size()); }

    void skip_blanks() noexcept {
        while (bytes_.take_if(' ') || bytes_.take_if('\t')) {
        }
    }

    // Adds a node for what comes next. The depth is the one that an array or an object has here
    bool value(std::uint32_t key_at, std::uint32_t key_size, unsigned depth) {
        const std::size_t self = nodes_.size();
        nodes_.push_back(Node());
        nodes_[self].key_at = key_at;
        nodes_[self].key_size = key_size;
        const unsigned char first = bytes_.at_end() ? 0 : bytes_.peek();
        if (first == '{' || first == '[') {
            if (depth > MAX_DEPTH) {
                return fail("it is nested deeper than 64 levels");
            }
            nodes_[self].type = first == '{' ? Type::Object : Type::Array;
            return values(self, depth);
        }
        if (first == '"') {
            Place text;
            if (!string(text)) {
                return false;
            }
            nodes_[self].type = Type::String;
            nodes_[self].text_at = text.at;
            nodes_[self].text_size = text.size;
            return true;
        }
        return word(self);
    }

    // The values of an array or an object
    bool values(std::size_t self, unsigned depth) {
        const bool is_object = nodes_[self].type == Type::Object;
        const char last = is_object ? '}' : ']';
        bytes_.take();
        skip_blanks();
        if (bytes_.take_if(last)) {
            return true;
        }
        for (std::size_t before = 0;;) {
            Place key;
            if (is_object) {
                if (bytes_.at_end() || bytes_.peek() != '"') {
                    return fail("a field has to begin with its name in double quotes");
                }
                if (!string(key)) {
                    return false;
                }
                skip_blanks();
                if (!bytes_.take_if(':')) {
                    return fail("a colon is missing behind the name of a field");
                }
                skip_blanks();
            }
            const std::size_t node = nodes_.size();
            if (!value(key.at, key.size, depth + 1)) {
                return false;
            }
            if (before) {
                nodes_[before].next = static_cast<std::uint32_t>(node);
            }
            before = node;
            ++nodes_[self].number;
            skip_blanks();
            if (bytes_.take_if(last)) {
                return !is_object || has_no_field_twice(self);
            }
            if (!bytes_.take_if(',')) {
                return fail("a comma or the end of an object or a list is missing");
            }
            skip_blanks();
        }
    }

    View<char> key_of(std::uint32_t node) const noexcept {
        return view_of(texts_).part(nodes_[node].key_at, nodes_[node].key_size);
    }

    bool has_no_field_twice(std::size_t object) {
        // Sorted, as an object can have very many fields
        keys_.clear();
        for (std::uint32_t node = static_cast<std::uint32_t>(object) + 1; node; node = nodes_[node].next) {
            keys_.push_back(node);
        }
        std::sort(keys_.begin(), keys_.end(), [this](std::uint32_t one, std::uint32_t other) {
            return compare(key_of(one), key_of(other)) < 0;
        });
        for (std::size_t i = 1; i < keys_.size(); ++i) {
            if (key_of(keys_[i - 1]) == key_of(keys_[i])) {
                why_ = "the field \"" + shown(key_of(keys_[i])) + "\" is there twice";
                return false;
            }
        }
        return true;
    }

    // A number or one of the three constants
    bool word(std::size_t self) {
        const std::size_t begin = bytes_.position();
        while (!bytes_.at_end() && is_part_of_word(bytes_.peek())) {
            bytes_.take();
        }
        const View<char> found = bytes_.since(begin);
        if (found == literal("true") || found == literal("false") || found == literal("null")) {
            nodes_[self].type = found[0] == 't' ? Type::True : found[0] == 'f' ? Type::False : Type::Null;
            return true;
        }
        if (parse_decimal(found, nodes_[self].number)) {
            nodes_[self].type = Type::Number;
            return true;
        }
        if (found.empty()) {
            return fail("a value is missing");
        }
        const bool is_number = found[0] == '-' || (found[0] >= '0' && found[0] <= '9');
        why_ = (is_number ? "the number " : "the word ") + shown(found) + " is not allowed";
        return false;
    }

    static bool is_part_of_word(unsigned char c) noexcept {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '+'
            || c == '.' || c == '_';
    }

    // Adds a string to the texts
    bool string(Place& place) {
        place.at = end_of_texts();
        bytes_.take();
        while (!bytes_.at_end()) {
            const unsigned char c = bytes_.peek();
            if (c == '"') {
                bytes_.take();
                place.size = end_of_texts() - place.at;
                return true;
            }
            if (c < 0x20) {
                return fail("a string has a control character that is not escaped");
            }
            if (c == '\\') {
                if (!escape()) {
                    return false;
                }
            } else if (c < 0x80) {
                texts_ += static_cast<char>(bytes_.take());
            } else {
                const std::size_t size = size_of_character(bytes_.rest(), 0);
                if (!size) {
                    return fail("a string is not valid UTF-8");
                }
                append(texts_, bytes_.take(size));
            }
        }
        return fail("the end of a string is missing");
    }

    bool escape() {
        static constexpr View<char> NAMES = literal("\"\\/bfnrt");
        static constexpr View<char> VALUES = literal("\"\\/\b\f\n\r\t");
        bytes_.take();
        if (bytes_.at_end()) {
            return fail("the end of a string is missing");
        }
        const char name = static_cast<char>(bytes_.take());
        const std::size_t found = utef::find(NAMES, name);
        if (found < NAMES.size()) {
            texts_ += VALUES[found];
            return true;
        }
        std::uint32_t unit = 0;
        if (name != 'u' || !four_digits(unit)) {
            return fail("a string has an escape that JSON doesn't know");
        }
        if (unit >= 0xd800 && unit <= 0xdfff) {
            std::uint32_t low = 0;
            if (unit > 0xdbff || !bytes_.take_if('\\') || !bytes_.take_if('u') || !four_digits(low) || low < 0xdc00
                || low > 0xdfff) {
                return fail("a string has the escape of half a character");
            }
            unit = 0x10000 + ((unit - 0xd800) << 10) + (low - 0xdc00);
        }
        add_character(unit);
        return true;
    }

    bool four_digits(std::uint32_t& unit) noexcept {
        std::uint32_t made = 0;
        for (int count = 0; count < 4; ++count) {
            if (bytes_.at_end()) {
                return false;
            }
            const std::uint32_t c = bytes_.take();
            const std::uint32_t digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 16;
            if (digit > 15) {
                return false;
            }
            made = made << 4 | digit;
        }
        unit = made;
        return true;
    }

    void add_character(std::uint32_t point) {
        if (point < 0x80) {
            texts_ += static_cast<char>(point);
            return;
        }
        const unsigned more = point < 0x800 ? 1 : point < 0x10000 ? 2 : 3;  // Bytes behind the first one
        const std::uint32_t mark = more == 1 ? 0xc0 : more == 2 ? 0xe0 : 0xf0;
        texts_ += static_cast<char>(mark | point >> 6 * more);
        for (unsigned left = more; left; --left) {
            texts_ += static_cast<char>(0x80 | (point >> 6 * (left - 1) & 0x3f));
        }
    }

    ByteReader bytes_;
    std::vector<Node>& nodes_;
    std::string& texts_;
    std::string& why_;
    std::vector<std::uint32_t> keys_;
};

bool Document::parse(View<char> line, std::string& why) {
    if (line.size() > MAX_LINE_SIZE) {  // So that all places fit into 32 bits
        why = "it is longer than 1048576 bytes";
        return false;
    }
    return Parser(line, *this, why).line();
}

}  // namespace json
}  // namespace utef

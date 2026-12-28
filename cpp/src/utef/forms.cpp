// SPDX-License-Identifier: BSD-2-Clause
#include "forms.h"

#include "byte_reader.h"
#include "bounds.h"

namespace utef {
namespace {

bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool is_lower(char c) noexcept { return c >= 'a' && c <= 'z'; }
bool is_upper(char c) noexcept { return c >= 'A' && c <= 'Z'; }

// The value of a hex digit, or 16. Letters begin with `first_letter`, either `a` or `A`
unsigned value_of_digit(char c, char first_letter) noexcept {
    if (is_digit(c)) {
        return static_cast<unsigned>(c - '0');
    }
    return c >= first_letter && c <= first_letter + 5 ? static_cast<unsigned>(c - first_letter) + 10 : 16;
}

// Words of small letters and digits, joined by a single `-`
bool is_joined_words(View<char> text, bool with_capitals) noexcept {
    bool is_in_word = false;
    for (const char c : text) {
        if (is_digit(c) || is_lower(c) || (with_capitals && is_upper(c))) {
            is_in_word = true;
        } else if (c == '-' && is_in_word) {
            is_in_word = false;
        } else {
            return false;
        }
    }
    return is_in_word;
}

bool is_same_without_case(View<char> text, View<char> capitals) noexcept {
    if (text.size() != capitals.size()) {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = is_lower(text[i]) ? static_cast<char>(text[i] - 'a' + 'A') : text[i];
        if (c != capitals[i]) {
            return false;
        }
    }
    return true;
}

// The names that Windows keeps for devices, with any extension
bool is_device(View<char> part) noexcept {
    std::size_t size = find(part, '.');
    while (size && (part[size - 1] == ' ' || part[size - 1] == '.')) {
        --size;
    }
    const View<char> stem = part.part(0, size);
    static constexpr View<char> NAMES[] = {
        literal("NUL"), literal("CON"), literal("PRN"), literal("AUX"), literal("CONIN$"), literal("CONOUT$"),
        literal("CLOCK$")
    };
    for (const View<char> name : NAMES) {
        if (is_same_without_case(stem, name)) {
            return true;
        }
    }
    if (stem.size() < 4 || !(is_same_without_case(stem.part(0, 3), literal("COM"))
                             || is_same_without_case(stem.part(0, 3), literal("LPT")))) {
        return false;
    }
    const View<char> number = stem.from(3);
    return (number.size() == 1 && number[0] >= '1' && number[0] <= '9') || number == literal("\xc2\xb9")
        || number == literal("\xc2\xb2") || number == literal("\xc2\xb3");
}

bool is_dots_and_spaces(View<char> part) noexcept {
    for (const char c : part) {
        if (c != '.' && c != ' ') {
            return false;
        }
    }
    return true;
}

}  // namespace

std::size_t size_of_character(View<char> text, std::size_t at) noexcept {
    ByteReader bytes(text.from(at));
    if (bytes.at_end()) {
        return 0;
    }
    const unsigned first = bytes.take();
    if (first < 0x80) {
        return 1;
    }
    const std::size_t size = first >= 0xc2 && first <= 0xdf ? 2 : (first & 0xf0) == 0xe0 ? 3
        : first >= 0xf0 && first <= 0xf4 ? 4 : 0;
    if (!size || bytes.left() < size - 1) {
        return 0;
    }
    // The second byte is bounded further, so that there is one way only to write a character, none is half of one, and
    // none is above U+10FFFF
    const unsigned second = bytes.take();
    const unsigned lowest = first == 0xe0 ? 0xa0 : first == 0xf0 ? 0x90 : 0x80;
    const unsigned highest = first == 0xed ? 0x9f : first == 0xf4 ? 0x8f : 0xbf;
    if (second < lowest || second > highest) {
        return 0;
    }
    for (std::size_t i = 2; i < size; ++i) {
        if ((bytes.take() & 0xc0u) != 0x80) {
            return 0;
        }
    }
    return size;
}

std::size_t count_code_points(View<char> text) noexcept {
    std::size_t count = 0;
    for (const char c : text) {
        count += (static_cast<unsigned char>(c) & 0xc0u) != 0x80;
    }
    return count;
}

bool parse_decimal(View<char> text, std::uint64_t& number) noexcept {
    if (text.empty() || (text[0] == '0' && text.size() > 1)) {
        return false;
    }
    std::uint64_t made = 0;
    for (const char c : text) {
        if (!is_digit(c)) {
            return false;
        }
        made = made * 10 + static_cast<std::uint64_t>(c - '0');
        if (made > MAX_NUMBER) {
            return false;
        }
    }
    number = made;
    return true;
}

bool parse_address(View<char> text, std::uint64_t& number) noexcept {
    if (text.size() < 3 || text.size() > 18 || text[0] != '0' || text[1] != 'x'
        || (text[2] == '0' && text.size() > 3)) {
        return false;
    }
    std::uint64_t made = 0;
    for (const char c : text.from(2)) {
        const unsigned digit = value_of_digit(c, 'a');
        if (digit > 15) {
            return false;
        }
        made = made << 4 | digit;
    }
    number = made;
    return true;
}

bool parse_guid(View<char> text, Guid& guid) noexcept {
    if (text.size() != 36) {
        return false;
    }
    Guid made = {{}};
    std::size_t digits = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (text[i] != '-') {
                return false;
            }
            continue;
        }
        const unsigned digit = value_of_digit(text[i], 'A');
        if (digit > 15) {
            return false;
        }
        made[digits / 2] = static_cast<unsigned char>(made[digits / 2] * 16u + digit);
        ++digits;
    }
    guid = made;
    return true;
}

bool parse_sha256(View<char> text, Hash& hash) noexcept {
    if (text.size() != 64) {
        return false;
    }
    Hash made = {{}};
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned digit = value_of_digit(text[i], 'a');
        if (digit > 15) {
            return false;
        }
        made[i / 2] = static_cast<unsigned char>(made[i / 2] * 16u + digit);
    }
    hash = made;
    return true;
}

bool parse_path(View<char> text, std::vector<std::uint64_t>& rows) {
    rows.clear();
    for (std::size_t at = 0;;) {
        const View<char> rest = text.from(at);
        const std::size_t size = find(rest, '.');
        std::uint64_t row = 0;
        if (rows.size() == MAX_ROWS || !parse_decimal(rest.part(0, size), row)) {
            return false;
        }
        rows.push_back(row);
        if (size == rest.size()) {
            return true;
        }
        at += size + 1;
    }
}

bool parse_which(View<char> text, Which& which) noexcept {
    Which made;
    made.is_given = true;
    if (text == literal("all")) {
        made.is_all = true;
    } else {
        const std::size_t slash = find(text, '/');
        if (slash == text.size() || !parse_decimal(text.part(0, slash), made.number)
            || !parse_decimal(text.from(slash + 1), made.count) || !made.number || made.number > made.count) {
            return false;
        }
    }
    which = made;
    return true;
}

bool is_text(View<char> text) noexcept { return !text.empty() && count_code_points(text) <= MAX_TEXT; }

bool is_fixed_name(View<char> text) noexcept { return is_joined_words(text, false); }

bool is_message_code(View<char> text) noexcept { return is_joined_words(text, true); }

bool is_hex(View<char> text, bool with_dots) noexcept {
    for (const char c : text) {
        if (value_of_digit(c, 'a') > 15 && !(with_dots && c == '.')) {
            return false;
        }
    }
    return text.size() % 2 == 0;
}

View<char> fault_of_file_name(View<char> name) noexcept {
    if (name.empty() || name.size() > MAX_FILE_NAME) {
        return literal("is empty or longer than 4096 bytes");
    }
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char byte = static_cast<unsigned char>(name[i]);
        // U+0080 to U+009F begin with C2h, and their second byte is that of the code point
        const bool is_c1 = byte == 0xc2 && i + 1 < name.size() && static_cast<unsigned char>(name[i + 1]) < 0xa0;
        if (byte < 0x20 || byte == 0x7f || is_c1) {
            return literal("has a control character");
        }
        if (byte == '\\' || byte == ':') {
            return literal("has a backslash or a colon");
        }
    }
    for (std::size_t at = 0;;) {
        const View<char> rest = name.from(at);
        const View<char> part = rest.part(0, find(rest, '/'));
        if (is_dots_and_spaces(part)) {  // Also an empty one, as at the beginning of an absolute path
            return literal("has a part without a name");
        }
        if (part[part.size() - 1] == ' ' || part[part.size() - 1] == '.') {
            return literal("has a part that ends in a space or a period");
        }
        if (part.size() > MAX_FILE_NAME_PART) {
            return literal("has a part longer than 255 bytes");
        }
        if (is_device(part)) {
            return literal("has the name of a device");
        }
        if (part.size() == rest.size()) {
            return View<char>();
        }
        at += part.size() + 1;
    }
}

std::size_t find_name(NameList names, View<char> name) noexcept {
    std::size_t first = 0, behind = names.size();
    while (first < behind) {
        const std::size_t middle = first + (behind - first) / 2;
        const int order = compare(name, names[middle]);
        if (!order) {
            return middle;
        }
        if (order < 0) {
            behind = middle;
        } else {
            first = middle + 1;
        }
    }
    return NO_NAME;
}

Type type_of(View<char> name) noexcept {
    const std::size_t found = find_name(names_of(List::Type), name);
    return found == NO_NAME ? UNKNOWN_TYPE : static_cast<Type>(found);
}

std::string shown(View<char> text) {
    const std::size_t MOST = 40;
    std::string made;
    for (const char c : text.part(0, text.size() < MOST ? text.size() : MOST)) {
        made += c >= ' ' && c <= '~' ? c : '?';
    }
    return text.size() > MOST ? made + "..." : made;
}

}  // namespace utef

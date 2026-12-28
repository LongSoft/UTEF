// SPDX-License-Identifier: BSD-2-Clause
// The forms that a string can have, as the text lists them under "Values"
#ifndef UTEF_FORMS_H
#define UTEF_FORMS_H

#include "names.h"
#include "sha256.h"
#include "view.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace utef {

typedef std::array<unsigned char, 16> Guid;

// The size of the character that begins at `at`, or 0 if no valid UTF-8 is there
std::size_t size_of_character(View<char> text, std::size_t at) noexcept;
// How many code points valid UTF-8 has
std::size_t count_code_points(View<char> text) noexcept;

// A number without zeros in front of it, up to MAX_NUMBER
bool parse_decimal(View<char> text, std::uint64_t& number) noexcept;
// `0x` and up to 16 lower-case digits, without zeros in front of them
bool parse_address(View<char> text, std::uint64_t& number) noexcept;
// In capitals. The bytes are in the order of the digits
bool parse_guid(View<char> text, Guid& guid) noexcept;
bool parse_sha256(View<char> text, Hash& hash) noexcept;
// The rows from the root on. They are only as many as fit the limit
bool parse_path(View<char> text, std::vector<std::uint64_t>& rows);

// Which of several items a change means
struct Which {
    bool is_given = false;
    bool is_all = false;
    std::uint64_t number = 0;  // From 1 on, if it is one of several
    std::uint64_t count = 0;
};
bool parse_which(View<char> text, Which& which) noexcept;

bool is_text(View<char> text) noexcept;
bool is_fixed_name(View<char> text) noexcept;
bool is_message_code(View<char> text) noexcept;
// Lower-case digits, two for each byte. With `with_dots` a dot can stand for a digit
bool is_hex(View<char> text, bool with_dots) noexcept;

// What is wrong with the name of a payload file, or nothing. Names that are not in NFC and those with format
// characters are taken as they are, as the standard library has no tables of Unicode
View<char> fault_of_file_name(View<char> name) noexcept;

const std::size_t NO_NAME = static_cast<std::size_t>(-1);
// The place of a name in a list, or NO_NAME
std::size_t find_name(NameList names, View<char> name) noexcept;
// The type with this name, or UNKNOWN_TYPE
Type type_of(View<char> name) noexcept;

// A piece of a stream for a message to people: short, and without anything that a terminal could act on
std::string shown(View<char> text);

}  // namespace utef

#endif

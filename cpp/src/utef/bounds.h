// SPDX-License-Identifier: BSD-2-Clause
// What a reader takes at most, as the text says under "Limits"
#ifndef UTEF_BOUNDS_H
#define UTEF_BOUNDS_H

#include <cstddef>
#include <cstdint>

namespace utef {

const std::uint64_t MAX_NUMBER = 9007199254740991;         // 2^53 - 1, the largest number anywhere
const std::uint64_t MAX_FILE_SIZE = 4294967296;            // Of an image, a data file, a payload and all `inner`
const std::size_t MAX_LINE_SIZE = 1048576;                 // In bytes, without the line feed
const std::uint64_t MAX_STREAM_LINES = 1000000;
const std::uint64_t MAX_STREAM_SIZE = 268435456;           // In bytes, with the line feeds
const unsigned MAX_DEPTH = 64;                             // Of objects and arrays, with the line itself as the first
const std::size_t MAX_RANGES = 32;                         // Of a place
const std::size_t MAX_ROWS = 128;                          // Of a path
const std::size_t MAX_TEXT = 65536;                        // In code points
const std::size_t MAX_PATCHES = 64;                        // Of a change
const std::uint64_t MAX_PATCHES_IN_STREAM = 4096;
const std::size_t MAX_FIND_SIZE = 4096;                    // In bytes, each with two characters
const std::uint64_t MAX_FIND_SIZE_IN_STREAM = 1048576;
const std::size_t MAX_FILE_NAME = 4096;                    // In bytes of UTF-8, as the next one
const std::size_t MAX_FILE_NAME_PART = 255;

}  // namespace utef

#endif

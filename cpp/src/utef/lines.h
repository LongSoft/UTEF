// SPDX-License-Identifier: BSD-2-Clause
// Cuts an input into lines, and checks their framing by bytes alone, before anything is parsed
#ifndef UTEF_LINES_H
#define UTEF_LINES_H

#include "sha256.h"
#include "view.h"

#include <cstdint>
#include <string>
#include <vector>

namespace utef {

// Where bytes come from: a file, a pipe, or memory
class Input {
public:
    enum class Got { Bytes, End, Failed };

    virtual ~Input() {}
    // Puts up to `most` bytes at the beginning of `bytes`, which has at least that size, and says how many it has got.
    // It waits for at least one, unless the input ends or fails
    virtual Got read(std::vector<char>& bytes, std::size_t most, std::size_t& got) = 0;
};

// Bytes in memory, which have to stay there as long as this is used
class MemoryInput : public Input {
public:
    explicit MemoryInput(View<char> bytes) noexcept : left_(bytes) {}
    Got read(std::vector<char>& bytes, std::size_t most, std::size_t& got) override;

private:
    View<char> left_;
};

struct Line {
    std::string text;        // Without the line feed. Empty if it is too long, or if there is a fault
    std::uint64_t size = 0;  // Without the line feed
    bool is_too_long = false;
    View<char> fault;        // What is wrong with its framing, or nothing
};

class LineReader {
public:
    enum class Got { Line, End, Failed };

    explicit LineReader(Input& input) noexcept : input_(input) {}

    // Reads a line. One with a fault in its framing may not be read to its end, as nothing behind it counts
    Got next(Line& line);

    // Hashes all bytes that are read from now on. This is for the hash of a list
    void hash_into(Sha256* hash) noexcept { hash_ = hash; }
    // Reads all that is left, for its hash. Returns false if that fails
    bool read_rest();

private:
    Input::Got fill();
    View<char> left() const noexcept { return view_of(chunk_).part(at_, have_ - at_); }
    void take(std::size_t count) noexcept;

    Input& input_;
    Sha256* hash_ = nullptr;
    std::vector<char> chunk_;
    std::size_t at_ = 0;    // The first byte of the chunk that isn't taken yet
    std::size_t have_ = 0;  // The bytes in the chunk
};

}  // namespace utef

#endif

// SPDX-License-Identifier: BSD-2-Clause
// Goes through bytes from the first to the last. All bytes of an input are taken through this
#ifndef UTEF_BYTE_READER_H
#define UTEF_BYTE_READER_H

#include "view.h"

#include <cstdint>

namespace utef {

class ByteReader {
public:
    explicit ByteReader(View<char> bytes) noexcept : bytes_(bytes) {}

    std::size_t position() const noexcept { return at_; }
    std::size_t left() const noexcept { return bytes_.size() - at_; }
    bool at_end() const noexcept { return at_ == bytes_.size(); }

    // These stop the program behind the last byte, so whoever calls them has asked at_end() or left() before
    unsigned char peek() const noexcept { return static_cast<unsigned char>(bytes_[at_]); }
    unsigned char take() noexcept {
        const unsigned char byte = peek();
        ++at_;
        return byte;
    }
    View<char> take(std::size_t count) noexcept {
        const View<char> taken = bytes_.part(at_, count);
        at_ += count;
        return taken;
    }
    // A number of 32 bits with its highest byte first
    std::uint32_t take_big_32() noexcept {
        std::uint32_t number = 0;
        for (int count = 0; count < 4; ++count) {
            number = number << 8 | take();
        }
        return number;
    }

    // Whether this byte comes next. It is taken then
    bool take_if(char wanted) noexcept {
        if (at_end() || bytes_[at_] != wanted) {
            return false;
        }
        ++at_;
        return true;
    }

    // What is left, without taking it
    View<char> rest() const noexcept { return bytes_.from(at_); }
    // What was taken since this position
    View<char> since(std::size_t position) const noexcept { return bytes_.part(position, at_ - position); }

private:
    View<char> bytes_;
    std::size_t at_ = 0;
};

}  // namespace utef

#endif

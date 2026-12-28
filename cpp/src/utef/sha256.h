// SPDX-License-Identifier: BSD-2-Clause
// SHA-256 as in FIPS 180-4
#ifndef UTEF_SHA256_H
#define UTEF_SHA256_H

#include "view.h"

#include <array>
#include <cstdint>
#include <string>

namespace utef {

typedef std::array<unsigned char, 32> Hash;

class Sha256 {
public:
    Sha256() noexcept;
    void add(View<char> bytes) noexcept;
    // The hash of all bytes so far. More can be added afterwards
    Hash hash() const noexcept;

private:
    static const std::size_t BLOCK = 64;

    void take_block(View<char> block) noexcept;

    std::array<std::uint32_t, 8> state_;
    std::array<char, BLOCK> block_;  // The bytes that don't fill a block yet
    std::size_t used_ = 0;           // How many of them there are
    std::uint64_t size_ = 0;
};

}  // namespace utef

#endif

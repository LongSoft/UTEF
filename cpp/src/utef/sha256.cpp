// SPDX-License-Identifier: BSD-2-Clause
#include "sha256.h"

#include "byte_reader.h"

#include <algorithm>

namespace utef {
namespace {

constexpr std::array<std::uint32_t, 64> K = {{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
}};

std::uint32_t turned(std::uint32_t value, unsigned by) noexcept { return value >> by | value << (32 - by); }

}  // namespace

Sha256::Sha256() noexcept
    : state_{{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}},
      block_{{}} {}

void Sha256::take_block(View<char> block) noexcept {
    std::array<std::uint32_t, 64> w = {{}};
    ByteReader bytes(block);
    for (std::size_t i = 0; i < 16; ++i) {
        w[i] = bytes.take_big_32();
    }
    for (std::size_t i = 16; i < 64; ++i) {
        const std::uint32_t first = turned(w[i - 15], 7) ^ turned(w[i - 15], 18) ^ w[i - 15] >> 3;
        const std::uint32_t second = turned(w[i - 2], 17) ^ turned(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + first + w[i - 7] + second;
    }
    std::uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
    std::uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
    for (std::size_t i = 0; i < 64; ++i) {
        const std::uint32_t chosen = (e & f) ^ (~e & g);
        const std::uint32_t first = h + (turned(e, 6) ^ turned(e, 11) ^ turned(e, 25)) + chosen + K[i] + w[i];
        const std::uint32_t most = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t second = (turned(a, 2) ^ turned(a, 13) ^ turned(a, 22)) + most;
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + second;
    }
    const std::array<std::uint32_t, 8> more = {{a, b, c, d, e, f, g, h}};
    for (std::size_t i = 0; i < 8; ++i) {
        state_[i] += more[i];
    }
}

void Sha256::add(View<char> bytes) noexcept {
    ByteReader left(bytes);
    size_ += bytes.size();
    if (used_) {
        while (used_ < BLOCK && !left.at_end()) {
            block_[used_++] = static_cast<char>(left.take());
        }
        if (used_ < BLOCK) {
            return;
        }
        take_block(view_of(block_));
        used_ = 0;
    }
    while (left.left() >= BLOCK) {
        take_block(left.take(BLOCK));
    }
    while (!left.at_end()) {
        block_[used_++] = static_cast<char>(left.take());
    }
}

Hash Sha256::hash() const noexcept {
    Sha256 last = *this;
    // One bit, zeros up to 8 bytes before the end of a block, and the size in bits
    std::array<char, BLOCK> filling = {{}};
    filling[0] = static_cast<char>(0x80);
    const std::size_t zeros = used_ < BLOCK - 8 ? BLOCK - 8 - used_ : 2 * BLOCK - 8 - used_;
    last.add(view_of(filling).part(0, zeros));
    std::array<char, 8> size = {{}};
    for (std::size_t i = 0; i < 8; ++i) {
        size[i] = static_cast<char>(size_ * 8 >> (56 - 8 * i) & 0xff);
    }
    last.add(view_of(size));
    Hash made = {{}};
    for (std::size_t i = 0; i < made.size(); ++i) {
        made[i] = static_cast<unsigned char>(last.state_[i / 4] >> (24 - 8 * (i % 4)) & 0xff);
    }
    return made;
}

}  // namespace utef

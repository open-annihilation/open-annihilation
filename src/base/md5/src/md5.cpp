// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The MD5 compression function, padding and running state.
#include "oa/base/md5.hpp"

#include <algorithm>
#include <bit>

namespace oa::base::md5 {
namespace {

/// Number of rounds of the compression function.
constexpr size_t rounds = 64;
/// Number of 32-bit words in one block.
constexpr size_t block_words = block_size / 4;
/// Size of the message length that ends the padding, in bytes.
constexpr size_t length_field_size = 8;
/// The byte that starts the padding: a single one bit, then zeros.
constexpr uint8_t padding_start = 0x80;

/// floor(abs(sin(i + 1)) * 2^32), the round constants RFC 1321 publishes.
constexpr std::array<uint32_t, rounds> sine{
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};

/// Per-round shift amounts, four of them used in turn through each round.
constexpr std::array<uint32_t, rounds> shifts{
    7,  12, 17, 22, 7,  12, 17, 22, 7,  12, 17, 22, 7,  12, 17, 22, 5,  9,  14, 20, 5,  9,
    14, 20, 5,  9,  14, 20, 5,  9,  14, 20, 4,  11, 16, 23, 4,  11, 16, 23, 4,  11, 16, 23,
    4,  11, 16, 23, 6,  10, 15, 21, 6,  10, 15, 21, 6,  10, 15, 21, 6,  10, 15, 21,
};

/// Reads a little-endian 32-bit word.
[[nodiscard]] uint32_t load_little_endian(const uint8_t* bytes) noexcept {
    return static_cast<uint32_t>(bytes[0]) | static_cast<uint32_t>(bytes[1]) << 8 |
           static_cast<uint32_t>(bytes[2]) << 16 | static_cast<uint32_t>(bytes[3]) << 24;
}

/// Runs the compression function over one block.
///
/// @param[in,out] state the hash value, updated with the block
/// @param block block_size message bytes
void compress(std::array<uint32_t, state_words>& state, const uint8_t* block) noexcept {
    std::array<uint32_t, block_words> words{};
    for (size_t index = 0; index < block_words; ++index)
        words[index] = load_little_endian(block + index * 4);
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    for (size_t step = 0; step < rounds; ++step) {
        uint32_t mixed = 0;
        size_t word = 0;
        if (step < 16) {
            mixed = (b & c) | (~b & d);
            word = step;
        } else if (step < 32) {
            mixed = (b & d) | (c & ~d);
            word = (5 * step + 1) % block_words;
        } else if (step < 48) {
            mixed = b ^ c ^ d;
            word = (3 * step + 5) % block_words;
        } else {
            mixed = c ^ (b | ~d);
            word = (7 * step) % block_words;
        }
        const uint32_t sum = a + mixed + sine[step] + words[word];
        const uint32_t turned = std::rotl(sum, static_cast<int>(shifts[step]));
        a = d;
        d = c;
        c = b;
        b += turned;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

} // namespace

void update(Hasher& hasher, std::span<const uint8_t> bytes) noexcept {
    hasher.message_size += bytes.size();
    while (!bytes.empty()) {
        if (hasher.pending_size == 0 && bytes.size() >= block_size) {
            compress(hasher.state, bytes.data());
            bytes = bytes.subspan(block_size);
            continue;
        }
        const size_t taken = std::min(block_size - hasher.pending_size, bytes.size());
        std::copy_n(bytes.data(), taken, hasher.pending.data() + hasher.pending_size);
        hasher.pending_size += taken;
        bytes = bytes.subspan(taken);
        if (hasher.pending_size == block_size) {
            compress(hasher.state, hasher.pending.data());
            hasher.pending_size = 0;
        }
    }
}

Digest finish(Hasher hasher) noexcept {
    // The message length in bits, modulo 2^64, ends the last block. The
    // length is stored little-endian, as RFC 1321 writes it.
    const uint64_t bit_length = hasher.message_size * 8;
    hasher.pending[hasher.pending_size++] = padding_start;
    if (hasher.pending_size > block_size - length_field_size) {
        std::fill(hasher.pending.begin() + hasher.pending_size, hasher.pending.end(), uint8_t{});
        compress(hasher.state, hasher.pending.data());
        hasher.pending_size = 0;
    }
    std::fill(
        hasher.pending.begin() + hasher.pending_size,
        hasher.pending.end() - length_field_size,
        uint8_t{}
    );
    for (size_t index = 0; index < length_field_size; ++index)
        hasher.pending[block_size - length_field_size + index] =
            static_cast<uint8_t>(bit_length >> (index * 8));
    compress(hasher.state, hasher.pending.data());
    Digest digest{};
    for (size_t word = 0; word < state_words; ++word)
        for (size_t index = 0; index < 4; ++index)
            digest[word * 4 + index] = static_cast<uint8_t>(hasher.state[word] >> (index * 8));
    return digest;
}

Digest digest_of(std::span<const uint8_t> bytes) noexcept {
    Hasher hasher;
    update(hasher, bytes);
    return finish(hasher);
}

} // namespace oa::base::md5

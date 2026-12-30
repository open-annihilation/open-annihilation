// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// MD5 as RFC 1321 defines it. The engine uses it where a format stores a
// digest of a file's bytes, and where a login sends a digest of a password.
// The message is fed in pieces of any size; nothing is allocated and nothing
// throws.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::base::md5 {

/// Size of a digest, in bytes.
inline constexpr size_t digest_size = 16;
/// Size of the blocks the message is processed in, in bytes.
inline constexpr size_t block_size = 64;
/// Number of 32-bit words in the hash value.
inline constexpr size_t state_words = 4;

/// A digest, its bytes in the order RFC 1321 writes them.
using Digest = std::array<uint8_t, digest_size>;

/// The four words RFC 1321 gives as MD5's initial state.
inline constexpr std::array<uint32_t, state_words> initial_state{
    0x67452301,
    0xefcdab89,
    0x98badcfe,
    0x10325476,
};

/// The running state of one digest computation.
///
/// A default-initialised Hasher starts an empty message. A message is
/// shorter than 2^61 bytes.
struct Hasher {
    /// The hash value, starting from RFC 1321's initial state.
    std::array<uint32_t, state_words> state = initial_state;
    /// Message bytes waiting for a whole block.
    std::array<uint8_t, block_size> pending{};
    /// How many bytes of `pending` hold message bytes.
    size_t pending_size{};
    /// Message bytes fed so far.
    uint64_t message_size{};
};

/// Appends bytes to the message.
///
/// @param[in,out] hasher the computation to extend
/// @param bytes the next part of the message, of any size
void update(Hasher& hasher, std::span<const uint8_t> bytes) noexcept;

/// Pads the message fed so far and returns its digest.
///
/// Works on a copy, so `hasher` may be fed further afterwards and finished
/// again for the longer message.
///
/// @param hasher the computation to finish
/// @return the digest of the message
[[nodiscard]] Digest finish(Hasher hasher) noexcept;

/// Computes the digest of a whole message.
///
/// @param bytes the message
/// @return its digest
[[nodiscard]] Digest digest_of(std::span<const uint8_t> bytes) noexcept;

} // namespace oa::base::md5

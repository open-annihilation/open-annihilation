// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// X25519 key agreement and the ChaCha20 stream cipher (RFC 7748, RFC 8439),
// over Monocypher. Nothing is allocated and nothing throws.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::base::signing {

/// Size of a key, a secret and a public point, in bytes.
inline constexpr std::size_t exchange_key_size = 32;
/// Size of a stream's nonce, in bytes.
inline constexpr std::size_t stream_nonce_size = 12;

using ExchangeKey = std::array<uint8_t, exchange_key_size>;
using StreamNonce = std::array<uint8_t, stream_nonce_size>;

/// Returns the public key of a secret key.
///
/// @param secret 32 random bytes
/// @return the public key
[[nodiscard]] ExchangeKey exchange_public_key(const ExchangeKey& secret) noexcept;

/// Agrees on a secret with the holder of another key.
///
/// @param secret this side's secret key
/// @param other the other side's public key
/// @param[out] shared the raw shared secret, which a hash turns into a key
/// @return false when the other key is one that gives no secret: the shared bytes are all zero
[[nodiscard]] bool exchange_shared_secret(
    const ExchangeKey& secret, const ExchangeKey& other, ExchangeKey& shared
) noexcept;

/// Adds the ChaCha20 stream of a key and nonce to bytes, from block 0. Doing
/// it twice gives the bytes back.
///
/// @param key the key
/// @param nonce the nonce; one for each message under a key
/// @param[in,out] bytes the message
void stream_xor(
    const ExchangeKey& key, const StreamNonce& nonce, std::span<uint8_t> bytes
) noexcept;

/// Compares two byte strings in a time that does not depend on them.
///
/// @param a 16 bytes
/// @param b 16 bytes
/// @return true when they are equal
[[nodiscard]] bool
same_tag(std::span<const uint8_t, 16> a, std::span<const uint8_t, 16> b) noexcept;

/// Overwrites bytes that held a secret.
///
/// @param[in,out] bytes the bytes
void wipe(std::span<uint8_t> bytes) noexcept;

} // namespace oa::base::signing

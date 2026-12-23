// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <span>

namespace oa::base::fnv1a {

inline constexpr uint32_t basis32 = 0x811c9dc5u;
inline constexpr uint32_t prime32 = 0x01000193u;
inline constexpr uint64_t basis64 = 0xcbf29ce484222325ull;
inline constexpr uint64_t prime64 = 0x100000001b3ull;

/// Applies one 32-bit FNV-1a step.
///
/// @param state running digest
/// @param value one byte for FNV-1a, or a whole word for the tick stream
/// @return the updated digest
constexpr uint32_t fold32(uint32_t state, uint32_t value) noexcept {
    return (state ^ value) * prime32;
}

/// Folds one byte into a 64-bit FNV-1a digest.
///
/// @param state running digest
/// @param byte next byte
/// @return the updated digest
constexpr uint64_t fold64(uint64_t state, uint8_t byte) noexcept {
    return (state ^ byte) * prime64;
}

/// Continues a 64-bit FNV-1a digest in memory order.
///
/// @param state running digest
/// @param bytes next bytes
/// @return the updated digest
constexpr uint64_t bytes64(uint64_t state, std::span<const uint8_t> bytes) noexcept {
    for (const auto byte : bytes)
        state = fold64(state, byte);
    return state;
}

} // namespace oa::base::fnv1a

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

namespace oa::base::game_math {

/// Adds two words modulo 2^32.
/// @param a first term
/// @param b second term
/// @return low 32 bits of the sum, read as signed
[[nodiscard]] constexpr int32_t wrap_add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Subtracts two words modulo 2^32.
/// @param a starting value
/// @param b amount to subtract
/// @return low 32 bits of the difference, read as signed
[[nodiscard]] constexpr int32_t wrap_sub(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Multiplies two words modulo 2^32.
/// @param a first factor
/// @param b second factor
/// @return low 32 bits of the product, read as signed
[[nodiscard]] constexpr int32_t wrap_mul(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

/// Negates a word modulo 2^32.
/// @param value signed word
/// @return opposite value, with INT32_MIN unchanged
[[nodiscard]] constexpr int32_t wrap_neg(int32_t value) noexcept {
    return wrap_sub(0, value);
}

/// Takes the magnitude with 32-bit wrap.
/// @param value signed word
/// @return absolute value, with INT32_MIN unchanged
[[nodiscard]] constexpr int32_t wrap_abs(int32_t value) noexcept {
    return value < 0 ? wrap_neg(value) : value;
}

/// Multiplies two signed words and discards the low half.
/// @param a first factor
/// @param b second factor
/// @return signed high 32 bits of the full product
[[nodiscard]] constexpr int32_t mul_high32(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> 32);
}

/// Squares a 16.16 distance for signed sums.
/// @param value signed distance
/// @return whole squared units
[[nodiscard]] constexpr int32_t squared_high(int32_t value) noexcept {
    return mul_high32(value, value);
}

/// Squares a 16.16 distance for unsigned sums.
/// @param value signed distance
/// @return whole squared units as an unsigned word
[[nodiscard]] constexpr uint32_t square_high(int32_t value) noexcept {
    return static_cast<uint32_t>(squared_high(value));
}

/// Extracts the whole part of a 16.16 coordinate.
/// @param fixed coordinate bits
/// @return high 16 bits as a signed short
[[nodiscard]] constexpr int16_t high_word(uint32_t fixed) noexcept {
    return static_cast<int16_t>(fixed >> 16);
}

/// Sign-extends the whole part of a 16.16 coordinate.
/// @param fixed signed coordinate
/// @return whole units rounded toward negative infinity
[[nodiscard]] constexpr int32_t signed_high_word(int32_t fixed) noexcept {
    return high_word(static_cast<uint32_t>(fixed));
}

/// Zero-extends the upper word of a coordinate.
/// @param fixed signed coordinate
/// @return whole units in the range 0 to 65535
[[nodiscard]] constexpr int32_t unsigned_high_word(int32_t fixed) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(fixed) >> 16);
}

} // namespace oa::base::game_math

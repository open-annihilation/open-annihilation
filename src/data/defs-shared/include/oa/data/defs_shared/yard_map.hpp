// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared YardMap compiler, footprint half-extent and 32-bit wrapping helpers
// used by both games' unit-definition loaders.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::data::defs_shared {

/// One YardMap symbol and the byte value it compiles to.
struct YardCode {
    char symbol{};
    uint8_t cell{};
};

/// A game's table of recognised YardMap symbols. Any character not in the
/// table acts as a separator between cells.
struct YardCodes {
    std::span<const YardCode> entries{};
};

/// Compiles a YardMap string into a pre-zeroed `width * height` cell array.
///
/// Each recognised symbol fills one cell and advances only when another
/// character follows, so a short map repeats its last recognised cell. An
/// unrecognised character is skipped as a separator. A map with no recognised
/// symbols leaves `cells` untouched.
///
/// @param text YardMap text; stops at the end of the view or a NUL byte
/// @param width footprint width in cells
/// @param height footprint height in cells
/// @param[out] cells caller-allocated buffer of at least `width * height` bytes
/// @param codes game-specific symbol-to-byte table
void compile_yard_map(
    std::string_view text, int16_t width, int16_t height, uint8_t* cells, const YardCodes& codes
) noexcept;

/// Near (minimum) half of a footprint's 16.16 extent on the negative side of
/// the origin.
///
/// The cell count shifted by 20 bits (16 world units per cell in 16.16) wraps
/// in 32 bits and is halved toward zero.
///
/// @param cells footprint size in cells
/// @return signed 16.16 minimum half-extent
[[nodiscard]] constexpr int32_t footprint_min(int16_t cells) noexcept {
    const uint32_t extent = (0u - static_cast<uint32_t>(cells)) << 20;
    // The wrapped extent is even, including the most negative value at 2048 cells.
    return static_cast<int32_t>(extent) >> 1;
}

/// Far (maximum) half of a footprint's 16.16 extent on the positive side of
/// the origin.
///
/// The cell count shifted by 20 bits (16 world units per cell in 16.16) wraps
/// in 32 bits and is halved toward zero.
///
/// @param cells footprint size in cells
/// @return signed 16.16 maximum half-extent
[[nodiscard]] constexpr int32_t footprint_max(int16_t cells) noexcept {
    const uint32_t extent = static_cast<uint32_t>(cells) << 20;
    // The wrapped extent is even, including the most negative value at 2048 cells.
    return static_cast<int32_t>(extent) >> 1;
}

/// 32-bit two's-complement wrapping addition.
///
/// @param left first operand
/// @param right second operand
/// @return wrapped sum as signed 32-bit integer
[[nodiscard]] constexpr int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// 32-bit two's-complement wrapping subtraction.
///
/// @param left minuend
/// @param right subtrahend
/// @return wrapped difference as signed 32-bit integer
[[nodiscard]] constexpr int32_t wrapping_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

} // namespace oa::data::defs_shared

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"

#include <cstdint>

namespace oa::present::drawing {

inline constexpr int32_t range_ring_step = 0x800;
inline constexpr int32_t full_turn = 0x10000;

/// Adds two signed coordinates or angles with 32-bit wrap.
/// @param a first value
/// @param b second value
/// @return low 32 bits of their sum
constexpr int32_t wrap_add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Walks the chords of a circle starting at its rightmost point.
/// @param cx centre column
/// @param cy centre row
/// @param radius radius in pixels
/// @param draw receives both endpoints of each chord in pixels
/// @param step signed angular step in units of 1/65536 turn
template <class Draw>
void ring_chords(
    int32_t cx, int32_t cy, int32_t radius, Draw draw, int32_t step = range_ring_step
) noexcept {
    if (!step)
        return;
    int32_t px = wrap_add(cx, radius);
    int32_t py = cy;
    for (int32_t angle = step; angle <= full_turn; angle = wrap_add(angle, step)) {
        const auto heading = static_cast<uint16_t>(angle);
        const int32_t x = wrap_add(cx, oa::base::game_math::cosine_scaled(heading, radius));
        const int32_t y = wrap_add(cy, oa::base::game_math::sine_scaled(heading, radius));
        draw(px, py, x, y);
        px = x;
        py = y;
    }
}

/// Draws the odd-numbered chords of a circle.
/// @param cx centre column
/// @param cy centre row
/// @param radius radius in pixels
/// @param segments divisor of a turn, truncated to a whole angle step
/// @param phase number of the first chord
/// @param draw receives both endpoints of each visible chord in pixels
/// @quirk A negative divisor steps backwards until the angle wraps.
template <class Draw>
void dashed_ring_chords(
    int32_t cx, int32_t cy, int32_t radius, int32_t segments, int32_t phase, Draw draw
) noexcept {
    if (!segments)
        return;
    auto index = static_cast<uint32_t>(phase);
    ring_chords(
        cx,
        cy,
        radius,
        [&](int32_t x, int32_t y, int32_t u, int32_t v) {
            if (index++ & 1u)
                draw(x, y, u, v);
        },
        full_turn / segments
    );
}

} // namespace oa::present::drawing

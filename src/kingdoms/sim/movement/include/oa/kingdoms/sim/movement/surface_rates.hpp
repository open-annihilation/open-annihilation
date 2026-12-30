// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::movement::rates {

/// Road bit on a motion flag word. It wins over the water bit.
inline constexpr uint16_t road_scale = 0x800;

/// Water bit on a motion flag word. Used when the road bit is clear.
inline constexpr uint16_t water_scale = 0x1000;

/// Arithmetic shift that turns a 16.16 product into a whole number.
/// A negative product rounds toward minus infinity.
inline constexpr int32_t scale_bits = 16;

/// World-unit scale used when a ratio is taken in 16.16.
inline constexpr double unit_scale = 65536.0;

/// `value * multiplier / 65536`. The shift rounds toward minus infinity.
[[nodiscard]] inline int32_t mul_shift(int32_t value, int32_t multiplier) noexcept {
    return static_cast<int32_t>((static_cast<int64_t>(value) * multiplier) >> scale_bits);
}

/// Converts a ratio of two movement rates to fixed point.
/// @param numer current rate
/// @param denom reference rate
/// @return ratio in 16.16, truncated toward zero
[[nodiscard]] inline int32_t scale_ratio(int32_t numer, int32_t denom) noexcept {
    volatile double inv = 1.0 / unit_scale;
    const double left = static_cast<double>(numer) * inv;
    const double right = static_cast<double>(denom) * inv;
    volatile double quotient = left / right;
    return oa::base::game_math::truncate_low32(quotient * unit_scale);
}

/// Applies the road or water factor to a speed or rate.
/// @param flags movement flags, with road taking precedence
/// @param value unscaled fixed point speed or rate
/// @param definition unit type supplying the multipliers
/// @return scaled value, unchanged on ordinary ground
[[nodiscard]] inline int32_t
surface_rate(uint16_t flags, int32_t value, const KingdomsUnitDef& definition) noexcept {
    if ((flags & road_scale) != 0)
        return mul_shift(value, definition.road_multiplier);
    if ((flags & water_scale) != 0)
        return mul_shift(value, definition.water_multiplier);
    return value;
}

} // namespace oa::kingdoms::sim::movement::rates

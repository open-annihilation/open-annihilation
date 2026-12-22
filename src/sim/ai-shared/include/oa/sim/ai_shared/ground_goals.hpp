// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circle, ring and rectangle goals of ground units.
#pragma once

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::sim::ai_shared::ground_goals {

/// Adds, wrapping at 32 bits.
///
/// @param a first term
/// @param b second term
/// @return the sum
[[nodiscard]] constexpr int32_t wrap_add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Subtracts, wrapping at 32 bits.
///
/// @param a value subtracted from
/// @param b value subtracted
/// @return the difference
[[nodiscard]] constexpr int32_t wrap_sub(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Multiplies, wrapping at 32 bits.
///
/// @param a first factor
/// @param b second factor
/// @return the product
[[nodiscard]] constexpr int32_t wrap_mul(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

/// Returns a value without its sign. The most negative value stays as it is.
///
/// @param value signed value
/// @return the magnitude
[[nodiscard]] constexpr int32_t absolute(int32_t value) noexcept {
    return value < 0 ? wrap_sub(0, value) : value;
}

/// The cell a circle or a ring is centred on: the footprint-origin cell of a
/// unit standing at the centre.
struct Centre {
    int16_t x{}; ///< cell column
    int16_t z{}; ///< cell row
};

/// Cells a unit's footprint covers along each axis.
struct Footprint {
    int16_t x{};
    int16_t z{};
};

/// A ground position in 16.16 world units.
struct Spot {
    int32_t x{};
    int32_t z{};
};

/// The border cells of a rectangle, all inclusive. Rows count up from the
/// map's first row, so `low_row` is the one nearer to it.
struct Border {
    int32_t left{};
    int32_t right{};
    int32_t low_row{};
    int32_t high_row{};
};

/// Returns the world coordinate at the middle of a footprint.
///
/// @param cell the footprint's first cell on this axis
/// @param footprint cells the footprint covers on this axis
/// @return signed 16.16 coordinate, wrapping at 32 bits
[[nodiscard]] constexpr int32_t footprint_middle(int16_t cell, int16_t footprint) noexcept {
    constexpr int32_t half_cell = 0x80000; // half a 16-unit cell in 16.16
    return wrap_mul(int32_t{footprint} + int32_t{cell} * 2, half_cell);
}

/// Returns where a unit stands when its footprint starts at a cell.
///
/// @param cell the footprint's first cell
/// @param footprint the unit's footprint
/// @return the middle of the footprint
[[nodiscard]] constexpr Spot standing_spot(Centre cell, Footprint footprint) noexcept {
    return {footprint_middle(cell.x, footprint.x), footprint_middle(cell.z, footprint.z)};
}

/// Returns the squared distance of a cell from a centre, in cells.
///
/// @param centre centre cell
/// @param x cell column
/// @param z cell row
/// @return the squared distance, wrapping at 32 bits
[[nodiscard]] constexpr int32_t squared_gap(Centre centre, int32_t x, int32_t z) noexcept {
    const int32_t dx = wrap_sub(x, centre.x);
    const int32_t dz = wrap_sub(z, centre.z);
    return wrap_add(wrap_mul(dx, dx), wrap_mul(dz, dz));
}

/// Returns the distance of a cell from a centre in world units, near enough
/// for a search: 18 a cell along the longer axis and 7 along the shorter.
///
/// @param centre centre cell
/// @param x cell column
/// @param z cell row
/// @return the distance, wrapping at 32 bits
[[nodiscard]] constexpr int32_t weighted_gap(Centre centre, int32_t x, int32_t z) noexcept {
    constexpr int32_t long_weight = 18;
    constexpr int32_t short_weight = 7;
    const int32_t dx = absolute(wrap_sub(x, centre.x));
    const int32_t dz = absolute(wrap_sub(z, centre.z));
    const auto [shorter, longer] = std::minmax({dx, dz});
    return wrap_add(wrap_mul(longer, long_weight), wrap_mul(shorter, short_weight));
}

/// Tests whether a cell lies in a circle, its rim included.
///
/// @param centre centre cell
/// @param radius_squared squared radius in cells, by the game's own rounding
/// @param x cell column
/// @param z cell row
/// @return true when the cell is in the circle
[[nodiscard]] constexpr bool
circle_contains(Centre centre, int32_t radius_squared, int32_t x, int32_t z) noexcept {
    return squared_gap(centre, x, z) <= radius_squared;
}

/// Returns the search cost from a cell to a circle.
///
/// @param centre centre cell
/// @param radius radius in world units
/// @param x cell column
/// @param z cell row
/// @return the weighted distance beyond the radius, zero within it
[[nodiscard]] constexpr int32_t
circle_cost(Centre centre, int32_t radius, int32_t x, int32_t z) noexcept {
    const int32_t gap = weighted_gap(centre, x, z);
    return gap < radius ? 0 : wrap_sub(gap, radius);
}

/// Returns the search cost from a cell to a ring.
///
/// Each game measures the inner range its own way, so the caller gives that
/// part of the cost.
///
/// @param centre centre cell
/// @param outer outer range in world units
/// @param x cell column
/// @param z cell row
/// @param inner_cost called with the weighted distance of a cell that is not
///        beyond the outer range; returns that cell's cost
/// @return the weighted distance beyond the outer range, or the inner cost
template <class InnerCost>
[[nodiscard]] constexpr int32_t
ring_cost(Centre centre, int32_t outer, int32_t x, int32_t z, InnerCost&& inner_cost) {
    const int32_t gap = weighted_gap(centre, x, z);
    return gap > outer ? wrap_sub(gap, outer) : inner_cost(gap);
}

/// Returns the range halfway between a ring's two ranges.
///
/// @param inner inner range in world units
/// @param outer outer range in world units
/// @return the mean range in 16.16, its fraction dropped toward zero
[[nodiscard]] constexpr int32_t mean_range(int32_t inner, int32_t outer) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(wrap_add(inner, outer) / 2) << 16);
}

/// Returns the spot a unit heads for on a ring: on the unit's side of the
/// centre, at the mean range.
///
/// @param centre centre cell
/// @param footprint the unit's footprint
/// @param unit the unit's position
/// @param inner inner range in world units
/// @param outer outer range in world units
/// @return the spot
[[nodiscard]] inline Spot
ring_spot(Centre centre, Footprint footprint, Spot unit, int32_t inner, int32_t outer) noexcept {
    const Spot middle = standing_spot(centre, footprint);
    const uint16_t bearing =
        base::game_math::direction(wrap_sub(unit.x, middle.x), wrap_sub(unit.z, middle.z));
    const int32_t range = mean_range(inner, outer);
    return {
        wrap_add(middle.x, base::game_math::sine_scaled(bearing, range)),
        wrap_add(middle.z, base::game_math::cosine_scaled(bearing, range))
    };
}

/// Tests whether a cell is on a rectangle's border.
///
/// @param border border cells
/// @param x cell column
/// @param z cell row
/// @return true when the cell is on one of the four sides
[[nodiscard]] constexpr bool border_contains(const Border& border, int32_t x, int32_t z) noexcept {
    const bool in_columns = border.left <= x && x <= border.right;
    const bool in_rows = border.low_row <= z && z <= border.high_row;
    return ((x == border.left || x == border.right) && in_rows) ||
           ((z == border.low_row || z == border.high_row) && in_columns);
}

/// Returns the search cost from a cell to a rectangle's border.
///
/// Outside, a cell counts 16 along the longer gap and 6 along the shorter.
/// Inside, only the nearest side counts, at 16 a cell.
///
/// @param border border cells
/// @param x cell column
/// @param z cell row
/// @return the cost, zero on the border
[[nodiscard]] constexpr int32_t border_cost(const Border& border, int32_t x, int32_t z) noexcept {
    constexpr int32_t long_weight = 16;
    constexpr int32_t short_weight = 6;
    // How far a value lies outside a span, zero within it.
    const auto outside = [](int32_t value, int32_t low, int32_t high) {
        if (value < low)
            return wrap_sub(low, value);
        return value > high ? wrap_sub(value, high) : 0;
    };
    const bool beside = x < border.left || x > border.right;
    const bool beyond = z < border.low_row || z > border.high_row;
    if (!beside && !beyond) {
        const int32_t nearest = std::min(
            {wrap_sub(x, border.left),
             wrap_sub(border.right, x),
             wrap_sub(z, border.low_row),
             wrap_sub(border.high_row, z)}
        );
        return wrap_mul(nearest, long_weight);
    }
    const int32_t across = outside(x, border.left, border.right);
    const int32_t along = outside(z, border.low_row, border.high_row);
    if (!beyond)
        return wrap_mul(across, long_weight);
    if (!beside)
        return wrap_mul(along, long_weight);
    const auto [shorter, longer] = std::minmax({across, along});
    return wrap_add(wrap_mul(longer, long_weight), wrap_mul(shorter, short_weight));
}

} // namespace oa::sim::ai_shared::ground_goals

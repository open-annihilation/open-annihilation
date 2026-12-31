// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Where a unit goes when it must leave a building site (orders.build-site-kickout): the search
// for a free spot round the site.

#include <array>
#include <cstdint>
#include <optional>

namespace oa::sim::site_clearing {

/// The search starts this many world units out for each cell of the building's width, and widens
/// to twice that.
inline constexpr int32_t search_radius_per_cell = 24;

/// A free spot keeps this many world units off the map's left and top edges.
inline constexpr int32_t edge_margin = 16;

/// Converts radians to an angle word, 65536 a turn, truncated.
///
/// @param radians the angle
/// @return the word
[[nodiscard]] uint16_t angle_word(double radians) noexcept;

/// Returns the unit vector at an angle word: x along its sine, z along its cosine.
///
/// @param angle angle word
/// @return {x, z}
[[nodiscard]] std::array<double, 2> unit_vector(uint16_t angle) noexcept;

/// Truncates toward zero, as a float-to-integer conversion does.
///
/// @param value finite value
/// @return the integer part
[[nodiscard]] constexpr int32_t truncate(double value) noexcept {
    return static_cast<int32_t>(value);
}

/// Finds the first free spot round a site.
///
/// Rings from the radius out to twice it are walked from the start angle outward on both sides
/// until half a turn, a cell of arc at a time.
///
/// @param site_x the site's middle across the map, in world units
/// @param site_z the site's middle down the map, in world units
/// @param radius the first ring's radius, in world units, above 0
/// @param angle the angle word to start from
/// @param is_free tells whether a spot, in world units, is on the map and free
/// @return the spot in world units, or nothing when none is free
template <class Free>
[[nodiscard]] std::optional<std::array<int32_t, 2>>
find_spot(int32_t site_x, int32_t site_z, int32_t radius, uint16_t angle, Free&& is_free) {
    constexpr int32_t ring_step = 16;
    constexpr double arc_step = 16.0;
    constexpr double half_turn = 3.141592654;
    for (int32_t ring = radius; ring < radius * 2; ring += ring_step) {
        for (double turned = 0.0; turned < half_turn;
             turned += arc_step / static_cast<double>(ring)) {
            for (const int32_t side : {-1, 1}) {
                const auto heading =
                    static_cast<uint16_t>(angle + static_cast<uint16_t>(side * angle_word(turned)));
                const auto offset = unit_vector(heading);
                const auto x = site_x + truncate(offset[0] * ring);
                const auto z = site_z + truncate(offset[1] * ring);
                if (is_free(x, z))
                    return std::array<int32_t, 2>{x, z};
            }
        }
    }
    return std::nullopt;
}

} // namespace oa::sim::site_clearing

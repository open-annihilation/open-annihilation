// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <stdint.h>

namespace oa::sim::build_site {

/// A cell is 16 world units, with 16 fractional bits in a world coordinate.
inline constexpr int cell_shift = 20;
inline constexpr uint32_t half_cell = 0x80000u;
inline constexpr int height_shift = 16;

/// First cell covered by a footprint.
struct Origin {
    int32_t x{};
    int32_t z{};
};

/// Rounds the near edge to the nearest cell, breaking ties towards positive infinity.
///
/// @param world signed 16.16 centre on one axis
/// @param footprint extent on that axis in cells
/// @return the signed cell index, without clipping to the map
[[nodiscard]] constexpr int32_t footprint_origin_cell(int32_t world, int16_t footprint) {
    const auto edge = static_cast<uint32_t>(world) - static_cast<uint32_t>(footprint) * half_cell;
    return static_cast<int32_t>(edge + half_cell) >> cell_shift;
}

/// Places the centre half a footprint beyond the origin.
///
/// @param cell first covered cell on one axis
/// @param footprint extent on that axis in cells
/// @return the signed 16.16 coordinate, wrapping at 32 bits
[[nodiscard]] constexpr int32_t footprint_centre(int32_t cell, int16_t footprint) {
    const auto halves = static_cast<uint32_t>(footprint) + static_cast<uint32_t>(cell) * 2u;
    return static_cast<int32_t>(halves * half_cell);
}

/// Centres a build site over the nearest grid intersection of its near edges.
///
/// @param[in,out] x horizontal position in 16.16 world units
/// @param[in,out] z depth in 16.16 world units
/// @param footprint_x width in cells
/// @param footprint_z depth in cells
/// @return the first covered cell
constexpr Origin
snap_build_position(int32_t& x, int32_t& z, int16_t footprint_x, int16_t footprint_z) {
    const Origin origin{
        footprint_origin_cell(x, footprint_x), footprint_origin_cell(z, footprint_z)
    };
    x = footprint_centre(origin.x, footprint_x);
    z = footprint_centre(origin.z, footprint_z);
    return origin;
}

/// Snaps a structure to the grid and stands it at the height of its footprint.
///
/// @param def unit definition with signed footprint_x and footprint_z in cells
/// @param movement_code the definition's movement code, zero for a structure
/// @param[in,out] x horizontal position in 16.16 world units
/// @param[in,out] y height in 16.16 world units
/// @param[in,out] z depth in 16.16 world units
/// @param map the game's map or access to it, including its dimensions
/// @param height reads the height byte for (map, definition, origin) after x and z are set
template <class Definition, class Map, class Height>
void snap_to_build_grid(
    const Definition& def,
    int movement_code,
    int32_t& x,
    int32_t& y,
    int32_t& z,
    const Map& map,
    Height height
) {
    if (movement_code != 0)
        return;
    const auto origin = snap_build_position(x, z, def.footprint_x, def.footprint_z);
    y = static_cast<int32_t>(static_cast<uint32_t>(height(map, def, origin)) << height_shift);
}

} // namespace oa::sim::build_site

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How far something lies past the map's edge, for aircraft that fly over it.
#pragma once

#include <algorithm>
#include <cstdint>

namespace oa::sim::projectiles_shared {

/// Returns how far a run of cells lies past one side of the map.
///
/// @param first the run's first cell
/// @param last the run's last cell
/// @param count cells on the map
/// @return cells between the run and the map's nearest edge cell; 0 for a run
///     that touches the map
[[nodiscard]] constexpr int32_t cells_past(int32_t first, int32_t last, int32_t count) noexcept {
    if (last < 0)
        return -last;
    return std::max(first - (count - 1), 0);
}

/// Returns how far a rectangle of cells lies past the map's edge, along the
/// axis on which it is farther.
///
/// @param x the rectangle's first column
/// @param z the rectangle's first row
/// @param width columns in it
/// @param depth rows in it
/// @param map_width columns on the map
/// @param map_depth rows on the map
/// @return cells past the edge; 0 for a rectangle that touches the map
[[nodiscard]] constexpr int32_t cells_past_edge(
    int32_t x, int32_t z, int32_t width, int32_t depth, int32_t map_width, int32_t map_depth
) noexcept {
    return std::max(
        cells_past(x, x + width - 1, map_width), cells_past(z, z + depth - 1, map_depth)
    );
}

} // namespace oa::sim::projectiles_shared

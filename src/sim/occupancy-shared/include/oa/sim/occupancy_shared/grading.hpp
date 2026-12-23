// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/occupancy_shared/placement.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::sim::occupancy_shared {

/// The grades that decide how the cells around a footprint count.
struct GradeBands {
    int32_t best{};  ///< grade of a footprint that no cell lowers
    int32_t clear{}; ///< lowest grade of a border strip that leaves the footprint's grade alone
    int32_t edge{};  ///< grade of a footprint beside a worse strip
};

/// Finds the lowest cell grade in a rectangle and leaves at the first zero.
///
/// Cells are graded in row order. A rectangle without cells keeps the best
/// grade when its bounds are on the map.
///
/// @param world terrain dimensions in plots
/// @param area rectangle to grade
/// @param best grade the rectangle starts with
/// @param cell grades one cell by its column, row and row-major plot index; zero blocks it
/// @return the lowest grade, or zero off the map or with a blocked cell
template <class World, class Cell>
int32_t grade_rectangle(const World& world, Footprint area, int32_t best, Cell cell) {
    if (!area.fits(world, 0))
        return 0;
    int32_t lowest = best;
    for (int32_t row = 0; row < area.depth; ++row)
        for (int32_t column = 0; column < area.width; ++column) {
            const int32_t grade =
                cell(area.x + column, area.z + row, area.index(world.terrain_width, column, row));
            if (grade == 0)
                return 0;
            lowest = std::min(lowest, grade);
        }
    return lowest;
}

/// Grades a footprint, then lowers it when the cells around it are worse.
///
/// A footprint at the edge grade or below keeps its own grade. Above it, four
/// strips one cell wide are graded in the order north, east, south and west.
/// Each strip covers one corner of the border. The first strip below the
/// clear grade gives the footprint the edge grade.
///
/// @param world terrain dimensions in plots
/// @param area footprint to grade
/// @param bands the best, clear and edge grades
/// @param cell grades one cell as for grade_rectangle
/// @return the footprint's grade, or zero when it is off the map or blocked
template <class World, class Cell>
int32_t grade_with_border(const World& world, Footprint area, GradeBands bands, Cell cell) {
    const int32_t body = grade_rectangle(world, area, bands.best, cell);
    if (body <= bands.edge)
        return body;
    const Footprint strips[] = {
        {area.x - 1, area.z - 1, area.width + 1, 1},
        {area.x + area.width, area.z - 1, 1, area.depth + 1},
        {area.x, area.z + area.depth, area.width + 1, 1},
        {area.x - 1, area.z, 1, area.depth + 1},
    };
    for (const Footprint& strip : strips)
        if (grade_rectangle(world, strip, bands.best, cell) < bands.clear)
            return bands.edge;
    return body;
}

} // namespace oa::sim::occupancy_shared

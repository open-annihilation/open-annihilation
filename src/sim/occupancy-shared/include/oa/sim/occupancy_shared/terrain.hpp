// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/occupancy_shared/grid.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::occupancy_shared {

/// Samples four corners in whole world units, rounding each signed change toward zero.
/// @param x horizontal position
/// @param z vertical map position
/// @param columns number of samples across
/// @param rows number of samples down
/// @param height reads a corner by column and row
/// @return ground height or -1 without a complete cell
template <class Height>
int32_t ground_height(int32_t x, int32_t z, int32_t columns, int32_t rows, Height height) {
    constexpr int32_t spacing = 16;
    const auto column = x / spacing;
    const auto row = z / spacing;
    if (x < 0 || z < 0 || column + 1 >= columns || row + 1 >= rows)
        return -1;
    const auto across = [&](int32_t r) {
        const int32_t left = height(column, r);
        const int32_t right = height(column + 1, r);
        return left + (right - left) * (x % spacing) / spacing;
    };
    const auto north = across(row);
    const auto south = across(row + 1);
    return north + (south - north) * (z % spacing) / spacing;
}

/// Averages the extrema of the cell selected by division toward zero.
/// @param x horizontal position in whole units
/// @param z vertical map position in whole units
/// @param lookup finds a plot by column and row, or null outside the map
/// @return midpoint of the height range or -1 for a missing plot
template <class Lookup>
int32_t cell_mean(int32_t x, int32_t z, Lookup lookup) {
    constexpr int32_t spacing = 16;
    const auto* plot = lookup(x / spacing, z / spacing);
    return plot ? (int32_t(plot->low_height) + plot->high_height) / 2 : -1;
}

/// @param sea minimum surface height
/// @param sample reads the ground again when it rises above the water
/// @return the higher of ground and water
template <class Sample>
int32_t surface_height(int32_t sea, Sample sample) {
    return sea < sample() ? sample() : sea;
}

/// Counts 128-unit buckets along one map axis with 32-bit fixed-point arithmetic.
/// @param plots length in 16-unit plots
/// @return the rounded-up count, with negative results represented as unsigned words
[[nodiscard]] constexpr uint32_t bucket_span(uint32_t plots) noexcept {
    constexpr uint32_t world_units_per_plot = 16;
    constexpr uint32_t fractional_bits = 16;
    constexpr uint32_t round_up = (1u << position_shift) - 1;
    const auto extent = (plots * world_units_per_plot) << fractional_bits;
    return static_cast<uint32_t>(static_cast<int32_t>(extent + round_up) >> position_shift);
}

namespace detail {
/// Sets each bucket's height to the highest of its neighbours and itself.
/// @param[in,out] first beginning of a nonempty line in the grid
/// @param count number of buckets in the line
/// @param stride step between buckets in the line
/// @param from_area use the previous pass's results for the column pass
/// @quirk A line of one bucket receives zero.
template <class Bucket>
void spread_highest(Bucket* first, uint32_t count, std::size_t stride, bool from_area) {
    const auto value = [from_area](const Bucket& b) {
        return from_area ? b.area_high_height : b.high_height;
    };
    uint8_t pair = 0;
    uint8_t previous = 0;
    Bucket* at = first;
    for (uint32_t i = 1; i < count; ++i) {
        Bucket* next = at + stride;
        pair = std::max(value(*at), value(*next));
        at->area_high_height = std::max(previous, pair);
        previous = pair;
        at = next;
    }
    at->area_high_height = pair;
}
} // namespace detail

/// Marks grid edges and finds each bucket's local and neighbourhood heights.
/// @param[in,out] buckets cleared records including any padding
/// @param width bucket columns
/// @param height bucket rows
/// @param plots the terrain cells in row order, empty when unavailable
/// @param columns plot columns
/// @param rows plot rows
/// @param sea_level starting height for every bucket
template <class Bucket, class Plot>
void fill_buckets(
    std::span<Bucket> buckets,
    uint32_t width,
    uint32_t height,
    std::span<const Plot> plots,
    uint32_t columns,
    uint32_t rows,
    uint8_t sea_level
) {
    constexpr uint32_t north = 1, south = 2, west = 4, east = 8;
    if (width == 0 || height == 0)
        return;
    const auto at = [&](uint32_t x, uint32_t z) -> Bucket& {
        return buckets[static_cast<std::size_t>(z) * width + x];
    };
    for (uint32_t x = 0; x < width; ++x) {
        at(x, 0).edges |= north;
        at(x, height - 1).edges |= south;
    }
    for (uint32_t z = 0; z < height; ++z) {
        at(0, z).edges |= west;
        at(width - 1, z).edges |= east;
    }
    for (auto& b : buckets)
        b.high_height = sea_level;
    if (plots.size() == static_cast<std::size_t>(columns) * rows)
        for (uint32_t z = 0; z < rows; ++z)
            for (uint32_t x = 0; x < columns; ++x) {
                auto& b = at(x >> cell_shift, z >> cell_shift);
                const uint8_t prior = b.high_height;
                const uint8_t sample = plots[static_cast<std::size_t>(z) * columns + x].high_height;
                b.high_height = std::max(prior, sample);
            }
    for (uint32_t z = 0; z < height; ++z)
        detail::spread_highest(&at(0, z), width, 1, false);
    for (uint32_t x = 0; x < width; ++x)
        detail::spread_highest(&at(x, 0), height, width, true);
}

/// Selects whether to write the final column and row from the available corners.
enum class Boundary { include, preserve };

/// Half-open bounds in the plot grid. The default visits the whole grid.
struct PlotArea {
    uint32_t left{};
    uint32_t top{};
    uint32_t right{UINT32_MAX};
    uint32_t bottom{UINT32_MAX};
};

/// Finds the high and low vertices at each plot in the terrain.
/// @param source the row-major map with one height byte per plot
/// @param[out] plots the destination, which can also supply the height bytes
/// @param width plot columns
/// @param height plot rows
/// @param boundary whether a partial set of corners still updates the plot
/// @param area plots to update, without restricting which corners can be sampled
template <class Source, class Plot>
void plot_extrema(
    std::span<const Source> source,
    std::span<Plot> plots,
    uint32_t width,
    uint32_t height,
    Boundary boundary,
    PlotArea area = {}
) {
    const uint32_t margin = boundary == Boundary::preserve ? 1u : 0u;
    for (uint32_t z = area.top; z < area.bottom && z + margin < height; ++z)
        for (uint32_t x = area.left; x < area.right && x + margin < width; ++x) {
            const auto index = static_cast<std::size_t>(z) * width + x;
            uint8_t low = source[index].height;
            uint8_t high = low;
            const auto include = [&](std::size_t at) {
                const uint8_t h = source[at].height;
                low = std::min(low, h);
                high = std::max(high, h);
            };
            if (x + 1 < width)
                include(index + 1);
            if (z + 1 < height) {
                include(index + width);
                if (x + 1 < width)
                    include(index + width + 1);
            }
            plots[index].low_height = low;
            plots[index].high_height = high;
        }
}

} // namespace oa::sim::occupancy_shared

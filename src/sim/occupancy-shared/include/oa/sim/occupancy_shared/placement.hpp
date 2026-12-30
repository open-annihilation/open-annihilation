// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace oa::sim::occupancy_shared {
inline constexpr uint8_t claim = 0x01;
inline constexpr uint8_t open = 0x02;
inline constexpr uint8_t closed = 0x04;
inline constexpr uint8_t level = 0x08;
inline constexpr uint8_t submerged = 0x10;
inline constexpr uint8_t refuse_features = 0x20;
inline constexpr uint8_t refuse_indestructible = 0x40;
inline constexpr uint8_t special_site = 0x80;

/// A row-major rectangle of plots.
struct Footprint {
    int32_t x{}, z{}, width{}, depth{};

    /// Tests the footprint with the placement rule's one-cell far border.
    /// @param world terrain dimensions in plots
    /// @param first first permitted row and column
    /// @return whether the footprint fits
    template <class World>
    bool fits(const World& world, int32_t first) const {
        return x >= first && z >= first && static_cast<int64_t>(x) + width < world.terrain_width &&
               static_cast<int64_t>(z) + depth < world.terrain_height;
    }

    /// Locates a cell after checking the footprint bounds.
    /// @param stride terrain width in plots
    /// @param column horizontal offset in cells
    /// @param row vertical offset in cells
    /// @return index in the plot table
    std::size_t index(uint32_t stride, int32_t column, int32_t row) const {
        return static_cast<std::size_t>(z + row) * stride + static_cast<std::size_t>(x + column);
    }
};

/// Computes the foundation height under the level cells of a yard.
struct Foundation {
    uint8_t low{255}, high{};

    /// Extends the height range with one level cell.
    /// @param plot heights of the cell under the yard
    template <class Plot>
    void include(const Plot& plot) {
        const uint8_t bottom = plot.low_height, top = plot.high_height;
        low = std::min(low, bottom);
        high = std::max(high, top);
    }

    /// Uses the waterline when there is no level ground.
    /// @param sea sea level in height units
    /// @param waterline distance below the surface
    /// @return base height in the map's byte range
    uint8_t height(int32_t sea, int8_t waterline) const {
        return low <= high ? low : static_cast<uint8_t>(sea - waterline);
    }
};

/// Measures the lowest level cell, skipping cells past a short yard.
///
/// A cell's heights are read through world.terrain(index), its row-major
/// plot index.
///
/// @param area footprint on the map
/// @param yard mask in row order
/// @param waterline distance below the surface
/// @param world map and sea level
/// @return foundation height, or zero at the map border
template <class World>
uint8_t footprint_build_height(
    Footprint area, std::span<const uint8_t> yard, int8_t waterline, const World& world
) {
    if (!area.fits(world, 1) ||
        world.plots.size() != static_cast<uint64_t>(world.terrain_width) * world.terrain_height)
        return 0;
    Foundation base;
    std::size_t cell = 0;
    for (int32_t row = 0; row < area.depth; ++row)
        for (int32_t column = 0; column < area.width; ++column, ++cell)
            if (cell < yard.size() && (yard[cell] & level) != 0)
                base.include(world.terrain(area.index(world.terrain_width, column, row)));
    return base.height(world.sea_level, waterline);
}

/// Limits on a building's level cells and water depth.
struct SiteLimits {
    uint8_t max_slope{};
    int16_t max_water_depth{}, min_water_depth{};
    int8_t waterline{};
    uint8_t missing_cell{}; ///< Mask for a short yard.
};

/// Checks a yard against terrain, occupants and features.
///
/// A cell's heights are read through world.terrain(index); `features` and
/// `blocked` are handed the cell's row-major plot index.
///
/// @param world map and sea level
/// @param area oriented footprint
/// @param yard mask in row order
/// @param limits type-specific placement rules
/// @param in_sight whether visible claims and occupants block placement
/// @param features reads claims, blocking features and the area required by a special site
/// @param blocked tests a ground occupant and may report units that will move off
/// @return base height if placement succeeds, otherwise no height
template <class World, class Features, class Blocked>
std::optional<uint8_t> building_site(
    const World& world,
    Footprint area,
    std::span<const uint8_t> yard,
    SiteLimits limits,
    bool in_sight,
    const Features& features,
    Blocked blocked
) {
    if (!area.fits(world, 1))
        return std::nullopt;
    Foundation base;
    uint8_t submerged_high = 0;
    bool needs_site = false;
    int32_t covered = 0, required = 1;
    std::size_t cell = 0;
    for (int32_t row = 0; row < area.depth; ++row)
        for (int32_t column = 0; column < area.width; ++column, ++cell) {
            const auto index = area.index(world.terrain_width, column, row);
            const auto& plot = world.terrain(index);
            const uint8_t mask = cell < yard.size() ? yard[cell] : limits.missing_cell;
            if ((mask & level) != 0)
                base.include(plot);
            if ((mask & submerged) != 0) {
                const uint8_t top = plot.high_height;
                submerged_high = std::max(submerged_high, top);
            }
            if ((mask & claim) != 0 && in_sight && features.claimed(index))
                return std::nullopt;
            if ((mask & (open | closed)) != 0 && blocked(index, in_sight))
                return std::nullopt;
            if ((mask & refuse_features) != 0 && features.blocking(index))
                return std::nullopt;
            if ((mask & refuse_indestructible) != 0 && features.indestructible(index))
                return std::nullopt;
            if ((mask & special_site) != 0) {
                needs_site = true;
                if (const auto count = features.site_area(index)) {
                    required = *count;
                    ++covered;
                }
            }
        }
    if (needs_site && covered < required)
        return std::nullopt;
    const int32_t sea = world.sea_level;
    const auto height = base.height(sea, limits.waterline);
    if (base.low <= base.high) {
        if (base.high - base.low > limits.max_slope)
            return std::nullopt;
    } else {
        base.high = 0;
    }
    if (height < submerged_high || base.low < sea - limits.max_water_depth ||
        std::max(base.high, submerged_high) > sea - limits.min_water_depth)
        return std::nullopt;
    return height;
}

/// Tests a moving footprint, leaving buildings to the yard test.
///
/// A cell's heights are read through world.terrain(index); `blocked` is
/// handed the cell's row-major plot index.
///
/// @param world terrain and sea level
/// @param area footprint on the map
/// @param type water depths and slope limits
/// @param mobile whether to use the movement test
/// @param mode 1 checks all cells, 2 also accepts sites off the map
/// @param blocked tests the feature and ground occupant of a plot
/// @param slope selects the slope limit for a dry or submerged cell
/// @return whether movement is allowed, or no result for an on-map building
template <class World, class Type, class Blocked, class Slope>
std::optional<bool> can_occupy(
    const World& world,
    Footprint area,
    const Type& type,
    bool mobile,
    int32_t mode,
    Blocked blocked,
    Slope slope
) {
    if (!area.fits(world, 0))
        return mode == 2;
    if (!mobile)
        return std::nullopt;
    if (mode != 1)
        return true;
    const int32_t sea = world.sea_level;
    for (int32_t row = 0; row < area.depth; ++row)
        for (int32_t column = 0; column < area.width; ++column) {
            const auto index = area.index(world.terrain_width, column, row);
            const auto& plot = world.terrain(index);
            if (blocked(index) || plot.low_height < sea - type.max_water_depth ||
                plot.high_height > sea - type.min_water_depth)
                return false;
            if (plot.high_height - plot.low_height > slope(type, plot.low_height < sea))
                return false;
        }
    return true;
}

/// Limits on the ground under a unit that lands.
struct LandingLimits {
    uint8_t max_slope{};
    int16_t max_water_depth{}, min_water_depth{};
};

/// Tests whether a unit can set down on a footprint.
///
/// Every cell is tested as for a moving footprint, with one slope limit for
/// dry and submerged ground.
///
/// @param world terrain and sea level
/// @param area footprint on the map
/// @param limits water depths and slope limit
/// @param avoids_water whether the unit sets down on dry ground only
/// @param blocked tests the feature, mark and occupants of a plot by its row-major index
/// @return whether every cell is free, or false off the map
template <class World, class Blocked>
bool can_land(
    const World& world, Footprint area, LandingLimits limits, bool avoids_water, Blocked blocked
) {
    constexpr int16_t dry = 0;
    if (avoids_water)
        limits.max_water_depth = std::min(limits.max_water_depth, dry);
    const auto slope = [](const LandingLimits& type, bool) { return type.max_slope; };
    return can_occupy(world, area, limits, true, 1, blocked, slope).value_or(false);
}
} // namespace oa::sim::occupancy_shared

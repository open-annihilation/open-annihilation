// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/spatial_state/cell_classifier.hpp"
#include "oa/sim/spatial_state/movement_footprint.hpp"

#include "oa/sim/occupancy_shared/grading.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::sim::spatial_state {
namespace {

namespace spatial = occupancy_shared;

constexpr spatial::GradeBands movement_bands{3, 3, 1};
constexpr uint8_t steep_grade = 1;

/// Classifies one plot for a movement class.
///
/// @param movement movement class: water depths, slope bands and occupancy tick
/// @param index row-major plot index on the map
/// @param world world holding the plots, units and sea level
/// @return 0 when the plot is blocked, held by a settled ground occupant, outside the water depths or past the maximum slope; 1 when it passes only the maximum slope; otherwise 3
uint8_t classify_plot(const CellClassifier& movement, std::size_t index, const World& world) {
    if (plot_feature_blocks(world, index))
        return 0;
    const auto ground = world.plots[index].ground;
    if (ground != no_unit) {
        if (ground >= world.units.size())
            return 0;
        const auto& occupant = world.units[ground];
        if (!occupant.object_present || occupant.object_tick < movement.occupancy_before_tick)
            return 0;
    }
    const auto sea = static_cast<int32_t>(world.sea_level);
    const auto low = plot_low_height(world, index);
    const auto high = plot_high_height(world, index);
    if (static_cast<int32_t>(low) < sea - movement.max_water_depth ||
        static_cast<int32_t>(high) > sea - movement.min_water_depth)
        return 0;
    const auto slope = static_cast<uint8_t>(high - low);
    const bool underwater = low < world.sea_level;
    if (slope <= (underwater ? movement.bad_water_slope : movement.bad_land_slope))
        return static_cast<uint8_t>(movement_bands.best);
    return slope <= (underwater ? movement.max_water_slope : movement.max_land_slope) ? steep_grade
                                                                                      : uint8_t{0};
}

} // namespace

uint8_t classify_movement_footprint(
    const CellClassifier& movement, int32_t x, int32_t z, const World& world
) noexcept {
    if (x < 0 || z < 0 || movement.footprint_x <= 0 || movement.footprint_z <= 0 ||
        world.terrain_width > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        world.terrain_height > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        uint64_t{static_cast<uint32_t>(x)} + static_cast<uint32_t>(movement.footprint_x) >=
            world.terrain_width ||
        uint64_t{static_cast<uint32_t>(z)} + static_cast<uint32_t>(movement.footprint_z) >=
            world.terrain_height ||
        !plots_cover_map(world))
        return 0;
    return static_cast<uint8_t>(spatial::grade_rectangle(
        world,
        {x, z, movement.footprint_x, movement.footprint_z},
        movement_bands.best,
        [&](int32_t, int32_t, std::size_t index) { return classify_plot(movement, index, world); }
    ));
}

uint8_t
classify_movement_cell(const CellClassifier& movement, int32_t x, int32_t z, const World& world) {
    if (!plots_cover_map(world))
        return 0;
    return static_cast<uint8_t>(spatial::grade_with_border(
        world,
        {x, z, movement.footprint_x, movement.footprint_z},
        movement_bands,
        [&](int32_t, int32_t, std::size_t index) { return classify_plot(movement, index, world); }
    ));
}

uint8_t
classify_movement_plot(const CellClassifier& movement, int32_t x, int32_t z, const World& world) {
    if (x < 0 || z < 0 || x >= static_cast<int32_t>(world.terrain_width) ||
        z >= static_cast<int32_t>(world.terrain_height) || !plots_cover_map(world))
        return 0;
    return classify_plot(
        movement,
        static_cast<std::size_t>(z) * world.terrain_width + static_cast<std::size_t>(x),
        world
    );
}

} // namespace oa::sim::spatial_state

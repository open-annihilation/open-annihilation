// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Puts a recorded placement scene into a World and compares what it left.
#pragma once

#include "oa/sim/feature_runtime.hpp"
#include "placement_scenes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

namespace oa::test {

namespace scenes = oa::sim::features_shared::scenes;

/// Feature types of the recorded scenes, in the scenes' order.
inline std::vector<FeatureDef> scene_features() {
    std::vector<FeatureDef> defs;
    for (const auto& form : scenes::forms) {
        FeatureDef def{};
        def.footprint_x = form.width;
        def.footprint_z = form.depth;
        def.dead_feature = form.dead;
        def.burnt_feature = sim::feature_runtime::no_feature;
        def.reclamate_feature = form.reclaimed;
        def.flags = static_cast<uint16_t>(
            (form.picture ? OA_FEATURE_FLAG_SPRITE : 0) |
            (form.indestructible ? OA_FEATURE_FLAG_INDESTRUCTIBLE : 0) |
            (form.vent ? OA_FEATURE_FLAG_GEOTHERMAL : 0)
        );
        defs.push_back(def);
    }
    return defs;
}

/// Sets a World's map size, plots, feature types and pool to a scene's start.
///
/// @param[in,out] world world whose plots and pool hold at least the scene's
/// @param defs feature types from scene_features
/// @param scene scene to start
inline void start_scene(World& world, std::vector<FeatureDef>& defs, const scenes::Scene& scene) {
    namespace features = sim::feature_runtime;
    world.game.map_width = scenes::map_columns;
    world.game.map_height = scenes::map_rows;
    world.game.sea_level = static_cast<uint8_t>(scene.sea_level);
    world.feature_defs = defs.data();
    world.feature_def_count = static_cast<uint32_t>(defs.size());
    world.game.feature_def_count = static_cast<int32_t>(defs.size());
    for (int32_t z = 0; z < scenes::map_rows; ++z)
        for (int32_t x = 0; x < scenes::map_columns; ++x) {
            MapPlot plot{};
            plot.height = scenes::cell_height(x, z);
            plot.feature = features::no_feature;
            world.plots[z * scenes::map_columns + x] = plot;
        }
    features::init_feature_pool(world);
    for (int32_t slot = 0; slot < scene.taken; ++slot)
        (void)features::alloc_feature_slot(world);
    for (int32_t i = 0; i < scene.records.count; ++i) {
        const auto& from = scenes::record_states[scene.records.first + i];
        auto& to = *features::feature_record(world, from.slot);
        to.model.object = static_cast<oa_ref32>(from.model);
        to.model.position = {from.position[0], from.position[1], from.position[2]};
        to.model.velocity = {from.velocity[0], from.velocity[1], from.velocity[2]};
        for (std::size_t axis = 0; axis < std::size(to.orientation); ++axis)
            to.orientation[axis] = static_cast<int16_t>(from.angles[axis]);
        to.damage = static_cast<uint16_t>(from.damage);
        to.cell_x = static_cast<int16_t>(from.x);
        to.cell_z = static_cast<int16_t>(from.z);
        to.def_index = static_cast<uint16_t>(from.form);
        to.state = static_cast<uint8_t>(from.state);
    }
    for (int32_t i = 0; i < scene.cells.count; ++i) {
        const auto& from = scenes::cell_states[scene.cells.first + i];
        auto& plot = world.plots[from.index];
        plot.feature = from.feature;
        plot.feature_record = from.slot;
        plot.flags = from.flags;
    }
}

/// Compares a World's cells, list heads and records with a scene's end.
///
/// @param world world the step ran on
/// @param scene scene that was run
/// @param models also compare the records' model references
/// @return true when everything the scene recorded matches
inline bool scene_ended(const World& world, const scenes::Scene& scene, bool models) {
    namespace features = sim::feature_runtime;
    int32_t next = scene.cells_after.first;
    const int32_t end = next + scene.cells_after.count;
    for (int32_t index = 0; index < scenes::map_columns * scenes::map_rows; ++index) {
        const auto& plot = world.plots[index];
        scenes::CellState expected{index, features::no_feature, 0, 0};
        if (next < end && scenes::cell_states[next].index == index)
            expected = scenes::cell_states[next++];
        if (plot.feature != expected.feature || plot.feature_record != expected.slot ||
            plot.flags != expected.flags)
            return false;
    }
    using features::FeatureList;
    if (features::feature_list_head(world, FeatureList::active) != scene.heads[0] ||
        features::feature_list_head(world, FeatureList::settled) != scene.heads[1] ||
        features::feature_list_head(world, FeatureList::free_slots) != scene.heads[2])
        return false;
    const auto* expected = scenes::record_states + scene.records_after.first;
    return std::all_of(expected, expected + scene.records_after.count, [&](const auto& want) {
        const auto& record = *features::feature_record(world, want.slot);
        const auto& at = record.model.position;
        const auto& speed = record.model.velocity;
        return record.next == want.next && record.prev == want.prev &&
               (!models || record.model.object == static_cast<oa_ref32>(want.model)) &&
               at.x == want.position[0] && at.y == want.position[1] && at.z == want.position[2] &&
               speed.x == want.velocity[0] && speed.y == want.velocity[1] &&
               speed.z == want.velocity[2] && record.orientation[0] == want.angles[0] &&
               record.orientation[1] == want.angles[1] && record.orientation[2] == want.angles[2] &&
               record.damage == want.damage && record.cell_x == want.x && record.cell_z == want.z &&
               record.def_index == want.form && record.state == want.state;
    });
}

} // namespace oa::test

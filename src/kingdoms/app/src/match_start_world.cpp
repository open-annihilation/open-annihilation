// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start, first part: the map's grid, the movement pools and sight.

#include "match_setup.hpp"

#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::app {

namespace match_calls {

void bind_world(Setup& setup, const formats::tnt::KingdomsMap& map) {
    auto& game = setup.game;
    auto& env = setup.env;
    game.map_tiles_x = static_cast<int32_t>(map.width);
    game.map_tiles_y = static_cast<int32_t>(map.height);
    game.map_pixels_x = game.map_tiles_x * scale;
    game.map_pixels_y = game.map_tiles_y * scale;
    game.sea_level = static_cast<uint8_t>(map.sea_level);
    // These are raw map cells. Feature footprints and movement marks still
    // need the occupancy pass before any unit can be linked to the grid.
    // Each terrain anchor and each mission placement can add at most one site.
    const auto candidates =
        std::count_if(map.feature_cells.begin(), map.feature_cells.end(), [](uint16_t index) {
            return index < formats::tnt::value::kingdoms_feature_index_limit;
        });
    setup.site_samples.resize(static_cast<std::size_t>(candidates) + setup.selected.feature_count);
    setup.starts.storage = setup.start_samples;
    setup.sites.storage = setup.site_samples;
    setup.feature_objects.sites = setup.sites.storage;
    setup.feature_objects.hooks.context = &setup;
    setup.feature_objects.hooks.stamp = [](void* owner, uint32_t cell, uint32_t footprint) {
        auto& active = match(owner);
        auto& samples = active.passability;
        samples.world = active.env.map;
        // Terrain loading can replace both arrays before it places the anchors.
        samples.world.plots = active.feature_objects.plots.data();
        samples.world.features = active.feature_objects.definitions.data();
        sim::movement::sim_stamp_class_grids(active.movement.classes, cell, footprint, samples);
    };
    setup.plots.resize(map.heights.size());
    for (std::size_t i = 0; i < setup.plots.size(); ++i) {
        setup.plots[i].height = map.heights[i];
        setup.plots[i].feature = map.feature_cells[i];
    }
    env.plots = setup.plots;
    env.pools = setup.pools.data();
    env.pool_count = OA_KINGDOMS_PLAYER_COUNT;
    env.draw_state = &setup.clock.generator;
    env.slot_seed = &setup.runtime_seed;
    const auto capacity = static_cast<int32_t>(setup.motions.size());
    for (int32_t i = 0; i < capacity; ++i)
        setup.free_motions[static_cast<std::size_t>(i)] = capacity - i;
    env.motion = {
        setup.motions.data(),
        setup.free_motions.data(),
        capacity,
        capacity,
        setup.paths,
        setup.remote_paths
    };
    env.motion.local_flyers = setup.local_flyers;
    env.motion.remote_flyers = setup.remote_flyers;
    constexpr std::size_t cells_per_word = 4;
    setup.sight_words.resize((map.heights.size() + cells_per_word - 1) / cells_per_word);
    env.sight_words = setup.sight_words.data();
    env.sight_queue = &setup.queue;
    setup.sight.context = &setup;
    setup.sight.make_object = [](void* owner) {
        auto& state = match(owner);
        return state.hooks.effect_slot(owner);
    };
    setup.sight.area_sight = {&setup, setup.sight.make_object};
    env.area_sight = setup.sight.area_sight;
    setup.sight.arm_object = [](void* owner, tick::EffectSlot& blink) {
        auto& active = match(owner);
        const auto& grey = active.ground.tables.gray;
        if (grey.size() < 256)
            records::not_implemented("terrain grey table");
        ui::hud::radar_fill_mapped(
            active.game,
            battle_radar(active, blink),
            active.sight.buffers,
            grey.data(),
            active.radar_images.setup().display
        );
    };
    setup.sight.finish_object = plot_radar;
    setup.hooks.plot_visible = plot_radar;
    setup.sight.buffers.grid = env.sight_words;
    setup.sight.definition = [](void* owner, oa_ref32 id) -> const KingdomsUnitDef* {
        const auto& world = match(owner).env;
        return id < static_cast<uint32_t>(world.def_count) ? &world.defs[id] : nullptr;
    };
    env.sight = &setup.sight;
    setup.seats.available = 1;
    setup.load.points = setup.points;
    setup.load.point_base = 1;
    setup.features.definitions = setup.scenery.features;
    env.map.features = setup.features.definitions.data();
    constexpr std::size_t grid_alignment = 8;
    const auto bytes = (setup.sight_words.size() + grid_alignment - 1) & ~(grid_alignment - 1);
    for (std::size_t i = 0; i < setup.los.size(); ++i) {
        if (!setup.game.players[i].occupied && !setup.selected.seats[i].present &&
            (!setup.chapter || i >= occupied_seats))
            continue;
        setup.los[i].resize(bytes);
        setup.load.grids[i] = setup.los[i];
        setup.sight.buffers.los[i] = setup.los[i].data();
    }
}

} // namespace match_calls

} // namespace oa::kingdoms::app

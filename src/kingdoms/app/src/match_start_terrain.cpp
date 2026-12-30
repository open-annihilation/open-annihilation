// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start, third part: the terrain, its colours and the shroud, and the load
// services that follow them.

#include "match_setup.hpp"

#include "match_terrain.hpp"
#include "menu_controls.hpp"

#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"
#include "oa/kingdoms/ui/console/startup.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>

namespace oa::kingdoms::app {

namespace match_calls {

void bind_terrain(Setup& setup) {
    auto& services = setup.load.services;
    auto& terrain = setup.terrain_hooks;
    terrain.context = &setup;
    terrain.sections = load_sections;
    terrain.pictures = setup.radar_images.access();
    terrain.allocate_picture = [](void* owner, const char* name, uint32_t width, uint32_t height) {
        auto& active = match(owner);
        auto plane = active.radar_images.allocate(name, width, height);
        if (plane.picture && active.chapter && !active.game.minimap) {
            auto* pixels = active.radar_images.access().pixels(*plane.picture);
            std::optional<AssetData> file;
            if (active.last_ground_picture) {
                const auto stem = present::terrain::picture_stem(*active.last_ground_picture);
                file = active.catalogue.files->read_if_present(std::string(stem.data()) + ".jpg");
            }
            ui::hud::prime_chapter_minimap(
                {pixels, static_cast<std::size_t>(width) * height},
                file ? std::span<const uint8_t>{file->bytes} : std::span<const uint8_t>{}
            );
        }
        return plane;
    };
    terrain.missing_service = &setup.load_failure;
    terrain.read = [](void* owner, const char* path) -> std::span<const uint8_t> {
        auto& active = match(owner);
        if (!active.terrain_file || !same_name(active.selected.strings[1], path))
            return {};
        return active.terrain_file->bytes;
    };
    terrain.release = [](void* owner, std::span<const uint8_t>) {
        match(owner).terrain_file.reset();
        poll_network_loading(match(owner));
    };
    terrain.keep_sea = [](void* owner, formats::tnt::Map* map) {
        auto& active = match(owner);
        active.sea_map.reset(map);
        active.sea_palette.clear();
        // The ground palette is 256 colours of four bytes. The sea sample
        // reads the first three of each.
        constexpr std::size_t colours = 256;
        constexpr std::size_t stored_channels = 4;
        constexpr std::size_t kept_channels = 3;
        const auto& stored = active.ground.colours;
        if (stored.size() < colours * stored_channels)
            return;
        active.sea_palette.resize(colours * kept_channels);
        for (std::size_t colour = 0; colour < colours; ++colour) {
            const auto from = colour * stored_channels;
            const auto to = colour * kept_channels;
            active.sea_palette[to] = stored[from];
            active.sea_palette[to + 1] = stored[from + 1];
            active.sea_palette[to + 2] = stored[from + 2];
        }
    };
    terrain.palette = [](void* owner, const char* kingdom) {
        auto& active = match(owner);
        poll_network_loading(active);
        return active.ground.open(*active.catalogue.files, kingdom, 1);
    };
    terrain.grey = [](void* owner, const char* kingdom) {
        auto& active = match(owner);
        return active.ground.open_table(
            *active.catalogue.files,
            kingdom,
            ".gry",
            &palettes::TableFiles::gray,
            &palettes::TableSet::gray
        );
    };
    auto& colours = terrain.feature_colours;
    colours.context = &setup;
    colours.palette = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open(*active.catalogue.files, stem, 2);
    };
    colours.shade = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".shd",
            &palettes::TableFiles::shade,
            &palettes::TableSet::shade
        );
    };
    colours.blue = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".blu",
            &palettes::TableFiles::blue,
            &palettes::TableSet::blue
        );
    };
    colours.alpha = [](void* owner, const char* stem) {
        auto& active = match(owner);
        return active.scenery_colours.open_table(
            *active.catalogue.files,
            stem,
            ".alp",
            &palettes::TableFiles::alpha,
            &palettes::TableSet::alpha
        );
    };
    // This match uses the software renderer. Its shroud query selects cell quads.
    auto& shroud = terrain.shroud_device;
    shroud.context = &setup;
    shroud.manager = [](void* owner) -> void* { return &match(owner).software->access; };
    shroud.lock = [](void* owner, void* manager) -> void* {
        static_cast<std::recursive_mutex*>(manager)->lock();
        return &match(owner).renderer_query;
    };
    shroud.unlock = [](void*, void* manager) {
        static_cast<std::recursive_mutex*>(manager)->unlock();
    };
    shroud.query = [](void*, void* device, int32_t selector) {
        return (*static_cast<Setup::RendererQuery*>(device))(selector);
    };
    shroud.set_primitive = [](void* owner, void*, int32_t kind) {
        match(owner).software->backend.set_state(kind);
    };
    shroud.draw = [](void* owner, void*, uint32_t, const sim::visibility::ShroudCorner* corners) {
        present::core::HandlerQuad quad{};
        for (size_t i = 0; i < quad.size(); ++i)
            quad[i] = std::bit_cast<KingdomsDrawVertex>(corners[i]);
        match(owner).software->submit(0, quad, present::scene::QuadList::shroud);
    };
    shroud.side_index = [](void* owner, oa_ref32 slot) -> uint8_t {
        return player_info(owner, slot)->side;
    };
    services.load_terrain = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
        active.sound_names.clear();
        for (int32_t i = 0; i < active.sounds.count; ++i)
            active.sound_names.push_back(active.sounds.classes[i].name);
        defs::reset(&active.feature_weapons);
        active.map_features.sources = {
            .sides = active.game.sides,
            .side_count = active.game.side_count,
            .sound_classes = active.sound_names.data(),
            .sound_class_count = active.sounds.count,
            .host = &active.feature_host
        };
        // Water waves and feature facing roll on the stream that loads the map.
        // It starts at the tick stream's starting value, so those rolls leave
        // the shared match generator and the tick stream where they are.
        active.load_seed = active.runtime_seed;
        if (!load_match_terrain(
                active.selected,
                active.chapter
                    ? std::span<const sim::features::MissionFeature>(active.chapter->features)
                    : std::span<const sim::features::MissionFeature>{},
                active.map_features,
                active.queue,
                active.load_seed,
                active.terrain,
                active.terrain_hooks,
                active.map_side
            ) &&
            active.load_failure.empty())
            active.load_failure = "read_match_terrain";
        if (active.load_failure.empty())
            bind_terrain_picture(active);
        active.sites.count = static_cast<int32_t>(active.feature_objects.site_count);
        // The terrain load can resize the plot, sight and definition arrays.
        active.env.map.features = active.shot_env.features = active.features.definitions.data();
        active.env.plots = active.shot_env.plots = active.plots;
        active.env.map.plots = active.plots.data();
        active.env.map.unit_grid = active.env.map.world_grid = active.terrain.buckets.data();
        active.env.map.off_map_cell = &active.terrain.outside;
        // Each sight cell samples the projected pair for a two-by-two terrain block.
        active.env.height_bytes = active.sight.buffers.heights =
            reinterpret_cast<const uint8_t*>(active.terrain.heights.data());
        active.env.map.sight_words = active.env.sight_words = active.sight.buffers.grid =
            active.sight_words.data();
    };
    services.create_search = [](void* owner) {
        auto& active = match(owner);
        constexpr std::size_t cell_alignment = 8;
        constexpr std::size_t cells_per_group = 256;
        const auto count = (active.plots.size() + cell_alignment - 1) & ~(cell_alignment - 1);
        active.search_cells.resize(count);
        active.touched.resize((count + cells_per_group - 1) / cells_per_group);
        active.searches.cells = active.search_cells;
        active.searches.touched = active.touched;
        active.status.caller.counts = active.active_paths;
        active.status.caller.active_counts = active.active_paths;
        sim::movement::sim_alloc_ai_search(
            active.game, &active.search, active.searches, active.active_paths
        );
        bind_seat_search(active);
    };
    services.register_commands = [](void* owner) {
        auto& active = match(owner);
        ui::console::register_unit_commands(
            active.commands.state.table, active.keys, *active.catalogue.files
        );
        bind_battle_commands(active);
    };
    services.register_startup = [](void* owner) {
        auto& active = match(owner);
        auto& state = active.commands.state;
        state.units = &active.env;
        state.match = &active.rules;
        state.console_settings = &active.console_settings;
        state.pools = active.pools;
        ui::console::core_register_startup_hooks(active.commands);
        bind_stats_command(active);
        bind_full_map_option(active);
        bind_player_options(active);
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app

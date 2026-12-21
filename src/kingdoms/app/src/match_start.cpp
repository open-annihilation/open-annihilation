// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start: binding the map, the load services, sight, the terrain, the
// scripts and the drawing to the simulation.

#include "match_setup.hpp"

#include "oa/kingdoms/netgame/lobby/seats.hpp"

namespace oa::kingdoms::app {

namespace match_calls {

void bind_start(Setup& setup, const formats::tnt::KingdomsMap& map) {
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
    auto& services = setup.load.services;
    services.context = &setup;
    services.clear_messages = [](void* owner) {
        ui::console::clear_message_ring(match(owner).game);
    };
    services.load_textures = [](void* owner) {
        auto& active = match(owner);
        present::model::render_load_logo_textures(
            active.game, active.textures, *active.catalogue.files
        );
    };
    services.open_features = [](void* owner) {
        auto& active = match(owner);
        features::net_list_feature_files(*active.catalogue.files, active.feature_files);
        active.feature_file_count = active.feature_files.documents.size();
    };
    services.load_movement = [](void* owner) {
        auto& active = match(owner);
        auto& catalogue = active.catalogue;
        auto& resources = active.active_types;
        data::defs_canbuild::MatchDefinitions tables{
            *catalogue.files,
            active.movement,
            active.types,
            catalogue.definitions,
            active.snapshot,
            resources.menus,
            resources.products,
            catalogue.context,
            active.rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard
        };
        // Sight reads the definition height before placement binds the script.
        if (!tables.delay_scripts) {
            tables.context.model_context = &active.scripts;
            tables.context.load_model = [](void* context, KingdomsUnitDef& def) {
                auto& scripts = *static_cast<sim::script::UnitScripts*>(context);
                (void)sim::script::unit_model(def, def.unitname, scripts.hooks);
            };
        }
        if (!resources.load(
                active.game, tables, active.scripts, active.window_width, active.window_height
            )) {
            active.load_failure = "tdf_load_moveinfo_and_canbuild";
            return;
        }
        publish_types(active);
        const auto category = [&](const std::string& name) {
            int32_t index{};
            audio::sound::audio_store_sound_category(active.sounds, name.c_str(), index);
            return static_cast<uint32_t>(index);
        };
        const auto wave = [&](const std::string& name) -> uint16_t {
            return name.empty() ? OA_KINGDOMS_SOUND_NONE
                                : static_cast<uint16_t>(register_match_sound(owner, name.c_str()));
        };
        for (size_t i = 0; i < active.types.weapons.size(); ++i) {
            const auto& assets = active.types.weapons[i].assets;
            auto& weapon = active.weapons.at(i + 1);
            weapon.sound_start = wave(assets.sound_start);
            weapon.sound_water = wave(assets.sound_water);
            weapon.sound_hit = wave(assets.sound_hit);
            weapon.sound_hit_class = category(assets.sound_hit_class);
        }
        // Load unit remains before the replacement walk links their later stages.
        // The same feature may already have been named by the terrain or mission.
        const auto remains = [&](const std::string& name) -> uint16_t {
            return name.empty()
                       ? OA_KINGDOMS_NO_FEATURE
                       : sim::features::sim_ensure_feature_def(active.features, name.c_str());
        };
        for (int32_t id = 1; id < active.env.def_count; ++id) {
            auto& def = active.definitions.at(static_cast<size_t>(id));
            const auto& type = active.types.units.at(static_cast<size_t>(id));
            const auto& assets = type.assets;
            base::text::copy_terminated(
                def.name, data::languages::translate(&active.battle_labels, type.def.name)
            );
            def.sound_class = category(assets.sound_class);
            // The idle pass reads this byte as an order index. A name that is
            // not in the order table stays zero and queues nothing.
            def.mission = active.labels.find(assets.mission.c_str());
            def.corpse = remains(assets.corpse);
            def.stone = remains(assets.stone);
            def.frozen = remains(assets.frozen);
        }
        if (active.chapter) {
            auto& lists = active.chapter->build_lists;
            lists.resize(static_cast<size_t>(active.env.def_count));
            for (size_t id = 0; id < lists.size(); ++id) {
                const auto& def = active.env.defs[id];
                if (static_cast<int32_t>(def.build_list_a) <= 0)
                    continue;
                const auto start = def.build_list_b - 1u;
                if (start > resources.products.size() ||
                    def.build_list_a > resources.products.size() - start)
                    records::not_implemented("mission build list bounds");
                // The menu uses unsigned type ids. Mission text compares their signed low words.
                lists[id] = {
                    reinterpret_cast<const int16_t*>(resources.products.data() + start),
                    def.build_list_a
                };
            }
            active.load.script_hooks.owner.build_lists = lists;
        }
    };
    setup.load.pending_wrecks = setup.wreck_queue;
    setup.load.wreck.context = &setup;
    setup.load.wreck.select = [](void* owner, const KingdomsFeature& feature) -> oa_ref32 {
        auto& active = match(owner);
        active.wreck_section = features::feature_section(active.feature_files, feature);
        return active.wreck_section ? 1 : 0;
    };
    setup.load.wreck.read = [](void* owner,
                               oa_ref32 section,
                               std::span<char> text,
                               const char* key,
                               const char* fallback) -> int32_t {
        return formats::tdf::get_string(
            section ? match(owner).wreck_section : nullptr, key, text.data(), text.size(), fallback
        );
    };
    services.close_features = [](void* owner) {
        auto& active = match(owner);
        // Loading either replacement can grow the definition table.
        active.env.map.features = active.shot_env.features = active.features.definitions.data();
        active.wreck_section = nullptr;
        features::release_feature_files(active.feature_files);
    };
    services.latch_samples = [](void* owner) {
        auto& active = match(owner);
        sim::movement::sim_latch_sample_heads(active.starts, active.sites);
    };
    services.create_emitters = [](void* owner) {
        auto& active = match(owner);
        auto& pictures = active.animations;
        const auto& files = *active.catalogue.files;
        active.software->load_effect_textures(active.game);
        active.game.fx_flame = animation(active, "flame", "flame");
        active.game.fx_blue_fire = animation(active, "BlueFire", "BlueFire");
        active.game.fx_diesel_flame = animation(active, "DieselFlame", "DieselFlame");
        const auto death = pictures.open_gaf(files, "deathmagic", active.game.fx_pcx);
        active.game.fx_purpledeath = active.game.fx_purpledeath_b =
            pictures.find(death, "purpledeath");
        active.game.fx_pillar =
            pictures.find(pictures.open_taf(files, "pillaroflight"), "pillaroflight");
        active.game.fx_mindspin = animation(active, "mindspin", "mindspin");
        const auto transfer = pictures.open_gaf(files, "transportfx", active.game.fx_pcx);
        active.game.fx_transswirl = pictures.find(transfer, "transswirl");
        for (auto art :
             {active.game.fx_purpledeath_b,
              active.game.fx_pillar,
              active.game.fx_mindspin,
              active.game.fx_transswirl}) {
            auto* flags = pictures.repeat_flags(art);
            if (!flags)
                records::not_implemented("piece effect sequence");
            set_feature_mode(*flags, 0);
        }
        effects::create_smoke_and_spray_emitters(
            active.spray,
            active.emitters,
            active.game,
            *active.catalogue.files,
            active.animations,
            0
        );
    };
    services.clear_effects = [](void* owner) {
        effects::render_clear_effects_while_loading(match(owner).world_sprites);
    };
    services.create_manager = [](void* owner) {
        auto storage = std::make_unique<effects::EffectStorage>();
        storage->pool_base = effect_pool_base;
        storage->cache_base = storage->pool_base + sizeof(storage->pool);
        auto& active = match(owner);
        effects::render_create_effect_manager(active.world_effects, std::move(storage));
        active.battle.sight.effects = &active.world_effects.manager->pool.effects;
    };
    services.load_explosions = [](void* owner) {
        auto& active = match(owner);
        static_cast<void>(data::defs_effects::tdf_load_explosions(
            *active.catalogue.files, active.explosions, active.animations
        ));
    };
    setup.audio_hooks.context = &setup;
    setup.audio_hooks.find_sound = [](void* owner, const char* name) -> int32_t {
        auto& world = match(owner).game;
        if (world.sound_count < 0 || world.sound_count > OA_KINGDOMS_SOUND_SLOT_COUNT)
            records::not_implemented("sound count");
        return oa::audio::game_audio::find_sound_key(
            {world.sound_key, static_cast<size_t>(world.sound_count)}, name
        );
    };
    setup.audio_hooks.register_sound = register_match_sound;
    setup.audio_hooks.play_sample = [](void* owner,
                                       uint32_t sample,
                                       int32_t volume,
                                       int32_t priority,
                                       int32_t pan,
                                       uint8_t repeat) {
        return match(owner).sound_device->play(sample, volume, priority, pan, repeat);
    };
    services.load_sounds = [](void* owner) {
        auto& active = match(owner);
        data::defs_sounds::load_sound_classes(
            *active.catalogue.files, active.sounds, match_sounds(active)
        );
        int32_t largest = 0;
        for (int32_t i = 0; i < active.sounds.count; ++i) {
            const auto& group = active.sounds.classes[i];
            for (int32_t j = 0; j < group.pool_count; ++j)
                largest = std::max(largest, group.pools[j].count);
        }
        active.sound_weights.resize(static_cast<std::size_t>(largest));
    };
    setup.hooks.prune_effects = [](void* owner) {
        auto& active = match(owner);
        scenario::mission_state::render_forward_effect_prune(
            active.game, active.seats, active.effect_steps
        );
    };
    setup.hooks.step_smoke = [](void* owner) {
        auto& active = match(owner);
        effects::ParticleHooks smoke{};
        smoke.context = owner;
        smoke.step = [](void* context, oa_ref32 emitter) -> uint8_t {
            auto& state = match(context);
            if (!emitter || emitter != state.spray.smoke)
                records::not_implemented("smoke emitter");
            return advance_smoke(state, state.emitters);
        };
        (void)effects::render_step_smoke_emitter(active.spray, smoke);
    };
    setup.hooks.effect_slot = [](void* owner) -> tick::EffectSlot* {
        auto* display = ui::hud::render_effect_singleton(match(owner).battle_map);
        return display ? &display->blink : nullptr;
    };
    auto& renderer = setup.radar_device;
    bind_radar_textures(setup, renderer);
    setup.radar_images.connect(renderer, setup.terrain.tile_set);
    setup.radar_load.context = &setup;
    setup.radar_load.rectangles = [](void* owner, ui::hud::Radar& radar) {
        auto& state = match(owner);
        ui::hud::render_radar_rectangles(
            state.game,
            radar,
            state.window_width,
            state.window_height,
            state.radar_images.setup().draw
        );
    };
    setup.radar_load.pictures = [](void* owner, ui::hud::Radar& radar) {
        auto& state = match(owner);
        ui::hud::render_size_radar_pictures(state.game, radar, state.radar_images.setup());
    };
    setup.radar_load.load = [](void* owner, std::string_view name) -> oa_ref32 {
        auto& active = match(owner);
        auto file = active.catalogue.files->load_file_contents(std::string(name));
        return file ? active.radar_images.open_blips(std::move(*file)) : 0;
    };
    setup.radar_load.find = [](void* owner, oa_ref32 archive, std::string_view name) -> oa_ref32 {
        if (!archive)
            return 0;
        const auto& entries = match(owner).radar_images.blips().sequences;
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (same_archive_file_name(entries[i].name, name))
                return static_cast<oa_ref32>(i + 1);
        return 0;
    };
    services.load_blips = [](void* owner, tick::EffectSlot& blink) {
        auto& active = match(owner);
        if (!active.battle_map || &active.battle_map->blink != &blink)
            records::not_implemented("battle map");
        if (!active.radar_images.ready()) {
            active.radar_load.rectangles(owner, *active.battle_map);
            active.load_failure = "radar_renderer";
            return;
        }
        ui::hud::render_load_radar_blips(*active.battle_map, active.radar_load);
    };
    auto& terrain = setup.terrain_hooks;
    terrain.context = &setup;
    terrain.sections = load_sections;
    terrain.pictures = setup.radar_images.access();
    terrain.allocate_picture = [](void* owner, const char* name, uint32_t width, uint32_t height) {
        return match(owner).radar_images.allocate(name, width, height);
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
    };
    terrain.palette = [](void* owner, const char* kingdom) {
        auto& active = match(owner);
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
        match(owner).software->submit(0, quad, true);
    };
    shroud.side_index = [](void* owner, oa_ref32 slot) -> uint8_t {
        return player_info(owner, slot)->side;
    };
    services.load_terrain = [](void* owner) {
        auto& active = match(owner);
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
    };
    services.register_startup = [](void* owner) {
        auto& active = match(owner);
        auto& state = active.commands.state;
        state.units = &active.env;
        state.match = &active.rules;
        state.pools = active.pools;
        ui::console::core_register_startup_hooks(active.commands);
    };
    setup.load.grid_hooks.context = &setup;
    setup.load.grid_hooks.init_seat_orders = start_orders;
    setup.load.grid_hooks.fill_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        auto& data = active.knowledge[seat].emplace(open_match_seat_picture(
            active.game,
            seat,
            active.build_pictures,
            active.picture_storage[seat],
            active.pools[seat],
            active.definitions,
            active.weapons,
            active.clock.generator
        ));
        const auto& player = active.game.players[seat];
        active.seat_data[seat] = &data;
        active.status.pictures[seat] = data.picture;
        data.owned = seat_units(owner, player);
        data.pool_units = {active.env.units, active.env.map.units_end};
        data.sight.context = owner;
        data.sight.owner = [](void* context, const KingdomsUnit& unit) -> const KingdomsPlayer* {
            return unit_owner(context, unit);
        };
        data.sight.definition = unit_definition;
        data.sight.visible = unit_in_sight;
    };
    setup.load.grid_hooks.release_build_picture = [](void* owner, uint8_t seat) {
        auto& active = match(owner);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("build picture seat");
        sim::orders::close_seat_picture(seat, active.build_pictures.data());
        active.status.pictures[seat] = nullptr;
        active.seat_data[seat] = nullptr;
        active.knowledge[seat].reset();
        active.picture_storage[seat] = {};
    };
    setup.load.grid_hooks.alloc_squads = [](void* owner, KingdomsPlayer& player) {
        const auto seat = player.index;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad table");
        auto& state = match(owner);
        // Mirrored units receive hits too, but their seat has no local order table.
        auto& reactions = state.builders.at(seat).squad;
        reactions.context = owner;
        reactions.unit_definition = unit_definition;
        reactions.unit_owner = unit_owner;
        reactions.pieces = &state.pieces;
        reactions.notify_unit = state.activity.walk_callbacks;
        auto& lists = state.members.at(seat);
        for (size_t i = 0; i < lists.size(); ++i) {
            const size_t start = (seat * lists.size() + i) * Setup::member_capacity;
            lists[i].base = static_cast<oa_ref32>(1 + start * sizeof(oa_ref32));
            lists[i].units = std::span(state.member_slots).subspan(start, Setup::member_capacity);
        }
        sim::ai::knowledge::sim_alloc_squads(
            player,
            seat + 1u,
            static_cast<oa_ref32>(1 + seat * sizeof(squads::SquadTable)),
            match(owner).squads[seat]
        );
    };
    env.map.game = &game;
    env.map.motions = env.motion.blocks;
    env.map.motion_count = env.motion.capacity;
    env.map.plots = setup.plots.data();
    env.map.units = env.units;
    env.map.units_end = env.units + env.unit_count - 1;
    env.map.definitions = env.defs;
    env.map.definition_count = env.def_count;
    env.map.sight_words = env.sight_words;
    env.map.random_state = env.draw_state;
    env.calls.context = &setup;
    env.settle.context = &setup;
    env.settle.settle_pieces = [](void* owner, KingdomsUnit& actor) {
        auto& active = match(owner);
        auto& scripts = active.scripts;
        if (actor.def >= scripts.definitions.size())
            records::not_implemented("unit definition");
        auto& def = scripts.definitions[actor.def];
        char name[sim::script::script_title_bytes]{};
        std::memcpy(name, def.unitname, sizeof def.unitname);
        const auto root = sim::script::unit_model(def, name, scripts.hooks);
        const auto corners = active.geometry.models.at(root).selection_corners();
        if (!corners)
            return;
        sim::map::map_settle_pieces(
            active.game,
            active.env.plots,
            actor,
            def,
            *corners,
            actor.motion ? &active.motions.at(actor.motion - 1) : nullptr,
            owner,
            [](void* context) { return display_clock(match(context)); }
        );
    };
    env.calls.notify_placed = [](void* owner, KingdomsUnit&) {
        // Plain and COB maps do nothing at placement. The unit walk sends
        // UnitCreated after the unit script runs, even for reinforcements
        // spawned by a map command that is still on the script stack.
        const auto kind = match(owner).script.kind;
        if (kind != scenario::MapScriptKind::plain && kind != scenario::MapScriptKind::cob)
            records::not_implemented("scenario unit placement");
    };
    env.calls.notify_removed = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (state.game.hover_unit == unit.slot_index)
            state.game.hover_unit = 0;
        if (state.script.kind == scenario::MapScriptKind::cob)
            map_script::sim_script_unit_destroyed(
                state.script.holder, unit, state.load.script_hooks.owner
            );
        else if (state.script.kind != scenario::MapScriptKind::plain)
            records::not_implemented("scripted map unit removal");
    };
    env.calls.mission_placed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot3(state.end.lists, unit, state.end_hooks);
    };
    env.calls.mission_removed = [](void* owner, KingdomsGame& game, KingdomsUnit& unit) {
        auto& state = match(owner);
        if (game.mission_end != 1)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot1(state.end.lists, unit, state.end_hooks);
    };
    env.calls.assign_squad = [](void* owner, KingdomsUnit& unit, int32_t which) {
        auto& state = match(owner);
        const auto seat = unit.seat_byte;
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            records::not_implemented("squad seat");
        const auto reference = match_unit_ref(state, unit);
        squads::sim_assign_unit_squad(
            unit,
            reference,
            which,
            state.game,
            state.game.players[seat],
            state.squads[seat],
            state.members[seat],
            unit.motion ? &state.motions.at(unit.motion - 1) : nullptr,
            {owner, [](void* context, oa_ref32 ref) {
                 // A navigator in the air, or of another machine's unit, keeps no mark.
                 auto& paths = match(context).paths;
                 if (ref > paths.size())
                     return;
                 auto& nav = paths.at(ref - 1);
                 if (nav.kind == sim::movement::navigator_kind_waypoint_path)
                     nav.flags |= sim::movement::path_mark_changed;
             }}
        );
    };
    setup.session.hooks.context = &setup;
    setup.session.hooks.chat =
        [](void* owner, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
            char line[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
            base::text::copy_terminated(line, text);
            const auto& pieces = match(owner).pieces.hooks;
            pieces.post_text(pieces.context, line, channel, flags, seat);
        };
    setup.session.hooks.team =
        [](void* owner, KingdomsPlayer& receiver, uint8_t sender, uint8_t value) {
            auto& state = match(owner);
            records::net_handle_directed_byte(state.session, receiver, sender, value);
            *state.report << "Sight from seat " << +sender << (value ? " shared" : " withheld")
                          << " at tick " << state.game.sim_tick << ".\n";
        };
    setup.session.hooks.speed = [](void* owner, uint8_t speed, int32_t send) {
        auto& state = match(owner);
        records::net_send_speed(state.delivery, state.speed, speed, send != 0, speed_hooks(state));
    };
    setup.session.hooks.finish = [](void* owner, uint8_t seat, bool victory) {
        auto& state = match(owner);
        if (victory)
            netgame::match_status::net_mark_respawn_wait(state.game, seat, state.status.finish);
        else
            netgame::match_status::net_clear_respawn_wait(state.game, seat, state.status.finish);
    };
    setup.session.hooks.builder =
        [](void* owner, KingdomsUnit* source, KingdomsUnit& subject, int32_t mode) {
            complete_product(owner, source, &subject, mode);
        };
    setup.session.hooks.broadcast =
        [](void* owner, uint32_t from, std::span<const uint8_t> bytes, records::Delivery mode) {
            auto& delivery = match(owner).delivery;
            if (mode == records::Delivery::unguaranteed)
                return records::net_broadcast_unguaranteed(delivery, from, bytes);
            return records::net_broadcast_record(delivery, from, bytes);
        };
    env.calls.send_unit_spawn = [](void* owner, KingdomsUnit& unit) {
        records::net_send_unit_spawn(match(owner).session, unit);
    };
    env.calls.send_build_complete = [](void* owner, KingdomsUnit& unit, KingdomsUnit& subject) {
        records::net_send_build_complete(match(owner).session, unit, subject);
    };
    map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    script.context = &setup;
    script.units = &env;
    script.convert_unit = convert_unit;
    setup.session.hooks.convert = receive_unit;
    script.sight_buffers = &setup.sight.buffers;
    script.finish_starts = [](void* owner, int32_t event, int32_t routes) {
        auto& state = match(owner);
        (void)netgame::match_status::net_submit_match_report(
            state.reports, event, static_cast<uint8_t>(routes), {}
        );
    };
    script.set_view = [](void* owner, int32_t x, int32_t y, int32_t glide) {
        auto& state = match(owner);
        present::view::render_set_view_or_target(state.game, x, y, glide, state.view_radar);
    };
    setup.view_radar = {&setup, [](void* context, const KingdomsGame& current) {
                            auto* widget =
                                ui::hud::render_effect_singleton(match(context).battle_map);
                            if (!widget)
                                records::not_implemented("battle map");
                            ui::hud::render_project_view_to_widget(current, *widget);
                            auto& state = match(context);
                            auto& panel = widget->blink.panel;
                            const auto& radar_camera = present::live::camera_or_classic(
                                state.picture ? &state.picture->live_camera : nullptr
                            );
                            const auto& radar_area = state.play_area;
                            if (present::live::turn_radar(
                                    radar_camera,
                                    current.view_x,
                                    current.view_y,
                                    present::live::edge_span(radar_area.x1, radar_area.x2),
                                    present::live::edge_span(radar_area.y1, radar_area.y2),
                                    panel.map_width,
                                    panel.map_height,
                                    static_cast<int32_t>(current.screen_div_x),
                                    static_cast<int32_t>(current.screen_div_y),
                                    panel.x,
                                    panel.y,
                                    panel.inset_x,
                                    panel.inset_y,
                                    &panel.camera_x,
                                    &panel.camera_y,
                                    &panel.camera_width,
                                    &panel.camera_height,
                                    [&](int32_t pixel_x, int32_t pixel_z) {
                                        return battle_height(state, MapPixel{pixel_x, pixel_z});
                                    }
                                )) {
                            }
                        }};
    setup.hooks.chase_focus = [](void* owner) {
        auto& state = match(owner);
        const int32_t x = state.game.view_x;
        const int32_t y = state.game.view_y;
        const bool tracking = state.game.focus_unit != 0;
        present::view::render_chase_focus(
            state.game, state.slots, state.shots.shots, state.runtime_seed, state.view_radar
        );
        if (tracking && (x != state.game.view_x || y != state.game.view_y))
            *state.report << "Followed view to " << state.game.view_x << ',' << state.game.view_y
                          << " at tick " << state.game.sim_tick << ".\n";
    };
    script.sound_gap = [](void* owner, const KingdomsGame&) {
        return audio::sound::audio_available_voices(match(owner).sound_device->mixer);
    };
    script.marker_point =
        [](void* owner, const KingdomsGame&, sim::map::CellPoint& point, int32_t index) {
            return scenario::sim_marker_point(match(owner).markers, point, index);
        };
    script.player_info = [](void* owner, const KingdomsPlayer& seat) -> const KingdomsPlayerInfo* {
        return player_info(owner, seat.player_info);
    };
    script.type_id = [](void* owner, const char* name) -> uint32_t {
        const auto* type = defs::find_by_unitname(&match(owner).types, name);
        return type ? type->def.id : 0;
    };
    script.unit_def = [](void* owner, const KingdomsUnit& unit) {
        const auto& sight = match(owner).sight;
        return sight.definition(owner, unit.def);
    };

    auto& named = setup.named_build;
    named.context = &setup;
    named.unit_definition = unit_definition;
    named.init_goal = flight_point;
    named.attach_goal = attach_flight_goal;
    named.set_goal_limit = [](void*, void* bytes, uint16_t radius) {
        sim::orders::air_goal_set_arrival_radius(
            *static_cast<sim::orders::OrderTarget*>(bytes), static_cast<int16_t>(radius)
        );
    };
    named.type_id = [](void* owner, const char* name) {
        const auto& lookup = match(owner).load.script_hooks.owner;
        return static_cast<uint16_t>(lookup.type_id(lookup.context, name));
    };
    setup.alerts.context = &setup;
    setup.alerts.definition = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef& {
        const auto& match_state = match(context);
        return *match_state.sight.definition(context, ref);
    };
    setup.alerts.side = [](void* context, oa_ref32 ref) -> const KingdomsSide& {
        auto& game = match(context).game;
        if (!ref || ref > static_cast<uint32_t>(game.side_count))
            records::not_implemented("unit side");
        return game.sides[ref - 1];
    };
    setup.alerts.named =
        [](void* owner, const char* name, int32_t priority, uint8_t repeat, int32_t volume) {
            match(owner).named_build.play_build_sound(owner, name, priority, repeat, volume);
        };
    named.play_build_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto playback = match_playback(match(owner));
            static_cast<void>(audio::sound::audio_play_named_sound(
                playback, name, priority, static_cast<uint32_t>(repeat), volume
            ));
        };

    script.play_named_sound = named.play_build_sound;
    bind_profile(setup);
    auto& allies = setup.load.allies;
    allies.context = &setup;
    allies.seats = {&setup, player_info};
    allies.setup_for = [](void* owner, KingdomsGame& session, int32_t index) {
        auto& copy = match(owner).seat_setup;
        copy = std::bit_cast<KingdomsNetPlayerSetup>(
            *player_info(owner, session.players[index].player_info)
        );
        return &copy;
    };
    allies.next_allied_seat = [](void* owner, int32_t seat, int32_t start) {
        auto& active = match(owner);
        return sim::core::remote::sim_next_allied_seat(
            active.game, seat, start, active.load.allies.seats
        );
    };
    bind_class_paths(setup);
    setup.start = {
        .settings = &setup.rules,
        .mission = &setup.load,
        .sight = script.sight_buffers,
        .sight_queue = env.sight_queue,
        .sight_hooks = env.sight,
        .classes = setup.movement.classes,
        .path_hooks = &setup.path_hooks,
        .units = &env,
        .missing_service = &setup.load_failure
    };
    auto& hooks = setup.hooks;
    hooks.context = &setup;
    hooks.seconds = elapsed;
    if (setup.room) {
        hooks.send_ping = [](void* owner) { match(owner).room->send_ping(); };
        hooks.sync_object = [](void* owner, int32_t force) {
            auto& active = match(owner);
            // Channel deadlines follow the display even when the match clock stops.
            const auto now =
                video::video_scale_display_clock(active.display, active.status.finish.clock);
            if (active.load_failure.empty() && !active.room->flush(now, force != 0))
                active.load_failure = "network channel flush";
        };
        hooks.dispatch_records = [](void* owner) {
            auto& active = match(owner);
            if (!active.load_failure.empty())
                return;
            auto& victory = current_victory(active);
            const auto seats = victory_seats(active);
            if (!active.room->dispatch(
                    active.rules,
                    owner_stream(active),
                    active.session,
                    {victory, active.selected.header, seats, {}},
                    active.clock.lock_step ? LanPace::locked : LanPace::live
                ))
                active.load_failure = "network state dispatch";
        };
    } else if (setup.recorded)
        bind_playback(setup);
    hooks.scan_units = [](void* owner) { match(owner).formations.scan(); };
    hooks.virtual_slot = [](void* owner) {
        auto& state = match(owner);
        auto* machine =
            state.chapter && state.chapter->owner ? &state.chapter->owner->machine : nullptr;
        if (!tick_skirmish_map(state.script, machine)) {
            if (state.chapter && state.chapter->command_error)
                records::not_implemented(state.chapter->command_error);
            records::not_implemented("scripted map tick");
        }
        if (state.chapter)
            ++state.chapter->map_ticks;
    };
    hooks.advance_messages = [](void* owner) {
        auto& state = match(owner);
        const auto options = std::bit_cast<ui::frontend::messages::InterfaceSettings>(state.speed);
        static_cast<void>(records::net_advance_message_ring(
            state.game, static_cast<uint32_t>(options.text_scroll_time)
        ));
    };
    hooks.sample_tick = [](void* owner) {
        auto& state = match(owner);
        if (state.trace_failed)
            return;
        const bool first = state.sampled == 0;
        if (first && !state.trace_path.empty())
            state.trace.open(state.trace_path, std::ios::binary);
        // The seat modulus sets the active pool, including its spare slot.
        // The backing store also has room for larger missions.
        const TickSample sample{
            state.game,
            std::span(state.slots).first(static_cast<size_t>(state.env.unit_count)),
            state.pools,
            state.shots,
            state.clock.generator,
            state.runtime_seed
        };
        state.trace_failed = !write_match_tick(
            sample,
            state.clock.match_seed,
            first,
            state.trace_path.empty() ? nullptr : &state.trace,
            *state.report
        );
        ++state.sampled;
    };
    setup.world_effects.pictures.context = &setup;
    setup.world_effects.pictures.draw = [](void* owner,
                                           const formats::gaf::Frame* frame,
                                           int32_t x,
                                           int32_t y,
                                           uint8_t shadow,
                                           int32_t fade,
                                           uint32_t alpha) {
        draw_world_frame(match(owner), frame, {x, y}, {}, shadow, fade, alpha);
    };
    setup.world_effects.pictures.standing =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_world_frame(match(owner), frame, {x, y}, elevation);
        };
    setup.world_effects.pictures.blended =
        [](void* owner, const formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t elevation) {
            draw_effect(match(owner), frame, {x, y}, elevation, 1, 0, 0, true);
        };
    setup.world_effects.pictures.sequence = [](void* owner,
                                               oa_ref32 slot) -> const formats::gaf::Sequence& {
        const auto* picture = match(owner).animations.sequence(slot);
        if (!picture)
            records::not_implemented("world sprite sequence");
        return *picture;
    };
    setup.world_effects.hooks.context = &setup;
    setup.world_effects.hooks.column =
        [](void*, const sim::map::CellPoint& point, int32_t size, int32_t duration, int32_t layer) {
            units::sim_effect_column(point, size, duration, layer);
        };
    setup.world_effects.hooks.settle = [](void* owner, effects::EffectPool& pool) {
        auto& state = match(owner);
        auto& cache = state.world_effects.manager->cache;
        sim::script::calls::FlyingHooks flight{};
        flight.context = owner;
        flight.step_emitter = [](void* context, oa_ref32 emitter) {
            return step_spray(match(context), emitter);
        };
        flight.drop_emitter = [](void* context, oa_ref32 emitter, uint8_t) {
            release_spray(match(context), emitter);
            return emitter;
        };
        flight.effect = [](void* context,
                           effects::EffectPool&,
                           const sim::map::CellPoint& point,
                           int32_t kind,
                           int32_t light) {
            auto& world = match(context).world_effects;
            effects::render_spawn_world_effect(*world.manager, world, point, kind, light);
        };
        flight.free_surface = [](void* context, KingdomsModelLayer& layer) {
            auto& active = match(context);
            const auto& store = active.world_effects.manager->cache;
            const auto offset =
                reinterpret_cast<const uint8_t*>(&layer) - reinterpret_cast<const uint8_t*>(&store);
            const auto slot = flying_picture_base +
                              static_cast<oa_ref32>(offset + offsetof(KingdomsModelLayer, picture));
            present::core::render_release_surface(
                layer, &active.active_types.pictures.memory, slot, model_picture_hooks(context)
            );
        };
        sim::script::calls::tick_flying_pieces(
            {pool, {reinterpret_cast<uint8_t*>(&cache), sizeof(cache)}},
            state.game,
            state.plots,
            state.selected.lava_world,
            state.selected.no_sea_level_trigger,
            flight
        );
    };
    hooks.destroy_fixed = [](void* owner) {
        auto& world = match(owner).world_effects;
        if (!world.manager)
            records::not_implemented("match effects manager");
        effects::render_expire_effect_nodes(*world.manager, world);
    };
    bind_feature_events(setup);
    hooks.tick_map_features = tick_map_features;
    bind_model_scene(setup);
    auto& visible = setup.battle.sight.effect_hooks;
    visible.context = &setup;
    visible.linked_draw = draw_shot_model;
    visible.draw_frame = [](void* owner,
                            int32_t x,
                            int32_t y,
                            int32_t half_width,
                            int32_t half_height,
                            int32_t alpha) {
        auto pictures = model_picture_hooks(owner);
        pictures.query = [](void* context, int32_t selector) {
            return match(context).software->backend.query_value(selector);
        };
        pictures.mode = [](void* context, int32_t mode) {
            match(context).software->backend.set_state(mode);
        };
        pictures.quad = [](void* context,
                           oa_ref32 texture,
                           std::span<const present::core::MarkerVertex, 4> corners) {
            auto& state = match(context);
            const auto& display = state.battle.hooks;
            display.quad(
                display.context, state.software->holder.backend, texture, corners, nullptr
            );
        };
        present::core::render_draw_alpha_marker(
            x,
            y,
            half_width,
            half_height,
            static_cast<uint32_t>(alpha),
            match(owner).game.fx_white_texture,
            pictures
        );
    };
    visible.prepare = [](void* owner, sim::visibility::EffectOwner&) {
        auto& state = match(owner);
        effects::FlyingDraw draw{};
        draw.context = owner;
        draw.paint = [](void* context, const KingdomsUnit& unit, sim::script::calls::FlyingBlock&) {
            display_unit(match(context), unit);
        };
        effects::render_draw_flying_pieces(
            *state.world_effects.manager, state.game, state.rules, state.sight.buffers, draw
        );
    };
    visible.resolve = [](void* owner, oa_ref32 slot) -> const sim::visibility::EffectNode* {
        return &match(owner).world_effects.manager->effect(slot);
    };
    visible.on_screen = [](void* owner, const sim::map::CellPoint& point) -> int {
        return present::view::console_test_point_in_view(match(owner).game, point);
    };
    visible.sprite = [](void* owner, std::span<const std::byte, 12> bytes) -> int {
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes.data(), sizeof(cursor));
        auto& state = match(owner);
        const auto* frame =
            present::core::render_frame_pointer(cursor, state.animations.sequence(cursor.sequence));
        const auto& access = state.software->backend.hooks.pixels;
        return frame ? static_cast<int>(access.refer(access.context, frame)) : 0;
    };
    visible.draw_sprite = [](void* owner,
                             int slot,
                             int32_t x,
                             int32_t y,
                             int32_t shadow,
                             int32_t fade,
                             int32_t alpha,
                             int32_t elevation) {
        auto& state = match(owner);
        const auto& access = state.software->backend.hooks.pixels;
        const auto* frame = reinterpret_cast<const formats::gaf::Frame*>(
            access.resolve(access.context, static_cast<oa_ref32>(slot))
        );
        draw_effect(
            state,
            frame,
            {x, y},
            elevation,
            static_cast<uint8_t>(shadow),
            fade,
            static_cast<uint32_t>(alpha),
            false
        );
    };
    setup.battle.flight.context = &setup;
    setup.battle.flight.step = [](void* owner, oa_ref32 behavior, KingdomsShot& shot) {
        auto& state = match(owner);
        using enum defs::BehaviorKind;
        const auto kind = state.walk_state.spell_kind(behavior);
        if (kind == melee)
            return; // Melee has no flying picture.
        if (kind == lightning)
            return draw_bolt(state, state.types.weapons.at(behavior - 1).assets, shot);
        if (kind == fire || kind == bluefire || kind == dieselflame)
            return draw_flame(state, shot);
        if (const auto impact = wave_impact(kind)) {
            WaveContext wave{state, state.types.weapons.at(behavior - 1).assets, shot};
            return sim::combat::render_draw_wave(
                wave.assets.remote, shot, state.shot_env, wave.hooks(), *impact
            );
        }
        if (kind == hail)
            return sim::combat::sim_forward_hail_slot_38(shot, state.shot_hooks.hail);
        if (kind == wandering) {
            present::view::DueSprite sprite{};
            sprite.position = {shot.live_x, shot.live_y, shot.live_z};
            sprite.tick = shot.ready_tick;
            std::memcpy(&sprite.cursor, shot.weapon_art_state, sizeof sprite.cursor);
            const auto& frame = state.software->frame;
            present::view::render_draw_due_sprite(
                state.game,
                {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()},
                state.env.plots,
                sprite,
                state.world_effects.pictures
            );
            shot.live_y = sprite.position.y;
            return;
        }
        auto draw = sim::visibility::draw_timed_effect;
        switch (kind) {
        case ballistic:
        case dropped:
            break;
        case line_mind:
        case line_stone:
        case line_frozen:
        case line_other:
        case guided:
            draw = sim::visibility::draw_due_effect;
            break;
        default:
            records::not_implemented("spell picture");
        }
        const auto seat = state.game.periodic_seat;
        const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, shot.weapon);
        draw(
            shot,
            *spell,
            state.env.plots,
            state.game,
            state.rules,
            state.game.players[seat],
            state.sight.buffers.grid,
            state.los.at(seat).data(),
            state.battle.sight.effect_hooks
        );
    };
    auto& display = setup.battle.display;
    display.automatic = true;
    display.margin = 2;
    display.speed = setup.pace->refresh.detail_limit;
    auto& battle = setup.battle.hooks;
    battle.bounds = [](void* target,
                       oa_ref32 root,
                       sim::core::battle::AxisVector& low,
                       sim::core::battle::AxisVector& high,
                       int32_t recurse) {
        model_bounds(display_match(target), root, low, high, recurse);
    };
    battle.feature = draw_feature;
    battle.effects = [](void* context) {
        auto& active = display_match(context);
        effects::gui_draw_visible_effect_nodes(
            active.world_sprites,
            active.game,
            active.rules,
            active.sight.buffers,
            active.world_effects.pictures
        );
    };
    battle.key = [](void* context, int32_t code) -> int32_t {
        return display_match(context).walk_state.keyboard->held(code);
    };
    battle.visible = [](void* context,
                        const KingdomsPlayer& viewer,
                        int16_t x,
                        int16_t z,
                        int16_t width,
                        int16_t depth,
                        int16_t height) -> int32_t {
        auto& active = display_match(context);
        const auto seat = active.game.periodic_seat;
        return sim::visibility::feature_in_sight(
            viewer,
            x,
            z,
            width,
            depth,
            height,
            active.rules,
            active.sight_words.data(),
            active.los.at(seat).data(),
            seat
        );
    };
    battle.weapon = [](void* context, oa_ref32 ref) -> const KingdomsWeapon& {
        const auto& weapons = display_match(context).weapons;
        if (!ref || ref >= weapons.size())
            records::not_implemented("battle mana definition");
        return weapons[ref];
    };
    battle.mana_per_shot =
        [](void* context, const KingdomsWeapon& spell, const KingdomsUnit& unit) {
            return sim::combat::mana_per_shot(spell, &unit, display_match(context).walk);
        };
    battle.panel = [](void* context, const char* name, const char* kind) {
        return display_match(context).panel_layout->battle_panel(name, kind);
    };
    battle.ghost = [](void* context) {
        auto& active = display_match(context);
        auto& band = active.selection;
        auto& view = active.battle;
        band.playfield = battle_pointer_area(active);
        band.max_x = view.display.width - 1;
        band.max_y = view.display.height - 1;
        sim::orders::OrderCommandWorld world{};
        world.tables = view.tables;
        world.plain_command_byte = active.options.use_left_click;
        video::ClockHooks clock{.seconds = elapsed};
        if (active.sampled == active.snapshot_tick && active.picture && active.picture->drag_start)
            pick_selection_drag(active, video::video_scale_display_clock(active.display, clock));
        ui::hud::ui_hud_draw_selected_model(
            active.game, band, world, active.display, clock, placement_drawing(view)
        );
    };
    battle.shroud_picture = [](void* context) -> sim::visibility::ShroudPicture& {
        auto& picture = display_match(context).terrain.shroud.picture;
        if (!picture)
            records::not_implemented("battle shroud picture");
        return *picture;
    };
    battle.node = [](void* context, oa_ref32 link) {
        auto& active = display_match(context);
        if (link && link == active.spray.splash) {
            const auto& box = active.play_area;
            effects::render_draw_visible_particles(
                active.splash.list,
                active.emitters.spots,
                active.splash_vertices,
                active.game,
                {box.x1, box.y1, box.x2, box.y2},
                point_picture_hooks(active, active.spots_drawn)
            );
            return;
        }
        auto& wake = model_wake(active, link);
        auto& slot = wake.storage.slot;
        const auto& head = wake.nodes.at(slot.emitter.list.sentinel);
        slot.sentinel = {head.next, head.prev};
        const auto& frame = active.software->frame;
        effects::ParticleView camera{
            active.game,
            {frame.clip_left(), frame.clip_top(), frame.clip_right(), frame.clip_bottom()}
        };
        const auto& display = active.battle.hooks;
        effects::ParticleDrawHooks draw{};
        draw.context = context;
        draw.holder = display.holder;
        draw.enter = display.acquire;
        draw.leave = display.release;
        // The software device draws points directly, without a texture stage.
        draw.mode = [](void* data, oa_ref32 device, uint32_t, uint32_t) {
            (void)display_backend(display_match(data), device);
        };
        draw.submit = [](void* data,
                         oa_ref32 device,
                         uint32_t primitive,
                         std::span<const effects::ParticleVertex> vertices) {
            std::array<KingdomsDrawVertex, ModelWake::capacity> points{};
            for (size_t i = 0; i < vertices.size(); ++i)
                points.at(i) = std::bit_cast<KingdomsDrawVertex>(vertices[i]);
            display_backend(display_match(data), device)
                .draw_batch(
                    static_cast<int32_t>(primitive), points, static_cast<int32_t>(vertices.size())
                );
        };
        effects::render_submit_point_batch(wake.storage, wake.nodes, camera, draw);
    };
    battle.model_object = [](void* context, oa_ref32 link) -> const KingdomsModelObject& {
        return script_model(&display_match(context), link).object;
    };
    battle.definition = [](void* context, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& active = display_match(context);
        if (!ref || ref >= active.definitions.size())
            records::not_implemented("battle unit type");
        return active.definitions[ref];
    };
    battle.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer& {
        const auto& players = display_match(context).game.players;
        // The battle names a seat by its number, counted from one. The match clock names the
        // player it waits for by the row's place in the game record.
        for (size_t row = 0; row < std::size(players); ++row)
            if (ref == row + 1 ||
                ref == offsetof(KingdomsGame, players) + row * sizeof(KingdomsPlayer))
                return players[row];
        records::not_implemented("battle player");
    };
    battle.label = [](void* context, const char* key) {
        return data::languages::translate(&display_match(context).battle_labels, key);
    };
    battle.squads = [](void* context, const KingdomsPlayer& seat) -> const squads::SquadTable& {
        return display_match(context).squads.at(seat.index);
    };
    hooks.refresh_desktop = [](void* owner, int32_t draw, int32_t) {
        auto& active = match(owner);
        if (!active.software || !active.battle_map)
            records::not_implemented("battle display");
        // The previous pass has finished with its handles. The next begin_scene pins anew.
        active.ground_pin = 0;
        active.drops_drawn = 0;
        active.spots_drawn = 0;
        auto& view = active.battle;
        auto& env = active.env;
        if (active.camera)
            active.camera->begin_world();
        active.software->bind_view(
            view, active.terrain, active.sections, active.hot, active.play_area
        );
        if (active.software->radar != active.battle_map.get()) {
            ui::hud::render_set_radar_view_mode(
                active.game, *active.battle_map, radar_layout(active)
            );
        }
        active.software->bind_radar(view, *active.battle_map);
        bind_order_marks(active);
        view.display.filler_texture = active.game.fx_black_texture;
        view.display.message_limit = active.options.max_text_lines;
        view.display.show_all_messages = active.options.chat_level != 0;
        view.display.bars = active.visual.damage_bars != 0;
        view.display.blood = active.visual.pixel_sampling != 0;
        view.display.blood_spots = true;
        view.display.spots_node = active.spray.splash;
        if (view.display.bars)
            active.software->bind_health(view.display);
        view.sight.settings = &active.rules;
        view.sight.device = active.terrain.shroud.device;
        view.sight.bytes = active.los.at(active.game.periodic_seat);
        view.features = active.features.definitions;
        const auto& local = active.game.players[active.game.local_seat];
        view.first_slot = view.overlay.first_unit = static_cast<uint16_t>(local.units_begin);
        view.last_slot = view.overlay.last_unit = static_cast<uint16_t>(local.units_end);
        view.overlay.visibility = view.sight.bytes;
        view.overlay.units = active.slots;
        view.overlay.definitions = active.definitions;
        view.overlay.cells = active.search_cells;
        view.overlay.screen_height = view.display.height;
        fill_battle_issue_tables(active);
        view.shots = active.shot_env;
        view.phases = env.phase;
        if (active.pace == &active.fixed_pace.pace)
            active.fixed_pace.step();
        auto& pace = *active.pace;
        // The battle display moves its detail speed toward this rate after the
        // picture is drawn, so the models below use the speed it left last time.
        view.display.rate = static_cast<uint16_t>(pace.counted);
        pace.refresh.updates = 0;
        active.next_layer = 0;
        // A display frame steps twice. The result is latched on its own step,
        // and this draw is the picture of the frame that reached it.
        if (active.picture && (active.presenting || active.sampled >= active.snapshot_tick))
            active.software->begin_picture();
        const auto classic_count = active.game.hot_index;
        std::vector<uint16_t> classic_ids;
        const bool countable =
            classic_count >= 0 && static_cast<std::size_t>(classic_count) <= active.hot.size();
        if (countable)
            classic_ids.assign(
                active.hot.begin(), active.hot.begin() + static_cast<std::size_t>(classic_count)
            );
        const bool widened = countable && widen_turned_list(active, view);
        ui::hud::ui_hud_refresh_ingame_desktop(view, draw);
        pace.refresh.detail_limit = view.display.speed;
        if (widened) {
            std::copy(classic_ids.begin(), classic_ids.end(), active.hot.begin());
            active.game.hot_index = classic_count;
            view.turned_rows = 0;
        }
    };
    hooks.dispatch_keys = [](void* owner) {
        ui::console::console_dispatch_key(match(owner).commands.state);
    };
    hooks.edge_scroll = [](void* owner) {
        auto& state = match(owner);
        if (state.camera)
            state.camera->step();
        if (!state.battle_controls || state.pause_menu)
            return;
        auto& game = state.game;
        if (!state.pointer_seen)
            present::core::restore_cursor_sample(
                state.pointer, {state.window_width / 2, state.window_height / 2}
            );
        present::view::ViewScrollHooks scroll{};
        scroll.context = owner;
        scroll.display = [](void* context) -> const present::core::CursorDisplay& {
            return match(context).pointer;
        };
        scroll.position = [](void* context, int32_t& x, int32_t& y) {
            const auto& point = match(context).pointer.sample;
            x = point.x;
            y = point.y;
        };
        scroll.focus = [](void* context) {
            auto& current = match(context);
            return current.pointer_focused ? current.game.window : oa_ref32{};
        };
        scroll.key = [](void* context, int32_t key) {
            return match(context).walk_state.keyboard->held(key);
        };
        scroll.allowed = [](void* context) {
            ui::hud::ScrollHooks access{};
            access.context = context;
            access.mutex = [](void* p) {
                auto& h = match(p).battle.hooks;
                return h.text_lock(h.context);
            };
            access.acquire = [](void* p, oa_ref32 lock) {
                auto& current = match(p);
                auto& h = current.battle.hooks;
                const auto& ui = h.enter(h.context, lock);
                const auto& pixels = current.software->backend.hooks.pixels;
                return pixels.refer(pixels.context, &ui);
            };
            access.release = [](void* p, oa_ref32 lock) {
                auto& h = match(p).battle.hooks;
                h.leave(h.context, lock);
            };
            access.root = [](void* p) { return match(p).battle_controls->desktop_records(); };
            return ui::hud::ui_hud_pick_end_banner(access);
        };
        const int32_t x = game.view_x, y = game.view_y;
        const auto options = std::bit_cast<ui::frontend::messages::InterfaceSettings>(state.speed);
        present::view::render_edge_scroll_view(
            game,
            options.scroll_speed,
            state.window_width,
            state.window_height,
            scroll,
            state.view_radar
        );
        const auto& edge_camera =
            present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
        int32_t turned_x = x;
        int32_t turned_y = y;
        const auto& edge_area = state.play_area;
        if (present::live::turned_edge(
                edge_camera,
                x,
                y,
                game.view_x,
                game.view_y,
                present::live::edge_span(edge_area.x1, edge_area.x2),
                present::live::edge_span(edge_area.y1, edge_area.y2),
                turned_x,
                turned_y,
                [&](int32_t pixel_x, int32_t pixel_z) {
                    return battle_height(state, MapPixel{pixel_x, pixel_z});
                }
            ))
            present::view::render_set_view_or_target(
                game, turned_x, turned_y, present::live::no_glide, state.view_radar
            );
        if (x != game.view_x || y != game.view_y)
            *state.report << "Scrolled view to " << game.view_x << ',' << game.view_y << " at tick "
                          << game.sim_tick << ".\n";
    };
    hooks.list_units = [](void* owner) {
        auto& active = match(owner);
        const auto& box = active.play_area;
        present::view::render_list_playfield_units(
            active.game,
            active.rules,
            {box.x1, box.y1, box.x2, box.y2},
            active.slots,
            active.definitions,
            active.plots,
            active.sight.buffers,
            active.hot
        );
        fill_battle_issue_tables(active);
        const auto& listed = present::live::camera_or_classic(
            active.picture ? &active.picture->live_camera : nullptr
        );
        const auto& local = active.game.players[active.game.local_seat];
        if (present::live::report_unit_screens(
                listed,
                active.game.view_x,
                active.game.view_y,
                present::live::edge_span(box.x1, box.x2),
                present::live::edge_span(box.y1, box.y2),
                box.x1,
                box.y1,
                active.report,
                static_cast<int>(local.units_begin),
                static_cast<int>(local.units_end),
                [&](int slot) {
                    const auto& unit = active.slots[static_cast<std::size_t>(slot)];
                    return present::live::screen_unit(
                        slot, unit.pos_x, unit.pos_y, unit.pos_z, unit.flags, unit.health
                    );
                },
                [&](int32_t pixel_x, int32_t pixel_z) {
                    return battle_height(active, MapPixel{pixel_x, pixel_z});
                }
            )) {
        }
        if (active.sampled == active.snapshot_tick && active.picture) {
            if (active.picture->select_visible) {
                ui::hud::Desktop desktop{active.game, active.slots, active.hot, active.definitions};
                desktop.hooks.context = owner;
                desktop.hooks.refresh_selection = refresh_unit_panel;
                ui::hud::select_visible_units(desktop, true);
            } else
                refresh_unit_panel(owner);
        }
    };
    hooks.advance_effects = [](void* owner) {
        auto& state = match(owner);
        effects::render_advance_effect_nodes(state.world_sprites, state.world_effects.pictures);
    };
    hooks.tick_anim_plays = [](void* owner) {
        auto& state = match(owner);
        auto& cache = state.geometry;
        effects::EffectRecords<KingdomsFeatureCursor> cursors{};
        cursors.context = &cache;
        cursors.resolve = [](void* context, oa_ref32 link) -> KingdomsFeatureCursor& {
            return static_cast<present::model::ModelCache*>(context)->cursor(link);
        };
        effects::PictureHooks pictures{};
        pictures.context = &cache;
        pictures.sequence = [](void* context, oa_ref32 link) -> const formats::gaf::Sequence& {
            return *static_cast<present::model::ModelCache*>(context)->textures.at(link - 1);
        };
        effects::render_tick_anim_plays(
            state.game, {state.game.anim_play_list, cache.animations}, cursors, pictures
        );
    };
    hooks.counter = [](void*, tick::CounterParts& parts) {
        const auto count =
            static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        parts.low = static_cast<uint32_t>(count);
        parts.high = static_cast<uint32_t>(count >> 32);
    };
    hooks.milliseconds = [](void* owner) {
        return static_cast<int32_t>(display_clock(match(owner)));
    };
    hooks.session_kind = [](void* owner, oa_ref32) {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    // Match start names every seat, including seats a save did not list.
    // The score reader then fills the seats that save recorded.
    hooks.init_seat = [](void* owner, int32_t seat, int32_t mode, int32_t side, int32_t) {
        if (seat < 0 || seat >= OA_KINGDOMS_PLAYER_COUNT)
            return;
        name_seat(
            match(owner),
            static_cast<uint8_t>(seat),
            static_cast<int8_t>(mode),
            static_cast<int8_t>(side),
            nullptr
        );
    };
    bind_footprint(setup);
    bind_player_status(setup);
    hooks.tick_player_status = [](void* owner, int32_t iterations, int32_t remaining) {
        auto& state = match(owner);
        netgame::match_status::net_tick_player_status(
            state.game, iterations, remaining, state.status
        );
    };
    hooks.mission_name = [](void* owner, oa_ref32 ref) -> const char* {
        auto& state = match(owner);
        if (ref != state.game.mission)
            records::not_implemented("selected network mission");
        return state.selected.mission_name;
    };
    hooks.mission_ready = [](void* owner, oa_ref32 ref, const char* name) -> uint32_t {
        const auto& state = match(owner);
        return ref == state.game.mission && state.selected.after_kingdom &&
               !std::strcmp(name, state.selected.mission_name);
    };
    hooks.resolve_mission = [](void* owner, oa_ref32 ref, const char* name) -> int32_t {
        auto& state = match(owner);
        return state.hooks.mission_ready(owner, ref, name) && state.selected.strings[1][0] &&
               state.game.unit_def_count > 1;
    };
    hooks.host_id = [](void* owner) {
        auto& state = match(owner);
        return state.room ? state.room->host_id()
                          : static_cast<int32_t>(records::net_setup_host_id(state.session));
    };
    // A recorded match has no room, so no host can send it a file.
    hooks.host_seat = [](void* owner) -> uint32_t {
        auto& state = match(owner);
        return state.room ? state.room->host_seat()
                          : netgame::lobby::net_find_host_seat(state.session);
    };
    hooks.request_file = [](void* owner, char* path, KingdomsPlayer& seat) {
        if (auto* room = match(owner).room)
            (void)room->request_map_file(path, seat);
    };
    hooks.file_pending = [](void* owner) -> uint32_t {
        const auto* room = match(owner).room;
        return room ? room->file_transfer_pending() : 0;
    };
    hooks.file_progress = [](void* owner) -> uint32_t {
        const auto* room = match(owner).room;
        return room ? room->file_transfer_progress() : records::net_lowest_file_slot_progress({});
    };
    hooks.sleep = [](void* owner, uint32_t) {
        auto& state = match(owner);
        // The recorded players finished loading before their battle was played.
        if (state.recorded)
            std::ranges::fill(state.game.loaded_ack, uint8_t{1});
        if (!state.room)
            poll_load(state.game, owner, send_roster);
        else if (!state.room->poll_load(owner, send_roster))
            state.load_failure = "network load acknowledgement";
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start, second part: what loading a match calls for features, unit types,
// effects and sounds, and the radar's pictures.

#include "match_setup.hpp"

#include "map_features.hpp"

#include "oa/audio/sound_keys.hpp"
#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/audio/sound/channels.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_canbuild/match_definitions.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/defs_sounds.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace {

/// The flying pieces' pool starts past every model reference. A flying piece's model names the
/// pool's preview unit as its owner, and its model reference lies in the pool's cache, which
/// follows the pool. Every live unit, the building under the pointer and every live model stay
/// below both, so a unit or model is never taken for a flying piece.
constexpr oa_ref32 effect_pool_base = 1 + Setup::model_count;
static_assert(slot_count + 2 < effect_pool_base);

} // namespace

namespace match_calls {

void bind_weapon_explosions(Setup& setup) {
    const auto explosion = [&](const std::string& name) {
        return data::defs_effects::find_explosion(setup.explosions, name.c_str());
    };
    for (size_t i = 0; i < setup.types.weapons.size(); ++i) {
        const auto& assets = setup.types.weapons[i].assets;
        auto& weapon = setup.weapons.at(i + 1);
        weapon.explosion_class = explosion(assets.explosion_class);
        weapon.water_or_lava_class = explosion(assets.water_or_lava_class);
    }
}

/// Mends the match's definitions, and names the units that needed it.
void report_mended(Setup& setup) {
    for (const auto& name : MatchTypes::mend(setup.types)) {
        if (setup.report)
            *setup.report << "Unit " << name
                          << " has no health or a weapon that cannot work. It plays without.\n";
    }
}

void bind_services(Setup& setup) {
    auto& services = setup.load.services;
    services.context = &setup;
    services.clear_messages = [](void* owner) {
        ui::console::clear_message_ring(match(owner).game);
    };
    services.load_textures = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
        present::model::render_load_logo_textures(
            active.game, active.textures, *active.catalogue.files
        );
        bind_model_covers(active);
    };
    services.open_features = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
        features::net_list_feature_files(*active.catalogue.files, active.feature_files);
        active.feature_file_count = active.feature_files.documents.size();
    };
    services.load_movement = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
        auto& catalogue = active.catalogue;
        auto& resources = active.active_types;
        report_mended(active);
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
        tables.menu_entries = active.menu_entries;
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
        poll_network_loading(active);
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
        load_shot_models(active);
        bind_weapon_explosions(active);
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
            // The definition keeps 31 bytes. A language pack's name can be longer, so the
            // unit card asks for it by the type and no pack changes a battle's records.
            base::text::copy_terminated(
                def.name, data::languages::installed_wording(&active.battle_labels, type.def.name)
            );
            def.sound_class = category(assets.sound_class);
            // The idle pass reads this byte as an order index. A name that is
            // not in the order table stays zero and queues nothing.
            def.mission = active.labels.find(assets.mission.c_str());
            // The unit a corpse becomes when this type animates it.
            def.animate_type =
                assets.animate_type.empty() ? 0 : mission_type(owner, assets.animate_type.c_str());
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
        poll_network_loading(active);
        // Loading either replacement can grow the definition table.
        active.env.map.features = active.shot_env.features = active.features.definitions.data();
        active.wreck_section = nullptr;
        features::release_feature_files(active.feature_files);
    };
    services.latch_samples = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
        sim::movement::sim_latch_sample_heads(active.starts, active.sites);
    };
    services.create_emitters = [](void* owner) {
        auto& active = match(owner);
        poll_network_loading(active);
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
        poll_network_loading(active);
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
        poll_network_loading(active);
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
        auto& active = match(owner);
        auto* display = ui::hud::render_effect_singleton(active.battle_map);
        if (!display)
            return nullptr;
        if (auto& profile = active.profile; !profile.rules.minimap) {
            const auto& pictures = active.radar_images.setup();
            active.minimap_context = {
                &active.game, display, &pictures.display, pictures.picture, pictures.display.context
            };
            profile.minimap_source = ui::hud::radar_minimap_source(active.minimap_context);
            profile.rules.minimap = &profile.minimap_source;
        }
        return &display->blink;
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
        auto pictures = state.radar_images.setup();
        pictures.redrawn = redrawn_map(state, radar);
        ui::hud::render_size_radar_pictures(state.game, radar, pictures);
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
}

} // namespace match_calls

} // namespace oa::kingdoms::app

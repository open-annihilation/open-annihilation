// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sides and unit types a match plays: the sides a save names, and loading
// the types, weapons and models those sides use.

#include "match_setup.hpp"

#include "map_features.hpp"
#include "match_sea.hpp"

#include "oa/base/text.hpp"
#include "oa/base/text/variant_path.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/defs_units/mission_units.hpp"
#include "oa/kingdoms/data/defs_units/snapshot.hpp"
#include "oa/kingdoms/data/defs_units/unit_filter.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/model/faces.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shot_walk.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace oa::kingdoms::app {

namespace {

constexpr std::size_t saved_prefix_letters = OA_KINGDOMS_SIDE_PREFIX_BYTES - 1;

/// Returns the unit a script's slot number names when it can ride: one of the match's own slots,
/// taken by a unit that moves. The carry link itself refuses the rest.
const KingdomsUnit* script_passenger(const Setup& state, int32_t slot) {
    const auto units = state.walk.world.ground.carry.units;
    if (slot <= 0 || static_cast<std::size_t>(slot) >= units.size())
        return nullptr;
    const auto& unit = units[static_cast<std::size_t>(slot)];
    return unit.motion ? &unit : nullptr;
}

/// Joins the match's carry link and footprint test for a script that attaches or drops a unit.
sim::movement::CarryHooks script_carry(Setup& state) {
    const auto& ground = state.walk.world.ground;
    sim::movement::CarryHooks hooks{&state, ground.carry, ground.send_carry_link};
    hooks.test_move_cells = [](void* owner,
                               oa_ref32 definition,
                               uint16_t slot,
                               uint32_t cell,
                               int32_t select,
                               int32_t occupied) {
        return check_landing_cells(
            owner, match(owner).definitions[definition], slot, cell, select, occupied
        );
    };
    return hooks;
}

/// Appends each saved seat's side prefix and a separating space. A seat with
/// no account, no side text, or a name that matches no loaded side is left out.
void saved_side_prefixes(
    void* owner, oa_ref32 ref, std::span<char, defs::side_list_bytes> prefixes
) {
    auto& game = match(owner).game;
    auto& bank = chapter_bank(owner, ref);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto side = saved_seat_side(game, bank, seat);
        if (side < 0)
            continue;
        const char* prefix = game.sides[side].nameprefix;
        std::size_t length = 0;
        while (length < saved_prefix_letters && prefix[length] != '\0')
            ++length;
        oa::base::text::append_terminated(prefixes, {prefix, length});
        oa::base::text::append_terminated(prefixes, " ");
    }
}

} // namespace

namespace match_calls {

void filter_types(Setup& setup, const AssetStore& store, const defs::LoadContext& context) {
    auto& catalogue = setup.catalogue;
    catalogue.files = &store;
    catalogue.context = context;
    catalogue.loaded = &setup.types;
    catalogue.definitions = setup.definitions;
    setup.snapshot_bytes.resize(catalogue.definitions.size_bytes());
    setup.snapshot.storage = setup.snapshot_bytes;
    catalogue.snapshots.context = &setup;
    catalogue.snapshots.discard = [](void* owner, std::span<KingdomsUnitDef>) {
        defs::discard_unit_snapshot(match(owner).snapshot);
    };
    catalogue.snapshots.store = [](void* owner, std::span<const KingdomsUnitDef> active) {
        defs::store_unit_snapshot(match(owner).snapshot, active);
    };
    auto& filter = catalogue.filter;
    filter.crusades_balance = setup.rules.crusades_balance;
    filter.settings = &setup.rules;
    filter.hooks.context = &setup;
    filter.hooks.mission_kind = setup.hooks.session_kind;
    filter.hooks.info_for = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo* {
        return player_info(owner, ref);
    };
    auto& game = setup.game;
    if (setup.resume && *setup.resume && game.mission_script != 0)
        filter.hooks.saved_prefixes = saved_side_prefixes;
    game.reload_unit_defs = 1;
    defs::defs_reload_unit_fbi(game, catalogue);
}

bool select_types(
    Setup& setup, const AssetStore& store, const defs::LoadContext& context, std::ostream& out
) {
    filter_types(setup, store, context);
    auto& game = setup.game;
    auto& env = setup.env;
    env.def_count = game.unit_def_count;
    env.map.definition_count = env.def_count;
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    out << "Match types: " << env.def_count - 1;
    if (!setup.chapter) {
        if (setup.resume && *setup.resume && game.mission_script != 0) {
            auto& bank = chapter_bank(&setup, game.mission_script);
            for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
                const auto side = saved_seat_side(game, bank, seat);
                if (side < 0)
                    continue;
                const char* name = game.sides[side].commander;
                // The seat of the units no player owns has no monarch.
                if (!name[0])
                    continue;
                const auto id = script.type_id(script.context, name);
                if (!id || id >= static_cast<uint32_t>(env.def_count))
                    return false;
                out << ", " << env.defs[id].unitname << " #" << id;
            }
        } else {
            for (const auto& seat : game.players) {
                if (!seat.occupied || wild_seat(setup, seat))
                    continue;
                const auto side = script.player_info(script.context, seat)->side;
                const char* name = game.sides[side].commander;
                const auto id = script.type_id(script.context, name);
                if (!id || id >= static_cast<uint32_t>(env.def_count))
                    return false;
                out << ", " << env.defs[id].unitname << " #" << id;
            }
        }
    }
    out << '\n';
    publish_types(setup);
    auto& shots = setup.shot_env;
    shots.units = {env.units, env.map.units_end};
    shots.game = &game;
    shots.features = setup.features.definitions.data();
    shots.pool = &setup.shots;
    shots.plots = env.plots;
    shots.draw_state = env.draw_state;
    shots.random_state = env.slot_seed;
    shots.damage_scatter = 1;
    // Doubled and halved damage are the console bytes combat already reads.
    shots.damage_scale = reinterpret_cast<sim::combat::DamageScale*>(&setup.console_settings);
    shots.effects.shake_visible = [](void* owner, const sim::map::CellPoint& pos) -> int32_t {
        // Each view weighs the blast by its own place in shake_views.
        impact_match(owner).fixed_view.blast = pos;
        return 1;
    };
    shots.effects.shake = [](void* owner, int32_t magnitude, int32_t duration) {
        shake_views(impact_match(owner), magnitude, duration);
    };
    shots.effects.play_sound =
        [](void* owner, uint16_t index, int32_t channel, const sim::map::CellPoint& pos) {
            play_at(impact_match(owner), index, channel, pos);
        };
    shots.effects.play_class = [](void* owner,
                                  int32_t category,
                                  const char* body,
                                  int32_t channel,
                                  const sim::map::CellPoint& pos) {
        play_category(
            impact_match(owner), category, body, channel, audio::sound::volume_in_view, &pos
        );
    };
    setup.shot_hooks.sound =
        [](void* owner, uint16_t index, int32_t channel, sim::map::CellPoint pos) {
            play_at(match(owner), index, channel, pos);
        };
    shots.effects.spawn_effect =
        [](void* context, const sim::map::CellPoint& pos, int32_t kind, int32_t light) {
            auto& state = impact_match(context);
            // A picture asked for where a shot meets the water. A hit on a
            // deck is above the sea, so the hit itself records that ring.
            note_sea_shot(
                state.sea_stirs,
                state.sea_map.get(),
                state.game.sim_tick,
                state.selected.lava_world != 0,
                state.selected.no_sea_level_trigger != 0,
                pos.x,
                pos.y,
                pos.z,
                2
            );
            auto& world = state.world_effects;
            if (!world.manager)
                records::not_implemented("impact effect storage");
            effects::render_spawn_world_effect(*world.manager, world, pos, kind, light);
        };
    env.shots = &shots;
    setup.shot_hooks.context = &setup;
    setup.shot_hooks.flight.context = &setup;
    setup.shot_hooks.flight.start_nimbus =
        [](void* owner, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& state = match(owner);
            auto& object = state.models.at(machine - 1).state->object;
            start_animation(state, object.background, art, frame);
        };
    shots.calls.start_art = [](void* owner, uint8_t* bytes, oa_ref32 art, int32_t frame) {
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes, sizeof(cursor));
        start_animation(match(owner), cursor, art, frame);
        std::memcpy(bytes, &cursor, sizeof(cursor));
    };
    shots.calls.step_art = [](void* owner, uint8_t* bytes) {
        auto& state = match(owner);
        KingdomsFeatureCursor cursor{};
        std::memcpy(&cursor, bytes, sizeof(cursor));
        state.walk.step_sequence(state.walk.context, cursor);
        std::memcpy(bytes, &cursor, sizeof(cursor));
    };
    setup.hooks.step_shots = [](void* owner) {
        auto& state = match(owner);
        sim::combat::sim_step_shot_records(state.shot_env, state.types.weapons, state.shot_hooks);
    };
    shots.calls.context = &setup;
    shots.calls.fire_armed = refresh_structure;
    shots.calls.take_mind = [](
                                void* owner, KingdomsUnit& unit, KingdomsPlayer& seat, int32_t mode
                            ) { (void)convert_unit(owner, unit, seat, mode); };
    env.calls.place_feature = [](void* owner,
                                 KingdomsUnit& unit,
                                 int32_t level,
                                 int32_t effect,
                                 int32_t stone,
                                 int32_t frozen) {
        const auto* definition = unit_definition(owner, unit);
        if (!definition)
            records::not_implemented("unit remains definition");
        sim::features::sim_place_unit_remains(
            match(owner).feature_objects,
            unit,
            *definition,
            level,
            effect,
            static_cast<uint8_t>(stone),
            static_cast<uint8_t>(frozen)
        );
    };
    env.calls.notify_activity = [](void* owner, KingdomsUnit& unit, int32_t self_destruct) {
        const auto* definition = unit_definition(owner, unit);
        if (!definition)
            records::not_implemented("death explosion definition");
        sim::combat::sim_detonate_unit(unit, *definition, self_destruct, match(owner).shot_env);
    };
    setup.announcements.calls.explode = env.calls.notify_activity;
    shots.calls.weapon_damage = spell_damage;
    shots.spread_extra = setup.visual.pixel_sampling;
    shots.calls.emit_burst = launch_script_piece;
    shots.calls.spread_position = [](void* owner, int32_t* out, oa_ref32 ref, oa_ref32 piece) {
        auto& state = match(owner);
        auto& unit = *state.pieces.hooks.unit_for_ref(owner, ref);
        const auto position = sim::script::calls::piece_world_position(
            unit, match_model(owner, unit.script_machine).table(), static_cast<int32_t>(piece)
        );
        out[0] = position.x;
        out[1] = position.y;
        out[2] = position.z;
        return out;
    };
    shots.calls.emit_at = [](void* owner, const int32_t* point, int32_t kind, int32_t delay) {
        auto& world = match(owner).world_effects;
        if (!world.manager)
            records::not_implemented("script effect storage");
        effects::render_spawn_world_effect(
            *world.manager, world, {point[0], point[1], point[2]}, kind, delay
        );
    };
    shots.calls.emit_smoke = [](void* owner, int32_t* point, int32_t) {
        auto& state = match(owner);
        if (state.spray.smoke)
            spawn_shared_smoke(state, 1, {point[0], point[1], point[2]}, 0, 0, 0);
    };
    shots.calls.point_inside_unit = [](void* owner, const KingdomsUnit& unit, const int32_t* live) {
        auto& state = match(owner);
        const auto* def = unit_definition(owner, unit);
        if (!def || !def->model)
            records::not_implemented("shot target model");
        const oa_ref32 root = def->model;
        const auto hooks = state.geometry.models.at(root).picker(*def);
        std::array<int32_t, 3> xyz{};
        std::memcpy(xyz.data(), live, sizeof(xyz));
        const auto point = std::bit_cast<KingdomsPoint>(xyz);
        return present::model::render_pick_model_piece(unit, point, hooks);
    };
    shots.calls.release_shot = [](void* owner, KingdomsShot& shot) {
        sim::combat::render_release_focus_object(shot, match(owner).shot_env);
    };
    shots.calls.submit_hit = [](void* owner,
                                KingdomsUnit* attacker,
                                KingdomsUnit& target,
                                int32_t amount,
                                int32_t kind,
                                int32_t heading) {
        auto& state = match(owner);
        const auto* definition = unit_definition(owner, target);
        if (definition != nullptr && (definition->trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0) {
            note_sea_shot(
                state.sea_stirs,
                state.sea_map.get(),
                state.game.sim_tick,
                state.selected.lava_world != 0,
                state.selected.no_sea_level_trigger != 0,
                target.pos_x,
                target.pos_y,
                target.pos_z,
                1
            );
        }
        sim::combat::net_send_weapon_hit(
            match(owner).announcements,
            attacker,
            target,
            amount,
            static_cast<uint32_t>(kind),
            static_cast<uint32_t>(heading)
        );
    };
    shots.calls.on_spawn = [](void* owner,
                              oa_ref32 behavior,
                              KingdomsShot& shot,
                              KingdomsUnit& unit,
                              KingdomsWeaponSlot& slot) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        const auto kind = state.walk_state.spell_kind(behavior);
        if (unit.seat_byte < state.shots_fired.size())
            ++state.shots_fired[unit.seat_byte];
        if (kind == melee)
            return sim::combat::sim_launch_melee_shot(shot, unit, slot, state.announcements);
        const auto* definition = unit_definition(owner, unit);
        if (definition != nullptr && (definition->trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0) {
            // The shot's place is stored before this is called. Its live
            // place may still be empty.
            note_sea_shot(
                state.sea_stirs,
                state.sea_map.get(),
                state.game.sim_tick,
                state.selected.lava_world != 0,
                state.selected.no_sea_level_trigger != 0,
                shot.pos_a,
                shot.pos_b,
                shot.pos_c,
                0
            );
        }
        if (state.report_combat)
            *state.report << "Projectile slot " << unit.slot_index << " at tick " << shot.tick
                          << '\n';
        auto& assets = state.types.weapons.at(behavior - 1).assets;
        auto& weapon = state.weapons.at(behavior);
        if (!assets.weapon_art.empty())
            weapon.weapon_art =
                animation(state, assets.weapon_art.c_str(), assets.weapon_art.c_str());
        if (!assets.shadow_gaf.empty())
            weapon.shadow = shadow_animation(state, assets);
        const auto geometry = [&](const std::string& name) {
            const auto& hooks = state.scripts.hooks;
            const auto root = hooks.geometry(owner, name);
            return root ? root : hooks.empty_geometry(owner, name);
        };
        if (!assets.model.empty())
            weapon.model = geometry(assets.model);
        if (!assets.veteran_model.empty())
            weapon.veteran_model = geometry(assets.veteran_model);
        const auto& calls = state.announcements;
        std::array<sim::combat::LaunchSide, std::extent_v<decltype(KingdomsGame::sides)>> sides{};
        for (size_t i = 0; i < static_cast<size_t>(state.game.side_count); ++i) {
            sides.at(i) = {
                &state.game.sides[i], static_cast<oa_ref32>(i + 1 + offsetof(KingdomsSide, palette))
            };
        }
        const sim::combat::LaunchSite site{calls.calls.pieces(owner, unit), calls.scripts, sides};
        switch (kind) {
        case remote_mind:
        case remote_frozen:
        case earthquake:
        case remote_other:
            bind_wave_pictures(state, assets);
            return sim::combat::sim_launch_remote_shot(
                shot, unit, site, state.shot_env, state.shot_hooks.flight
            );
        case hail:
            return launch_hail(state, assets.hail, shot, unit, slot, site);
        case wandering: {
            const auto phase = [&](const std::string& name, uint8_t mode) -> oa_ref32 {
                if (name.empty())
                    return 0;
                const auto art = animation(state, name.c_str(), name.c_str());
                if (auto* flags = state.animations.repeat_flags(art))
                    set_feature_mode(*flags, mode);
                return art;
            };
            auto& path = assets.wandering;
            path.wander_start_art = phase(assets.wander_start, 0);
            path.wander_loop_art = phase(assets.wander_loop, 1);
            path.wander_end_art = phase(assets.wander_end, 0);
            return sim::combat::sim_launch_ground_shot(
                path, shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
        }
        case ballistic:
            return sim::combat::sim_init_ballistic_velocity(shot, unit, slot, site, state.shot_env);
        case dropped:
            return sim::combat::sim_init_interpolated_shot(shot, unit, slot, site, state.shot_env);
        case fire:
        case bluefire:
        case dieselflame:
            sim::combat::sim_init_timed_shot(
                shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
            return launch_flame(state, shot, assets.flame);
        case lightning:
            // Software spells have no hardware effect name or texture table.
            return sim::combat::sim_bind_named_weapon(
                assets.lightning,
                shot,
                unit,
                slot,
                site,
                state.shot_env,
                state.shot_hooks.flight,
                {},
                nullptr,
                state.shot_hooks.trails
            );
        case line_mind:
        case line_stone:
        case line_frozen:
        case line_other:
        case guided:
            return sim::combat::sim_init_timed_shot(
                shot, unit, slot, site, state.shot_env, state.shot_hooks.flight
            );
        default:
            records::not_implemented("spell launch");
        }
    };
    shots.calls.run_script = [](void* owner,
                                oa_ref32 ref,
                                const char* name,
                                int32_t callback,
                                int32_t now,
                                int32_t count,
                                int32_t a,
                                int32_t b,
                                int32_t c,
                                int32_t d) {
        start_unit_script(
            owner, ref, name, static_cast<oa_ref32>(callback), now, count, a, b, c, d
        );
    };
    shots.calls.after_fire = [](void* owner, KingdomsUnit& unit, int32_t slot) {
        records::net_send_fire(match(owner).session, unit, static_cast<uint8_t>(slot));
    };
    shots.walk = &setup.walk;
    shots.calls.experience_scale = sim::core::walk::unit_strength_scale;
    shots.calls.veteran_level = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).walk_state.level(unit);
    };
    bind_activity(setup);
    bind_waypoints(setup);
    bind_model_effects(setup);
    bind_death(setup);
    bind_saved_units(setup);
    if (setup.room)
        setup.walk.send_state = send_owner_state;
    else if (setup.recorded)
        setup.walk.send_state = [](void*, KingdomsPlayer&) {};
    setup.walk_state.bind(setup.walk);
    sim::combat::bind_weapon_slots<clear_target>(env.calls);
    setup.images.resize(setup.types.units.size());
    auto& scripts = setup.scripts;
    scripts.definitions = setup.catalogue.definitions.first(setup.images.size());
    scripts.images = setup.images;
    scripts.slots = setup.machines;
    scripts.names = setup.names;
    scripts.time_scale = static_cast<int32_t>(setup.display.time_scale);
    scripts.hooks.context = &setup;
    bind_models(setup);
    present::core::PictureFileHooks files{};
    files.context = &setup;
    files.path = [](void* context, const char* directory, const char* stem, const char* extension) {
        auto& state = match(context);
        char path[260]{};
        base::text::build_variant_path(
            path, directory, stem, extension, state.scripts.variant, [&](const char* candidate) {
                return state.scripts.hooks.exists(context, candidate);
            }
        );
        return std::string(path);
    };
    present::core::render_read_renderinfo(*setup.catalogue.files, setup.texture_key, files);
    auto& policy = setup.profile.rules.model;
    policy.texture_key = static_cast<uint8_t>(setup.texture_key);
    policy.shot_key = policy.texture_key;
    bind_feature_assets(setup);
    scripts.hooks.unlock = [](void* owner) { defs::discard_unit_snapshot(match(owner).snapshot); };
    scripts.hooks.object_name = [](void* owner, const KingdomsUnitDef& def) -> std::string_view {
        return match(owner).types.units[def.id].assets.object_name;
    };
    scripts.hooks.read = [](void* owner, const char* path) -> std::span<const uint8_t> {
        auto& state = match(owner);
        state.script_file = state.catalogue.files->read_if_present(path);
        if (!state.script_file)
            return {};
        return state.script_file->bytes;
    };
    scripts.hooks.model_object = [](void* owner, oa_ref32 link) -> KingdomsModelObject& {
        return script_model(owner, link).object;
    };
    scripts.hooks.host = [](void* owner, KingdomsUnit& unit) -> sim::script::UnitScriptHost {
        auto& hosts = match(owner).hosts;
        if (unit.slot_index >= hosts.size())
            records::not_implemented("script host slot");
        auto& sound = match(owner).script_sounds[unit.slot_index];
        sound = {&match(owner), &unit};
        sim::script::HostServices services{owner, script_model, script_values};
        services.emit = script_effect;
        services.explode = [](void* context, KingdomsUnit& source, uint32_t piece, int32_t flags) {
            auto& state = match(context);
            sim::combat::SpreadSource origin{};
            origin.piece = match_unit_ref(state, source);
            sim::combat::cob_emit_piece_burst(
                origin, piece, static_cast<uint32_t>(flags), state.shot_env
            );
        };
        services.attach =
            [](void* context, KingdomsUnit& carrier, int32_t slot, int32_t piece, int32_t mode) {
                auto& state = match(context);
                if (!script_passenger(state, slot))
                    return;
                sim::movement::sim_link_carried_unit(
                    state.game,
                    state.walk.world.ground.carry.units,
                    &carrier,
                    match_unit_ref(state, carrier),
                    static_cast<uint16_t>(slot),
                    piece,
                    mode,
                    script_carry(state)
                );
            };
        services.drop = [](void* context, KingdomsUnit& carrier, int32_t slot) {
            auto& state = match(context);
            if (!script_passenger(state, slot))
                return;
            sim::movement::sim_drop_carried_if_clear(
                state.game,
                state.walk.world.ground.carry.units,
                match_unit_ref(state, carrier),
                static_cast<uint16_t>(slot),
                script_carry(state)
            );
        };
        services.commands.context = &sound;
        services.commands.play_sound = play_unit_script_sound;
        auto& host = hosts[unit.slot_index].emplace(unit, services);
        return {host, host.hooks()};
    };
    env.calls.release_script = [](void* owner, KingdomsUnit& unit, int32_t) {
        auto& state = match(owner);
        const auto index = unit.slot_index;
        if (index >= state.machines.size())
            records::not_implemented("script release slot");
        auto& slot = state.machines[index];
        slot.owner.reset();
        slot.object = 0;
        state.hosts[index].reset();
    };
    env.calls.bind_script = [](void* owner, KingdomsUnit& unit) {
        (void)match(owner).walk_state.script_allowance();
        sim::script::sim_bind_unit_script(match(owner).scripts, unit);
    };
    return true;
}

} // namespace match_calls

} // namespace oa::kingdoms::app

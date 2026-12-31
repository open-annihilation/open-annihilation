// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What happens when a unit acts, is hit or dies: its activity, its saved state
// and the death's explosions, wreck and announcements.

#include "match_setup.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/messages.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace oa::kingdoms::app {

namespace {

void notify_order(void* owner, oa_ref32 slot, int32_t event) {
    sim::orders::sim_or_child_flag(
        match(owner).formations.order(slot), static_cast<uint32_t>(event)
    );
}

/// Send a complete packed simulation notice through the match's active delivery mode.
template <class Record>
void broadcast_notice(void* owner, uint32_t from, const Record& record) {
    static_assert(alignof(Record) == 1, "only a packed record is sent as it is stored");
    const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
    shadow_note(match(owner), "notice", 0, bytes);
    if (match(owner).trial_turn)
        return;
    records::net_broadcast_record(match(owner).delivery, from, bytes);
}

} // namespace

namespace match_calls {

void bind_activity(Setup& setup) {
    namespace orders = sim::orders;
    auto& activity = setup.activity;
    activity.context = &setup;
    activity.player_from_ref = [](void* owner, oa_ref32 ref) -> KingdomsPlayer* {
        auto& seats = match(owner).game.players;
        return ref && ref <= std::size(seats) ? &seats[ref - 1] : nullptr;
    };
    activity.start_script =
        [](void* owner, oa_ref32 ref, const char* name, int32_t callback, int32_t immediate) {
            namespace us = oa::sim::unit_script;
            auto& state = match(owner);
            if (!ref)
                return;
            shadow_note_script(state, ref, name, std::array{immediate});
            if (state.trial_turn)
                return;
            if (callback)
                records::not_implemented("activity script callback");
            auto script = state.walk_state.unit_script(ref);
            const auto status = us::unit_script_call_name(
                script,
                name,
                state.walk_state.names(state.slots.at(ref - 1)),
                oa::sim::script_vm::find_script,
                {},
                us::CallForm::bare,
                us::ScriptRun::deferred
            );
            if (immediate && status == us::ScriptCallStatus::started)
                state.walk_state.step_script(*script.vm, 0);
        };
    activity.walk_callbacks = [](void* owner, KingdomsUnit& unit, int32_t code) {
        auto& active = match(owner);
        orders::notify_unit_callbacks(
            unit, active.nodes, code, owner, notify_order, &active.goal_store
        );
    };
    activity.send_notice = [](void* owner, uint32_t from, const orders::ActivityNotice& notice) {
        broadcast_notice(owner, from, notice);
    };
    setup.env.activity = &activity;
    setup.order_queue.activity_hooks = &activity;
    setup.order_queue.hooks.player_from_ref = activity.player_from_ref;
    auto& queue = setup.order_queue.hooks;
    queue.find_script = [](void* owner, KingdomsUnit& actor, const char* name) {
        return oa::sim::script_vm::find_script(match(owner).walk_state.names(actor), name);
    };
    queue.start_script = [](void* owner,
                            KingdomsUnit& actor,
                            int32_t index,
                            int32_t callback,
                            int32_t immediate,
                            int32_t count,
                            int32_t a,
                            int32_t b,
                            int32_t c,
                            int32_t d) {
        start_indexed_script(owner, actor.script, index, callback, immediate, count, a, b, c, d);
    };
    setup.session.hooks.script = [](void* owner,
                                    oa_ref32 ref,
                                    int32_t function,
                                    oa_ref32 callback,
                                    int32_t immediate,
                                    uint8_t count,
                                    std::array<uint32_t, 4> args) {
        // The number comes from another machine, whose script can have other functions.
        const auto* machine = match(owner).walk_state.unit_script(ref).vm;
        if (!machine || function >= static_cast<int64_t>(machine->program().entry_points.size()))
            return;
        start_indexed_script(
            owner,
            ref,
            function,
            static_cast<int32_t>(callback),
            immediate,
            count,
            static_cast<int32_t>(args[0]),
            static_cast<int32_t>(args[1]),
            static_cast<int32_t>(args[2]),
            static_cast<int32_t>(args[3])
        );
    };
    queue.send_script_call = [](void* owner,
                                uint32_t ref,
                                int32_t index,
                                int32_t count,
                                int32_t a,
                                int32_t b,
                                int32_t c,
                                int32_t d) {
        auto& state = match(owner);
        const auto* actor = state.pieces.hooks.unit_for_ref(owner, ref);
        records::net_send_script_call(
            state.session,
            *actor,
            static_cast<int16_t>(index),
            static_cast<uint8_t>(count),
            {static_cast<uint32_t>(a),
             static_cast<uint32_t>(b),
             static_cast<uint32_t>(c),
             static_cast<uint32_t>(d)}
        );
    };
    queue.weapon_slot = [](void* owner, KingdomsUnit& actor) { return chosen_spell(owner, actor); };
    queue.motion_goal = [](void* owner, const KingdomsUnit& unit) {
        auto& state = match(owner);
        const auto navigator = state.motions.at(unit.motion - 1).navigator;
        if (const auto* flight = state.env.motion.local_flyer(navigator))
            return flight->prefix.goal;
        if (const auto* flight = state.remote_flight(navigator))
            return flight->prefix.goal;
        if (navigator > state.paths.size())
            return state.remote_paths.at(navigator - state.paths.size() - 1).goal;
        return navigator ? state.paths.at(navigator - 1).goal : 0u;
    };
    queue.signal_effect = [](void* owner, KingdomsUnit& unit, int32_t code) {
        sim::combat::sim_set_weapon_busy(unit, static_cast<uint8_t>(code), {owner, clear_target});
    };
    queue.script_piece = [](void* owner,
                            uint32_t handler,
                            KingdomsUnit* unit,
                            orders::KingdomsOrder& order,
                            int32_t flags) {
        order_handler(owner, handler, unit, order, static_cast<uint32_t>(flags));
    };
    setup.pieces.hooks.run_handler = [](void* owner,
                                        const orders::ScriptKind& script,
                                        uint32_t ref,
                                        orders::KingdomsOrder& order,
                                        uint32_t flags) {
        auto* unit = match(owner).pieces.hooks.unit_for_ref(owner, ref);
        return order_handler(owner, script.handler, unit, order, flags);
    };
    setup.pieces.issue_hooks = &activity;
    setup.pieces.crt_seed = setup.env.slot_seed;
    auto& piece = setup.pieces.hooks;
    piece.context = &setup;
    piece.definition = setup.sight.definition;
    piece.player_for_seat = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    piece.unit_for_ref = [](void* owner, oa_ref32 ref) {
        auto& state = match(owner);
        return &orders::seat_selection::unit_at(
            state.game, {state.env.units, static_cast<uint32_t>(state.env.unit_count)}, ref
        );
    };
    setup.order_queue.random_state = setup.env.draw_state;
    setup.order_queue.seats = setup.build_pictures.data();
    setup.walk.world.scripts.context = &setup;
    setup.walk.world.scripts.start_named_script = start_unit_script;
    auto& world = setup.walk.world;
    world.motion.context = &setup;
    world.motion.send_activity = [](void* owner, KingdomsUnit& unit, int32_t kind, int32_t mode) {
        orders::net_send_unit_activity(
            unit, static_cast<uint32_t>(kind), static_cast<uint32_t>(mode), match(owner).activity
        );
    };
    world.motion.accumulate_phase = [](void* owner, KingdomsGame& game, int32_t phase) {
        sim::core::phases::sim_accumulate_phase_cycles(
            game.phase_timer, phase, match(owner).env.phase
        );
    };
    world.motion_plots.context = &setup;
    world.motion_plots.plot_at = [](void* owner, int32_t x, int32_t z) {
        auto& state = match(owner);
        return sim::map::map_plot_cell(state.game, state.env.plots, x, z);
    };
    world.orders = &setup.pieces;
    world.rules = setup.rules_view();
    setup.walk.worker_target = [](void* context, KingdomsUnit& worker) {
        auto& walk = *static_cast<MatchWalk*>(context);
        return sim::orders::sim_worker_target(match(walk.env.calls.context).order_queue, &worker);
    };
}

void bind_saved_units(Setup& setup) {
    setup.unit_session.type = mission_type;
    setup.order_queue.hooks.saved_unit =
        [](void* owner, uint32_t word, oa::data::save_bank::Bank& bank) {
            auto& saved = match(owner).saved_units;
            return saved.restore(saved.context, static_cast<uint16_t>(word), bank);
        };
}

void bind_death(Setup& setup) {
    auto& env = setup.env;
    auto& announcements = setup.announcements;
    auto& death = announcements.death;
    setup.status.finish.announcements = &announcements;
    setup.walk_state.announcements = &announcements;
    setup.session.death = &death;
    setup.order_queue.game = &setup.game;
    setup.order_queue.units = env.units;
    setup.order_queue.unit_count = static_cast<uint32_t>(env.unit_count);
    setup.order_queue.unit_defs = env.defs;
    setup.order_queue.orders = &setup.orders;
    setup.order_queue.hooks.context = &setup;
    setup.pieces.draw_state = env.draw_state;
    death.context = announcements.calls.context = &setup;
    announcements.calls.credit_id = [](void* owner, uint8_t slot) {
        return records::net_player_id(match(owner).session, slot);
    };
    announcements.scripts = setup.walk.world.scripts;
    announcements.scripts.query_script = [](void* owner,
                                            oa_ref32 ref,
                                            const char* name,
                                            int32_t* a,
                                            int32_t* b,
                                            int32_t* c,
                                            int32_t* d) -> int32_t {
        if (!ref)
            return 0;
        auto& state = match(owner);
        auto script = state.walk_state.unit_script(ref);
        const auto names = state.walk_state.names(state.slots.at(ref - 1));
        return sim::script::machine::query_script(
            *script.vm,
            oa::sim::script_vm::find_script(names, name),
            {a, b, c, d},
            state.walk_state.script_allowance()
        );
    };
    announcements.scripts.refresh_piece_transforms = [](void* owner, KingdomsUnit* unit) {
        auto& state = match(owner);
        auto& model = match_model(owner, unit->script_machine);
        if (!model.state || !model.geometry)
            records::not_implemented("blood model");
        present::model::hold_pose(model.held, *model.state, *unit);
        state.posed = &model;
    };
    announcements.scripts.resolve_vertices = [](void* owner, oa_ref32 ref) {
        auto* model = match(owner).posed;
        if (!model)
            records::not_implemented("blood piece vertices");
        const auto links = model->table().links;
        // The spray's direction takes a second point.
        const auto& pieces = model->state->pieces;
        const auto piece = std::ranges::find(pieces, ref, &KingdomsModelPiece::vertices);
        if (piece == pieces.end() || links.model(links.context, piece->model)->vertex_count < 2)
            return static_cast<const KingdomsPoint*>(nullptr);
        return links.vertices(links.context, ref);
    };
    announcements.calls.pieces = [](void* owner, const KingdomsUnit& unit) {
        auto& model = match(owner).models.at(unit.script_machine - 1);
        if (!model.state || !model.geometry)
            records::not_implemented("spell model");
        return model.table();
    };
    bind_hail(setup);
    setup.shot_hooks.scripts = announcements.scripts;
    setup.shot_hooks.pieces = [](void* owner, const KingdomsUnit& unit, uint32_t, int32_t) {
        return match(owner).announcements.calls.pieces(owner, unit);
    };
    auto& trails = setup.shot_hooks.trails;
    trails.context = &setup;
    trails.step = [](void* owner, oa_ref32 ref) -> uint8_t {
        auto& state = match(owner);
        return effects::render_reap_life_particles(
            flame_emitter(state, ref).list, state.flame_store
        );
    };
    trails.emit = [](void* owner,
                     oa_ref32 ref,
                     uint32_t count,
                     const sim::map::CellPoint& at,
                     const sim::map::CellPoint& velocity,
                     int32_t life) {
        auto& state = match(owner);
        auto& emitter = flame_emitter(state, ref);
        auto& store = state.flame_store;
        // The batch may use the last free slot partway through an append.
        if (store.nodes.size() - store.used < count) {
            constexpr size_t block = 8192 / sizeof(effects::ParticleNode<effects::FlameParticle>);
            state.flame_nodes.resize(store.used + std::max<size_t>(block, count));
            store.nodes = state.flame_nodes;
        }
        effects::render_splice_particle_records(emitter, store, count, at, velocity, life);
    };
    setup.shot_env.calls.release_attachment = [](void* owner, oa_ref32 ref, int32_t flags) {
        auto& state = match(owner);
        if (ref > hail_base(state)) {
            state.hail_sprays.at(ref - hail_base(state) - 1).reset();
            return;
        }
        if (ref > wave_base(state)) {
            auto& wave = state.waves.at(ref - wave_base(state) - 1);
            wave.list = {};
            wave.store = {};
            return;
        }
        auto& emitter = flame_emitter(state, ref);
        if (effects::render_release_flames(
                emitter.list,
                state.flame_store,
                static_cast<uint8_t>(flags),
                static_cast<oa_ref32>(ModelEmitter::inactive)
            ))
            state.flames.at(ref - 1).reset();
    };
    setup.shot_hooks.remote = [](void* owner,
                                 const defs::LoadedWeapon& spell,
                                 KingdomsShot& shot,
                                 sim::combat::ShotEnv& shots) {
        const auto impact = wave_impact(spell.assets.kind);
        if (!impact)
            records::not_implemented("remote effect");
        WaveContext wave{match(owner), spell.assets, shot};
        const auto area = beam_area(wave.state);
        sim::combat::sim_step_wave(wave.assets.remote, shot, shots, wave.hooks(), *impact, &area);
    };
    setup.shot_hooks.guided = [](void* owner,
                                 const KingdomsGuidedBehavior& guide,
                                 KingdomsShot& shot,
                                 sim::combat::ShotEnv& shots) {
        auto& active = match(owner);
        sim::combat::sim_step_guided_shot(
            guide, shot, shots, active.announcements, active.shot_hooks.flight
        );
    };
    announcements.calls.weapon_target = [](void* owner, KingdomsUnit& unit, uint32_t slot) {
        return sim::combat::sim_weapon_target(match(owner).shot_env, unit, slot);
    };
    announcements.calls.aim =
        [](void* owner, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return sim::combat::sim_aim_weapon(match(owner).announcements, behavior, unit, slot);
        };
    announcements.calls.direct_aim =
        announcements.calls.keep_shot = [](void* owner, oa_ref32 behavior) -> int32_t {
        return match(owner).walk_state.melee_spell(behavior);
    };
    setup.shot_env.calls.hits_unit = announcements.calls.direct_aim;
    announcements.calls.solve_aim = [](void* owner,
                                       oa_ref32 behavior,
                                       KingdomsUnit& unit,
                                       KingdomsWeaponSlot& slot,
                                       const sim::map::CellPoint& delta) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        switch (state.walk_state.spell_kind(behavior)) {
        case melee:
        case dropped:
        case remote_mind:
        case remote_frozen:
        case remote_other:
        case earthquake:
        case hail:
            // These spells leave the slot angles unchanged.
            return;
        case ballistic:
            return sim::combat::sim_store_ballistic_aim(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                unit,
                slot,
                delta,
                state.shot_env
            );
        case wandering:
            return sim::core::battle::sim_store_tick_in_pair(state.game, slot);
        default:
            return sim::combat::sim_store_aim_angles(unit, slot, delta);
        }
    };
    announcements.calls.point_range = [](void* owner,
                                         oa_ref32 behavior,
                                         const KingdomsUnit& unit,
                                         const sim::map::CellPoint& point,
                                         const KingdomsWeapon& spell) -> int32_t {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        const int32_t xyz[]{point.x, point.y, point.z};
        switch (state.walk_state.spell_kind(behavior)) {
        case melee:
            return sim::combat::sim_point_in_footprint(unit, point);
        case ballistic:
            return sim::combat::sim_ballistic_point_in_range(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                unit,
                point,
                spell,
                state.game
            );
        case dropped:
            return sim::combat::sim_forward_point_range(unit, xyz, spell);
        default:
            return sim::combat::sim_point_in_weapon_range(unit, xyz, spell);
        }
    };
    announcements.calls.unit_range = [](void* owner,
                                        oa_ref32 behavior,
                                        const KingdomsUnit& actor,
                                        const KingdomsUnit& target,
                                        const KingdomsWeapon& spell) {
        using enum defs::BehaviorKind;
        auto& state = match(owner);
        switch (match(owner).walk_state.spell_kind(behavior)) {
        case melee:
            return sim::movement::sim_footprints_overlap(actor, target, 0);
        case ballistic:
            return sim::combat::sim_ballistic_target_in_range(
                state.types.weapons.at(behavior - 1).assets.ballistic,
                actor,
                target,
                spell,
                state.game
            );
        case dropped:
            return sim::combat::sim_forward_target_range(actor, target, spell);
        default:
            return sim::combat::sim_target_in_weapon_range(actor, target, spell);
        }
    };
    announcements.calls.send_aim =
        [](void* owner, const KingdomsUnit& unit, uint16_t heading, uint16_t pitch, uint8_t slot) {
            records::net_send_aim(match(owner).session, unit, heading, pitch, slot);
        };
    announcements.calls.ready =
        [](void* owner, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return sim::combat::sim_weapon_ready(match(owner).announcements, behavior, unit, slot);
        };
    announcements.calls.slot_position = [](void*, const KingdomsWeaponSlot& slot) {
        return sim::combat::read_target(slot).position;
    };
    announcements.calls.local_route = [](void* owner) {
        return oa::netgame::match_records::
            first_machine_player_id<KingdomsPlayer, sim::core::seats::SeatAccess>(
                {match(owner).game.players, OA_KINGDOMS_PLAYER_COUNT}, sim::core::seats::seat_rules
            );
    };
    auto& carry = setup.walk.world.ground.carry;
    env.calls.send_carry_link = [](void* owner,
                                   KingdomsUnit& child,
                                   int32_t parent,
                                   int32_t piece,
                                   int32_t mode,
                                   int32_t play) {
        auto& state = match(owner);
        auto& ground = state.walk.world.ground;
        auto* carrier = parent == 0
                            ? nullptr
                            : state.pieces.hooks.unit_for_ref(owner, static_cast<oa_ref32>(parent));
        ground.send_carry_link(ground.carry, child, carrier, piece, mode, play);
    };
    carry.game = &setup.game;
    carry.context = &setup;
    carry.units = {env.units, static_cast<size_t>(env.unit_count)};
    carry.local_route = announcements.calls.local_route;
    carry.broadcast_record = [](void* owner, uint32_t from, const KingdomsCarryRecord& record) {
        const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(record)>>(record);
        return records::net_broadcast_record(match(owner).delivery, from, bytes);
    };
    carry.motion = [](void* owner, oa_ref32 ref) { return &match(owner).motions.at(ref - 1); };
    carry.seat = [](void* owner, oa_ref32 ref) -> const KingdomsPlayer* {
        return match(owner).activity.player_from_ref(owner, ref);
    };
    carry.definition = setup.sight.definition;
    carry.grid_cell = [](void* owner, const KingdomsUnit& actor) {
        return linked_cell(match(owner), actor.grid_cell);
    };
    carry.play_sound = play_transfer;
    carry.spawn_effect = [](void* owner, const sim::map::CellPoint& at, oa_ref32 picture) {
        append_sprite(match(owner), at, picture);
    };
    carry.refresh = [](void* owner, KingdomsUnit& actor) {
        auto& active = match(owner);
        ui::hud::Desktop desktop{active.game, active.walk.world.ground.carry.units};
        desktop.definitions = active.definitions;
        desktop.rules = active.rules_view();
        desktop.hooks.context = owner;
        desktop.hooks.refresh_selection = refresh_unit_panel;
        ui::hud::recheck_unit_selection(desktop, actor);
    };
    carry.queue_becarried = [](void* owner, KingdomsUnit& actor) {
        sim::orders::sim_queue_becarried(actor, match(owner).pieces);
    };
    announcements.calls.send_projectile = broadcast_notice<sim::combat::ProjectileNotice>;
    announcements.calls.send_hit = broadcast_notice<sim::combat::HitRecord>;
    announcements.calls.apply_hit = [](void* owner, const sim::combat::HitRecord& hit) {
        auto& state = match(owner);
        // Another machine can name a slot that no player's unit ever took.
        const auto seat = state.slots.at(hit.target).seat_byte;
        if (seat >= state.builders.size())
            return;
        auto& reactions = state.builders.at(seat).squad;
        sim::combat::HitEnv hit_env{state.order_queue, reactions, state.announcements.scripts};
        hit_env.blood = state.visual.pixel_sampling;
        hit_env.effects.context = owner;
        hit_env.effects.make_emitter = make_spray;
        hit_env.calls.context = owner;
        hit_env.calls.emit = emit_spray;
        hit_env.calls.model = [](void* context, oa_ref32 link) -> sim::combat::HitModel {
            auto& model = match(context).models.at(link - 1).state;
            if (!model)
                records::not_implemented("hit model");
            return {&model->object, model->pieces};
        };
        sim::combat::net_handle_weapon_hit(hit_env, hit);
    };
    setup.session.links = &carry;
    setup.session.hooks.hit = announcements.calls.apply_hit;
    setup.session.scripts = announcements.scripts;
    announcements.calls.send_death = broadcast_notice<pool::KillRecord>;
    death.credit_seat = [](void* owner, uint32_t id) {
        return records::net_find_player_slot(match(owner).session, id);
    };
    death.mark_death = [](void* owner, KingdomsUnit& unit, int32_t which) {
        match(owner).factory_controls.clear(unit.slot_index);
        sim::orders::sim_drop_order_pieces(unit, static_cast<uint32_t>(which), match(owner).pieces);
    };
    death.assign_squad = env.calls.assign_squad;
    death.stop_orders = [](void* owner, KingdomsUnit& unit, int32_t all) {
        auto& shots = match(owner).shot_env;
        sim::combat::sim_retire_owned_shots(shots, sim::combat::ref_of(shots.units, &unit), all);
    };
    bind_order_goals(setup);
    auto& nav = env.navigator_hooks;
    nav.context = &setup;
    nav.release_search = [](void* owner, oa_ref32 search, sim::movement::Navigator* path) {
        auto& state = match(owner);
        if (!search || search != state.game.ai_search)
            records::not_implemented("match path search");
        auto& unit = state.slots.at(path->unit);
        auto& motion = state.motions.at(unit.motion - 1);
        const auto slot = static_cast<oa_ref32>(path - state.paths.data()) + 1;
        auto* move = movement_class(state, motion.movement_class);
        if (!move && state.search.goal_slot == slot && state.search.footprint)
            records::not_implemented("path movement class");
        sim::movement::path_release_search_if_match(
            state.search,
            &unit,
            &motion,
            slot,
            move,
            !move ? nullptr
                  : &state.passability.grids.at(static_cast<size_t>(move - state.movement.classes))
        );
    };
    nav.set_navigator_active = [](void* owner, sim::movement::Navigator* path, int32_t active) {
        auto& state = match(owner);
        const auto& unit = state.slots.at(path->unit);
        sim::movement::path_note_path_active(
            *path,
            active,
            state.game.players[unit.seat_byte],
            state.active_paths,
            {state.env.units, state.env.map.units_end}
        );
    };
    death.stop_motion = [](void* owner, KingdomsUnit&, units::UnitMotion& block, int32_t goal) {
        auto& state = match(owner);
        state.order_queue.hooks.bind_goal(owner, block.navigator, static_cast<oa_ref32>(goal));
    };
    env.calls.release_navigator = [](void* owner, oa_ref32 ref, int32_t) {
        auto& state = match(owner);
        if (auto* flight = state.remote_flight(ref)) {
            if (flight->prefix.goal)
                state.drop_flight_goal(flight->prefix.goal);
            *flight = {};
            return;
        }
        if (ref > state.paths.size()) {
            auto& remote = state.remote_paths.at(ref - state.paths.size() - 1);
            if (remote.kind != sim::movement::navigator_kind_remote_path || remote.goal)
                records::not_implemented("release remote path goal");
            remote = {};
            return;
        }
        auto& path = state.paths.at(ref - 1);
        if (path.kind != sim::movement::navigator_kind_waypoint_path)
            records::not_implemented("release non-ground navigator");
        sim::movement::path_release_ground_path(path, state.game, state.env.navigator_hooks);
    };
    death.find_dying = setup.order_queue.hooks.find_script;
    death.run_dying = [](void* owner,
                         KingdomsUnit& unit,
                         const char* name,
                         int32_t callback,
                         int32_t now,
                         int32_t count,
                         uint8_t high,
                         int32_t a,
                         int32_t b,
                         int32_t c) {
        return start_unit_script(
            owner, unit.script, name, static_cast<oa_ref32>(callback), now, count, high, a, b, c
        );
    };
    death.run_killed = [](void* owner,
                          KingdomsUnit& unit,
                          const char* name,
                          int32_t callback,
                          int32_t now,
                          int32_t count,
                          int32_t severity,
                          uint8_t low,
                          uint8_t high,
                          int32_t tail) {
        start_unit_script(
            owner,
            unit.script,
            name,
            static_cast<oa_ref32>(callback),
            now,
            count,
            severity,
            low,
            high,
            tail
        );
    };
    death.clear_callbacks = [](void* owner, KingdomsUnit& unit) {
        sim::orders::sim_clear_unit_callbacks(match(owner).order_queue, unit, notify_order);
    };
    death.hold = [](void* owner, const KingdomsUnit& unit) -> int8_t {
        return static_cast<int8_t>(
            match(owner).models.at(unit.script_machine - 1).state->object.silhouette
        );
    };
    death.clear_hold = [](void* owner, KingdomsUnit& unit) {
        match(owner).models.at(unit.script_machine - 1).state->object.silhouette = 0;
    };
    death.announce_death =
        env.calls.send_unit_death = [](void* owner, KingdomsUnit& unit, int32_t kind) {
            sim::combat::net_send_unit_death(match(owner).announcements, unit, kind);
        };
    env.calls.mission_word_three = [](void* owner, uint32_t id) {
        auto& active = match(owner);
        if (auto* player = records::net_death_notice_player(active.game, id))
            active.env.calls.mission_word_two(owner, *player);
    };
    auto& piece = setup.pieces.hooks;
    piece.lookup_text = [](void* owner, const char* key) {
        return data::languages::translate(&match(owner).battle_labels, key);
    };
    piece.post_text =
        [](void* context, const char* line, uint32_t kind, uint32_t code, uint8_t seat) {
            auto& active = match(context);
            auto& console = active.commands.state;
            const auto playback = match_playback(active);
            const auto* previous = console.playback;
            console.playback = &playback;
            ui::console::net_handle_chat(
                console, line, static_cast<uint8_t>(kind), static_cast<uint16_t>(code), seat
            );
            console.playback = previous;
        };
    env.calls.mission_word_two = [](void* owner, KingdomsPlayer& player) {
        ui::hud::DeathTextHooks hooks{};
        hooks.context = owner;
        hooks.lookup = match(owner).pieces.hooks.lookup_text;
        hooks.post =
            [](void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat) {
                auto& active = match(context);
                if (active.room)
                    active.session.hooks.chat(context, line, kind, code, seat);
                else {
                    auto& orders = active.pieces.hooks;
                    orders.post_text(orders.context, line, kind, code, seat);
                }
            };
        ui::hud::ui_hud_post_death_text(player, match(owner).runtime_seed, hooks);
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app

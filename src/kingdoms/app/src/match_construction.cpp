// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The construction order: building, helping to build, repairing and producing
// in a factory.

#include "match_setup.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/site_kickout.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <bit>
#include <cstdint>

namespace oa::kingdoms::app {

namespace {

/// Raising a unit from a feature: the feature under the order, its remains and
/// the unit that stands up in its place.
void bind_feature_raising(Setup& state, sim::orders::ConstructionEnv& env) {
    namespace orders = sim::orders;
    namespace features = sim::features;
    env.feature_anims = state.feature_objects.animations.data();
    env.goals = &state.goal_store;
    env.goal_links = point_links();
    auto& calls = env.hooks;
    calls.begin_flight = begin_order_flight;
    calls.attach_goal = state.order_queue.hooks.replace_goal;
    calls.side_of = [](void* owner, const KingdomsUnitDef& type) {
        const auto& alerts = match(owner).alerts;
        return &alerts.side(alerts.context, type.side);
    };
    calls.resurrect_kind = [](void* owner, const sim::map::MapPlot* plot) {
        return static_cast<uint8_t>(match(owner).pieces.choice.feature_can_resurrect(owner, plot));
    };
    calls.animate_kind = [](void* owner, const sim::map::MapPlot* plot) {
        return static_cast<uint8_t>(match(owner).pieces.choice.feature_can_animate(owner, plot));
    };
    calls.locate_feature = [](void* owner,
                              const sim::map::CellPoint& position,
                              orders::FeatureWords* over,
                              orders::FeatureWords* out) -> uint32_t {
        const auto& objects = match(owner).feature_objects;
        uint32_t cell{};
        uint32_t footprint{};
        const auto index = features::sim_feature_at_point(
            objects.game, objects.plots, objects.definitions, position, &cell, &footprint
        );
        *over = std::bit_cast<orders::FeatureWords>(cell);
        *out = std::bit_cast<orders::FeatureWords>(footprint);
        return index;
    };
    calls.definition_id = mission_type;
    calls.anim_follow = [](void*, features::FeatureAnimation& remains) -> uint32_t {
        return remains.model;
    };
    calls.store_decompose = [](void*, features::FeatureAnimation& remains, uint32_t time) {
        remains.decompose_time = time;
    };
    calls.copy_anim_pose = [](void*, features::FeatureAnimation& remains, KingdomsUnit& raised) {
        raised.bank = static_cast<uint16_t>(remains.angle_xy);
        raised.heading = static_cast<uint16_t>(remains.angle_xz);
        raised.pitch = static_cast<uint16_t>(remains.angle_yz);
    };
    calls.mark_cell = [](void* owner, const sim::map::MapPlot* plot, uint32_t force) {
        auto& objects = match(owner).feature_objects;
        auto* cell =
            plot ? &objects.plots[static_cast<size_t>(plot - objects.plots.data())] : nullptr;
        (void)features::net_test_feature_cell(objects, cell, force);
    };
    calls.mission_kind = [](void* owner, uint32_t mission) {
        const auto& hooks = match(owner).hooks;
        return static_cast<int32_t>(hooks.session_kind(owner, mission));
    };
    calls.send_note = [](void* owner, uint32_t seat, const orders::FeatureCellNote& note) {
        const auto& events = match(owner).feature_events;
        const features::FeatureEvent change{
            note.code, static_cast<uint16_t>(note.cell_x), static_cast<uint16_t>(note.cell_z)
        };
        events.broadcast(events.context, seat, change);
    };
    calls.finish_spawn =
        [](void* owner, KingdomsUnit& builder, KingdomsUnit& raised, uint32_t mode) {
            complete_product(owner, &builder, &raised, static_cast<int32_t>(mode));
        };
    calls.bind_effect = [](void* owner, KingdomsUnit& raised, uint32_t art) {
        auto& state = match(owner);
        if (art)
            start_animation(
                state, match_model(owner, raised.script_machine).state->object.foreground, art, 0
            );
    };
}

} // namespace

namespace match_calls {

int32_t construction_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    ConstructionKind kind
) {
    namespace orders = sim::orders;
    orders::ConstructionEnv env{};
    env.game = &state.game;
    env.unit_defs = state.env.defs;
    env.feature_defs = state.env.map.features;
    env.plots = state.env.plots;
    env.map_world = state.env.map;
    env.footprint = state.env.footprint;
    env.random_state = state.env.draw_state;
    env.rules = state.rules_view();
    env.factories = state.factory_controls.on() ? &state.factory_controls : nullptr;
    auto& calls = env.hooks;
    bind_build_completion(state, calls);
    calls.unit_at = state.pieces.hooks.unit_for_ref;
    calls.unit_chatter = unit_chatter;
    calls.script_index = state.pieces.hooks.script_id_by_name;
    calls.clear_bound = clear_order_goal;
    calls.sleep_order = sleep_order;
    calls.clear_weapon = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
        sim::combat::sim_clear_weapon_busy(
            actor, static_cast<uint8_t>(slot), {owner, clear_target}
        );
    };
    calls.free_weapon = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
        sim::combat::sim_set_weapon_busy(actor, static_cast<uint8_t>(slot), {owner, clear_target});
    };
    calls.pool_of = [](void* owner, const KingdomsPlayer& seat) {
        return seat.float_object ? &match(owner).pools.at(seat.float_object - 1) : nullptr;
    };
    if ((kind == ConstructionKind::building || kind == ConstructionKind::mobile) &&
        order.count > 0 && order.count < state.env.def_count)
        env.yard = state.types.units.at(state.env.defs[order.count].id).assets.yard.data();
    calls.snap_position = [](void* owner, const KingdomsUnitDef& def, sim::map::CellPoint& pos) {
        sim::map::CellHeightHooks heights{};
        heights.context = owner;
        heights.footprint_height = [](void* context, const KingdomsUnitDef* type, uint32_t cell) {
            auto& active = match(context);
            const auto& yard = active.types.units.at(type->id).assets.yard;
            return sim::map::map_footprint_base_height(*type, yard.data(), cell, active.env.map);
        };
        sim::map::map_snap_immobile_to_cell(def, pos.x, pos.y, pos.z, heights);
    };
    calls.place_unit = [](void* owner, const orders::PlaceCall& call) {
        return units::sim_place_unit(
            match(owner).env,
            call.seat,
            call.type,
            call.pos_x,
            call.pos_y,
            call.pos_z,
            static_cast<int32_t>(call.zero_a),
            call.one_a,
            call.zero_b,
            static_cast<int32_t>(call.one_b),
            static_cast<int32_t>(call.zero_c)
        );
    };
    calls.rebind = [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* target) {
        orders::order_rebind_target(piece, target, match(owner).order_queue);
    };
    calls.queue_script = [](void* owner, const orders::ScriptCall& call) {
        orders::order_issue_built(
            call.index,
            static_cast<int32_t>(call.one),
            *call.subject,
            call.builder,
            nullptr,
            static_cast<int32_t>(call.extra[1]),
            static_cast<int32_t>(call.extra[2]),
            static_cast<int32_t>(call.extra[3]),
            static_cast<int32_t>(call.extra[4]),
            nullptr,
            nullptr,
            match(owner).order_queue
        );
    };
    calls.motion_flags = [](void* owner, const KingdomsUnit& actor) {
        return match(owner).motions.at(actor.motion - 1).flags;
    };
    calls.heading_between =
        [](void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
            return static_cast<uint16_t>(sim::movement::sim_heading_between_points(from, to));
        };
    calls.allocate_order = take_match_order;
    calls.fill_order = [](void* owner,
                          orders::KingdomsOrder& made,
                          uint8_t kind,
                          KingdomsUnit* target,
                          uint16_t heading) {
        orders::order_construct(
            made, kind, target, nullptr, heading, 0, 0, 0, 0, 0, 0, 0, 0, match(owner).order_queue
        );
    };
    calls.attach_order = [](void* owner, KingdomsUnit& builder, orders::KingdomsOrder* made) {
        orders::order_queue_at_head(builder, made, match(owner).order_queue);
    };
    calls.start_building =
        [](void* owner, KingdomsUnit& builder, orders::KingdomsOrder& piece, uint32_t delta) {
            orders::sim_script_start_building(
                builder, piece, static_cast<uint16_t>(delta), match(owner).order_queue
            );
        };
    calls.advance_build = advance_construction;
    calls.emit_effect = emit_build_effect;
    calls.run_script = [](void* owner, KingdomsUnit& builder, const char* name) {
        match(owner).activity.start_script(owner, builder.script, name, 0, 1);
    };
    calls.store_cell =
        [](void* owner, orders::KingdomsOrder& piece, uint32_t origin, uint32_t footprint) {
            orders::order_attach_rect(piece, origin, footprint, match(owner).order_queue);
        };
    calls.retarget = [](void* owner, orders::KingdomsOrder& piece, uint8_t kind) {
        orders::order_set_kind(piece, kind, match(owner).order_queue);
    };
    calls.can_help_build = state.pieces.choice.can_help_build;
    calls.clear_site =
        [](void* owner, KingdomsUnit& builder, const KingdomsUnitDef& built, uint32_t cells) {
            auto& active = match(owner);
            (void)orders::clear_build_site(
                builder,
                built,
                cells,
                {.map = &active.env.map,
                 .footprint = &active.env.footprint,
                 .context = owner,
                 .definition_of = [](void* context, const KingdomsUnit& unit)
                     -> const KingdomsUnitDef* { return unit_definition(context, unit); },
                 .order_of = [](void* context,
                                const KingdomsUnit& unit) -> const orders::KingdomsOrder* {
                     return orders::order_from_slot(match(context).order_queue, unit.node_list);
                 },
                 .kind_named = [](void* context, const char* name) -> uint8_t {
                     auto& queue = match(context).order_queue;
                     return queue.hooks.kind_for_name(queue.hooks.context, name);
                 },
                 .give_move =
                     [](void* context, KingdomsUnit& unit, uint8_t kind, const int32_t* point) {
                         constexpr int32_t replace_orders = 0, as_a_plain_order = 0;
                         orders::order_issue_built(
                             kind,
                             replace_orders,
                             unit,
                             nullptr,
                             point,
                             0,
                             0,
                             as_a_plain_order,
                             0,
                             nullptr,
                             nullptr,
                             match(context).order_queue
                         );
                     }}
            );
        };
    calls.can_build_mobile = [](void* owner, KingdomsUnit& actor, KingdomsUnit& target) -> int32_t {
        return match(owner).pieces.choice.can_help_build(owner, actor, target);
    };
    calls.can_repair = state.pieces.choice.can_repair;
    if (kind == ConstructionKind::flying_help) {
        auto help = state.named_build;
        help.unit_from_ref = calls.unit_at;
        help.chatter = calls.unit_chatter;
        help.clear_subject = [](void* owner, orders::KingdomsOrder& piece, int32_t) {
            orders::order_rebind_target(piece, nullptr, match(owner).order_queue);
        };
        help.begin_query = calls.can_build_mobile;
        help.run_script = [](void* owner,
                             KingdomsUnit& actor,
                             const char* name,
                             int32_t callback,
                             int32_t immediate) {
            match(owner).activity.start_script(owner, actor.script, name, callback, immediate);
        };
        help.begin_flight = begin_order_flight;
        help.set_goal_heading = [](void*, void* goal, uint16_t heading) {
            orders::air_goal_set_bearing(*static_cast<orders::OrderTarget*>(goal), heading);
        };
        help.notify_unit = state.activity.walk_callbacks;
        help.heading_between = flight_heading;
        help.turn_toward = calls.start_building;
        help.advance_build = calls.advance_build;
        help.step_script =
            [](void* owner, KingdomsUnit& actor, int32_t direction, int32_t sequence) {
                emit_build_effect(owner, actor.script_machine, direction, sequence);
            };
        help.queue_park = [](void* owner, const orders::ParkCall& call) {
            orders::order_issue_built(
                call.index,
                call.one,
                *call.target,
                nullptr,
                nullptr,
                call.distance,
                call.tail_0,
                call.tail_1,
                call.tail_2,
                nullptr,
                nullptr,
                match(owner).order_queue
            );
        };
        return orders::sim_order_vtol_mobile_build(
            unit,
            order,
            flags,
            unit.held_altitude,
            state.game,
            *env.random_state,
            state.order_queue,
            help
        );
    }
    if (kind == ConstructionKind::repair) {
        calls.clear_piece = [](void*, KingdomsUnit&, orders::KingdomsOrder& piece) {
            (void)orders::sim_clear_piece_bit(0, piece);
        };
        calls.advance_repair = [](void* owner,
                                  KingdomsUnit& builder,
                                  KingdomsUnit& target,
                                  float amount,
                                  uint32_t charge) {
            return match(owner).walk_state.repair(
                builder, target, amount, static_cast<uint8_t>(charge)
            );
        };
        return orders::sim_order_repair(unit, order, flags, env);
    }
    calls.count_type = [](void* owner, uint8_t seat, uint16_t type) {
        auto& active = match(owner);
        return static_cast<uint32_t>(sim::ai::knowledge::sim_live_type_count(
            active.game, active.knowledge.at(seat).value(), type
        ));
    };
    calls.allow_type = [](void* owner, uint8_t seat, uint16_t type, uint32_t count) {
        auto& active = match(owner);
        return static_cast<uint32_t>(
            active.env.calls.seat_type_limit(owner, seat, type, static_cast<int32_t>(count))
        );
    };
    if (kind == ConstructionKind::resurrect || kind == ConstructionKind::flying_resurrect) {
        bind_feature_raising(state, env);
        return kind == ConstructionKind::resurrect
                   ? orders::sim_order_from_feature(unit, order, flags, env)
                   : orders::sim_order_vtol_resurrect(unit, order, flags, env);
    }
    if (kind == ConstructionKind::flying || kind == ConstructionKind::flying_repair) {
        orders::SeatEnv flight{};
        flight.random_state = env.random_state;
        flight.queue = state.order_queue;
        flight.rules = env.rules;
        flight.goal_hooks = point_links();
        flight.class_hooks = state.walk.world.motion;
        flight.ground_hooks = state.walk.world.ground;
        flight.links.definition = unit_definition(&state, unit);
        flight.links.seat = unit_owner(&state, unit);
        auto& hooks = flight.hooks;
        hooks.context = &state;
        hooks.motion_from = [](void* owner, uint32_t ref) {
            return &match(owner).motions.at(ref - 1);
        };
        if (unit.motion)
            flight.links.motion = hooks.motion_from(&state, unit.motion);
        hooks.script_id = calls.script_index;
        hooks.follow_near = [](void*,
                               KingdomsUnit& actor,
                               orders::KingdomsOrder& piece,
                               int32_t limit) {
            return orders::sim_mark_unless_script_bit(actor, piece, static_cast<uint32_t>(limit));
        };
        hooks.attach_goal = flight.queue.hooks.replace_goal;
        hooks.start_line = state.activity.start_script;
        hooks.cell_open = check_landing_cells;
        hooks.clear_site = calls.clear_site;
        hooks.prepare_site = calls.snap_position;
        hooks.place_unit = [](void* owner,
                              uint8_t seat,
                              uint16_t type,
                              int32_t x,
                              int32_t y,
                              int32_t z,
                              int32_t selector,
                              int32_t merge,
                              int32_t slot,
                              int32_t gate,
                              int32_t pool) -> oa_ref32 {
            auto& active = match(owner);
            auto* placed = units::sim_place_unit(
                active.env,
                seat,
                type,
                x,
                y,
                z,
                selector,
                static_cast<uint32_t>(merge),
                static_cast<uint32_t>(slot),
                gate,
                pool
            );
            return placed ? match_unit_ref(active, *placed) : 0;
        };
        hooks.rebind = [](void* owner, orders::KingdomsOrder& piece, uint32_t ref) {
            auto& active = match(owner);
            auto* target = ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
            orders::order_rebind_target(piece, target, active.order_queue);
        };
        hooks.blocked_count = calls.count_type;
        hooks.report_blocked = [](void* owner, uint8_t seat, uint16_t type, uint32_t count) {
            return match(owner).env.calls.seat_type_limit(
                owner, seat, type, static_cast<int32_t>(count)
            );
        };
        hooks.clear_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            match(owner).walk.world.ground.clear_weapon_busy(owner, &actor, slot);
        };
        hooks.free_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_set_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        hooks.advance_build = calls.advance_build;
        hooks.emit_spark = calls.emit_effect;
        hooks.say = calls.unit_chatter;
        hooks.definition_of = state.sight.definition;
        hooks.definition_at = [](void* owner, uint32_t, int32_t index) {
            auto& active = match(owner);
            return active.sight.definition(owner, static_cast<uint32_t>(index));
        };
        hooks.unit_from = calls.unit_at;
        hooks.player_from = flight.queue.hooks.player_from_ref;
        hooks.pool_from = [](void* owner, uint32_t ref) -> const KingdomsPlayerPool* {
            return &match(owner).pools.at(ref - 1);
        };
        if (kind == ConstructionKind::flying_repair) {
            hooks.repair_allowed = [](void* owner, KingdomsUnit& actor, KingdomsUnit& target) {
                return match(owner).pieces.choice.can_repair(owner, actor, target);
            };
            hooks.apply_repair = [](void* owner,
                                    KingdomsUnit& actor,
                                    KingdomsUnit& target,
                                    float amount,
                                    int32_t charge) {
                (void)match(owner).walk_state.repair(
                    actor, target, amount, static_cast<uint8_t>(charge)
                );
            };
            return orders::sim_order_vtol_repair(unit, order, flags, state.game, flight);
        }
        return orders::sim_order_vtol_build(unit, order, flags, state.game, flight);
    }
    if (kind == ConstructionKind::building) {
        orders::FactoryHooks factory{};
        factory.context = &state;
        factory.refresh_weapons = refresh_structure;
        factory.carry = calls.carry_link;
        factory.complete =
            [](void* owner, KingdomsUnit& builder, KingdomsUnit* product, int32_t mode) {
                complete_product(owner, &builder, product, mode);
                auto& active = match(owner);
                if (!product || !active.picture)
                    return;
                const auto slot = product->slot_index;
                if (active.picture->view_unit == slot && product->build_remaining == 0 &&
                    (product->flags & OA_KINGDOMS_UNIT_ALIVE)) {
                    *active.report << "Factory slot " << builder.slot_index << " completed slot "
                                   << slot << ".\n";
                }
            };
        factory.damage = submit_local_hit;
        factory.query_piece = [](void* owner, KingdomsUnit& builder) {
            auto& scripts = match(owner).announcements.scripts;
            int32_t piece = -1;
            scripts.query_script(
                scripts.context, builder.script, "QueryBuildInfo", &piece, nullptr, nullptr, nullptr
            );
            return piece;
        };
        factory.position = [](void* owner, KingdomsUnit& builder, int32_t piece) {
            sim::map::CellPoint point{};
            return *match(owner).walk.world.motion.piece_world_position(
                owner, &point, builder, piece
            );
        };
        factory.nano_piece = [](void* owner, KingdomsUnit& builder) {
            auto& a = match(owner).announcements;
            (void)sim::script::calls::sim_query_nano_piece(
                builder, a.calls.pieces(owner, builder), a.scripts
            );
        };
        factory.queue_again = [](void* owner, KingdomsUnit& builder, uint8_t kind, uint32_t type) {
            orders::sim_adjust_piece_count(builder, kind, type, 1, match(owner).pieces);
        };
        return orders::audio_chatter_for_construction(
            unit, order, flags, env, state.order_queue, factory
        );
    }
    return kind == ConstructionKind::help ? orders::sim_order_mobile_build(unit, order, flags, env)
                                          : orders::sim_order_build(unit, order, flags, env);
}

} // namespace match_calls

} // namespace oa::kingdoms::app

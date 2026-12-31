// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ground order: standing, movement, combat, transport and patrol orders of
// a unit.

#include "match_setup.hpp"

#include "oa/kingdoms/app/brain_order.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/air_patrol.hpp"
#include "oa/kingdoms/sim/orders/air_strike.hpp"
#include "oa/kingdoms/sim/orders/chase_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/vtol_flight.hpp"
#include "oa/kingdoms/sim/orders/vtol_formation.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::app {

namespace {

/// Air formations use a seat reference for the same counts ground steering reads.
template <auto Read>
int32_t flight_slot(void* owner, uint32_t ref, uint32_t number) {
    auto* seat = match(owner).activity.player_from_ref(owner, ref);
    if (!seat)
        return Read(nullptr, static_cast<int32_t>(number), nullptr);
    return steering_slot<Read>(owner, seat, static_cast<int32_t>(number));
}

/// An aircraft following a live unit holds a link in the order queue's goal store.
struct FlightLink {
    Setup& active;
    uint8_t* bytes{};

    /// The goal services that rebind this link when its unit changes.
    sim::movement::GoalHooks hooks() {
        auto links = point_links();
        links.context = this;
        links.link_rebind = [](void* owner,
                               sim::movement::AirborneLink* link,
                               KingdomsUnit* subject) {
            auto& bound = *static_cast<FlightLink*>(owner);
            const auto offset = static_cast<size_t>(bound.bytes - bound.active.goal_bytes.data());
            const auto token = static_cast<oa_ref32>(offset / sim::orders::goal_slot_bytes + 1);
            sim::orders::rebind_flying_goal_link(bound.active.order_queue, token, *link, subject);
        };
        return links;
    }
};

/// Builds a goal that stays with a unit, in the slot the goal store gave.
void follow_unit_goal(
    Setup& active,
    sim::orders::OrderTarget& goal,
    const sim::orders::KingdomsOrder& piece,
    KingdomsUnit& subject
) {
    FlightLink binding{active, reinterpret_cast<uint8_t*>(&goal)};
    auto tables = sliding_links(active);
    tables.selected_slot = chosen_spell;
    tables.weapon = [](void* context, oa_ref32 ref) -> const KingdomsWeapon& {
        return *match(context).pieces.choice.weapon_of(context, ref);
    };
    sim::orders::air_goal_follow_unit(goal, piece, subject, binding.hooks(), tables);
}

/// The answer of a step that ends its order because the unit cannot do it.
constexpr int32_t cannot_run = 7;

/// Whether a special attack has a next step: the attack that suits the unit
/// against its target, or against nothing when `target` is 0. A unit without
/// the weapon can still fly over a target or face it, but not fire at a place.
bool can_attack(
    Setup& state,
    const sim::orders::GroundOrderHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint32_t target
) {
    constexpr uint32_t attack_command = 3;
    KingdomsUnit* other = target == 0 ? nullptr : hooks.unit_at(hooks.context, target);
    const uint8_t next =
        hooks.choose_script(hooks.context, attack_command, unit, other, nullptr, 0);
    return next != 0 && (next != state.labels.find("Suppress") || has_special_weapon(unit, def));
}

} // namespace

namespace match_calls {

int32_t ground_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    GroundAction action
) {
    namespace orders = sim::orders;
    orders::OrderEnv env{};
    env.random_state = state.env.draw_state;
    env.rules = state.rules_view();
    env.units_begin = state.env.units;
    env.units_end = state.env.map.units_end;
    env.orders = &state.orders;
    env.seats = state.order_queue.seats;
    env.gathered = state.candidates.data();
    env.gathered_capacity = static_cast<int32_t>(state.candidates.size());
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.named_kind = state.order_queue.hooks.kind_for_name;
    hooks.unit_definition = unit_definition;
    hooks.player_of = state.order_queue.hooks.player_from_ref;
    hooks.unit_at = state.pieces.hooks.unit_for_ref;
    hooks.credit_at = [](void* owner, oa_ref32 credit) {
        auto& active = match(owner);
        return sim::combat::unit_from({active.env.units, active.env.map.units_end}, credit);
    };
    hooks.order_at = [](void* owner, uint32_t ref) { return match(owner).formations.order(ref); };
    hooks.visit_area = [](void* owner,
                          orders::AreaKind,
                          KingdomsPlayer& seat,
                          KingdomsUnit& actor,
                          int32_t radius,
                          const int32_t* position,
                          orders::NearbyUnitList& out) {
        auto& active = match(owner);
        sim::map::CellPoint center{};
        std::memcpy(static_cast<void*>(&center), position, sizeof center);
        const auto targets = patrol_targets(active, seat, actor, center, radius);
        if (targets.size() > static_cast<size_t>(out.capacity - out.count))
            records::not_implemented("list full: patrol candidates");
        const auto& links = active.builders.at(seat.index).squad.links;
        for (const auto ref : targets)
            out.units[out.count++] = links.unit_at(links.context, ref);
    };
    hooks.find_subject = [](void* owner, KingdomsUnit& actor) -> KingdomsUnit* {
        auto& active = match(owner);
        auto search = active.order_queue;
        orders::NearbyUnitList gathered{
            active.candidates.data(), 0, static_cast<int32_t>(active.candidates.size())
        };
        search.gathered = &gathered;
        search.nearby_hooks = &active.ai_hooks.at(actor.seat_byte).orders.nearby;
        const auto ref = orders::order_pick_nearby_builder(actor, search);
        return ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
    };
    hooks.find_feature =
        [](void* owner, KingdomsUnit& actor, int32_t radius, int32_t* position) -> int32_t {
        sim::map::CellPoint found{};
        const sim::map::CellPoint from{actor.pos_x - radius, actor.pos_y, actor.pos_z - radius};
        const sim::map::CellPoint to{actor.pos_x + radius, actor.pos_y, actor.pos_z + radius};
        if (nearest_feature(owner, actor, from, to, found) == 0)
            return 0;
        position[0] = found.x;
        position[1] = found.y;
        position[2] = found.z;
        return 1;
    };
    hooks.pool_of = [](void* owner, const KingdomsPlayer& seat) -> const KingdomsPlayerPool* {
        return seat.float_object ? &match(owner).pools.at(seat.float_object - 1) : nullptr;
    };
    hooks.sleep_order = sleep_order;
    hooks.scale_build = [](void* owner, KingdomsUnit& actor, int32_t amount) {
        orders::SeatEnv progress{};
        progress.hooks.context = owner;
        progress.hooks.advance_build = advance_construction;
        orders::sim_scale_build_progress(actor, amount, progress);
    };
    hooks.assign_squad = state.env.calls.assign_squad;
    hooks.detach_unit = leave_formation;
    hooks.drop_pieces = state.order_queue.hooks.drop_marked_orders;
    hooks.issue_order = [](void* owner, const orders::IssuedOrder& call) {
        std::array<int32_t, 3> words{};
        if (call.point)
            std::memcpy(words.data(), call.point, sizeof words);
        orders::order_issue_built(
            call.kind,
            call.number,
            *call.unit,
            call.other,
            call.point ? words.data() : nullptr,
            call.first,
            call.second,
            0,
            0,
            nullptr,
            nullptr,
            match(owner).order_queue
        );
    };
    hooks.replace_bound = clear_order_goal;
    hooks.within_span = [](void* owner, KingdomsUnit& actor, int32_t mode, int32_t level) {
        return orders::sim_order_within_span(
            actor, mode, level, formation_view(match(owner), actor)
        );
    };
    hooks.span_point = [](void* owner,
                          int32_t* out,
                          KingdomsUnit& actor,
                          int32_t blend,
                          int32_t listed) -> const int32_t* {
        sim::map::CellPoint point{};
        (void)orders::sim_order_span_point(
            point, actor, blend, listed, formation_view(match(owner), actor)
        );
        std::memcpy(out, &point, sizeof point);
        return out;
    };
    hooks.aim_order =
        [](void* owner, orders::KingdomsOrder& piece, const int32_t* point, int32_t radius) {
            orders::order_attach_circle(
                piece, point, static_cast<uint32_t>(radius), match(owner).order_queue
            );
        };
    bind_slot_changes(hooks);
    hooks.refresh_weapon_slots = refresh_structure;
    hooks.prepare_park = [](void* owner, KingdomsUnit& actor, orders::KingdomsOrder& piece) {
        orders::order_ensure_parked(actor, piece, match(owner).order_queue);
    };
    hooks.queue_chosen = [](void* owner,
                            KingdomsUnit& actor,
                            KingdomsUnit* other,
                            uint32_t engage,
                            const int32_t* position,
                            int32_t counted,
                            int32_t force) {
        std::array<int32_t, 3> point{};
        if (position)
            std::memcpy(point.data(), position, sizeof point);
        return orders::sim_queue_chosen_order(
            actor,
            *other,
            static_cast<int32_t>(engage),
            position ? point.data() : nullptr,
            counted,
            force,
            match(owner).order_queue
        );
    };
    hooks.construct_order = construct_match_order;
    hooks.category_table = category_table;
    hooks.piece_query = [](void* owner, KingdomsUnit& actor) {
        return static_cast<uint8_t>(chosen_spell(owner, actor));
    };
    hooks.weapon_method = [](void* owner, oa_ref32 ref, uint32_t method) {
        return spell_behavior(owner, order_spell(owner, ref), static_cast<int32_t>(method));
    };
    hooks.weapon_reach_addend = [](void* owner, oa_ref32 ref) {
        return order_spell(owner, ref).range;
    };
    hooks.weapon_limit_bits = [](void* owner, oa_ref32 ref) {
        return order_spell(owner, ref).flags;
    };
    hooks.weapon_accepts = [](void* owner, oa_ref32 ref, KingdomsUnit& subject) {
        return spell_damage(owner, order_spell(owner, ref), subject);
    };
    hooks.queue_order = [](void* owner, KingdomsUnit& actor, orders::KingdomsOrder& piece) {
        orders::order_queue_at_head(actor, &piece, match(owner).order_queue);
    };
    hooks.destroy_order = [](void* owner, orders::KingdomsOrder& piece) {
        orders::order_destroy(piece, match(owner).order_queue);
    };
    hooks.choose_script = [](void* owner,
                             uint32_t code,
                             KingdomsUnit& actor,
                             KingdomsUnit* other,
                             const int32_t* position,
                             uint32_t last) {
        orders::OrderPoint point{};
        if (position)
            std::memcpy(static_cast<void*>(&point), position, sizeof point);
        return choose_match_script(owner, code, actor, other, position ? &point : nullptr, last);
    };
    const auto& def = *unit_definition(&state, unit);
    auto queue = state.order_queue;
    orders::NearbyUnitList gathered{env.gathered, 0, env.gathered_capacity};
    queue.gathered = &gathered;
    queue.nearby_hooks = &state.ai_hooks.at(unit.seat_byte).orders.nearby;
    switch (action) {
    case GroundAction::seek_pickup:
        hooks.can_load = state.pieces.choice.can_load;
        return orders::sim_order_move_ground(env, unit, order, flags);
    case GroundAction::pickup:
    case GroundAction::unload:
    case GroundAction::air_unload:
    case GroundAction::air_pickup:
    case GroundAction::air_step_out:
    case GroundAction::air_follow:
    case GroundAction::strafe:
    case GroundAction::evade:
    case GroundAction::seek_attack:
    case GroundAction::seek_guard:
    case GroundAction::air_strike:
    case GroundAction::bombing:
    case GroundAction::hover:
    case GroundAction::air_patrol:
    case GroundAction::air_land:
    case GroundAction::air_standby:
    case GroundAction::air_formation:
    case GroundAction::fly: {
        namespace movement = sim::movement;
        orders::VtolFormationHooks flight{};
        flight.release_formation = leave_formation;
        flight.clear_hold = queue.hooks.drop_marked_orders;
        flight.context = &state;
        flight.definition_of = unit_definition;
        flight.unit_from_ref = hooks.unit_at;
        flight.credit_at = hooks.credit_at;
        flight.player_from_ref = queue.hooks.player_from_ref;
        flight.weapon_from_ref = state.pieces.choice.weapon_of;
        flight.selected_weapon = queue.hooks.weapon_slot;
        flight.engage = hooks.reach_slot;
        flight.category_bit = [](void* owner, uint32_t link, uint16_t type) -> int32_t {
            return orders::category_contains(category_table(owner, link), type);
        };
        flight.behavior_range = melee_query;
        flight.behavior_stone = stone_query;
        flight.behavior_freeze = freeze_query;
        flight.weapon_accepts = [](void* owner, const KingdomsWeapon& weapon, KingdomsUnit& other) {
            return spell_damage(owner, weapon, other);
        };
        flight.script_id_of = state.pieces.hooks.script_id_by_name;
        flight.wait_order = sleep_order;
        flight.within_span = hooks.within_span;
        flight.pick_builder = hooks.find_subject;
        flight.choose_script = [](void* owner,
                                  int32_t command,
                                  KingdomsUnit& actor,
                                  KingdomsUnit* other,
                                  const orders::WorldPos* point,
                                  int32_t trailing) {
            return choose_match_script(
                owner,
                static_cast<uint32_t>(command),
                actor,
                other,
                point,
                static_cast<uint32_t>(trailing)
            );
        };
        flight.make_order = [](void* owner, const orders::OrderDraft& draft) {
            auto& made = orders::order_store_take(match(owner).order_queue);
            std::array<int32_t, 3> point{};
            if (draft.goal)
                point = {draft.goal->x, draft.goal->y, draft.goal->z};
            construct_match_order(
                owner,
                made,
                {draft.script_id,
                 draft.subject,
                 draft.goal ? point.data() : nullptr,
                 draft.heading_seed,
                 draft.tag,
                 draft.span,
                 draft.area_a.x,
                 draft.area_a.y,
                 draft.area_a.z,
                 draft.area_b.x,
                 draft.area_b.y,
                 draft.area_b.z}
            );
            return &made;
        };
        flight.queue_order = hooks.queue_order;
        flight.destroy_order = hooks.destroy_order;
        flight.span_point = [](void* owner,
                               orders::WorldPos& out,
                               KingdomsUnit& actor,
                               int32_t blend,
                               int32_t listed) {
            return orders::sim_order_span_point(
                out, actor, blend, listed, formation_view(match(owner), actor)
            );
        };
        flight.busy_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_set_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        flight.prepare_flight = begin_order_flight;
        flight.heading_between = flight_heading;
        flight.apply_move = [](
                                void* owner, orders::KingdomsOrder& piece, orders::OrderTarget* goal
                            ) { attach_flight_goal(owner, piece, goal); };
        const auto altitude = [](void*, const KingdomsUnit& actor) { return actor.held_altitude; };
        if (action == GroundAction::evade) {
            auto evade = state.named_build;
            evade.context = &state;
            evade.unit_from_ref = flight.unit_from_ref;
            evade.unit_definition = flight.definition_of;
            evade.within_span = flight.within_span;
            evade.heading_between = flight.heading_between;
            const auto& search = state.ai_hooks.at(unit.seat_byte).orders.nearby;
            evade.motion_word = search.motion_marks;
            evade.slot_weapon = search.slot_weapon;
            evade.weapon_slot = [](void* owner, const KingdomsUnit& actor) {
                return static_cast<uint8_t>(chosen_spell(owner, actor));
            };
            evade.release_follow = leave_formation;
            evade.bind_area_goal = flight_seek;
            evade.aim_goal = [](void*, void* bytes, uint16_t heading) {
                orders::seek_goal_set_heading(*static_cast<orders::SeekGoal*>(bytes), heading);
            };
            return orders::sim_order_vtol_reclaim_area(
                unit,
                order,
                flags,
                unit.held_altitude,
                state.game,
                *state.env.draw_state,
                queue,
                evade
            );
        }
        if (action == GroundAction::hover || action == GroundAction::air_strike ||
            action == GroundAction::strafe || action == GroundAction::bombing) {
            orders::AirHooks air{};
            air.context = &state;
            air.pick_nearby = hooks.find_subject;
            air.queue_chosen = [](void* owner,
                                  KingdomsUnit& actor,
                                  KingdomsUnit& other,
                                  int32_t engage,
                                  const int32_t* point,
                                  int32_t count,
                                  int32_t force) {
                return orders::sim_queue_chosen_order(
                    actor, other, engage, point, count, force, match(owner).order_queue
                );
            };
            air.sleep_order = flight.wait_order;
            air.replace_bound = queue.hooks.replace_goal;
            air.beyond_span = flight.within_span;
            air.rewrite_squad = flight.release_formation;
            air.begin_flight = flight.prepare_flight;
            air.selected_weapon = queue.hooks.weapon_slot;
            air.unit_from_ref = flight.unit_from_ref;
            air.order_from_ref = hooks.order_at;
            air.definition_of = unit_definition;
            air.weapon_from_ref = state.pieces.choice.weapon_of;
            air.cruise_level = altitude;
            air.set_busy = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
                sim::combat::sim_set_weapon_busy(
                    actor, static_cast<uint8_t>(slot), {owner, clear_target}
                );
            };
            air.clear_busy = [](void* owner, KingdomsUnit& actor, uint32_t slot) {
                sim::combat::sim_clear_weapon_busy(
                    actor, static_cast<uint8_t>(slot), {owner, clear_target}
                );
            };
            air.store_aim =
                [](void* owner, KingdomsUnit& actor, KingdomsUnit* target, uint32_t slot) {
                    sim::combat::sim_set_weapon_target(match(owner).shot_env, actor, *target, slot);
                };
            air.write_aim = [](void* owner,
                               KingdomsUnit& actor,
                               orders::StrikePoint& point,
                               uint32_t slot) {
                (void)sim::combat::sim_weapon_point(match(owner).announcements, actor, point, slot);
            };
            air.aim_ground = [](void* owner,
                                KingdomsUnit& actor,
                                const orders::StrikePoint& point,
                                uint32_t slot) {
                sim::combat::sim_aim_ground(match(owner).shot_env, actor, point, slot);
            };
            if (action == GroundAction::strafe || action == GroundAction::bombing) {
                orders::AirPatrolHooks pass{};
                pass.context = &state;
                pass.selected_weapon = air.selected_weapon;
                pass.definition_weapon = queue.nearby_hooks->defined_weapon;
                pass.carried_weapon = queue.nearby_hooks->slot_weapon;
                pass.sleep_order = air.sleep_order;
                pass.within_span = flight.within_span;
                pass.rewrite_squad = air.rewrite_squad;
                pass.begin_flight = air.begin_flight;
                pass.set_weapon_busy = air.set_busy;
                pass.clear_weapon_busy = air.clear_busy;
                pass.aim_unit = air.store_aim;
                pass.aim_point = air.aim_ground;
                pass.heading_between = flight.heading_between;
                pass.held_altitude = altitude;
                pass.goal_at_point = [](void*,
                                        orders::AirPatrolGoal& goal,
                                        orders::KingdomsOrder& piece,
                                        const orders::WorldPos& point) {
                    orders::init_flying_point(goal, piece, point, point_links());
                    return &goal;
                };
                pass.hold_goal = [](void*, orders::AirPatrolGoal& goal, int32_t radius) {
                    orders::air_goal_set_arrival_radius(goal, static_cast<int16_t>(radius));
                };
                pass.replace_bound = flight.apply_move;
                if (action == GroundAction::bombing) {
                    pass.clear_weapon_target = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
                        clear_target(owner, actor, slot);
                    };
                    pass.goal_at_target = [](void* owner,
                                             orders::AirPatrolGoal& goal,
                                             orders::KingdomsOrder& piece,
                                             KingdomsUnit& target) {
                        follow_unit_goal(match(owner), goal, piece, target);
                        return &goal;
                    };
                    pass.motion_pace = [](void* owner, const KingdomsUnit& actor) {
                        constexpr uint32_t fraction_bits = 16;
                        const auto speed = match(owner).motions.at(actor.motion - 1).speed;
                        return static_cast<int16_t>(speed >> fraction_bits);
                    };
                    return orders::sim_order_vtol_patrol(
                        unit, def, order, flags, *state.env.draw_state, queue, pass
                    );
                }
                return orders::sim_order_air_to_air(
                    unit, def, order, flags, *state.env.draw_state, queue, pass
                );
            }
            air.make_move_at = [](void*,
                                  uint8_t* bytes,
                                  orders::KingdomsOrder& piece,
                                  const orders::StrikePoint& point) {
                flight_point(nullptr, bytes, piece, point);
            };
            air.make_move_bound = [](void* owner,
                                     uint8_t* bytes,
                                     orders::KingdomsOrder& piece,
                                     KingdomsUnit* target,
                                     const orders::StrikePoint& point) {
                auto& active = match(owner);
                FlightLink binding{active, bytes};
                auto links = binding.hooks();
                auto* goal = ::new (bytes) orders::OrderTarget{};
                movement::GoalNavigator navigator{};
                navigator.unit = piece.bound;
                (void)movement::path_init_vtol_goal_bound(*goal, &navigator, target, point, links);
                goal->owner = {orders::flying_target_kind, piece.self};
            };
            air.move_radius = [](void*, uint8_t* bytes, int32_t radius) {
                orders::air_goal_set_arrival_radius(
                    *reinterpret_cast<orders::OrderTarget*>(bytes), static_cast<int16_t>(radius)
                );
            };
            air.move_heading = [](void*, uint8_t* bytes, int32_t heading) {
                orders::air_goal_set_bearing(
                    *reinterpret_cast<orders::OrderTarget*>(bytes), static_cast<uint16_t>(heading)
                );
            };
            air.move_height = [](void* owner, uint8_t* bytes, int32_t height) {
                flight_altitude(owner, *reinterpret_cast<orders::OrderTarget*>(bytes), height);
            };
            if (action == GroundAction::air_strike) {
                air.motion_of = [](void* owner, const KingdomsUnit& actor) {
                    const auto& motion = match(owner).motions.at(actor.motion - 1);
                    return orders::AirMotion{
                        motion.speed, motion.flags, {motion.along, motion.cross, motion.lateral}
                    };
                };
                air.make_attack_move = [](void*,
                                          uint8_t* bytes,
                                          orders::KingdomsOrder& piece,
                                          const orders::StrikePoint& from,
                                          const orders::StrikePoint& step) {
                    flight_seek(nullptr, bytes, piece, from, step);
                };
                air.move_face = [](void*, uint8_t* bytes, int32_t heading) {
                    orders::seek_goal_set_heading(
                        *reinterpret_cast<orders::SeekGoal*>(bytes), static_cast<uint16_t>(heading)
                    );
                };
                return orders::sim_order_air_strike(
                    unit, order, flags, *state.env.draw_state, queue, air
                );
            }
            return orders::sim_order_air_to_ground(
                unit, order, flags, *state.env.draw_state, queue, air
            );
        }
        const bool pickup = action == GroundAction::pickup || action == GroundAction::air_pickup;
        const bool unload = action == GroundAction::unload || action == GroundAction::air_unload;
        if (action == GroundAction::air_patrol || pickup || unload) {
            const auto approach = action == GroundAction::pickup || action == GroundAction::unload
                                      ? orders::DropApproach::surface
                                      : orders::DropApproach::flight;
            orders::LandingHooks patrol{};
            patrol.release_formation = leave_formation;
            patrol.context = &state;
            patrol.visit_area = [](void* owner,
                                   const sim::map::CellPoint& center,
                                   int32_t radius,
                                   KingdomsUnit& actor,
                                   KingdomsPlayer& seat,
                                   void (*sink)(void*, uint32_t),
                                   void* data) {
                for (const auto ref : patrol_targets(match(owner), seat, actor, center, radius))
                    sink(data, ref);
            };
            patrol.held_altitude = altitude;
            patrol.heading_between = flight.heading_between;
            patrol.within_span = flight.within_span;
            patrol.span_point = flight.span_point;
            patrol.begin_flight = flight.prepare_flight;
            patrol.signal_weapons = queue.hooks.signal_effect;
            patrol.goal_at_point = [](void*,
                                      orders::AirGoal* goal,
                                      orders::KingdomsOrder& piece,
                                      const orders::WorldPos& point) {
                orders::init_flying_point(*goal, piece, point, point_links());
            };
            patrol.set_arrival = [](void*, orders::AirGoal* goal, int32_t radius) {
                orders::air_goal_set_arrival_radius(*goal, static_cast<int16_t>(radius));
            };
            if (unload || pickup) {
                patrol.send_chat = unit_chatter;
                patrol.carry = state.walk.world.ground.carry;
                patrol.signal_cob = patrol.carry.play_sound;
                patrol.spawn_effect = patrol.carry.spawn_effect;
            }
            if (unload) {
                patrol.rebind_subject = [](void* owner,
                                           orders::KingdomsOrder& piece,
                                           oa_ref32 ref) {
                    auto& active = match(owner);
                    auto* passenger = ref ? active.pieces.hooks.unit_for_ref(owner, ref) : nullptr;
                    orders::order_rebind_target(piece, passenger, active.order_queue);
                };
                patrol.test_cells = [](void* owner,
                                       const KingdomsUnitDef* subject,
                                       uint16_t slot,
                                       uint32_t point,
                                       int32_t mode,
                                       int32_t moving) {
                    return check_landing_cells(owner, *subject, slot, point, mode, moving);
                };
                patrol.send_position =
                    [](void* owner, oa_ref32 ref, const sim::map::CellPoint& at) {
                        auto& active = match(owner);
                        auto& passenger = *active.pieces.hooks.unit_for_ref(owner, ref);
                        records::net_send_unit_position(
                            active.delivery,
                            passenger,
                            at.x,
                            at.y,
                            at.z,
                            active.env.map,
                            active.env.footprint
                        );
                    };
                return orders::sim_order_vtol_pickup(
                    unit, order, flags, *state.env.draw_state, queue, patrol, approach
                );
            }
            if (pickup) {
                patrol.can_carry = [](void* owner, KingdomsUnit& carrier, KingdomsUnit& passenger) {
                    return match(owner).pieces.choice.can_load(owner, carrier, passenger);
                };
                patrol.seat_units = seat_units;
                patrol.goal_seek = [](void* owner,
                                      orders::AirGoal* goal,
                                      orders::KingdomsOrder& piece,
                                      oa_ref32 target) {
                    auto& active = match(owner);
                    auto& subject = *active.pieces.hooks.unit_for_ref(owner, target);
                    follow_unit_goal(active, *goal, piece, subject);
                };
                patrol.motion_word = [](void* owner, oa_ref32 ref) {
                    return match(owner).motions.at(ref - 1).speed;
                };
                return orders::sim_order_vtol_landing(
                    unit, order, flags, *state.env.draw_state, queue, patrol, approach
                );
            }
            patrol.guard_holds_position = state.mod_rules.air.guard_respects_hold_position.enabled;
            return orders::sim_order_vtol_follow(
                unit, order, flags, *state.env.draw_state, queue, state.pieces, patrol
            );
        }
        flight.make_move = [](void* owner,
                              const orders::WorldPos& point,
                              orders::KingdomsOrder& piece) {
            return &orders::air_goal_at_point(match(owner).goal_store, piece, point, point_links())
                        .goal;
        };
        flight.mark_move_hold = [](void*, orders::OrderTarget& goal, uint16_t radius) {
            orders::air_goal_set_arrival_radius(goal, static_cast<int16_t>(radius));
        };
        if (action == GroundAction::air_land) {
            flight.motion_state = [](void* owner, KingdomsUnit& actor) {
                const auto links = flight_links(owner, actor);
                return movement::sim_speed_percent(*links.motion, actor, links);
            };
            flight.motion_command = [](void* owner, KingdomsUnit& actor, int32_t mode) {
                auto& active = match(owner);
                auto& motion = active.motions.at(actor.motion - 1);
                movement::sim_set_motion_mode(
                    motion,
                    actor,
                    active.game,
                    flight_links(owner, actor),
                    mode,
                    active.walk.world.motion
                );
            };
            flight.landing_clear =
                [](void* owner, KingdomsUnit& actor, const orders::WorldPos& pos) {
                    auto& active = match(owner);
                    const auto& env = active.env;
                    movement::MoveMap map{};
                    map.game = &active.game;
                    map.plots = active.plots.data();
                    map.plot_count = static_cast<int32_t>(active.plots.size());
                    map.features = env.map.features;
                    map.units = {env.units, env.map.units_end};
                    map.definitions = env.defs;
                    map.definition_count = env.def_count;
                    map.sight = env.sight_words;
                    map.sight_count = static_cast<int32_t>(active.sight_words.size());
                    return movement::map_footprint_is_open(actor, pos, map);
                };
            flight.terrain_height = [](void* owner, const orders::WorldPos& pos) {
                const auto& active = match(owner);
                return sim::map::map_ground_height(active.game, active.plots, pos);
            };
            flight.start_script = state.activity.start_script;
            flight.notify_script = [](void* owner, KingdomsUnit& actor, const char* name) {
                match(owner).walk.world.ground.post_script_event(owner, &actor, name);
            };
            flight.mark_move_height = flight_altitude;
            flight.report_activity =
                [](void* owner, KingdomsUnit& actor, int32_t mask, int32_t mode) {
                    send_order_activity(
                        owner, actor, static_cast<uint8_t>(mask), static_cast<uint32_t>(mode)
                    );
                };
            return orders::sim_order_vtol_get_repaired(
                unit, order, flags, state.game, *state.env.draw_state, flight
            );
        }
        if (action == GroundAction::air_formation || action == GroundAction::air_standby) {
            flight.squad_first = flight_slot<orders::sim_slot_occupied>;
            flight.squad_second = flight_slot<orders::sim_air_listed>;
            flight.squad_third = flight_slot<orders::sim_floater_listed>;
            flight.squad_fourth = flight_slot<orders::sim_ground_listed>;
            flight.queue_chosen = [](void* owner,
                                     KingdomsUnit& actor,
                                     KingdomsUnit& other,
                                     int32_t engage,
                                     int32_t position,
                                     int32_t counted,
                                     int32_t force) -> int32_t {
                if (position)
                    records::not_implemented("formation builder position");
                return orders::sim_queue_chosen_order(
                    actor, other, engage, nullptr, counted, force, match(owner).order_queue
                );
            };
            if (action == GroundAction::air_standby) {
                flight.signal_weapons = [](void* owner, KingdomsUnit& actor, int32_t slot) {
                    auto& ground = match(owner).walk.world.ground;
                    ground.clear_weapon_busy(owner, &actor, slot);
                };
                return orders::sim_step_vtol_air_order(
                    unit, order, flags, state.game, *state.env.draw_state, flight
                );
            }
            return orders::sim_order_vtol_standby_and_vtol_move_formation(
                unit, order, flags, state.game, *state.env.draw_state, flight
            );
        }
        if (action == GroundAction::air_step_out) {
            return orders::sim_order_vtol_step_out(
                unit,
                order,
                state.game,
                {state.env.units, static_cast<size_t>(state.env.unit_count)},
                *state.env.draw_state,
                flight
            );
        }
        if (action == GroundAction::air_follow || action == GroundAction::seek_attack ||
            action == GroundAction::seek_guard) {
            orders::FlightStore store{};
            store.squads = formation_slots(state, *unit_owner(&state, unit));
            store.withdrawal = &withdrawal;
            store.queue = &queue;
            store.pieces = &state.pieces;
            store.sea_level = state.game.sea_level;
            store.build_ids = build_ids(&state, def);
            store.reserve_order = [](orders::OrderQueueEnv& env) {
                return &orders::order_store_take(env);
            };
            store.reserve_goal = [](orders::OrderQueueEnv& env) {
                return &orders::take_flying_goal(env.goals).goal;
            };
            orders::FlightHooks follow{};
            follow.context = &state;
            follow.script_id_of = flight.script_id_of;
            follow.construct_goal = [](void*,
                                       orders::FlightGoal& goal,
                                       const orders::FlightPos& point,
                                       orders::KingdomsOrder& piece) {
                orders::init_flying_point(goal, piece, point, point_links());
            };
            follow.mark_goal = flight.mark_move_hold;
            follow.attach_goal = flight.apply_move;
            follow.begin_flight = flight.prepare_flight;
            follow.within_span = flight.within_span;
            follow.weapon_notify = queue.hooks.signal_effect;
            follow.selected_weapon = flight.selected_weapon;
            follow.weapon_target = state.announcements.calls.weapon_target;
            follow.weapon_damage = flight.engage;
            follow.store_target = state.builders.at(unit.seat_byte).squad.set_target;
            follow.unit_from_ref = flight.unit_from_ref;
            follow.credit_at = flight.credit_at;
            follow.unit_ref = [](void* owner, const KingdomsUnit& actor) {
                return match_unit_ref(match(owner), actor);
            };
            follow.definition_of = unit_definition;
            follow.player_from_ref = queue.hooks.player_from_ref;
            follow.weapon_from_ref = state.pieces.choice.weapon_of;
            follow.order_from_ref = state.ai_hooks.at(unit.seat_byte).orders.sites.order_at;
            follow.category_bit = flight.category_bit;
            if (action == GroundAction::seek_guard) {
                store.visited = state.candidates.data();
                store.visit_capacity = static_cast<uint32_t>(state.candidates.size());
                follow.visit_ground = [](void* owner,
                                         const orders::FlightPos& center,
                                         int32_t radius,
                                         void (*visitor)(orders::GroundSearch&, KingdomsUnit&),
                                         orders::GroundSearch& search) {
                    struct Walk {
                        void (*visitor)(orders::GroundSearch&, KingdomsUnit&);
                        orders::GroundSearch& search;
                    } walk{visitor, search};

                    sim::map::sim_visit_area(
                        center,
                        radius,
                        match(owner).env.map,
                        [](void* data, KingdomsUnit& candidate) {
                            auto& step = *static_cast<Walk*>(data);
                            step.visitor(step.search, candidate);
                        },
                        &walk
                    );
                };
                return orders::sim_order_vtol_seek_attack(
                    unit, order, flags, state.game, *state.env.draw_state, store, follow
                );
            }
            if (action == GroundAction::seek_attack)
                return orders::sim_order_vtol_evade(
                    unit, order, flags, state.game, *state.env.draw_state, store, follow
                );
            return orders::sim_order_vtol_unload(
                unit, order, flags, state.game, *state.env.draw_state, store, follow
            );
        }
        return orders::sim_order_vtol_move_formation_standby(
            unit, order, flags, state.game, *state.env.draw_state, flight
        );
    }
    case GroundAction::standing_move:
        return orders::sim_order_cloak_off(env, unit, order, flags);
    case GroundAction::standing_fire:
        hooks.clear_weapon_target = clear_target;
        return orders::sim_order_standing_move_order(env, unit, order, flags);
    case GroundAction::stance:
        hooks.clear_weapon_target = clear_target;
        hooks.rewrite_fire_order = [](void*, KingdomsUnit& actor, int32_t mode) {
            orders::set_standing_fire_order(&actor, mode);
        };
        return orders::sim_order_standing_fire_order(env, unit, order, flags);
    case GroundAction::stop:
        hooks.clear_weapon_target = clear_target;
        return orders::sim_try_vtol_land_if_can(env, unit, def, order, flags);
    case GroundAction::paralyze:
        hooks.clear_weapon_target = clear_target;
        hooks.send_activity = send_order_activity;
        return orders::sim_order_self_destruct_fg(env, unit, order, flags);
    case GroundAction::self_destruct:
        hooks.weapon_hit = submit_local_hit;
        return orders::sim_order_build_weapon_and_self_destruct(env, unit, def, order, flags);
    case GroundAction::move:
        return orders::sim_order_move_ground_formation_standby(env, unit, def, order, flags);
    case GroundAction::guard:
        return orders::sim_order_guard_no_move(env, unit, order);
    case GroundAction::carried:
        return orders::sim_order_get_built(env, unit, order, flags);
    case GroundAction::construction:
        return orders::sim_order_paralyze(env, unit, def, order, flags);
    case GroundAction::patrol:
        return orders::sim_order_park(env, unit, def, order, flags);
    case GroundAction::formation:
        return orders::sim_order_standby_wander_and_move_ground_formation(
            env, unit, def, order, flags
        );
    case GroundAction::selectable:
        return orders::sim_order_be_carried(env, unit, order, flags);
    case GroundAction::wait:
        return orders::sim_order_make_selectable(env, unit, order, flags);
    case GroundAction::stationary_attack:
        // The stationary attack checks the selected spell before engaging the target.
        hooks.engage = state.builders.at(unit.seat_byte).squad.set_target;
        return orders::sim_order_stop(env, unit, def, order, flags);
    case GroundAction::watch:
        return orders::sim_order_wait(env, unit, order, flags);
    case GroundAction::attack_type:
        return orders::sim_order_wait_for_attack(env, unit, def, order, flags);
    case GroundAction::special_attack:
        // An attack that the unit cannot make, or whose target is dying, ends here.
        if (!can_attack(state, hooks, unit, def, order.target))
            return cannot_run;
        hooks.apply_kind = [](void* owner, orders::KingdomsOrder& piece, uint8_t kind) {
            orders::order_set_kind(piece, kind, match(owner).order_queue);
        };
        return orders::sim_order_attack_kamikaze(env, unit, def, order, flags);
    case GroundAction::melee:
    case GroundAction::suppress:
    case GroundAction::chase: {
        orders::ChaseEnv pursuit{};
        pursuit.random_state = env.random_state;
        pursuit.units_begin = env.units_begin;
        pursuit.units_end = env.units_end;
        pursuit.definitions = state.env.defs;
        pursuit.definition_count = static_cast<uint32_t>(state.env.def_count);
        pursuit.weapons = state.weapons.data();
        pursuit.weapon_count = static_cast<uint32_t>(state.weapons.size());
        pursuit.game = &state.game;
        pursuit.plots = state.plots;
        pursuit.features = state.features.definitions.data();
        pursuit.feature_count = static_cast<uint32_t>(state.features.definitions.size());
        pursuit.orders = state.nodes.data() + 1;
        pursuit.order_count = static_cast<uint32_t>(state.nodes.size() - 1);
        auto& chase = pursuit.hooks;
        chase.context = &state;
        chase.target_unit = state.pieces.hooks.unit_for_ref;
        chase.sleep_order = hooks.sleep_order;
        chase.replace_bound = hooks.replace_bound;
        chase.within_span = hooks.within_span;
        chase.nearby_builder = hooks.find_subject;
        chase.leave_squad = leave_formation;
        chase.allocate_order = take_match_order;
        chase.release_order = [](void* owner, orders::KingdomsOrder* piece) {
            orders::order_store_release(match(owner).order_queue, *piece);
        };
        chase.make_order =
            [](void* owner, orders::KingdomsOrder& piece, const orders::FormationDraft& draft) {
                orders::OrderSpec spec{};
                spec.kind = draft.script;
                spec.extra = draft.counter;
                spec.limit = draft.leash;
                construct_match_order(owner, piece, spec);
                return &piece;
            };
        chase.queue_order = hooks.queue_order;
        chase.destroy_order = hooks.destroy_order;
        chase.script_id_of = [](void* owner, uint8_t* id, const char* name) {
            *id = match(owner).labels.find(name);
        };
        chase.apply_script = [](void* owner, orders::KingdomsOrder& piece, uint8_t kind) {
            orders::order_set_kind(piece, kind, match(owner).order_queue);
        };
        chase.rebind = [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* target) {
            orders::order_rebind_target(piece, target, match(owner).order_queue);
        };
        chase.selected_weapon = hooks.piece_query;
        chase.behavior_query =
            [](void* owner, const KingdomsWeapon& weapon, uint32_t method) -> uint8_t {
            return spell_behavior(owner, weapon, static_cast<int32_t>(method));
        };
        chase.damage_accepts = [](void* owner, const KingdomsWeapon& weapon, KingdomsUnit& other) {
            return spell_damage(owner, weapon, other);
        };
        chase.can_hit = [](void* owner, KingdomsUnit& actor, KingdomsUnit& other, int32_t slot) {
            return sim::combat::sim_slot_target_range(
                match(owner).announcements, actor, other, static_cast<uint32_t>(slot)
            );
        };
        chase.inside_min_range =
            [](void* owner, KingdomsUnit& actor, KingdomsUnit& other, int32_t slot) -> int32_t {
            return sim::combat::sim_slot_inside_minimum_range(
                match(owner).shot_env.weapons, actor, other, static_cast<uint32_t>(slot)
            );
        };
        chase.weapon_range = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            return sim::combat::sim_spell_range(
                match(owner).shot_env.weapons, actor, static_cast<uint32_t>(slot)
            );
        };
        chase.weapon_min_range = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            return sim::combat::sim_spell_range(
                match(owner).shot_env.weapons,
                actor,
                static_cast<uint32_t>(slot),
                sim::combat::SpellRange::minimum
            );
        };
        chase.set_busy = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_set_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        chase.weapon_target = state.ai_hooks.at(unit.seat_byte).orders.current_target;
        chase.assign_target = state.ai_hooks.at(unit.seat_byte).orders.store_target;
        chase.clear_busy = [](void* owner, KingdomsUnit& actor, int32_t slot) {
            sim::combat::sim_clear_weapon_busy(
                actor, static_cast<uint8_t>(slot), {owner, clear_target}
            );
        };
        chase.movement_open = [](void* owner, const KingdomsUnit& actor) {
            return match(owner).order_queue.hooks.motion_goal(owner, actor) != 0;
        };
        chase.circle_goal = [](void* owner,
                               orders::KingdomsOrder& piece,
                               const sim::map::CellPoint& point,
                               int32_t radius) {
            const auto xyz = std::bit_cast<std::array<int32_t, 3>>(point);
            orders::order_attach_circle(
                piece, xyz.data(), static_cast<uint32_t>(radius), match(owner).order_queue
            );
        };
        chase.ring_goal = [](void* owner,
                             orders::KingdomsOrder& piece,
                             const sim::map::CellPoint& point,
                             int32_t outer,
                             int32_t inner) {
            const auto xyz = std::bit_cast<std::array<int32_t, 3>>(point);
            orders::order_attach_ring(
                piece,
                xyz.data(),
                static_cast<uint32_t>(outer),
                static_cast<uint32_t>(inner),
                match(owner).order_queue
            );
        };
        chase.rect_goal =
            [](void* owner, orders::KingdomsOrder& piece, uint32_t cell, uint32_t footprint) {
                orders::order_attach_rect(piece, cell, footprint, match(owner).order_queue);
            };
        if (action == GroundAction::suppress) {
            chase.feature_cell = [](void* owner,
                                    const sim::map::CellPoint& point,
                                    uint32_t& cell,
                                    uint32_t& footprint) -> int32_t {
                const auto& objects = match(owner).feature_objects;
                return sim::features::sim_feature_at_point(
                    objects.game, objects.plots, objects.definitions, point, &cell, &footprint
                );
            };
            chase.accepts_point = [](void* owner,
                                     KingdomsUnit& actor,
                                     const sim::map::CellPoint& point,
                                     int32_t slot) {
                return sim::combat::sim_weapon_accepts_point(
                    match(owner).announcements, actor, point, static_cast<uint32_t>(slot)
                );
            };
            chase.aim_ground = [](void* owner,
                                  KingdomsUnit& actor,
                                  const sim::map::CellPoint& point,
                                  int32_t slot) {
                sim::combat::sim_aim_ground(
                    match(owner).shot_env, actor, point, static_cast<uint32_t>(slot)
                );
            };
            return orders::sim_order_follow_ground(pursuit, unit, order, flags);
        }
        return action == GroundAction::melee
                   ? orders::sim_order_attack_chase(pursuit, unit, order, flags)
                   : orders::sim_order_suppress(pursuit, unit, order, flags);
    }
    case GroundAction::follow:
    case GroundAction::park:
    case GroundAction::wander:
    case GroundAction::standby: {
        orders::ReclaimEnv standby{};
        standby.random_state = env.random_state;
        standby.rules = state.rules_view();
        standby.queue = &queue;
        standby.hooks.context = &state;
        standby.hooks.within_span = hooks.within_span;
        standby.hooks.unit_at = hooks.unit_at;
        standby.hooks.set_weapon_busy = hooks.set_weapon_busy;
        standby.hooks.step_motion = [](void* owner, uint32_t ref) {
            auto& active = match(owner);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::clear_rest_heading(
                motion, active.env.motion.local_navigator(motion.navigator)
            );
        };
        standby.hooks.definition_of = hooks.unit_definition;
        standby.hooks.prepare_follow = [](void* owner, orders::KingdomsOrder& piece, int32_t goal) {
            auto& queue = match(owner).order_queue;
            queue.hooks.replace_goal(owner, piece, static_cast<uint32_t>(goal));
        };
        if (action == GroundAction::wander)
            return orders::sim_order_standby_mine(standby, unit, def, order, flags);
        if (action == GroundAction::follow) {
            standby.weapons = state.weapons.data();
            standby.weapon_count = static_cast<uint32_t>(state.weapons.size());
            // A guard who cannot keep up with the formation leaves it.
            standby.hooks.rewrite_squad = leave_formation;
            standby.hooks.order_at = hooks.order_at;
            standby.hooks.player_of = unit_owner;
            standby.hooks.credit_at = hooks.credit_at;
            standby.hooks.weapon_unit = state.announcements.calls.weapon_target;
            // A guard under attack turns each free weapon on the attacker, unless the target it
            // already has is within its range.
            standby.hooks.weapon_blocked = hooks.reach_other;
            standby.hooks.weapon_clear = hooks.reach_slot;
            standby.hooks.weapon_note = state.builders.at(unit.seat_byte).squad.set_target;
            standby.hooks.motion_word = [](void* owner, uint32_t ref) {
                return match(owner).motions.at(ref - 1).flags;
            };
            standby.hooks.order_link_a = [](void* owner, KingdomsUnit& actor, KingdomsUnit* other) {
                const auto& choice = match(owner).pieces.choice;
                return other ? choice.can_repair(owner, actor, *other) : 0;
            };
            standby.hooks.order_link_b = [](void* owner, KingdomsUnit& actor, KingdomsUnit* other) {
                const auto& choice = match(owner).pieces.choice;
                return other ? choice.can_help_build(owner, actor, *other) : 0;
            };
            standby.hooks.category_words = [](void* owner, uint32_t link) -> const uint32_t* {
                return match(owner).active_types.categories.masks.at(link - 1).data();
            };
            return orders::sim_order_move_seek_pickup(standby, unit, def, order, flags);
        }
        if (action == GroundAction::park) {
            standby.hooks.detach_target =
                [](void* owner, orders::KingdomsOrder& piece, KingdomsUnit* other) {
                    orders::order_rebind_target(piece, other, match(owner).order_queue);
                };
            return orders::sim_order_attack_special(standby, unit, def, order, flags);
        }
        return orders::sim_step_off_formation(standby, unit, order, flags);
    }
    }
    records::not_implemented("ground order");
}

} // namespace match_calls

} // namespace oa::kingdoms::app

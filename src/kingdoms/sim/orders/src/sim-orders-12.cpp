// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <optional>

static_assert(oa::kingdoms::sim::orders::air_patrol_not_implemented.size() == 0);

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;

constexpr uint32_t event_cancel = 0x2a;
constexpr uint32_t event_sleep = 0x40;
constexpr uint32_t event_high = 0x700;
constexpr uint32_t unit_withheld = 0x1000;
constexpr uint32_t unit_occupied = 3;
constexpr uint32_t activity_busy = 4;
constexpr uint32_t order_has_target = 0x200;
constexpr uint32_t span_hold = 0x08000000;
constexpr uint32_t link_ready = 0x01000000;
constexpr uint32_t link_spare = 0x04000000;
constexpr uint32_t pieces_patrol = 0x742;
constexpr uint32_t pieces_weave = 0x768;
constexpr uint32_t pieces_engage = 0x76a;
constexpr uint32_t pieces_turn = 0x700;
constexpr int32_t approach_distance = 0x1e00000;
constexpr int32_t approach_reach = 0x08c00000;
constexpr int32_t arrive_close = 0x3c0;
constexpr int32_t arrive_weave = 0x1e0;
constexpr int32_t arrive_short = 0x80;
constexpr uint32_t weave_draw = 0x4000;
constexpr uint32_t weave_bias = 0x2000;
constexpr uint16_t heading_quarter = 0x4000;
constexpr int32_t tag_limit = 100;
constexpr int32_t formation_limit = -4;
constexpr int32_t altitude_stage = 5;
constexpr uint8_t patrol_last_state = 6;
constexpr uint8_t air_last_state = 7;
constexpr int32_t span_mode = 1;
constexpr int32_t span_limit = 5;
constexpr int32_t busy_which = 3;
constexpr int32_t sleep_one = 1;
constexpr int32_t sleep_long = 15;
constexpr uint32_t step_draw = 10;
constexpr uint32_t span_draw = 2;
constexpr uint32_t hold_draw = 0x19;
constexpr uint32_t scatter_draw = 0x80;
constexpr int32_t hold_bias = 0x80;
constexpr int32_t turn_hold_add = 0x40;
constexpr uint32_t run_pad = 0x3c0;
constexpr int32_t retreat_reach = 0x05a00000;
constexpr int32_t air_reach = 0x03200000;
constexpr int32_t map_edge = 0x00c00000;
constexpr int32_t map_inset = 0xff40;
constexpr int32_t repeat_limit = 3;
constexpr int32_t range_times = 3;
constexpr int32_t run_shift = 16;
constexpr int32_t step_shift = 4;
constexpr int32_t wait_state = 3;
constexpr int32_t order_restarted = 0;
constexpr int32_t order_continues = 1;
constexpr int32_t order_waiting = 2;
constexpr int32_t order_stepped = 4;
constexpr int32_t order_finished = 5;
constexpr int32_t order_cannot = 7;
constexpr int32_t order_failed = 8;
/// The gravity is scaled by 1/65536 before the quotient; a power of two scales without rounding.
constexpr int32_t gravity_shift = 16;
constexpr double cruise_scale = 30.0;
constexpr uint32_t unit_stride = sizeof(KingdomsUnit);

static_assert(sizeof(AirPatrolGoal) <= goal_slot_bytes);

using oa::kingdoms::sim::map::CellPoint;
using game_math::Extended;
using game_math::Precision;

constexpr const char* seek_name = "VTOL_SEEKATTACK";
constexpr const char* formation_name = "VTOL_Move_Formation";
constexpr const char* step_name = "VTOL_StepOut";

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Takes the first free order slot after the one handed out last, wrapping past the end. Slot 0
/// is never handed out.
KingdomsOrder& take_order(OrderQueueEnv& env) {
    OrderStore& store = *env.orders;
    const uint32_t slots = store.capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store.cursor + step - 1u) % slots + 1u;
        if (store.in_use[slot] == 0) {
            store.in_use[slot] = 1;
            store.cursor = slot;
            return store.orders[slot];
        }
    }
    list_full("order");
}

/// Releases an order that was never queued and gives its slot back.
void release_order(OrderQueueEnv& env, KingdomsOrder& order) {
    order_destroy(order, env);
    env.orders->in_use[&order - env.orders->orders] = 0;
}

/// Takes the first free goal slot after the one handed out last, wrapping past the end.
AirPatrolGoal& take_goal(OrderQueueEnv& env) {
    GoalStore& store = *env.goals;
    for (uint32_t step = 1; step <= store.slot_count; ++step) {
        const uint32_t slot = (store.cursor + step) % store.slot_count;
        if (store.in_use[slot] == 0) {
            store.in_use[slot] = 1;
            store.cursor = slot;
            return *new (store.bytes + static_cast<std::size_t>(slot) * goal_slot_bytes)
                AirPatrolGoal{};
        }
    }
    list_full("goal");
}

/// The low word of a value cut toward zero. Every value the two routines convert stays below
/// 2^63: a difference of two 32-bit numbers squared and added fits in 66 bits, and its root in 33.
int32_t chop_low(Extended value) noexcept {
    if (value.significand == 0 || value.exponent < 0)
        return 0;
    uint32_t low = static_cast<uint32_t>(value.significand >> (63 - value.exponent));
    if (value.negative)
        low = 0u - low;
    return static_cast<int32_t>(low);
}

int32_t planar_length(int32_t dx, int32_t dz) noexcept {
    const Extended east = game_math::multiply(
        game_math::to_extended(dx), game_math::to_extended(dx), Precision::bits_53
    );
    const Extended north = game_math::multiply(
        game_math::to_extended(dz), game_math::to_extended(dz), Precision::bits_53
    );
    const Extended sum = game_math::add(east, north, Precision::bits_53);
    return chop_low(game_math::square_root(sum, Precision::bits_53));
}

/// First position minus second, wrapping at 32 bits.
int32_t difference(int32_t first, int32_t second) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(first) - static_cast<uint32_t>(second));
}

int16_t high_word(int32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(fixed) >> 16);
}

CellPoint unit_point(const KingdomsUnit& unit) noexcept {
    return CellPoint{unit.pos_x, unit.pos_y, unit.pos_z};
}

CellPoint order_point(const KingdomsOrder& order) noexcept {
    return CellPoint{order.pos_x, order.pos_y, order.pos_z};
}

CellPoint shifted(const CellPoint& origin, uint32_t heading, int32_t magnitude) noexcept {
    const int32_t sine = game_math::sine_scaled(static_cast<uint16_t>(heading), magnitude);
    const int32_t cosine = game_math::cosine_scaled(static_cast<uint16_t>(heading), magnitude);
    CellPoint out = origin;
    out.x = static_cast<int32_t>(static_cast<uint32_t>(out.x) - static_cast<uint32_t>(sine));
    out.z = static_cast<int32_t>(static_cast<uint32_t>(out.z) - static_cast<uint32_t>(cosine));
    return out;
}

int32_t clamp_axis(int32_t value, int32_t screen_div) noexcept {
    if (value < map_edge)
        return map_edge;
    const uint32_t sum = static_cast<uint32_t>(screen_div) + static_cast<uint32_t>(map_inset);
    const int32_t limit = static_cast<int32_t>(sum << static_cast<unsigned>(run_shift));
    if (value > limit)
        return limit;
    return value;
}

/// The unit a token names, or null for token 0. A nonzero token that names no unit of the match
/// ends the program.
KingdomsUnit* resolve_unit(uint32_t token, const OrderQueueEnv& env) {
    if (token == 0)
        return nullptr;
    // A token below the first unit wraps to a number that no unit of the match has.
    const uint32_t offset = token - env.game->unit_array_begin;
    if (offset % unit_stride != 0 || offset / unit_stride >= env.unit_count)
        not_implemented("unit token");
    return env.units + offset / unit_stride;
}

bool target_kept(const KingdomsUnit& target) noexcept {
    if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    if ((target.flags & unit_withheld) != 0)
        return false;
    if ((static_cast<uint32_t>(target.activity) & activity_busy) != 0)
        return false;
    if ((target.flags & unit_occupied) == 0)
        return false;
    return true;
}

const KingdomsWeapon& definition_slot(
    KingdomsUnit& unit, const KingdomsUnitDef& definition, const AirPatrolHooks& hooks
) {
    const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
    const KingdomsWeapon* weapon = need(hooks.definition_weapon, "definition_weapon")(
        hooks.context, definition, static_cast<uint8_t>(selected)
    );
    if (weapon == nullptr)
        not_implemented("definition_weapon");
    return *weapon;
}

bool dropped_bit(const KingdomsWeapon& weapon) noexcept {
    return (weapon.flags & OA_KINGDOMS_WEAPON_DROPPED) != 0;
}

int32_t carried_range(KingdomsUnit& unit, const AirPatrolHooks& hooks) {
    const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
    const KingdomsWeapon* weapon = need(hooks.carried_weapon, "carried_weapon")(
        hooks.context, unit, static_cast<uint8_t>(selected)
    );
    if (weapon == nullptr)
        not_implemented("carried_weapon");
    return weapon->range;
}

/// Takes an order from the store and builds it from the script named `name`.
KingdomsOrder& make_named(
    const char* name,
    KingdomsUnit* subject,
    const CellPoint* position,
    int32_t count,
    int32_t extra,
    int32_t limit,
    OrderQueueEnv& env
) {
    KingdomsOrder& made = take_order(env);
    const uint8_t kind = need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, name);
    int32_t where[3]{};
    if (position != nullptr) {
        where[0] = position->x;
        where[1] = position->y;
        where[2] = position->z;
    }
    order_construct(
        made,
        kind,
        subject,
        position != nullptr ? where : nullptr,
        count,
        extra,
        limit,
        0,
        0,
        0,
        0,
        0,
        0,
        env
    );
    return made;
}

int32_t finish_made(
    KingdomsUnit& unit,
    KingdomsOrder& made,
    OrderQueueEnv& env,
    bool at_head,
    int32_t queued,
    int32_t rejected
) {
    if (made.kind != 0) {
        if (at_head)
            order_queue_at_head(unit, &made, env);
        else
            order_queue_front_or_drop(unit, &made, env);
        return queued;
    }
    release_order(env, made);
    return rejected;
}

int32_t
seek_at(KingdomsUnit& unit, KingdomsUnit* subject, const CellPoint& position, OrderQueueEnv& env) {
    KingdomsOrder& made = make_named(seek_name, subject, &position, 0, 0, 0, env);
    return finish_made(unit, made, env, false, order_finished, order_finished);
}

int32_t leave(KingdomsUnit& unit, KingdomsOrder& order, KingdomsUnit* target, OrderQueueEnv& env) {
    const uint32_t flags = unit.flags;
    if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return order_finished;
    if ((flags & unit_withheld) != 0)
        return order_finished;
    if (order.next != 0)
        return order_finished;
    if ((flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0)
        return order_finished;
    const CellPoint position = order_point(order);
    // A target that is not alive, or is withheld, is not linked to the order that is built.
    return seek_at(unit, target, position, env);
}

/// True when the squad this order is linked to is ready and has no spare, so the rewrite is skipped.
bool squad_skips_rewrite(uint32_t next, const OrderQueueEnv& env) {
    if (next == 0)
        return false;
    if (next >= env.orders->capacity || env.orders->in_use[next] == 0)
        not_implemented("order link");
    const KingdomsOrder& linked = env.orders->orders[next];
    const bool ready = (linked.marks & link_ready) != 0;
    const bool spare = (linked.marks & link_spare) != 0;
    return ready && !spare;
}

int32_t formation_tag(const KingdomsOrder& order) noexcept {
    if (order.extra < tag_limit)
        return 0;
    if (order.limit != 0)
        return 1;
    return -1;
}

int32_t outside_span(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    if ((order.marks & span_hold) != 0 && game_math::random_bounded(random_state, span_draw) == 0) {
        if (!squad_skips_rewrite(order.next, env))
            need(hooks.rewrite_squad, "rewrite_squad")(hooks.context, unit);
        return order_failed;
    }
    order.marks |= span_hold;
    KingdomsOrder& made =
        make_named(formation_name, nullptr, nullptr, 0, formation_tag(order), formation_limit, env);
    return finish_made(unit, made, env, true, order_restarted, order_cannot);
}

int32_t leash_length(const KingdomsUnit& unit, const KingdomsOrder& order) noexcept {
    const int32_t dx =
        static_cast<int32_t>(high_word(unit.pos_x)) - static_cast<int32_t>(order.mark_x);
    const int32_t dz =
        static_cast<int32_t>(high_word(unit.pos_z)) - static_cast<int32_t>(order.mark_z);
    return planar_length(dx, dz);
}

void copy_target_position(KingdomsOrder& order, const KingdomsUnit& target) noexcept {
    order.pos_x = target.pos_x;
    order.pos_y = target.pos_y;
    order.pos_z = target.pos_z;
}

bool builder_took_over(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t& random_state, OrderQueueEnv& env
) {
    if (order.extra == 0 || order.target == 0)
        return false;
    if (game_math::random_bounded(random_state, span_draw) != 0)
        return false;
    const uint32_t token = order_pick_nearby_builder(unit, env);
    if (token == 0)
        return false;
    KingdomsUnit* picked = resolve_unit(token, env);
    KingdomsUnit* current = resolve_unit(order.target, env);
    if (picked == current)
        return false;
    return static_cast<bool>(sim_queue_chosen_order(unit, *picked, 0, nullptr, 1, 0, env));
}

int32_t step_out(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    const uint32_t first = game_math::random_bounded(random_state, step_draw);
    const uint32_t second = game_math::random_bounded(random_state, step_draw);
    const uint32_t third = game_math::random_bounded(random_state, step_draw);
    const int32_t sum =
        static_cast<int32_t>(first + second + third) + static_cast<int32_t>(unit.footprint_x);
    const int32_t count =
        static_cast<int32_t>(static_cast<uint32_t>(sum) << static_cast<unsigned>(step_shift));
    KingdomsOrder& made = make_named(step_name, nullptr, nullptr, count, 0, 0, env);
    if (made.kind == 0) {
        release_order(env, made);
        return order_failed;
    }
    order_queue_at_head(unit, &made, env);
    order.pieces = 0;
    order.state = static_cast<uint8_t>(order_continues);
    need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_one);
    return order_stepped;
}

int32_t high_stage(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    if (builder_took_over(unit, order, random_state, env))
        return order_finished;
    return step_out(unit, order, random_state, env, hooks);
}

AirPatrolGoal& goal_from_point(
    OrderQueueEnv& env, KingdomsOrder& order, const CellPoint& point, const AirPatrolHooks& hooks
) {
    AirPatrolGoal& slot = take_goal(env);
    AirPatrolGoal* made =
        need(hooks.goal_at_point, "goal_at_point")(hooks.context, slot, order, point);
    if (made == nullptr)
        not_implemented("move target");
    return *made;
}

AirPatrolGoal& goal_from_target(
    OrderQueueEnv& env, KingdomsOrder& order, KingdomsUnit& target, const AirPatrolHooks& hooks
) {
    AirPatrolGoal& slot = take_goal(env);
    AirPatrolGoal* made =
        need(hooks.goal_at_target, "goal_at_target")(hooks.context, slot, order, target);
    if (made == nullptr)
        not_implemented("move target");
    return *made;
}

void hold_and_replace(
    KingdomsOrder& order, AirPatrolGoal& goal, int32_t hold, const AirPatrolHooks& hooks
) {
    need(hooks.hold_goal, "hold_goal")(hooks.context, goal, hold);
    need(hooks.replace_bound, "replace_bound")(hooks.context, order, &goal);
}

int32_t cruise_hold(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    const AirPatrolHooks& hooks
) {
    if (unit.motion == 0)
        not_implemented("motion_pace");
    const int16_t pace = need(hooks.motion_pace, "motion_pace")(hooks.context, unit);
    const uint32_t run_plus_one = static_cast<uint32_t>(definition.attack_run_length) + 1u;
    const int32_t doubled = static_cast<int32_t>(definition.cruise_alt) * 2;
    const Extended numer = game_math::to_extended(doubled);
    Extended denom = game_math::to_extended(game.gravity);
    denom.exponent -= gravity_shift;
    const Extended quotient = game_math::divide(numer, denom, Precision::bits_53);
    // The root of a negative number is the invalid operand, and its converted low word is zero. A
    // negative zero gives the same hold.
    if (quotient.negative)
        return static_cast<int32_t>(run_plus_one);
    const Extended rooted = game_math::square_root(quotient, Precision::bits_53);
    const Extended scaled =
        game_math::multiply(rooted, game_math::to_extended(cruise_scale), Precision::bits_53);
    const Extended paced = game_math::multiply(
        scaled, game_math::to_extended(static_cast<int32_t>(pace)), Precision::bits_53
    );
    return static_cast<int32_t>(static_cast<uint32_t>(chop_low(paced)) + run_plus_one);
}

int32_t begin_flight_step(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    const AirPatrolHooks& hooks
) {
    if (unit.motion == 0)
        return order_cannot;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
        return order_cannot;
    need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
    return order_continues;
}

int32_t patrol_switch(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    if (order.state > patrol_last_state)
        return order_cannot;
    switch (order.state) {
    case 0:
        return begin_flight_step(unit, definition, order, hooks);
    case 1: {
        need(hooks.set_weapon_busy, "set_weapon_busy")(hooks.context, unit, busy_which);
        const uint32_t selected =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(hooks.context, unit, selected);
        const int32_t dx = static_cast<int32_t>(
            static_cast<uint32_t>(order.pos_x) - static_cast<uint32_t>(unit.pos_x)
        );
        const int32_t dz = static_cast<int32_t>(
            static_cast<uint32_t>(order.pos_z) - static_cast<uint32_t>(unit.pos_z)
        );
        if (planar_length(dx, dz) >= approach_distance)
            return order_continues;
        const CellPoint from = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(hooks.context, from, order_point(order));
        const CellPoint goal = shifted(from, heading, approach_reach);
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        hold_and_replace(order, built, arrive_close, hooks);
        order.pieces |= pieces_patrol;
        return order_continues;
    }
    case 2: {
        const int32_t dx = static_cast<int32_t>(
            static_cast<uint32_t>(order.pos_x) - static_cast<uint32_t>(unit.pos_x)
        );
        const int32_t dz = static_cast<int32_t>(
            static_cast<uint32_t>(order.pos_z) - static_cast<uint32_t>(unit.pos_z)
        );
        const int32_t half = planar_length(dx, dz) / 2;
        const CellPoint from = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(hooks.context, from, order_point(order));
        const uint32_t draw = game_math::random_bounded(random_state, weave_draw);
        const uint32_t turned = heading + draw - weave_bias;
        const CellPoint goal = shifted(from, turned, half);
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        hold_and_replace(order, built, arrive_weave, hooks);
        order.pieces = pieces_weave;
        return order_continues;
    }
    case 3:
        // State 3 keeps the order and does not start a flight.
        return order_continues;
    case 4: {
        if (unit.stage >= altitude_stage)
            return high_stage(unit, order, random_state, env, hooks);
        if ((events & event_high) != 0)
            return order_continues;
        const int32_t hold = cruise_hold(unit, definition, *env.game, hooks);
        KingdomsUnit* aimed = resolve_unit(order.target, env);
        AirPatrolGoal& built = aimed == nullptr
                                   ? goal_from_point(env, order, order_point(order), hooks)
                                   : goal_from_target(env, order, *aimed, hooks);
        hold_and_replace(order, built, hold, hooks);
        need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_one);
        order.pieces |= pieces_weave;
        return order_waiting;
    }
    case 5: {
        const uint32_t selected =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(hooks.context, unit, selected);
        const uint8_t slot = static_cast<uint8_t>(
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit)
        );
        const CellPoint to = order_point(order);
        need(hooks.aim_point, "aim_point")(hooks.context, unit, to, slot);
        const CellPoint from = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(hooks.context, from, to);
        const uint32_t magnitude = (static_cast<uint32_t>(definition.attack_run_length) + run_pad)
                                   << static_cast<unsigned>(run_shift);
        const CellPoint goal = shifted(from, heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        hold_and_replace(order, built, arrive_close, hooks);
        order.pieces = pieces_patrol;
        return order_continues;
    }
    case 6: {
        const uint8_t slot = static_cast<uint8_t>(
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit)
        );
        need(hooks.clear_weapon_target, "clear_weapon_target")(hooks.context, unit, slot);
        const CellPoint from = unit_point(unit);
        const CellPoint goal = shifted(from, unit.heading, retreat_reach);
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        hold_and_replace(order, built, arrive_short, hooks);
        order.pieces = pieces_patrol;
        order.state = static_cast<uint8_t>(wait_state);
        return order_waiting;
    }
    default:
        // A step the bound accepted but this order does not name ends the program.
        not_implemented("order step");
    }
}

/// The steps both orders take before their own table of steps: the lost target, the sleep, the
/// leash, the span and the span hold. Returns the order's result when one of them decides it, and
/// nothing when the order goes on to its own steps.
std::optional<int32_t> common_steps(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    KingdomsUnit* target,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    if (target == nullptr && (order.marks & order_has_target) != 0) {
        if (order.next != 0)
            return order_finished;
        const CellPoint home = unit_point(unit);
        return seek_at(unit, nullptr, home, env);
    }
    if ((events & event_sleep) != 0) {
        need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_one);
        return order_restarted;
    }
    if (target != nullptr)
        copy_target_position(order, *target);
    if (order.limit != 0 && leash_length(unit, order) >= order.limit)
        return order_finished;
    if (need(hooks.within_span, "within_span")(hooks.context, unit, span_mode, span_limit) != 0)
        return outside_span(unit, order, random_state, env, hooks);
    if ((order.marks & span_hold) != 0 && game_math::random_bounded(random_state, hold_draw) == 0)
        order.marks &= ~span_hold;
    return std::nullopt;
}

/// The steps of the air-to-air order, by its state. `range` is the range of the selected weapon.
int32_t air_switch(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    int32_t range,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) {
    const KingdomsGame& game = *env.game;
    if (order.state > air_last_state)
        return order_cannot;
    switch (order.state) {
    case 0:
        return begin_flight_step(unit, definition, order, hooks);
    case 1:
        need(hooks.set_weapon_busy, "set_weapon_busy")(hooks.context, unit, busy_which);
        return order_continues;
    case 2: {
        const uint32_t selected =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(hooks.context, unit, selected);
        KingdomsUnit* aimed = resolve_unit(order.target, env);
        if (aimed != nullptr) {
            const uint8_t slot = static_cast<uint8_t>(
                need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit)
            );
            need(hooks.aim_unit, "aim_unit")(hooks.context, unit, aimed, slot);
            return order_continues;
        }
        const uint8_t slot = static_cast<uint8_t>(
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit)
        );
        need(hooks.aim_point, "aim_point")(hooks.context, unit, order_point(order), slot);
        return order_continues;
    }
    case 3: {
        AirPatrolGoal& built = goal_from_point(env, order, order_point(order), hooks);
        int32_t hold = range / 2;
        if (definition.attack_run_length != 0)
            hold = static_cast<int32_t>(static_cast<uint32_t>(definition.attack_run_length) >> 1);
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_long);
        return order_continues;
    }
    case 4: {
        if ((events & event_high) != 0)
            return order_continues;
        if (unit.stage < altitude_stage) {
            need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_one);
            order.state = static_cast<uint8_t>(wait_state);
            return order_stepped;
        }
        return high_stage(unit, order, random_state, env, hooks);
    }
    case 5: {
        const int32_t dx = difference(unit.pos_x, order.pos_x);
        const int32_t dz = difference(unit.pos_z, order.pos_z);
        const uint16_t heading = game_math::direction(dx, dz);
        const int32_t hold =
            static_cast<int32_t>(game_math::random_bounded(random_state, scatter_draw)) + hold_bias;
        uint32_t magnitude = 0;
        if (definition.attack_run_length != 0) {
            const uint32_t draw = game_math::random_bounded(random_state, scatter_draw);
            magnitude = (draw + definition.attack_run_length + static_cast<uint32_t>(hold_bias))
                        << static_cast<unsigned>(run_shift);
        } else {
            magnitude = (static_cast<uint32_t>(range) * static_cast<uint32_t>(range_times))
                        << static_cast<unsigned>(run_shift);
        }
        const CellPoint goal =
            shifted(order_point(order), heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        if (order.count > 0)
            return order_continues;
        const int32_t limit = static_cast<int32_t>(
            static_cast<uint32_t>(range / 2) << static_cast<unsigned>(run_shift)
        );
        if (planar_length(dx, dz) > limit) {
            need(hooks.sleep_order, "sleep_order")(hooks.context, order, sleep_long);
            return order_waiting;
        }
        order.count = 1;
        return order_continues;
    }
    case 6: {
        const uint32_t turn = game_math::random_bounded(random_state, span_draw);
        uint16_t heading = unit.heading;
        if (turn == 0)
            heading = static_cast<uint16_t>(heading - heading_quarter);
        else
            heading = static_cast<uint16_t>(heading + heading_quarter);
        uint32_t magnitude = 0;
        if (definition.attack_run_length != 0) {
            const uint32_t draw = game_math::random_bounded(random_state, scatter_draw);
            const uint32_t half_run = static_cast<uint32_t>(definition.attack_run_length) >> 1;
            magnitude = (draw + half_run) << static_cast<unsigned>(run_shift);
        } else {
            magnitude = static_cast<uint32_t>(range) << static_cast<unsigned>(run_shift);
        }
        const CellPoint goal = shifted(unit_point(unit), heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        const int32_t hold =
            static_cast<int32_t>(game_math::random_bounded(random_state, scatter_draw)) +
            turn_hold_add;
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        return order_continues;
    }
    case 7: {
        const int32_t held = need(hooks.held_altitude, "held_altitude")(hooks.context, unit);
        if (held != game.altitude_limit) {
            order.count = 1;
            order.state = static_cast<uint8_t>(order_waiting);
            return order_waiting;
        }
        order.count = static_cast<int32_t>(static_cast<uint32_t>(order.count) + 1u);
        if (order.count < repeat_limit) {
            order.state = static_cast<uint8_t>(order_waiting);
            return order_waiting;
        }
        const int32_t again = need(hooks.held_altitude, "held_altitude")(hooks.context, unit);
        if (again != game.altitude_limit)
            return order_waiting;
        const CellPoint from = unit_point(unit);
        CellPoint clamped = from;
        clamped.x = clamp_axis(clamped.x, game.screen_div_x);
        clamped.z = clamp_axis(clamped.z, game.screen_div_y);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(hooks.context, from, clamped);
        const CellPoint goal = shifted(from, heading, air_reach);
        AirPatrolGoal& built = goal_from_point(env, order, goal, hooks);
        need(hooks.hold_goal, "hold_goal")(hooks.context, built, arrive_short);
        order.pieces |= pieces_turn;
        need(hooks.replace_bound, "replace_bound")(hooks.context, order, &built);
        return order_waiting;
    }
    default:
        not_implemented("order step");
    }
}

} // namespace

int32_t sim_order_vtol_patrol(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) noexcept {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return order_cannot;
    const bool dropped = dropped_bit(definition_slot(unit, definition, hooks));
    if ((events & event_cancel) != 0)
        return leave(unit, order, resolve_unit(order.target, env), env);
    KingdomsUnit* target = resolve_unit(order.target, env);
    if ((target != nullptr && !target_kept(*target)) || !dropped)
        return leave(unit, order, target, env);
    const std::optional<int32_t> early =
        common_steps(unit, order, events, target, random_state, env, hooks);
    if (early.has_value())
        return *early;
    return patrol_switch(unit, definition, order, events, random_state, env, hooks);
}

int32_t sim_order_air_to_air(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) noexcept {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return order_cannot;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0)
        return order_cannot;
    bool leave_weapon = dropped_bit(definition_slot(unit, definition, hooks));
    KingdomsUnit* target = resolve_unit(order.target, env);
    if (target != nullptr) {
        const KingdomsUnitDef* target_def =
            need(env.hooks.unit_definition, "unit_definition")(env.hooks.context, target->def);
        if (target_def == nullptr)
            not_implemented("unit_definition");
        if ((target_def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
            leave_weapon = true;
    }
    if ((events & event_cancel) != 0 || (target != nullptr && !target_kept(*target)) ||
        leave_weapon)
        return leave(unit, order, target, env);
    const int32_t range = carried_range(unit, hooks);
    const std::optional<int32_t> early =
        common_steps(unit, order, events, target, random_state, env, hooks);
    if (early.has_value())
        return *early;
    return air_switch(unit, definition, order, events, range, random_state, env, hooks);
}

} // namespace oa::kingdoms::sim::orders

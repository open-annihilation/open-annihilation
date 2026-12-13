// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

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
constexpr int32_t chosen_mark = 1;
constexpr int32_t wait_state = 3;
constexpr int32_t order_restarted = 0;
constexpr int32_t order_continues = 1;
constexpr int32_t order_waiting = 2;
constexpr int32_t order_stepped = 4;
constexpr int32_t order_finished = 5;
constexpr int32_t order_cannot = 7;
constexpr int32_t order_failed = 8;
constexpr double cruise_reciprocal = 1.0 / 65536.0;
constexpr double cruise_scale = 30.0;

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

AirOrder& take_order(AirOrderStore& store) {
    for (int32_t index = 0; index < store.capacity; ++index) {
        if (store.slots[index].live == 0) {
            store.slots[index].live = 1;
            store.slots[index].order = {};
            return store.slots[index].order;
        }
    }
    list_full("order store");
}

void release_order(AirOrderStore& store, AirOrder& order) noexcept {
    for (int32_t index = 0; index < store.capacity; ++index) {
        if (&store.slots[index].order == &order) {
            store.slots[index].live = 0;
            return;
        }
    }
    not_implemented("order store");
}

AirPatrolGoal& take_goal(AirGoalStore& store) {
    for (int32_t index = 0; index < store.capacity; ++index) {
        if (store.slots[index].live == 0) {
            store.slots[index].live = 1;
            store.slots[index].goal = {};
            return store.slots[index].goal;
        }
    }
    list_full("goal store");
}

int32_t chop_low(Extended value) noexcept {
    if (value.significand == 0 || value.exponent < 0)
        return 0;
    uint64_t bits = value.significand;
    if (value.exponent >= 63) {
        const int shift = value.exponent - 63;
        bits = shift >= 64 ? 0 : bits << static_cast<unsigned>(shift);
    } else {
        const int shift = 63 - value.exponent;
        bits = shift >= 64 ? 0 : bits >> static_cast<unsigned>(shift);
    }
    uint32_t low = static_cast<uint32_t>(bits);
    if (value.negative)
        low = 0u - low;
    return static_cast<int32_t>(low);
}

int32_t planar_length(int32_t dx, int32_t dz) noexcept {
    const Extended east = game_math::multiply(
        game_math::to_extended(dx), game_math::to_extended(dx), Precision::bits_64
    );
    const Extended north = game_math::multiply(
        game_math::to_extended(dz), game_math::to_extended(dz), Precision::bits_64
    );
    const Extended sum = game_math::add(east, north, Precision::bits_64);
    return chop_low(game_math::square_root(sum, Precision::bits_64));
}

int16_t high_word(int32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(fixed) >> 16);
}

AirPoint unit_point(const KingdomsUnit& unit) noexcept {
    return AirPoint{unit.pos_x, unit.pos_y, unit.pos_z};
}

AirPoint order_point(const AirOrder& order) noexcept {
    return AirPoint{order.pos_x, order.pos_y, order.pos_z};
}

AirPoint shifted(const AirPoint& origin, uint32_t heading, int32_t magnitude) noexcept {
    const int32_t sine = game_math::sine_scaled(static_cast<uint16_t>(heading), magnitude);
    const int32_t cosine = game_math::cosine_scaled(static_cast<uint16_t>(heading), magnitude);
    AirPoint out = origin;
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

KingdomsUnit* resolve_unit(uint32_t slot, const AirPatrolHooks& hooks) {
    if (slot == 0)
        return nullptr;
    KingdomsUnit* unit = need(hooks.unit_from_ref, "unit_from_ref")(slot);
    if (unit == nullptr)
        not_implemented("unit_from_ref");
    return unit;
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
    const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(unit);
    const KingdomsWeapon* weapon = need(hooks.definition_weapon, "definition_weapon")(
        definition, static_cast<uint8_t>(selected)
    );
    if (weapon == nullptr)
        not_implemented("definition_weapon");
    return *weapon;
}

bool dropped_bit(const KingdomsWeapon& weapon) noexcept {
    return (weapon.flags & OA_KINGDOMS_WEAPON_DROPPED) != 0;
}

int32_t carried_range(KingdomsUnit& unit, const AirPatrolHooks& hooks) {
    const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(unit);
    const KingdomsWeapon* weapon =
        need(hooks.carried_weapon, "carried_weapon")(unit, static_cast<uint8_t>(selected));
    if (weapon == nullptr)
        not_implemented("carried_weapon");
    return weapon->range;
}

AirOrder& make_named(
    const char* name, const AirDraft& fields, AirOrderStore& store, const AirPatrolHooks& hooks
) {
    AirDraft draft = fields;
    draft.kind = need(hooks.script_id_of, "script_id_of")(name);
    AirOrder& made = take_order(store);
    need(hooks.construct_order, "construct_order")(made, draft);
    return made;
}

int32_t finish_made(
    KingdomsUnit& unit,
    AirOrder& made,
    AirOrderStore& store,
    const AirPatrolHooks& hooks,
    bool at_head,
    int32_t queued,
    int32_t rejected
) {
    if (made.kind != 0) {
        if (at_head)
            need(hooks.queue_at_head, "queue_at_head")(unit, made);
        else
            need(hooks.queue_front, "queue_front")(unit, made);
        return queued;
    }
    need(hooks.destroy_order, "destroy_order")(made);
    release_order(store, made);
    return rejected;
}

int32_t seek_at(
    KingdomsUnit& unit,
    KingdomsUnit* subject,
    const AirPoint& position,
    AirOrderStore& store,
    const AirPatrolHooks& hooks
) {
    AirDraft draft{};
    draft.subject = subject;
    draft.position = &position;
    AirOrder& made = make_named(seek_name, draft, store, hooks);
    return finish_made(unit, made, store, hooks, false, order_finished, order_finished);
}

int32_t leave(
    KingdomsUnit& unit,
    AirOrder& order,
    KingdomsUnit* target,
    AirOrderStore& store,
    const AirPatrolHooks& hooks
) {
    const uint32_t flags = unit.flags;
    if ((flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return order_finished;
    if ((flags & unit_withheld) != 0)
        return order_finished;
    if (order.next != 0)
        return order_finished;
    if ((flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0)
        return order_finished;
    bool keep_subject = false;
    if (target != nullptr) {
        const uint32_t target_flags = target->flags;
        const bool alive = (target_flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
        const bool withheld = (target_flags & unit_withheld) != 0;
        keep_subject = alive && !withheld;
    }
    const AirPoint position = order_point(order);
    return seek_at(unit, keep_subject ? target : nullptr, position, store, hooks);
}

bool squad_skips_rewrite(uint32_t next, const AirPatrolHooks& hooks) {
    if (next == 0)
        return false;
    AirOrder* linked = need(hooks.order_from_ref, "order_from_ref")(next);
    if (linked == nullptr)
        not_implemented("order_from_ref");
    const bool ready = (linked->marks & link_ready) != 0;
    const bool spare = (linked->marks & link_spare) != 0;
    return ready && !spare;
}

int32_t formation_tag(const AirOrder& order) noexcept {
    if (order.extra < tag_limit)
        return 0;
    if (order.limit != 0)
        return 1;
    return -1;
}

int32_t outside_span(
    KingdomsUnit& unit,
    AirOrder& order,
    uint32_t& random_state,
    AirOrderStore& store,
    const AirPatrolHooks& hooks
) {
    if ((order.marks & span_hold) != 0 && game_math::random_bounded(random_state, span_draw) == 0) {
        if (!squad_skips_rewrite(order.next, hooks))
            need(hooks.rewrite_squad, "rewrite_squad")(unit);
        return order_failed;
    }
    order.marks |= span_hold;
    AirDraft draft{};
    draft.extra = formation_tag(order);
    draft.limit = formation_limit;
    AirOrder& made = make_named(formation_name, draft, store, hooks);
    return finish_made(unit, made, store, hooks, true, order_restarted, order_cannot);
}

int32_t leash_length(const KingdomsUnit& unit, const AirOrder& order) noexcept {
    const int32_t dx =
        static_cast<int32_t>(high_word(unit.pos_x)) - static_cast<int32_t>(order.mark_x);
    const int32_t dz =
        static_cast<int32_t>(high_word(unit.pos_z)) - static_cast<int32_t>(order.mark_z);
    return planar_length(dx, dz);
}

void copy_target_position(AirOrder& order, const KingdomsUnit& target) noexcept {
    order.pos_x = target.pos_x;
    order.pos_y = target.pos_y;
    order.pos_z = target.pos_z;
}

bool builder_took_over(
    KingdomsUnit& unit, AirOrder& order, uint32_t& random_state, const AirPatrolHooks& hooks
) {
    if (order.extra == 0 || order.target == 0)
        return false;
    if (game_math::random_bounded(random_state, span_draw) != 0)
        return false;
    KingdomsUnit* picked = need(hooks.pick_builder, "pick_builder")(unit);
    if (picked == nullptr)
        return false;
    KingdomsUnit* current = resolve_unit(order.target, hooks);
    if (picked == current)
        return false;
    const int32_t queued =
        need(hooks.queue_chosen, "queue_chosen")(unit, *picked, 0, 0, chosen_mark, 0);
    return queued != 0;
}

int32_t step_out(
    KingdomsUnit& unit,
    AirOrder& order,
    uint32_t& random_state,
    AirOrderStore& store,
    const AirPatrolHooks& hooks
) {
    const uint32_t first = game_math::random_bounded(random_state, step_draw);
    const uint32_t second = game_math::random_bounded(random_state, step_draw);
    const uint32_t third = game_math::random_bounded(random_state, step_draw);
    const int32_t sum =
        static_cast<int32_t>(first + second + third) + static_cast<int32_t>(unit.footprint_x);
    AirDraft draft{};
    draft.count =
        static_cast<int32_t>(static_cast<uint32_t>(sum) << static_cast<unsigned>(step_shift));
    AirOrder& made = make_named(step_name, draft, store, hooks);
    if (made.kind == 0) {
        need(hooks.destroy_order, "destroy_order")(made);
        release_order(store, made);
        return order_failed;
    }
    need(hooks.queue_at_head, "queue_at_head")(unit, made);
    order.pieces = 0;
    order.state = static_cast<uint8_t>(order_continues);
    need(hooks.sleep_order, "sleep_order")(order, sleep_one);
    return order_stepped;
}

int32_t high_stage(
    KingdomsUnit& unit,
    AirOrder& order,
    uint32_t& random_state,
    AirOrderStore& store,
    const AirPatrolHooks& hooks
) {
    if (builder_took_over(unit, order, random_state, hooks))
        return order_finished;
    return step_out(unit, order, random_state, store, hooks);
}

AirPatrolGoal& goal_from_point(
    AirGoalStore& goals, AirOrder& order, const AirPoint& point, const AirPatrolHooks& hooks
) {
    AirPatrolGoal& slot = take_goal(goals);
    AirPatrolGoal* made = need(hooks.goal_at_point, "goal_at_point")(slot, order, point);
    if (made == nullptr)
        not_implemented("move target");
    return *made;
}

AirPatrolGoal& goal_from_target(
    AirGoalStore& goals, AirOrder& order, KingdomsUnit& target, const AirPatrolHooks& hooks
) {
    AirPatrolGoal& slot = take_goal(goals);
    AirPatrolGoal* made = need(hooks.goal_at_target, "goal_at_target")(slot, order, target);
    if (made == nullptr)
        not_implemented("move target");
    return *made;
}

void hold_and_replace(
    AirOrder& order, AirPatrolGoal& goal, int32_t hold, const AirPatrolHooks& hooks
) {
    need(hooks.hold_goal, "hold_goal")(goal, hold);
    need(hooks.replace_bound, "replace_bound")(order, goal);
}

int32_t cruise_hold(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    const AirPatrolHooks& hooks
) {
    if (unit.motion == 0)
        not_implemented("motion_pace");
    const int16_t pace = need(hooks.motion_pace, "motion_pace")(unit);
    const int32_t doubled = static_cast<int32_t>(definition.cruise_alt) * 2;
    const Extended numer = game_math::to_extended(doubled);
    const Extended denom = game_math::multiply(
        game_math::to_extended(game.gravity),
        game_math::to_extended(cruise_reciprocal),
        Precision::bits_64
    );
    const Extended quotient = game_math::divide(numer, denom, Precision::bits_64);
    const Extended rooted = game_math::square_root(quotient, Precision::bits_64);
    const Extended scaled =
        game_math::multiply(rooted, game_math::to_extended(cruise_scale), Precision::bits_64);
    const Extended paced = game_math::multiply(
        scaled, game_math::to_extended(static_cast<int32_t>(pace)), Precision::bits_64
    );
    return chop_low(paced) + static_cast<int32_t>(definition.attack_run_length) + 1;
}

int32_t begin_flight_step(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    const AirPatrolHooks& hooks
) {
    if (unit.motion == 0)
        return order_cannot;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
        return order_cannot;
    need(hooks.begin_flight, "begin_flight")(unit, order, 0, 0);
    return order_continues;
}

int32_t patrol_switch(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    uint32_t events,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks
) {
    if (order.state > patrol_last_state)
        return order_cannot;
    switch (order.state) {
    case 0:
        return begin_flight_step(unit, definition, order, hooks);
    case 1: {
        need(hooks.set_weapon_busy, "set_weapon_busy")(unit, busy_which);
        const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(unit, selected);
        const int32_t dx = order.pos_x - unit.pos_x;
        const int32_t dz = order.pos_z - unit.pos_z;
        if (planar_length(dx, dz) >= approach_distance)
            return order_continues;
        const AirPoint from = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(from, order_point(order));
        const AirPoint goal = shifted(from, heading, approach_reach);
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        hold_and_replace(order, built, arrive_close, hooks);
        order.pieces |= pieces_patrol;
        return order_continues;
    }
    case 2: {
        const int32_t dx = order.pos_x - unit.pos_x;
        const int32_t dz = order.pos_z - unit.pos_z;
        const int32_t half = planar_length(dx, dz) / 2;
        const AirPoint from = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(from, order_point(order));
        const uint32_t draw = game_math::random_bounded(random_state, weave_draw);
        const uint32_t turned = heading + draw - weave_bias;
        const AirPoint goal = shifted(from, turned, half);
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        hold_and_replace(order, built, arrive_weave, hooks);
        order.pieces = pieces_weave;
        return order_continues;
    }
    case 3:
        // State 3 keeps the order and does not start a flight.
        return order_continues;
    case 4: {
        const int8_t stage = need(hooks.stage_byte, "stage_byte")(unit);
        if (stage >= altitude_stage)
            return high_stage(unit, order, random_state, orders, hooks);
        if ((events & event_high) != 0)
            return order_continues;
        const int32_t hold = cruise_hold(unit, definition, game, hooks);
        KingdomsUnit* aimed = resolve_unit(order.target, hooks);
        AirPatrolGoal& built = aimed == nullptr
                                   ? goal_from_point(goals, order, order_point(order), hooks)
                                   : goal_from_target(goals, order, *aimed, hooks);
        hold_and_replace(order, built, hold, hooks);
        need(hooks.sleep_order, "sleep_order")(order, sleep_one);
        order.pieces |= pieces_weave;
        return order_waiting;
    }
    case 5: {
        const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(unit, selected);
        const uint8_t slot =
            static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(unit));
        const AirPoint to = order_point(order);
        need(hooks.aim_point, "aim_point")(unit, to, slot);
        const AirPoint from = unit_point(unit);
        const uint32_t heading = need(hooks.heading_between, "heading_between")(from, to);
        const uint32_t magnitude = (static_cast<uint32_t>(definition.attack_run_length) + run_pad)
                                   << static_cast<unsigned>(run_shift);
        const AirPoint goal = shifted(from, heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        hold_and_replace(order, built, arrive_close, hooks);
        order.pieces = pieces_patrol;
        return order_continues;
    }
    case 6: {
        const uint8_t slot =
            static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(unit));
        need(hooks.clear_weapon_target, "clear_weapon_target")(unit, slot);
        const AirPoint from = unit_point(unit);
        const AirPoint goal = shifted(from, unit.heading, retreat_reach);
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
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

int32_t engage(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    uint32_t events,
    KingdomsUnit* target,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks,
    bool air,
    int32_t range
) {
    if (target == nullptr && (order.marks & order_has_target) != 0) {
        if (order.next != 0)
            return order_finished;
        const AirPoint home = unit_point(unit);
        return seek_at(unit, nullptr, home, orders, hooks);
    }
    if ((events & event_sleep) != 0) {
        need(hooks.sleep_order, "sleep_order")(order, sleep_one);
        return order_restarted;
    }
    if (target != nullptr)
        copy_target_position(order, *target);
    if (order.limit != 0 && leash_length(unit, order) >= order.limit)
        return order_finished;
    if (need(hooks.within_span, "within_span")(unit, span_mode, span_limit) != 0)
        return outside_span(unit, order, random_state, orders, hooks);
    if ((order.marks & span_hold) != 0 && game_math::random_bounded(random_state, hold_draw) == 0)
        order.marks &= ~span_hold;
    if (!air)
        return patrol_switch(
            unit, definition, order, events, game, random_state, orders, goals, hooks
        );
    if (order.state > air_last_state)
        return order_cannot;
    switch (order.state) {
    case 0:
        return begin_flight_step(unit, definition, order, hooks);
    case 1:
        need(hooks.set_weapon_busy, "set_weapon_busy")(unit, busy_which);
        return order_continues;
    case 2: {
        const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(unit);
        need(hooks.clear_weapon_busy, "clear_weapon_busy")(unit, selected);
        KingdomsUnit* aimed = resolve_unit(order.target, hooks);
        if (aimed != nullptr) {
            const uint8_t slot =
                static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(unit));
            need(hooks.aim_unit, "aim_unit")(unit, *aimed, slot);
            return order_continues;
        }
        const uint8_t slot =
            static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(unit));
        need(hooks.aim_point, "aim_point")(unit, order_point(order), slot);
        return order_continues;
    }
    case 3: {
        AirPatrolGoal& built = goal_from_point(goals, order, order_point(order), hooks);
        int32_t hold = range / 2;
        if (definition.attack_run_length != 0)
            hold = static_cast<int32_t>(static_cast<uint32_t>(definition.attack_run_length) >> 1);
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        need(hooks.sleep_order, "sleep_order")(order, sleep_long);
        return order_continues;
    }
    case 4: {
        if ((events & event_high) != 0)
            return order_continues;
        const int8_t stage = need(hooks.stage_byte, "stage_byte")(unit);
        if (stage < altitude_stage) {
            need(hooks.sleep_order, "sleep_order")(order, sleep_one);
            order.state = static_cast<uint8_t>(wait_state);
            return order_stepped;
        }
        return high_stage(unit, order, random_state, orders, hooks);
    }
    case 5: {
        const int32_t dx = unit.pos_x - order.pos_x;
        const int32_t dz = unit.pos_z - order.pos_z;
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
        const AirPoint goal = shifted(order_point(order), heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        if (order.count > 0)
            return order_continues;
        const int32_t limit = static_cast<int32_t>(
            static_cast<uint32_t>(range / 2) << static_cast<unsigned>(run_shift)
        );
        if (planar_length(dx, dz) > limit) {
            need(hooks.sleep_order, "sleep_order")(order, sleep_long);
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
        const AirPoint goal = shifted(unit_point(unit), heading, static_cast<int32_t>(magnitude));
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        const int32_t hold =
            static_cast<int32_t>(game_math::random_bounded(random_state, scatter_draw)) +
            turn_hold_add;
        hold_and_replace(order, built, hold, hooks);
        order.pieces = pieces_engage;
        return order_continues;
    }
    case 7: {
        const int32_t held = need(hooks.held_altitude, "held_altitude")(unit);
        if (held != game.altitude_limit) {
            order.count = 1;
            order.state = static_cast<uint8_t>(order_waiting);
            return order_waiting;
        }
        order.count += 1;
        if (order.count < repeat_limit) {
            order.state = static_cast<uint8_t>(order_waiting);
            return order_waiting;
        }
        const int32_t again = need(hooks.held_altitude, "held_altitude")(unit);
        if (again != game.altitude_limit)
            return order_waiting;
        const AirPoint from = unit_point(unit);
        AirPoint clamped = from;
        clamped.x = clamp_axis(clamped.x, game.screen_div_x);
        clamped.z = clamp_axis(clamped.z, game.screen_div_y);
        const uint32_t heading = need(hooks.heading_between, "heading_between")(from, clamped);
        const AirPoint goal = shifted(from, heading, air_reach);
        AirPatrolGoal& built = goal_from_point(goals, order, goal, hooks);
        need(hooks.hold_goal, "hold_goal")(built, arrive_short);
        order.pieces |= pieces_turn;
        need(hooks.replace_bound, "replace_bound")(order, built);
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
    AirOrder& order,
    uint32_t events,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks
) noexcept {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return order_cannot;
    const bool dropped = dropped_bit(definition_slot(unit, definition, hooks));
    if ((events & event_cancel) != 0)
        return leave(unit, order, resolve_unit(order.target, hooks), orders, hooks);
    KingdomsUnit* target = resolve_unit(order.target, hooks);
    if ((target != nullptr && !target_kept(*target)) || !dropped)
        return leave(unit, order, target, orders, hooks);
    return engage(
        unit, definition, order, events, target, game, random_state, orders, goals, hooks, false, 0
    );
}

int32_t sim_order_air_to_air(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    uint32_t events,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks
) noexcept {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return order_cannot;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0)
        return order_cannot;
    bool leave_weapon = dropped_bit(definition_slot(unit, definition, hooks));
    KingdomsUnit* target = resolve_unit(order.target, hooks);
    if (target != nullptr) {
        const KingdomsUnitDef* target_def = need(hooks.definition_of, "definition_of")(*target);
        if (target_def == nullptr)
            not_implemented("definition_of");
        if ((target_def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
            leave_weapon = true;
    }
    if ((events & event_cancel) != 0 || (target != nullptr && !target_kept(*target)) ||
        leave_weapon)
        return leave(unit, order, target, orders, hooks);
    const int32_t range = carried_range(unit, hooks);
    target = resolve_unit(order.target, hooks);
    return engage(
        unit,
        definition,
        order,
        events,
        target,
        game,
        random_state,
        orders,
        goals,
        hooks,
        true,
        range
    );
}

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL repair, air-step, and formation move orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::high_word;
using oa::base::game_math::wrap_add;

namespace {

constexpr int32_t map_edge = 0x00c00000;
constexpr int32_t map_margin = 0xff40;
constexpr int32_t clamp_reach = 0x03200000;
constexpr int32_t retreat_reach = 0x00200000;
constexpr int32_t search_reach = 0x00a00000;
constexpr uint32_t move_hold_bits = 0x700;
constexpr uint32_t cancel_bit = 0x200;
constexpr uint32_t finish_bit = 0x100;
constexpr uint32_t step_bit = 0x20;
constexpr uint32_t formation_bit = 0x04000000;
constexpr uint32_t yield_bit = 0x08000000;
constexpr int32_t heading_step = static_cast<int32_t>(0xffffaaab);
constexpr int32_t search_span = 0x81;
constexpr int32_t search_half = 0x40;
constexpr int32_t search_span_step = 0x20;
constexpr int32_t search_half_step = 0x10;
constexpr int32_t search_limit = 0x201;
constexpr int32_t motion_wait = 10;
constexpr uint32_t move_order_low = 0x10000;
constexpr uint32_t flag_low_pair = 3;
constexpr uint32_t flag_low_a = 1;
constexpr uint32_t flag_low_b = 2;
/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Ready to take an order. The unit record does not name this flag yet.
constexpr uint32_t k_unit_ready = 0x20u;

constexpr const char* step_out_name = "VTOL_StepOut";
constexpr const char* step_out_standby_name = "VTOL_StepOutStandby";
constexpr const char* formation_name = "VTOL_Move_Formation";
constexpr const char* formation_standby_name = "VTOL_Move_FormationStandby";
constexpr const char* land_if_can_name = "VTOL_LANDIFCAN";
constexpr const char* begin_landing_name = "BeginLanding";
constexpr const char* end_transport_name = "EndTransport";

[[noreturn]] void missing(const char* name) noexcept {
    not_implemented(name);
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        missing(name);
    return fn;
}

int32_t shift16(int32_t delta) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(delta) << 16);
}

int32_t goal_cell_x(const KingdomsOrder& order) noexcept {
    return high_word(static_cast<uint32_t>(order.pos_x));
}

int32_t goal_cell_z(const KingdomsOrder& order) noexcept {
    return high_word(static_cast<uint32_t>(order.pos_z));
}

/// Tests the whole altitude word against the match limit.
bool at_altitude_limit(const KingdomsUnit& unit, const KingdomsGame& game) noexcept {
    return std::bit_cast<int32_t>(unit.block_after_sight) == game.altitude_limit;
}

bool zero_or_unordered(float value) noexcept {
    return !(value < 0.f) && !(value > 0.f);
}

int32_t map_limit(int32_t screen_div) noexcept {
    const uint32_t sum = static_cast<uint32_t>(screen_div) + static_cast<uint32_t>(map_margin);
    return static_cast<int32_t>(sum << 16);
}

int32_t clamp_axis(int32_t value, int32_t screen_div) noexcept {
    if (value < map_edge)
        return map_edge;
    const int32_t limit = map_limit(screen_div);
    if (value > limit)
        return limit;
    return value;
}

int32_t snap_axis(int32_t coord, int16_t footprint) noexcept {
    const int32_t wide = footprint;
    const int32_t shifted = static_cast<int32_t>(static_cast<uint32_t>(wide) << 19);
    const int32_t cell = (coord - shifted + 0x80000) >> 20;
    const int16_t cell_s = static_cast<int16_t>(cell);
    const int32_t sum = wide + static_cast<int32_t>(cell_s) * 2;
    return static_cast<int32_t>(static_cast<uint32_t>(sum) << 19);
}

void snap_goal(KingdomsOrder& order, const KingdomsUnit& unit) noexcept {
    order.pos_x = snap_axis(order.pos_x, unit.footprint_x);
    order.pos_z = snap_axis(order.pos_z, unit.footprint_z);
}

uint32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return oa::base::game_math::random_bounded(state, bound);
}

WorldPos unit_pos(const KingdomsUnit& unit) noexcept {
    return WorldPos{unit.pos_x, unit.pos_y, unit.pos_z};
}

const KingdomsUnitDef& definition_of(const KingdomsUnit& unit, const VtolFormationHooks& hooks) {
    const KingdomsUnitDef* def = need(hooks.definition_of, "definition_of")(hooks.context, unit);
    if (def == nullptr)
        missing("unit definition");
    return *def;
}

bool can_fly(const KingdomsUnit& unit, const VtolFormationHooks& hooks) {
    return (definition_of(unit, hooks).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
}

KingdomsUnit& unit_of(uint32_t ref, const VtolFormationHooks& hooks, const char* name) {
    KingdomsUnit* unit = need(hooks.unit_from_ref, "unit_from_ref")(hooks.context, ref);
    if (unit == nullptr)
        missing(name);
    return *unit;
}

KingdomsOrder& make_order(const OrderDraft& draft, const VtolFormationHooks& hooks) {
    KingdomsOrder* created = need(hooks.make_order, "make_order")(hooks.context, draft);
    if (created == nullptr)
        missing("vtol order");
    return *created;
}

void queue_order(KingdomsUnit& unit, KingdomsOrder& created, const VtolFormationHooks& hooks) {
    need(hooks.queue_order, "queue_order")(hooks.context, unit, created);
}

void destroy_order(KingdomsOrder& created, const VtolFormationHooks& hooks) {
    need(hooks.destroy_order, "destroy_order")(hooks.context, created);
}

void wait_order(KingdomsOrder& order, int32_t delay, const VtolFormationHooks& hooks) {
    need(hooks.wait_order, "wait_order")(hooks.context, order, delay);
}

uint8_t script_of(const char* name, const VtolFormationHooks& hooks) {
    return need(hooks.script_id_of, "script_id_of")(hooks.context, name);
}

OrderDraft blank_draft(uint8_t script) noexcept {
    OrderDraft draft{};
    draft.script_id = script;
    return draft;
}

map::FlyingGoal*
make_move(const WorldPos& position, KingdomsOrder& order, const VtolFormationHooks& hooks) {
    return need(hooks.make_move, "make_move")(hooks.context, position, order);
}

void hold_move(map::FlyingGoal* move, uint16_t hold, const VtolFormationHooks& hooks) {
    if (move == nullptr)
        missing("move target");
    need(hooks.mark_move_hold, "mark_move_hold")(hooks.context, *move, hold);
}

void apply_move(KingdomsOrder& order, map::FlyingGoal* move, const VtolFormationHooks& hooks) {
    need(hooks.apply_move, "apply_move")(hooks.context, order, move);
}

uint16_t
heading_between(const WorldPos& from, const WorldPos& to, const VtolFormationHooks& hooks) {
    return static_cast<uint16_t>(
        need(hooks.heading_between, "heading_between")(hooks.context, from, to)
    );
}

WorldPos stepped(const WorldPos& origin, uint16_t heading, int32_t reach) noexcept {
    return WorldPos{
        static_cast<int32_t>(
            static_cast<uint32_t>(origin.x) -
            static_cast<uint32_t>(oa::base::game_math::sine_scaled(heading, reach))
        ),
        origin.y,
        static_cast<int32_t>(
            static_cast<uint32_t>(origin.z) -
            static_cast<uint32_t>(oa::base::game_math::cosine_scaled(heading, reach))
        )
    };
}

int32_t turn_inside(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    const KingdomsGame& game,
    const VtolFormationHooks& hooks
) {
    const WorldPos origin = unit_pos(unit);
    WorldPos clamped = origin;
    clamped.x = clamp_axis(origin.x, game.screen_div_x);
    clamped.z = clamp_axis(origin.z, game.screen_div_y);
    const uint16_t heading = heading_between(origin, clamped, hooks);
    const WorldPos sum = stepped(origin, heading, clamp_reach);
    map::FlyingGoal* move = make_move(sum, order, hooks);
    hold_move(move, 0x80, hooks);
    order.pieces |= move_hold_bits;
    apply_move(order, move, hooks);
    return 2;
}

int32_t
within_span(KingdomsUnit& unit, int32_t mode, int32_t span, const VtolFormationHooks& hooks) {
    return need(hooks.within_span, "within_span")(hooks.context, unit, mode, span);
}

WorldPos
span_point(KingdomsUnit& unit, int32_t third, int32_t fourth, const VtolFormationHooks& hooks) {
    WorldPos out{};
    WorldPos* got = need(hooks.span_point, "span_point")(hooks.context, out, unit, third, fourth);
    if (got == nullptr)
        missing("span point");
    return *got;
}

void prepare_flight(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t third,
    int32_t fourth,
    const VtolFormationHooks& hooks
) {
    need(hooks.prepare_flight, "prepare_flight")(hooks.context, unit, order, third, fourth);
}

bool queue_step_out(
    KingdomsUnit& unit, const char* name, uint32_t& draw_state, const VtolFormationHooks& hooks
) {
    const int32_t roll = static_cast<int32_t>(draw(draw_state, 0x0f));
    OrderDraft draft = blank_draft(script_of(name, hooks));
    const int32_t sum = roll + static_cast<int32_t>(unit.footprint_x);
    draft.heading_seed = static_cast<int32_t>(static_cast<uint32_t>(sum) << 4);
    KingdomsOrder& created = make_order(draft, hooks);
    if (created.kind != 0) {
        queue_order(unit, created, hooks);
        return true;
    }
    destroy_order(created, hooks);
    return false;
}

bool queue_formation(
    KingdomsUnit& unit, const char* name, int32_t span, const VtolFormationHooks& hooks
) {
    OrderDraft draft = blank_draft(script_of(name, hooks));
    draft.span = span;
    KingdomsOrder& created = make_order(draft, hooks);
    if (created.kind != 0) {
        queue_order(unit, created, hooks);
        return true;
    }
    destroy_order(created, hooks);
    return false;
}

int32_t trunc_distance(int32_t dx, int32_t dz) noexcept {
    const uint64_t sum = static_cast<uint64_t>(static_cast<int64_t>(dx) * dx) +
                         static_cast<uint64_t>(static_cast<int64_t>(dz) * dz);
    auto root = static_cast<uint64_t>(std::sqrt(static_cast<double>(sum)));
    while (root > 0 && root * root > sum)
        --root;
    while ((root + 1) * (root + 1) <= sum)
        ++root;
    return static_cast<int32_t>(root);
}

void start_named(KingdomsUnit& unit, const char* name, const VtolFormationHooks& hooks) {
    need(hooks.start_script, "start_script")(hooks.context, unit.script, name, 0, 1);
}

int32_t
landing_delta(const KingdomsUnit& unit, const KingdomsGame& game, const VtolFormationHooks& hooks) {
    const WorldPos pos = unit_pos(unit);
    const int32_t sea = static_cast<int32_t>(game.sea_level);
    int32_t height = need(hooks.terrain_height, "terrain_height")(hooks.context, pos);
    if (height > sea)
        height = hooks.terrain_height(hooks.context, pos);
    else
        height = sea;
    const int32_t sea_again = static_cast<int32_t>(game.sea_level);
    if (height <= sea_again)
        return hooks.terrain_height(hooks.context, pos) - sea_again;
    return 0;
}

int32_t repair_search(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    int32_t span = search_span;
    int32_t half = search_half;
    while (span < search_limit) {
        WorldPos point = unit_pos(unit);
        const int32_t roll_x = static_cast<int32_t>(draw(draw_state, static_cast<uint32_t>(span)));
        const int32_t roll_z = static_cast<int32_t>(draw(draw_state, static_cast<uint32_t>(span)));
        point.x = wrap_add(point.x, shift16(roll_x - half));
        point.z = wrap_add(point.z, shift16(roll_z - half));
        point.x = snap_axis(point.x, unit.footprint_x);
        point.z = snap_axis(point.z, unit.footprint_z);
        if (need(hooks.landing_clear, "landing_clear")(hooks.context, unit, point) != 0) {
            map::FlyingGoal* move = make_move(point, order, hooks);
            apply_move(order, move, hooks);
            order.pieces = move_hold_bits;
            return 2;
        }
        span += search_span_step;
        half += search_half_step;
    }
    if ((caller_flags & move_hold_bits) != 0) {
        order.count = static_cast<int32_t>(
            static_cast<uint32_t>(order.count) + static_cast<uint32_t>(heading_step)
        );
    }
    const uint16_t heading = static_cast<uint16_t>(order.count);
    const WorldPos goal{order.pos_x, order.pos_y, order.pos_z};
    const WorldPos step = stepped(goal, heading, search_reach);
    map::FlyingGoal* move = make_move(step, order, hooks);
    hold_move(move, 0x40, hooks);
    apply_move(order, move, hooks);
    order.pieces |= move_hold_bits;
    return 2;
}

int32_t repair_phase_2(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    const WorldPos pos = unit_pos(unit);
    if (need(hooks.landing_clear, "landing_clear")(hooks.context, unit, pos) != 0) {
        const KingdomsUnitDef& def = definition_of(unit, hooks);
        if ((def.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0)
            start_named(unit, end_transport_name, hooks);
        start_named(unit, begin_landing_name, hooks);
        need(hooks.notify_script, "notify_script")(hooks.context, unit, begin_landing_name);
        map::FlyingGoal* move = make_move(pos, order, hooks);
        const int32_t delta = landing_delta(unit, game, hooks);
        if (move == nullptr)
            missing("move target");
        need(hooks.mark_move_height, "mark_move_height")(hooks.context, *move, delta);
        apply_move(order, move, hooks);
        order.pieces = move_hold_bits;
        need(hooks.report_activity, "report_activity")(hooks.context, unit, 1, 0);
        return 1;
    }
    return repair_search(unit, order, caller_flags, draw_state, hooks);
}

int32_t queue_builder(KingdomsUnit& unit, const VtolFormationHooks& hooks) {
    KingdomsUnit* builder = need(hooks.pick_builder, "pick_builder")(hooks.context, unit);
    if (builder == nullptr)
        return 0;
    return need(hooks.queue_chosen, "queue_chosen")(hooks.context, unit, *builder, 0, 0, 1, 0);
}

uint32_t weapon_ref(const KingdomsUnitDef& def, uint8_t slot, const VtolFormationHooks& hooks) {
    if (slot == 0)
        return def.weapon_1;
    if (slot == 1)
        return def.weapon_2;
    if (slot == 2)
        return def.weapon_3;
    return need(hooks.weapon_ref_at, "weapon_ref_at")(hooks.context, def, slot);
}

uint32_t bad_table(const KingdomsUnitDef& def, uint8_t slot, const VtolFormationHooks& hooks) {
    if (slot == 0)
        return def.bad_target_primary;
    if (slot == 1)
        return def.bad_target_secondary;
    if (slot == 2)
        return def.bad_target_special;
    return need(hooks.bad_target_table, "bad_target_table")(hooks.context, def, slot);
}

bool category_set(uint32_t table, uint16_t key, const VtolFormationHooks& hooks) {
    if (table == 0)
        missing("category table");
    return need(hooks.category_bit, "category_bit")(hooks.context, table, key) != 0;
}

uint8_t behavior_byte(
    const KingdomsWeapon& weapon,
    void* context,
    uint8_t (*query)(void*, const KingdomsWeapon&),
    const char* name
) {
    if (weapon.behavior == 0)
        missing("weapon behavior");
    return need(query, name)(context, weapon);
}

const KingdomsWeapon*
weapon_at(const KingdomsUnitDef& def, uint8_t slot, const VtolFormationHooks& hooks) {
    const uint32_t ref = weapon_ref(def, slot, hooks);
    if (ref == 0)
        return nullptr;
    return need(hooks.weapon_from_ref, "weapon_from_ref")(hooks.context, ref);
}

int32_t wait_two(KingdomsOrder& order, uint32_t& draw_state, const VtolFormationHooks& hooks) {
    order.pieces = move_hold_bits;
    wait_order(order, static_cast<int32_t>(draw(draw_state, 0x0a) + 5), hooks);
    return 2;
}

bool squad_ready(const KingdomsUnit& unit, const VtolFormationHooks& hooks) {
    const uint32_t seat = unit.seat;
    const uint32_t squad = unit.squad_index;
    if (need(hooks.squad_first, "squad_first")(hooks.context, seat, squad) == 0)
        return false;
    if (need(hooks.squad_second, "squad_second")(hooks.context, seat, squad) != 0)
        return true;
    if (need(hooks.squad_third, "squad_third")(hooks.context, seat, squad) != 0)
        return true;
    return need(hooks.squad_fourth, "squad_fourth")(hooks.context, seat, squad) != 0;
}

int32_t accept_chosen(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsUnit& chosen,
    const KingdomsUnitDef& def,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (order.extra > 0 && (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_order_low) {
        const int32_t dx = high_word(static_cast<uint32_t>(chosen.pos_x)) - goal_cell_x(order);
        const int32_t dz = high_word(static_cast<uint32_t>(chosen.pos_z)) - goal_cell_z(order);
        if (trunc_distance(dx, dz) >= static_cast<int32_t>(def.maneuver_leash))
            return wait_two(order, draw_state, hooks);
    }
    const uint8_t script =
        need(hooks.choose_script, "choose_script")(hooks.context, 3, unit, &chosen, nullptr, 0);
    if (script == 0)
        return wait_two(order, draw_state, hooks);
    apply_move(order, nullptr, hooks);
    OrderDraft draft = blank_draft(script);
    draft.subject = &chosen;
    draft.tag = 1;
    draft.span = static_cast<int32_t>(def.maneuver_leash);
    KingdomsOrder& created = make_order(draft, hooks);
    if (created.kind == 0) {
        destroy_order(created, hooks);
        return wait_two(order, draw_state, hooks);
    }
    if (order.extra < 0) {
        const int16_t cell_x = high_word(static_cast<uint32_t>(unit.pos_x));
        const int16_t cell_z = high_word(static_cast<uint32_t>(unit.pos_z));
        created.mark_x = cell_x;
        created.mark_z = cell_z;
        queue_order(unit, created, hooks);
        order.mark_x = cell_x;
        order.mark_z = cell_z;
        order.state = 5;
        return 4;
    }
    created.mark_x = static_cast<int16_t>(goal_cell_x(order));
    created.mark_z = static_cast<int16_t>(goal_cell_z(order));
    queue_order(unit, created, hooks);
    order.state = 0;
    return 4;
}

bool credit_ready(
    KingdomsUnit& unit,
    KingdomsUnit& credit,
    const KingdomsUnitDef& def,
    const VtolFormationHooks& hooks
) {
    if ((credit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    if ((credit.flags & k_unit_held) != 0)
        return false;
    if (!zero_or_unordered(credit.build_remaining))
        return false;
    KingdomsPlayer* owner =
        need(hooks.player_from_ref, "player_from_ref")(hooks.context, unit.seat);
    KingdomsPlayer* other = hooks.player_from_ref(hooks.context, credit.seat);
    if (owner == nullptr || other == nullptr)
        missing("seat");
    if (other->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("seat alliance");
    if (owner->allied[other->index] != 0)
        return false;
    if ((def.capability_flags & OA_KINGDOMS_CAP_WEAPON1) == 0)
        return false;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return false;
    if ((unit.flags & k_unit_held) != 0)
        return false;
    if ((unit.flags & k_unit_ready) == 0)
        return false;
    if (!zero_or_unordered(unit.build_remaining))
        return false;
    if (unit.occupy_follow != 0)
        return false;
    if (unit.carrier != 0) {
        KingdomsUnit& carrier = unit_of(unit.carrier, hooks, "carrier");
        if ((carrier.flags & OA_KINGDOMS_UNIT_AIRBASE) == 0)
            return false;
    }
    if (category_set(def.no_target, credit.type_index, hooks))
        return false;
    const uint8_t slot =
        static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit));
    if (category_set(bad_table(def, slot, hooks), credit.type_index, hooks))
        return false;
    const uint32_t selected = hooks.selected_weapon(hooks.context, unit);
    if (need(hooks.engage, "engage")(hooks.context, unit, credit, selected) != 0)
        return true;
    int32_t limit = (static_cast<int32_t>(def.maneuver_leash) * 9) / 10;
    const uint8_t range_slot = static_cast<uint8_t>(hooks.selected_weapon(hooks.context, unit));
    const KingdomsWeapon* weapon = weapon_at(def, range_slot, hooks);
    if (weapon == nullptr)
        missing("weapon");
    if (behavior_byte(*weapon, hooks.context, hooks.behavior_range, "behavior_range") == 0) {
        const uint8_t selected_again =
            static_cast<uint8_t>(hooks.selected_weapon(hooks.context, unit));
        const KingdomsWeapon* ranged = weapon_at(def, selected_again, hooks);
        if (ranged == nullptr)
            missing("weapon");
        limit = wrap_add(limit, ranged->range);
    }
    const int32_t dx = high_word(static_cast<uint32_t>(credit.pos_x)) -
                       high_word(static_cast<uint32_t>(unit.pos_x));
    const int32_t dz = high_word(static_cast<uint32_t>(credit.pos_z)) -
                       high_word(static_cast<uint32_t>(unit.pos_z));
    if (sim_order_axis_reach(dx, dz) >= limit)
        return false;
    return true;
}

bool weapon_ready(
    KingdomsUnit& unit,
    KingdomsUnit& credit,
    const KingdomsUnitDef& def,
    const VtolFormationHooks& hooks
) {
    const uint8_t slot =
        static_cast<uint8_t>(need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit));
    const KingdomsWeapon* weapon = weapon_at(def, slot, hooks);
    if (weapon == nullptr)
        return false;
    if (behavior_byte(*weapon, hooks.context, hooks.behavior_stone, "behavior_stone") != 0) {
        const KingdomsUnitDef& credit_def = definition_of(credit, hooks);
        if ((credit_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0)
            return false;
    }
    if (behavior_byte(*weapon, hooks.context, hooks.behavior_freeze, "behavior_freeze") != 0) {
        const KingdomsUnitDef& credit_def = definition_of(credit, hooks);
        if ((credit_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0)
            return false;
    }
    if (behavior_byte(*weapon, hooks.context, hooks.behavior_range, "behavior_range") != 0) {
        if ((credit.flags & flag_low_pair) != flag_low_a)
            return false;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0) {
        if ((credit.flags & flag_low_pair) != flag_low_b)
            return false;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_NO_AIR) != 0) {
        if ((credit.flags & flag_low_pair) == flag_low_b)
            return false;
    }
    return need(hooks.weapon_accepts, "weapon_accepts")(hooks.context, *weapon, credit) != 0;
}

int32_t engage_phase(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if ((caller_flags & move_hold_bits) != 0)
        return 1;
    const bool maze = order.extra < 0 || (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) != 0;
    if (order.extra == 0 || !maze)
        return wait_two(order, draw_state, hooks);
    KingdomsUnit* builder = need(hooks.pick_builder, "pick_builder")(hooks.context, unit);
    if (builder != nullptr)
        return accept_chosen(unit, order, *builder, definition_of(unit, hooks), draw_state, hooks);
    if (unit.credit_unit == 0)
        return wait_two(order, draw_state, hooks);
    auto* attacker = need(hooks.credit_at, "credit_at")(hooks.context, unit.credit_unit);
    if (!attacker)
        missing("credit unit");
    KingdomsUnit& credit = *attacker;
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    if (!credit_ready(unit, credit, def, hooks))
        return wait_two(order, draw_state, hooks);
    if (!weapon_ready(unit, credit, def, hooks))
        return wait_two(order, draw_state, hooks);
    return accept_chosen(unit, order, credit, def, draw_state, hooks);
}

int32_t formation_far(KingdomsUnit& unit, KingdomsOrder& order, const VtolFormationHooks& hooks) {
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    const int32_t goal_x = goal_cell_x(order);
    const int32_t goal_z = goal_cell_z(order);
    const int32_t mark_distance = trunc_distance(order.mark_x - goal_x, order.mark_z - goal_z);
    const int32_t unit_distance = trunc_distance(
        high_word(static_cast<uint32_t>(unit.pos_x)) - goal_x,
        high_word(static_cast<uint32_t>(unit.pos_z)) - goal_z
    );
    const int32_t limit = static_cast<int32_t>(def.maneuver_leash) / 3 + mark_distance;
    if (unit_distance <= limit) {
        order.state = 0;
        return 4;
    }
    WorldPos point{
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(order.mark_x)) << 16),
        unit.pos_y,
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(order.mark_z)) << 16)
    };
    const uint8_t script =
        need(hooks.choose_script, "choose_script")(hooks.context, 2, unit, nullptr, &point, 0);
    if (script == 0)
        return 7;
    OrderDraft draft = blank_draft(script);
    draft.goal = &point;
    draft.heading_seed = static_cast<int32_t>(def.maneuver_leash >> 2);
    draft.tag = 1;
    KingdomsOrder& created = make_order(draft, hooks);
    if (created.kind == 0) {
        destroy_order(created, hooks);
        return 7;
    }
    queue_order(unit, created, hooks);
    order.state = 0;
    return 4;
}

bool farther_than_unit(const KingdomsOrder& order, const WorldPos& span, const KingdomsUnit& unit) {
    const int32_t span_high = oa::base::game_math::squared_magnitude_high(
        order.pos_x - span.x, order.pos_y - span.y, order.pos_z - span.z
    );
    const int32_t unit_high = oa::base::game_math::squared_magnitude_high(
        order.pos_x - unit.pos_x, order.pos_y - unit.pos_y, order.pos_z - unit.pos_z
    );
    return span_high > unit_high;
}

} // namespace

static_assert(vtol_formation_not_implemented.size() == 0);

int32_t sim_order_vtol_step_out(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (at_altitude_limit(unit, game)) {
        turn_inside(unit, order, game, hooks);
        return 5;
    }
    if (order.state == 1)
        return 5;
    if (order.state != 0 || unit.motion == 0 || !can_fly(unit, hooks))
        return 7;

    // Score eighth-turns from the current heading. A tracked unit adds
    // one band of cost to every direction that faces it.
    std::array<uint32_t, 8> scores{100, 0, 100, 200, 300, 200, 100, 0};
    for (auto& score : scores)
        score += draw(draw_state, 80);
    if (unit.track_count > static_cast<int32_t>(std::size(unit.track_unit)))
        missing("track entry");
    for (int32_t i = 0; i < unit.track_count; ++i) {
        const auto slot = unit.track_unit[i];
        if (!slot || slot >= units.size() || !(units[slot].flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        for (std::size_t j = 0; j < scores.size(); ++j) {
            if (sim_vtol_bearing_ahead(units[slot], unit, static_cast<int32_t>(j)))
                scores[j] += 100;
        }
    }
    const auto best = std::min_element(scores.begin(), scores.end());
    const auto direction = static_cast<uint32_t>(best - scores.begin());
    const auto quarter = static_cast<uint32_t>(order.count / 4);
    const auto shorter = draw(draw_state, quarter);
    const auto longer = draw(draw_state, quarter);
    const auto reach =
        static_cast<int32_t>((static_cast<uint32_t>(order.count) - shorter + longer) << 16);
    const auto heading = static_cast<uint16_t>(
        unit.heading + direction * 0x2000u + draw(draw_state, 0x2000) - 0x1000u
    );
    const auto destination = stepped(unit_pos(unit), heading, reach);
    order.pos_x = destination.x;
    order.pos_y = destination.y;
    order.pos_z = destination.z;
    auto* move = make_move(destination, order, hooks);
    hold_move(move, static_cast<uint16_t>((draw(draw_state, 5) + 5) * 16), hooks);
    apply_move(order, move, hooks);
    order.pieces = move_hold_bits;
    return 1;
}

int32_t sim_order_vtol_get_repaired(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (order.next != 0)
        return 5;
    if ((caller_flags & cancel_bit) != 0)
        return 5;
    if (at_altitude_limit(unit, game))
        return turn_inside(unit, order, game, hooks);
    if (unit.stage >= 5) {
        if (!queue_step_out(unit, step_out_name, draw_state, hooks))
            return 8;
        wait_order(order, 1, hooks);
        return 0;
    }
    if (within_span(unit, 1, 3, hooks) != 0)
        return queue_formation(unit, formation_standby_name, -2, hooks) ? 5 : 7;
    switch (order.state) {
    case 0:
        if (unit.motion == 0 || !can_fly(unit, hooks))
            return 7;
        if (order.pos_x == 0 && order.pos_z == 0 && order.pos_y == 0) {
            order.pos_x = unit.pos_x;
            order.pos_y = unit.pos_y;
            order.pos_z = unit.pos_z;
        }
        {
            const uint32_t rolled = draw(draw_state, 0x10000);
            order.count = static_cast<int32_t>(rolled);
            order.extra = static_cast<int32_t>(rolled & 1u);
        }
        prepare_flight(unit, order, 0, 1, hooks);
        return 1;
    case 1: {
        if (need(hooks.motion_state, "motion_state")(hooks.context, unit) <= motion_wait)
            return 1;
        const WorldPos step = stepped(unit_pos(unit), unit.heading, retreat_reach);
        map::FlyingGoal* move = make_move(step, order, hooks);
        apply_move(order, move, hooks);
        order.pieces = move_hold_bits;
        return 1;
    }
    case 2:
        return repair_phase_2(unit, order, caller_flags, game, draw_state, hooks);
    case 3:
        if ((caller_flags & finish_bit) == 0)
            return 8;
        need(hooks.motion_command, "motion_command")(hooks.context, unit, 1);
        return 5;
    default:
        return 7;
    }
}

int32_t sim_step_vtol_air_order(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t /*caller_flags*/,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (at_altitude_limit(unit, game))
        return turn_inside(unit, order, game, hooks);
    if (unit.stage >= 5) {
        if (!queue_step_out(unit, step_out_standby_name, draw_state, hooks))
            return 8;
        wait_order(order, 1, hooks);
        return 0;
    }
    if (within_span(unit, 1, 2, hooks) != 0)
        return queue_formation(unit, formation_standby_name, -1, hooks) ? 0 : 7;
    switch (order.state) {
    case 0:
        if (unit.motion == 0 || !can_fly(unit, hooks))
            return 7;
        need(hooks.signal_weapons, "signal_weapons")(hooks.context, unit, 3);
        order.pieces |= step_bit;
        wait_order(order, 1, hooks);
        {
            KingdomsUnit& target = unit_of(order.bound, hooks, "order target");
            order.mark_x = high_word(static_cast<uint32_t>(target.pos_x));
            order.mark_z = high_word(static_cast<uint32_t>(target.pos_z));
        }
        return 1;
    case 1:
        if (queue_builder(unit, hooks) == 0)
            return 1;
        order.pieces = 0;
        order.state = 0;
        return 3;
    case 2:
        if (can_fly(unit, hooks) && (unit.flags & flag_low_pair) == flag_low_b) {
            const WorldPos goal{order.pos_x, order.pos_y, order.pos_z};
            OrderDraft draft = blank_draft(script_of(land_if_can_name, hooks));
            draft.goal = &goal;
            KingdomsOrder& created = make_order(draft, hooks);
            if (created.kind != 0) {
                queue_order(unit, created, hooks);
                return 5;
            }
            destroy_order(created, hooks);
        }
        order.pieces |= step_bit;
        wait_order(order, static_cast<int32_t>(draw(draw_state, 7) + 7), hooks);
        order.state = 1;
        return 2;
    default:
        return 7;
    }
}

int32_t sim_order_vtol_standby_and_vtol_move_formation(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t /*caller_flags*/,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (at_altitude_limit(unit, game))
        return turn_inside(unit, order, game, hooks);
    if (order.state != 0 && unit.stage >= 5) {
        const char* name =
            (order.marks & formation_bit) != 0 ? step_out_standby_name : step_out_name;
        if (!queue_step_out(unit, name, draw_state, hooks))
            return 8;
        wait_order(order, 1, hooks);
        return 0;
    }
    const int32_t span = order.limit;
    const bool positive_absent_or_exceeded = span <= 0 || within_span(unit, 0, span, hooks) != 0;
    const bool negative_absent_or_exceeded = span >= 0 || within_span(unit, 1, -span, hooks) != 0;
    if (positive_absent_or_exceeded && negative_absent_or_exceeded) {
        switch (order.state) {
        case 0:
            if (unit.motion == 0 || !can_fly(unit, hooks))
                return 7;
            {
                const int32_t nonpositive = span <= 0 ? 1 : 0;
                const int32_t bit = static_cast<int32_t>((order.marks >> 26) & 1u);
                const WorldPos point = span_point(unit, bit, nonpositive, hooks);
                order.pos_x = point.x;
                order.pos_y = point.y;
                order.pos_z = point.z;
            }
            prepare_flight(unit, order, 0, 0, hooks);
            return 1;
        case 1:
            need(hooks.busy_weapons, "busy_weapons")(hooks.context, unit, 3);
            snap_goal(order, unit);
            {
                const WorldPos goal{order.pos_x, order.pos_y, order.pos_z};
                map::FlyingGoal* move = make_move(goal, order, hooks);
                hold_move(move, 0x10, hooks);
                apply_move(order, move, hooks);
            }
            wait_order(order, static_cast<int32_t>(draw(draw_state, 0x0a) + 5), hooks);
            return 0;
        default:
            return 7;
        }
    }
    if ((order.marks & formation_bit) == 0 || !squad_ready(unit, hooks))
        return 5;
    if (queue_builder(unit, hooks) != 0) {
        order.pieces = 0;
        order.state = 0;
        return 3;
    }
    const uint32_t along = draw(draw_state, 0x14);
    const uint32_t across = draw(draw_state, 0x0a);
    const int32_t reach = static_cast<int32_t>((along + across + 10u) << 20);
    const uint32_t spin = draw(draw_state, 0x1000);
    const uint16_t heading = static_cast<uint16_t>(
        static_cast<uint16_t>(unit.heading - 0x800) + static_cast<uint16_t>(spin)
    );
    const WorldPos step = stepped(unit_pos(unit), heading, reach);
    map::FlyingGoal* move = make_move(step, order, hooks);
    hold_move(move, 0x40, hooks);
    apply_move(order, move, hooks);
    order.pieces |= move_hold_bits;
    return 0;
}

int32_t sim_order_vtol_move_formation_standby(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
) {
    if (at_altitude_limit(unit, game))
        return turn_inside(unit, order, game, hooks);
    if (order.state != 0 && unit.stage >= 5) {
        if (!queue_step_out(unit, step_out_name, draw_state, hooks))
            return 8;
        wait_order(order, 1, hooks);
        return 0;
    }
    if (within_span(unit, 1, 3, hooks) != 0) {
        const WorldPos point = span_point(unit, 0, 1, hooks);
        if (farther_than_unit(order, point, unit)) {
            if ((order.marks & yield_bit) != 0 && draw(draw_state, 4) == 0) {
                need(hooks.release_formation, "release_formation")(hooks.context, unit);
                need(hooks.clear_hold, "clear_hold")(hooks.context, unit, 0);
                return 2;
            }
            order.marks |= yield_bit;
        }
        return queue_formation(unit, formation_name, -2, hooks) ? 0 : 7;
    }
    if (within_span(unit, 0, 4, hooks) != 0)
        return queue_formation(unit, formation_name, 4, hooks) ? 0 : 7;
    if ((order.marks & yield_bit) != 0 && draw(draw_state, 0x0a) == 0)
        order.marks &= ~yield_bit;
    switch (order.state) {
    case 0:
        if (unit.motion == 0 || !can_fly(unit, hooks))
            return 7;
        prepare_flight(unit, order, 0, 0, hooks);
        return 1;
    case 1: {
        need(hooks.busy_weapons, "busy_weapons")(hooks.context, unit, 3);
        snap_goal(order, unit);
        const WorldPos goal{order.pos_x, order.pos_y, order.pos_z};
        map::FlyingGoal* move = make_move(goal, order, hooks);
        const uint32_t ticks = draw(draw_state, 5) + 5;
        hold_move(move, static_cast<uint16_t>(ticks << 4), hooks);
        apply_move(order, move, hooks);
        order.pieces = move_hold_bits;
        wait_order(order, static_cast<int32_t>(draw(draw_state, 0x0a) + 5), hooks);
        return 1;
    }
    case 2:
        return engage_phase(unit, order, caller_flags, draw_state, hooks);
    case 3:
        if (order.next != 0)
            return 5;
        need(hooks.busy_weapons, "busy_weapons")(hooks.context, unit, 3);
        snap_goal(order, unit);
        {
            const WorldPos goal{order.pos_x, order.pos_y, order.pos_z};
            map::FlyingGoal* move = make_move(goal, order, hooks);
            apply_move(order, move, hooks);
        }
        order.pieces = move_hold_bits;
        return 1;
    case 4:
        return 5;
    case 5:
        return formation_far(unit, order, hooks);
    default:
        return 7;
    }
}

} // namespace oa::kingdoms::sim::orders

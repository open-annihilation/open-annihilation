// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr int32_t map_edge = 0x00c00000;
constexpr int32_t map_margin = 0xff40;
constexpr int32_t ceiling_reach = 0x03200000;
constexpr int32_t unload_orbit_reach = 0x01400000;
constexpr int32_t seek_orbit_reach = 0x00a00000;
constexpr int32_t range_pad = 0xa0;
constexpr int32_t stage_limit = 5;
constexpr int32_t step_draw = 0x0f;
constexpr int32_t step_shift = 4;
constexpr int32_t leave_draw = 4;
constexpr int32_t evade_leave_draw = 2;
constexpr int32_t unload_clear_draw = 0x0a;
constexpr int32_t evade_clear_draw = 0x19;
constexpr int32_t heading_draw = 0x10000;
constexpr int32_t turn_draw = 0x2000;
constexpr int32_t unload_turn = -0x4000;
constexpr int32_t evade_turn = -0x5555;
constexpr int32_t unload_wait = 0x0f;
constexpr int32_t seek_wait_draw = 7;
constexpr int32_t seek_wait_add = 7;
constexpr int32_t evade_wait_draw = 0x1e;
constexpr int32_t evade_wait_add = 0x1e;
constexpr int32_t step_wait = 1;
constexpr int32_t span_one = 1;
constexpr int32_t span_unload = 4;
constexpr int32_t span_evade = 5;
constexpr int32_t formation_span = -3;
constexpr int32_t evade_formation_span = -4;
constexpr int32_t lateral_limit = 100;
constexpr int32_t goal_hold = 0x80;
constexpr int32_t weapon_slots = 3;
constexpr int32_t notify_code = 3;
constexpr int32_t follow_command = 8;
constexpr int32_t seek_command = 7;
constexpr int32_t chosen_mark = 1;
constexpr uint32_t cancel_bit = 0x200;
constexpr uint32_t cargo_drop = 0x208;
constexpr uint32_t engage_bit = 0x10;
constexpr uint32_t turn_bits = 0x700;
constexpr uint32_t hold_bits = 0x700;
constexpr uint32_t orbit_bits = 0x718;
constexpr uint32_t span_bit = 0x08000000;
constexpr uint32_t follow_ready = 0x00080000;
constexpr uint32_t hold_squad = 0x01000000;
constexpr uint32_t drop_squad = 0x04000000;
constexpr uint32_t dropped_owner = 0x1000;
constexpr uint32_t wake_bit = 1;

constexpr const char* step_out_name = "VTOL_StepOut";
constexpr const char* formation_name = "VTOL_Move_Formation";
constexpr const char* seek_guard_name = "VTOL_SEEKGUARD";
constexpr const char* repair_name = "RepairUnit";
constexpr const char* vtol_repair_name = "VTOL_RepairUnit";
constexpr const char* building_name = "BuildingBuild";
constexpr const char* help_name = "HelpBuild";
constexpr const char* mobile_name = "MobileBuild";
constexpr const char* vtol_help_name = "VTOL_HelpBuild";
constexpr const char* vtol_mobile_name = "VTOL_MobileBuild";

[[noreturn]] void missing(const char* name) noexcept {
    not_implemented(name);
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        missing(name);
    return fn;
}

int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t held_altitude(const KingdomsUnit& unit) noexcept {
    int32_t value = 0;
    static_assert(sizeof unit.block_after_sight == sizeof value);
    std::memcpy(&value, unit.block_after_sight, sizeof value);
    return value;
}

int8_t unit_stage(const KingdomsUnit& unit) noexcept {
    return unit.stage;
}

bool kept(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & dropped_owner) == 0;
}

bool can_fly(const KingdomsUnitDef& def) noexcept {
    return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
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

FlightPos unit_pos(const KingdomsUnit& unit) noexcept {
    return FlightPos{unit.pos_x, unit.pos_y, unit.pos_z};
}

FlightPos order_goal(const FlightOrder& order) noexcept {
    return FlightPos{order.goal_x, order.goal_y, order.goal_z};
}

void copy_goal(FlightOrder& order, const FlightPos& pos) noexcept {
    order.goal_x = pos.x;
    order.goal_y = pos.y;
    order.goal_z = pos.z;
}

bool goal_clear(const FlightOrder& order) noexcept {
    return order.goal_x == 0 && order.goal_y == 0 && order.goal_z == 0;
}

uint32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return oa::base::game_math::random_bounded(state, bound);
}

FlightPos orbit_at(const FlightPos& origin, uint16_t heading, int32_t reach) noexcept {
    const int32_t east = -oa::base::game_math::sine_scaled(heading, reach);
    const int32_t north = -oa::base::game_math::cosine_scaled(heading, reach);
    return FlightPos{wrap_add(origin.x, east), origin.y, wrap_add(origin.z, north)};
}

uint16_t heading_back(const FlightPos& from, const FlightPos& to) noexcept {
    return oa::base::game_math::direction(from.x - to.x, from.z - to.z);
}

FlightOrder& take_order(FlightStore& store) {
    if (store.order_count >= store.order_capacity || store.orders == nullptr)
        missing("flight order store");
    FlightOrder* order = store.orders[store.order_count++];
    if (order == nullptr)
        missing("flight order store");
    return *order;
}

FlightGoal* take_goal(FlightStore& store) {
    if (store.goal_count >= store.goal_capacity || store.goals == nullptr)
        missing("flight goal store");
    return store.goals[store.goal_count++];
}

uint8_t script_of(const char* name, const FlightHooks& hooks) {
    return need(hooks.script_id_of, "script_id_of")(hooks.context, name);
}

void construct_order(FlightOrder& order, const FlightDraft& draft, const FlightHooks& hooks) {
    need(hooks.construct_order, "construct_order")(hooks.context, order, draft);
}

void destroy_order(FlightOrder& order, const FlightHooks& hooks) {
    need(hooks.destroy_order, "destroy_order")(hooks.context, order);
}

void queue_at_head(KingdomsUnit& unit, FlightOrder& order, const FlightHooks& hooks) {
    need(hooks.queue_at_head, "queue_at_head")(hooks.context, unit, order);
}

void queue_front(KingdomsUnit& unit, FlightOrder& order, const FlightHooks& hooks) {
    need(hooks.queue_front, "queue_front")(hooks.context, unit, order);
}

void wait_order(FlightOrder& order, int32_t delay, const FlightHooks& hooks) {
    need(hooks.wait_order, "wait_order")(hooks.context, order, delay);
}

void attach_goal(FlightOrder& order, FlightGoal* goal, const FlightHooks& hooks) {
    need(hooks.attach_goal, "attach_goal")(hooks.context, order, goal);
}

KingdomsUnit* unit_of(uint32_t ref, const FlightHooks& hooks) {
    if (ref == 0)
        return nullptr;
    KingdomsUnit* unit = need(hooks.unit_from_ref, "unit_from_ref")(hooks.context, ref);
    if (unit == nullptr)
        missing("unit");
    return unit;
}

uint32_t unit_ref(const KingdomsUnit& unit, const FlightHooks& hooks) {
    return need(hooks.unit_ref, "unit_ref")(hooks.context, unit);
}

const KingdomsUnitDef& definition_of(const KingdomsUnit& unit, const FlightHooks& hooks) {
    const KingdomsUnitDef* def = need(hooks.definition_of, "definition_of")(hooks.context, unit);
    if (def == nullptr)
        missing("unit definition");
    return *def;
}

KingdomsPlayer& player_of(uint32_t ref, const FlightHooks& hooks) {
    if (ref == 0)
        missing("player");
    KingdomsPlayer* player = need(hooks.player_from_ref, "player_from_ref")(hooks.context, ref);
    if (player == nullptr)
        missing("player");
    return *player;
}

const KingdomsWeapon& weapon_of(uint32_t ref, const FlightHooks& hooks) {
    if (ref == 0)
        missing("weapon");
    const KingdomsWeapon* weapon =
        need(hooks.weapon_from_ref, "weapon_from_ref")(hooks.context, ref);
    if (weapon == nullptr)
        missing("weapon");
    return *weapon;
}

FlightOrder& order_of(uint32_t ref, const FlightHooks& hooks) {
    if (ref == 0)
        missing("order");
    FlightOrder* order = need(hooks.order_from_ref, "order_from_ref")(hooks.context, ref);
    if (order == nullptr)
        missing("order");
    return *order;
}

int32_t outside_span(KingdomsUnit& unit, int32_t mode, const FlightHooks& hooks) {
    return need(hooks.within_span, "within_span")(hooks.context, unit, span_one, mode);
}

int32_t queue_chosen(
    KingdomsUnit& unit,
    KingdomsUnit* other,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d,
    const FlightHooks& hooks
) {
    return need(hooks.queue_chosen, "queue_chosen")(hooks.context, unit, other, a, b, c, d);
}

FlightGoal* prepare_goal(
    FlightOrder& order, const FlightPos& pos, FlightStore& store, const FlightHooks& hooks
) {
    FlightGoal* goal = take_goal(store);
    if (goal != nullptr)
        need(hooks.construct_goal, "construct_goal")(hooks.context, *goal, pos, order);
    need(hooks.mark_goal, "mark_goal")(hooks.context, goal, static_cast<uint16_t>(goal_hold));
    return goal;
}

void plant_goal(
    FlightOrder& order, const FlightPos& pos, FlightStore& store, const FlightHooks& hooks
) {
    attach_goal(order, prepare_goal(order, pos, store, hooks), hooks);
}

void turn_heading(FlightOrder& order, uint32_t& state, int32_t bias) noexcept {
    const uint32_t roll = draw(state, static_cast<uint32_t>(turn_draw));
    order.heading_seed += bias - static_cast<int32_t>(roll);
}

int32_t weapon_reach(KingdomsUnit& unit, const FlightHooks& hooks) {
    const uint32_t selected = need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
    const uint32_t slot = selected & 0xffu;
    if (slot >= static_cast<uint32_t>(weapon_slots))
        missing("weapon slot");
    const KingdomsWeapon& weapon = weapon_of(unit.weapons[slot].weapon, hooks);
    const uint32_t widened = static_cast<uint32_t>(weapon.range) + static_cast<uint32_t>(range_pad);
    return static_cast<int32_t>(widened << 16);
}

bool slot_selected(const KingdomsUnit& unit, const KingdomsUnitDef& def, int32_t index) noexcept {
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0)
        return true;
    if ((unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == OA_KINGDOMS_UNIT_WEAPON_SELECT)
        return true;
    return index == static_cast<int32_t>(unit.flags >> 30);
}

bool category_set(uint32_t table, uint16_t key, const FlightHooks& hooks) {
    return need(hooks.category_bit, "category_bit")(hooks.context, table, key) != 0;
}

uint32_t bad_target(const KingdomsUnitDef& def, int32_t slot) noexcept {
    if (slot == 0)
        return def.bad_target_primary;
    if (slot == 1)
        return def.bad_target_secondary;
    return def.bad_target_special;
}

int32_t push_inside(
    KingdomsUnit& unit,
    FlightOrder& order,
    const KingdomsGame& game,
    FlightStore& store,
    const FlightHooks& hooks
) {
    const FlightPos origin = unit_pos(unit);
    FlightPos clamped = origin;
    clamped.x = clamp_axis(origin.x, game.screen_div_x);
    clamped.z = clamp_axis(origin.z, game.screen_div_y);
    const FlightPos shifted = orbit_at(origin, heading_back(origin, clamped), ceiling_reach);
    FlightGoal* goal = prepare_goal(order, shifted, store, hooks);
    order.flags |= hold_bits;
    attach_goal(order, goal, hooks);
    return 2;
}

int32_t
queue_script(KingdomsUnit& unit, FlightOrder& created, const FlightHooks& hooks, bool front) {
    if (created.script_id != 0) {
        if (front)
            queue_front(unit, created, hooks);
        else
            queue_at_head(unit, created, hooks);
        return 1;
    }
    destroy_order(created, hooks);
    return 0;
}

FlightDraft named_draft(const char* name, const FlightHooks& hooks) {
    FlightDraft draft{};
    draft.script_id = script_of(name, hooks);
    return draft;
}

int32_t try_step_out(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t& state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    FlightDraft draft = named_draft(step_out_name, hooks);
    const int32_t roll = static_cast<int32_t>(draw(state, static_cast<uint32_t>(step_draw)));
    const int32_t sum = roll + static_cast<int32_t>(unit.footprint_x);
    draft.heading_seed = static_cast<int32_t>(static_cast<uint32_t>(sum) << step_shift);
    FlightOrder& created = take_order(store);
    construct_order(created, draft, hooks);
    if (queue_script(unit, created, hooks, false) != 0) {
        wait_order(order, step_wait, hooks);
        return 0;
    }
    return 8;
}

int32_t try_formation(
    KingdomsUnit& unit,
    FlightOrder& order,
    const FlightDraft& draft,
    FlightStore& store,
    const FlightHooks& hooks,
    int32_t absent
) {
    order.script_flags |= span_bit;
    FlightOrder& created = take_order(store);
    construct_order(created, draft, hooks);
    if (queue_script(unit, created, hooks, false) != 0)
        return 0;
    return absent;
}

int32_t evade_lateral(const FlightOrder& order) noexcept {
    if (order.tag < lateral_limit)
        return 0;
    if (order.span == 0)
        return -1;
    return 1;
}

bool flying(const KingdomsUnit& unit, const FlightHooks& hooks) {
    if (unit.motion == 0)
        return false;
    return can_fly(definition_of(unit, hooks));
}

void store_heading(FlightOrder& order, uint32_t& state) noexcept {
    const uint32_t roll = draw(state, static_cast<uint32_t>(heading_draw));
    order.heading_seed = static_cast<int32_t>(roll);
    order.tag = static_cast<int32_t>(roll & wake_bit);
}

int32_t orbit_order(
    FlightOrder& order,
    const FlightPos& origin,
    int32_t reach,
    int32_t delay,
    uint32_t flag_bits,
    bool flags_before_wait,
    FlightStore& store,
    const FlightHooks& hooks
) {
    const uint16_t heading = static_cast<uint16_t>(order.heading_seed);
    plant_goal(order, orbit_at(origin, heading, reach), store, hooks);
    if (!flags_before_wait)
        wait_order(order, delay, hooks);
    order.flags |= flag_bits;
    if (flags_before_wait)
        wait_order(order, delay, hooks);
    return 2;
}

void walk_weapons(
    KingdomsUnit& unit, KingdomsUnit& credit, const KingdomsUnitDef& def, const FlightHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0)
        return;
    for (int32_t slot = 0; slot < weapon_slots; ++slot) {
        const KingdomsWeaponSlot& mounted = unit.weapons[slot];
        if (mounted.weapon == 0)
            continue;
        if ((mounted.flags & OA_KINGDOMS_SLOT_ATTACHED) == 0)
            continue;
        const KingdomsWeapon& weapon = weapon_of(mounted.weapon, hooks);
        if ((weapon.flags & OA_KINGDOMS_WEAPON_COMMAND_FIRE) != 0)
            continue;
        if (!slot_selected(unit, def, slot))
            continue;
        KingdomsUnit* aimed = need(hooks.weapon_target, "weapon_target")(
            hooks.context, unit, static_cast<uint32_t>(slot)
        );
        const bool live = aimed != nullptr && kept(*aimed);
        bool refused = true;
        if (live) {
            const int32_t damage = need(hooks.weapon_damage, "weapon_damage")(
                hooks.context, unit, *aimed, static_cast<uint32_t>(slot)
            );
            if (damage != 0)
                refused = category_set(bad_target(def, slot), aimed->type_index, hooks);
        }
        if (!live || refused)
            need(hooks.store_target, "store_target")(
                hooks.context, unit, credit, static_cast<uint32_t>(slot)
            );
    }
}

int32_t follow_built(
    KingdomsUnit& unit,
    FlightOrder& order,
    const FlightDraft& draft,
    FlightStore& store,
    const FlightHooks& hooks,
    int32_t absent
) {
    attach_goal(order, nullptr, hooks);
    FlightOrder& created = take_order(store);
    construct_order(created, draft, hooks);
    if (created.script_id == 0) {
        destroy_order(created, hooks);
        return absent;
    }
    queue_at_head(unit, created, hooks);
    order.flags = 0;
    return 3;
}

int32_t engage_credit(
    KingdomsUnit& unit,
    FlightOrder& order,
    KingdomsUnit& cargo,
    uint32_t reason,
    FlightStore& store,
    const FlightHooks& hooks
) {
    KingdomsUnit* credit = unit_of(cargo.credit_unit, hooks);
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    bool special = credit != nullptr && kept(*credit);
    if (special) {
        const KingdomsPlayer& owner = player_of(unit.seat, hooks);
        const KingdomsPlayer& other = player_of(credit->seat, hooks);
        if (owner.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            missing("alliance");
        if (other.allied[owner.index] != 0)
            special = false;
        else if ((reason & engage_bit) == 0)
            special = false;
        else if (category_set(def.no_target, credit->type_index, hooks))
            special = false;
    }
    if (special) {
        if (queue_chosen(unit, credit, chosen_mark, 0, 0, 0, hooks) != 0) {
            order.flags = 0;
            return 3;
        }
        walk_weapons(unit, *credit, def, hooks);
    }
    const int32_t lifts = need(hooks.can_lift, "can_lift")(hooks.context, unit, &cargo);
    if (lifts == 0) {
        const int32_t builds = need(hooks.can_build, "can_build")(hooks.context, unit, &cargo);
        if (builds == 0)
            return -1;
    }
    const uint8_t chosen = need(hooks.choose_script, "choose_script")(
        hooks.context, follow_command, unit, &cargo, 0, 0
    );
    if (chosen == 0)
        return -1;
    FlightDraft draft{};
    draft.script_id = chosen;
    draft.subject = order.subject;
    return follow_built(unit, order, draft, store, hooks, 8);
}

const FlightOrder* cargo_order(const KingdomsUnit& cargo, const FlightHooks& hooks) {
    if (cargo.node_list == 0)
        return nullptr;
    return &order_of(cargo.node_list, hooks);
}

bool builder_script(uint8_t script, const FlightHooks& hooks) {
    if (script == script_of(building_name, hooks))
        return true;
    if (script == script_of(mobile_name, hooks))
        return true;
    if (script == script_of(help_name, hooks))
        return true;
    if (script == script_of(vtol_mobile_name, hooks))
        return true;
    return script == script_of(vtol_help_name, hooks);
}

int32_t follow_cargo_order(
    KingdomsUnit& unit,
    FlightOrder& order,
    const KingdomsUnit& cargo,
    FlightStore& store,
    const FlightHooks& hooks
) {
    const FlightOrder* followed = cargo_order(cargo, hooks);
    if (followed == nullptr || followed->script_id == 0)
        return -1;
    if ((followed->script_flags & follow_ready) == 0)
        return -1;
    if (followed->subject == unit_ref(unit, hooks))
        return -1;
    uint8_t script = followed->script_id;
    if (script == script_of(repair_name, hooks))
        script = script_of(vtol_repair_name, hooks);
    KingdomsUnit* subject = unit_of(followed->subject, hooks);
    const FlightPos goal = order_goal(*followed);
    if (builder_script(script, hooks)) {
        if (need(hooks.can_build, "can_build")(hooks.context, unit, subject) == 0)
            return -1;
        const uint8_t help = script_of(vtol_help_name, hooks);
        if (help == 0)
            return -1;
        FlightDraft draft{};
        draft.script_id = help;
        draft.subject = followed->subject;
        draft.goal = &goal;
        return follow_built(unit, order, draft, store, hooks, -1);
    }
    if (script != script_of(vtol_repair_name, hooks))
        return -1;
    if (need(hooks.can_lift, "can_lift")(hooks.context, unit, subject) == 0)
        return -1;
    FlightDraft draft{};
    draft.script_id = script;
    draft.subject = followed->subject;
    draft.goal = &goal;
    return follow_built(unit, order, draft, store, hooks, -1);
}

int32_t unload_orbit(
    KingdomsUnit& unit,
    FlightOrder& order,
    KingdomsUnit& cargo,
    uint32_t reason,
    uint32_t& state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if ((reason & turn_bits) != 0)
        turn_heading(order, state, unload_turn);
    int32_t reach = unload_orbit_reach;
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0)
        reach = weapon_reach(unit, hooks);
    return orbit_order(order, unit_pos(cargo), reach, unload_wait, orbit_bits, true, store, hooks);
}

int32_t unload_phase_zero(
    KingdomsUnit& unit, FlightOrder& order, uint32_t& state, const FlightHooks& hooks
) {
    if (!flying(unit, hooks))
        return 7;
    need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
    store_heading(order, state);
    return 1;
}

int32_t seek_guard(
    KingdomsUnit& unit,
    FlightOrder& order,
    KingdomsUnit* cargo,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if (order.next != 0)
        return 5;
    const FlightPos goal = order_goal(order);
    FlightDraft draft = named_draft(seek_guard_name, hooks);
    draft.goal = &goal;
    if (cargo != nullptr && kept(*cargo))
        draft.subject = order.subject;
    FlightOrder& created = take_order(store);
    construct_order(created, draft, hooks);
    queue_script(unit, created, hooks, true);
    return 5;
}

void release_visit(FlightStore& store) noexcept {
    store.visit_count = 0;
}

int32_t seek_orbit(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t reason,
    uint32_t& state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if ((reason & turn_bits) != 0)
        turn_heading(order, state, unload_turn);
    int32_t reach = seek_orbit_reach;
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0)
        reach = weapon_reach(unit, hooks);
    const uint32_t roll = draw(state, static_cast<uint32_t>(seek_wait_draw));
    const int32_t delay = static_cast<int32_t>(roll) + seek_wait_add;
    const int32_t result =
        orbit_order(order, order_goal(order), reach, delay, orbit_bits, false, store, hooks);
    release_visit(store);
    return result;
}

} // namespace

int32_t sim_order_vtol_unload(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    KingdomsUnit* cargo = unit_of(order.subject, hooks);
    if (cargo == nullptr || (reason & cargo_drop) != 0 || !kept(*cargo))
        return seek_guard(unit, order, cargo, store, hooks);
    if (held_altitude(unit) == game.altitude_limit)
        return push_inside(unit, order, game, store, hooks);
    if (order.phase != 0 && unit_stage(unit) >= stage_limit)
        return try_step_out(unit, order, random_state, store, hooks);
    if (outside_span(unit, span_unload, hooks) != 0) {
        if ((order.script_flags & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(leave_draw)) == 0) {
            need(hooks.leave_squad, "leave_squad")(hooks.context, unit);
            need(hooks.clear_orders, "clear_orders")(hooks.context, unit, 0);
            return 2;
        }
        FlightDraft draft = named_draft(formation_name, hooks);
        draft.span = formation_span;
        return try_formation(unit, order, draft, store, hooks, 7);
    }
    if ((order.script_flags & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(unload_clear_draw)) == 0) {
        order.script_flags &= ~span_bit;
    }
    copy_goal(order, unit_pos(*cargo));
    if (order.phase == 0)
        return unload_phase_zero(unit, order, random_state, hooks);
    if (order.phase == 1) {
        need(hooks.weapon_notify, "weapon_notify")(hooks.context, unit, notify_code);
        return 1;
    }
    if (order.phase != 2)
        return 7;
    const int32_t engaged = engage_credit(unit, order, *cargo, reason, store, hooks);
    if (engaged >= 0)
        return engaged;
    const int32_t followed = follow_cargo_order(unit, order, *cargo, store, hooks);
    if (followed >= 0)
        return followed;
    return unload_orbit(unit, order, *cargo, reason, random_state, store, hooks);
}

int32_t sim_order_vtol_evade(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
        return 7;
    if ((reason & cancel_bit) != 0)
        return 5;
    if (held_altitude(unit) == game.altitude_limit)
        return push_inside(unit, order, game, store, hooks);
    if (order.phase != 0 && unit_stage(unit) >= stage_limit)
        return try_step_out(unit, order, random_state, store, hooks);
    if (outside_span(unit, span_evade, hooks) != 0) {
        if ((order.script_flags & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(evade_leave_draw)) == 0) {
            bool leave = true;
            if (order.next != 0) {
                const FlightOrder& next = order_of(order.next, hooks);
                if ((next.script_flags & hold_squad) != 0 && (next.script_flags & drop_squad) == 0)
                    leave = false;
            }
            if (leave)
                need(hooks.leave_squad, "leave_squad")(hooks.context, unit);
            return 8;
        }
        FlightDraft draft = named_draft(formation_name, hooks);
        draft.tag = evade_lateral(order);
        draft.span = evade_formation_span;
        return try_formation(unit, order, draft, store, hooks, 7);
    }
    if ((order.script_flags & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(evade_clear_draw)) == 0) {
        order.script_flags &= ~span_bit;
    }
    if (order.phase == 0) {
        if (!flying(unit, hooks))
            return 7;
        if (order.subject != 0) {
            KingdomsUnit* target = unit_of(order.subject, hooks);
            if (queue_chosen(unit, target, 0, 0, 0, 0, hooks) != 0) {
                order.flags = 0;
                return 0;
            }
            return 1;
        }
        if (goal_clear(order))
            copy_goal(order, unit_pos(unit));
        store_heading(order, random_state);
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        return 1;
    }
    if (order.phase != 1)
        return 7;
    need(hooks.weapon_notify, "weapon_notify")(hooks.context, unit, notify_code);
    KingdomsUnit* nearby = need(hooks.pick_nearby, "pick_nearby")(hooks.context, unit);
    if (nearby != nullptr && queue_chosen(unit, nearby, 0, 0, chosen_mark, 0, hooks) != 0)
        return 5;
    if ((reason & turn_bits) != 0)
        turn_heading(order, random_state, evade_turn);
    const uint32_t roll = draw(random_state, static_cast<uint32_t>(evade_wait_draw));
    const int32_t delay = static_cast<int32_t>(roll) + evade_wait_add;
    return orbit_order(
        order, order_goal(order), weapon_reach(unit, hooks), delay, hold_bits, false, store, hooks
    );
}

int32_t sim_order_vtol_seek_attack(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if ((reason & cancel_bit) != 0)
        return 5;
    if (held_altitude(unit) == game.altitude_limit)
        return push_inside(unit, order, game, store, hooks);
    if (unit_stage(unit) >= stage_limit)
        return try_step_out(unit, order, random_state, store, hooks);
    if (outside_span(unit, span_unload, hooks) != 0) {
        if ((order.script_flags & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(leave_draw)) == 0) {
            need(hooks.leave_squad, "leave_squad")(hooks.context, unit);
            need(hooks.clear_orders, "clear_orders")(hooks.context, unit, 0);
            return 2;
        }
        FlightDraft draft = named_draft(formation_name, hooks);
        draft.span = formation_span;
        return try_formation(unit, order, draft, store, hooks, 7);
    }
    if ((order.script_flags & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(unload_clear_draw)) == 0) {
        order.script_flags &= ~span_bit;
    }
    if (order.phase == 0) {
        if (!flying(unit, hooks))
            return 7;
        if (goal_clear(order))
            copy_goal(order, unit_pos(unit));
        store_heading(order, random_state);
        return 1;
    }
    if (order.phase != 1)
        return 7;
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    const int32_t radius = static_cast<int32_t>(def.sight_distance) << 16;
    store.visit_count = 0;
    need(hooks.visit_ground, "visit_ground")(hooks.context, unit_pos(unit), radius, unit, store);
    if (store.visit_count == 0)
        return seek_orbit(unit, order, reason, random_state, store, hooks);
    if (store.visited == nullptr || store.visited[0] == nullptr)
        missing("seek ground units");
    KingdomsUnit* found = store.visited[0];
    attach_goal(order, nullptr, hooks);
    const uint8_t chosen =
        need(hooks.choose_script, "choose_script")(hooks.context, seek_command, unit, found, 0, 0);
    if (chosen == 0) {
        release_visit(store);
        return 8;
    }
    FlightDraft draft{};
    draft.script_id = chosen;
    draft.subject = unit_ref(*found, hooks);
    FlightOrder& created = take_order(store);
    construct_order(created, draft, hooks);
    if (created.script_id == 0) {
        destroy_order(created, hooks);
        release_visit(store);
        return 8;
    }
    queue_at_head(unit, created, hooks);
    order.flags = 0;
    release_visit(store);
    return 3;
}

} // namespace oa::kingdoms::sim::orders

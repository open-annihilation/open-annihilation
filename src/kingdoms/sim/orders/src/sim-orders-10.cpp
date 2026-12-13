// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/order_scheduler.hpp"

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

FlightPos order_goal(const KingdomsOrder& order) noexcept {
    return FlightPos{order.pos_x, order.pos_y, order.pos_z};
}

void copy_goal(KingdomsOrder& order, const FlightPos& pos) noexcept {
    order.pos_x = pos.x;
    order.pos_y = pos.y;
    order.pos_z = pos.z;
}

bool goal_clear(const KingdomsOrder& order) noexcept {
    return order.pos_x == 0 && order.pos_y == 0 && order.pos_z == 0;
}

uint32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return oa::base::game_math::random_bounded(state, bound);
}

int32_t difference(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

FlightPos orbit_at(const FlightPos& origin, uint16_t heading, int32_t reach) noexcept {
    const int32_t east = oa::base::game_math::sine_scaled(heading, reach);
    const int32_t north = oa::base::game_math::cosine_scaled(heading, reach);
    return FlightPos{difference(origin.x, east), origin.y, difference(origin.z, north)};
}

uint16_t heading_back(const FlightPos& from, const FlightPos& to) noexcept {
    return oa::base::game_math::direction(difference(from.x, to.x), difference(from.z, to.z));
}

KingdomsOrder& take_order(FlightStore& store) {
    if (store.order_count >= store.order_capacity || store.orders == nullptr)
        missing("flight order store");
    KingdomsOrder* order = store.orders[store.order_count++];
    if (order == nullptr)
        missing("flight order store");
    return *order;
}

FlightGoal& take_goal(FlightStore& store) {
    if (store.goal_count >= store.goal_capacity || store.goals == nullptr)
        missing("flight goal store");
    FlightGoal* goal = store.goals[store.goal_count++];
    if (goal == nullptr)
        missing("flight goal store");
    return *goal;
}

uint8_t script_of(const char* name, const FlightHooks& hooks) {
    return need(hooks.script_id_of, "script_id_of")(hooks.context, name);
}

template <typename T>
T& required(T* value, const char* name) {
    if (value == nullptr)
        missing(name);
    return *value;
}

OrderQueueEnv& queue_of(FlightStore& store) {
    return required(store.queue, "order queue");
}

/// Supplies the two packed fields to the shared scheduler. Neither field
/// can bind to a naturally aligned word reference.
struct FlightTimer {
    using Order = KingdomsOrder;
    const KingdomsGame& game;

    struct Wait {
        Order& order;

        void operator|=(uint32_t bit) const { order.pieces |= bit; }
    };

    struct Wake {
        Order& order;

        void operator=(uint32_t tick) const { order.wake_tick = tick; }
    };

    Wait wait(Order& order) const { return {order}; }

    Wake wake(Order& order) const { return {order}; }

    uint32_t tick() const { return game.sim_tick; }

    oa::sim::order_scheduler::Parameters parameters() const { return {.timer_bit = k_gate_sleep}; }
};

/// Sleeps the active order on the match clock.
void sleep_flight(KingdomsOrder& order, uint32_t ticks, const KingdomsGame& game) noexcept {
    FlightTimer timer{game};
    oa::sim::order_scheduler::arm_timer(timer, order, ticks);
}

void attach_goal(KingdomsOrder& order, FlightGoal* goal, const FlightHooks& hooks) {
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

KingdomsOrder& order_of(uint32_t ref, const FlightHooks& hooks) {
    if (ref == 0)
        missing("order");
    KingdomsOrder* order = need(hooks.order_from_ref, "order_from_ref")(hooks.context, ref);
    if (order == nullptr)
        missing("order");
    return *order;
}

int32_t outside_span(KingdomsUnit& unit, int32_t mode, const FlightHooks& hooks) {
    return need(hooks.within_span, "within_span")(hooks.context, unit, span_one, mode);
}

void withdraw(KingdomsUnit& unit, FlightStore& store, const FlightHooks& hooks) {
    sim_withdraw_listed_unit(
        &unit,
        &definition_of(unit, hooks),
        unit.seat == 0 ? nullptr : &player_of(unit.seat, hooks),
        store.squads,
        required(store.withdrawal, "squad withdrawal")
    );
}

FlightGoal* prepare_goal(
    KingdomsOrder& order, const FlightPos& pos, FlightStore& store, const FlightHooks& hooks
) {
    FlightGoal& goal = take_goal(store);
    need(hooks.construct_goal, "construct_goal")(hooks.context, goal, pos, order);
    need(hooks.mark_goal, "mark_goal")(hooks.context, goal, static_cast<uint16_t>(goal_hold));
    return &goal;
}

void plant_goal(
    KingdomsOrder& order, const FlightPos& pos, FlightStore& store, const FlightHooks& hooks
) {
    attach_goal(order, prepare_goal(order, pos, store, hooks), hooks);
}

void turn_heading(KingdomsOrder& order, uint32_t& state, int32_t bias) noexcept {
    const uint32_t roll = draw(state, static_cast<uint32_t>(turn_draw));
    order.count = wrap_add(order.count, bias - static_cast<int32_t>(roll));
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
    KingdomsOrder& order,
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
    order.pieces |= hold_bits;
    attach_goal(order, goal, hooks);
    return 2;
}

bool queue_script(KingdomsUnit& unit, KingdomsOrder& created, FlightStore& store, bool front) {
    OrderQueueEnv& env = queue_of(store);
    if (created.kind == 0) {
        order_destroy(created, env);
        OrderStore& slots = required(env.orders, "flight order store");
        slots.in_use[&created - slots.orders] = 0;
        return false;
    }
    if (front)
        order_queue_front_or_drop(unit, &created, env);
    else
        order_queue_at_head(unit, &created, env);
    return true;
}

int32_t try_step_out(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    KingdomsOrder& created = take_order(store);
    const int32_t roll = static_cast<int32_t>(draw(state, static_cast<uint32_t>(step_draw)));
    const int32_t sum = roll + static_cast<int32_t>(unit.footprint_x);
    const int32_t heading = static_cast<int32_t>(static_cast<uint32_t>(sum) << step_shift);
    const uint8_t kind = script_of(step_out_name, hooks);
    OrderQueueEnv& env = queue_of(store);
    order_construct(created, kind, nullptr, nullptr, heading, 0, 0, 0, 0, 0, 0, 0, 0, env);
    if (!queue_script(unit, created, store, false))
        return 8;
    sleep_flight(order, step_wait, required(env.game, "game"));
    return 0;
}

int32_t try_formation(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t lateral,
    int32_t limit,
    FlightStore& store,
    const FlightHooks& hooks
) {
    order.marks |= span_bit;
    KingdomsOrder& created = take_order(store);
    const uint8_t kind = script_of(formation_name, hooks);
    order_construct(
        created, kind, nullptr, nullptr, 0, lateral, limit, 0, 0, 0, 0, 0, 0, queue_of(store)
    );
    return queue_script(unit, created, store, false) ? 0 : 7;
}

int32_t evade_lateral(const KingdomsOrder& order) noexcept {
    if (order.extra < lateral_limit)
        return 0;
    if (order.limit == 0)
        return -1;
    return 1;
}

bool flying(const KingdomsUnit& unit, const FlightHooks& hooks) {
    if (unit.motion == 0)
        return false;
    return can_fly(definition_of(unit, hooks));
}

void store_heading(KingdomsOrder& order, uint32_t& state) noexcept {
    const uint32_t roll = draw(state, static_cast<uint32_t>(heading_draw));
    order.count = static_cast<int32_t>(roll);
    order.extra = static_cast<int32_t>(roll & wake_bit);
}

void plant_orbit(
    KingdomsOrder& order,
    const FlightPos& origin,
    int32_t reach,
    FlightStore& store,
    const FlightHooks& hooks
) {
    const uint16_t heading = static_cast<uint16_t>(order.count);
    plant_goal(order, orbit_at(origin, heading, reach), store, hooks);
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
    KingdomsOrder& order,
    uint8_t kind,
    KingdomsUnit* subject,
    const int32_t* goal,
    FlightStore& store,
    int32_t absent
) {
    KingdomsOrder& created = take_order(store);
    order_construct(created, kind, subject, goal, 0, 0, 0, 0, 0, 0, 0, 0, 0, queue_of(store));
    if (!queue_script(unit, created, store, false))
        return absent;
    order.pieces = 0;
    return 3;
}

uint8_t
choose_follow(KingdomsUnit& unit, KingdomsUnit& target, uint32_t command, FlightStore& store) {
    OrderQueueEnv& env = queue_of(store);
    return sim_choose_order_script(
        required(env.choice_hooks, "order choice"),
        required(env.game, "game"),
        required(env.choice_view, "order view"),
        env.assist_mode,
        command,
        unit,
        &target,
        nullptr,
        0
    );
}

bool may_lift(
    KingdomsUnit& unit, KingdomsUnit* target, const FlightStore& store, const FlightHooks& hooks
) {
    return carrier_may_lift(
               unit,
               definition_of(unit, hooks),
               player_of(unit.seat, hooks),
               target,
               target == nullptr ? nullptr : &definition_of(*target, hooks),
               target == nullptr ? nullptr : &player_of(target->seat, hooks),
               store.sea_level
           ) != 0;
}

bool may_build(
    KingdomsUnit& unit, KingdomsUnit* target, const FlightStore& store, const FlightHooks& hooks
) {
    return unfinished_build_target(
               unit,
               definition_of(unit, hooks),
               player_of(unit.seat, hooks),
               target,
               target == nullptr ? nullptr : &player_of(target->seat, hooks),
               store.build_ids
           ) != 0;
}

bool allied(const KingdomsUnit& unit, const KingdomsUnit& other, const FlightHooks& hooks) {
    const KingdomsPlayer& owner = player_of(unit.seat, hooks);
    if (owner.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("alliance");
    return player_of(other.seat, hooks).allied[owner.index] != 0;
}

int32_t engage_credit(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsUnit& cargo,
    uint32_t reason,
    FlightStore& store,
    const FlightHooks& hooks
) {
    KingdomsUnit* credit = unit_of(cargo.credit_unit, hooks);
    const KingdomsUnitDef& def = definition_of(unit, hooks);
    bool special = credit != nullptr && kept(*credit);
    if (special) {
        if (allied(unit, *credit, hooks))
            special = false;
        else if ((reason & engage_bit) == 0)
            special = false;
        else if (category_set(def.no_target, credit->type_index, hooks))
            special = false;
    }
    if (special) {
        if (sim_queue_chosen_order(unit, *credit, chosen_mark, nullptr, 0, 0, queue_of(store)) !=
            0) {
            order.pieces = 0;
            return 3;
        }
        walk_weapons(unit, *credit, def, hooks);
    }
    if (!may_lift(unit, &cargo, store, hooks) && !may_build(unit, &cargo, store, hooks))
        return -1;
    const uint8_t chosen = choose_follow(unit, cargo, follow_command, store);
    if (chosen == 0)
        return -1;
    attach_goal(order, nullptr, hooks);
    return follow_built(unit, order, chosen, &cargo, nullptr, store, 8);
}

const KingdomsOrder* cargo_order(const KingdomsUnit& cargo, const FlightHooks& hooks) {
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
    KingdomsOrder& order,
    const KingdomsUnit& cargo,
    FlightStore& store,
    const FlightHooks& hooks
) {
    const KingdomsOrder* followed = cargo_order(cargo, hooks);
    if (followed == nullptr || followed->kind == 0)
        return -1;
    if ((followed->marks & follow_ready) == 0)
        return -1;
    if (followed->target == unit_ref(unit, hooks))
        return -1;
    uint8_t script = followed->kind;
    if (script == script_of(repair_name, hooks))
        script = script_of(vtol_repair_name, hooks);
    KingdomsUnit* subject = unit_of(followed->target, hooks);
    if (builder_script(script, hooks)) {
        if (!may_build(unit, subject, store, hooks))
            return -1;
        attach_goal(order, nullptr, hooks);
        script = script_of(vtol_help_name, hooks);
        if (script == 0)
            return -1;
    } else {
        if (script != script_of(vtol_repair_name, hooks))
            return -1;
        if (!may_lift(unit, subject, store, hooks))
            return -1;
        attach_goal(order, nullptr, hooks);
    }
    const int32_t goal[] = {followed->pos_x, followed->pos_y, followed->pos_z};
    return follow_built(unit, order, script, subject, goal, store, -1);
}

int32_t unload_orbit(
    KingdomsUnit& unit,
    KingdomsOrder& order,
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
    plant_orbit(order, unit_pos(cargo), reach, store, hooks);
    order.pieces |= orbit_bits;
    sleep_flight(order, unload_wait, required(queue_of(store).game, "game"));
    return 2;
}

int32_t unload_phase_zero(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t& state, const FlightHooks& hooks
) {
    if (!flying(unit, hooks))
        return 7;
    need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
    store_heading(order, state);
    return 1;
}

int32_t seek_guard(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsUnit* cargo,
    FlightStore& store,
    const FlightHooks& hooks
) {
    if (order.next != 0)
        return 5;
    KingdomsOrder& created = take_order(store);
    const uint8_t kind = script_of(seek_guard_name, hooks);
    const int32_t goal[] = {order.pos_x, order.pos_y, order.pos_z};
    KingdomsUnit* target = cargo != nullptr && kept(*cargo) ? cargo : nullptr;
    order_construct(created, kind, target, goal, 0, 0, 0, 0, 0, 0, 0, 0, 0, queue_of(store));
    queue_script(unit, created, store, true);
    return 5;
}

void release_visit(FlightStore& store) noexcept {
    store.visit_count = 0;
}

int32_t seek_orbit(
    KingdomsUnit& unit,
    KingdomsOrder& order,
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
    plant_orbit(order, order_goal(order), reach, store, hooks);
    const uint32_t delay = draw(state, seek_wait_draw) + seek_wait_add;
    sleep_flight(order, delay, required(queue_of(store).game, "game"));
    order.pieces |= orbit_bits;
    release_visit(store);
    return 2;
}

} // namespace

int32_t GroundSearch::sight_distance() const {
    return definition_of(searcher, hooks).sight_distance;
}

void sim_push_ground_unit(GroundSearch& search, KingdomsUnit& candidate) {
    if (!kept(candidate) || !allied(search.searcher, candidate, search.hooks))
        return;
    if (can_fly(definition_of(candidate, search.hooks)) || &candidate == &search.searcher)
        return;
    FlightStore& store = search.store;
    if (store.visit_count >= store.visit_capacity || store.visited == nullptr)
        missing("seek ground units");
    store.visited[store.visit_count++] = &candidate;
}

int32_t sim_order_vtol_unload(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
) {
    KingdomsUnit* cargo = unit_of(order.target, hooks);
    if (cargo == nullptr || (reason & cargo_drop) != 0 || !kept(*cargo))
        return seek_guard(unit, order, cargo, store, hooks);
    if (held_altitude(unit) == game.altitude_limit)
        return push_inside(unit, order, game, store, hooks);
    if (order.state != 0 && unit_stage(unit) >= stage_limit)
        return try_step_out(unit, order, random_state, store, hooks);
    if (outside_span(unit, span_unload, hooks) != 0) {
        if ((order.marks & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(leave_draw)) == 0) {
            withdraw(unit, store, hooks);
            sim_drop_order_pieces(unit, 0, required(store.pieces, "order pieces"));
            return 2;
        }
        return try_formation(unit, order, 0, formation_span, store, hooks);
    }
    if ((order.marks & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(unload_clear_draw)) == 0) {
        order.marks &= ~span_bit;
    }
    copy_goal(order, unit_pos(*cargo));
    if (order.state == 0)
        return unload_phase_zero(unit, order, random_state, hooks);
    if (order.state == 1) {
        need(hooks.weapon_notify, "weapon_notify")(hooks.context, unit, notify_code);
        return 1;
    }
    if (order.state != 2)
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
    KingdomsOrder& order,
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
    if (order.state != 0 && unit_stage(unit) >= stage_limit)
        return try_step_out(unit, order, random_state, store, hooks);
    if (outside_span(unit, span_evade, hooks) != 0) {
        if ((order.marks & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(evade_leave_draw)) == 0) {
            bool leave = true;
            if (order.next != 0) {
                const KingdomsOrder& next = order_of(order.next, hooks);
                if ((next.marks & hold_squad) != 0 && (next.marks & drop_squad) == 0)
                    leave = false;
            }
            if (leave)
                withdraw(unit, store, hooks);
            return 8;
        }
        return try_formation(unit, order, evade_lateral(order), evade_formation_span, store, hooks);
    }
    if ((order.marks & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(evade_clear_draw)) == 0) {
        order.marks &= ~span_bit;
    }
    if (order.state == 0) {
        if (!flying(unit, hooks))
            return 7;
        if (order.target != 0) {
            KingdomsUnit* target = unit_of(order.target, hooks);
            if (sim_queue_chosen_order(unit, *target, 0, nullptr, 0, 0, queue_of(store)) != 0) {
                order.pieces = 0;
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
    if (order.state != 1)
        return 7;
    need(hooks.weapon_notify, "weapon_notify")(hooks.context, unit, notify_code);
    KingdomsUnit* nearby = unit_of(order_pick_nearby_builder(unit, queue_of(store)), hooks);
    if (nearby != nullptr &&
        sim_queue_chosen_order(unit, *nearby, 0, nullptr, chosen_mark, 0, queue_of(store)) != 0)
        return 5;
    if ((reason & turn_bits) != 0)
        turn_heading(order, random_state, evade_turn);
    plant_orbit(order, order_goal(order), weapon_reach(unit, hooks), store, hooks);
    const uint32_t delay = draw(random_state, evade_wait_draw) + evade_wait_add;
    sleep_flight(order, delay, game);
    order.pieces |= hold_bits;
    return 2;
}

int32_t sim_order_vtol_seek_attack(
    KingdomsUnit& unit,
    KingdomsOrder& order,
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
        if ((order.marks & span_bit) != 0 &&
            draw(random_state, static_cast<uint32_t>(leave_draw)) == 0) {
            withdraw(unit, store, hooks);
            sim_drop_order_pieces(unit, 0, required(store.pieces, "order pieces"));
            return 2;
        }
        return try_formation(unit, order, 0, formation_span, store, hooks);
    }
    if ((order.marks & span_bit) != 0 &&
        draw(random_state, static_cast<uint32_t>(unload_clear_draw)) == 0) {
        order.marks &= ~span_bit;
    }
    if (order.state == 0) {
        if (!flying(unit, hooks))
            return 7;
        if (goal_clear(order))
            copy_goal(order, unit_pos(unit));
        store_heading(order, random_state);
        return 1;
    }
    if (order.state != 1)
        return 7;
    GroundSearch search{unit, store, hooks};
    const int32_t radius = search.sight_distance() << 16;
    store.visit_count = 0;
    need(hooks.visit_ground, "visit_ground")(
        hooks.context, unit_pos(unit), radius, sim_push_ground_unit, search
    );
    if (store.visit_count == 0)
        return seek_orbit(unit, order, reason, random_state, store, hooks);
    KingdomsUnit& found = *store.visited[0];
    attach_goal(order, nullptr, hooks);
    const uint8_t chosen = choose_follow(unit, found, seek_command, store);
    const int32_t result =
        chosen == 0 ? 8 : follow_built(unit, order, chosen, &found, nullptr, store, 8);
    release_visit(store);
    return result;
}

} // namespace oa::kingdoms::sim::orders

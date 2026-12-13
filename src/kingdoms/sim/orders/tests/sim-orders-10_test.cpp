// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::FlightDraft;
using oa::kingdoms::sim::orders::FlightGoal;
using oa::kingdoms::sim::orders::FlightHooks;
using oa::kingdoms::sim::orders::FlightOrder;
using oa::kingdoms::sim::orders::FlightPos;
using oa::kingdoms::sim::orders::FlightStore;
using oa::kingdoms::sim::orders::sim_order_vtol_evade;
using oa::kingdoms::sim::orders::sim_order_vtol_seek_attack;
using oa::kingdoms::sim::orders::sim_order_vtol_unload;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr uint32_t k_fire = 0x000c0000u;
constexpr uint32_t k_select = 0xc0000000u;
constexpr uint32_t k_dropped = 0x1000u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_weapons = 0x10000u;
constexpr uint32_t k_attached = 4u;
constexpr uint32_t k_command = 0x20000u;
constexpr uint32_t k_span_bit = 0x08000000u;

struct World {
    FlightHooks hooks{};
    KingdomsUnitDef def{};
    KingdomsWeapon weapons[3]{};
    KingdomsPlayer players[2]{};
    KingdomsUnit units[8]{};
    FlightOrder orders[8]{};
    FlightGoal goals[4]{};
    FlightOrder* order_slots[8]{};
    FlightGoal* goal_slots[4]{};
    KingdomsUnit* visit_slots[4]{};
    FlightOrder followed{};
    FlightOrder next_order{};
    const char* asked[12]{};
    int asked_n = 0;
    int32_t lift = 0;
    int32_t lift_answers[4]{};
    int lift_n = 0;
    int lift_i = 0;
    KingdomsUnit* lift_subject = nullptr;
    int lift_calls = 0;
    int32_t build = 0;
    int build_calls = 0;
    KingdomsUnit* build_subject = nullptr;
    int32_t within = 0;
    int32_t within_one = -1;
    int32_t within_mode = -1;
    int32_t queue_result = 0;
    int32_t queue_a = -1;
    int32_t queue_b = -1;
    int32_t queue_c = -1;
    int32_t queue_d = -1;
    uint8_t choose = 0;
    int32_t choose_command = -1;
    KingdomsUnit* choose_other = nullptr;
    bool zero_script = false;
    uint8_t step_id = 11;
    uint8_t formation_id = 12;
    uint8_t guard_id = 13;
    uint8_t repair_id = 14;
    uint8_t vtol_repair_id = 15;
    uint8_t building_id = 16;
    uint8_t help_id = 17;
    uint8_t mobile_id = 18;
    uint8_t vtol_help_id = 19;
    uint8_t vtol_mobile_id = 20;
    uint8_t last_script = 0;
    uint32_t last_subject = 0;
    int32_t last_heading = 0;
    int32_t last_tag = 0;
    int32_t last_span = 0;
    bool saw_goal = false;
    FlightPos draft_goal{};
    int constructs = 0;
    int queue_head = 0;
    int queue_front = 0;
    int destroy_n = 0;
    int32_t wait_delay = -1;
    uint32_t flags_at_wait = 0;
    uint32_t flags_at_attach = 0;
    int attach_n = 0;
    bool attach_null = false;
    int mark_n = 0;
    uint16_t mark_hold = 0;
    bool mark_null = false;
    int goal_builds = 0;
    FlightPos built_pos{};
    int begin_n = 0;
    int32_t heading_at_begin = 0;
    int32_t begin_third = -1;
    int32_t begin_fourth = -1;
    int leave_n = 0;
    int32_t clear_which = -1;
    int notify_code = -1;
    uint32_t selected = 0;
    KingdomsUnit* targets[3]{};
    int target_n = 0;
    uint32_t target_slots[4]{};
    int32_t damages[3]{};
    int damage_n = 0;
    int store_n = 0;
    uint32_t store_slots[4]{};
    int category_n = 0;
    int32_t category = 0;
    uint32_t category_table = 0;
    uint16_t category_key = 0;
    KingdomsUnit* picked = nullptr;
    bool plant_visit = false;
    FlightPos visit_pos{};
    int32_t visit_radius = 0;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

World& from(void* context) {
    return *static_cast<World*>(context);
}

uint8_t on_script(void* context, const char* name) {
    World& world = from(context);
    if (world.asked_n < 12)
        world.asked[world.asked_n++] = name;
    if (std::strcmp(name, "VTOL_StepOut") == 0)
        return world.step_id;
    if (std::strcmp(name, "VTOL_Move_Formation") == 0)
        return world.formation_id;
    if (std::strcmp(name, "VTOL_SEEKGUARD") == 0)
        return world.guard_id;
    if (std::strcmp(name, "RepairUnit") == 0)
        return world.repair_id;
    if (std::strcmp(name, "VTOL_RepairUnit") == 0)
        return world.vtol_repair_id;
    if (std::strcmp(name, "BuildingBuild") == 0)
        return world.building_id;
    if (std::strcmp(name, "HelpBuild") == 0)
        return world.help_id;
    if (std::strcmp(name, "MobileBuild") == 0)
        return world.mobile_id;
    if (std::strcmp(name, "VTOL_HelpBuild") == 0)
        return world.vtol_help_id;
    if (std::strcmp(name, "VTOL_MobileBuild") == 0)
        return world.vtol_mobile_id;
    return 0;
}

void on_construct(void* context, FlightOrder& order, const FlightDraft& draft) {
    World& world = from(context);
    world.constructs += 1;
    world.last_script = draft.script_id;
    world.last_subject = draft.subject;
    world.last_heading = draft.heading_seed;
    world.last_tag = draft.tag;
    world.last_span = draft.span;
    world.saw_goal = draft.goal != nullptr;
    if (draft.goal != nullptr)
        world.draft_goal = *draft.goal;
    order.script_id = world.zero_script ? 0 : draft.script_id;
    order.subject = draft.subject;
    order.heading_seed = draft.heading_seed;
    order.tag = draft.tag;
    order.span = draft.span;
    if (draft.goal == nullptr) {
        order.goal_x = 0;
        order.goal_y = 0;
        order.goal_z = 0;
    } else {
        order.goal_x = draft.goal->x;
        order.goal_y = draft.goal->y;
        order.goal_z = draft.goal->z;
    }
}

void on_destroy(void* context, FlightOrder&) {
    from(context).destroy_n += 1;
}

void on_head(void* context, KingdomsUnit&, FlightOrder&) {
    from(context).queue_head += 1;
}

void on_front(void* context, KingdomsUnit&, FlightOrder&) {
    from(context).queue_front += 1;
}

void on_wait(void* context, FlightOrder& order, int32_t delay) {
    World& world = from(context);
    world.wait_delay = delay;
    world.flags_at_wait = order.flags;
}

void on_goal(void* context, FlightGoal&, const FlightPos& pos, FlightOrder&) {
    World& world = from(context);
    world.goal_builds += 1;
    world.built_pos = pos;
}

void on_mark(void* context, FlightGoal* goal, uint16_t hold) {
    World& world = from(context);
    world.mark_n += 1;
    world.mark_hold = hold;
    world.mark_null = goal == nullptr;
}

void on_attach(void* context, FlightOrder& order, FlightGoal* goal) {
    World& world = from(context);
    world.attach_n += 1;
    world.flags_at_attach = order.flags;
    world.attach_null = goal == nullptr;
}

void on_clear(void* context, KingdomsUnit&, int32_t which) {
    from(context).clear_which = which;
}

void on_leave(void* context, KingdomsUnit&) {
    from(context).leave_n += 1;
}

void on_begin(void* context, KingdomsUnit&, FlightOrder& order, int32_t third, int32_t fourth) {
    World& world = from(context);
    world.begin_n += 1;
    world.heading_at_begin = order.heading_seed;
    world.begin_third = third;
    world.begin_fourth = fourth;
}

int32_t on_within(void* context, KingdomsUnit&, int32_t one, int32_t mode) {
    World& world = from(context);
    world.within_one = one;
    world.within_mode = mode;
    return world.within;
}

int32_t
on_queue(void* context, KingdomsUnit&, KingdomsUnit*, int32_t a, int32_t b, int32_t c, int32_t d) {
    World& world = from(context);
    world.queue_a = a;
    world.queue_b = b;
    world.queue_c = c;
    world.queue_d = d;
    return world.queue_result;
}

KingdomsUnit* on_pick(void* context, KingdomsUnit&) {
    return from(context).picked;
}

uint8_t
on_choose(void* context, int32_t command, KingdomsUnit&, KingdomsUnit* other, int32_t, int32_t) {
    World& world = from(context);
    world.choose_command = command;
    world.choose_other = other;
    return world.choose;
}

int32_t on_lift(void* context, KingdomsUnit&, KingdomsUnit* subject) {
    World& world = from(context);
    world.lift_calls += 1;
    world.lift_subject = subject;
    if (world.lift_i < world.lift_n)
        return world.lift_answers[world.lift_i++];
    return world.lift;
}

int32_t on_build(void* context, KingdomsUnit&, KingdomsUnit* subject) {
    World& world = from(context);
    world.build_calls += 1;
    world.build_subject = subject;
    return world.build;
}

void on_notify(void* context, KingdomsUnit&, int32_t code) {
    from(context).notify_code = code;
}

uint32_t on_selected(void* context, KingdomsUnit&) {
    return from(context).selected;
}

KingdomsUnit* on_target(void* context, KingdomsUnit&, uint32_t slot) {
    World& world = from(context);
    if (world.target_n < 4)
        world.target_slots[world.target_n++] = slot;
    if (slot >= 3)
        return nullptr;
    return world.targets[slot];
}

int32_t on_damage(void* context, KingdomsUnit&, KingdomsUnit&, uint32_t slot) {
    World& world = from(context);
    world.damage_n += 1;
    if (slot >= 3)
        return 0;
    return world.damages[slot];
}

void on_store(void* context, KingdomsUnit&, KingdomsUnit&, uint32_t slot) {
    World& world = from(context);
    if (world.store_n < 4)
        world.store_slots[world.store_n++] = slot;
}

void on_visit(
    void* context, const FlightPos& pos, int32_t radius, KingdomsUnit&, FlightStore& store
) {
    World& world = from(context);
    world.visit_pos = pos;
    world.visit_radius = radius;
    if (!world.plant_visit || store.visited == nullptr || store.visit_capacity == 0)
        return;
    store.visited[0] = &world.units[5];
    store.visit_count = 1;
}

KingdomsUnit* on_unit(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 0)
        return nullptr;
    for (KingdomsUnit& unit : world.units) {
        if (unit.slot_index == ref)
            return &unit;
    }
    return nullptr;
}

const KingdomsUnitDef* on_def(void* context, const KingdomsUnit&) {
    return &from(context).def;
}

KingdomsPlayer* on_player(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 1)
        return &world.players[0];
    if (ref == 2)
        return &world.players[1];
    return nullptr;
}

const KingdomsWeapon* on_weapon(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 0 || ref > 3)
        return nullptr;
    return &world.weapons[ref - 1];
}

FlightOrder* on_order(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 1)
        return &world.followed;
    if (ref == 2)
        return &world.next_order;
    return nullptr;
}

uint32_t on_ref(void* context, const KingdomsUnit& unit) {
    (void)context;
    return unit.slot_index;
}

int32_t on_category(void* context, uint32_t table, uint16_t key) {
    World& world = from(context);
    world.category_n += 1;
    world.category_table = table;
    world.category_key = key;
    if (table == 0)
        return 0;
    return world.category;
}

void bind(World& world) {
    FlightHooks& hooks = world.hooks;
    hooks.context = &world;
    hooks.script_id_of = on_script;
    hooks.construct_order = on_construct;
    hooks.destroy_order = on_destroy;
    hooks.queue_at_head = on_head;
    hooks.queue_front = on_front;
    hooks.wait_order = on_wait;
    hooks.construct_goal = on_goal;
    hooks.mark_goal = on_mark;
    hooks.attach_goal = on_attach;
    hooks.clear_orders = on_clear;
    hooks.leave_squad = on_leave;
    hooks.begin_flight = on_begin;
    hooks.within_span = on_within;
    hooks.queue_chosen = on_queue;
    hooks.pick_nearby = on_pick;
    hooks.choose_script = on_choose;
    hooks.can_lift = on_lift;
    hooks.can_build = on_build;
    hooks.weapon_notify = on_notify;
    hooks.selected_weapon = on_selected;
    hooks.weapon_target = on_target;
    hooks.weapon_damage = on_damage;
    hooks.store_target = on_store;
    hooks.visit_ground = on_visit;
    hooks.unit_from_ref = on_unit;
    hooks.definition_of = on_def;
    hooks.player_from_ref = on_player;
    hooks.weapon_from_ref = on_weapon;
    hooks.order_from_ref = on_order;
    hooks.unit_ref = on_ref;
    hooks.category_bit = on_category;
}

void wipe() {
    const FlightHooks hooks = active->hooks;
    *active = {};
    active->hooks = hooks;
    active->step_id = 11;
    active->formation_id = 12;
    active->guard_id = 13;
    active->repair_id = 14;
    active->vtol_repair_id = 15;
    active->building_id = 16;
    active->help_id = 17;
    active->mobile_id = 18;
    active->vtol_help_id = 19;
    active->vtol_mobile_id = 20;
    active->def.trait_flags = k_fly;
    active->def.sight_distance = 2;
    active->players[0].index = 1;
    active->players[1].index = 2;
    active->wait_delay = -1;
    active->clear_which = -1;
    active->notify_code = -1;
    active->within_one = -1;
    active->within_mode = -1;
    for (int slot = 0; slot < 3; ++slot)
        active->weapons[slot].range = 1;
}

FlightStore open_store() {
    FlightStore store{};
    store.orders = active->order_slots;
    store.order_capacity = 8;
    store.goals = active->goal_slots;
    store.goal_capacity = 4;
    store.visited = active->visit_slots;
    store.visit_capacity = 4;
    for (int slot = 0; slot < 8; ++slot)
        active->order_slots[slot] = &active->orders[slot];
    for (int slot = 0; slot < 4; ++slot)
        active->goal_slots[slot] = &active->goals[slot];
    return store;
}

void set_altitude(KingdomsUnit& unit, int32_t value) {
    static_assert(sizeof unit.block_after_sight == sizeof value);
    std::memcpy(unit.block_after_sight, &value, sizeof value);
}

void set_stage(KingdomsUnit& unit, int8_t value) {
    unit.stage = value;
}

KingdomsUnit& craft() {
    return active->units[0];
}

void ready_craft() {
    KingdomsUnit& unit = craft();
    unit = {};
    unit.flags = k_alive;
    unit.motion = 1;
    unit.slot_index = 1;
    unit.seat = 1;
    unit.footprint_x = 2;
    unit.pos_x = 1000;
    unit.pos_y = 20;
    unit.pos_z = 2000;
    set_stage(unit, 0);
}

KingdomsUnit& cargo_unit() {
    return active->units[1];
}

void ready_cargo() {
    KingdomsUnit& unit = cargo_unit();
    unit = {};
    unit.flags = k_alive;
    unit.slot_index = 2;
    unit.seat = 2;
    unit.pos_x = 10;
    unit.pos_y = 11;
    unit.pos_z = 12;
}

FlightOrder cargo_order() {
    FlightOrder order{};
    order.subject = 2;
    order.script_id = 9;
    return order;
}

FlightPos orbit_from(FlightPos origin, int32_t heading_seed, int32_t reach) {
    const auto heading = static_cast<uint16_t>(heading_seed);
    const uint32_t x = static_cast<uint32_t>(origin.x) +
                       static_cast<uint32_t>(-oa::base::game_math::sine_scaled(heading, reach));
    const uint32_t z = static_cast<uint32_t>(origin.z) +
                       static_cast<uint32_t>(-oa::base::game_math::cosine_scaled(heading, reach));
    return FlightPos{static_cast<int32_t>(x), origin.y, static_cast<int32_t>(z)};
}

FlightPos shifted(FlightPos origin, FlightPos clamped, int32_t reach) {
    const uint16_t heading =
        oa::base::game_math::direction(origin.x - clamped.x, origin.z - clamped.z);
    return orbit_from(origin, static_cast<int32_t>(heading), reach);
}

int32_t map_far(int32_t screen_div) {
    return static_cast<int32_t>((static_cast<uint32_t>(screen_div) + 0xff40u) << 16);
}

bool named(int index, const char* name) {
    return index < active->asked_n && std::strcmp(active->asked[index], name) == 0;
}

void check_guard() {
    wipe();
    ready_craft();
    ready_cargo();
    FlightOrder order = cargo_order();
    order.next = 2;
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->constructs == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    store = open_store();
    state = 1;
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->queue_front == 1);
    OA_CHECK(active->queue_head == 0);
    OA_CHECK(active->last_script == 13);
    OA_CHECK(active->last_subject == 2);
    OA_CHECK(active->saw_goal);
    OA_CHECK(active->draft_goal.x == 0 && active->draft_goal.y == 0 && active->draft_goal.z == 0);

    wipe();
    ready_craft();
    order = {};
    store = open_store();
    state = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->last_subject == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().flags = k_alive | k_dropped;
    order = cargo_order();
    store = open_store();
    state = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->last_subject == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    active->guard_id = 0;
    store = open_store();
    state = 1;
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->queue_front == 0);
}

void check_ceiling() {
    wipe();
    ready_craft();
    ready_cargo();
    craft().flags = k_alive | 1u;
    craft().pos_x = 0;
    craft().pos_y = 40;
    craft().pos_z = 0x10000000;
    set_altitude(craft(), 50);
    game->altitude_limit = 50;
    game->screen_div_x = 1;
    game->screen_div_y = 2;
    FlightOrder order = cargo_order();
    order.flags = 1;
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    const int32_t far_x = map_far(1);
    const int32_t far_z = map_far(2);
    const FlightPos origin{0, 40, 0x10000000};
    const FlightPos clamped{0x00c00000, 40, far_z};
    const FlightPos expect = shifted(origin, clamped, 0x03200000);
    OA_CHECK(craft().pos_x == 0);
    OA_CHECK(far_x == map_far(1));
    OA_CHECK(active->built_pos.x == expect.x);
    OA_CHECK(active->built_pos.y == 40);
    OA_CHECK(active->built_pos.z == expect.z);
    OA_CHECK(clamped.x == 0x00c00000);
    OA_CHECK(active->mark_hold == 0x80);
    OA_CHECK(active->flags_at_attach == 0x701u);
    OA_CHECK(order.flags == 0x701u);
    OA_CHECK(active->goal_builds == 1);
    OA_CHECK(store.goal_count == 1);

    wipe();
    ready_craft();
    ready_cargo();
    set_altitude(craft(), 50);
    order = cargo_order();
    order.flags = 1;
    store = open_store();
    active->goal_slots[0] = nullptr;
    state = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->goal_builds == 0);
    OA_CHECK(active->mark_n == 1);
    OA_CHECK(active->mark_null);
    OA_CHECK(active->attach_null);
    OA_CHECK(active->mark_hold == 0x80);
    OA_CHECK(order.flags == 0x701u);
}

void check_step_and_span() {
    wipe();
    ready_craft();
    ready_cargo();
    FlightOrder order = cargo_order();
    order.phase = 1;
    set_stage(craft(), 5);
    uint32_t state = 15;
    FlightStore store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_script == 11);
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(active->last_subject == 0);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(craft().footprint_x == 2);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    set_stage(craft(), 5);
    craft().footprint_x = 3;
    state = 1;
    store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_heading == 160);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    set_stage(craft(), 4);
    state = 15;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->constructs == 0);
    OA_CHECK(active->notify_code == 3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 0;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    active->within = 0;
    order.heading_seed = 99;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->constructs == 0);
    OA_CHECK(active->begin_n == 1);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    set_stage(craft(), -1);
    state = 15;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_script == 12);
    OA_CHECK(active->last_span == -3);
    OA_CHECK(active->within_one == 1);
    OA_CHECK(active->within_mode == 4);
    OA_CHECK((order.script_flags & k_span_bit) != 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    order.script_flags = 0x08000000u;
    state = 4;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == 0);
    OA_CHECK(active->constructs == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    order.script_flags = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->leave_n == 0);
    OA_CHECK(active->last_span == -3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    active->formation_id = 0;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
    OA_CHECK(active->destroy_n == 1);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    active->step_id = 0;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->wait_delay == -1);
}

void check_phases() {
    wipe();
    ready_craft();
    ready_cargo();
    FlightOrder order = cargo_order();
    order.heading_seed = 99;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->heading_at_begin == 99);
    OA_CHECK(active->begin_third == 0 && active->begin_fourth == 0);
    OA_CHECK(order.heading_seed == 16807);
    OA_CHECK(order.tag == 1);
    OA_CHECK(order.goal_x == 10 && order.goal_y == 11 && order.goal_z == 12);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    state = 2;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.heading_seed == 33614);
    OA_CHECK(order.tag == 0);

    wipe();
    ready_craft();
    ready_cargo();
    craft().motion = 0;
    order = cargo_order();
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    ready_cargo();
    active->def.trait_flags = 0;
    order = cargo_order();
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    order.script_flags = 0x08000000u;
    state = 10;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.script_flags == 0);
    OA_CHECK(active->notify_code == 3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    order.script_flags = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.script_flags == 0x08000000u);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 9;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
}

void arm_three() {
    craft().flags |= k_fire;
    for (int slot = 0; slot < 3; ++slot) {
        craft().weapons[slot].weapon = static_cast<uint32_t>(slot + 1);
        craft().weapons[slot].flags = static_cast<uint16_t>(k_attached);
        active->weapons[slot].range = 1;
        active->weapons[slot].flags = 0;
    }
}

void check_weapons() {
    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->units[2].type_index = 6;
    FlightOrder order = cargo_order();
    order.phase = 2;
    order.flags = 0x11;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 3);
    OA_CHECK(order.flags == 0);
    OA_CHECK(active->queue_a == 1 && active->queue_b == 0);
    OA_CHECK(active->queue_c == 0 && active->queue_d == 0);
    OA_CHECK(active->lift_calls == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->players[1].allied[1] = 1;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->units[2].type_index = 6;
    active->def.no_target = 44;
    active->category = 1;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->category_table == 44);
    OA_CHECK(active->category_key == 6);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 3);
    OA_CHECK(active->target_slots[0] == 0 && active->target_slots[1] == 1);
    OA_CHECK(active->target_slots[2] == 2);
    OA_CHECK(active->store_n == 3);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].flags = 0;
    active->weapons[1].flags = k_command;
    active->units[4] = {};
    active->units[4].flags = k_alive;
    active->units[4].slot_index = 5;
    active->units[4].type_index = 8;
    active->targets[2] = &active->units[4];
    active->damages[2] = 3;
    active->def.bad_target_special = 70;
    active->category = 0;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 1);
    OA_CHECK(active->target_slots[0] == 2);
    OA_CHECK(active->store_n == 0);
    OA_CHECK(active->category_table == 70);
    OA_CHECK(active->category_key == 8);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].weapon = 0;
    craft().weapons[1].weapon = 0;
    active->units[4] = {};
    active->units[4].flags = k_alive;
    active->units[4].type_index = 8;
    active->targets[2] = &active->units[4];
    active->damages[2] = 3;
    active->category = 1;
    active->def.bad_target_special = 70;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->store_n == 1);
    OA_CHECK(active->store_slots[0] == 2);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].weapon = 0;
    craft().weapons[1].weapon = 0;
    active->units[4] = {};
    active->units[4].flags = k_alive | k_dropped;
    active->targets[2] = &active->units[4];
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->damage_n == 0);
    OA_CHECK(active->store_n == 1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    active->def.trait_flags = k_fly | k_weapons;
    craft().flags |= 1u << 30;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 1);
    OA_CHECK(active->target_slots[0] == 1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    active->def.trait_flags = k_fly | k_weapons;
    craft().flags |= k_select;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 3);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 0);
}

void check_follow() {
    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->followed.script_id = 14;
    active->followed.script_flags = 0x00080000u;
    active->followed.subject = 1;
    active->followed.goal_x = 70;
    FlightOrder order = cargo_order();
    order.phase = 2;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->asked_n == 0);
    OA_CHECK(active->wait_delay == 15);
    OA_CHECK(order.flags == 0x718u);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->followed.script_id = 14;
    active->followed.script_flags = 0x00080000u;
    active->followed.subject = 0;
    active->followed.goal_x = 70;
    active->followed.goal_y = 71;
    active->followed.goal_z = 72;
    active->lift = 0;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(active->lift_subject == nullptr);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->units[3].flags = k_alive;
    active->followed.script_id = 14;
    active->followed.script_flags = 0x00080000u;
    active->followed.subject = 4;
    active->followed.goal_x = 70;
    active->followed.goal_y = 71;
    active->followed.goal_z = 72;
    active->lift = 1;
    order = cargo_order();
    order.phase = 2;
    order.flags = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(named(1, "VTOL_RepairUnit"));
    OA_CHECK(named(2, "BuildingBuild"));
    OA_CHECK(named(3, "MobileBuild"));
    OA_CHECK(named(4, "HelpBuild"));
    OA_CHECK(named(5, "VTOL_MobileBuild"));
    OA_CHECK(named(6, "VTOL_HelpBuild"));
    OA_CHECK(named(7, "VTOL_RepairUnit"));
    OA_CHECK(active->last_script == 15);
    OA_CHECK(active->last_subject == 4);
    OA_CHECK(
        active->draft_goal.x == 70 && active->draft_goal.y == 71 && active->draft_goal.z == 72
    );
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(order.flags == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->followed.script_id = 17;
    active->followed.script_flags = 0x00080000u;
    active->followed.subject = 4;
    active->followed.goal_x = 80;
    active->build = 1;
    order = cargo_order();
    order.phase = 2;
    order.flags = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(named(1, "BuildingBuild"));
    OA_CHECK(named(2, "MobileBuild"));
    OA_CHECK(named(3, "HelpBuild"));
    OA_CHECK(active->asked_n == 5);
    OA_CHECK(named(4, "VTOL_HelpBuild"));
    OA_CHECK(active->last_script == 19);
    OA_CHECK(active->last_subject == 4);
    OA_CHECK(order.flags == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->followed.script_id = 17;
    active->followed.script_flags = 0x00080000u;
    active->followed.subject = 4;
    active->build = 1;
    active->vtol_help_id = 0;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(store.order_count == 0);
    OA_CHECK(active->wait_delay == 15);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 0;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->choose_command == 8);
    OA_CHECK(active->choose_other == &cargo_unit());
    OA_CHECK(store.order_count == 0);
    OA_CHECK(active->wait_delay == 15);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 21;
    order = cargo_order();
    order.phase = 2;
    order.flags = 9;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(active->last_script == 21);
    OA_CHECK(active->last_subject == 2);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(order.flags == 0);
    OA_CHECK(active->queue_head == 1);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 21;
    active->zero_script = true;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->queue_head == 0);
    OA_CHECK(store.goal_count == 0);
}

void check_orbit() {
    wipe();
    ready_craft();
    ready_cargo();
    FlightOrder order = cargo_order();
    order.phase = 2;
    order.heading_seed = 0;
    order.flags = 1;
    uint32_t state = 8192;
    FlightStore store = open_store();
    active->within = 0;
    // 0x107 turns. The next value sets bit 0x8, which drops the cargo.
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x107u, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(order.heading_seed == -0x4000);
    const FlightPos origin{10, 11, 12};
    const FlightPos expect = orbit_from(origin, order.heading_seed, 0x01400000);
    OA_CHECK(active->built_pos.x == expect.x);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(active->built_pos.z == expect.z);
    OA_CHECK(active->flags_at_attach == 1u);
    OA_CHECK(active->flags_at_wait == 0x719u);
    OA_CHECK(active->wait_delay == 15);
    OA_CHECK(order.flags == 0x719u);
    OA_CHECK(active->mark_hold == 0x80);

    wipe();
    ready_craft();
    ready_cargo();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    craft().weapons[0].flags = static_cast<uint16_t>(k_attached);
    active->weapons[0].range = 1;
    active->selected = 0;
    order = cargo_order();
    order.phase = 2;
    order.heading_seed = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    const int32_t reach = static_cast<int32_t>(static_cast<uint32_t>(1 + 0xa0) << 16);
    OA_CHECK(reach == 10551296);
    const FlightPos armed = orbit_from(origin, 0, reach);
    OA_CHECK(active->built_pos.x == armed.x);
    OA_CHECK(active->built_pos.z == armed.z);
    OA_CHECK(active->wait_delay == 15);
    OA_CHECK(order.flags == 0x718u);
}

void check_evade() {
    wipe();
    ready_craft();
    FlightOrder order{};
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x200u, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    state = 1;
    store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x200u, *game, state, store, active->hooks) == 5);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.phase = 1;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(active->wait_delay == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.tag = 50;
    order.span = 9;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->within_mode == 5);
    OA_CHECK(active->last_tag == 0);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.tag = 100;
    order.span = 0;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == -1);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.tag = 100;
    order.span = 5;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.tag = -1;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.script_flags = 0x08000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == -1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.script_flags = 0x08000000u;
    order.next = 2;
    active->next_order.script_flags = 0x01000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.script_flags = 0x08000000u;
    order.next = 2;
    active->next_order.script_flags = 0x01000000u | 0x04000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.script_flags = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->leave_n == 0);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    order = {};
    order.subject = 4;
    order.flags = 6;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(order.flags == 0);
    OA_CHECK(active->begin_n == 0);
    OA_CHECK(active->queue_a == 0 && active->queue_c == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    active->units[3].slot_index = 4;
    order = {};
    order.subject = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.heading_seed = 99;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.goal_x == 1000 && order.goal_y == 20 && order.goal_z == 2000);
    OA_CHECK(active->heading_at_begin == 16807);
    OA_CHECK(order.tag == 1);
    OA_CHECK(active->begin_n == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.goal_x = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.goal_x == 1);
    OA_CHECK(order.goal_y == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.phase = 1;
    order.flags = 0x11;
    state = 1;
    store = open_store();
    active->within = 0;
    active->picked = &active->units[3];
    active->units[3].slot_index = 4;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->notify_code == 3);
    OA_CHECK(active->queue_c == 1);
    OA_CHECK(order.flags == 0x11u);
    OA_CHECK(active->goal_builds == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    active->weapons[0].range = 1;
    active->selected = 0x100;
    order = {};
    order.phase = 1;
    order.goal_x = 10;
    order.goal_y = 11;
    order.goal_z = 12;
    order.heading_seed = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    // 0x1ff turns. The next value is the cancel bit.
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x1ffu, *game, state, store, active->hooks) == 2);
    OA_CHECK(order.heading_seed == -0x5555 - 423);
    OA_CHECK(active->wait_delay == 49);
    OA_CHECK(active->flags_at_wait == 0);
    OA_CHECK(order.flags == 0x700u);
    const int32_t reach = static_cast<int32_t>(static_cast<uint32_t>(1 + 0xa0) << 16);
    const FlightPos goal{10, 11, 12};
    const FlightPos expect = orbit_from(goal, -0x5555 - 423, reach);
    OA_CHECK(active->built_pos.x == expect.x);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(active->selected == 0x100u);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.phase = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.phase = 1;
    order.script_flags = 0x08000000u;
    craft().weapons[0].weapon = 1;
    active->selected = 0;
    state = 25;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(order.script_flags == 0);
}

void check_seek() {
    wipe();
    ready_craft();
    set_altitude(craft(), 50);
    FlightOrder order{};
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0x200u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->goal_builds == 0);

    wipe();
    ready_craft();
    order = {};
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 0
    );
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    order = {};
    order.script_flags = 0x08000000u;
    state = 4;
    store = open_store();
    active->within = 1;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->within_mode == 4);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == 0);

    wipe();
    ready_craft();
    order = {};
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 0
    );
    OA_CHECK(active->last_span == -3);
    OA_CHECK(active->last_tag == 0);

    wipe();
    ready_craft();
    order = {};
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 1
    );
    OA_CHECK(order.goal_x == 1000 && order.goal_y == 20 && order.goal_z == 2000);
    OA_CHECK(order.heading_seed == 16807);
    OA_CHECK(order.tag == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    order = {};
    order.goal_y = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 1
    );
    OA_CHECK(order.goal_y == 5);
    OA_CHECK(order.goal_x == 0);

    wipe();
    ready_craft();
    order = {};
    order.phase = 1;
    order.goal_x = 10;
    order.goal_y = 11;
    order.goal_z = 12;
    order.heading_seed = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->visit_radius == 2 << 16);
    OA_CHECK(active->visit_pos.x == 1000 && active->visit_pos.z == 2000);
    const FlightPos goal{10, 11, 12};
    const FlightPos expect = orbit_from(goal, 0, 0x00a00000);
    OA_CHECK(active->built_pos.x == expect.x);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(active->wait_delay == 7);
    OA_CHECK(active->flags_at_wait == 0);
    OA_CHECK(order.flags == 0x718u);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    active->def.sight_distance = -2;
    order = {};
    order.phase = 1;
    order.heading_seed = 0;
    state = 8192;
    store = open_store();
    active->within = 0;
    // 0x1ff turns. The next value is the cancel bit.
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0x1ffu, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->visit_radius == static_cast<int32_t>(-2) << 16);
    OA_CHECK(order.heading_seed == -0x4000);
    OA_CHECK(active->wait_delay == 8);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    active->weapons[0].range = 1;
    active->selected = 0;
    order = {};
    order.phase = 1;
    order.goal_x = 10;
    order.goal_y = 11;
    order.goal_z = 12;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    const int32_t reach = static_cast<int32_t>(static_cast<uint32_t>(1 + 0xa0) << 16);
    const FlightPos armed = orbit_from(goal, 0, reach);
    OA_CHECK(active->built_pos.x == armed.x);

    wipe();
    ready_craft();
    active->units[5] = {};
    active->units[5].slot_index = 6;
    active->units[5].flags = k_alive;
    active->plant_visit = true;
    active->choose = 21;
    order = {};
    order.phase = 1;
    order.flags = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 3
    );
    OA_CHECK(active->choose_command == 7);
    OA_CHECK(active->choose_other == &active->units[5]);
    OA_CHECK(active->last_subject == 6);
    OA_CHECK(active->last_script == 21);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(order.flags == 0);
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(store.visit_count == 0);
    OA_CHECK(active->attach_null);

    wipe();
    ready_craft();
    active->units[5].slot_index = 6;
    active->plant_visit = true;
    active->choose = 0;
    order = {};
    order.phase = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 8
    );
    OA_CHECK(active->constructs == 0);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    active->units[5].slot_index = 6;
    active->plant_visit = true;
    active->choose = 21;
    active->zero_script = true;
    order = {};
    order.phase = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 8
    );
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    order = {};
    order.phase = 3;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 7
    );
}

template <typename Fn>
void expect_abort(Fn&& call) {
#ifndef _WIN32
    const pid_t child = fork();
    if (child == 0) {
        call();
        _exit(0);
    }
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
#else
    (void)call;
    OA_CHECK(false);
#endif
}

void check_stops() {
    wipe();
    ready_craft();
    ready_cargo();
    FlightOrder order = cargo_order();
    order.phase = 1;
    set_stage(craft(), 5);
    uint32_t state = 15;
    FlightStore store = open_store();
    active->order_slots[0] = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    set_altitude(craft(), 50);
    order = cargo_order();
    state = 1;
    store = open_store();
    store.goals = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.phase = 1;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    active->hooks.script_id_of = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
    active->hooks.script_id_of = on_script;

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = 3;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->players[0].index = 11;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    craft().flags |= k_armed;
    order = cargo_order();
    order.phase = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->selected = 3;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
}

} // namespace

int main() {
    using oa::kingdoms::sim::orders::vtol_flight_not_implemented;
    static KingdomsGame match{};
    static World world{};
    game = &match;
    active = &world;
    game->altitude_limit = 50;
    game->screen_div_x = 1;
    game->screen_div_y = 2;
    bind(world);
    std::printf("not implemented %zu\n", vtol_flight_not_implemented.size());
    for (const std::string_view name : vtol_flight_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(vtol_flight_not_implemented.size() == 0);
    check_guard();
    check_ceiling();
    check_step_and_span();
    check_phases();
    check_weapons();
    check_follow();
    check_orbit();
    check_evade();
    check_seek();
    check_stops();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.

#include "oa/kingdoms/sim/orders/air_patrol.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace orders = oa::kingdoms::sim::orders;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;

namespace {

constexpr int call_cap = 32;
constexpr int store_cap = 4;

struct World {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnit picked{};
    KingdomsUnitDef definition{};
    KingdomsUnitDef target_def{};
    KingdomsWeapon weapon{};
    orders::AirOrder order{};
    orders::AirOrder linked{};
    orders::AirOrderSlot order_slots[store_cap]{};
    orders::AirGoalSlot goal_slots[store_cap]{};
    orders::AirOrderStore orders{};
    orders::AirGoalStore goals{};
    orders::AirPatrolHooks hooks{};
    orders::AirDraft last_draft{};
    orders::AirPoint draft_pos{};
    orders::AirPoint last_point{};
    orders::AirPoint heading_from{};
    orders::AirPoint heading_to{};
    bool had_position = false;
    uint32_t random_state = 1;
    uint32_t selected = 0x105;
    uint32_t last_clear_busy = 0;
    uint32_t pieces_at_replace = 0;
    uint32_t heading_result = 0;
    int32_t last_hold = 0;
    int32_t within_mode = 0;
    int32_t within_limit = 0;
    int32_t outside = 0;
    int32_t chosen_fifth = 0;
    int32_t chosen_result = 0;
    int32_t sleep_delay = -1;
    int32_t begin_third = -1;
    int32_t begin_fourth = -1;
    int32_t busy_which = -1;
    int16_t pace = 1;
    int8_t stage = 0;
    int32_t held = 0;
    int32_t held_second = 0;
    int held_calls = 0;
    bool flip_held = false;
    bool force_kind_zero = false;
    bool null_weapon = false;
    uint8_t script_kind = 1;
    uint8_t last_slot = 0;
    const char* calls[call_cap]{};
    int call_count = 0;
    int rewrites = 0;
    int destroys = 0;
    int fronts = 0;
    int heads = 0;
};

World* g = nullptr;
KingdomsGame g_game{};

void note(const char* name) {
    if (g->call_count < call_cap)
        g->calls[g->call_count++] = name;
}

bool saw(const char* name) {
    for (int index = 0; index < g->call_count; ++index) {
        if (std::strcmp(g->calls[index], name) == 0)
            return true;
    }
    return false;
}

void expect_seq(std::initializer_list<const char*> names) {
    OA_CHECK(g->call_count == static_cast<int>(names.size()));
    int index = 0;
    for (const char* name : names) {
        OA_CHECK(index < g->call_count && std::strcmp(g->calls[index], name) == 0);
        ++index;
    }
}

uint32_t selected_weapon(KingdomsUnit&) {
    note("selected_weapon");
    return g->selected;
}

const KingdomsWeapon* definition_weapon(const KingdomsUnitDef&, uint8_t slot) {
    note("definition_weapon");
    g->last_slot = slot;
    if (g->null_weapon)
        return nullptr;
    return &g->weapon;
}

const KingdomsWeapon* carried_weapon(const KingdomsUnit&, uint8_t slot) {
    note("carried_weapon");
    g->last_slot = slot;
    if (g->null_weapon)
        return nullptr;
    return &g->weapon;
}

KingdomsUnit* unit_from_ref(uint32_t ref) {
    note("unit_from_ref");
    if (ref == 1)
        return &g->target;
    return nullptr;
}

const KingdomsUnitDef* definition_of(const KingdomsUnit&) {
    note("definition_of");
    return &g->target_def;
}

orders::AirOrder* order_from_ref(uint32_t) {
    note("order_from_ref");
    return &g->linked;
}

uint8_t script_id_of(const char*) {
    note("script_id_of");
    return g->script_kind;
}

void construct_order(orders::AirOrder& order, const orders::AirDraft& draft) {
    note("construct_order");
    g->last_draft = draft;
    g->had_position = draft.position != nullptr;
    if (draft.position != nullptr)
        g->draft_pos = *draft.position;
    order.kind = g->force_kind_zero ? 0 : draft.kind;
}

void destroy_order(orders::AirOrder&) {
    note("destroy_order");
    g->destroys += 1;
}

void queue_at_head(KingdomsUnit&, orders::AirOrder&) {
    note("queue_at_head");
    g->heads += 1;
}

void queue_front(KingdomsUnit&, orders::AirOrder&) {
    note("queue_front");
    g->fronts += 1;
}

void sleep_order(orders::AirOrder&, int32_t delay) {
    note("sleep_order");
    g->sleep_delay = delay;
}

int32_t within_span(KingdomsUnit&, int32_t mode, int32_t span) {
    note("within_span");
    g->within_mode = mode;
    g->within_limit = span;
    return g->outside;
}

void rewrite_squad(KingdomsUnit&) {
    note("rewrite_squad");
    g->rewrites += 1;
}

void begin_flight(KingdomsUnit&, orders::AirOrder&, int32_t third, int32_t fourth) {
    note("begin_flight");
    g->begin_third = third;
    g->begin_fourth = fourth;
}

void set_weapon_busy(KingdomsUnit&, int32_t which) {
    note("set_weapon_busy");
    g->busy_which = which;
}

void clear_weapon_busy(KingdomsUnit&, uint32_t which) {
    note("clear_weapon_busy");
    g->last_clear_busy = which;
}

void clear_weapon_target(KingdomsUnit&, uint8_t slot) {
    note("clear_weapon_target");
    g->last_slot = slot;
}

void aim_unit(KingdomsUnit&, KingdomsUnit&, uint8_t slot) {
    note("aim_unit");
    g->last_slot = slot;
}

void aim_point(KingdomsUnit&, const orders::AirPoint&, uint8_t slot) {
    note("aim_point");
    g->last_slot = slot;
}

uint32_t heading_between(const orders::AirPoint& from, const orders::AirPoint& to) {
    note("heading_between");
    g->heading_from = from;
    g->heading_to = to;
    return g->heading_result;
}

orders::AirPatrolGoal*
goal_at_point(orders::AirPatrolGoal& goal, orders::AirOrder&, const orders::AirPoint& point) {
    note("goal_at_point");
    g->last_point = point;
    return &goal;
}

orders::AirPatrolGoal*
goal_at_target(orders::AirPatrolGoal& goal, orders::AirOrder&, KingdomsUnit&) {
    note("goal_at_target");
    return &goal;
}

void hold_goal(orders::AirPatrolGoal&, int32_t hold) {
    note("hold_goal");
    g->last_hold = hold;
}

void replace_bound(orders::AirOrder& order, orders::AirPatrolGoal&) {
    note("replace_bound");
    g->pieces_at_replace = order.pieces;
}

KingdomsUnit* pick_builder(KingdomsUnit&) {
    note("pick_builder");
    return &g->picked;
}

int32_t queue_chosen(KingdomsUnit&, KingdomsUnit&, int32_t, int32_t, int32_t fifth, int32_t) {
    note("queue_chosen");
    g->chosen_fifth = fifth;
    return g->chosen_result;
}

int16_t motion_pace(const KingdomsUnit&) {
    note("motion_pace");
    return g->pace;
}

int8_t stage_byte(const KingdomsUnit&) {
    note("stage_byte");
    return g->stage;
}

int32_t held_altitude(const KingdomsUnit&) {
    note("held_altitude");
    const int32_t value = g->held_calls == 0 ? g->held : (g->flip_held ? g->held_second : g->held);
    g->held_calls += 1;
    return value;
}

void install(World& world) {
    world.hooks.selected_weapon = selected_weapon;
    world.hooks.definition_weapon = definition_weapon;
    world.hooks.carried_weapon = carried_weapon;
    world.hooks.unit_from_ref = unit_from_ref;
    world.hooks.definition_of = definition_of;
    world.hooks.order_from_ref = order_from_ref;
    world.hooks.script_id_of = script_id_of;
    world.hooks.construct_order = construct_order;
    world.hooks.destroy_order = destroy_order;
    world.hooks.queue_at_head = queue_at_head;
    world.hooks.queue_front = queue_front;
    world.hooks.sleep_order = sleep_order;
    world.hooks.within_span = within_span;
    world.hooks.rewrite_squad = rewrite_squad;
    world.hooks.begin_flight = begin_flight;
    world.hooks.set_weapon_busy = set_weapon_busy;
    world.hooks.clear_weapon_busy = clear_weapon_busy;
    world.hooks.clear_weapon_target = clear_weapon_target;
    world.hooks.aim_unit = aim_unit;
    world.hooks.aim_point = aim_point;
    world.hooks.heading_between = heading_between;
    world.hooks.goal_at_point = goal_at_point;
    world.hooks.goal_at_target = goal_at_target;
    world.hooks.hold_goal = hold_goal;
    world.hooks.replace_bound = replace_bound;
    world.hooks.pick_builder = pick_builder;
    world.hooks.queue_chosen = queue_chosen;
    world.hooks.motion_pace = motion_pace;
    world.hooks.stage_byte = stage_byte;
    world.hooks.held_altitude = held_altitude;
}

void reset(World& world) {
    world.unit = {};
    world.target = {};
    world.picked = {};
    world.definition = {};
    world.target_def = {};
    world.weapon = {};
    world.order = {};
    world.linked = {};
    for (int index = 0; index < store_cap; ++index) {
        world.order_slots[index] = {};
        world.goal_slots[index] = {};
    }
    world.orders.slots = world.order_slots;
    world.orders.capacity = store_cap;
    world.goals.slots = world.goal_slots;
    world.goals.capacity = store_cap;
    world.last_draft = {};
    world.draft_pos = {};
    world.last_point = {};
    world.heading_from = {};
    world.heading_to = {};
    world.had_position = false;
    world.random_state = 1;
    world.selected = 0x105;
    world.last_clear_busy = 0;
    world.pieces_at_replace = 0;
    world.heading_result = 0;
    world.last_hold = 0;
    world.within_mode = 0;
    world.within_limit = 0;
    world.outside = 0;
    world.chosen_fifth = 0;
    world.chosen_result = 0;
    world.sleep_delay = -1;
    world.begin_third = -1;
    world.begin_fourth = -1;
    world.busy_which = -1;
    world.pace = 1;
    world.stage = 0;
    world.held = 0;
    world.held_second = 0;
    world.held_calls = 0;
    world.flip_held = false;
    world.force_kind_zero = false;
    world.null_weapon = false;
    world.script_kind = 1;
    world.last_slot = 0;
    world.call_count = 0;
    world.rewrites = 0;
    world.destroys = 0;
    world.fronts = 0;
    world.heads = 0;
    world.unit.flags =
        OA_KINGDOMS_UNIT_ARMED | OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER | 1u;
    world.unit.motion = 1;
    world.definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    world.weapon.flags = OA_KINGDOMS_WEAPON_DROPPED;
    g_game.gravity = 0;
    g_game.altitude_limit = 0;
    g_game.screen_div_x = 0;
    g_game.screen_div_y = 0;
}

int32_t run_patrol() {
    return orders::sim_order_vtol_patrol(
        g->unit, g->definition, g->order, 0, g_game, g->random_state, g->orders, g->goals, g->hooks
    );
}

int32_t run_patrol(uint32_t events) {
    return orders::sim_order_vtol_patrol(
        g->unit,
        g->definition,
        g->order,
        events,
        g_game,
        g->random_state,
        g->orders,
        g->goals,
        g->hooks
    );
}

int32_t run_air() {
    return orders::sim_order_air_to_air(
        g->unit, g->definition, g->order, 0, g_game, g->random_state, g->orders, g->goals, g->hooks
    );
}

int32_t run_air(uint32_t events) {
    return orders::sim_order_air_to_air(
        g->unit,
        g->definition,
        g->order,
        events,
        g_game,
        g->random_state,
        g->orders,
        g->goals,
        g->hooks
    );
}

void ready_air() {
    g->weapon.flags = 0;
    g->weapon.range = 4;
}

void keep_target() {
    g->order.target = 1;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE | 1u;
}

void check_records() {
    OA_CHECK(sizeof(orders::AirOrder) == 0x72);
    OA_CHECK(sizeof(orders::AirPatrolGoal) == 0x36);
    OA_CHECK(orders::air_patrol_not_implemented.size() == 0);
}

void check_gates() {
    reset(*g);
    g->unit.flags = 0;
    OA_CHECK(run_patrol() == 7);
    OA_CHECK(g->call_count == 0);

    reset(*g);
    g->order.state = 3;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(!saw("begin_flight"));
    OA_CHECK(g->within_mode == 1);
    OA_CHECK(g->within_limit == 5);

    reset(*g);
    g->definition.trait_flags = OA_KINGDOMS_TRAIT_HOVER_ATTACK;
    ready_air();
    OA_CHECK(run_air() == 7);
    OA_CHECK(g->call_count == 0);

    reset(*g);
    g->unit.flags = OA_KINGDOMS_UNIT_ARMED;
    OA_CHECK(run_patrol(0x2a) == 5);
    OA_CHECK(saw("selected_weapon"));
    OA_CHECK(saw("definition_weapon"));
    OA_CHECK(!saw("unit_from_ref"));
    OA_CHECK(g->fronts == 0);

    reset(*g);
    ready_air();
    g->unit.flags = OA_KINGDOMS_UNIT_ARMED;
    OA_CHECK(run_air(0x2a) == 5);
    OA_CHECK(!saw("carried_weapon"));
    OA_CHECK(!saw("unit_from_ref"));

    reset(*g);
    OA_CHECK(run_patrol(0x40) == 0);
    OA_CHECK(g->sleep_delay == 1);
    OA_CHECK(!saw("within_span"));

    reset(*g);
    ready_air();
    OA_CHECK(run_air(0x40) == 0);
    OA_CHECK(g->sleep_delay == 1);
    OA_CHECK(saw("carried_weapon"));
    OA_CHECK(!saw("within_span"));
}

void check_leash_and_span() {
    reset(*g);
    g->unit.pos_x = 3 << 16;
    g->unit.pos_z = 4 << 16;
    g->order.limit = 5;
    g->order.state = 3;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(!saw("within_span"));

    reset(*g);
    g->unit.pos_x = 3 << 16;
    g->unit.pos_z = 4 << 16;
    g->order.limit = 6;
    g->order.state = 3;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(saw("within_span"));

    reset(*g);
    g->order.marks = 0x08000000;
    g->outside = 1;
    g->random_state = 2;
    OA_CHECK(run_patrol() == 8);
    OA_CHECK(g->rewrites == 1);
    OA_CHECK(!saw("construct_order"));

    reset(*g);
    g->order.marks = 0x08000000;
    g->order.next = 4;
    g->linked.marks = 0x01000000;
    g->outside = 1;
    g->random_state = 2;
    OA_CHECK(run_patrol() == 8);
    OA_CHECK(g->rewrites == 0);
    OA_CHECK(saw("order_from_ref"));

    reset(*g);
    g->order.marks = 0x08000000;
    g->order.next = 4;
    g->linked.marks = 0x01000000u | 0x04000000u;
    g->outside = 1;
    g->random_state = 2;
    OA_CHECK(run_patrol() == 8);
    OA_CHECK(g->rewrites == 1);
    OA_CHECK(saw("order_from_ref"));

    reset(*g);
    g->outside = 1;
    g->order.extra = 50;
    OA_CHECK(run_patrol() == 0);
    OA_CHECK(g->heads == 1);
    OA_CHECK(g->last_draft.extra == 0);
    OA_CHECK(g->last_draft.limit == -4);
    OA_CHECK((g->order.marks & 0x08000000u) != 0);

    reset(*g);
    g->outside = 1;
    g->order.extra = 100;
    g->order.limit = 0;
    OA_CHECK(run_patrol() == 0);
    OA_CHECK(g->last_draft.extra == -1);
    OA_CHECK(g->last_draft.limit == -4);

    reset(*g);
    g->outside = 1;
    g->order.extra = 99;
    OA_CHECK(run_patrol() == 0);
    OA_CHECK(g->last_draft.extra == 0);

    reset(*g);
    g->outside = 1;
    g->order.extra = 100;
    g->order.limit = 5;
    OA_CHECK(run_patrol() == 0);
    OA_CHECK(g->last_draft.extra == 1);

    reset(*g);
    g->outside = 1;
    g->force_kind_zero = true;
    OA_CHECK(run_patrol() == 7);
    OA_CHECK(g->destroys == 1);
    OA_CHECK(g->heads == 0);

    reset(*g);
    g->order.marks = 0x08000000;
    g->order.state = 3;
    g->random_state = 25;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK((g->order.marks & 0x08000000u) == 0);
}

void check_patrol_steps() {
    reset(*g);
    g->unit.motion = 0;
    OA_CHECK(run_patrol() == 7);
    OA_CHECK(!saw("begin_flight"));

    reset(*g);
    g->definition.trait_flags = 0;
    OA_CHECK(run_patrol() == 7);

    reset(*g);
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(g->begin_third == 0);
    OA_CHECK(g->begin_fourth == 0);
    expect_seq({"selected_weapon", "definition_weapon", "within_span", "begin_flight"});

    reset(*g);
    g->order.state = 7;
    OA_CHECK(run_patrol() == 7);
    OA_CHECK(!saw("begin_flight"));

    reset(*g);
    g->order.state = 1;
    g->order.pos_x = 0x1e00000;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(!saw("goal_at_point"));
    OA_CHECK(g->order.pieces == 0);
    OA_CHECK(g->busy_which == 3);
    OA_CHECK(g->last_clear_busy == 0x105);
    OA_CHECK(g->last_slot == 5);

    reset(*g);
    g->order.state = 1;
    g->order.pos_x = 3 << 16;
    g->order.pos_z = 4 << 16;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(g->last_point.x == 0);
    OA_CHECK(g->last_point.z == -0x08c00000);
    OA_CHECK(g->last_hold == 0x3c0);
    OA_CHECK(g->order.pieces == 0x742);

    reset(*g);
    g->order.state = 2;
    g->order.pos_x = 6;
    g->order.pos_z = 8;
    g->heading_result = 7769;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(g->order.pieces == 0x768);
    OA_CHECK(g->last_hold == 0x1e0);
    OA_CHECK(g->last_point.z == -5);
    OA_CHECK(g->last_point.x == 0);

    reset(*g);
    g->order.state = 4;
    g->stage = 4;
    OA_CHECK(run_patrol(0x100) == 1);
    OA_CHECK(!saw("sleep_order"));
    OA_CHECK(!saw("motion_pace"));

    reset(*g);
    g->order.state = 4;
    g->stage = 5;
    g->order.extra = 1;
    g->order.target = 1;
    g->random_state = 2;
    g->chosen_result = 1;
    keep_target();
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->chosen_fifth == 1);
    OA_CHECK(saw("queue_chosen"));
    OA_CHECK(!saw("construct_order"));

    reset(*g);
    g->order.state = 4;
    g->stage = 5;
    g->unit.footprint_x = 1;
    OA_CHECK(run_patrol() == 4);
    OA_CHECK(g->last_draft.count == 320);
    OA_CHECK(g->order.pieces == 0);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_delay == 1);

    reset(*g);
    g->order.state = 4;
    g->stage = 4;
    g->definition.cruise_alt = 16;
    g->definition.attack_run_length = 0;
    g_game.gravity = 65536;
    OA_CHECK(run_patrol() == 2);
    std::printf("cruise hold %d\n", g->last_hold);
    OA_CHECK(g->last_hold == 170);
    OA_CHECK(g->order.pieces == 0x768);
    OA_CHECK(g->sleep_delay == 1);
    OA_CHECK(saw("goal_at_point"));

    reset(*g);
    g->order.state = 5;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(g->last_clear_busy == 0x105);
    OA_CHECK(g->last_slot == 5);
    OA_CHECK(g->last_hold == 0x3c0);
    OA_CHECK(g->order.pieces == 0x742);
    OA_CHECK(g->last_point.z == -0x03c00000);

    reset(*g);
    g->order.state = 6;
    OA_CHECK(run_patrol() == 2);
    OA_CHECK(g->order.state == 3);
    OA_CHECK(g->order.pieces == 0x742);
    OA_CHECK(g->last_hold == 0x80);
    OA_CHECK(g->last_point.z == -0x05a00000);
    OA_CHECK(g->last_slot == 5);

    reset(*g);
    g->weapon.flags = 0;
    g->order.state = 3;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->fronts == 1);
    OA_CHECK(g->last_draft.subject == nullptr);
    OA_CHECK(!saw("within_span"));
}

void check_seek_and_leave() {
    reset(*g);
    g->order.marks = 0x200;
    g->unit.pos_x = 9;
    g->unit.pos_y = 8;
    g->unit.pos_z = 7;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->fronts == 1);
    OA_CHECK(g->last_draft.subject == nullptr);
    OA_CHECK(g->had_position);
    OA_CHECK(g->draft_pos.x == 9);
    OA_CHECK(g->draft_pos.y == 8);
    OA_CHECK(g->draft_pos.z == 7);
    OA_CHECK(!saw("within_span"));

    reset(*g);
    g->order.marks = 0x200;
    g->order.next = 4;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(!saw("construct_order"));

    reset(*g);
    keep_target();
    g->target.pos_x = 11;
    g->target.pos_y = 22;
    g->target.pos_z = 33;
    g->order.state = 3;
    OA_CHECK(run_patrol() == 1);
    OA_CHECK(g->order.pos_x == 11);
    OA_CHECK(g->order.pos_y == 22);
    OA_CHECK(g->order.pos_z == 33);

    reset(*g);
    g->order.target = 1;
    g->target.flags = 0;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->last_draft.subject == nullptr);

    reset(*g);
    g->order.target = 1;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE | 0x1000u | 1u;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->last_draft.subject == nullptr);

    reset(*g);
    g->order.target = 1;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE | 1u;
    g->target.activity = 4;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->last_draft.subject == &g->target);

    reset(*g);
    g->order.target = 1;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE;
    OA_CHECK(run_patrol() == 5);
    OA_CHECK(g->last_draft.subject == &g->target);

    reset(*g);
    g->unit.flags = OA_KINGDOMS_UNIT_ARMED | OA_KINGDOMS_UNIT_ALIVE | 1u;
    OA_CHECK(run_patrol(0x2a) == 5);
    OA_CHECK(g->fronts == 0);
}

void check_air_steps() {
    reset(*g);
    ready_air();
    OA_CHECK(run_air() == 1);
    expect_seq({
        "selected_weapon",
        "definition_weapon",
        "selected_weapon",
        "carried_weapon",
        "within_span",
        "begin_flight",
    });
    OA_CHECK(g->within_mode == 1);
    OA_CHECK(g->within_limit == 5);

    reset(*g);
    ready_air();
    g->order.state = 8;
    OA_CHECK(run_air() == 7);

    reset(*g);
    ready_air();
    g->order.state = 1;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->busy_which == 3);
    OA_CHECK(!saw("clear_weapon_busy"));
    OA_CHECK(!saw("goal_at_point"));

    reset(*g);
    ready_air();
    keep_target();
    g->order.state = 2;
    OA_CHECK(run_air() == 1);
    OA_CHECK(saw("aim_unit"));
    OA_CHECK(g->last_slot == 5);
    OA_CHECK(!saw("aim_point"));

    reset(*g);
    ready_air();
    g->order.state = 2;
    OA_CHECK(run_air() == 1);
    OA_CHECK(saw("aim_point"));
    OA_CHECK(!saw("aim_unit"));

    reset(*g);
    ready_air();
    g->weapon.range = 8;
    g->order.state = 3;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->last_hold == 4);
    OA_CHECK(g->order.pieces == 0x76a);
    OA_CHECK(g->sleep_delay == 15);

    reset(*g);
    ready_air();
    g->definition.attack_run_length = 10;
    g->order.state = 3;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->last_hold == 5);

    reset(*g);
    ready_air();
    g->order.state = 4;
    g->stage = 4;
    OA_CHECK(run_air(0x700) == 1);
    OA_CHECK(!saw("sleep_order"));
    OA_CHECK(!saw("stage_byte"));

    reset(*g);
    ready_air();
    g->order.state = 4;
    g->stage = 4;
    OA_CHECK(run_air() == 4);
    OA_CHECK(g->sleep_delay == 1);
    OA_CHECK(g->order.state == 3);
    OA_CHECK(!saw("motion_pace"));

    reset(*g);
    ready_air();
    g->order.state = 5;
    g->order.count = 1;
    g->unit.pos_z = 1;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->order.count == 1);
    OA_CHECK(!saw("sleep_order"));
    OA_CHECK(g->last_point.z == -786432);

    reset(*g);
    ready_air();
    g->order.state = 5;
    g->unit.pos_z = 200000;
    OA_CHECK(run_air() == 2);
    OA_CHECK(g->sleep_delay == 15);
    OA_CHECK(g->order.count == 0);

    reset(*g);
    ready_air();
    g->order.state = 5;
    g->unit.pos_z = 1;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->order.count == 1);
    OA_CHECK(g->last_point.z == -786432);

    reset(*g);
    ready_air();
    g->weapon.range = 1;
    g->order.state = 6;
    g->unit.heading = 0xc000;
    OA_CHECK(run_air() == 1);
    OA_CHECK(g->last_hold == 177);
    OA_CHECK(g->order.pieces == 0x76a);
    OA_CHECK(g->last_point.z == -65536);
    OA_CHECK(g->last_point.x == 0);

    reset(*g);
    ready_air();
    g->order.state = 7;
    g->held = 1;
    g_game.altitude_limit = 0;
    OA_CHECK(run_air() == 2);
    OA_CHECK(g->order.count == 1);
    OA_CHECK(g->order.state == 2);
    OA_CHECK(!saw("goal_at_point"));

    reset(*g);
    ready_air();
    g->order.state = 7;
    g->held = 0;
    g->order.count = 0;
    OA_CHECK(run_air() == 2);
    OA_CHECK(g->order.count == 1);
    OA_CHECK(g->order.state == 2);
    OA_CHECK(g->held_calls == 1);

    reset(*g);
    ready_air();
    g->order.state = 7;
    g->order.count = 2;
    g->unit.pos_x = 0x00c00000;
    g->unit.pos_z = 0x00c00000;
    OA_CHECK(run_air() == 2);
    OA_CHECK(g->order.state == 7);
    OA_CHECK(g->order.count == 3);
    OA_CHECK(g->heading_to.x == static_cast<int32_t>(0xff400000));
    OA_CHECK(g->heading_to.z == static_cast<int32_t>(0xff400000));
    OA_CHECK(g->heading_from.x == 0x00c00000);
    OA_CHECK(g->last_point.x == 0x00c00000);
    OA_CHECK(g->last_point.z == 0x00c00000 - 0x03200000);
    OA_CHECK(g->last_hold == 0x80);
    OA_CHECK(g->pieces_at_replace == 0x700);
    OA_CHECK(g->held_calls == 2);

    reset(*g);
    ready_air();
    g->order.state = 7;
    g->order.count = 2;
    g->flip_held = true;
    g->held = 0;
    g->held_second = 1;
    OA_CHECK(run_air() == 2);
    OA_CHECK(g->order.state == 7);
    OA_CHECK(!saw("goal_at_point"));

    reset(*g);
    ready_air();
    g->weapon.flags = OA_KINGDOMS_WEAPON_DROPPED;
    g->order.state = 3;
    OA_CHECK(run_air() == 5);
    OA_CHECK(g->fronts == 1);
    OA_CHECK(!saw("within_span"));

    reset(*g);
    ready_air();
    keep_target();
    g->target_def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    g->order.state = 3;
    OA_CHECK(run_air() == 5);
    OA_CHECK(saw("definition_of"));
    OA_CHECK(g->fronts == 1);

    reset(*g);
    ready_air();
    g->order.state = 4;
    g->stage = 5;
    g->script_kind = 0;
    OA_CHECK(run_air() == 8);
    OA_CHECK(g->destroys == 1);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_full_orders() {
    g->orders.capacity = 0;
    g->order.marks = 0x200;
    (void)run_patrol();
}

void call_full_goals() {
    g->goals.capacity = 0;
    g->order.state = 1;
    g->order.pos_x = 3 << 16;
    g->order.pos_z = 4 << 16;
    (void)run_patrol();
}

void call_unset() {
    g->hooks.selected_weapon = nullptr;
    (void)run_patrol();
}

void check_ends() {
    reset(*g);
    expect_program_end("list full: order store\n", call_full_orders);
    reset(*g);
    expect_program_end("list full: goal store\n", call_full_goals);
    reset(*g);
    expect_program_end("not implemented: selected_weapon\n", call_unset);
}
#endif

} // namespace

int main() {
    std::printf("not implemented %zu\n", orders::air_patrol_not_implemented.size());
    for (const std::string_view name : orders::air_patrol_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    World world;
    install(world);
    g = &world;
    check_records();
    check_gates();
    check_leash_and_span();
    check_patrol_steps();
    check_seek_and_leave();
    check_air_steps();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

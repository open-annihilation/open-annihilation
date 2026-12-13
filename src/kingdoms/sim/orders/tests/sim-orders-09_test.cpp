// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL repair, air-step, and formation move orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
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
using oa::kingdoms::sim::orders::MoveTarget;
using oa::kingdoms::sim::orders::OrderDraft;
using oa::kingdoms::sim::orders::VtolFormationHooks;
using oa::kingdoms::sim::orders::VtolOrder;
using oa::kingdoms::sim::orders::WorldPos;
using oa::kingdoms::sim::orders::sim_order_vtol_get_repaired;
using oa::kingdoms::sim::orders::sim_order_vtol_move_formation_standby;
using oa::kingdoms::sim::orders::sim_order_vtol_standby_and_vtol_move_formation;
using oa::kingdoms::sim::orders::sim_step_vtol_air_order;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t formation_script = 0x08000000u;
constexpr uint32_t k_airbase = 0x04000000u;
constexpr uint32_t k_move = 0x00030000u;
constexpr int32_t k_edge = 0x00c00000;
constexpr int32_t k_reach = 0x03200000;

struct Within {
    int32_t mode{};
    int32_t span{};
    int32_t answer{};
};

struct World {
    VtolFormationHooks hooks{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    KingdomsPlayer seat{};
    KingdomsPlayer other{};
    KingdomsUnit* by_ref[4]{};
    KingdomsPlayer* seat_by_ref[4]{};
    VtolOrder made[8]{};
    int made_count = 0;
    char calls[80]{};
    int call_n = 0;
    uint8_t script_id = 1;
    bool null_move = false;
    bool null_order = false;
    WorldPos moves[16]{};
    int move_n = 0;
    uint16_t hold = 0;
    int hold_n = 0;
    int32_t height = 0;
    int apply_n = 0;
    int null_apply = 0;
    int queued = 0;
    int destroyed = 0;
    int32_t wait_delay = 0;
    int wait_n = 0;
    int32_t prepare_fourth = -1;
    int prepare_n = 0;
    WorldPos probes[16]{};
    int probe_n = 0;
    int hit_on = -1;
    int32_t heights[4]{};
    int height_n = 0;
    int height_i = 0;
    int32_t motion_answer = 99;
    int32_t motion_code = -1;
    KingdomsUnit* builder = nullptr;
    int32_t queue_result = 0;
    int32_t queue_args[4]{};
    int32_t larger = 0;
    int32_t larger_dx = 0;
    int32_t larger_dz = 0;
    WorldPos point{};
    int32_t span_third = -1;
    int32_t span_fourth = -1;
    uint32_t heading_answer = 0;
    WorldPos heading_to{};
    uint8_t choose_id = 1;
    int32_t choose_command = -1;
    KingdomsUnit* choose_subject = nullptr;
    int squad[4]{};
    int squad_n = 0;
    int released = 0;
    int cleared = 0;
    int32_t signal_code = -1;
    int32_t clear_code = -1;
    const char* starts[4]{};
    int start_n = 0;
    const char* notified = nullptr;
    int activity_a = -1;
    int activity_b = -1;
    Within withins[6]{};
    int within_n = 0;
    int within_i = 0;
    int engage_answer = 0;
    uint8_t behavior_range = 0;
    uint8_t behavior_stone = 0;
    uint8_t behavior_freeze = 0;
    int accepts = 1;
    int category = 0;
    const char* script_name = nullptr;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

void note(char code) {
    if (active->call_n < static_cast<int>(sizeof active->calls) - 1)
        active->calls[active->call_n++] = code;
    active->calls[active->call_n] = '\0';
}

MoveTarget* token() {
    static char storage;
    return reinterpret_cast<MoveTarget*>(&storage);
}

const WorldPos* add_position(WorldPos& out, const WorldPos& left, const WorldPos& right) {
    note('A');
    out.x = static_cast<int32_t>(static_cast<uint32_t>(left.x) + static_cast<uint32_t>(right.x));
    out.y = static_cast<int32_t>(static_cast<uint32_t>(left.y) + static_cast<uint32_t>(right.y));
    out.z = static_cast<int32_t>(static_cast<uint32_t>(left.z) + static_cast<uint32_t>(right.z));
    return &out;
}

uint32_t heading_between(const WorldPos&, const WorldPos& to) {
    note('H');
    active->heading_to = to;
    return active->heading_answer;
}

uint8_t script_id_of(const char* name) {
    note('N');
    active->script_name = name;
    return active->script_id;
}

VtolOrder* make_order(const OrderDraft& draft) {
    note('K');
    if (active->null_order || active->made_count >= 8)
        return nullptr;
    VtolOrder& order = active->made[active->made_count++];
    order = {};
    order.script_id = draft.script_id;
    order.heading_seed = draft.heading_seed;
    order.tag = draft.tag;
    order.span = draft.span;
    if (draft.goal != nullptr) {
        order.goal_x = draft.goal->x;
        order.goal_y = draft.goal->y;
        order.goal_z = draft.goal->z;
    }
    return &order;
}

void queue_order(KingdomsUnit&, VtolOrder&) {
    note('Q');
    ++active->queued;
}

void destroy_order(VtolOrder&) {
    note('D');
    ++active->destroyed;
}

void wait_order(VtolOrder&, int32_t delay) {
    note('W');
    active->wait_delay = delay;
    ++active->wait_n;
}

MoveTarget* make_move(const WorldPos& position, VtolOrder&) {
    note('M');
    if (active->move_n < 16)
        active->moves[active->move_n++] = position;
    if (active->null_move)
        return nullptr;
    return token();
}

void mark_hold(MoveTarget&, uint16_t hold) {
    note('O');
    active->hold = hold;
    ++active->hold_n;
}

void mark_height(MoveTarget&, int32_t height) {
    note('I');
    active->height = height;
}

void apply_move(VtolOrder&, MoveTarget* move) {
    note('P');
    ++active->apply_n;
    if (move == nullptr)
        ++active->null_apply;
}

KingdomsUnit* unit_from_ref(uint32_t ref) {
    note('U');
    if (ref >= 4)
        return nullptr;
    return active->by_ref[ref];
}

const KingdomsUnitDef* definition_of(const KingdomsUnit&) {
    note('F');
    return &active->definition;
}

KingdomsPlayer* player_from_ref(uint32_t ref) {
    note('S');
    if (ref >= 4)
        return nullptr;
    return active->seat_by_ref[ref];
}

const KingdomsWeapon* weapon_from_ref(uint32_t) {
    note('G');
    return &active->weapon;
}

int32_t category_bit(uint32_t, uint16_t) {
    note('C');
    return active->category;
}

uint32_t selected_weapon(KingdomsUnit&) {
    note('L');
    return 0;
}

int32_t engage(KingdomsUnit&, KingdomsUnit&, uint32_t) {
    note('E');
    return active->engage_answer;
}

int32_t larger_axis(int32_t dx, int32_t dz) {
    note('X');
    active->larger_dx = dx;
    active->larger_dz = dz;
    return active->larger;
}

uint8_t behavior_range(const KingdomsWeapon&) {
    return active->behavior_range;
}

uint8_t behavior_stone(const KingdomsWeapon&) {
    return active->behavior_stone;
}

uint8_t behavior_freeze(const KingdomsWeapon&) {
    return active->behavior_freeze;
}

int32_t weapon_accepts(const KingdomsWeapon&, KingdomsUnit&) {
    note('Y');
    return active->accepts;
}

int32_t landing_clear(KingdomsUnit&, const WorldPos& position) {
    note('R');
    if (active->probe_n < 16)
        active->probes[active->probe_n] = position;
    const int index = active->probe_n++;
    return index == active->hit_on ? 1 : 0;
}

int32_t terrain_height(const WorldPos&) {
    note('T');
    if (active->height_i < active->height_n)
        return active->heights[active->height_i++];
    return 0;
}

int32_t motion_state(KingdomsUnit&) {
    note('m');
    return active->motion_answer;
}

void motion_command(KingdomsUnit&, int32_t code) {
    note('c');
    active->motion_code = code;
}

void signal_weapons(KingdomsUnit&, int32_t code) {
    note('g');
    active->signal_code = code;
}

void clear_weapons(KingdomsUnit&, int32_t code) {
    note('v');
    active->clear_code = code;
}

void start_script(uint32_t, const char* name, int32_t, int32_t) {
    note('s');
    if (active->start_n < 4)
        active->starts[active->start_n++] = name;
}

void notify_script(KingdomsUnit&, const char* name) {
    note('n');
    active->notified = name;
}

void report_activity(KingdomsUnit&, int32_t first, int32_t second) {
    note('y');
    active->activity_a = first;
    active->activity_b = second;
}

void prepare_flight(KingdomsUnit&, VtolOrder&, int32_t, int32_t fourth) {
    note('p');
    active->prepare_fourth = fourth;
    ++active->prepare_n;
}

int32_t within_span(KingdomsUnit&, int32_t mode, int32_t span) {
    note('w');
    const int index = active->within_i++;
    if (index < active->within_n) {
        active->withins[index].mode = mode;
        active->withins[index].span = span;
        return active->withins[index].answer;
    }
    return 0;
}

WorldPos* span_point(WorldPos& out, KingdomsUnit&, int32_t third, int32_t fourth) {
    note('f');
    active->span_third = third;
    active->span_fourth = fourth;
    out = active->point;
    return &out;
}

KingdomsUnit* pick_builder(KingdomsUnit&) {
    note('b');
    return active->builder;
}

int32_t queue_chosen(
    KingdomsUnit&, KingdomsUnit&, int32_t third, int32_t fourth, int32_t fifth, int32_t sixth
) {
    note('q');
    active->queue_args[0] = third;
    active->queue_args[1] = fourth;
    active->queue_args[2] = fifth;
    active->queue_args[3] = sixth;
    return active->queue_result;
}

uint8_t
choose_script(int32_t command, KingdomsUnit&, KingdomsUnit* subject, const WorldPos*, int32_t) {
    note('h');
    active->choose_command = command;
    active->choose_subject = subject;
    return active->choose_id;
}

int32_t squad_first(uint32_t, uint32_t) {
    note('1');
    ++active->squad_n;
    return active->squad[0];
}

int32_t squad_second(uint32_t, uint32_t) {
    note('2');
    ++active->squad_n;
    return active->squad[1];
}

int32_t squad_third(uint32_t, uint32_t) {
    note('3');
    ++active->squad_n;
    return active->squad[2];
}

int32_t squad_fourth(uint32_t, uint32_t) {
    note('4');
    ++active->squad_n;
    return active->squad[3];
}

void release_formation(KingdomsUnit&) {
    note('r');
    ++active->released;
}

void clear_hold(KingdomsUnit&, int32_t) {
    note('z');
    ++active->cleared;
}

void bind(World& world) {
    VtolFormationHooks& hooks = world.hooks;
    hooks.add_position = add_position;
    hooks.heading_between = heading_between;
    hooks.script_id_of = script_id_of;
    hooks.make_order = make_order;
    hooks.queue_order = queue_order;
    hooks.destroy_order = destroy_order;
    hooks.wait_order = wait_order;
    hooks.make_move = make_move;
    hooks.mark_move_hold = mark_hold;
    hooks.mark_move_height = mark_height;
    hooks.apply_move = apply_move;
    hooks.unit_from_ref = unit_from_ref;
    hooks.definition_of = definition_of;
    hooks.player_from_ref = player_from_ref;
    hooks.weapon_from_ref = weapon_from_ref;
    hooks.category_bit = category_bit;
    hooks.selected_weapon = selected_weapon;
    hooks.engage = engage;
    hooks.larger_axis = larger_axis;
    hooks.behavior_range = behavior_range;
    hooks.behavior_stone = behavior_stone;
    hooks.behavior_freeze = behavior_freeze;
    hooks.weapon_accepts = weapon_accepts;
    hooks.landing_clear = landing_clear;
    hooks.terrain_height = terrain_height;
    hooks.motion_state = motion_state;
    hooks.motion_command = motion_command;
    hooks.signal_weapons = signal_weapons;
    hooks.clear_weapons = clear_weapons;
    hooks.start_script = start_script;
    hooks.notify_script = notify_script;
    hooks.report_activity = report_activity;
    hooks.prepare_flight = prepare_flight;
    hooks.within_span = within_span;
    hooks.span_point = span_point;
    hooks.pick_builder = pick_builder;
    hooks.queue_chosen = queue_chosen;
    hooks.choose_script = choose_script;
    hooks.squad_first = squad_first;
    hooks.squad_second = squad_second;
    hooks.squad_third = squad_third;
    hooks.squad_fourth = squad_fourth;
    hooks.release_formation = release_formation;
    hooks.clear_hold = clear_hold;
}

void prepare(KingdomsUnit& unit) {
    const VtolFormationHooks hooks = active->hooks;
    std::memset(active, 0, sizeof *active);
    active->hooks = hooks;
    active->script_id = 1;
    active->choose_id = 1;
    active->accepts = 1;
    active->hit_on = -1;
    active->motion_answer = 99;
    active->definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    unit = {};
    unit.motion = 1;
    unit.pos_y = 40;
    game->altitude_limit = 1;
    game->sea_level = 0;
    game->screen_div_x = 0;
    game->screen_div_y = 0;
}

void set_altitude(KingdomsUnit& unit, int32_t value) {
    std::memcpy(unit.block_after_sight, &value, sizeof value);
}

void set_stage(KingdomsUnit& unit, uint8_t value) {
    unit.stage = static_cast<int8_t>(value);
}

void set_occupy(KingdomsUnit& unit, int32_t value) {
    unit.occupy_follow = static_cast<uint32_t>(value);
}

void answer_within(int32_t answer) {
    const int index = active->within_n++;
    active->withins[index].answer = answer;
}

int32_t repair(KingdomsUnit& unit, VtolOrder& order, uint32_t flags, uint32_t& draw) {
    return sim_order_vtol_get_repaired(unit, order, flags, *game, draw, active->hooks);
}

int32_t air(KingdomsUnit& unit, VtolOrder& order, uint32_t& draw) {
    return sim_step_vtol_air_order(unit, order, 0, *game, draw, active->hooks);
}

int32_t standby(KingdomsUnit& unit, VtolOrder& order, uint32_t& draw) {
    return sim_order_vtol_standby_and_vtol_move_formation(
        unit, order, 0, *game, draw, active->hooks
    );
}

int32_t formation(KingdomsUnit& unit, VtolOrder& order, uint32_t flags, uint32_t& draw) {
    return sim_order_vtol_move_formation_standby(unit, order, flags, *game, draw, active->hooks);
}

void check_repair() {
    KingdomsUnit unit{};
    VtolOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.blocked = 1;
    set_altitude(unit, 1);
    OA_CHECK(repair(unit, order, 0, draw) == 5);

    prepare(unit);
    order = {};
    set_altitude(unit, 1);
    OA_CHECK(repair(unit, order, 0x200, draw) == 5);

    prepare(unit);
    order = {};
    order.flags = 1;
    unit.pos_x = k_edge;
    unit.pos_z = k_edge;
    unit.pos_y = 40;
    set_altitude(unit, 1);
    game->screen_div_x = 0x10c0;
    game->screen_div_y = 0x10c0;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(order.flags == 0x701);
    OA_CHECK(active->hold == 0x80);
    OA_CHECK(active->moves[0].x == k_edge);
    OA_CHECK(active->moves[0].z == k_edge - k_reach);
    OA_CHECK(active->moves[0].y == 40);

    prepare(unit);
    order = {};
    unit.pos_x = 0;
    unit.pos_z = 9;
    set_altitude(unit, 1);
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->heading_to.x == k_edge);
    OA_CHECK(active->heading_to.z == k_edge);
    OA_CHECK(active->moves[0].x == 0);
    OA_CHECK(active->moves[0].z == 9 - k_reach);

    prepare(unit);
    order = {};
    unit.pos_x = 2000000000;
    unit.pos_z = 2000000000;
    set_altitude(unit, 1);
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->heading_to.x == -12582912);
    OA_CHECK(active->heading_to.z == -12582912);

    prepare(unit);
    order = {};
    set_stage(unit, 5);
    unit.footprint_x = 2;
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 0);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_StepOut") == 0);
    OA_CHECK(active->made[0].heading_seed == 144);
    OA_CHECK(active->made[0].tag == 0);
    OA_CHECK(active->made[0].span == 0);
    OA_CHECK(active->queued == 1);
    OA_CHECK(active->wait_delay == 1);

    prepare(unit);
    order = {};
    set_stage(unit, 0x80);
    answer_within(0);
    order.phase = 4;
    OA_CHECK(repair(unit, order, 0, draw) == 7);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    set_stage(unit, 5);
    active->script_id = 0;
    OA_CHECK(repair(unit, order, 0, draw) == 8);
    OA_CHECK(active->destroyed == 1);
    OA_CHECK(active->queued == 0);

    prepare(unit);
    order = {};
    answer_within(1);
    OA_CHECK(repair(unit, order, 0, draw) == 5);
    OA_CHECK(active->withins[0].mode == 1);
    OA_CHECK(active->withins[0].span == 3);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_Move_FormationStandby") == 0);
    OA_CHECK(active->made[0].span == -2);
    OA_CHECK(active->made[0].tag == 0);
    OA_CHECK(active->queued == 1);

    prepare(unit);
    order = {};
    answer_within(1);
    active->script_id = 0;
    OA_CHECK(repair(unit, order, 0, draw) == 7);
    OA_CHECK(active->destroyed == 1);

    prepare(unit);
    order = {};
    unit.motion = 0;
    answer_within(0);
    OA_CHECK(repair(unit, order, 0, draw) == 7);

    prepare(unit);
    order = {};
    answer_within(0);
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 1);
    OA_CHECK(order.goal_x == 0);
    OA_CHECK(order.goal_y == 40);
    OA_CHECK(order.goal_z == 0);
    OA_CHECK(order.heading_seed == 16807);
    OA_CHECK(order.tag == 1);
    OA_CHECK(active->prepare_fourth == 1);
    OA_CHECK(std::strcmp(active->calls, "wFp") == 0);

    prepare(unit);
    order = {};
    order.phase = 1;
    order.flags = 1;
    answer_within(0);
    active->motion_answer = 10;
    OA_CHECK(repair(unit, order, 0, draw) == 1);
    OA_CHECK(active->move_n == 0);
    active->motion_answer = 11;
    unit.heading = 0;
    unit.pos_x = 30;
    unit.pos_z = 10000000;
    active->null_move = true;
    OA_CHECK(repair(unit, order, 0, draw) == 1);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(active->moves[0].x == 30);
    OA_CHECK(active->moves[0].z == 10000000 - 0x200000);
    OA_CHECK(active->moves[0].y == 40);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    answer_within(0);
    active->hit_on = 0;
    active->definition.capability_flags = OA_KINGDOMS_CAP_CAN_TRANSPORT;
    active->heights[0] = 1;
    active->heights[1] = 9;
    active->height_n = 2;
    game->sea_level = 3;
    OA_CHECK(repair(unit, order, 0, draw) == 1);
    OA_CHECK(active->start_n == 2);
    OA_CHECK(std::strcmp(active->starts[0], "EndTransport") == 0);
    OA_CHECK(std::strcmp(active->starts[1], "BeginLanding") == 0);
    OA_CHECK(std::strcmp(active->notified, "BeginLanding") == 0);
    OA_CHECK(active->height == 6);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->activity_a == 1 && active->activity_b == 0);
    OA_CHECK(active->height_i == 2);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    order.goal_x = 80;
    order.goal_z = 90;
    answer_within(0);
    unit.pos_x = 0;
    unit.pos_z = 0;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    draw = 1;
    active->hit_on = 12;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->probe_n == 13);
    OA_CHECK(active->probes[1].x == -2097152);
    OA_CHECK(active->probes[1].z == 1048576);
    OA_CHECK(active->probes[12].x == 4194304);
    OA_CHECK(active->probes[12].z == -11534336);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->moves[0].x == 4194304);
    OA_CHECK(active->moves[0].z == -11534336);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    order.heading_seed = 0;
    order.goal_z = 50;
    answer_within(0);
    unit.heading = 0;
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->probe_n == 13);
    OA_CHECK(active->hold == 0x40);
    OA_CHECK(order.flags == 0x701);
    OA_CHECK(order.heading_seed == 0);
    OA_CHECK(active->moves[0].x == 0);
    OA_CHECK(active->moves[0].z == 50 - 0x00a00000);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    order.heading_seed = 0;
    order.goal_z = 50;
    answer_within(0);
    draw = 1;
    // Bit 0x200 cancels before the search. 0x100 still steps the seed.
    OA_CHECK(repair(unit, order, 0x100, draw) == 2);
    OA_CHECK(order.heading_seed == static_cast<int32_t>(0xffffaaabu));
    OA_CHECK(order.flags == 0x701);
    OA_CHECK(active->hold == 0x40);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.heading_seed = 0;
    answer_within(0);
    draw = 1;
    OA_CHECK(repair(unit, order, 0x400, draw) == 2);
    OA_CHECK(order.heading_seed == static_cast<int32_t>(0xffffaaabu));

    prepare(unit);
    order = {};
    order.phase = 3;
    answer_within(0);
    OA_CHECK(repair(unit, order, 0, draw) == 7);
    OA_CHECK(repair(unit, order, 0x100, draw) == 5);
    OA_CHECK(active->motion_code == 1);

    prepare(unit);
    order = {};
    order.phase = 4;
    answer_within(0);
    OA_CHECK(repair(unit, order, 0, draw) == 7);
}

void check_air() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    VtolOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.phase = 0;
    set_stage(unit, 5);
    unit.footprint_x = 2;
    OA_CHECK(air(unit, order, draw) == 0);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_StepOutStandby") == 0);
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(active->made[0].heading_seed == 144);

    prepare(unit);
    order = {};
    answer_within(1);
    OA_CHECK(air(unit, order, draw) == 0);
    OA_CHECK(active->withins[0].mode == 1);
    OA_CHECK(active->withins[0].span == 2);
    OA_CHECK(active->made[0].span == -1);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_Move_FormationStandby") == 0);

    prepare(unit);
    order = {};
    order.flags = 1;
    order.target = 2;
    target.pos_x = 0x00050000;
    target.pos_z = static_cast<int32_t>(0xfffe0000u);
    active->by_ref[2] = &target;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 1);
    OA_CHECK(active->signal_code == 3);
    OA_CHECK(order.flags == 0x21);
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(order.mark_x == 5);
    OA_CHECK(order.mark_z == -2);

    prepare(unit);
    order = {};
    order.phase = 1;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 1);
    active->builder = &target;
    active->queue_result = 1;
    OA_CHECK(air(unit, order, draw) == 3);
    OA_CHECK(order.flags == 0);
    OA_CHECK(order.phase == 0);
    OA_CHECK(active->queue_args[0] == 0);
    OA_CHECK(active->queue_args[1] == 0);
    OA_CHECK(active->queue_args[2] == 1);
    OA_CHECK(active->queue_args[3] == 0);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    order.goal_x = 5;
    order.goal_y = 6;
    order.goal_z = 7;
    unit.flags = 2;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 5);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_LANDIFCAN") == 0);
    OA_CHECK(active->made[0].goal_x == 5);
    OA_CHECK(active->made[0].goal_y == 6);
    OA_CHECK(active->made[0].goal_z == 7);
    OA_CHECK(active->made[0].span == 0);
    OA_CHECK(active->wait_n == 0);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.flags = 1;
    unit.flags = 2;
    active->script_id = 0;
    answer_within(0);
    draw = 1;
    OA_CHECK(air(unit, order, draw) == 2);
    OA_CHECK(active->destroyed == 1);
    OA_CHECK(order.flags == 0x21);
    OA_CHECK(order.phase == 1);
    OA_CHECK(active->wait_delay == 7);

    prepare(unit);
    order = {};
    order.phase = 2;
    unit.flags = 1;
    answer_within(0);
    draw = 1;
    OA_CHECK(air(unit, order, draw) == 2);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(active->wait_delay == 7);

    prepare(unit);
    order = {};
    order.phase = 3;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 7);
}

void check_standby() {
    KingdomsUnit unit{};
    VtolOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    set_stage(unit, 5);
    order.phase = 0;
    answer_within(1);
    answer_within(1);
    OA_CHECK(standby(unit, order, draw) == 1);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.phase = 1;
    order.script_flags = 0x04000000u;
    set_stage(unit, 5);
    unit.footprint_x = 2;
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_StepOutStandby") == 0);

    prepare(unit);
    order = {};
    order.phase = 1;
    set_stage(unit, 5);
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_StepOut") == 0);

    prepare(unit);
    order = {};
    order.span = 0;
    order.script_flags = 1u << 26;
    active->point = WorldPos{11, 22, 33};
    OA_CHECK(standby(unit, order, draw) == 1);
    OA_CHECK(active->within_i == 0);
    OA_CHECK(active->span_third == 1);
    OA_CHECK(active->span_fourth == 1);
    OA_CHECK(order.goal_x == 11 && order.goal_y == 22 && order.goal_z == 33);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.phase = 1;
    order.span = 4;
    order.goal_x = 0;
    order.goal_z = 0;
    unit.footprint_x = 0;
    unit.footprint_z = 0;
    answer_within(1);
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(active->withins[0].mode == 0);
    OA_CHECK(active->withins[0].span == 4);
    OA_CHECK(active->within_i == 1);
    OA_CHECK(active->clear_code == 3);
    OA_CHECK(active->hold == 0x10);
    OA_CHECK(active->wait_delay == 12);
    OA_CHECK(active->null_apply == 0);

    prepare(unit);
    order = {};
    order.span = -3;
    answer_within(0);
    OA_CHECK(standby(unit, order, draw) == 5);
    OA_CHECK(active->withins[0].mode == 1);
    OA_CHECK(active->withins[0].span == 3);
    OA_CHECK(active->squad_n == 0);

    prepare(unit);
    order = {};
    order.span = 3;
    order.script_flags = 0x04000000u;
    answer_within(0);
    active->squad[0] = 0;
    OA_CHECK(standby(unit, order, draw) == 5);
    OA_CHECK(active->squad_n == 1);

    prepare(unit);
    order = {};
    order.span = 3;
    order.script_flags = 0x04000000u;
    answer_within(0);
    active->squad[0] = 1;
    active->squad[1] = 1;
    active->builder = &unit;
    active->queue_result = 1;
    OA_CHECK(standby(unit, order, draw) == 3);
    OA_CHECK(active->squad_n == 2);
    OA_CHECK(order.flags == 0);
    OA_CHECK(order.phase == 0);

    prepare(unit);
    order = {};
    order.flags = 1;
    order.span = 3;
    order.script_flags = 0x04000000u;
    unit.heading = 0xfb27;
    unit.pos_x = 1000;
    unit.pos_y = 7;
    unit.pos_z = 5000;
    answer_within(0);
    active->squad[0] = 1;
    active->squad[1] = 1;
    active->queue_result = 0;
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(active->hold == 0x40);
    OA_CHECK(order.flags == 0x701);
    OA_CHECK(active->moves[0].x == 1000);
    OA_CHECK(active->moves[0].y == 7);
    OA_CHECK(active->moves[0].z == 5000 - 27262976);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.span = 0;
    OA_CHECK(standby(unit, order, draw) == 7);
}

void arm_credit(KingdomsUnit& unit, KingdomsUnit& credit) {
    unit.flags = k_alive | 0x20u | 0x20000u;
    unit.credit_unit = 2;
    unit.seat = 1;
    unit.build_remaining = std::numeric_limits<float>::quiet_NaN();
    credit = {};
    credit.flags = k_alive;
    credit.seat = 2;
    credit.type_index = 4;
    credit.pos_x = 3 << 16;
    credit.pos_z = 4 << 16;
    credit.build_remaining = std::numeric_limits<float>::quiet_NaN();
    active->by_ref[2] = &credit;
    active->seat.index = 0;
    active->other.index = 0;
    active->seat.allied[0] = 0;
    active->seat_by_ref[1] = &active->seat;
    active->seat_by_ref[2] = &active->other;
    active->definition.capability_flags = OA_KINGDOMS_CAP_WEAPON1;
    active->definition.maneuver_leash = 10;
    active->definition.no_target = 9;
    active->definition.bad_target_primary = 8;
    active->definition.weapon_1 = 5;
    active->weapon.behavior = 3;
    active->weapon.range = 5;
    active->weapon.flags = 0;
    set_occupy(unit, 0);
}

void check_formation() {
    KingdomsUnit unit{};
    KingdomsUnit credit{};
    VtolOrder order{};
    uint32_t draw = 1;

    prepare(unit);
    order = {};
    active->point = WorldPos{-46341, -46341, -46341};
    answer_within(1);
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK((order.script_flags & formation_script) == 0);
    OA_CHECK(active->made[0].span == -2);
    OA_CHECK(std::strcmp(active->script_name, "VTOL_Move_Formation") == 0);
    OA_CHECK(active->within_i == 1);

    prepare(unit);
    order = {};
    active->point = WorldPos{-65536, 0, 0};
    answer_within(1);
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK(order.script_flags == 0x08000000u);
    OA_CHECK(active->released == 0);

    prepare(unit);
    order = {};
    order.script_flags = 0x08000000u;
    active->point = WorldPos{-65536, 0, 0};
    answer_within(1);
    draw = 4;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->released == 1);
    OA_CHECK(active->cleared == 1);
    OA_CHECK(active->queued == 0);

    prepare(unit);
    order = {};
    answer_within(0);
    answer_within(1);
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->withins[1].mode == 0 && active->withins[1].span == 4);
    OA_CHECK(active->made[0].span == 4);

    prepare(unit);
    order = {};
    order.script_flags = 0x08000000u;
    answer_within(0);
    answer_within(0);
    draw = 10;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(order.script_flags == 0);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.phase = 1;
    order.flags = 1;
    order.goal_x = 0;
    order.goal_z = 0;
    answer_within(0);
    answer_within(0);
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(active->clear_code == 3);
    OA_CHECK(active->hold == 112);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->wait_delay == 14);
    OA_CHECK(std::strcmp(active->calls, "wwvMOPW") == 0);

    prepare(unit);
    order = {};
    order.phase = 2;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0x700, draw) == 1);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.tag = 0;
    order.flags = 1;
    answer_within(0);
    answer_within(0);
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->wait_delay == 12);
    OA_CHECK(std::strchr(active->calls, 'b') == nullptr);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.tag = 1;
    order.goal_x = 9 << 16;
    order.goal_z = 8 << 16;
    answer_within(0);
    answer_within(0);
    arm_credit(unit, credit);
    active->larger = 13;
    active->choose_id = 6;
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.phase == 0);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->choose_command == 3);
    OA_CHECK(active->choose_subject == &credit);
    OA_CHECK(active->made[0].tag == 1);
    OA_CHECK(active->made[0].span == 10);
    OA_CHECK(active->made[0].heading_seed == 0);
    OA_CHECK(active->made[0].mark_x == 9);
    OA_CHECK(active->made[0].mark_z == 8);
    OA_CHECK(active->queued == 1);
    OA_CHECK(std::strstr(active->calls, "hPK") != nullptr);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.tag = 1;
    order.flags = 1;
    answer_within(0);
    answer_within(0);
    arm_credit(unit, credit);
    active->larger = 14;
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(order.flags == 0x700);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.tag = -1;
    unit.flags = k_alive | 0x20u;
    unit.pos_x = 6 << 16;
    unit.pos_z = 7 << 16;
    answer_within(0);
    answer_within(0);
    active->builder = &credit;
    active->definition.maneuver_leash = 10;
    active->choose_id = 6;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.phase == 5);
    OA_CHECK(order.mark_x == 6);
    OA_CHECK(order.mark_z == 7);
    OA_CHECK(active->made[0].mark_x == 6);
    OA_CHECK(active->made[0].mark_z == 7);
    OA_CHECK(active->made[0].span == 10);
    OA_CHECK(std::strchr(active->calls, 'L') == nullptr);

    prepare(unit);
    order = {};
    order.phase = 2;
    order.tag = 1;
    order.flags = 1;
    answer_within(0);
    answer_within(0);
    arm_credit(unit, credit);
    active->definition.weapon_1 = 0;
    active->engage_answer = 1;
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    order.phase = 3;
    order.blocked = 1;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 5);

    prepare(unit);
    order = {};
    order.phase = 3;
    order.blocked = 0;
    order.flags = 1;
    answer_within(0);
    answer_within(0);
    active->null_move = true;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(order.flags == 0x700);
    OA_CHECK(active->clear_code == 3);

    prepare(unit);
    order = {};
    order.phase = 4;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 5);
    OA_CHECK(active->move_n == 0);
    OA_CHECK(std::strchr(active->calls, 'h') == nullptr);

    prepare(unit);
    order = {};
    order.phase = 5;
    answer_within(0);
    answer_within(0);
    active->definition.maneuver_leash = 3;
    unit.pos_x = 1 << 16;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.phase == 0);
    OA_CHECK(std::strchr(active->calls, 'h') == nullptr);

    prepare(unit);
    order = {};
    order.phase = 5;
    answer_within(0);
    answer_within(0);
    active->definition.maneuver_leash = 2;
    unit.pos_x = 1 << 16;
    active->choose_id = 0;
    OA_CHECK(formation(unit, order, 0, draw) == 7);
    OA_CHECK(active->choose_command == 2);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    order.phase = 5;
    answer_within(0);
    answer_within(0);
    active->definition.maneuver_leash = 5;
    unit.pos_x = 3 << 16;
    unit.pos_z = 4 << 16;
    unit.pos_y = 15;
    active->choose_id = 4;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.phase == 0);
    OA_CHECK(active->made[0].heading_seed == 1);
    OA_CHECK(active->made[0].tag == 1);
    OA_CHECK(active->made[0].span == 0);
    OA_CHECK(active->made[0].goal_x == 0);
    OA_CHECK(active->made[0].goal_y == 15);
    OA_CHECK(active->made[0].goal_z == 0);
    OA_CHECK(active->choose_command == 2);

    prepare(unit);
    order = {};
    order.phase = 6;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 7);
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

void check_abort() {
    KingdomsUnit unit{};
    VtolOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.phase = 2;
    answer_within(0);
    active->hit_on = 0;
    active->null_move = true;
    active->heights[0] = 10;
    active->heights[1] = 10;
    active->height_n = 2;
    expect_abort([&] { repair(unit, order, 0, draw); });

    prepare(unit);
    order = {};
    answer_within(0);
    active->hooks.definition_of = nullptr;
    expect_abort([&] { repair(unit, order, 0, draw); });

    prepare(unit);
    set_stage(unit, 5);
    active->null_order = true;
    expect_abort([&] { repair(unit, order, 0, draw); });
}

} // namespace

int main() {
    using oa::kingdoms::sim::orders::vtol_formation_not_implemented;
    static KingdomsGame match{};
    static World world{};
    game = &match;
    active = &world;
    bind(world);
    std::printf("not implemented %zu\n", vtol_formation_not_implemented.size());
    for (const std::string_view name : vtol_formation_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(vtol_formation_not_implemented.size() == 0);
    check_repair();
    check_air();
    check_standby();
    check_formation();
    check_abort();
    return oa::test::check_exit_status();
}

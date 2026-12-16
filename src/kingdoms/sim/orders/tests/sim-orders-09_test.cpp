// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL repair, air-step, and formation move orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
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
using oa::kingdoms::sim::map::FlyingGoal;
using oa::kingdoms::sim::orders::OrderDraft;
using oa::kingdoms::sim::orders::VtolFormationHooks;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::WorldPos;
using oa::kingdoms::sim::orders::sim_order_vtol_get_repaired;
using oa::kingdoms::sim::orders::sim_order_vtol_move_formation_standby;
using oa::kingdoms::sim::orders::sim_order_vtol_standby_and_vtol_move_formation;
using oa::kingdoms::sim::orders::sim_step_vtol_air_order;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr int32_t k_edge = 0x00c00000;
constexpr int32_t k_reach = 0x03200000;

struct Within {
    int32_t mode{};
    int32_t span{};
    int32_t answer{};
};

struct World {
    VtolFormationHooks hooks{};
    KingdomsUnit* actor{};
    KingdomsOrder* waited{};
    KingdomsOrder* moving{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    KingdomsPlayer seat{};
    KingdomsPlayer other{};
    KingdomsUnit* by_ref[4]{};
    KingdomsPlayer* seat_by_ref[4]{};
    KingdomsOrder made[8]{};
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
    KingdomsOrder* prepared{};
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
    const uint32_t* draw_state{};
    uint32_t draw_at_lookup{};
    KingdomsUnitDef credit_definition{};
    uint32_t excluded_mask{};
    uint32_t bad_mask{};
    int selections{};
    WorldPos point{};
    int32_t span_third = -1;
    int32_t span_fourth = -1;
    uint32_t heading_answer = 0;
    WorldPos heading_from{};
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
    std::string_view script_name{};
};

World* active = nullptr;
KingdomsGame* game = nullptr;

void note(char code) {
    if (active->call_n < static_cast<int>(sizeof active->calls) - 1)
        active->calls[active->call_n++] = code;
    active->calls[active->call_n] = '\0';
}

FlyingGoal* token() {
    static FlyingGoal storage{};
    return &storage;
}

uint32_t heading_between(void*, const WorldPos& from, const WorldPos& to) {
    note('H');
    active->heading_from = from;
    active->heading_to = to;
    return active->heading_answer;
}

uint8_t script_id_of(void* context, const char* name) {
    OA_CHECK(context == active);
    note('N');
    active->script_name = name;
    if (active->draw_state != nullptr)
        active->draw_at_lookup = *active->draw_state;
    return active->script_id;
}

KingdomsOrder* make_order(void*, const OrderDraft& draft) {
    note('K');
    if (active->null_order || active->made_count >= 8)
        return nullptr;
    KingdomsOrder& order = active->made[active->made_count++];
    order = {};
    order.kind = draft.script_id;
    order.count = draft.heading_seed;
    order.extra = draft.tag;
    order.limit = draft.span;
    if (draft.goal != nullptr) {
        order.pos_x = draft.goal->x;
        order.pos_y = draft.goal->y;
        order.pos_z = draft.goal->z;
    }
    return &order;
}

void queue_order(void*, KingdomsUnit& unit, KingdomsOrder& order) {
    OA_CHECK(active->made_count > 0 && &order == &active->made[active->made_count - 1]);
    OA_CHECK(&unit == active->actor);
    note('Q');
    ++active->queued;
}

void destroy_order(void*, KingdomsOrder&) {
    note('D');
    ++active->destroyed;
}

void wait_order(void*, KingdomsOrder& order, int32_t delay) {
    active->waited = &order;
    note('W');
    active->wait_delay = delay;
    ++active->wait_n;
}

FlyingGoal* make_move(void*, const WorldPos& position, KingdomsOrder& order) {
    active->moving = &order;
    note('M');
    if (active->move_n < 16)
        active->moves[active->move_n++] = position;
    if (active->null_move)
        return nullptr;
    return token();
}

void mark_hold(void*, FlyingGoal& move, uint16_t hold) {
    OA_CHECK(&move == token());
    note('O');
    active->hold = hold;
    ++active->hold_n;
}

void mark_height(void*, FlyingGoal&, int32_t height) {
    note('I');
    active->height = height;
}

void apply_move(void*, KingdomsOrder& order, FlyingGoal* move) {
    OA_CHECK(move == nullptr || (move == token() && &order == active->moving));
    note('P');
    ++active->apply_n;
    if (move == nullptr)
        ++active->null_apply;
}

KingdomsUnit* unit_from_ref(void*, uint32_t ref) {
    note('U');
    if (ref >= 4)
        return nullptr;
    return active->by_ref[ref];
}

const KingdomsUnitDef* definition_of(void*, const KingdomsUnit&) {
    note('F');
    return &active->definition;
}

KingdomsPlayer* player_from_ref(void*, uint32_t ref) {
    note('S');
    if (ref >= 4)
        return nullptr;
    return active->seat_by_ref[ref];
}

const KingdomsWeapon* weapon_from_ref(void*, uint32_t) {
    note('G');
    return &active->weapon;
}

int32_t category_bit(void*, uint32_t, uint16_t) {
    note('C');
    return active->category;
}

uint32_t selected_weapon(void*, KingdomsUnit&) {
    note('L');
    return 0;
}

int32_t engage(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    note('E');
    return active->engage_answer;
}

uint8_t behavior_range(void*, const KingdomsWeapon&) {
    return active->behavior_range;
}

uint8_t behavior_stone(void*, const KingdomsWeapon&) {
    return active->behavior_stone;
}

uint8_t behavior_freeze(void*, const KingdomsWeapon&) {
    return active->behavior_freeze;
}

int32_t weapon_accepts(void*, const KingdomsWeapon&, KingdomsUnit&) {
    note('Y');
    return active->accepts;
}

int32_t landing_clear(void*, KingdomsUnit& unit, const WorldPos& position) {
    OA_CHECK(&unit == active->actor);
    note('R');
    if (active->probe_n < 16)
        active->probes[active->probe_n] = position;
    const int index = active->probe_n++;
    return index == active->hit_on ? 1 : 0;
}

int32_t terrain_height(void*, const WorldPos&) {
    note('T');
    if (active->height_i < active->height_n)
        return active->heights[active->height_i++];
    return 0;
}

int32_t motion_state(void*, KingdomsUnit&) {
    note('m');
    return active->motion_answer;
}

void motion_command(void*, KingdomsUnit& unit, int32_t code) {
    OA_CHECK(&unit == active->actor);
    note('c');
    active->motion_code = code;
}

void signal_weapons(void*, KingdomsUnit&, int32_t code) {
    note('g');
    active->signal_code = code;
}

void clear_weapons(void*, KingdomsUnit& unit, int32_t code) {
    OA_CHECK(&unit == active->actor);
    note('v');
    active->clear_code = code;
}

void start_script(void*, uint32_t, const char* name, int32_t, int32_t) {
    note('s');
    if (active->start_n < 4)
        active->starts[active->start_n++] = name;
}

void notify_script(void*, KingdomsUnit&, const char* name) {
    note('n');
    active->notified = name;
}

void report_activity(void*, KingdomsUnit&, int32_t first, int32_t second) {
    note('y');
    active->activity_a = first;
    active->activity_b = second;
}

void prepare_flight(
    void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
) {
    OA_CHECK(&unit == active->actor && third == 0);
    active->prepared = &order;
    note('p');
    active->prepare_fourth = fourth;
    ++active->prepare_n;
}

int32_t within_span(void*, KingdomsUnit& unit, int32_t mode, int32_t span) {
    OA_CHECK(&unit == active->actor);
    note('w');
    const int index = active->within_i++;
    if (index < active->within_n) {
        active->withins[index].mode = mode;
        active->withins[index].span = span;
        return active->withins[index].answer;
    }
    return 0;
}

WorldPos* span_point(void*, WorldPos& out, KingdomsUnit& unit, int32_t third, int32_t fourth) {
    OA_CHECK(&unit == active->actor);
    note('f');
    active->span_third = third;
    active->span_fourth = fourth;
    out = active->point;
    return &out;
}

KingdomsUnit* pick_builder(void*, KingdomsUnit& unit) {
    OA_CHECK(&unit == active->actor);
    note('b');
    return active->builder;
}

int32_t queue_chosen(
    void*,
    KingdomsUnit& unit,
    KingdomsUnit& builder,
    int32_t third,
    int32_t fourth,
    int32_t fifth,
    int32_t sixth
) {
    OA_CHECK(&unit == active->actor);
    OA_CHECK(&builder == active->builder);
    note('q');
    active->queue_args[0] = third;
    active->queue_args[1] = fourth;
    active->queue_args[2] = fifth;
    active->queue_args[3] = sixth;
    return active->queue_result;
}

uint8_t choose_script(
    void*, int32_t command, KingdomsUnit&, KingdomsUnit* subject, const WorldPos*, int32_t
) {
    note('h');
    active->choose_command = command;
    active->choose_subject = subject;
    return active->choose_id;
}

int32_t squad_first(void*, uint32_t seat, uint32_t squad) {
    OA_CHECK(seat == active->actor->seat);
    OA_CHECK(squad == active->actor->squad_index);
    note('1');
    ++active->squad_n;
    return active->squad[0];
}

int32_t squad_second(void*, uint32_t seat, uint32_t squad) {
    OA_CHECK(seat == active->actor->seat);
    OA_CHECK(squad == active->actor->squad_index);
    note('2');
    ++active->squad_n;
    return active->squad[1];
}

int32_t squad_third(void*, uint32_t seat, uint32_t squad) {
    OA_CHECK(seat == active->actor->seat && squad == active->actor->squad_index);
    note('3');
    ++active->squad_n;
    return active->squad[2];
}

int32_t squad_fourth(void*, uint32_t seat, uint32_t squad) {
    OA_CHECK(seat == active->actor->seat && squad == active->actor->squad_index);
    note('4');
    ++active->squad_n;
    return active->squad[3];
}

void release_formation(void*, KingdomsUnit&) {
    note('r');
    ++active->released;
}

void clear_hold(void*, KingdomsUnit&, int32_t) {
    note('z');
    ++active->cleared;
}

void bind(World& world) {
    VtolFormationHooks& hooks = world.hooks;
    hooks.context = &world;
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
    hooks.credit_at = [](void* context, uint32_t slot) {
        OA_CHECK(slot == 2);
        return unit_from_ref(context, slot);
    };
    hooks.definition_of = definition_of;
    hooks.player_from_ref = player_from_ref;
    hooks.weapon_from_ref = weapon_from_ref;
    hooks.category_bit = category_bit;
    hooks.selected_weapon = selected_weapon;
    hooks.engage = engage;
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
    *active = World{};
    bind(*active);
    active->actor = &unit;
    active->definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    unit = {};
    unit.motion = 1;
    unit.pos_y = 40;
    game->altitude_limit = 1;
    game->sea_level = 0;
    game->screen_div_x = 0;
    game->screen_div_y = 0;
}

void answer_within(int32_t answer) {
    const int index = active->within_n++;
    active->withins[index].answer = answer;
}

int32_t repair(KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, uint32_t& draw) {
    return sim_order_vtol_get_repaired(unit, order, flags, *game, draw, active->hooks);
}

int32_t air(KingdomsUnit& unit, KingdomsOrder& order, uint32_t& draw) {
    return sim_step_vtol_air_order(unit, order, 0, *game, draw, active->hooks);
}

int32_t standby(KingdomsUnit& unit, KingdomsOrder& order, uint32_t& draw) {
    return sim_order_vtol_standby_and_vtol_move_formation(
        unit, order, 0, *game, draw, active->hooks
    );
}

int32_t formation(KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, uint32_t& draw) {
    return sim_order_vtol_move_formation_standby(unit, order, flags, *game, draw, active->hooks);
}

/// Compare all 114 bytes, including fields the step must leave alone.
void check_order(const KingdomsOrder& order, const KingdomsOrder& expected) {
    OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
}

void check_repair() {
    KingdomsUnit unit{};
    KingdomsOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.next = 1;
    game->altitude_limit = 0;
    OA_CHECK(repair(unit, order, 0, draw) == 5);

    prepare(unit);
    order = {};
    game->altitude_limit = 0;
    OA_CHECK(repair(unit, order, 0x200, draw) == 5);

    prepare(unit);
    order = {};
    order.pieces = 1;
    unit.pos_x = k_edge;
    unit.pos_z = k_edge;
    unit.pos_y = 40;
    game->altitude_limit = 0;
    game->screen_div_x = 0x10c0;
    game->screen_div_y = 0x10c0;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(order.pieces == 0x701);
    OA_CHECK(active->hold == 0x80);
    OA_CHECK(active->moves[0].x == k_edge);
    OA_CHECK(active->moves[0].z == k_edge - k_reach);
    OA_CHECK(active->moves[0].y == 40);

    prepare(unit);
    order = {};
    unit.pos_x = 0;
    unit.pos_z = 9;
    game->altitude_limit = 0;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->heading_to.x == k_edge);
    OA_CHECK(active->heading_to.z == k_edge);
    OA_CHECK(active->moves[0].x == 0);
    OA_CHECK(active->moves[0].z == 9 - k_reach);

    prepare(unit);
    order = {};
    unit.pos_x = 2000000000;
    unit.pos_z = 2000000000;
    game->altitude_limit = 0;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->heading_to.x == -12582912);
    OA_CHECK(active->heading_to.z == -12582912);

    prepare(unit);
    order = {};
    game->altitude_limit = 0;
    unit.pos_z = std::numeric_limits<int32_t>::min();
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->moves[0].z == 2095054848);
    OA_CHECK(active->moves[0].y == 40);
    OA_CHECK(std::strcmp(active->calls, "HMOP") == 0);

    prepare(unit);
    order = {};
    unit.stage = 5;
    unit.footprint_x = 2;
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 0);
    OA_CHECK(active->script_name == "VTOL_StepOut");
    OA_CHECK(active->made[0].count == 144);
    OA_CHECK(active->made[0].extra == 0);
    OA_CHECK(active->made[0].limit == 0);
    OA_CHECK(active->queued == 1);
    OA_CHECK(active->wait_delay == 1);

    prepare(unit);
    order = {};
    unit.stage = 5;
    unit.footprint_x = 2;
    draw = 3;
    active->draw_state = &draw;
    OA_CHECK(repair(unit, order, 0, draw) == 0);
    OA_CHECK(active->draw_at_lookup == 50421);
    OA_CHECK(draw == 50421);
    OA_CHECK(std::strcmp(active->calls, "NKQW") == 0);
    OA_CHECK(active->script_name == "VTOL_StepOut");
    check_order(active->made[0], KingdomsOrder{.kind = 1, .count = 128});
    OA_CHECK(active->waited == &order && active->wait_delay == 1);
    check_order(order, KingdomsOrder{});

    prepare(unit);
    order = {};
    unit.stage = -128;
    answer_within(0);
    order.state = 4;
    OA_CHECK(repair(unit, order, 0, draw) == 7);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    unit.stage = 5;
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
    OA_CHECK(active->script_name == "VTOL_Move_FormationStandby");
    OA_CHECK(active->made[0].limit == -2);
    OA_CHECK(active->made[0].extra == 0);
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
    OA_CHECK(order.pos_x == 0);
    OA_CHECK(order.pos_y == 40);
    OA_CHECK(order.pos_z == 0);
    OA_CHECK(order.count == 16807);
    OA_CHECK(order.extra == 1);
    OA_CHECK(active->prepare_fourth == 1);
    OA_CHECK(std::strcmp(active->calls, "wFp") == 0);

    prepare(unit);
    order = {};
    answer_within(0);
    draw = 5;
    OA_CHECK(repair(unit, order, 0, draw) == 1);
    OA_CHECK(draw == 84035);
    check_order(order, KingdomsOrder{.pos_y = 40, .count = 18499, .extra = 1});
    OA_CHECK(std::strcmp(active->calls, "wFp") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->prepared == &order && active->prepare_fourth == 1);

    prepare(unit);
    order = {};
    order.state = 1;
    order.pieces = 1;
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
    OA_CHECK(order.pieces == 0x700);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(active->moves[0].x == 30);
    OA_CHECK(active->moves[0].z == 10000000 - 0x200000);
    OA_CHECK(active->moves[0].y == 40);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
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
    OA_CHECK(order.pieces == 0x700);
    OA_CHECK(active->activity_a == 1 && active->activity_b == 0);
    OA_CHECK(active->height_i == 2);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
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
    OA_CHECK(active->probes[3].x == 1048576 && active->probes[3].z == 4194304);
    OA_CHECK(active->probes[12].x == 4194304);
    OA_CHECK(active->probes[12].z == -11534336);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(order.pieces == 0x700);
    OA_CHECK(active->moves[0].x == 4194304);
    OA_CHECK(active->moves[0].z == -11534336);
    check_order(order, KingdomsOrder{.state = 2, .pieces = 0x700});

    // From state 5 both first offsets land on a footprint rounding boundary.
    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
    answer_within(0);
    active->hit_on = 1;
    draw = 5;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(draw == 0x542f26b5u);
    OA_CHECK(std::strcmp(active->calls, "wRRMP") == 0);
    OA_CHECK(active->moving == &order && active->null_apply == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->probes[0].x == 0 && active->probes[0].y == 40 && active->probes[0].z == 0);
    OA_CHECK(
        active->probes[1].x == 0 && active->probes[1].y == 40 && active->probes[1].z == -3145728
    );
    OA_CHECK(active->moves[0].x == 0 && active->moves[0].y == 40 && active->moves[0].z == -3145728);
    check_order(order, KingdomsOrder{.state = 2, .pieces = 0x700});

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
    order.count = 0;
    order.pos_z = 50;
    answer_within(0);
    unit.heading = 0;
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 2);
    OA_CHECK(active->probe_n == 13);
    OA_CHECK(active->hold == 0x40);
    OA_CHECK(order.pieces == 0x701);
    OA_CHECK(order.count == 0);
    OA_CHECK(active->moves[0].x == 0);
    OA_CHECK(active->moves[0].z == 50 - 0x00a00000);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
    order.count = 0;
    order.pos_z = 50;
    answer_within(0);
    draw = 1;
    // Bit 0x200 cancels before the search. 0x100 still steps the seed.
    OA_CHECK(repair(unit, order, 0x100, draw) == 2);
    OA_CHECK(order.count == static_cast<int32_t>(0xffffaaabu));
    OA_CHECK(order.pieces == 0x701);
    OA_CHECK(active->hold == 0x40);

    prepare(unit);
    order = {};
    order.state = 2;
    order.count = 0;
    answer_within(0);
    draw = 1;
    OA_CHECK(repair(unit, order, 0x400, draw) == 2);
    OA_CHECK(order.count == static_cast<int32_t>(0xffffaaabu));

    prepare(unit);
    order = {};
    order.state = 3;
    answer_within(0);
    draw = 1;
    OA_CHECK(repair(unit, order, 0, draw) == 8);
    OA_CHECK(std::strcmp(active->calls, "w") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    check_order(order, KingdomsOrder{.state = 3});

    prepare(unit);
    order = {};
    order.state = 3;
    answer_within(0);
    OA_CHECK(repair(unit, order, 1, draw) == 8);
    OA_CHECK(std::strcmp(active->calls, "w") == 0);
    check_order(order, KingdomsOrder{.state = 3});

    prepare(unit);
    order = {};
    order.state = 3;
    answer_within(0);
    OA_CHECK(repair(unit, order, 0x100, draw) == 5);
    OA_CHECK(std::strcmp(active->calls, "wc") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->motion_code == 1);
    check_order(order, KingdomsOrder{.state = 3});

    prepare(unit);
    order = {};
    order.state = 4;
    answer_within(0);
    OA_CHECK(repair(unit, order, 0, draw) == 7);
}

void check_air() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.state = 0;
    order.bound = 2;
    active->by_ref[2] = &target;
    unit.stage = 5;
    unit.footprint_x = 2;
    OA_CHECK(air(unit, order, draw) == 0);
    OA_CHECK(active->script_name == "VTOL_StepOutStandby");
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(active->made[0].count == 144);

    prepare(unit);
    order = {};
    answer_within(1);
    OA_CHECK(air(unit, order, draw) == 0);
    OA_CHECK(active->withins[0].mode == 1);
    OA_CHECK(active->withins[0].span == 2);
    OA_CHECK(active->made[0].limit == -1);
    OA_CHECK(active->script_name == "VTOL_Move_FormationStandby");

    prepare(unit);
    order = {};
    order.pieces = 1;
    order.bound = 2;
    target.pos_x = 0x00050000;
    target.pos_z = static_cast<int32_t>(0xfffe0000u);
    active->by_ref[2] = &target;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 1);
    OA_CHECK(active->signal_code == 3);
    OA_CHECK(order.pieces == 0x21);
    OA_CHECK(active->wait_delay == 1);
    OA_CHECK(order.mark_x == 5);
    OA_CHECK(order.mark_z == -2);

    prepare(unit);
    order = {};
    order.state = 1;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 1);

    prepare(unit);
    order = {};
    order.state = 1;
    order.pieces = 0x12345678;
    answer_within(0);
    active->builder = &target;
    active->queue_result = 1;
    OA_CHECK(air(unit, order, draw) == 3);
    check_order(order, KingdomsOrder{});
    OA_CHECK(std::strcmp(active->calls, "wbq") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 2);
    OA_CHECK(active->queue_args[0] == 0);
    OA_CHECK(active->queue_args[1] == 0);
    OA_CHECK(active->queue_args[2] == 1);
    OA_CHECK(active->queue_args[3] == 0);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
    order.pos_x = 5;
    order.pos_y = 6;
    order.pos_z = 7;
    unit.flags = 2;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 5);
    OA_CHECK(active->script_name == "VTOL_LANDIFCAN");
    OA_CHECK(active->made[0].pos_x == 5);
    OA_CHECK(active->made[0].pos_y == 6);
    OA_CHECK(active->made[0].pos_z == 7);
    OA_CHECK(active->made[0].limit == 0);
    OA_CHECK(active->wait_n == 0);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 1;
    unit.flags = 2;
    active->script_id = 0;
    answer_within(0);
    draw = 1;
    OA_CHECK(air(unit, order, draw) == 2);
    OA_CHECK(active->destroyed == 1);
    OA_CHECK(order.pieces == 0x21);
    OA_CHECK(order.state == 1);
    OA_CHECK(active->wait_delay == 7);

    prepare(unit);
    order = {};
    order.state = 2;
    answer_within(0);
    draw = 1;
    OA_CHECK(air(unit, order, draw) == 2);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(std::strcmp(active->calls, "wFW") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 2);
    OA_CHECK(active->waited == &order && active->wait_delay == 7);
    check_order(order, KingdomsOrder{.state = 1, .pieces = 0x20});

    prepare(unit);
    order = {};
    order.state = 3;
    answer_within(0);
    OA_CHECK(air(unit, order, draw) == 7);
}

void check_standby() {
    KingdomsUnit unit{};
    KingdomsOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    unit.stage = 5;
    order.state = 0;
    answer_within(1);
    answer_within(1);
    OA_CHECK(standby(unit, order, draw) == 1);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.state = 1;
    order.marks = 0x04000000u;
    unit.stage = 5;
    unit.footprint_x = 2;
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(active->script_name == "VTOL_StepOutStandby");

    prepare(unit);
    order = {};
    order.state = 1;
    order.marks = 1;
    unit.stage = 5;
    draw = 1;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(std::strcmp(active->calls, "NKQW") == 0);
    OA_CHECK(active->waited == &order && active->wait_delay == 1);
    check_order(active->made[0], KingdomsOrder{.kind = 1, .count = 112});
    check_order(order, KingdomsOrder{.state = 1, .marks = 1});
    OA_CHECK(active->script_name == "VTOL_StepOut");

    prepare(unit);
    order = {};
    order.limit = 0;
    order.marks = 1u << 26;
    active->point = WorldPos{11, 22, 33};
    OA_CHECK(standby(unit, order, draw) == 1);
    OA_CHECK(active->within_i == 0);
    OA_CHECK(active->span_third == 1);
    OA_CHECK(active->span_fourth == 1);
    OA_CHECK(order.pos_x == 11 && order.pos_y == 22 && order.pos_z == 33);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.state = 1;
    order.limit = 4;
    order.pos_x = 0;
    order.pos_z = 0;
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
    order.limit = -3;
    answer_within(0);
    OA_CHECK(standby(unit, order, draw) == 5);
    OA_CHECK(active->withins[0].mode == 1);
    OA_CHECK(active->withins[0].span == 3);
    OA_CHECK(active->squad_n == 0);

    prepare(unit);
    order = {};
    order.limit = 3;
    order.marks = 0x04000000u;
    answer_within(0);
    active->squad[0] = 0;
    OA_CHECK(standby(unit, order, draw) == 5);
    OA_CHECK(active->squad_n == 1);

    prepare(unit);
    order = {};
    order.limit = 3;
    order.marks = 0x04000000u;
    answer_within(0);
    active->squad[0] = 1;
    active->squad[1] = 1;
    KingdomsUnit builder{};
    unit.seat = 2;
    unit.squad_index = 9;
    order.state = 1;
    order.pieces = 0x12345678;
    active->builder = &builder;
    active->queue_result = 1;
    OA_CHECK(standby(unit, order, draw) == 3);
    OA_CHECK(std::strcmp(active->calls, "w12bq") == 0);
    OA_CHECK(active->withins[0].mode == 0 && active->withins[0].span == 3);
    OA_CHECK(active->queue_args[0] == 0 && active->queue_args[1] == 0);
    OA_CHECK(active->queue_args[2] == 1 && active->queue_args[3] == 0);
    check_order(order, KingdomsOrder{.limit = 3, .marks = 0x04000000u});

    prepare(unit);
    order = {};
    order.pieces = 1;
    order.limit = 3;
    order.marks = 0x04000000u;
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
    OA_CHECK(order.pieces == 0x701);
    OA_CHECK(active->moves[0].x == 1000);
    OA_CHECK(active->moves[0].y == 7);
    OA_CHECK(active->moves[0].z == -27257976);

    // State 3 and this heading put the turn exactly on a sine sample boundary.
    prepare(unit);
    order = {};
    order.pieces = 1;
    order.limit = 3;
    order.marks = 0x04000000u;
    unit.seat = 2;
    unit.squad_index = 9;
    unit.heading = 0x153;
    unit.pos_x = 1000;
    unit.pos_y = 7;
    unit.pos_z = 5000;
    answer_within(0);
    active->squad[0] = 1;
    active->squad[1] = 1;
    draw = 3;
    OA_CHECK(standby(unit, order, draw) == 0);
    OA_CHECK(draw == 0x2227068du);
    OA_CHECK(std::strcmp(active->calls, "w12bMOP") == 0);
    OA_CHECK(active->moving == &order && active->null_apply == 0);
    OA_CHECK(active->withins[0].mode == 0 && active->withins[0].span == 3);
    OA_CHECK(active->hold == 0x40);
    OA_CHECK(active->moves[0].x == 1000);
    OA_CHECK(active->moves[0].y == 7);
    OA_CHECK(active->moves[0].z == -18869368);
    check_order(order, KingdomsOrder{.pieces = 0x701, .limit = 3, .marks = 0x04000000u});

    prepare(unit);
    order = {};
    order.state = 2;
    order.limit = 0;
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
}

// Reference cases, generated: set rxwkgzsnqp, 4 cases. Do not edit by hand.
enum RepairStepBuffer : int8_t {
    repair_step_unit,
    repair_step_order,
    repair_step_defn,
    repair_step_made,
    repair_step_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RepairStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RepairStepCase {
    RepairStepRef actor{};
    RepairStepRef current{};
    uint32_t caller{};
    int8_t unit_stage{};
    uint8_t order_phase{};
    int32_t order_y{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into repair_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into repair_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RepairStepCase repair_step_cases[] = {
    {{repair_step_unit, 0}, {repair_step_order, 0}, 0u, 4, 3u, 0, 8, false, 0, 0, 0, 0, 1},
    {{repair_step_unit, 0}, {repair_step_order, 0}, 256u, 4, 3u, 0, 5, false, 0, 0, 0, 1, 2},
    {{repair_step_unit, 0}, {repair_step_order, 0}, 0u, 4, 0u, 5, 1, true, 16807u, 0, 3, 3, 2},
    {{repair_step_unit, 0}, {repair_step_order, 0}, 0u, 4, 2u, 0, 1, false, 0, 3, 1, 5, 11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RepairStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RepairStepChange repair_step_changes[] = {
    {repair_step_order, 78, 0xa7},
    {repair_step_order, 79, 0x41},
    {repair_step_order, 82, 0x01},
    {repair_step_order, 7, 0x07},
};

enum RepairStepCalled : uint8_t {
    repair_step_calls_span,
    repair_step_calls_command,
    repair_step_calls_flight,
    repair_step_calls_land,
    repair_step_calls_start,
    repair_step_calls_notify,
    repair_step_calls_allocate,
    repair_step_calls_move,
    repair_step_calls_height,
    repair_step_calls_raise,
    repair_step_calls_apply,
    repair_step_calls_activity
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RepairStepCall {
    RepairStepCalled called{};
    uint8_t argument_count{};
    RepairStepRef arguments[4]{};
    RepairStepRef result{};
};

inline constexpr RepairStepCall repair_step_calls[] = {
    {repair_step_calls_span, 3, {{repair_step_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {repair_step_calls_span, 3, {{repair_step_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {repair_step_calls_command, 3, {{-1, 1}, {repair_step_unit, 0}, {-1, 1}}, {-1, 0}},
    {repair_step_calls_span, 3, {{repair_step_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {repair_step_calls_flight,
     4,
     {{repair_step_unit, 0}, {repair_step_order, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {repair_step_calls_span, 3, {{repair_step_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {repair_step_calls_land, 2, {{repair_step_unit, 0}, {repair_step_unit, 104}}, {-1, 1}},
    {repair_step_calls_start, 4, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {repair_step_calls_notify, 2, {{repair_step_unit, 0}, {-3, 0}}, {-1, 0}},
    {repair_step_calls_allocate, 1, {{-1, 54}}, {repair_step_made, 0}},
    {repair_step_calls_move,
     3,
     {{repair_step_made, 0}, {repair_step_order, 0}, {repair_step_unit, 104}},
     {repair_step_made, 0}},
    {repair_step_calls_height, 1, {{repair_step_unit, 104}}, {-1, 0}},
    {repair_step_calls_height, 1, {{repair_step_unit, 104}}, {-1, 0}},
    {repair_step_calls_raise, 2, {{repair_step_made, 0}, {-1, 0}}, {-1, 0}},
    {repair_step_calls_apply, 2, {{repair_step_order, 0}, {repair_step_made, 0}}, {-1, 0}},
    {repair_step_calls_activity, 3, {{repair_step_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rxwkgzsnqp.

// Reference cases, generated: set qtnpqgygxs, 2 cases. Do not edit by hand.
enum AirStepBuffer : int8_t { air_step_unit, air_step_order, air_step_defn, air_step_match };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AirStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AirStepCase {
    AirStepRef actor{};
    AirStepRef current{};
    uint32_t caller{};
    int8_t unit_stage{};
    uint8_t order_phase{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AirStepCase air_step_cases[] = {
    {{air_step_unit, 0}, {air_step_order, 0}, 0u, 4, 1u, 1, false, 0, 0, 0, 0, 2},
    {{air_step_unit, 0}, {air_step_order, 0}, 0u, 4, 2u, 2, true, 16807u, 0, 2, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AirStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AirStepChange air_step_changes[] = {
    {air_step_order, 5, 0x01},
    {air_step_order, 6, 0x20},
};

enum AirStepCalled : uint8_t { air_step_calls_span, air_step_calls_pick, air_step_calls_wait };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AirStepCall {
    AirStepCalled called{};
    uint8_t argument_count{};
    AirStepRef arguments[3]{};
    AirStepRef result{};
};

inline constexpr AirStepCall air_step_calls[] = {
    {air_step_calls_span, 3, {{air_step_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {air_step_calls_pick, 1, {{air_step_unit, 0}}, {-1, 0}},
    {air_step_calls_span, 3, {{air_step_unit, 0}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {air_step_calls_wait, 2, {{air_step_order, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases qtnpqgygxs.

// Reference cases, generated: set yhpwzqwxrg, 5 cases. Do not edit by hand.
enum StandbyStepBuffer : int8_t {
    standby_step_unit,
    standby_step_order,
    standby_step_defn,
    standby_step_made,
    standby_step_builder,
    standby_step_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StandbyStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StandbyStepCase {
    StandbyStepRef actor{};
    StandbyStepRef current{};
    uint32_t caller{};
    int8_t unit_stage{};
    uint8_t order_phase{};
    int32_t order_span{};
    uint32_t order_flags{};
    int32_t order_x{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into standby_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into standby_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StandbyStepCase standby_step_cases[] = {
    {{standby_step_unit, 0},
     {standby_step_order, 0},
     0u,
     4,
     1u,
     0,
     0u,
     524287,
     0,
     true,
     16807u,
     0,
     3,
     0,
     6},
    {{standby_step_unit, 0},
     {standby_step_order, 0},
     0u,
     4,
     1u,
     0,
     0u,
     524288,
     0,
     true,
     16807u,
     3,
     1,
     6,
     6},
    {{standby_step_unit, 0},
     {standby_step_order, 0},
     0u,
     4,
     1u,
     3,
     67108864u,
     0,
     3,
     false,
     0,
     4,
     1,
     12,
     6},
    {{standby_step_unit, 0},
     {standby_step_order, 0},
     0u,
     4,
     1u,
     3,
     67108864u,
     0,
     5,
     false,
     0,
     5,
     0,
     18,
     5},
    {{standby_step_unit, 0},
     {standby_step_order, 0},
     0u,
     4,
     1u,
     3,
     67108864u,
     0,
     3,
     false,
     0,
     5,
     1,
     23,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StandbyStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StandbyStepChange standby_step_changes[] = {
    {standby_step_order, 34, 0x00},
    {standby_step_order, 35, 0x00},
    {standby_step_order, 36, 0x00},
    {standby_step_order, 36, 0x10},
    {standby_step_order, 5, 0x00},
    {standby_step_order, 5, 0x00},
};

enum StandbyStepCalled : uint8_t {
    standby_step_calls_span,
    standby_step_calls_clear,
    standby_step_calls_allocate,
    standby_step_calls_move,
    standby_step_calls_hold,
    standby_step_calls_apply,
    standby_step_calls_wait,
    standby_step_calls_first,
    standby_step_calls_second,
    standby_step_calls_third,
    standby_step_calls_fourth,
    standby_step_calls_pick,
    standby_step_calls_chosen
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StandbyStepCall {
    StandbyStepCalled called{};
    uint8_t argument_count{};
    StandbyStepRef arguments[6]{};
    StandbyStepRef result{};
};

inline constexpr StandbyStepCall standby_step_calls[] = {
    {standby_step_calls_clear, 2, {{standby_step_unit, 0}, {-1, 3}}, {-1, 0}},
    {standby_step_calls_allocate, 1, {{-1, 54}}, {standby_step_made, 0}},
    {standby_step_calls_move,
     3,
     {{standby_step_made, 0}, {standby_step_order, 0}, {standby_step_order, 34}},
     {standby_step_made, 0}},
    {standby_step_calls_hold, 2, {{standby_step_made, 0}, {-1, 16}}, {-1, 0}},
    {standby_step_calls_apply, 2, {{standby_step_order, 0}, {standby_step_made, 0}}, {-1, 0}},
    {standby_step_calls_wait, 2, {{standby_step_order, 0}, {-1, 12}}, {-1, 0}},
    {standby_step_calls_clear, 2, {{standby_step_unit, 0}, {-1, 3}}, {-1, 0}},
    {standby_step_calls_allocate, 1, {{-1, 54}}, {standby_step_made, 0}},
    {standby_step_calls_move,
     3,
     {{standby_step_made, 0}, {standby_step_order, 0}, {standby_step_order, 34}},
     {standby_step_made, 0}},
    {standby_step_calls_hold, 2, {{standby_step_made, 0}, {-1, 16}}, {-1, 0}},
    {standby_step_calls_apply, 2, {{standby_step_order, 0}, {standby_step_made, 0}}, {-1, 0}},
    {standby_step_calls_wait, 2, {{standby_step_order, 0}, {-1, 12}}, {-1, 0}},
    {standby_step_calls_span, 3, {{standby_step_unit, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {standby_step_calls_first, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {standby_step_calls_second, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_third, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {standby_step_calls_pick, 1, {{standby_step_unit, 0}}, {standby_step_builder, 0}},
    {standby_step_calls_chosen,
     6,
     {{standby_step_unit, 0}, {standby_step_builder, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {standby_step_calls_span, 3, {{standby_step_unit, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {standby_step_calls_first, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {standby_step_calls_second, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_third, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_fourth, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_span, 3, {{standby_step_unit, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {standby_step_calls_first, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {standby_step_calls_second, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_third, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {standby_step_calls_fourth, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {standby_step_calls_pick, 1, {{standby_step_unit, 0}}, {standby_step_builder, 0}},
    {standby_step_calls_chosen,
     6,
     {{standby_step_unit, 0}, {standby_step_builder, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases yhpwzqwxrg.

// Reference cases, generated: set wpwmtgnyvn, 28 cases. Do not edit by hand.
enum EngagementBuffer : int8_t {
    engagement_unit,
    engagement_order,
    engagement_defn,
    engagement_credit,
    engagement_target,
    engagement_carrier,
    engagement_owner,
    engagement_other,
    engagement_excluded,
    engagement_bad,
    engagement_weapon,
    engagement_behavior,
    engagement_table,
    engagement_made,
    engagement_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EngagementRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EngagementCase {
    const char* name{};
    EngagementRef actor{};
    EngagementRef current{};
    uint32_t caller{};
    int8_t unit_stage{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_build{};
    EngagementRef unit_carrier{};
    uint8_t order_phase{};
    int32_t order_tag{};
    int32_t order_x{};
    int32_t order_z{};
    int16_t order_mx{};
    int16_t order_mz{};
    uint32_t defn_cap{};
    uint16_t defn_leash{};
    uint16_t credit_type{};
    int32_t credit_x{};
    int32_t credit_z{};
    uint32_t credit_flags{};
    /// Bit pattern.
    uint32_t credit_build{};
    uint32_t target_special{};
    uint32_t carrier_flags{};
    uint8_t owner_allied{};
    uint8_t other_seat{};
    uint32_t excluded_mask{};
    uint32_t bad_mask{};
    uint32_t weapon_flags{};
    int32_t weapon_reach{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into engagement_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into engagement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EngagementCase engagement_cases[] = {
    {"mark unit",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     0,
     6,
     0,
     16},
    {"mark goal",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     6,
     4,
     16,
     16},
    {"picked at 19",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16842784u,
     0x00000000u,
     {-1, 0},
     2u,
     1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     1245184,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     10,
     4,
     32,
     8},
    {"picked at 20",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16842784u,
     0x00000000u,
     {-1, 0},
     2u,
     1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     1310720,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     14,
     1,
     40,
     4},
    {"phase five at 6",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     458752,
     16908320u,
     0x00000000u,
     {-1, 0},
     5u,
     -1,
     655360,
     458752,
     11,
     7,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     15,
     1,
     44,
     2},
    {"phase five at 5",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     327680,
     458752,
     16908320u,
     0x00000000u,
     {-1, 0},
     5u,
     -1,
     655360,
     458752,
     11,
     7,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     16,
     2,
     46,
     6},
    {"credit inactive",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     1u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     18,
     1,
     52,
     4},
    {"credit held",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16781313u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     19,
     1,
     56,
     4},
    {"credit building",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x3f800000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     20,
     1,
     60,
     4},
    {"allied seat five",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     1u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     21,
     1,
     64,
     4},
    {"capability absent",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     0u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     22,
     1,
     68,
     4},
    {"inactive",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     131104u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     23,
     1,
     72,
     4},
    {"held",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16912416u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     24,
     1,
     76,
     4},
    {"building",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x3f800000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     25,
     1,
     80,
     4},
    {"carrier",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {engagement_carrier, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     26,
     1,
     84,
     4},
    {"airbase",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {engagement_carrier, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     67108864u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     27,
     6,
     88,
     16},
    {"excluded type",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     512u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     33,
     1,
     104,
     4},
    {"bad secondary type",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     512u,
     0u,
     5,
     2,
     true,
     16807u,
     34,
     1,
     108,
     5},
    {"stone immunity",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     2u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     35,
     1,
     113,
     9},
    {"freeze immunity",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     4u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     36,
     1,
     122,
     10},
    {"range restriction",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777216u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     37,
     1,
     132,
     11},
    {"air only",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     16384u,
     5,
     2,
     true,
     16807u,
     38,
     1,
     143,
     11},
    {"air match",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777218u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     16384u,
     5,
     4,
     false,
     0,
     39,
     6,
     154,
     16},
    {"air excluded",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777218u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     32768u,
     5,
     2,
     true,
     16807u,
     45,
     1,
     170,
     11},
    {"rejected",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     46,
     1,
     181,
     12},
    {"extend reach",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     1179648,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     4,
     false,
     0,
     47,
     6,
     193,
     19},
    {"withhold reach",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     -1,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     1179648,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     53,
     1,
     212,
     9},
    {"zero tag",
     {engagement_unit, 0},
     {engagement_order, 0},
     0u,
     4,
     393216,
     524288,
     16908320u,
     0x00000000u,
     {-1, 0},
     2u,
     0,
     655360,
     458752,
     11,
     13,
     32u,
     10u,
     9u,
     786432,
     458752,
     16777217u,
     0x00000000u,
     0u,
     0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     5,
     2,
     true,
     16807u,
     54,
     1,
     221,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EngagementChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EngagementChange engagement_changes[] = {
    {engagement_order, 5, 0x05},  {engagement_order, 46, 0x06}, {engagement_order, 48, 0x08},
    {engagement_made, 4, 0x06},   {engagement_made, 46, 0x06},  {engagement_made, 48, 0x08},
    {engagement_order, 5, 0x00},  {engagement_made, 4, 0x06},   {engagement_made, 46, 0x0a},
    {engagement_made, 48, 0x07},  {engagement_order, 5, 0x00},  {engagement_made, 4, 0x06},
    {engagement_made, 46, 0x0a},  {engagement_made, 48, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 5, 0x00},  {engagement_order, 5, 0x00},  {engagement_made, 4, 0x06},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 5, 0x05},  {engagement_order, 46, 0x06}, {engagement_order, 48, 0x08},
    {engagement_made, 4, 0x06},   {engagement_made, 46, 0x06},  {engagement_made, 48, 0x08},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},
    {engagement_order, 5, 0x05},  {engagement_order, 46, 0x06}, {engagement_order, 48, 0x08},
    {engagement_made, 4, 0x06},   {engagement_made, 46, 0x06},  {engagement_made, 48, 0x08},
    {engagement_order, 7, 0x07},  {engagement_order, 7, 0x07},  {engagement_order, 5, 0x05},
    {engagement_order, 46, 0x06}, {engagement_order, 48, 0x08}, {engagement_made, 4, 0x06},
    {engagement_made, 46, 0x06},  {engagement_made, 48, 0x08},  {engagement_order, 7, 0x07},
    {engagement_order, 7, 0x07},
};

enum EngagementCalled : uint8_t {
    engagement_calls_span,
    engagement_calls_pick,
    engagement_calls_select,
    engagement_calls_engage,
    engagement_calls_range,
    engagement_calls_stone,
    engagement_calls_freeze,
    engagement_calls_accept,
    engagement_calls_choose,
    engagement_calls_apply,
    engagement_calls_allocate,
    engagement_calls_make,
    engagement_calls_queue,
    engagement_calls_wait
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EngagementCall {
    EngagementCalled called{};
    uint8_t argument_count{};
    EngagementRef arguments[13]{};
    EngagementRef result{};
};

inline constexpr EngagementCall engagement_calls[] = {
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 1}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 1}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {engagement_credit, 0}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {engagement_credit, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 2}, {engagement_unit, 0}, {-1, 0}, {-2, 0}, {-1, 0}},
     {-1, 3141623}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {-1, 0},
      {-2, 0},
      {-1, 2},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 1}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 1}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 1}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 1}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 1}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_stone, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_freeze, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 0}},
    {engagement_calls_accept, 2, {{engagement_weapon, 0}, {engagement_credit, 0}}, {-1, 1}},
    {engagement_calls_choose,
     6,
     {{-2, 0}, {-1, 3}, {engagement_unit, 0}, {engagement_credit, 0}, {-1, 0}, {-1, 0}},
     {-1, 3141627}},
    {engagement_calls_apply, 2, {{engagement_order, 0}, {-1, 0}}, {-1, 0}},
    {engagement_calls_allocate, 1, {{-1, 114}}, {engagement_made, 0}},
    {engagement_calls_make,
     13,
     {{engagement_made, 0},
      {-1, 6},
      {engagement_credit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 1},
      {-1, 10},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {engagement_made, 0}},
    {engagement_calls_queue, 2, {{engagement_unit, 0}, {engagement_made, 0}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_pick, 1, {{engagement_unit, 0}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_engage, 3, {{engagement_unit, 0}, {engagement_credit, 0}, {-1, 1}}, {-1, 0}},
    {engagement_calls_select, 1, {{engagement_unit, 0}}, {-1, 1}},
    {engagement_calls_range, 1, {{engagement_behavior, 0}}, {-1, 1}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {engagement_calls_span, 3, {{engagement_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {engagement_calls_wait, 2, {{engagement_order, 0}, {-1, 12}}, {-1, 0}},
};
// End of reference cases wpwmtgnyvn.

// Reference cases, generated: set nsmnsnpyjv, 1 case. Do not edit by hand.
enum InwardTurnBuffer : int8_t {
    inward_turn_unit,
    inward_turn_order,
    inward_turn_defn,
    inward_turn_made,
    inward_turn_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InwardTurnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InwardTurnCase {
    InwardTurnRef actor{};
    InwardTurnRef current{};
    uint32_t caller{};
    int8_t unit_stage{};
    int32_t unit_x{};
    uint8_t order_phase{};
    int32_t order_y{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into inward_turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into inward_turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InwardTurnCase inward_turn_cases[] = {
    {{inward_turn_unit, 0},
     {inward_turn_order, 0},
     0u,
     0,
     (-2147483647 - 1),
     0u,
     0,
     2,
     false,
     0,
     0,
     1,
     0,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InwardTurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InwardTurnChange inward_turn_changes[] = {
    {inward_turn_order, 7, 0x07},
};

enum InwardTurnCalled : uint8_t {
    inward_turn_calls_allocate,
    inward_turn_calls_move,
    inward_turn_calls_apply,
    inward_turn_calls_heading,
    inward_turn_calls_hold
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InwardTurnCall {
    InwardTurnCalled called{};
    uint8_t argument_count{};
    InwardTurnRef arguments[3]{};
    InwardTurnRef result{};
};

inline constexpr InwardTurnCall inward_turn_calls[] = {
    {inward_turn_calls_heading, 2, {{inward_turn_unit, 104}, {-2, 0}}, {-1, 16384}},
    {inward_turn_calls_allocate, 1, {{-1, 54}}, {inward_turn_made, 0}},
    {inward_turn_calls_move,
     3,
     {{inward_turn_made, 0}, {inward_turn_order, 0}, {-2, 0}},
     {inward_turn_made, 0}},
    {inward_turn_calls_hold, 2, {{inward_turn_made, 0}, {-1, 128}}, {-1, 0}},
    {inward_turn_calls_apply, 2, {{inward_turn_order, 0}, {inward_turn_made, 0}}, {-1, 0}},
};
// End of reference cases nsmnsnpyjv.

/// Start with the entire order so fields a step leaves alone are checked too.
template <class Case, class Change>
KingdomsOrder
changed_order(KingdomsOrder order, const Case& row, const Change* changes, int buffer) {
    auto* bytes = reinterpret_cast<unsigned char*>(&order);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof order);
            if (change.offset < sizeof order)
                bytes[change.offset] = change.value;
        }
    }
    return order;
}

template <class Call, class Ref>
struct CallList {
    const Call* next{};
    uint32_t remaining{};

    Ref take(decltype(Call::called) which, std::initializer_list<Ref> words) {
        OA_CHECK(remaining != 0);
        if (remaining == 0)
            return {-1, 0};
        const Call& call = *next++;
        --remaining;
        OA_CHECK(call.called == which);
        OA_CHECK(words.size() == call.argument_count);
        std::size_t index = 0;
        for (const auto word : words) {
            if (index >= call.argument_count)
                break;
            OA_CHECK(call.arguments[index].buffer == word.buffer);
            OA_CHECK(call.arguments[index].offset == word.offset);
            ++index;
        }
        return call.result;
    }
};

// Reference cases, generated: set kphkxktqhq, 25 cases. Do not edit by hand.
enum StepOutBuffer : int8_t {
    step_out_unit,
    step_out_order,
    step_out_defn,
    step_out_made,
    step_out_match,
    step_out_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepOutRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepOutCase {
    StepOutRef actor{};
    StepOutRef current{};
    uint32_t caller{};
    uint32_t unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int8_t unit_tracking{};
    uint16_t unit_tracks[7]{};
    uint8_t order_phase{};
    uint32_t order_bits{};
    int32_t order_range{};
    uint32_t defn_traits{};
    uint32_t match_altitude{};
    int32_t slots_first_x{};
    int32_t slots_first_z{};
    uint32_t slots_first_flags{};
    int32_t slots_last_x{};
    int32_t slots_last_z{};
    uint32_t slots_last_flags{};
    StepOutRef game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into step_out_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_out_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepOutCase step_out_cases[] = {
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     5,
     false,
     0,
     0,
     0,
     0,
     0},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     2u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     7,
     false,
     0,
     0,
     0,
     0,
     0},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     255u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     7,
     false,
     0,
     0,
     0,
     0,
     0},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     0u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     7,
     false,
     0,
     0,
     0,
     0,
     0},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     16u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     7,
     false,
     0,
     0,
     0,
     0,
     0},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     0,
     13,
     0,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     3,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     2007237709u,
     13,
     13,
     4,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     65535u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     -11,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     2007237709u,
     26,
     11,
     8,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     2147483600,
     40,
     (-2147483647 - 1),
     4567u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     32656,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     37,
     13,
     12,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     -1,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     50,
     13,
     16,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     1,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     0u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     63,
     13,
     20,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     3,
     {0u, 3u, 65535u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     76,
     13,
     24,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     1,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     89,
     12,
     28,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     1,
     {2u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     101,
     13,
     32,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     114,
     12,
     36,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     0u,
     7,
     {0u, 1u, 2u, 3u, 1u, 1u, 2u},
     0u,
     305419896u,
     160,
     2048u,
     1u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     126,
     11,
     40,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     433u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     113,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     137,
     13,
     44,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     8625u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     114,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     150,
     11,
     48,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     16817u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     115,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     161,
     12,
     52,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     25009u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     116,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     173,
     10,
     56,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     33201u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     117,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     183,
     12,
     60,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     41393u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     118,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     195,
     11,
     64,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     49585u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     119,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     206,
     12,
     68,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     1u,
     0,
     40,
     0,
     57777u,
     2,
     {1u, 2u, 0u, 0u, 0u, 0u, 0u},
     0u,
     305419896u,
     120,
     2048u,
     1u,
     1638400,
     19660800,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     1,
     true,
     1115438165u,
     218,
     13,
     72,
     4},
    {{step_out_unit, 0},
     {step_out_order, 0},
     0u,
     0u,
     0,
     40,
     16777216,
     0u,
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     2u,
     305419896u,
     160,
     2048u,
     0u,
     -16384000,
     -16384000,
     16777216u,
     16384000,
     -16384000,
     16777216u,
     {step_out_match, 0},
     1u,
     5,
     false,
     0,
     231,
     1,
     76,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepOutChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepOutChange step_out_changes[] = {
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0x90}, {step_out_order, 35, 0x15},
    {step_out_order, 36, 0x64}, {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28},
    {step_out_order, 42, 0x90}, {step_out_order, 43, 0x93}, {step_out_order, 44, 0x9a},
    {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},
    {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},  {step_out_order, 34, 0x68},
    {step_out_order, 35, 0xee}, {step_out_order, 36, 0xfd}, {step_out_order, 37, 0xff},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0xc8}, {step_out_order, 43, 0xd3},
    {step_out_order, 44, 0xfd}, {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0xd8}, {step_out_order, 35, 0x95}, {step_out_order, 36, 0x07},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0x78}, {step_out_order, 43, 0xf7},
    {step_out_order, 44, 0x07}, {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},
    {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},  {step_out_order, 34, 0x40},
    {step_out_order, 35, 0xb8}, {step_out_order, 36, 0x7d}, {step_out_order, 37, 0xf6},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0xa0}, {step_out_order, 43, 0x3d},
    {step_out_order, 44, 0x16}, {step_out_order, 45, 0x90}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x90}, {step_out_order, 35, 0x15}, {step_out_order, 36, 0x64},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0x90},
    {step_out_order, 43, 0x93}, {step_out_order, 44, 0x9a}, {step_out_order, 45, 0xff},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0x90}, {step_out_order, 35, 0x15},
    {step_out_order, 36, 0x64}, {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28},
    {step_out_order, 42, 0x90}, {step_out_order, 43, 0x93}, {step_out_order, 44, 0x9a},
    {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},
    {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},  {step_out_order, 34, 0x90},
    {step_out_order, 35, 0x15}, {step_out_order, 36, 0x64}, {step_out_order, 37, 0xff},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0x90}, {step_out_order, 43, 0x93},
    {step_out_order, 44, 0x9a}, {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x60}, {step_out_order, 35, 0xf5}, {step_out_order, 36, 0xb5},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0x30}, {step_out_order, 43, 0x78},
    {step_out_order, 44, 0xd9}, {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x90}, {step_out_order, 35, 0x15}, {step_out_order, 36, 0x64},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0x90},
    {step_out_order, 43, 0x93}, {step_out_order, 44, 0x9a}, {step_out_order, 45, 0xff},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0x60}, {step_out_order, 35, 0xf5},
    {step_out_order, 36, 0xb5}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0x30},
    {step_out_order, 43, 0x78}, {step_out_order, 44, 0xd9}, {step_out_order, 45, 0xff},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0x70}, {step_out_order, 35, 0xea},
    {step_out_order, 36, 0x9b}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0x70},
    {step_out_order, 43, 0x6c}, {step_out_order, 44, 0x65}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x38}, {step_out_order, 35, 0x14}, {step_out_order, 36, 0xab},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0x20},
    {step_out_order, 43, 0x19}, {step_out_order, 44, 0xcd}, {step_out_order, 45, 0xff},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0xc0}, {step_out_order, 36, 0x9f},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0xc0},
    {step_out_order, 43, 0x4a}, {step_out_order, 44, 0x18}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x70}, {step_out_order, 35, 0x08}, {step_out_order, 36, 0x9e},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0xf0},
    {step_out_order, 43, 0x88}, {step_out_order, 44, 0x18}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 35, 0xd8}, {step_out_order, 36, 0x83}, {step_out_order, 37, 0xff},
    {step_out_order, 38, 0x28}, {step_out_order, 43, 0x18}, {step_out_order, 44, 0x1f},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0xb0}, {step_out_order, 35, 0xdf},
    {step_out_order, 36, 0x82}, {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28},
    {step_out_order, 42, 0x30}, {step_out_order, 43, 0x56}, {step_out_order, 44, 0x1f},
    {step_out_order, 6, 0x00},  {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},
    {step_out_order, 9, 0x00},  {step_out_order, 34, 0x60}, {step_out_order, 35, 0x94},
    {step_out_order, 36, 0x1f}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0xa0},
    {step_out_order, 43, 0x18}, {step_out_order, 44, 0x7e}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0xe0}, {step_out_order, 35, 0x5a}, {step_out_order, 36, 0x43},
    {step_out_order, 38, 0x28}, {step_out_order, 42, 0x38}, {step_out_order, 43, 0xa1},
    {step_out_order, 44, 0x8f}, {step_out_order, 45, 0xff}, {step_out_order, 6, 0x00},
    {step_out_order, 7, 0x07},  {step_out_order, 8, 0x00},  {step_out_order, 9, 0x00},
    {step_out_order, 34, 0x40}, {step_out_order, 35, 0xd2}, {step_out_order, 36, 0xe3},
    {step_out_order, 37, 0xff}, {step_out_order, 38, 0x28}, {step_out_order, 42, 0xc0},
    {step_out_order, 43, 0x7b}, {step_out_order, 44, 0x8f}, {step_out_order, 45, 0xff},
    {step_out_order, 7, 0x57},
};

enum StepOutCalled : uint8_t {
    step_out_calls_allocate,
    step_out_calls_move,
    step_out_calls_apply,
    step_out_calls_hold
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepOutCall {
    StepOutCalled called{};
    uint8_t argument_count{};
    StepOutRef arguments[3]{};
    StepOutRef result{};
};

inline constexpr StepOutCall step_out_calls[] = {
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 144}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 144}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {step_out_order, 34}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 80}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
    {step_out_calls_allocate, 1, {{-1, 54}}, {step_out_made, 0}},
    {step_out_calls_move,
     3,
     {{step_out_made, 0}, {step_out_order, 0}, {-2, 0}},
     {step_out_made, 0}},
    {step_out_calls_hold, 2, {{step_out_made, 0}, {-1, 128}}, {-1, 0}},
    {step_out_calls_apply, 2, {{step_out_order, 0}, {step_out_made, 0}}, {-1, 0}},
};
// End of reference cases kphkxktqhq.

void check_step_out() {
    for (const auto& row : step_out_cases) {
        KingdomsUnit unit{};
        prepare(unit);
        unit.motion = row.unit_motion;
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        unit.heading = row.unit_heading;
        unit.track_count = row.unit_tracking;
        std::copy_n(row.unit_tracks, std::size(unit.track_unit), unit.track_unit);
        active->definition.trait_flags = row.defn_traits;
        game->altitude_limit = static_cast<int32_t>(row.match_altitude);
        game->screen_div_x = game->screen_div_y = 1024;
        active->heading_answer = 0xc000;
        KingdomsUnit slots[3]{};
        slots[1].pos_x = row.slots_first_x;
        slots[1].pos_z = row.slots_first_z;
        slots[1].flags = row.slots_first_flags;
        slots[2].pos_x = row.slots_last_x;
        slots[2].pos_z = row.slots_last_z;
        slots[2].flags = row.slots_last_flags;
        KingdomsOrder order{};
        order.state = row.order_phase;
        order.pieces = row.order_bits;
        order.count = row.order_range;
        const auto expected = changed_order(order, row, step_out_changes, step_out_order);
        uint32_t draw = row.seed;
        OA_CHECK(
            oa::kingdoms::sim::orders::sim_order_vtol_step_out(
                unit, order, *game, slots, draw, active->hooks
            ) == row.result
        );
        check_order(order, expected);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : row.seed));
        if (!row.call_count) {
            OA_CHECK(active->move_n == 0 && active->apply_n == 0);
            continue;
        }
        const bool inward = row.match_altitude == 0;
        OA_CHECK(std::strcmp(active->calls, inward ? "HMOP" : "FMOP") == 0);
        CallList<StepOutCall, StepOutRef> calls{step_out_calls + row.first_call, row.call_count};
        const auto move = calls.take(step_out_calls_allocate, {{-1, 54}});
        const StepOutRef point =
            inward ? StepOutRef{-2, 0} : StepOutRef{step_out_order, offsetof(KingdomsOrder, pos_x)};
        calls.take(step_out_calls_move, {move, row.current, point});
        OA_CHECK(active->moving == &order && active->null_apply == 0);
        const auto& pos = active->moves[0];
        if (inward) {
            OA_CHECK(active->heading_to.x == 192 << 16 && active->heading_to.z == unit.pos_z);
            OA_CHECK(pos.x == 0x03200000 && pos.y == unit.pos_y && pos.z == unit.pos_z);
        } else {
            OA_CHECK(pos.x == expected.pos_x && pos.y == expected.pos_y && pos.z == expected.pos_z);
        }
        calls.take(step_out_calls_hold, {move, {-1, active->hold}});
        calls.take(step_out_calls_apply, {row.current, move});
        OA_CHECK(calls.remaining == 0);
    }
}

void check_step_cases() {
    KingdomsUnit unit{};
    for (const auto& row : inward_turn_cases) {
        prepare(unit);
        game->altitude_limit = 0;
        unit.pos_x = row.unit_x;
        unit.stage = row.unit_stage;
        KingdomsOrder order{.state = row.order_phase, .pos_y = row.order_y};
        const auto expected = changed_order(order, row, inward_turn_changes, inward_turn_order);
        CallList<InwardTurnCall, InwardTurnRef> calls{
            inward_turn_calls + row.first_call, row.call_count
        };
        const InwardTurnRef point{-2, 0};
        const auto heading = calls.take(
            inward_turn_calls_heading, {{inward_turn_unit, offsetof(KingdomsUnit, pos_x)}, point}
        );
        active->heading_answer = static_cast<uint32_t>(heading.offset);
        uint32_t draw = 1;
        OA_CHECK(repair(unit, order, row.caller, draw) == row.result);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : 1u));
        check_order(order, expected);
        OA_CHECK(std::strcmp(active->calls, "HMOP") == 0);
        const auto& from = active->heading_from;
        const auto& to = active->heading_to;
        OA_CHECK(from.x == row.unit_x && from.y == 40 && from.z == 0);
        OA_CHECK(to.x == 12582912 && to.y == 40 && to.z == 12582912);
        const auto move = calls.take(inward_turn_calls_allocate, {{-1, 54}});
        calls.take(inward_turn_calls_move, {move, row.current, point});
        OA_CHECK(active->moving == &order && active->null_apply == 0);
        const auto& position = active->moves[0];
        OA_CHECK(position.x == 2095054848 && position.y == 40 && position.z == 0);
        calls.take(inward_turn_calls_hold, {move, {-1, active->hold}});
        calls.take(inward_turn_calls_apply, {row.current, move});
        OA_CHECK(calls.remaining == 0);
    }
    for (const auto& row : repair_step_cases) {
        prepare(unit);
        unit.stage = row.unit_stage;
        KingdomsOrder order{.state = row.order_phase, .pos_y = row.order_y};
        const auto expected = changed_order(order, row, repair_step_changes, repair_step_order);
        uint32_t draw = 1;
        answer_within(0);
        active->hit_on = 0;
        OA_CHECK(repair(unit, order, row.caller, draw) == row.result);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : 1u));
        check_order(order, expected);
        CallList<RepairStepCall, RepairStepRef> calls{
            repair_step_calls + row.first_call, row.call_count
        };
        const Within& span = active->withins[0];
        calls.take(repair_step_calls_span, {row.actor, {-1, span.mode}, {-1, span.span}});
        if (row.order_phase == 0) {
            OA_CHECK(std::strcmp(active->calls, "wFp") == 0);
            OA_CHECK(active->prepared == &order);
            calls.take(
                repair_step_calls_flight,
                {row.actor, row.current, {-1, 0}, {-1, active->prepare_fourth}}
            );
        } else if (row.order_phase == 2) {
            OA_CHECK(std::strcmp(active->calls, "wRFsnMTTIPy") == 0);
            OA_CHECK(active->start_n == 1);
            OA_CHECK(active->starts[0] && std::string_view(active->starts[0]) == "BeginLanding");
            OA_CHECK(active->notified && std::string_view(active->notified) == "BeginLanding");
            const RepairStepRef pos{repair_step_unit, offsetof(KingdomsUnit, pos_x)};
            const RepairStepRef name{-3, 0};
            calls.take(repair_step_calls_land, {row.actor, pos});
            calls.take(repair_step_calls_start, {{-1, unit.script}, name, {-1, 0}, {-1, 1}});
            calls.take(repair_step_calls_notify, {row.actor, name});
            const auto move = calls.take(repair_step_calls_allocate, {{-1, 54}});
            OA_CHECK(active->moving == &order);
            OA_CHECK(
                active->moves[0].x == 0 && active->moves[0].y == 40 && active->moves[0].z == 0
            );
            calls.take(repair_step_calls_move, {move, row.current, pos});
            calls.take(repair_step_calls_height, {pos});
            calls.take(repair_step_calls_height, {pos});
            calls.take(repair_step_calls_raise, {move, {-1, active->height}});
            calls.take(repair_step_calls_apply, {row.current, move});
            calls.take(
                repair_step_calls_activity,
                {row.actor, {-1, active->activity_a}, {-1, active->activity_b}}
            );
        } else if (row.caller != 0) {
            OA_CHECK(std::strcmp(active->calls, "wc") == 0);
            calls.take(
                repair_step_calls_command, {{-1, unit.motion}, row.actor, {-1, active->motion_code}}
            );
        } else {
            OA_CHECK(std::strcmp(active->calls, "w") == 0);
        }
        OA_CHECK(calls.remaining == 0);
    }
    for (const auto& row : air_step_cases) {
        prepare(unit);
        unit.stage = row.unit_stage;
        KingdomsOrder order{.state = row.order_phase};
        const auto expected = changed_order(order, row, air_step_changes, air_step_order);
        uint32_t draw = 1;
        answer_within(0);
        OA_CHECK(air(unit, order, draw) == row.result);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : 1u));
        check_order(order, expected);
        CallList<AirStepCall, AirStepRef> calls{air_step_calls + row.first_call, row.call_count};
        const Within& span = active->withins[0];
        calls.take(air_step_calls_span, {row.actor, {-1, span.mode}, {-1, span.span}});
        if (row.order_phase == 1) {
            OA_CHECK(std::strcmp(active->calls, "wb") == 0);
            calls.take(air_step_calls_pick, {row.actor});
        } else {
            OA_CHECK(std::strcmp(active->calls, "wFW") == 0);
            OA_CHECK(active->waited == &order);
            calls.take(air_step_calls_wait, {row.current, {-1, active->wait_delay}});
        }
        OA_CHECK(calls.remaining == 0);
    }
    for (const auto& row : standby_step_cases) {
        prepare(unit);
        unit.stage = row.unit_stage;
        KingdomsUnit builder{};
        active->builder = &builder;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = standby_step_calls[row.first_call + i];
            if (call.called >= standby_step_calls_first && call.called <= standby_step_calls_fourth)
                active->squad[call.called - standby_step_calls_first] =
                    static_cast<int>(call.result.offset);
        }
        active->queue_result = 1;
        answer_within(0);
        KingdomsOrder order{
            .state = row.order_phase,
            .pos_x = row.order_x,
            .limit = row.order_span,
            .marks = row.order_flags
        };
        const auto expected = changed_order(order, row, standby_step_changes, standby_step_order);
        uint32_t draw = 1;
        OA_CHECK(standby(unit, order, draw) == row.result);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : 1u));
        check_order(order, expected);
        CallList<StandbyStepCall, StandbyStepRef> calls{
            standby_step_calls + row.first_call, row.call_count
        };
        if (row.order_span == 0) {
            OA_CHECK(std::strcmp(active->calls, "vMOPW") == 0);
            OA_CHECK(order.pos_x == (row.order_x == 0x7ffff ? 0 : 0x100000));
            OA_CHECK(
                active->moves[0].x == expected.pos_x && active->moves[0].y == 0 &&
                active->moves[0].z == 0
            );
            OA_CHECK(active->moving == &order && active->waited == &order);
            calls.take(standby_step_calls_clear, {row.actor, {-1, active->clear_code}});
            const auto move = calls.take(standby_step_calls_allocate, {{-1, 54}});
            calls.take(
                standby_step_calls_move,
                {move, row.current, {standby_step_order, offsetof(KingdomsOrder, pos_x)}}
            );
            calls.take(standby_step_calls_hold, {move, {-1, active->hold}});
            calls.take(standby_step_calls_apply, {row.current, move});
            calls.take(standby_step_calls_wait, {row.current, {-1, active->wait_delay}});
        } else {
            const char* sequence =
                active->squad[2] != 0 ? "w123bq" : (active->squad[3] != 0 ? "w1234bq" : "w1234");
            OA_CHECK(std::strcmp(active->calls, sequence) == 0);
            const Within& span = active->withins[0];
            calls.take(standby_step_calls_span, {row.actor, {-1, span.mode}, {-1, span.span}});
            const StandbyStepRef seat{-1, unit.seat};
            const StandbyStepRef squad{-1, unit.squad_index};
            calls.take(standby_step_calls_first, {seat, squad});
            calls.take(standby_step_calls_second, {seat, squad});
            calls.take(standby_step_calls_third, {seat, squad});
            if (active->squad[2] == 0)
                calls.take(standby_step_calls_fourth, {seat, squad});
            if (calls.remaining != 0) {
                const auto picked = calls.take(standby_step_calls_pick, {row.actor});
                const auto& args = active->queue_args;
                calls.take(
                    standby_step_calls_chosen,
                    {row.actor, picked, {-1, args[0]}, {-1, args[1]}, {-1, args[2]}, {-1, args[3]}}
                );
            }
        }
        OA_CHECK(calls.remaining == 0);
    }
}

CallList<EngagementCall, EngagementRef> engagement_trace{};
constexpr EngagementRef actor_ref{engagement_unit, 0};
constexpr EngagementRef order_ref{engagement_order, 0};
constexpr EngagementRef credit_ref{engagement_credit, 0};
constexpr EngagementRef made_ref{engagement_made, 0};
constexpr EngagementRef behavior_ref{engagement_behavior, 0};
constexpr EngagementRef local_ref{-2, 0};
constexpr EngagementRef null_ref{-1, 0};

EngagementRef subject_ref(const KingdomsUnit* unit) {
    if (unit == nullptr)
        return null_ref;
    OA_CHECK(unit == active->by_ref[2]);
    return credit_ref;
}

EngagementRef point_ref(const WorldPos* point) {
    if (point == nullptr)
        return null_ref;
    OA_CHECK(point->x == 720896 && point->y == 40 && point->z == 458752);
    return local_ref;
}

KingdomsOrder* make_engagement(void*, const OrderDraft& draft) {
    engagement_trace.take(engagement_calls_allocate, {{-1, sizeof(KingdomsOrder)}});
    engagement_trace.take(
        engagement_calls_make,
        {made_ref,
         {-1, draft.script_id},
         subject_ref(draft.subject),
         point_ref(draft.goal),
         {-1, draft.heading_seed},
         {-1, draft.tag},
         {-1, draft.span},
         {-1, draft.area_a.x},
         {-1, draft.area_a.y},
         {-1, draft.area_a.z},
         {-1, draft.area_b.x},
         {-1, draft.area_b.y},
         {-1, draft.area_b.z}}
    );
    // Only the script byte is initialized here. The step writes the marks.
    ++active->made_count;
    active->made[0].kind = draft.script_id;
    return &active->made[0];
}

void bind_engagement(VtolFormationHooks& hooks) {
    hooks.definition_of = [](void*, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        if (&unit == active->actor)
            return &active->definition;
        OA_CHECK(&unit == active->by_ref[2]);
        return &active->credit_definition;
    };
    hooks.category_bit = [](void*, uint32_t table, uint16_t key) -> int32_t {
        OA_CHECK(table == 9 || table == 8);
        OA_CHECK(key == 9);
        const uint32_t mask = table == 9 ? active->excluded_mask : active->bad_mask;
        return key < 32 && (mask & (1u << key)) != 0;
    };
    hooks.weapon_from_ref = [](void*, uint32_t ref) -> const KingdomsWeapon* {
        OA_CHECK(ref == 5);
        return &active->weapon;
    };
    hooks.within_span = [](void*, KingdomsUnit& unit, int32_t mode, int32_t span) -> int32_t {
        OA_CHECK(&unit == active->actor);
        engagement_trace.take(engagement_calls_span, {actor_ref, {-1, mode}, {-1, span}});
        return 0;
    };
    hooks.pick_builder = [](void*, KingdomsUnit& unit) -> KingdomsUnit* {
        OA_CHECK(&unit == active->actor);
        const auto picked = engagement_trace.take(engagement_calls_pick, {actor_ref});
        return picked.buffer == engagement_credit ? active->by_ref[2] : nullptr;
    };
    hooks.selected_weapon = [](void*, KingdomsUnit& unit) -> uint32_t {
        OA_CHECK(&unit == active->actor);
        ++active->selections;
        const auto selected = engagement_trace.take(engagement_calls_select, {actor_ref});
        OA_CHECK(selected.offset == 1);
        return 1;
    };
    hooks.engage = [](void*, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot) -> int32_t {
        OA_CHECK(&unit == active->actor);
        return static_cast<int32_t>(
            engagement_trace
                .take(engagement_calls_engage, {actor_ref, subject_ref(&credit), {-1, slot}})
                .offset
        );
    };
    hooks.behavior_range = [](void*, const KingdomsWeapon& weapon) -> uint8_t {
        OA_CHECK(&weapon == &active->weapon);
        return static_cast<uint8_t>(
            engagement_trace.take(engagement_calls_range, {behavior_ref}).offset
        );
    };
    hooks.behavior_stone = [](void*, const KingdomsWeapon& weapon) -> uint8_t {
        OA_CHECK(&weapon == &active->weapon);
        return static_cast<uint8_t>(
            engagement_trace.take(engagement_calls_stone, {behavior_ref}).offset
        );
    };
    hooks.behavior_freeze = [](void*, const KingdomsWeapon& weapon) -> uint8_t {
        OA_CHECK(&weapon == &active->weapon);
        return static_cast<uint8_t>(
            engagement_trace.take(engagement_calls_freeze, {behavior_ref}).offset
        );
    };
    hooks.weapon_accepts =
        [](void*, const KingdomsWeapon& weapon, KingdomsUnit& credit) -> int32_t {
        OA_CHECK(&weapon == &active->weapon);
        return static_cast<int32_t>(
            engagement_trace
                .take(engagement_calls_accept, {{engagement_weapon, 0}, subject_ref(&credit)})
                .offset
        );
    };
    hooks.choose_script = [](void*,
                             int32_t command,
                             KingdomsUnit& unit,
                             KingdomsUnit* subject,
                             const WorldPos* point,
                             int32_t last) -> uint8_t {
        OA_CHECK(&unit == active->actor);
        engagement_trace.take(
            engagement_calls_choose,
            {local_ref,
             {-1, command},
             actor_ref,
             subject_ref(subject),
             point_ref(point),
             {-1, last}}
        );
        return 6;
    };
    hooks.apply_move = [](void*, KingdomsOrder& order, FlyingGoal* move) {
        OA_CHECK(&order == active->moving && move == nullptr);
        engagement_trace.take(engagement_calls_apply, {order_ref, null_ref});
    };
    hooks.make_order = make_engagement;
    hooks.queue_order = [](void*, KingdomsUnit& unit, KingdomsOrder& order) {
        OA_CHECK(&unit == active->actor && &order == &active->made[0]);
        engagement_trace.take(engagement_calls_queue, {actor_ref, made_ref});
        queue_order(active, unit, order);
    };
    hooks.wait_order = [](void*, KingdomsOrder& order, int32_t delay) {
        OA_CHECK(&order == active->moving);
        engagement_trace.take(engagement_calls_wait, {order_ref, {-1, delay}});
        wait_order(active, order, delay);
    };
}

void check_engagement_cases() {
    for (const auto& row : engagement_cases) {
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsUnit carrier{};
        prepare(unit);
        unit.stage = row.unit_stage;
        arm_credit(unit, credit);
        bind_engagement(active->hooks);
        unit.pos_x = row.unit_x;
        unit.pos_z = row.unit_z;
        unit.flags = row.unit_flags;
        unit.build_remaining = std::bit_cast<float>(row.unit_build);
        if (row.unit_carrier.buffer == engagement_carrier) {
            unit.carrier = 3;
            active->by_ref[3] = &carrier;
            carrier.flags = row.carrier_flags;
        }
        auto& def = active->definition;
        def.capability_flags = row.defn_cap;
        def.maneuver_leash = row.defn_leash;
        def.bad_target_primary = 0;
        def.bad_target_secondary = 8;
        def.weapon_1 = 0;
        def.weapon_2 = 5;
        credit.type_index = row.credit_type;
        credit.pos_x = row.credit_x;
        credit.pos_z = row.credit_z;
        credit.flags = row.credit_flags;
        credit.build_remaining = std::bit_cast<float>(row.credit_build);
        active->credit_definition.special_flags = row.target_special;
        active->other.index = row.other_seat;
        active->seat.allied[5] = row.owner_allied;
        active->excluded_mask = row.excluded_mask;
        active->bad_mask = row.bad_mask;
        active->weapon.flags = row.weapon_flags;
        active->weapon.range = row.weapon_reach;
        KingdomsOrder order{
            .state = row.order_phase,
            .pos_x = row.order_x,
            .pos_z = row.order_z,
            .mark_x = row.order_mx,
            .mark_z = row.order_mz,
            .extra = row.order_tag
        };
        active->moving = &order;
        const auto expected = changed_order(order, row, engagement_changes, engagement_order);
        const auto made = changed_order({}, row, engagement_changes, engagement_made);
        engagement_trace = {engagement_calls + row.first_call, row.call_count};
        uint32_t draw = 1;
        OA_CHECK(formation(unit, order, row.caller, draw) == row.result);
        OA_CHECK(draw == (row.seed_written ? row.seed_after : 1u));
        OA_CHECK(engagement_trace.remaining == 0);
        check_order(order, expected);
        check_order(active->made[0], made);
        if (row.result == 2) {
            OA_CHECK(order.pieces == 0x700 && active->wait_n == 1 && active->wait_delay == 12);
            OA_CHECK(active->made_count == 0 && active->queued == 0);
        }
        if (std::string_view(row.name) == "extend reach")
            OA_CHECK(active->selections == 5);
        if (std::string_view(row.name) == "withhold reach")
            OA_CHECK(active->selections == 3);
    }
}

void check_formation_target_flags() {
    KingdomsUnit unit{};
    KingdomsUnit credit{};
    KingdomsOrder order{};
    uint32_t draw = 1;

    // The low target bit passes the range check and does not mean held.
    prepare(unit);
    order.state = 2;
    order.extra = 1;
    arm_credit(unit, credit);
    credit.flags = k_alive | 1u;
    active->behavior_range = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(active->choose_subject == &credit);

    // The same low bit on the flyer does not make it ready to engage.
    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    arm_credit(unit, credit);
    unit.flags = k_alive | 0x20000u | 1u;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    arm_credit(unit, credit);
    unit.occupy_follow = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);

    // A builder exactly at the leash limit is too far for this move order.
    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    unit.flags = 0x10000;
    active->builder = &credit;
    active->definition.maneuver_leash = 5;
    credit.pos_x = 3 << 16;
    credit.pos_z = 4 << 16;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);
}

void check_formation() {
    KingdomsUnit unit{};
    KingdomsUnit credit{};
    KingdomsOrder order{};
    uint32_t draw = 1;

    prepare(unit);
    order = {};
    unit.stage = 5;
    order.state = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK(std::strcmp(active->calls, "NKQW") == 0);
    OA_CHECK(active->script_name == "VTOL_StepOut");
    OA_CHECK(active->waited == &order && active->wait_delay == 1);
    check_order(active->made[0], KingdomsOrder{.kind = 1, .count = 112});
    check_order(order, KingdomsOrder{.state = 1});

    prepare(unit);
    order = {};
    active->point = WorldPos{-46341, -46341, -46341};
    answer_within(1);
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK(order.marks == 0);
    OA_CHECK(active->span_third == 0 && active->span_fourth == 1);
    OA_CHECK(active->made[0].limit == -2);
    OA_CHECK(active->script_name == "VTOL_Move_Formation");
    OA_CHECK(active->within_i == 1);

    prepare(unit);
    order = {};
    active->point = WorldPos{-65536, 0, 0};
    answer_within(1);
    OA_CHECK(formation(unit, order, 0, draw) == 0);
    OA_CHECK(order.marks == 0x08000000u);
    OA_CHECK(active->released == 0);

    prepare(unit);
    order = {};
    order.marks = 0x08000000u;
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
    OA_CHECK(active->made[0].limit == 4);

    prepare(unit);
    order = {};
    order.marks = 0x08000000u;
    answer_within(0);
    answer_within(0);
    draw = 10;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(order.marks == 0);
    OA_CHECK(active->prepare_fourth == 0);

    prepare(unit);
    order = {};
    order.state = 1;
    order.pieces = 1;
    order.pos_x = 0;
    order.pos_z = 0;
    answer_within(0);
    answer_within(0);
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(active->clear_code == 3);
    OA_CHECK(active->hold == 112);
    OA_CHECK(order.pieces == 0x700);
    OA_CHECK(active->wait_delay == 14);
    OA_CHECK(std::strcmp(active->calls, "wwvMOPW") == 0);
    OA_CHECK(active->moving == &order && active->null_apply == 0);

    prepare(unit);
    order = {};
    order.state = 1;
    answer_within(0);
    answer_within(0);
    draw = 5;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(draw == 0x542f26b5u);
    OA_CHECK(std::strcmp(active->calls, "wwvMOPW") == 0);
    OA_CHECK(active->moving == &order && active->null_apply == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->withins[1].mode == 0 && active->withins[1].span == 4);
    OA_CHECK(active->clear_code == 3 && active->hold == 80);
    OA_CHECK(active->moves[0].x == 0 && active->moves[0].y == 0 && active->moves[0].z == 0);
    OA_CHECK(active->waited == &order && active->wait_delay == 10);
    check_order(order, KingdomsOrder{.state = 1, .pieces = 0x700});

    prepare(unit);
    order = {};
    order.state = 2;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0x700, draw) == 1);
    OA_CHECK(active->made_count == 0);

    prepare(unit);
    order = {};
    order.state = 2;
    order.pieces = 0x12345678;
    answer_within(0);
    answer_within(0);
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    check_order(order, KingdomsOrder{.state = 2, .pieces = 0x700});
    OA_CHECK(draw == 16807);
    OA_CHECK(std::strcmp(active->calls, "wwW") == 0);
    OA_CHECK(active->withins[0].mode == 1 && active->withins[0].span == 3);
    OA_CHECK(active->withins[1].mode == 0 && active->withins[1].span == 4);
    OA_CHECK(active->waited == &order && active->wait_delay == 12);

    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    order.pos_x = 9 << 16;
    order.pos_z = 8 << 16;
    answer_within(0);
    answer_within(0);
    arm_credit(unit, credit);
    credit.pos_x = 12 << 16;
    active->choose_id = 6;
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.state == 0);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->choose_command == 3);
    OA_CHECK(active->choose_subject == &credit);
    OA_CHECK(active->made[0].extra == 1);
    OA_CHECK(active->made[0].limit == 10);
    OA_CHECK(active->made[0].count == 0);
    OA_CHECK(active->made[0].mark_x == 9);
    OA_CHECK(active->made[0].mark_z == 8);
    OA_CHECK(active->queued == 1);
    OA_CHECK(std::strstr(active->calls, "hPK") != nullptr);

    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    order.pieces = 1;
    answer_within(0);
    answer_within(0);
    arm_credit(unit, credit);
    credit.pos_x = 13 << 16;
    draw = 1;
    OA_CHECK(formation(unit, order, 0, draw) == 2);
    OA_CHECK(active->made_count == 0);
    OA_CHECK(order.pieces == 0x700);

    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = -1;
    unit.flags = k_alive | 0x20u;
    unit.pos_x = 6 << 16;
    unit.pos_z = 7 << 16;
    answer_within(0);
    answer_within(0);
    active->builder = &credit;
    active->definition.maneuver_leash = 10;
    active->choose_id = 6;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.state == 5);
    OA_CHECK(order.mark_x == 6);
    OA_CHECK(order.mark_z == 7);
    OA_CHECK(active->made[0].mark_x == 6);
    OA_CHECK(active->made[0].mark_z == 7);
    OA_CHECK(active->made[0].limit == 10);
    OA_CHECK(std::strchr(active->calls, 'L') == nullptr);

    prepare(unit);
    order = {};
    order.state = 2;
    order.extra = 1;
    order.pieces = 1;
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
    order.state = 3;
    order.next = 1;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 5);

    prepare(unit);
    order = {};
    order.state = 3;
    order.next = 0;
    order.pieces = 1;
    answer_within(0);
    answer_within(0);
    active->null_move = true;
    OA_CHECK(formation(unit, order, 0, draw) == 1);
    OA_CHECK(active->null_apply == 1);
    OA_CHECK(active->hold_n == 0);
    OA_CHECK(order.pieces == 0x700);
    OA_CHECK(active->clear_code == 3);

    prepare(unit);
    order = {};
    order.state = 4;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 5);
    OA_CHECK(active->move_n == 0);
    OA_CHECK(std::strchr(active->calls, 'h') == nullptr);

    prepare(unit);
    order = {};
    order.state = 5;
    answer_within(0);
    answer_within(0);
    active->definition.maneuver_leash = 3;
    unit.pos_x = 1 << 16;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.state == 0);
    OA_CHECK(std::strchr(active->calls, 'h') == nullptr);

    prepare(unit);
    order = {};
    order.state = 5;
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
    order.state = 5;
    answer_within(0);
    answer_within(0);
    active->definition.maneuver_leash = 5;
    unit.pos_x = 3 << 16;
    unit.pos_z = 4 << 16;
    unit.pos_y = 15;
    active->choose_id = 4;
    OA_CHECK(formation(unit, order, 0, draw) == 4);
    OA_CHECK(order.state == 0);
    OA_CHECK(active->made[0].count == 1);
    OA_CHECK(active->made[0].extra == 1);
    OA_CHECK(active->made[0].limit == 0);
    OA_CHECK(active->made[0].pos_x == 0);
    OA_CHECK(active->made[0].pos_y == 15);
    OA_CHECK(active->made[0].pos_z == 0);
    OA_CHECK(active->choose_command == 2);

    prepare(unit);
    order = {};
    order.state = 6;
    answer_within(0);
    answer_within(0);
    OA_CHECK(formation(unit, order, 0, draw) == 7);
}

#ifndef _WIN32
template <typename Fn>
void expect_abort(Fn&& call) {
    const pid_t child = fork();
    if (child == 0) {
        call();
        _exit(0);
    }
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_abort() {
    KingdomsUnit unit{};
    KingdomsOrder order{};
    uint32_t draw = 1;
    prepare(unit);
    order.state = 2;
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
    unit.stage = 5;
    active->null_order = true;
    expect_abort([&] { repair(unit, order, 0, draw); });
}
#endif

} // namespace

int main() {
    using oa::kingdoms::sim::orders::vtol_formation_not_implemented;
    static KingdomsGame match{};
    static World world{};
    game = &match;
    active = &world;
    std::printf("not implemented %zu\n", vtol_formation_not_implemented.size());
    for (const std::string_view name : vtol_formation_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(vtol_formation_not_implemented.size() == 0);
    check_step_cases();
    check_step_out();
    check_engagement_cases();
    check_repair();
    check_air();
    check_standby();
    check_formation_target_flags();
    check_formation();
#ifndef _WIN32
    check_abort();
#else
    std::puts("Skipping abort checks because Windows lacks fork and waitpid.");
#endif
    return oa::test::check_exit_status();
}

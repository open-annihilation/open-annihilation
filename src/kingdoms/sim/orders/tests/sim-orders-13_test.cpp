// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.

#include "oa/kingdoms/sim/orders/air_strike.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::sim::orders::AirHooks;
using oa::kingdoms::sim::orders::AirMotion;
using oa::kingdoms::sim::orders::AirMove;
using oa::kingdoms::sim::orders::StrikePoint;
using oa::kingdoms::sim::orders::AirStore;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::OrderSpec;

/// One bit of the fire-order mask. Any bit set lets a late seek continue.
constexpr uint32_t one_fire_order_bit = 0x80000u;

struct Rec {
    oa::kingdoms::KingdomsUnit unit{};
    oa::kingdoms::KingdomsUnit target{};
    oa::kingdoms::KingdomsUnit picked{};
    KingdomsOrder order{};
    KingdomsOrder next{};
    KingdomsOrder slots[4]{};
    AirMove moves[4]{};
    oa::kingdoms::KingdomsUnitDef def{};
    oa::kingdoms::KingdomsWeapon weapon{};
    oa::kingdoms::KingdomsWeapon def_weapon{};
    oa::kingdoms::KingdomsGame game{};
    uint32_t random_state{1};
    AirStore store{};
    OrderSpec spec{};
    int constructs{0};
    const char* script{nullptr};
    int queued{0};
    int queued_front{0};
    int sleeps{0};
    int32_t sleep_ticks{-1};
    int rewrites{0};
    int begins{0};
    int32_t begin_third{-1};
    int32_t begin_fourth{-1};
    StrikePoint point{};
    int32_t radius{-1};
    int32_t face{-1};
    int32_t move_heading{-1};
    int32_t height{-1};
    uint32_t busy{0};
    int busy_calls{0};
    uint32_t cleared{0};
    int clear_calls{0};
    int weapon_calls{0};
    uint32_t weapon_result{0};
    int write_aims{0};
    int aim_grounds{0};
    uint32_t aim_slot{99};
    int store_aims{0};
    int bounds{0};
    int null_bounds{0};
    int chosen_calls{0};
    int32_t chosen_result{0};
    int picks{0};
    uint32_t script_byte{4};
    int destroyed{0};
    int inside{0};
    int32_t span_mode{-1};
    int32_t span_limit{-1};
    AirMotion unit_motion{};
    AirMotion target_motion{};
    int32_t cruise{0};
    int attack_moves{0};
    int move_ats{0};
    int move_bounds{0};
};

Rec g_rec;
Rec* g = &g_rec;

uint8_t script_id(void* context, const char* name) {
    auto* rec = static_cast<Rec*>(context);
    rec->script = name;
    return static_cast<uint8_t>(rec->script_byte);
}

void construct_order(void* context, KingdomsOrder& order, const OrderSpec& spec) {
    auto* rec = static_cast<Rec*>(context);
    rec->spec = spec;
    rec->constructs += 1;
    order.kind = spec.kind;
}

void destroy_order(void* context, KingdomsOrder&) {
    static_cast<Rec*>(context)->destroyed += 1;
}

void queue_order(void* context, oa::kingdoms::KingdomsUnit&, KingdomsOrder&) {
    static_cast<Rec*>(context)->queued += 1;
}

void queue_front(void* context, oa::kingdoms::KingdomsUnit&, KingdomsOrder&) {
    static_cast<Rec*>(context)->queued_front += 1;
}

void sleep_order(void* context, KingdomsOrder&, int32_t ticks) {
    auto* rec = static_cast<Rec*>(context);
    rec->sleeps += 1;
    rec->sleep_ticks = ticks;
}

void replace_bound(void* context, KingdomsOrder&, AirMove* move) {
    auto* rec = static_cast<Rec*>(context);
    rec->bounds += 1;
    if (move == nullptr) {
        rec->null_bounds += 1;
    }
}

int32_t within_span(void* context, oa::kingdoms::KingdomsUnit&, int32_t mode, int32_t span) {
    auto* rec = static_cast<Rec*>(context);
    rec->span_mode = mode;
    rec->span_limit = span;
    return rec->inside;
}

void rewrite_squad(void* context, oa::kingdoms::KingdomsUnit&) {
    static_cast<Rec*>(context)->rewrites += 1;
}

oa::kingdoms::KingdomsUnit* pick_nearby(void* context, oa::kingdoms::KingdomsUnit&) {
    auto* rec = static_cast<Rec*>(context);
    rec->picks += 1;
    return rec->picked.slot_index == 0 ? nullptr : &rec->picked;
}

int32_t queue_chosen(
    void* context,
    oa::kingdoms::KingdomsUnit&,
    oa::kingdoms::KingdomsUnit*,
    int32_t,
    int32_t,
    int32_t,
    int32_t
) {
    auto* rec = static_cast<Rec*>(context);
    rec->chosen_calls += 1;
    return rec->chosen_result;
}

void begin_flight(
    void* context, oa::kingdoms::KingdomsUnit&, KingdomsOrder&, int32_t third, int32_t fourth
) {
    auto* rec = static_cast<Rec*>(context);
    rec->begins += 1;
    rec->begin_third = third;
    rec->begin_fourth = fourth;
}

uint32_t selected_weapon(void* context, oa::kingdoms::KingdomsUnit&) {
    auto* rec = static_cast<Rec*>(context);
    rec->weapon_calls += 1;
    return rec->weapon_result;
}

void set_busy(void* context, oa::kingdoms::KingdomsUnit&, uint32_t which) {
    auto* rec = static_cast<Rec*>(context);
    rec->busy = which;
    rec->busy_calls += 1;
}

void clear_busy(void* context, oa::kingdoms::KingdomsUnit&, uint32_t which) {
    auto* rec = static_cast<Rec*>(context);
    rec->cleared = which;
    rec->clear_calls += 1;
}

void store_aim(void*, oa::kingdoms::KingdomsUnit&, oa::kingdoms::KingdomsUnit*, uint32_t) {
    g->store_aims += 1;
}

void write_aim(void*, oa::kingdoms::KingdomsUnit&, const StrikePoint&, uint32_t slot) {
    g->write_aims += 1;
    g->aim_slot = slot;
}

void aim_ground(void*, oa::kingdoms::KingdomsUnit&, const StrikePoint&, uint32_t slot) {
    g->aim_grounds += 1;
    g->aim_slot = slot;
}

void make_move_at(void*, AirMove&, KingdomsOrder&, const StrikePoint& point) {
    g->point = point;
    g->move_ats += 1;
}

void make_move_bound(
    void*, AirMove&, KingdomsOrder&, oa::kingdoms::KingdomsUnit*, const StrikePoint& point
) {
    g->point = point;
    g->move_bounds += 1;
}

void make_attack_move(
    void*, AirMove&, KingdomsOrder&, const StrikePoint& point, const StrikePoint&
) {
    g->point = point;
    g->attack_moves += 1;
}

void move_radius(void*, AirMove&, int32_t word) {
    g->radius = word;
}

void move_heading(void*, AirMove&, int32_t word) {
    g->move_heading = word;
}

void move_height(void*, AirMove&, int32_t word) {
    g->height = word;
}

void move_face(void*, AirMove&, int32_t word) {
    g->face = word;
}

oa::kingdoms::KingdomsUnit* unit_from_ref(void*, uint32_t ref) {
    if (ref == 1) {
        return &g->target;
    }
    if (ref == 2) {
        return &g->picked;
    }
    return nullptr;
}

KingdomsOrder* order_from_ref(void*, uint32_t ref) {
    return ref == 1 ? &g->next : nullptr;
}

const oa::kingdoms::KingdomsUnitDef* definition_of(void*, const oa::kingdoms::KingdomsUnit&) {
    return &g->def;
}

const oa::kingdoms::KingdomsWeapon* weapon_from_ref(void*, uint32_t ref) {
    if (ref == 2) {
        return &g->def_weapon;
    }
    return &g->weapon;
}

int32_t cruise_level(void*, const oa::kingdoms::KingdomsUnit&) {
    return g->cruise;
}

AirMotion motion_of(void*, const oa::kingdoms::KingdomsUnit& unit) {
    return &unit == &g->unit ? g->unit_motion : g->target_motion;
}

AirHooks hooks() {
    AirHooks out{};
    out.context = g;
    out.script_id_of = script_id;
    out.construct_order = construct_order;
    out.destroy_order = destroy_order;
    out.queue_order = queue_order;
    out.queue_front = queue_front;
    out.sleep_order = sleep_order;
    out.replace_bound = replace_bound;
    out.within_span = within_span;
    out.rewrite_squad = rewrite_squad;
    out.pick_nearby = pick_nearby;
    out.queue_chosen = queue_chosen;
    out.begin_flight = begin_flight;
    out.selected_weapon = selected_weapon;
    out.set_busy = set_busy;
    out.clear_busy = clear_busy;
    out.store_aim = store_aim;
    out.write_aim = write_aim;
    out.aim_ground = aim_ground;
    out.make_move_at = make_move_at;
    out.make_move_bound = make_move_bound;
    out.make_attack_move = make_attack_move;
    out.move_radius = move_radius;
    out.move_heading = move_heading;
    out.move_height = move_height;
    out.move_face = move_face;
    out.unit_from_ref = unit_from_ref;
    out.order_from_ref = order_from_ref;
    out.definition_of = definition_of;
    out.weapon_from_ref = weapon_from_ref;
    out.cruise_level = cruise_level;
    out.motion_of = motion_of;
    return out;
}

void reset() {
    g_rec = Rec{};
    g->store.orders = g->slots;
    g->store.order_capacity = 4;
    g->store.moves = g->moves;
    g->store.move_capacity = 4;
    g->unit.flags = OA_KINGDOMS_UNIT_ARMED;
    g->unit.def = 1;
    g->unit.motion = 1;
    g->unit.weapons[0].weapon = 1;
    g->def.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY | OA_KINGDOMS_TRAIT_HOVER_ATTACK;
    g->def.weapon_1 = 2;
    g->weapon.air_to_air_distance = 8;
    g->weapon.hover_attack_distance = 10;
    g->weapon.hover_attack_altitude = 3;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE | 1u;
    g->target.motion = 2;
    g->order.target = 1;
    g->game.altitude_limit = 1;
    g->cruise = 0;
    g->unit.speed_limit = 100;
    g->script_byte = 4;
}

int32_t strike(uint32_t flags) {
    return oa::kingdoms::sim::orders::sim_order_air_strike(
        g->unit, g->order, flags, g->game, g->random_state, g->store, hooks()
    );
}

int32_t ground(uint32_t flags) {
    return oa::kingdoms::sim::orders::sim_order_air_to_ground(
        g->unit, g->order, flags, g->game, g->random_state, g->store, hooks()
    );
}

void place_bearing(uint16_t unit_heading, uint16_t target_heading) {
    g->unit.heading = unit_heading;
    g->target.heading = target_heading;
    g->unit.pos_x = 0;
    g->unit.pos_z = 0x10000;
    g->target.pos_x = 0;
    g->target.pos_z = 0;
    g->order.pos_x = 0;
    g->order.pos_z = 0x10000;
    g->order.state = 2;
}

void test_bearing() {
    oa::kingdoms::KingdomsUnit first{};
    oa::kingdoms::KingdomsUnit second{};
    second.pos_z = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_vtol_bearing_ahead(first, second, 0) == 1);
    second.heading = 0x8000;
    OA_CHECK(oa::kingdoms::sim::orders::sim_vtol_bearing_ahead(first, second, 0) == 0);
    second.heading = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_vtol_bearing_ahead(first, second, 2) == 1);
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_vtol_bearing_ahead(first, second, -1) ==
        oa::kingdoms::sim::orders::sim_vtol_bearing_ahead(first, second, 7)
    );
}

void test_gates() {
    reset();
    g->unit.flags = 0;
    OA_CHECK(strike(0) == 7);
    OA_CHECK(g->constructs == 0);

    reset();
    g->order.state = 9;
    OA_CHECK(strike(0x28) == 5);
    OA_CHECK(g->constructs == 0);

    reset();
    g->order.state = 9;
    g->unit.flags |= one_fire_order_bit;
    g->target.flags = 0;
    g->order.pos_x = 11;
    g->order.pos_y = 12;
    g->order.pos_z = 13;
    OA_CHECK(strike(0x28) == 5);
    OA_CHECK(g->queued_front == 1);
    OA_CHECK(g->spec.target == nullptr);
    OA_CHECK(g->spec.position == &g->order.pos_x);
    OA_CHECK(std::strcmp(g->script, "VTOL_SEEKATTACK") == 0);

    reset();
    g->unit.flags |= OA_KINGDOMS_UNIT_FIRE_ORDER;
    g->order.pos_x = 4;
    OA_CHECK(strike(0x28) == 5);
    OA_CHECK(g->spec.target == &g->target);

    reset();
    g->order.state = 9;
    g->unit.flags |= OA_KINGDOMS_UNIT_FIRE_ORDER;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE | 0x1000u | 1u;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->spec.target == nullptr);

    reset();
    g->order.state = 9;
    g->unit.flags |= OA_KINGDOMS_UNIT_FIRE_ORDER;
    g->target.activity = 0x4;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->spec.target == &g->target);

    reset();
    g->order.state = 9;
    g->unit.flags |= OA_KINGDOMS_UNIT_FIRE_ORDER;
    g->target.flags = OA_KINGDOMS_UNIT_ALIVE;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->spec.target == &g->target);

    reset();
    g->order.state = 9;
    g->order.target = 0;
    g->order.marks = 0x200u;
    g->order.next = 1;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->constructs == 0);

    reset();
    g->order.target = 0;
    g->order.marks = 0x200u;
    g->unit.pos_x = 9;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->queued_front == 1);
    OA_CHECK(g->spec.position == &g->unit.pos_x);
    OA_CHECK(g->spec.target == nullptr);
}

void test_cruise_and_limit() {
    reset();
    g->cruise = 4;
    g->game.altitude_limit = 4;
    g->game.screen_div_x = 0x2c0;
    g->game.screen_div_y = 0x2c0;
    g->unit.pos_x = 0x00100000;
    g->unit.pos_y = 5;
    g->unit.pos_z = 0x01000000;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.x == 0x03300000);
    OA_CHECK(g->point.y == 5);
    OA_CHECK(g->point.z == 0x01000000);
    OA_CHECK(g->radius == 0x80);
    OA_CHECK(g->order.pieces == 0x700u);
    OA_CHECK(g->move_ats == 1);

    reset();
    g->cruise = 4;
    g->game.altitude_limit = 4;
    g->game.screen_div_x = 0x2c0;
    g->game.screen_div_y = 0x2c0;
    g->unit.pos_x = 0xbfffff;
    g->unit.pos_z = 0x02000001;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.x == 49658111);
    OA_CHECK(g->point.z == -3520767);

    reset();
    g->unit.pos_x = 2 << 16;
    g->unit.pos_z = 2 << 16;
    g->order.limit = 3;
    OA_CHECK(strike(0x40) == 0);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(g->span_mode == -1);

    reset();
    g->unit.pos_x = 2 << 16;
    g->unit.pos_z = 2 << 16;
    g->order.limit = 2;
    OA_CHECK(strike(0x40) == 5);
    OA_CHECK(g->sleeps == 0);
}

void test_formation() {
    reset();
    g->inside = 1;
    g->order.extra = 99;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(g->span_mode == 1);
    OA_CHECK(g->span_limit == 5);
    OA_CHECK(g->spec.extra == 0);
    OA_CHECK(g->spec.limit == -4);
    OA_CHECK(g->spec.count == 0);
    OA_CHECK(g->spec.span_a == 0);
    OA_CHECK(g->spec.target == nullptr);
    OA_CHECK(g->spec.position == nullptr);
    OA_CHECK(g->queued == 1);
    OA_CHECK((g->order.marks & 0x8000000u) != 0);
    OA_CHECK(std::strcmp(g->script, "VTOL_Move_Formation") == 0);

    reset();
    g->inside = 1;
    g->order.extra = 100;
    g->order.limit = 0;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(g->spec.extra == -1);
    OA_CHECK(g->spec.limit == -4);

    reset();
    g->inside = 1;
    g->order.extra = 100;
    g->order.limit = 5;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(g->spec.extra == 1);

    reset();
    g->inside = 1;
    g->order.marks = 0x8000000u;
    g->random_state = 2;
    OA_CHECK(strike(0) == 8);
    OA_CHECK(g->rewrites == 1);
    OA_CHECK(g->constructs == 0);

    reset();
    g->inside = 1;
    g->order.marks = 0x8000000u;
    g->order.next = 1;
    g->next.marks = 0x1000000u;
    g->random_state = 2;
    OA_CHECK(strike(0) == 8);
    OA_CHECK(g->rewrites == 0);

    reset();
    g->order.marks = 0x8000000u;
    g->order.state = 9;
    g->random_state = 25;
    OA_CHECK(strike(0) == 7);
    OA_CHECK((g->order.marks & 0x8000000u) == 0);
}

void test_states_and_step() {
    reset();
    g->order.state = 0;
    g->order.pos_x = 3;
    g->target.pos_x = 9;
    OA_CHECK(strike(0) == 1);
    OA_CHECK(g->begins == 1);
    OA_CHECK(g->begin_third == 0);
    OA_CHECK(g->begin_fourth == 0);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.pos_x == 3);

    reset();
    g->order.state = 0;
    g->unit.motion = 0;
    OA_CHECK(strike(0) == 7);

    reset();
    g->order.state = 1;
    g->weapon_result = 0x100;
    OA_CHECK(strike(0) == 1);
    OA_CHECK(g->busy == 3u);
    OA_CHECK(g->cleared == 0x100u);
    OA_CHECK(g->store_aims == 1);
    OA_CHECK(g->write_aims == 1);
    OA_CHECK(g->aim_slot == 0u);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    g->order.state = 2;
    g->unit.stage = 5;
    g->unit.footprint_x = 4;
    g->target.footprint_x = 3;
    g->random_state = 1;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(g->write_aims == 1);
    OA_CHECK(g->spec.count == 176);
    OA_CHECK(g->queued == 1);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(std::strcmp(g->script, "VTOL_StepOut") == 0);

    reset();
    g->order.state = 2;
    g->unit.stage = 5;
    g->script_byte = 0;
    g->random_state = 1;
    OA_CHECK(strike(0) == 8);
    OA_CHECK(g->destroyed == 1);
    OA_CHECK(g->queued == 0);
}

void test_approach_and_ranges() {
    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10001;
    g->weapon.air_to_air_distance = 4;
    g->random_state = 1;
    g->order.count = 9;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->point.x == 0);
    OA_CHECK(g->point.z == static_cast<int32_t>(0x10001 - 0x40000));
    OA_CHECK(g->face == 32768);

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10001;
    g->weapon.air_to_air_distance = 4;
    g->random_state = 1;
    g->unit_motion.surge = 51;
    g->unit.speed_limit = 101;
    g->unit.heading = 0;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.x == 0);
    OA_CHECK(g->point.z == static_cast<int32_t>(0x10001 - 0x200000 + 0x40000));

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10001;
    g->weapon.air_to_air_distance = 4;
    g->random_state = 1;
    g->unit_motion.surge = 65536;
    g->unit.speed_limit = 131072;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.z == static_cast<int32_t>(0x10001 - 0x40000));

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10001;
    g->weapon.air_to_air_distance = 4;
    g->random_state = 1;
    g->unit_motion.surge = 51;
    g->unit_motion.surface = 0x800;
    g->unit.speed_limit = 101;
    g->def.road_multiplier = 0x20000;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.z == static_cast<int32_t>(0x10001 - 0x40000));

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10001;
    g->weapon.air_to_air_distance = 4;
    g->random_state = 1;
    g->unit_motion.surge = 51;
    g->unit_motion.surface = 0x1000;
    g->unit.speed_limit = 101;
    g->def.water_multiplier = 0x20000;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->point.z == static_cast<int32_t>(0x10001 - 0x40000));
    OA_CHECK(g->sleep_ticks == 14);
    OA_CHECK(g->order.pieces == 0x68u);
    OA_CHECK(g->attack_moves == 1);

    reset();
    place_bearing(0x4400, 0x400);
    g->order.pos_z = 0x10000 + (1 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(std::strcmp(g->script, "VTOL_EVADE") == 0);
    OA_CHECK(g->null_bounds == 1);
    OA_CHECK(g->order.pieces == 0u);

    reset();
    place_bearing(0x4400, 0x400);
    g->order.pos_z = 0x10000 + (2 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->attack_moves == 1);

    reset();
    place_bearing(0x2400, 0x4000);
    g->order.pos_z = 0x10000 + (4 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 2);

    reset();
    place_bearing(0x2400, 0x4000);
    g->order.pos_z = 0x10000 + (3 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 0);

    reset();
    place_bearing(0x4400, 0);
    g->order.pos_z = 0x10000 + (13 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 2);

    reset();
    place_bearing(0x4400, 0);
    g->order.pos_z = 0x10000 + (9 << 16);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 0);

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10000 + (41 << 16);
    g->order.extra = 1;
    g->random_state = 2;
    g->picked.slot_index = 2;
    g->chosen_result = 1;
    OA_CHECK(strike(0) == 5);
    OA_CHECK(g->chosen_calls == 1);

    reset();
    place_bearing(0, 0);
    g->order.pos_z = 0x10000 + (40 << 16);
    g->order.extra = 1;
    g->random_state = 2;
    g->picked.slot_index = 2;
    g->chosen_result = 1;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->chosen_calls == 0);

    reset();
    place_bearing(0, 0x8000);
    g->random_state = 13;
    g->order.count = 57;
    OA_CHECK(strike(0) == 0);
    OA_CHECK(g->queued == 1);

    reset();
    place_bearing(0x8000, 0x8000);
    g->random_state = 12;
    g->order.count = 3;
    OA_CHECK(strike(0) == 0);

    reset();
    place_bearing(0, 0x8000);
    g->order.pos_z = 0x10001;
    g->random_state = 9;
    g->order.count = 15;
    OA_CHECK(strike(0) == 2);
    OA_CHECK(g->order.count == 25);
    OA_CHECK(g->point.x == -273280);
    OA_CHECK(g->point.z == -302943);

    reset();
    place_bearing(0, 0x8000);
    g->random_state = 13;
    g->order.count = 56;
    OA_CHECK(strike(0) == 2);
}

void test_ground() {
    reset();
    g->def.trait_flags = 0;
    OA_CHECK(ground(0) == 7);

    reset();
    g->order.state = 9;
    g->def_weapon.flags = 0x20u;
    OA_CHECK(ground(0) == 5);
    OA_CHECK(g->constructs == 0);

    reset();
    g->order.state = 0;
    g->target.pos_x = 9;
    g->target.pos_y = 8;
    g->target.pos_z = 7;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->begins == 1);
    OA_CHECK(g->begin_third == 0);
    OA_CHECK(g->begin_fourth == 0);
    OA_CHECK(g->sleeps == 0);
    OA_CHECK(g->order.count == 0);
    OA_CHECK(g->order.pos_x == 9);
    OA_CHECK(g->order.pos_y == 8);
    OA_CHECK(g->order.pos_z == 7);

    reset();
    g->order.state = 1;
    g->order.target = 0;
    g->order.pos_z = 200 << 16;
    OA_CHECK(ground(0) == 2);
    OA_CHECK(g->busy == 3u);
    OA_CHECK(g->radius == 10 + 0x90);
    OA_CHECK(g->order.pieces == 0x768u);
    OA_CHECK(g->sleep_ticks == 0xf);
    OA_CHECK(g->point.z == 200 << 16);

    reset();
    g->order.state = 1;
    g->order.target = 0;
    g->order.pos_z = 168 << 16;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->move_ats == 0);
    OA_CHECK(g->busy_calls == 1);

    reset();
    g->order.state = 2;
    g->order.target = 0;
    g->weapon_result = 0x100;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->cleared == 0x100u);
    OA_CHECK(g->aim_grounds == 1);
    OA_CHECK(g->aim_slot == 0u);

    reset();
    g->order.state = 3;
    g->order.target = 0;
    g->unit.pos_z = 26 << 16;
    g->random_state = 1;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->point.z == 26 << 16);
    OA_CHECK(g->order.pieces == 0xe70768u);
    OA_CHECK(g->sleep_ticks == 23);
    OA_CHECK(g->radius == 4);

    reset();
    g->order.state = 3;
    g->order.target = 0;
    g->unit.pos_z = 27 << 16;
    g->random_state = 1;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->point.z == 8 << 16);

    reset();
    g->order.state = 3;
    g->order.target = 0;
    g->unit.pos_z = 26 << 16;
    g->random_state = 100;
    OA_CHECK(ground(0) == 1);
    OA_CHECK(g->point.x == -208624);
    OA_CHECK(g->point.z == 1691040);

    reset();
    g->order.state = 4;
    g->unit.stage = 4;
    g->random_state = 2;
    g->target.motion = 0;
    OA_CHECK(ground(0xe00000u) == 1);
    OA_CHECK(g->sleep_ticks == 1);
    OA_CHECK(g->order.state == 4);

    reset();
    g->order.state = 4;
    g->unit.stage = 5;
    g->unit.footprint_x = 6;
    g->order.count = 4;
    g->random_state = 1;
    OA_CHECK(ground(0) == 8);
    OA_CHECK(g->spec.count == 400);
    OA_CHECK(g->order.pieces == 0u);
    OA_CHECK(g->order.count == 5);

    reset();
    g->order.state = 4;
    g->unit.stage = 5;
    g->unit.footprint_x = 6;
    g->order.count = 3;
    g->random_state = 1;
    OA_CHECK(ground(0) == 4);
    OA_CHECK(g->order.state == 1);
    OA_CHECK(g->sleep_ticks == 1);

    reset();
    g->order.state = 5;
    g->order.target = 0;
    g->order.pos_x = 100;
    g->order.pos_y = 7;
    g->order.pos_z = 200;
    g->random_state = 1;
    OA_CHECK(ground(0) == 4);
    OA_CHECK(g->point.x == 910660);
    OA_CHECK(g->point.y == 7);
    OA_CHECK(g->point.z == 112536);
    OA_CHECK(g->order.pieces == 0x768u);
    OA_CHECK(g->order.state == 3);
    OA_CHECK(g->radius == 4);
    OA_CHECK(g->height == 3);
    OA_CHECK(g->sleeps == 0);

    reset();
    OA_CHECK(ground(0x40) == 0);
    OA_CHECK(g->sleep_ticks == 1);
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
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_unset_script() {
    AirHooks bare = hooks();
    bare.script_id_of = nullptr;
    (void)oa::kingdoms::sim::orders::sim_order_air_strike(
        g->unit, g->order, 0, g->game, g->random_state, g->store, bare
    );
}

void call_full_orders() {
    g->store.order_capacity = 0;
    (void)strike(0);
}

void call_full_moves() {
    g->store.move_capacity = 0;
    g->cruise = 4;
    g->game.altitude_limit = 4;
    (void)strike(0);
}

void call_missing_unit() {
    g->order.state = 2;
    g->order.target = 0;
    g->order.marks = 0;
    (void)strike(0);
}

void test_ends() {
    reset();
    g->order.target = 0;
    g->order.marks = 0x200u;
    expect_program_end("not implemented: script_id_of\n", call_unset_script);

    reset();
    g->order.target = 0;
    g->order.marks = 0x200u;
    expect_program_end("list full: air orders\n", call_full_orders);

    reset();
    expect_program_end("list full: air moves\n", call_full_moves);

    reset();
    expect_program_end("not implemented: unit\n", call_missing_unit);
}
#endif

} // namespace

int main() {
    std::printf("air strike orders\n");
    OA_CHECK(oa::kingdoms::sim::orders::air_strike_not_implemented.size() == 0);
    test_bearing();
    test_gates();
    test_cruise_and_limit();
    test_formation();
    test_states_and_step();
    test_approach_and_ranges();
    test_ground();
#ifndef _WIN32
    test_ends();
#endif
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads, the gate that starts them, and the reaction to a nearby unit.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::ActivateGate;
using oa::kingdoms::sim::orders::ActivateReadiness;
using oa::kingdoms::sim::orders::BuilderSquadHooks;
using oa::kingdoms::sim::orders::MapCell;
using oa::kingdoms::sim::orders::MotionView;
using oa::kingdoms::sim::orders::RepairCollector;
using oa::kingdoms::sim::orders::RepairTargetList;
using oa::kingdoms::sim::orders::Squad;
using oa::kingdoms::sim::orders::SquadGroup;
using oa::kingdoms::sim::orders::SquadHelper;
using oa::kingdoms::sim::orders::UnitRange;
using oa::kingdoms::sim::orders::k_repair_target_limit;
using oa::kingdoms::sim::orders::sim_activate_around_unit;
using oa::kingdoms::sim::orders::sim_activate_gate;
using oa::kingdoms::sim::orders::sim_average_squad_position;
using oa::kingdoms::sim::orders::sim_collect_repair_target;
using oa::kingdoms::sim::orders::sim_count_ready_builders;
using oa::kingdoms::sim::orders::sim_count_squad_class;
using oa::kingdoms::sim::orders::sim_count_units_near_point;
using oa::kingdoms::sim::orders::sim_find_empty_squad_slot;
using oa::kingdoms::sim::orders::sim_init_squad_helper;
using oa::kingdoms::sim::orders::sim_jitter_near_unit;
using oa::kingdoms::sim::orders::sim_react_to_nearby_unit;
using oa::kingdoms::sim::orders::sim_sum_squad_footprint_area;
using oa::kingdoms::sim::orders::sim_sum_squad_footprint_span;
using oa::kingdoms::sim::orders::sim_sum_squad_weapon_field;
using oa::kingdoms::sim::orders::sim_unit_matches_build_class;
using oa::kingdoms::sim::orders::sim_walk_builder_orders;
using oa::kingdoms::sim::orders::unit_credit_state;
using oa::kingdoms::sim::orders::unit_occupy_follow;
using oa::kingdoms::sim::orders::unit_squad_index;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_structure = 0x02000000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr uint32_t k_airbase = 0x04000000u;

struct World {
    BuilderSquadHooks hooks{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    KingdomsPlayer seat{};
    KingdomsPlayer other_seat{};
    MotionView motion{};
    MapCell cell{};
    UnitRange units{};
    UnitRange seat_range{};
    int32_t clock = 0;
    int32_t ranged_index = -1;
    const char* script_name = nullptr;
    uint8_t script_id = 0x2a;
    int32_t issued[8]{};
    KingdomsUnit* issued_unit = nullptr;
    int32_t marks[4]{};
    int32_t mark_count = 0;
    int32_t notify_code = -1;
    int32_t cleared = -1;
    bool queued = false;
    int32_t queue_flag = -1;
    int32_t* queue_position = nullptr;
    bool alarmed = false;
    bool sounded = false;
    int32_t sound_checks = 0;
    int32_t set_slot = -1;
    int32_t set_count = 0;
    int32_t worth = 1;
    int32_t in_range_slot = -1;
    int32_t interest = 1;
    int32_t reach = 0;
    int32_t query_methods[6]{};
    int32_t query_count = 0;
    int32_t probe_range = -1;
    uint8_t activity_value = 0;
    uint8_t selected = 0;
    uint8_t query = 0;
    bool repair_yes = true;
    bool reclaim_yes = false;
    const KingdomsUnit* quiet_interest = nullptr;
    const KingdomsUnit* other_def_unit = nullptr;
    KingdomsUnitDef other_definition{};
    KingdomsUnit* kept_target = nullptr;
    bool cell_filter = false;
    int32_t cell_x = 0;
    int32_t cell_z = 0;
    int32_t repair_calls = 0;
    int32_t reclaim_calls = 0;
    KingdomsUnit* carrier_out = nullptr;
    Squad* ours = nullptr;
    Squad* other = nullptr;
    int32_t assign_count = 0;
    int32_t last_assign = -1;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

const oa::kingdoms::KingdomsUnitDef* def_of(void*, const KingdomsUnit& unit) {
    if (active->other_def_unit != nullptr && &unit == active->other_def_unit) {
        return &active->other_definition;
    }
    return &active->definition;
}

const KingdomsWeapon* slot_weapon(void*, const KingdomsUnit&, int32_t) {
    return &active->weapon;
}

const KingdomsWeapon* defined_weapon(void*, const KingdomsUnitDef&, int32_t) {
    return &active->weapon;
}

KingdomsUnit* carrier_of(void*, const KingdomsUnit&) {
    return active->carrier_out;
}

KingdomsPlayer* owner_of(void*, const KingdomsUnit& unit) {
    if (unit.seat_byte == 1) {
        return &active->other_seat;
    }
    return &active->seat;
}

const MotionView* motion_of(void*, const KingdomsUnit&) {
    return &active->motion;
}

uint32_t node_marks(void*, const KingdomsUnit&) {
    return 0;
}

uint32_t node_marks_clear(void*, const KingdomsUnit&) {
    return 0x8u;
}

uint32_t node_marks_one(void*, const KingdomsUnit&) {
    return 1u;
}

const MapCell* map_cell(void*, int32_t x, int32_t z) {
    if (active->cell_filter && (x != active->cell_x || z != active->cell_z)) {
        return nullptr;
    }
    return &active->cell;
}

UnitRange unit_array(void*, const KingdomsGame&) {
    return active->units;
}

UnitRange seat_units(void*, const KingdomsPlayer& seat) {
    if (seat.index == active->ranged_index) {
        return active->seat_range;
    }
    return {};
}

int32_t accept_repair(void*, KingdomsUnit* carrier, KingdomsUnit&) {
    ++active->repair_calls;
    active->carrier_out = carrier;
    return active->repair_yes ? 1 : 0;
}

int32_t accept_reclaim(void*, KingdomsUnit*, KingdomsUnit&) {
    ++active->reclaim_calls;
    return active->reclaim_yes ? 1 : 0;
}

void take_from(oa::kingdoms::sim::orders::SquadRoster& roster, KingdomsUnit& unit) {
    if (roster.units == nullptr) {
        return;
    }
    int32_t write = 0;
    for (int32_t index = 0; index < roster.count; ++index) {
        if (roster.units[index] != &unit) {
            roster.units[write] = roster.units[index];
            ++write;
        }
    }
    roster.count = write;
}

void assign_squad(void*, KingdomsUnit& unit, int32_t index) {
    ++active->assign_count;
    active->last_assign = index;
    unit_squad_index(unit) = static_cast<uint32_t>(index);
    if (active->ours != nullptr) {
        take_from(active->ours->units, unit);
    }
    if (active->other != nullptr) {
        take_from(active->other->units, unit);
    }
    oa::kingdoms::sim::orders::Squad* dest = nullptr;
    if (active->ours != nullptr && active->ours->index == index) {
        dest = active->ours;
    }
    if (active->other != nullptr && active->other->index == index) {
        dest = active->other;
    }
    if (dest == nullptr || dest->units.count >= dest->units.capacity) {
        return;
    }
    dest->units.units[dest->units.count] = &unit;
    ++dest->units.count;
}

int32_t order_reach(void*, int32_t, int32_t) {
    return active->reach;
}

int32_t unit_worth(void*, const KingdomsUnit&) {
    return active->worth;
}

int32_t hud_interest(void*, const KingdomsPlayer*, const KingdomsUnit& unit) {
    if (active->quiet_interest != nullptr && &unit == active->quiet_interest) {
        return 0;
    }
    return active->interest;
}

uint8_t probe_placement(void*, int32_t, int32_t, int32_t, int32_t range_pair, int32_t, int32_t) {
    active->probe_range = range_pair;
    return 1;
}

void phase_mark(void*, oa::kingdoms::KingdomsPhaseTimer&, int32_t mark) {
    if (active->mark_count < 4) {
        active->marks[active->mark_count] = mark;
    }
    ++active->mark_count;
}

uint8_t lookup_script(void*, const char* name) {
    active->script_name = name;
    return active->script_id;
}

void issue_order(
    void*,
    uint8_t,
    int32_t first,
    int32_t second,
    KingdomsUnit* unit,
    int32_t third,
    int32_t fourth,
    int32_t fifth,
    int32_t sixth,
    int32_t seventh,
    int32_t eighth
) {
    active->issued[0] = first;
    active->issued[1] = second;
    active->issued[2] = third;
    active->issued[3] = fourth;
    active->issued[4] = fifth;
    active->issued[5] = sixth;
    active->issued[6] = seventh;
    active->issued[7] = eighth;
    active->issued_unit = unit;
}

void notify_unit(void*, KingdomsUnit&, int32_t code) {
    active->notify_code = code;
}

void clear_script(void*, KingdomsUnit&, int32_t code) {
    active->cleared = code;
}

int32_t* react_clock(void*, KingdomsPlayer&) {
    return &active->clock;
}

uint8_t selected_weapon(void*, const KingdomsUnit&) {
    return active->selected;
}

int32_t in_range(void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t slot) {
    if (active->in_range_slot < 0) {
        return 1;
    }
    return static_cast<int32_t>(slot) == active->in_range_slot ? 1 : 0;
}

uint8_t weapon_query(void*, const KingdomsWeapon&, int32_t method) {
    if (active->query_count < 6) {
        active->query_methods[active->query_count] = method;
    }
    ++active->query_count;
    return active->query;
}

int32_t bad_target(void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
    return 0;
}

KingdomsUnit* current_target(void*, const KingdomsUnit&, uint32_t) {
    return active->kept_target;
}

void set_target(void*, KingdomsUnit&, KingdomsUnit&, uint32_t slot) {
    active->set_slot = static_cast<int32_t>(slot);
    ++active->set_count;
}

int32_t queue_order(
    void*, KingdomsUnit&, KingdomsUnit&, int32_t, int32_t* position, int32_t, int32_t flag
) {
    active->queued = true;
    active->queue_flag = flag;
    active->queue_position = position;
    return 1;
}

uint8_t activity_byte(void*, const KingdomsUnit&) {
    return active->activity_value;
}

uint32_t local_flags(void*, const KingdomsUnit&) {
    return 1u;
}

uint32_t local_flags_quiet(void*, const KingdomsUnit&) {
    return 0x80u;
}

void play_alarm(void*, KingdomsUnit&) {
    active->alarmed = true;
}

int32_t sound_playing(void*, KingdomsUnit&) {
    ++active->sound_checks;
    return 0;
}

void play_unit_sound(void*, KingdomsUnit&) {
    active->sounded = true;
}

void bind(World& world) {
    active = &world;
    world.hooks.unit_definition = def_of;
    world.hooks.slot_weapon = slot_weapon;
    world.hooks.defined_weapon = defined_weapon;
    world.hooks.unit_carrier = carrier_of;
    world.hooks.unit_owner = owner_of;
    world.hooks.unit_motion = motion_of;
    world.hooks.node_marks = node_marks;
    world.hooks.map_cell = map_cell;
    world.hooks.unit_array = unit_array;
    world.hooks.seat_units = seat_units;
    world.hooks.accept_repair = accept_repair;
    world.hooks.accept_reclaim = accept_reclaim;
    world.hooks.assign_squad = assign_squad;
    world.hooks.order_reach = order_reach;
    world.hooks.unit_worth = unit_worth;
    world.hooks.hud_interest = hud_interest;
    world.hooks.probe_placement = probe_placement;
    world.hooks.phase_mark = phase_mark;
    world.hooks.lookup_script = lookup_script;
    world.hooks.issue_order = issue_order;
    world.hooks.notify_unit = notify_unit;
    world.hooks.clear_script = clear_script;
    world.hooks.react_clock = react_clock;
    world.hooks.selected_weapon = selected_weapon;
    world.hooks.in_range = in_range;
    world.hooks.weapon_query = weapon_query;
    world.hooks.bad_target = bad_target;
    world.hooks.current_target = current_target;
    world.hooks.set_target = set_target;
    world.hooks.queue_order = queue_order;
    world.hooks.activity_byte = activity_byte;
    world.hooks.local_flags = local_flags;
    world.hooks.play_alarm = play_alarm;
    world.hooks.sound_playing = sound_playing;
    world.hooks.play_unit_sound = play_unit_sound;
}

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.type_index = 1;
    return unit;
}

void check_classes() {
    World world;
    bind(world);
    OA_CHECK(!sim_unit_matches_build_class(nullptr, 0, world.hooks));
    KingdomsUnit dead{};
    OA_CHECK(!sim_unit_matches_build_class(&dead, 0, world.hooks));
    KingdomsUnit held = living();
    held.flags = k_alive | k_held;
    OA_CHECK(!sim_unit_matches_build_class(&held, 0, world.hooks));
    KingdomsUnit unit = living();
    unit.flags = k_alive | 0x1u;
    OA_CHECK(sim_unit_matches_build_class(&unit, 0, world.hooks));
    OA_CHECK(!sim_unit_matches_build_class(&unit, 1, world.hooks));
    unit.flags = k_alive | k_structure;
    OA_CHECK(sim_unit_matches_build_class(&unit, 1, world.hooks));
    unit = living();
    unit.motion = 1;
    world.definition.build_list_a = 1;
    OA_CHECK(sim_unit_matches_build_class(&unit, 2, world.hooks));
    world.definition.capability_flags = 0x00040000u;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 2, world.hooks));
    world.definition.capability_flags = 0;
    unit.motion = 0;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 2, world.hooks));
    unit.motion = 1;
    unit.node_list = 0;
    OA_CHECK(sim_unit_matches_build_class(&unit, 3, world.hooks));
    unit.node_list = 1;
    world.hooks.node_marks = node_marks;
    OA_CHECK(sim_unit_matches_build_class(&unit, 3, world.hooks));
    world.hooks.node_marks = node_marks_clear;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 3, world.hooks));
    world.hooks.node_marks = node_marks_one;
    OA_CHECK(sim_unit_matches_build_class(&unit, 3, world.hooks));
    world.hooks.node_marks = node_marks;
    unit = living();
    world.definition.build_list_a = 0;
    unit.flags = k_alive | k_armed;
    OA_CHECK(sim_unit_matches_build_class(&unit, 4, world.hooks));
    world.definition.trait_flags = 0x00000800u;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 4, world.hooks));
    OA_CHECK(sim_unit_matches_build_class(&unit, 5, world.hooks));
    world.definition.trait_flags = 0;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 5, world.hooks));
    unit.motion = 1;
    world.definition.trait_flags = 0x00080000u;
    world.definition.min_water_depth = 1;
    OA_CHECK(sim_unit_matches_build_class(&unit, 6, world.hooks));
    world.definition.min_water_depth = 0;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 6, world.hooks));
    world.definition.build_list_a = 0;
    OA_CHECK(sim_unit_matches_build_class(&unit, 7, world.hooks));
    world.definition.build_list_a = 4;
    OA_CHECK(!sim_unit_matches_build_class(&unit, 7, world.hooks));
    OA_CHECK(!sim_unit_matches_build_class(&unit, 8, world.hooks));
    OA_CHECK(!sim_unit_matches_build_class(&unit, -1, world.hooks));
}

void check_gate_and_slot() {
    ActivateGate gate{};
    gate.fallback = 0x42;
    ActivateReadiness ready{};
    OA_CHECK(sim_activate_gate(gate, ready) == 0x42);
    ready.secondary = 1;
    OA_CHECK(sim_activate_gate(gate, ready) == 0x42);
    ready.primary = 1;
    KingdomsPlayer head{};
    gate.head = &head;
    OA_CHECK(sim_activate_gate(gate, ready) == 0x42);
    head.occupied = 1;
    head.status = 0;
    OA_CHECK(sim_activate_gate(gate, ready) == 0x42);
    head.status = 2;
    OA_CHECK(sim_activate_gate(gate, ready) == 0x42);
    head.status = 1;
    OA_CHECK(sim_activate_gate(gate, ready) == 1);

    SquadGroup group{};
    SquadHelper helpers[21]{};
    Squad squads[21]{};
    for (int32_t slot = 0; slot < 21; ++slot) {
        helpers[slot].squad = &squads[slot];
        group.slots[slot] = &helpers[slot];
    }
    OA_CHECK(sim_find_empty_squad_slot(group) == 2);
    KingdomsUnit* one = nullptr;
    squads[2].units.units = &one;
    squads[2].units.count = 0;
    OA_CHECK(sim_find_empty_squad_slot(group) == 2);
    squads[2].units.count = 1;
    OA_CHECK(sim_find_empty_squad_slot(group) == 3);
    for (int32_t slot = 2; slot <= 20; ++slot) {
        squads[slot].units.units = &one;
        squads[slot].units.count = 1;
    }
    OA_CHECK(sim_find_empty_squad_slot(group) == 0);
    squads[20].units.units = nullptr;
    squads[20].units.count = 0;
    OA_CHECK(sim_find_empty_squad_slot(group) == 20);

    SquadHelper helper{};
    group.mark = 0x5a;
    sim_init_squad_helper(helper, group, squads[0]);
    OA_CHECK(helper.group == &group);
    OA_CHECK(helper.squad == &squads[0]);
    OA_CHECK(helper.excluded == nullptr);
    OA_CHECK(helper.seat_mark == 0x5a);
}

void check_sums() {
    World world;
    bind(world);
    KingdomsUnit units[2]{};
    units[0] = living();
    units[1] = living();
    units[0].footprint_x = 3;
    units[0].footprint_z = 4;
    units[1].footprint_x = 2;
    units[1].footprint_z = 5;
    units[0].pos_x = 2 << 16;
    units[0].pos_y = 4 << 16;
    units[0].pos_z = 6 << 16;
    units[1].pos_x = 4 << 16;
    units[1].pos_y = 6 << 16;
    units[1].pos_z = 8 << 16;
    units[0].flags = k_alive | k_armed;
    units[1].flags = k_alive;
    KingdomsUnit* pointers[2] = {&units[0], &units[1]};
    Squad squad{};
    squad.units.units = pointers;
    squad.units.count = 2;
    squad.units.capacity = 2;
    SquadHelper helper{};
    helper.squad = &squad;
    world.weapon.damage_default = 10;
    world.weapon.reload_time = 0;
    OA_CHECK(sim_count_squad_class(helper, 0, world.hooks) == 2);
    OA_CHECK(sim_sum_squad_footprint_area(helper, 0, world.hooks) == 22);
    OA_CHECK(sim_sum_squad_footprint_span(helper, 0, world.hooks) == 14);
    OA_CHECK(sim_sum_squad_weapon_field(helper, 0, world.hooks) == 10);
    world.weapon.reload_time = 4;
    OA_CHECK(sim_sum_squad_weapon_field(helper, 0, world.hooks) == 2);
    world.weapon.reload_time = 3;
    OA_CHECK(sim_sum_squad_weapon_field(helper, 0, world.hooks) == 3);
    int32_t position[3] = {-1, -1, -1};
    OA_CHECK(sim_average_squad_position(helper, position, 0, world.hooks));
    OA_CHECK(position[0] == (3 << 16));
    OA_CHECK(position[1] == (5 << 16));
    OA_CHECK(position[2] == (7 << 16));
    squad.units.count = 0;
    position[0] = 9;
    OA_CHECK(!sim_average_squad_position(helper, position, 0, world.hooks));
    OA_CHECK(position[0] == 9);
    units[0].pos_x = static_cast<int32_t>(-3) << 16;
    squad.units.count = 1;
    OA_CHECK(sim_average_squad_position(helper, position, 0, world.hooks));
    OA_CHECK(position[0] == (static_cast<int32_t>(-3) << 16));

    units[0].flags = k_alive | k_armed | 0x20u;
    units[0].build_remaining = 0.0f;
    unit_occupy_follow(units[0]) = 0;
    units[0].health = 3;
    units[0].carrier = 0;
    world.definition.max_damage = 4;
    squad.units.count = 1;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 1);
    units[0].health = 2;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
    units[0].health = 3;
    units[0].build_remaining = 1.0f;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
    units[0].build_remaining = 0.0f;
    units[0].flags = k_alive | k_armed;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
    units[0].flags = k_alive | k_armed | 0x20u;
    unit_occupy_follow(units[0]) = 1;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
    unit_occupy_follow(units[0]) = 0;
    units[0].carrier = 1;
    KingdomsUnit carrier = living();
    world.carrier_out = &carrier;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
    carrier.flags = k_alive | k_airbase;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 1);
    units[0].carrier = 0;
    units[0].flags = k_alive | k_armed | 0x1u;
    units[0].health = 3;
    OA_CHECK(sim_count_ready_builders(helper, 0, world.hooks) == 0);
}

void check_near() {
    World world;
    bind(world);
    KingdomsUnit units[2]{};
    units[0] = living();
    units[1] = living();
    unit_squad_index(units[0]) = 3;
    unit_squad_index(units[1]) = 9;
    units[0].pos_x = 0;
    units[1].pos_x = 0;
    Squad squad{};
    squad.index = 3;
    squad.player = &world.seat;
    world.seat.index = 4;
    world.ranged_index = 4;
    world.seat_range = {&units[0], &units[1]};
    SquadHelper helper{};
    helper.squad = &squad;
    const int32_t point[3] = {0x20000, 99, 0};
    OA_CHECK(sim_count_units_near_point(helper, point, 2, world.hooks) == 1);
    OA_CHECK(sim_count_units_near_point(helper, point, 3, world.hooks) == 1);
    OA_CHECK(sim_count_units_near_point(helper, point, 1, world.hooks) == 0);
    const int32_t negative[3] = {-0x20000, 0, 0};
    OA_CHECK(sim_count_units_near_point(helper, negative, 2, world.hooks) == 1);
    const int32_t tight[3] = {146544, 0, 0};
    OA_CHECK(sim_count_units_near_point(helper, tight, 2, world.hooks) == 0);
    OA_CHECK(sim_count_units_near_point(helper, tight, 3, world.hooks) == 1);
    world.seat_range = {&units[1], &units[0]};
    OA_CHECK(sim_count_units_near_point(helper, point, 3, world.hooks) == 0);
    world.seat_range = {&units[0], &units[1]};
    units[0].flags = k_alive | k_held;
    OA_CHECK(sim_count_units_near_point(helper, point, 3, world.hooks) == 0);
    units[0].flags = 0;
    OA_CHECK(sim_count_units_near_point(helper, point, 3, world.hooks) == 0);
}

void check_collect() {
    World world;
    bind(world);
    world.seat.index = 2;
    KingdomsUnit candidate = living();
    KingdomsUnit* storage[2] = {};
    RepairTargetList list{};
    list.units = storage;
    list.capacity = 2;
    RepairCollector collector{};
    collector.seat = &world.seat;
    collector.targets = &list;
    collector.carrier = &candidate;
    sim_collect_repair_target(collector, candidate, world.hooks);
    OA_CHECK(list.count == 0);
    collector.carrier = nullptr;
    candidate.flags = k_alive | k_held;
    sim_collect_repair_target(collector, candidate, world.hooks);
    OA_CHECK(list.count == 0);
    candidate.flags = k_alive | 0xcu;
    sim_collect_repair_target(collector, candidate, world.hooks);
    OA_CHECK(list.count == 0);
    candidate.flags = k_alive;
    candidate.credit_seat = 2;
    unit_credit_state(candidate) = 7;
    sim_collect_repair_target(collector, candidate, world.hooks);
    OA_CHECK(list.count == 0);
    unit_credit_state(candidate) = 0;
    candidate.flags = k_alive | 0x1u;
    world.repair_yes = false;
    world.reclaim_yes = true;
    sim_collect_repair_target(collector, candidate, world.hooks);
    OA_CHECK(list.count == 1);
    OA_CHECK(storage[0] == &candidate);
    OA_CHECK(world.reclaim_calls == 1);
    list.count = 2;
    world.repair_yes = true;
    bool aborted = false;
#ifndef _WIN32
    const pid_t child = fork();
    if (child == 0) {
        sim_collect_repair_target(collector, candidate, world.hooks);
        _exit(0);
    }
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    aborted = WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
#endif
    OA_CHECK(aborted);
}

void check_activate() {
    World world;
    bind(world);
    KingdomsUnit self = living();
    KingdomsUnit other = living();
    self.seat_byte = 3;
    other.seat_byte = 3;
    self.footprint_x = 0;
    self.footprint_z = 0;
    self.cell[0] = 4;
    self.cell[1] = 5;
    other.motion = 1;
    other.flags = k_alive;
    world.motion.yard = 1;
    world.cell.unit_index = 1;
    KingdomsUnit array[2]{};
    array[1] = other;
    world.units = {&array[0], &array[1]};
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Activate") == 0);
    OA_CHECK(world.issued_unit == &self);
    OA_CHECK(world.issued[0] == 1 && world.issued[1] == 1);
    OA_CHECK(world.issued[2] == 0 && world.issued[6] == 1 && world.issued[7] == 0);
    self.activity = 1;
    world.cell.unit_index = 0;
    world.script_name = nullptr;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Deactivate") == 0);

    self.activity = 0;
    world.script_name = nullptr;
    world.motion.yard = 0;
    world.cell.unit_index = 1;
    world.cell.mark = 1;
    array[1].footprint_x = 1;
    array[1].footprint_z = 1;
    array[1].cell[0] = 0;
    array[1].cell[1] = 0;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name == nullptr);

    world.cell_filter = true;
    world.cell.mark = 0;
    world.motion.yard = 1;
    world.cell.unit_index = 1;
    self.activity = 0;
    self.footprint_x = 0;
    self.footprint_z = 0;
    world.cell_x = self.cell[0] - 1;
    world.cell_z = self.cell[1];
    world.script_name = nullptr;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Activate") == 0);

    self.footprint_x = -1;
    world.script_name = nullptr;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Activate") == 0);

    self.footprint_x = 0;
    self.footprint_z = -1;
    world.cell_x = self.cell[0];
    world.cell_z = self.cell[1] - 1;
    world.script_name = nullptr;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Activate") == 0);

    self.footprint_z = 0;
    world.script_name = nullptr;
    sim_activate_around_unit(*game, self, world.hooks);
    OA_CHECK(world.script_name != nullptr && std::strcmp(world.script_name, "Activate") == 0);
    world.cell_filter = false;
}

void check_jitter() {
    World world;
    bind(world);
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    world.motion.gate = 0;
    world.weapon.range = 16;
    world.definition.capability_flags = 0x80000000u;
    game->units_per_player = 0x14;
    game->phase_timer.phase_marks = 1;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    game->players[0].unit_limit = 0x14;
    KingdomsUnit candidate = living();
    candidate.flags = k_alive | 0x1u;
    candidate.activity = 1;
    candidate.build_remaining = 0.0f;
    world.ranged_index = 0;
    world.seat_range = {&candidate, &candidate};
    uint32_t state = 1;
    KingdomsUnit* found =
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);
    OA_CHECK(world.mark_count == 2);
    OA_CHECK(world.marks[0] == 0x21 && world.marks[1] == 0x22);
    uint32_t armed_preview = 1;
    oa::base::game_math::random_bounded(armed_preview, 3);
    OA_CHECK(state == armed_preview);
    world.mark_count = 0;
    game->phase_timer.phase_marks = 0;
    found = sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);
    OA_CHECK(world.mark_count == 0);
    builder.flags = k_alive;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == nullptr
    );
    builder.flags = k_alive | k_armed;
    game->players[0].occupied = 0;
    game->players[10].occupied = 1;
    game->players[10].status = 1;
    game->players[10].index = 4;
    world.ranged_index = 4;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == nullptr
    );
    game->players[9].occupied = 1;
    game->players[9].status = 3;
    game->players[9].index = 4;
    game->players[9].unit_limit = 0x14;
    found = sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);

    game->players[9].occupied = 0;
    game->players[10].occupied = 0;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;
    game->phase_timer.phase_marks = 0;
    world.ranged_index = 0;
    world.motion.gate = 0;
    world.interest = 0;
    world.definition.capability_flags = 0x80000000u;
    candidate.flags = k_alive | 0x1u | k_armed;
    candidate.activity = 1;
    candidate.build_remaining = 0.0f;
    state = 1;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == &candidate
    );
    uint32_t interest_preview = 1;
    oa::base::game_math::random_bounded(interest_preview, 10);
    oa::base::game_math::random_bounded(interest_preview, 10);
    OA_CHECK(state == interest_preview);

    world.interest = 1;
    world.definition.capability_flags = 0;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t yard_preview = 1;
    oa::base::game_math::random_bounded(yard_preview, 5);
    oa::base::game_math::random_bounded(yard_preview, 5);
    OA_CHECK(state == yard_preview);

    world.definition.capability_flags = 0x80000000u;
    candidate.build_remaining = 1.0f;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t build_preview = 1;
    oa::base::game_math::random_bounded(build_preview, 3);
    OA_CHECK(state == build_preview);

    candidate.build_remaining = 0.0f;
    game->players[0].unit_limit = 1;
    game->units_per_player = 100;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t floor_preview = 1;
    oa::base::game_math::random_bounded(floor_preview, 5);
    OA_CHECK(state == floor_preview);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 420;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t cap_preview = 1;
    oa::base::game_math::random_bounded(cap_preview, 0x14);
    OA_CHECK(state == cap_preview);

    world.reach = 16;
    game->units_per_player = 0x14;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t reach_preview = 1;
    oa::base::game_math::random_bounded(reach_preview, 2);
    oa::base::game_math::random_bounded(reach_preview, 2);
    oa::base::game_math::random_bounded(reach_preview, 8);
    oa::base::game_math::random_bounded(reach_preview, 8);
    OA_CHECK(state == reach_preview);

    world.reach = 0;
    world.motion.gate = 1;
    world.weapon.range = 32;
    builder.motion = 1;
    state = 1;
    world.probe_range = -1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(world.probe_range == (2 | (2 << 16)));
    world.weapon.range = 0;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(world.probe_range == (1 | (1 << 16)));
}

void check_react() {
    World world;
    bind(world);
    KingdomsUnit self = living();
    world.hooks.local_flags = local_flags_quiet;
    uint32_t state = 1;
    sim_react_to_nearby_unit(*game, nullptr, self, 0, state, world.hooks);
    OA_CHECK(world.notify_code == 0x10);
    OA_CHECK(!world.alarmed && !world.sounded);

    world.hooks.local_flags = local_flags;
    world.definition.capability_flags = 0x00040000u;
    world.seat.occupied = 1;
    world.seat.status = 2;
    self.credit_seat = 1;
    self.node_list = 1;
    world.hooks.node_marks = node_marks_clear;
    game->sim_tick = 10;
    uint32_t preview = 1;
    const int32_t expected =
        static_cast<int32_t>(oa::base::game_math::random_bounded(preview, 300)) +
        static_cast<int32_t>(oa::base::game_math::random_bounded(preview, 300)) +
        static_cast<int32_t>(oa::base::game_math::random_bounded(preview, 300)) + 0x1e + 10;
    state = 1;
    sim_react_to_nearby_unit(*game, nullptr, self, 7, state, world.hooks);
    OA_CHECK(world.clock == expected);
    OA_CHECK(world.cleared == 0);
    OA_CHECK(world.alarmed);

    world.alarmed = false;
    world.seat.status = 1;
    world.definition.capability_flags = 0x00000020u;
    self.node_list = 0;
    self.activity = 1;
    self.flags = k_alive | k_armed;
    self.build_remaining = 0.0f;
    self.seat_byte = 0;
    game->local_seat = 0;
    self.credit_seat = 1;
    KingdomsUnit other = living();
    other.seat_byte = 1;
    world.other_seat.index = 1;
    world.other_seat.occupied = 1;
    world.seat.allied[1] = 0;
    world.in_range_slot = -1;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.queued);
    OA_CHECK(world.queue_position == &self.pos_x);
    OA_CHECK(world.sounded);
    OA_CHECK(world.query_count == 4);
    OA_CHECK(world.query_methods[0] == 0x1c);
    OA_CHECK(world.query_methods[1] == 0x20);
    OA_CHECK(world.query_methods[2] == 0x24);
    OA_CHECK(world.query_methods[3] == 0x14);

    world.queued = false;
    world.sounded = false;
    world.definition.capability_flags = 0;
    self.flags = k_alive | k_armed | 0x000c0000u;
    world.in_range_slot = 2;
    self.weapons[0].weapon = 1;
    self.weapons[1].weapon = 1;
    self.weapons[2].weapon = 1;
    self.weapons[0].flags = 0x0004u;
    self.weapons[1].flags = 0x0004u;
    self.weapons[2].flags = 0x0004u;
    world.hooks.queue_order = nullptr;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_slot == 2);
    OA_CHECK(world.set_count == 1);

    world.set_count = 0;
    world.in_range_slot = -1;
    world.definition.trait_flags = 0x00010000u;
    self.flags = k_alive | k_armed | 0x000c0000u | 0xc0000000u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 3);
    OA_CHECK(world.set_slot == 2);

    world.set_count = 0;
    world.set_slot = -1;
    self.flags = k_alive | k_armed | 0x000c0000u | 0x40000000u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 1);
    OA_CHECK(world.set_slot == 1);

    KingdomsUnit kept = living();
    kept.type_index = 1;
    world.kept_target = &kept;
    world.definition.trait_flags = 0;
    world.definition.bad_target_primary = 1u << 1;
    world.set_count = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 1);
    kept.type_index = 32;
    world.definition.bad_target_primary = 1u;
    world.set_count = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 0);
    world.kept_target = nullptr;
    world.definition.bad_target_primary = 0;

    world.hooks.queue_order = queue_order;
    world.queued = false;
    world.definition.capability_flags = 0x00000020u;
    world.definition.trait_flags = 0;
    self.node_list = 1;
    self.motion = 0;
    self.activity = 0;
    self.flags = k_alive | k_armed;
    world.hooks.node_marks = node_marks_one;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(!world.queued);

    world.queue_flag = -1;
    self.motion = 1;
    self.flags = k_alive | k_armed | 0x00080000u;
    world.hooks.node_marks = node_marks;
    world.activity_value = 7;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.queued);
    OA_CHECK(world.queue_flag == 1);

    world.queued = false;
    world.query = 1;
    world.reach = 9;
    world.in_range_slot = 1;
    world.activity_value = 0;
    self.node_list = 0;
    self.motion = 1;
    world.definition.maneuver_leash = 10;
    other.flags = k_alive | 0x1u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(!world.queued);
    world.reach = 8;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.queued);

    world.sounded = false;
    self.credit_seat = 0;
    self.seat_byte = 0;
    unit_credit_state(self) = 1;
    game->local_seat = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.sounded);
}

void push(oa::kingdoms::sim::orders::SquadRoster& roster, KingdomsUnit* unit) {
    roster.units[roster.count] = unit;
    ++roster.count;
}

void check_walk() {
    World world;
    bind(world);
    KingdomsUnit units[4]{};
    KingdomsUnit* ours_store[4] = {};
    KingdomsUnit* other_store[4] = {};
    Squad ours{};
    Squad other{};
    ours.index = 4;
    other.index = 6;
    ours.units.units = ours_store;
    ours.units.capacity = 4;
    other.units.units = other_store;
    other.units.capacity = 4;
    world.ours = &ours;
    world.other = &other;
    SquadGroup group{};
    SquadHelper helpers[21]{};
    Squad placeholder[21]{};
    for (int32_t slot = 0; slot < 21; ++slot) {
        helpers[slot].group = &group;
        helpers[slot].squad = &placeholder[slot];
        placeholder[slot].index = slot;
        group.slots[slot] = &helpers[slot];
    }
    helpers[4].squad = &ours;
    helpers[6].squad = &other;
    units[0].pos_x = 0;
    push(other.units, &units[0]);
    sim_walk_builder_orders(helpers[4], 6, 10, world.hooks);
    OA_CHECK(ours.units.count == 1);
    OA_CHECK(ours.units.units[0] == &units[0]);
    OA_CHECK(world.last_assign == 4);

    ours.units.count = 0;
    other.units.count = 0;
    units[0].pos_x = 0;
    units[1].pos_x = 0;
    units[2].pos_x = 100 << 16;
    push(ours.units, &units[0]);
    push(ours.units, &units[1]);
    push(ours.units, &units[2]);
    sim_walk_builder_orders(helpers[4], 6, 1, world.hooks);
    OA_CHECK(ours.units.count == 2);
    OA_CHECK(other.units.count == 1);
    OA_CHECK(other.units.units[0] == &units[2]);

    ours.units.count = 0;
    other.units.count = 0;
    units[0].pos_x = 0;
    units[3].pos_x = 0;
    push(ours.units, &units[0]);
    push(other.units, &units[3]);
    sim_walk_builder_orders(helpers[4], 6, 10, world.hooks);
    OA_CHECK(ours.units.count == 2);
    OA_CHECK(other.units.count == 0);
}

KingdomsUnit* pick_two(
    World& world, KingdomsUnit& first, KingdomsUnit& second, uint32_t state_in, int32_t reach
) {
    for (int32_t seat = 0; seat < 11; ++seat) {
        game->players[seat].occupied = 0;
    }
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    world.motion.gate = 0;
    world.weapon.range = 16;
    game->phase_timer.phase_marks = 0;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    world.ranged_index = 0;
    world.seat_range = {&first, &second};
    world.reach = reach;
    world.interest = 1;
    uint32_t state = state_in;
    return sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
}

void check_score_bounds() {
    World world;
    bind(world);
    KingdomsUnit pair[2] = {living(), living()};
    pair[0].flags = k_alive | 0x1u | k_armed;
    pair[1].flags = k_alive | 0x1u | k_armed;
    pair[0].build_remaining = 0.0f;
    pair[1].build_remaining = 0.0f;
    world.definition.capability_flags = 0x80000000u;
    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;

    world.quiet_interest = &pair[0];
    OA_CHECK(pick_two(world, pair[0], pair[1], 80, 0) == &pair[0]);

    world.quiet_interest = nullptr;
    world.definition.capability_flags = 0;
    world.other_definition.capability_flags = 0x80000000u;
    world.other_def_unit = &pair[1];
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 0) == &pair[0]);
    world.other_def_unit = nullptr;
    world.definition.capability_flags = 0x80000000u;

    pair[0].build_remaining = 1.0f;
    OA_CHECK(pick_two(world, pair[0], pair[1], 3, 0) == &pair[0]);
    pair[0].build_remaining = 0.0f;

    pair[0].flags = k_alive | 0x1u;
    OA_CHECK(pick_two(world, pair[0], pair[1], 3, 0) == &pair[0]);
    pair[0].flags = k_alive | 0x1u | k_armed;

    game->players[0].unit_limit = 1;
    game->units_per_player = 100;
    OA_CHECK(pick_two(world, pair[0], pair[1], 1, 0) == &pair[0]);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 420;
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 0) == &pair[1]);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 16) == &pair[1]);
    OA_CHECK(pick_two(world, pair[0], pair[1], 1, 32) == &pair[1]);

    world.seat_range = {&pair[0], &pair[0]};
    uint32_t state = 1;
    world.reach = 4;
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == &pair[0]
    );
    uint32_t half_preview = 1;
    oa::base::game_math::random_bounded(half_preview, 2);
    oa::base::game_math::random_bounded(half_preview, 2);
    OA_CHECK(state == half_preview);
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* text) {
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
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t size = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(size > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

World* abort_world = nullptr;

void abort_high_slot() {
    Squad squad{};
    SquadGroup group{};
    SquadHelper self{};
    self.group = &group;
    self.squad = &squad;
    sim_walk_builder_orders(self, 21, 0, abort_world->hooks);
}

void abort_definition() {
    KingdomsUnit unit = living();
    unit.motion = 1;
    (void)sim_unit_matches_build_class(&unit, 2, abort_world->hooks);
}

void abort_past_end() {
    KingdomsUnit units[2]{};
    KingdomsUnit* store[2] = {&units[0], &units[1]};
    Squad ours{};
    Squad other{};
    ours.index = 4;
    other.index = 6;
    ours.units.units = store;
    ours.units.count = 2;
    ours.units.capacity = 2;
    other.units.units = store;
    other.units.capacity = 2;
    abort_world->ours = &ours;
    abort_world->other = &other;
    SquadGroup group{};
    SquadHelper self{};
    SquadHelper other_helper{};
    self.group = &group;
    self.squad = &ours;
    other_helper.squad = &other;
    group.slots[6] = &other_helper;
    sim_walk_builder_orders(self, 6, 0, abort_world->hooks);
}

void abort_repair_limit() {
    static KingdomsUnit* storage[5001];
    KingdomsUnit candidate = living();
    RepairTargetList list{};
    list.units = storage;
    list.count = 5000;
    list.capacity = 5001;
    RepairCollector collector{};
    collector.seat = &abort_world->seat;
    collector.targets = &list;
    abort_world->seat.index = 1;
    sim_collect_repair_target(collector, candidate, abort_world->hooks);
}

void abort_pull_back() {
    static KingdomsUnit* storage[5001];
    KingdomsUnit unit = living();
    KingdomsUnit ours_unit = living();
    for (int32_t index = 0; index < 5001; ++index) {
        storage[index] = &unit;
    }
    KingdomsUnit* ours_store[1] = {&ours_unit};
    Squad ours{};
    Squad other{};
    ours.index = 4;
    other.index = 6;
    ours.units.units = ours_store;
    ours.units.count = 1;
    ours.units.capacity = 1;
    other.units.units = storage;
    other.units.count = 5001;
    other.units.capacity = 5001;
    abort_world->ours = &ours;
    abort_world->other = &other;
    SquadGroup group{};
    SquadHelper self{};
    SquadHelper other_helper{};
    self.group = &group;
    self.squad = &ours;
    other_helper.squad = &other;
    group.slots[6] = &other_helper;
    sim_walk_builder_orders(self, 6, 1, abort_world->hooks);
}
#endif

} // namespace

int main() {
    static KingdomsGame match{};
    game = &match;
    OA_CHECK(oa::kingdoms::sim::orders::builder_squads_not_implemented.empty());
    check_classes();
    check_gate_and_slot();
    check_sums();
    check_near();
    check_collect();
    check_activate();
    check_jitter();
    check_score_bounds();
    check_react();
    check_walk();
#ifndef _WIN32
    World missing;
    bind(missing);
    missing.hooks.unit_definition = nullptr;
    abort_world = &missing;
    expect_abort(abort_high_slot, "list full: squad_slot\n");
    expect_abort(abort_definition, "not implemented: unit_definition\n");
    World past;
    bind(past);
    abort_world = &past;
    expect_abort(abort_past_end, "list full: squad_units\n");
    World full;
    bind(full);
    abort_world = &full;
    expect_abort(abort_repair_limit, "list full: repair_targets\n");
    expect_abort(abort_pull_back, "list full: pull_back\n");
#endif
    return oa::test::check_exit_status();
}

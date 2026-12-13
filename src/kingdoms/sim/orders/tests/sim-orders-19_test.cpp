// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad slot tallies: field reads and writes, and removing one unit.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::orders::SquadPoint;
using oa::kingdoms::sim::orders::SquadSlot;
using oa::kingdoms::sim::orders::SquadWithdrawHooks;
using oa::kingdoms::sim::orders::sim_withdraw_listed_unit;

constexpr int32_t k_alive = 0x01000000;
constexpr int32_t k_fly = 0x800;
constexpr int32_t k_float = 0x80000;
constexpr int32_t k_sentinel = 0x51515151;

using DwordGet = int32_t (*)(const KingdomsPlayer*, int32_t, const SquadSlot*);
using DwordSet = void (*)(const KingdomsPlayer*, int32_t, int32_t, SquadSlot*);
using PointCopy = SquadPoint* (*)(SquadPoint*, const KingdomsPlayer*, int32_t, const SquadSlot*);
using PointSet = void (*)(const KingdomsPlayer*, int32_t, int32_t, int32_t, int32_t, SquadSlot*);

struct Call {
    const char* name{};
    int32_t slot{};
    int32_t a{};
    int32_t b{};
    int32_t c{};
};

struct StandIn {
    Call calls[8]{};
    int count{};
    SquadSlot* slots{};
};

void note(StandIn* stand, const char* name, int32_t slot, int32_t a, int32_t b, int32_t c) {
    if (stand == nullptr || stand->count >= 8)
        return;
    stand->calls[stand->count] = Call{name, slot, a, b, c};
    stand->count += 1;
}

bool in_range(const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots) {
    return slot >= 1 && slot < 100 && seat.squads != 0 && slots != nullptr;
}

int32_t
occupied_of(void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "occupied", slot, 0, 0, 0);
    if (!in_range(seat, slot, slots))
        return 0;
    return slots[slot].occupied;
}

int32_t count_of(void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "count", slot, 0, 0, 0);
    if (!in_range(seat, slot, slots))
        return 0;
    return slots[slot].ground_listed;
}

int32_t
product_of(void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "product", slot, 0, 0, 0);
    if (!in_range(seat, slot, slots))
        return 0;
    return slots[slot].ground_listed_footprint;
}

void set_count_of(
    void* context, const KingdomsPlayer& seat, int32_t slot, SquadSlot* slots, int32_t value
) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "set_count", slot, value, 0, 0);
    if (!in_range(seat, slot, slots))
        return;
    slots[slot].ground_listed = value;
}

void set_product_of(
    void* context, const KingdomsPlayer& seat, int32_t slot, SquadSlot* slots, int32_t value
) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "set_product", slot, value, 0, 0);
    if (!in_range(seat, slot, slots))
        return;
    slots[slot].ground_listed_footprint = value;
}

void set_average_of(
    void* context,
    const KingdomsPlayer& seat,
    int32_t slot,
    SquadSlot* slots,
    int32_t x,
    int32_t y,
    int32_t z
) {
    auto* stand = static_cast<StandIn*>(context);
    note(stand, "set_average", slot, x, y, z);
    if (!in_range(seat, slot, slots))
        return;
    slots[slot].ground_listed_average.x = x;
    slots[slot].ground_listed_average.y = y;
    slots[slot].ground_listed_average.z = z;
}

struct Fixture {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    SquadSlot slots[101]{};
    SquadWithdrawHooks hooks{};
    StandIn stand{};
};

void bind_context(Fixture& fixture) {
    fixture.stand.slots = fixture.slots;
    fixture.hooks.context = &fixture.stand;
}

void bind_gate(Fixture& fixture) {
    bind_context(fixture);
    fixture.hooks.slot_occupied = occupied_of;
}

void bind_ground(Fixture& fixture) {
    bind_gate(fixture);
    fixture.hooks.ground_listed_count = count_of;
    fixture.hooks.ground_listed_footprint = product_of;
    fixture.hooks.set_ground_listed_count = set_count_of;
    fixture.hooks.set_ground_listed_footprint = set_product_of;
    fixture.hooks.set_ground_listed_average = set_average_of;
}

void arm(Fixture& fixture, int32_t slot) {
    fixture.unit.flags = k_alive;
    fixture.unit.seat = 1;
    fixture.unit.def = 1;
    fixture.seat.squads = 1;
    fixture.unit.squad_index = static_cast<uint32_t>(slot);
    fixture.slots[slot].occupied = 1;
    fixture.slots[slot].dirty = k_sentinel;
    fixture.slots[slot].ground_roster = k_sentinel;
    fixture.slots[slot].floater_roster = k_sentinel;
    fixture.slots[slot].air_roster = k_sentinel;
}

void check_names_empty() {
    using oa::kingdoms::sim::orders::squad_slots_not_implemented;
    std::printf("not implemented %zu\n", squad_slots_not_implemented.size());
    OA_CHECK(squad_slots_not_implemented.size() == 0);
}

void check_layout() {
    OA_CHECK(sizeof(SquadSlot) == 196);
    OA_CHECK(offsetof(SquadSlot, occupied) == 0x2c);
    OA_CHECK(offsetof(SquadSlot, ground_roster) == 0x30);
    OA_CHECK(offsetof(SquadSlot, ground_listed) == 0x34);
    OA_CHECK(offsetof(SquadSlot, ground_roster_footprint) == 0x38);
    OA_CHECK(offsetof(SquadSlot, ground_listed_footprint) == 0x3c);
    OA_CHECK(offsetof(SquadSlot, ground_roster_average) == 0x40);
    OA_CHECK(offsetof(SquadSlot, ground_listed_average) == 0x4c);
    OA_CHECK(offsetof(SquadSlot, ground_top_speed) == 0x58);
    OA_CHECK(offsetof(SquadSlot, floater_roster) == 0x5c);
    OA_CHECK(offsetof(SquadSlot, floater_listed) == 0x60);
    OA_CHECK(offsetof(SquadSlot, floater_roster_footprint) == 0x64);
    OA_CHECK(offsetof(SquadSlot, floater_listed_footprint) == 0x68);
    OA_CHECK(offsetof(SquadSlot, floater_roster_average) == 0x6c);
    OA_CHECK(offsetof(SquadSlot, floater_listed_average) == 0x78);
    OA_CHECK(offsetof(SquadSlot, floater_top_speed) == 0x84);
    OA_CHECK(offsetof(SquadSlot, air_roster) == 0x88);
    OA_CHECK(offsetof(SquadSlot, air_listed) == 0x8c);
    OA_CHECK(offsetof(SquadSlot, air_roster_footprint) == 0x90);
    OA_CHECK(offsetof(SquadSlot, air_listed_footprint) == 0x94);
    OA_CHECK(offsetof(SquadSlot, air_roster_average) == 0x98);
    OA_CHECK(offsetof(SquadSlot, air_listed_average) == 0xa4);
    OA_CHECK(offsetof(SquadSlot, dirty) == 0xb0);
}

KingdomsPlayer named_seat() {
    KingdomsPlayer seat{};
    seat.squads = 1;
    return seat;
}

void check_dword_get(DwordGet get, int32_t SquadSlot::* field) {
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].*field = static_cast<int32_t>(0xAABBCCDD);
    slots[99].*field = static_cast<int32_t>(0x11223344);
    OA_CHECK(get(&seat, 1, slots) == static_cast<int32_t>(0xAABBCCDD));
    OA_CHECK(get(&seat, 99, slots) == static_cast<int32_t>(0x11223344));
    OA_CHECK(get(&seat, 0, slots) == 0);
    OA_CHECK(get(&seat, 100, slots) == 0);
    OA_CHECK(get(&seat, -1, slots) == 0);
    OA_CHECK(get(nullptr, 1, slots) == 0);
    seat.squads = 0;
    OA_CHECK(get(&seat, 1, slots) == 0);
    OA_CHECK(slots[1].*field == static_cast<int32_t>(0xAABBCCDD));
}

void check_plain_set(DwordSet set, int32_t SquadSlot::* field) {
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].*field = 0x11111111;
    slots[1].dirty = 0x22222222;
    set(&seat, 1, static_cast<int32_t>(0xAABBCCDD), slots);
    OA_CHECK(slots[1].*field == static_cast<int32_t>(0xAABBCCDD));
    OA_CHECK(slots[1].dirty == 0x22222222);
    set(&seat, 1, static_cast<int32_t>(0xAABBCCDD), slots);
    OA_CHECK(slots[1].*field == static_cast<int32_t>(0xAABBCCDD));
    OA_CHECK(slots[1].dirty == 0x22222222);

    slots[0].*field = 0x11111111;
    slots[100].*field = 0x11111111;
    slots[99].*field = 0;
    set(&seat, 0, static_cast<int32_t>(0xAABBCCDD), slots);
    set(&seat, 100, static_cast<int32_t>(0xAABBCCDD), slots);
    set(&seat, -1, static_cast<int32_t>(0xAABBCCDD), slots);
    set(nullptr, 1, 0x01020304, slots);
    OA_CHECK(slots[0].*field == 0x11111111);
    OA_CHECK(slots[100].*field == 0x11111111);
    OA_CHECK(slots[1].*field == static_cast<int32_t>(0xAABBCCDD));
    seat.squads = 0;
    set(&seat, 1, 0x01020304, slots);
    OA_CHECK(slots[1].*field == static_cast<int32_t>(0xAABBCCDD));
    seat.squads = 1;
    set(&seat, 99, 0x01020304, slots);
    OA_CHECK(slots[99].*field == 0x01020304);
}

void check_dword_set_dirty_word() {
    using oa::kingdoms::sim::orders::sim_set_slot_dirty;
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].dirty = 0x11111111;
    sim_set_slot_dirty(&seat, 1, static_cast<int32_t>(0xAABBCCDD), slots);
    OA_CHECK(slots[1].dirty == static_cast<int32_t>(0xAABBCCDD));
    sim_set_slot_dirty(&seat, 1, static_cast<int32_t>(0xAABBCCDD), slots);
    OA_CHECK(slots[1].dirty == static_cast<int32_t>(0xAABBCCDD));
    slots[0].dirty = 0x11111111;
    slots[100].dirty = 0x11111111;
    sim_set_slot_dirty(&seat, 0, 1, slots);
    sim_set_slot_dirty(&seat, 100, 1, slots);
    sim_set_slot_dirty(&seat, -1, 1, slots);
    sim_set_slot_dirty(nullptr, 1, 1, slots);
    OA_CHECK(slots[0].dirty == 0x11111111);
    OA_CHECK(slots[100].dirty == 0x11111111);
    OA_CHECK(slots[1].dirty == static_cast<int32_t>(0xAABBCCDD));
    seat.squads = 0;
    sim_set_slot_dirty(&seat, 1, 1, slots);
    OA_CHECK(slots[1].dirty == static_cast<int32_t>(0xAABBCCDD));
    seat.squads = 1;
    sim_set_slot_dirty(&seat, 99, 0x01020304, slots);
    OA_CHECK(slots[99].dirty == 0x01020304);
}

void check_dirty_set(DwordSet set, int32_t SquadSlot::* field) {
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].*field = 0x11111111;
    slots[1].dirty = 0x22222222;
    set(&seat, 1, 0x33333333, slots);
    OA_CHECK(slots[1].*field == 0x33333333);
    OA_CHECK(slots[1].dirty == 1);
    slots[1].dirty = 0x22222222;
    set(&seat, 1, 0x33333333, slots);
    OA_CHECK(slots[1].*field == 0x33333333);
    OA_CHECK(slots[1].dirty == 0x22222222);
    slots[100].*field = 0x11111111;
    slots[100].dirty = 0x22222222;
    set(&seat, 100, 0x33333333, slots);
    set(nullptr, 1, 0x44444444, slots);
    OA_CHECK(slots[100].*field == 0x11111111);
    OA_CHECK(slots[100].dirty == 0x22222222);
    OA_CHECK(slots[1].*field == 0x33333333);
}

void check_copy(PointCopy copy, SquadPoint SquadSlot::* field) {
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].*field =
        SquadPoint{static_cast<int32_t>(0x0004ABCD), static_cast<int32_t>(0xFFFE0000), 0x000C0001};
    SquadPoint out{-1, -1, -1};
    OA_CHECK(copy(&out, &seat, 1, slots) == &out);
    OA_CHECK(out.x == static_cast<int32_t>(0x0004ABCD));
    OA_CHECK(out.y == static_cast<int32_t>(0xFFFE0000));
    OA_CHECK(out.z == 0x000C0001);
    out = SquadPoint{-1, -2, -3};
    OA_CHECK(copy(&out, &seat, 0, slots) == &out);
    OA_CHECK(out.x == 0 && out.y == 0 && out.z == 0);
    out = SquadPoint{-1, -1, -1};
    OA_CHECK(copy(&out, nullptr, 1, slots) == &out);
    OA_CHECK(out.x == 0 && out.y == 0 && out.z == 0);
    seat.squads = 0;
    out = SquadPoint{-4, -5, -6};
    OA_CHECK(copy(&out, &seat, 1, slots) == &out);
    OA_CHECK(out.x == 0 && out.y == 0 && out.z == 0);
}

void check_point_set(PointSet set, SquadPoint SquadSlot::* field) {
    KingdomsPlayer seat = named_seat();
    SquadSlot slots[101]{};
    slots[1].*field = SquadPoint{0x11111111, 0x22222222, 0x33333333};
    slots[1].dirty = 0x44444444;
    set(&seat, 1, 0x00050000, static_cast<int32_t>(0xFFFE0000), 0x000F0000, slots);
    OA_CHECK((slots[1].*field).x == 0x00050000);
    OA_CHECK((slots[1].*field).y == static_cast<int32_t>(0xFFFE0000));
    OA_CHECK((slots[1].*field).z == 0x000F0000);
    OA_CHECK(slots[1].dirty == 0x44444444);
    slots[1].*field = SquadPoint{0x11111111, 0x22222222, 0x33333333};
    set(&seat, -1, 1, 2, 3, slots);
    set(nullptr, 1, 1, 2, 3, slots);
    OA_CHECK((slots[1].*field).x == 0x11111111);
    OA_CHECK(slots[1].dirty == 0x44444444);
}

void check_leaves() {
    using namespace oa::kingdoms::sim::orders;
    check_dword_get(sim_ground_top_speed, &SquadSlot::ground_top_speed);
    check_dword_get(sim_floater_roster, &SquadSlot::floater_roster);
    check_dword_get(sim_floater_listed, &SquadSlot::floater_listed);
    check_dword_get(sim_floater_roster_footprint, &SquadSlot::floater_roster_footprint);
    check_dword_get(sim_floater_listed_footprint, &SquadSlot::floater_listed_footprint);
    check_dword_get(sim_floater_top_speed, &SquadSlot::floater_top_speed);
    check_dword_get(sim_air_roster, &SquadSlot::air_roster);
    check_dword_get(sim_air_listed, &SquadSlot::air_listed);
    check_dword_get(sim_air_roster_footprint, &SquadSlot::air_roster_footprint);
    check_dword_get(sim_air_listed_footprint, &SquadSlot::air_listed_footprint);
    check_dword_get(sim_slot_dirty, &SquadSlot::dirty);

    check_plain_set(sim_set_floater_roster, &SquadSlot::floater_roster);
    check_plain_set(sim_set_floater_listed, &SquadSlot::floater_listed);
    check_plain_set(sim_set_floater_roster_footprint, &SquadSlot::floater_roster_footprint);
    check_plain_set(sim_set_floater_listed_footprint, &SquadSlot::floater_listed_footprint);
    check_plain_set(sim_set_air_roster, &SquadSlot::air_roster);
    check_plain_set(sim_set_air_listed, &SquadSlot::air_listed);
    check_plain_set(sim_set_air_roster_footprint, &SquadSlot::air_roster_footprint);
    check_plain_set(sim_set_air_listed_footprint, &SquadSlot::air_listed_footprint);
    check_dword_set_dirty_word();

    check_dirty_set(sim_set_ground_top_speed, &SquadSlot::ground_top_speed);
    check_dirty_set(sim_set_floater_top_speed, &SquadSlot::floater_top_speed);

    check_copy(sim_copy_ground_listed_average, &SquadSlot::ground_listed_average);
    check_copy(sim_copy_floater_roster_average, &SquadSlot::floater_roster_average);
    check_copy(sim_copy_floater_listed_average, &SquadSlot::floater_listed_average);
    check_copy(sim_copy_air_roster_average, &SquadSlot::air_roster_average);
    check_copy(sim_copy_air_listed_average, &SquadSlot::air_listed_average);

    check_point_set(sim_set_floater_roster_average, &SquadSlot::floater_roster_average);
    check_point_set(sim_set_floater_listed_average, &SquadSlot::floater_listed_average);
    check_point_set(sim_set_air_roster_average, &SquadSlot::air_roster_average);
    check_point_set(sim_set_air_listed_average, &SquadSlot::air_listed_average);
}

void place(
    Fixture& fixture,
    int32_t slot,
    int32_t motion,
    int32_t traits,
    int16_t water,
    int16_t foot_x,
    int16_t foot_z,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z
) {
    arm(fixture, slot);
    fixture.unit.motion = motion;
    fixture.definition.trait_flags = static_cast<uint32_t>(traits);
    fixture.definition.min_water_depth = water;
    fixture.unit.footprint_x = foot_x;
    fixture.unit.footprint_z = foot_z;
    fixture.unit.pos_x = pos_x;
    fixture.unit.pos_y = pos_y;
    fixture.unit.pos_z = pos_z;
}

void ground_inputs(
    Fixture& fixture, int32_t count, int32_t product, int32_t x, int32_t y, int32_t z
) {
    SquadSlot& row = fixture.slots[fixture.unit.squad_index];
    row.ground_listed = count;
    row.ground_listed_footprint = product;
    row.ground_listed_average = SquadPoint{x, y, z};
    row.floater_listed = k_sentinel;
    row.floater_listed_footprint = k_sentinel;
    row.floater_listed_average = SquadPoint{k_sentinel, k_sentinel, k_sentinel};
    row.air_listed = k_sentinel;
    row.air_listed_footprint = k_sentinel;
    row.air_listed_average = SquadPoint{k_sentinel, k_sentinel, k_sentinel};
}

void expect_untouched_other(const SquadSlot& row) {
    OA_CHECK(row.floater_listed == k_sentinel);
    OA_CHECK(row.floater_listed_footprint == k_sentinel);
    OA_CHECK(row.air_listed == k_sentinel);
    OA_CHECK(row.air_listed_footprint == k_sentinel);
    OA_CHECK(row.ground_roster == k_sentinel);
    OA_CHECK(row.dirty == k_sentinel);
}

void withdraw(Fixture& fixture) {
    sim_withdraw_listed_unit(
        &fixture.unit, &fixture.definition, &fixture.seat, fixture.slots, fixture.hooks
    );
}

void check_ground_basic(int32_t slot) {
    Fixture fixture{};
    bind_ground(fixture);
    place(
        fixture,
        slot,
        0,
        0,
        0,
        2,
        3,
        static_cast<int32_t>(0x0001FFFF),
        static_cast<int32_t>(0x0002ABCD),
        0x00030001
    );
    ground_inputs(fixture, 4, 100, static_cast<int32_t>(0x0004ABCD), 0x00080001, 0x000C0000);
    withdraw(fixture);
    const SquadSlot& row = fixture.slots[slot];
    OA_CHECK(row.ground_listed == 3);
    OA_CHECK(row.ground_listed_footprint == 94);
    OA_CHECK(row.ground_listed_average.x == 0x00050000);
    OA_CHECK(row.ground_listed_average.y == 0x000A0000);
    OA_CHECK(row.ground_listed_average.z == 0x000F0000);
    expect_untouched_other(row);
    OA_CHECK(fixture.stand.count == 6);
    OA_CHECK(std::strcmp(fixture.stand.calls[0].name, "occupied") == 0);
    OA_CHECK(fixture.stand.calls[0].slot == slot);
    OA_CHECK(std::strcmp(fixture.stand.calls[1].name, "count") == 0);
    OA_CHECK(std::strcmp(fixture.stand.calls[2].name, "product") == 0);
    OA_CHECK(std::strcmp(fixture.stand.calls[3].name, "set_count") == 0);
    OA_CHECK(fixture.stand.calls[3].a == 3);
    OA_CHECK(std::strcmp(fixture.stand.calls[4].name, "set_product") == 0);
    OA_CHECK(fixture.stand.calls[4].a == 94);
    OA_CHECK(std::strcmp(fixture.stand.calls[5].name, "set_average") == 0);
    OA_CHECK(fixture.stand.calls[5].a == 0x00050000);
    OA_CHECK(fixture.stand.calls[5].b == 0x000A0000);
    OA_CHECK(fixture.stand.calls[5].c == 0x000F0000);
}

void check_withdraw_edges() {
    check_ground_basic(1);
    check_ground_basic(99);

    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 4, 3, 0x00010000, 0x00020000, 0x00030000);
        ground_inputs(fixture, 2, 10, 0x00010000, 0x00010000, 0x00010000);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 2);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 10);
        OA_CHECK(fixture.stand.count == 3);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
        ground_inputs(fixture, 2, 1, 0x00010000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 2);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 1);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 1, 1, 0x00010000, 0, 0);
        ground_inputs(fixture, 2, 2, 0x00030000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 1);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 1);
        OA_CHECK(fixture.slots[1].ground_listed_average.x == 0x00050000);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        ground_inputs(fixture, 1, 50, 0x00010000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 1);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 50);
        OA_CHECK(fixture.slots[1].air_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
        ground_inputs(fixture, 0, 50, 1, 1, 1);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 0);
        OA_CHECK(fixture.slots[1].air_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(
            fixture,
            1,
            0,
            0,
            0,
            1,
            1,
            static_cast<int32_t>(0xFFFB0000),
            0x00020000,
            static_cast<int32_t>(0xFFFF0000)
        );
        ground_inputs(
            fixture,
            3,
            10,
            static_cast<int32_t>(0xFFFE0000),
            static_cast<int32_t>(0xFFFF0000),
            0x00010000
        );
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 2);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 9);
        OA_CHECK(fixture.slots[1].ground_listed_average.x == 0);
        OA_CHECK(fixture.slots[1].ground_listed_average.y == static_cast<int32_t>(0xFFFE0000));
        OA_CHECK(fixture.slots[1].ground_listed_average.z == 0x00020000);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
        ground_inputs(fixture, 100000, 5, static_cast<int32_t>(0x7FFF0000), 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 99999);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 4);
        OA_CHECK(fixture.slots[1].ground_listed_average.x == static_cast<int32_t>(0xD83A0000u));
        OA_CHECK(fixture.slots[1].ground_listed_average.y == 0);
        OA_CHECK(fixture.slots[1].ground_listed_average.z == 0);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 3, -2, 0x00010000, 0, 0);
        ground_inputs(fixture, 3, 4, 0x00020000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 2);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 10);
        OA_CHECK(fixture.slots[1].ground_listed_average.x == 0x00020000);
        OA_CHECK(fixture.slots[1].ground_listed_average.y == 0);
        OA_CHECK(fixture.slots[1].ground_listed_average.z == 0);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
        ground_inputs(fixture, 2, 5, 0, 0, 0);
        fixture.slots[1].occupied = -1;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 1);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 4);
    }
}

void check_kind_choice() {
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(fixture, 1, 1, k_fly | k_float, 5, 2, 2, 0x00010000, 0, 0);
        SquadSlot& row = fixture.slots[1];
        row.air_listed = 1;
        row.air_listed_footprint = 50;
        row.air_listed_average = SquadPoint{0x00010000, 0x00020000, 0x00030000};
        row.ground_listed = k_sentinel;
        row.floater_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(row.air_listed == 0);
        OA_CHECK(row.air_listed_footprint == 0);
        OA_CHECK(row.air_listed_average.x == 0);
        OA_CHECK(row.air_listed_average.y == 0);
        OA_CHECK(row.air_listed_average.z == 0);
        OA_CHECK(row.ground_listed == k_sentinel);
        OA_CHECK(row.floater_listed == k_sentinel);
        OA_CHECK(fixture.stand.count == 1);
        OA_CHECK(std::strcmp(fixture.stand.calls[0].name, "occupied") == 0);
    }
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(fixture, 1, 0, k_fly, 0, 1, 1, 0, 0, 0);
        fixture.slots[1].air_listed = 0;
        fixture.slots[1].air_listed_footprint = 9;
        fixture.slots[1].air_listed_average = SquadPoint{5, 6, 7};
        fixture.slots[1].ground_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].air_listed == 0);
        OA_CHECK(fixture.slots[1].air_listed_footprint == 0);
        OA_CHECK(fixture.slots[1].air_listed_average.x == 0);
        OA_CHECK(fixture.slots[1].air_listed_average.y == 0);
        OA_CHECK(fixture.slots[1].air_listed_average.z == 0);
        OA_CHECK(fixture.slots[1].ground_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(
            fixture,
            1,
            0,
            k_fly,
            0,
            2,
            3,
            static_cast<int32_t>(0x0001FFFF),
            static_cast<int32_t>(0x0002ABCD),
            0x00030001
        );
        SquadSlot& row = fixture.slots[1];
        row.air_listed = 4;
        row.air_listed_footprint = 100;
        row.air_listed_average =
            SquadPoint{static_cast<int32_t>(0x0004ABCD), 0x00080001, 0x000C0000};
        row.ground_listed = k_sentinel;
        row.floater_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(row.air_listed == 3);
        OA_CHECK(row.air_listed_footprint == 94);
        OA_CHECK(row.air_listed_average.x == 0x00050000);
        OA_CHECK(row.air_listed_average.y == 0x000A0000);
        OA_CHECK(row.air_listed_average.z == 0x000F0000);
        OA_CHECK(row.ground_listed == k_sentinel);
        OA_CHECK(row.floater_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(
            fixture,
            1,
            1,
            k_float,
            1,
            2,
            3,
            static_cast<int32_t>(0x0001FFFF),
            static_cast<int32_t>(0x0002ABCD),
            0x00030001
        );
        SquadSlot& row = fixture.slots[1];
        row.floater_listed = 4;
        row.floater_listed_footprint = 100;
        row.floater_listed_average =
            SquadPoint{static_cast<int32_t>(0x0004ABCD), 0x00080001, 0x000C0000};
        row.ground_listed = k_sentinel;
        row.air_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(row.floater_listed == 3);
        OA_CHECK(row.floater_listed_footprint == 94);
        OA_CHECK(row.floater_listed_average.x == 0x00050000);
        OA_CHECK(row.floater_listed_average.y == 0x000A0000);
        OA_CHECK(row.floater_listed_average.z == 0x000F0000);
        OA_CHECK(row.ground_listed == k_sentinel);
        OA_CHECK(row.air_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(
            fixture,
            1,
            1,
            k_float,
            0,
            2,
            3,
            static_cast<int32_t>(0x0001FFFF),
            static_cast<int32_t>(0x0002ABCD),
            0x00030001
        );
        ground_inputs(fixture, 4, 100, static_cast<int32_t>(0x0004ABCD), 0x00080001, 0x000C0000);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 3);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 94);
        OA_CHECK(fixture.slots[1].floater_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 1, k_float, -1, 2, 3, 0x00010000, 0, 0);
        ground_inputs(fixture, 4, 100, 0x00040000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 3);
        OA_CHECK(fixture.slots[1].ground_listed_footprint == 94);
        OA_CHECK(fixture.slots[1].ground_listed_average.x == 0x00050000);
        OA_CHECK(fixture.slots[1].floater_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(
            fixture,
            1,
            0,
            k_float,
            1,
            2,
            3,
            static_cast<int32_t>(0x0001FFFF),
            static_cast<int32_t>(0x0002ABCD),
            0x00030001
        );
        ground_inputs(fixture, 4, 100, static_cast<int32_t>(0x0004ABCD), 0x00080001, 0x000C0000);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 3);
        OA_CHECK(fixture.slots[1].floater_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 1, 0, 2, 3, 0x00010000, 0, 0);
        ground_inputs(fixture, 4, 100, 0x00040000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 3);
        OA_CHECK(fixture.slots[1].air_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 1, 1, 1, 2, 3, 0x00010000, 0, 0);
        ground_inputs(fixture, 4, 100, 0x00040000, 0, 0);
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 3);
        OA_CHECK(fixture.slots[1].floater_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(fixture, 1, 1, k_float, 1, 2, 2, 0, 0, 0);
        SquadSlot& row = fixture.slots[1];
        row.floater_listed = 1;
        row.floater_listed_footprint = 50;
        row.floater_listed_average = SquadPoint{0x00010000, 0x00020000, 0x00030000};
        row.ground_listed = k_sentinel;
        row.air_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(row.floater_listed == 1);
        OA_CHECK(row.floater_listed_footprint == 50);
        OA_CHECK(row.floater_listed_average.x == 0x00010000);
        OA_CHECK(row.floater_listed_average.y == 0x00020000);
        OA_CHECK(row.floater_listed_average.z == 0x00030000);
        OA_CHECK(row.ground_listed == k_sentinel);
        OA_CHECK(row.air_listed == k_sentinel);
    }
    {
        Fixture fixture{};
        bind_gate(fixture);
        place(fixture, 1, 1, k_float, 1, 2, 2, 0, 0, 0);
        SquadSlot& row = fixture.slots[1];
        row.floater_listed = 0;
        row.floater_listed_footprint = 50;
        row.floater_listed_average = SquadPoint{0x00010000, 0x00020000, 0x00030000};
        row.ground_listed = k_sentinel;
        row.air_listed = k_sentinel;
        withdraw(fixture);
        OA_CHECK(row.floater_listed == 0);
        OA_CHECK(row.floater_listed_footprint == 50);
        OA_CHECK(row.floater_listed_average.x == 0x00010000);
        OA_CHECK(row.floater_listed_average.y == 0x00020000);
        OA_CHECK(row.floater_listed_average.z == 0x00030000);
        OA_CHECK(row.ground_listed == k_sentinel);
        OA_CHECK(row.air_listed == k_sentinel);
    }
}

void check_early_returns() {
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        ground_inputs(fixture, 4, 100, 1, 1, 1);
        fixture.unit.flags = 0;
        fixture.hooks = SquadWithdrawHooks{};
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        ground_inputs(fixture, 4, 100, 1, 1, 1);
        fixture.unit.flags = 0x02000000;
        fixture.hooks = SquadWithdrawHooks{};
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 3, 0x00010000, 0, 0);
        ground_inputs(fixture, 4, 100, 0x00040000, 0, 0);
        fixture.unit.flags = 1;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        fixture.slots[1].ground_listed = 4;
        SquadWithdrawHooks hooks{};
        sim_withdraw_listed_unit(nullptr, nullptr, &fixture.seat, fixture.slots, hooks);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        bind_context(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        fixture.slots[1].ground_listed = 4;
        fixture.unit.seat = 0;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
        OA_CHECK(fixture.stand.count == 0);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        fixture.slots[1].ground_listed = 4;
        fixture.seat.squads = 0;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
        OA_CHECK(fixture.stand.count == 0);
    }
    {
        Fixture fixture{};
        bind_ground(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        ground_inputs(fixture, 4, 100, 1, 1, 1);
        fixture.slots[1].occupied = 0;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
        OA_CHECK(fixture.stand.count == 1);
        OA_CHECK(std::strcmp(fixture.stand.calls[0].name, "occupied") == 0);
    }
    {
        Fixture fixture{};
        bind_context(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        fixture.unit.squad_index = 0;
        fixture.slots[1].ground_listed = 4;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        bind_context(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        fixture.unit.squad_index = 100;
        fixture.slots[1].ground_listed = 4;
        fixture.slots[100].ground_listed = 4;
        withdraw(fixture);
        OA_CHECK(fixture.slots[100].ground_listed == 4);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
    }
    {
        Fixture fixture{};
        bind_context(fixture);
        place(fixture, 1, 0, 0, 0, 2, 2, 0, 0, 0);
        fixture.unit.squad_index = 0xFFFFFFFFu;
        fixture.slots[1].ground_listed = 4;
        withdraw(fixture);
        OA_CHECK(fixture.slots[1].ground_listed == 4);
        OA_CHECK(fixture.stand.count == 0);
    }
}

#ifndef _WIN32
void expect_abort(const char* name, void (*body)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            body();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[160] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_missing_squads_pointer() {
    KingdomsPlayer seat{};
    seat.squads = 1;
    (void)oa::kingdoms::sim::orders::sim_ground_top_speed(&seat, 1, nullptr);
}

void abort_missing_seat_pointer() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.seat = 1;
    unit.squad_index = 1;
    SquadWithdrawHooks hooks{};
    sim_withdraw_listed_unit(&unit, nullptr, nullptr, nullptr, hooks);
}

void abort_missing_definition() {
    Fixture fixture{};
    bind_ground(fixture);
    place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
    sim_withdraw_listed_unit(&fixture.unit, nullptr, &fixture.seat, fixture.slots, fixture.hooks);
}

void abort_zero_definition_ref() {
    Fixture fixture{};
    bind_ground(fixture);
    place(fixture, 1, 0, 0, 0, 1, 1, 0, 0, 0);
    fixture.unit.def = 0;
    withdraw(fixture);
}

void check_aborts() {
    expect_abort("squads", abort_missing_squads_pointer);
    expect_abort("seat", abort_missing_seat_pointer);
    expect_abort("definition", abort_missing_definition);
    expect_abort("definition", abort_zero_definition_ref);
}
#endif

} // namespace

int main() {
    check_names_empty();
    check_layout();
    check_leaves();
    check_withdraw_edges();
    check_kind_choice();
    check_early_returns();
#ifndef _WIN32
    check_aborts();
#endif
    return oa::test::check_exit_status();
}

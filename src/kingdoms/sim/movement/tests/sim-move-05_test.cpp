// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circle, ring, rectangle and airborne goals, against hand-built state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::AirborneGoalRecord;
using oa::kingdoms::sim::movement::AirborneLink;
using oa::kingdoms::sim::movement::CircleGoal;
using oa::kingdoms::sim::movement::CircleGoalRecord;
using oa::kingdoms::sim::movement::GoalCell;
using oa::kingdoms::sim::movement::GoalCellList;
using oa::kingdoms::sim::movement::GoalHooks;
using oa::kingdoms::sim::movement::GoalNavigator;
using oa::kingdoms::sim::movement::RectGoal;
using oa::kingdoms::sim::movement::RectGoalRecord;
using oa::kingdoms::sim::movement::RingGoal;
using oa::kingdoms::sim::movement::RingGoalRecord;
using oa::kingdoms::sim::map::UnitWindow;
using oa::kingdoms::sim::movement::VtolGoal;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::path_cell_in_circle;
using oa::kingdoms::sim::movement::path_cell_in_ring;
using oa::kingdoms::sim::movement::path_cell_on_rect;
using oa::kingdoms::sim::movement::path_circle_distance;
using oa::kingdoms::sim::movement::path_circle_world_point;
using oa::kingdoms::sim::movement::path_init_circle_goal;
using oa::kingdoms::sim::movement::path_init_rect_goal;
using oa::kingdoms::sim::movement::path_init_ring_goal;
using oa::kingdoms::sim::movement::path_init_vtol_goal_at_point;
using oa::kingdoms::sim::movement::path_init_vtol_goal_at_unit;
using oa::kingdoms::sim::movement::path_init_vtol_goal_bound;
using oa::kingdoms::sim::movement::path_load_circle_goal;
using oa::kingdoms::sim::movement::path_load_rect_goal;
using oa::kingdoms::sim::movement::path_load_ring_goal;
using oa::kingdoms::sim::movement::path_load_vtol_goal;
using oa::kingdoms::sim::movement::path_push_circle_cell;
using oa::kingdoms::sim::movement::path_push_rect_edges;
using oa::kingdoms::sim::movement::path_push_ring_samples;
using oa::kingdoms::sim::movement::path_read_vtol_goal;
using oa::kingdoms::sim::movement::path_read_vtol_goal_loose;
using oa::kingdoms::sim::movement::path_rect_distance;
using oa::kingdoms::sim::movement::path_rect_world_point;
using oa::kingdoms::sim::movement::path_ring_distance;
using oa::kingdoms::sim::movement::path_ring_world_point;
using oa::kingdoms::sim::movement::path_save_circle_goal;
using oa::kingdoms::sim::movement::path_save_rect_goal;
using oa::kingdoms::sim::movement::path_save_ring_goal;
using oa::kingdoms::sim::movement::path_save_vtol_goal;
using oa::kingdoms::sim::movement::path_unit_in_circle;
using oa::kingdoms::sim::movement::path_write_vtol_goal;

namespace bank = oa::data::save_bank;

constexpr uint32_t k_alive = 0x01000000u;

struct Log {
    std::vector<std::string> calls;
    std::vector<std::pair<int32_t, int32_t>> bits;
    std::vector<uint32_t> fields;
    std::size_t field_at{0};
    std::vector<uint32_t> words;
    std::vector<uint32_t> held_seen;
    std::vector<KingdomsUnit*> resolved;
    VtolGoal* watch{nullptr};
    int makes{0};
    int rebinds{0};
    int unlinks{0};
    int32_t x_at_rebind{0};
    KingdomsUnit* rebound{nullptr};
    uint32_t seen_head{0};
    uint32_t seen_unit{0};
    uint32_t seen_extra{0};
    uint32_t seen_tail{0};
    uint32_t seen_make_extra{0};
};

void on_write_bits(void* context, void* writer, int32_t value, int32_t width) {
    (void)writer;
    static_cast<Log*>(context)->bits.emplace_back(value, width);
}

uint32_t on_read_bits(void* context, void* reader, int32_t width) {
    (void)reader;
    auto* log = static_cast<Log*>(context);
    log->bits.emplace_back(0, width);
    if (log->field_at >= log->fields.size()) {
        return 0;
    }
    return log->fields[log->field_at++];
}

void on_make(void* context, AirborneLink* link, KingdomsUnit* unit, uint32_t extra) {
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("link_make");
    log->makes += 1;
    log->seen_head = link->head;
    log->seen_unit = link->unit;
    log->seen_extra = link->extra;
    log->seen_tail = link->tail;
    log->seen_make_extra = extra;
    link->head = 0;
    link->unit = unit == nullptr ? 0u : unit->slot_index;
    link->extra = extra;
    link->tail = 0;
}

void on_rebind(void* context, AirborneLink* link, KingdomsUnit* unit) {
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("link_rebind");
    log->rebinds += 1;
    log->rebound = unit;
    if (log->watch != nullptr) {
        log->x_at_rebind = log->watch->position_x;
    }
    link->unit = unit == nullptr ? 0u : unit->slot_index;
}

void on_unlink(void* context, AirborneLink* link) {
    (void)link;
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("link_unlink");
    log->unlinks += 1;
}

KingdomsUnit* on_word(void* context, uint32_t word, void* saved) {
    (void)saved;
    auto* log = static_cast<Log*>(context);
    log->words.push_back(word);
    if (log->watch != nullptr) {
        uint32_t held = 0;
        std::memcpy(&held, &log->watch->unit, sizeof held);
        log->held_seen.push_back(held);
    }
    if (log->resolved.empty()) {
        return nullptr;
    }
    KingdomsUnit* unit = log->resolved.front();
    log->resolved.erase(log->resolved.begin());
    return unit;
}

void on_make_quiet(void* context, AirborneLink* link, KingdomsUnit* unit, uint32_t extra) {
    (void)context;
    (void)unit;
    (void)extra;
    link->head = 0;
    link->unit = 0;
    link->extra = 0;
    link->tail = 0;
}

GoalHooks hooks_of(Log& log) {
    GoalHooks hooks{};
    hooks.context = &log;
    hooks.write_bits = on_write_bits;
    hooks.read_bits = on_read_bits;
    hooks.link_make = on_make;
    hooks.link_rebind = on_rebind;
    hooks.link_unlink = on_unlink;
    hooks.unit_from_word = on_word;
    return hooks;
}

struct Account {
    bank::Bank saved{};

    Account() {
        bank::bank_init(&saved);
        OA_CHECK(bank::bank_reset(&saved));
        OA_CHECK(bank::bank_open_account(&saved, "goals") == false);
    }

    ~Account() { bank::bank_destroy(&saved); }

    Account(const Account&) = delete;
    Account& operator=(const Account&) = delete;

    void plant(const char* name, const void* data, uint32_t size) {
        bank::bank_open_blob_name(&saved, name);
        bank::bank_blob_seek(&saved, 0);
        OA_CHECK(bank::bank_blob_write(&saved, data, size) == size);
    }
};

struct Rig {
    KingdomsUnit unit{};
    GoalNavigator navigator{};

    Rig() { navigator.unit = 0x55u; }
};

uint32_t pack_cell(int16_t x, int16_t z) {
    return static_cast<uint16_t>(x) | (static_cast<uint32_t>(static_cast<uint16_t>(z)) << 16);
}

/// One expected cell, column then row.
struct ExpectCell {
    int16_t first{};
    int16_t second{};
};

void expect_cells(const GoalCellList& cells, const ExpectCell* expect, int count) {
    OA_CHECK(cells.count == count);
    for (int index = 0; index < count; ++index) {
        OA_CHECK(cells.storage[static_cast<std::size_t>(index)].x == expect[index].first);
        OA_CHECK(cells.storage[static_cast<std::size_t>(index)].z == expect[index].second);
    }
}

void check_circle() {
    Rig rig;
    CircleGoal goal{};
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 0) == &goal);
    OA_CHECK(goal.cell.x == 0);
    OA_CHECK(goal.cell.z == 0);
    OA_CHECK(goal.radius == 0);
    OA_CHECK(goal.radius_squared == 0);

    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0x100000, 0, 16) == &goal);
    OA_CHECK(goal.cell.x == 1);
    OA_CHECK(goal.cell.z == 0);
    OA_CHECK(goal.radius_squared == 1);

    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 20) == &goal);
    OA_CHECK(goal.radius_squared == 2);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0x7ffff, 0, 31) == &goal);
    OA_CHECK(goal.cell.x == 0);
    OA_CHECK(goal.radius_squared == 4);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0x80000, 0, -20) == &goal);
    OA_CHECK(goal.cell.x == 1);
    OA_CHECK(goal.radius_squared == 2);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, -4) == &goal);
    OA_CHECK(goal.radius_squared == 0);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 29990) == &goal);
    OA_CHECK(goal.radius_squared == 3513282);
    rig.unit.footprint_x = 2;
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 0) == &goal);
    OA_CHECK(goal.cell.x == -1);
    rig.unit.footprint_x = 0;
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 30000) == &goal);
    OA_CHECK(goal.radius_squared == 3515625);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 30001) == &goal);
    OA_CHECK(goal.radius_squared == 3515625);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, 65536) == &goal);
    OA_CHECK(goal.radius_squared == 16777216);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, -50000) == &goal);
    OA_CHECK(goal.radius_squared == -7011590);
    OA_CHECK(&path_init_circle_goal(goal, &rig.unit, 0, 0, -49985) == &goal);
    OA_CHECK(goal.radius_squared == -7017448);

    goal.cell = {0, 0};
    goal.radius_squared = 0;
    OA_CHECK(path_cell_in_circle(goal, 0, 0) == 1);
    OA_CHECK(path_cell_in_circle(goal, 1, 0) == 0);
    goal.radius_squared = 25;
    OA_CHECK(path_cell_in_circle(goal, 3, 4) == 1);
    goal.radius_squared = 24;
    OA_CHECK(path_cell_in_circle(goal, 3, 4) == 0);
    goal.radius_squared = 0;
    OA_CHECK(path_cell_in_circle(goal, 65536, 0) == 1);
    goal.cell = {0, 5};
    goal.radius_squared = 25;
    OA_CHECK(path_cell_in_circle(goal, 0, 0) == 1);
    rig.unit.cell[0] = 0;
    rig.unit.cell[1] = 0;
    OA_CHECK(path_unit_in_circle(goal, rig.unit) == 1);
    rig.unit.cell[0] = 3;
    rig.unit.cell[1] = 4;
    goal.cell = {0, 0};
    goal.radius_squared = 25;
    OA_CHECK(path_unit_in_circle(goal, rig.unit) == 1);
    goal.radius_squared = 24;
    OA_CHECK(path_unit_in_circle(goal, rig.unit) == 0);

    goal.cell = {0, 0};
    goal.radius = 10;
    OA_CHECK(path_circle_distance(goal, 0, 0) == 0);
    OA_CHECK(path_circle_distance(goal, 3, 0) == 44);
    goal.radius = 50;
    OA_CHECK(path_circle_distance(goal, 2, 2) == 0);
    goal.radius = 49;
    OA_CHECK(path_circle_distance(goal, 2, 2) == 1);
    goal.radius = 51;
    OA_CHECK(path_circle_distance(goal, 2, 2) == 0);
    goal.radius = 100;
    OA_CHECK(path_circle_distance(goal, 2, 2) == 0);

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    goal.cell = {1, 0};
    WorldPoint out{};
    out.y = 0x22222222;
    OA_CHECK(path_circle_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x100000);
    OA_CHECK(out.z == 0);
    OA_CHECK(out.y == 0x22222222);
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 2;
    goal.cell = {0, 0};
    OA_CHECK(path_circle_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x80000);
    OA_CHECK(out.z == 0x100000);

    std::array<GoalCell, 4> storage{};
    GoalCellList cells{storage, 9};
    goal.cell = {4, 5};
    path_push_circle_cell(goal, cells);
    OA_CHECK(cells.count == 1);
    OA_CHECK(cells.storage[0].x == 4);
    OA_CHECK(cells.storage[0].z == 5);

    Account account;
    CircleGoal loaded{};
    loaded.cell = {7, 8};
    loaded.radius = 3;
    loaded.radius_squared = 4;
    OA_CHECK(&path_load_circle_goal(loaded, nullptr, &account.saved, "circle") == &loaded);
    OA_CHECK(loaded.cell.x == 7);
    OA_CHECK(loaded.radius == 3);
    OA_CHECK(loaded.radius_squared == 4);

    CircleGoalRecord record{};
    record.cell = {9, 10};
    record.radius = 11;
    record.radius_squared = 12;
    account.plant("circle", &record, sizeof record);
    loaded.radius = 99;
    OA_CHECK(&path_load_circle_goal(loaded, &rig.navigator, &account.saved, nullptr) == &loaded);
    OA_CHECK(loaded.radius == 99);
    uint8_t still[16] = {};
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, still, 16) == 16);

    OA_CHECK(&path_load_circle_goal(loaded, &rig.navigator, &account.saved, "circle") == &loaded);
    OA_CHECK(loaded.cell.x == 9);
    OA_CHECK(loaded.cell.z == 10);
    OA_CHECK(loaded.radius == 11);
    OA_CHECK(loaded.radius_squared == 12);

    uint8_t extra[32] = {};
    std::memcpy(extra, &record, sizeof record);
    extra[16] = 0xff;
    account.plant("circle", extra, sizeof extra);
    loaded.radius = 99;
    OA_CHECK(&path_load_circle_goal(loaded, &rig.navigator, &account.saved, "circle") == &loaded);
    OA_CHECK(loaded.radius == 11);
    OA_CHECK(loaded.radius_squared == 12);

    account.plant("circle-short", extra, 8);
    loaded.radius = 99;
    OA_CHECK(
        &path_load_circle_goal(loaded, &rig.navigator, &account.saved, "circle-short") == &loaded
    );
    OA_CHECK(loaded.radius == 99);

    loaded.cell = {1, 2};
    loaded.radius = 3;
    loaded.radius_squared = 4;
    OA_CHECK(path_save_circle_goal(loaded, &account.saved, "circle-out") == 1);
    CircleGoalRecord saved{};
    OA_CHECK(bank::bank_blob_size(&account.saved) == 16);
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, &saved, sizeof saved) == sizeof saved);
    OA_CHECK(saved.unused == 0);
    OA_CHECK(saved.cell.x == 1);
    OA_CHECK(saved.cell.z == 2);
    OA_CHECK(saved.radius == 3);
    OA_CHECK(saved.radius_squared == 4);

    loaded.radius = 77;
    OA_CHECK(&path_load_circle_goal(loaded, &rig.navigator, nullptr, "circle") == &loaded);
    OA_CHECK(loaded.radius == 77);
}

// clang-format off
// Reference cases, generated: set svytzyrvkx, 10 cases. Do not edit by hand.
enum RingArrivalBuffer : int8_t { ring_arrival_goal, ring_arrival_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingArrivalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RingArrivalCase {
    RingArrivalRef goal_ref{};
    RingArrivalRef unit_ref{};
    int16_t goal_x{};
    int16_t goal_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    int32_t goal_square{};
    int16_t unit_x{};
    int16_t unit_z{};
    int32_t result{};
};
inline constexpr RingArrivalCase ring_arrival_cases[] = {
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, 0, 0, 0, 131, 0, 0, 0, 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, 0, 0, 1, 131, 0, 0, 0, 0},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, -6, 2, 80, 131, 25, -3, -2, 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, -6, 2, 81, 131, 25, -3, -2, 0},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, -6, 2, 79, 131, 24, -3, -2, 0},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, 20, -20, 32, 131, 5, 20, -22, 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, -100, -12, 22, 131, 3, -101, -11, 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, (-32767 - 1), 32767, 32, 131, 0, 32767, (-32767 - 1), 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, 32767, (-32767 - 1), -1, 131, 0, 32767, (-32767 - 1), 1},
    {{ring_arrival_goal, 0}, {ring_arrival_unit, 0}, 1, 1, -3, 131, 0, 0, 1, 0},
};
// End of reference cases svytzyrvkx.

// clang-format on

void check_ring_arrival() {
    for (const auto& c : ring_arrival_cases) {
        RingGoal goal{};
        goal.cell = {c.goal_x, c.goal_z};
        goal.inner = c.goal_inner;
        goal.outer = c.goal_outer;
        goal.outer_squared = c.goal_square;
        KingdomsUnit unit{};
        unit.cell[0] = c.unit_x;
        unit.cell[1] = c.unit_z;
        OA_CHECK(path_unit_in_ring(goal, unit) == c.result);
    }
}

void check_ring() {
    check_ring_arrival();
    Rig rig;
    RingGoal goal{};
    OA_CHECK(&path_init_ring_goal(goal, &rig.unit, 0, 0, 10, 10) == &goal);
    OA_CHECK(goal.inner == 10);
    OA_CHECK(goal.outer == 120);
    OA_CHECK(goal.outer_squared == 56);
    OA_CHECK(&path_init_ring_goal(goal, &rig.unit, 0, 0, 20, 10) == &goal);
    OA_CHECK(goal.outer == 20);
    OA_CHECK(goal.outer_squared == 2);
    OA_CHECK(&path_init_ring_goal(goal, &rig.unit, 0x100000, 0x300000, 20, 10) == &goal);
    OA_CHECK(goal.cell.x == 1);
    OA_CHECK(goal.cell.z == 3);
    OA_CHECK(goal.inner == 10);
    OA_CHECK(goal.outer == 20);
    OA_CHECK(goal.outer_squared == 2);

    goal.cell = {0, 0};
    goal.outer_squared = 100;
    goal.inner = 5;
    OA_CHECK(path_cell_in_ring(goal, 3, 0) == 1);
    OA_CHECK(path_cell_in_ring(goal, 11, 0) == 0);
    OA_CHECK(path_cell_in_ring(goal, 0, 0) == 0);
    goal.inner = -1;
    OA_CHECK(path_cell_in_ring(goal, 0, 0) == 1);
    goal.inner = 48;
    OA_CHECK(path_cell_in_ring(goal, 3, 0) == 1);
    goal.inner = 49;
    OA_CHECK(path_cell_in_ring(goal, 3, 0) == 0);
    goal.outer_squared = 9;
    goal.inner = 0;
    OA_CHECK(path_cell_in_ring(goal, 3, 0) == 1);
    goal.outer_squared = 2147483647;
    goal.inner = 2048000016;
    OA_CHECK(path_cell_in_ring(goal, 128000000, 16000) == 1);
    goal.inner = 1568000016;
    OA_CHECK(path_cell_in_ring(goal, 98000000, 14000) == 1);
    goal.inner = 1152000016;
    OA_CHECK(path_cell_in_ring(goal, -12000, 72000000) == 1);

    goal.outer = 10;
    goal.inner = 4;
    OA_CHECK(path_ring_distance(goal, 0, 0) == 4);
    OA_CHECK(path_ring_distance(goal, 20, 0) == 350);
    OA_CHECK(path_ring_distance(goal, 6, 0) == 98);
    goal.outer = 100;
    goal.inner = 5;
    OA_CHECK(path_ring_distance(goal, 3, 0) == 0);
    OA_CHECK(path_ring_distance(goal, 0, 0) == 5);
    goal.inner = 49;
    OA_CHECK(path_ring_distance(goal, 3, 0) == 1);
    goal.outer = 100;
    goal.inner = 5;
    OA_CHECK(path_ring_distance(goal, 0x08000000, 0) == -2147483643);
    goal.outer = 50;
    goal.inner = 100;
    OA_CHECK(path_ring_distance(goal, 2, 2) == 55);
    goal.outer = 0;
    goal.inner = 2048000016;
    OA_CHECK(path_ring_distance(goal, 128000000, 16000) == 0);
    OA_CHECK(path_ring_distance(goal, -16000, 128000000) == 0);
    goal.inner = 2048000021;
    OA_CHECK(path_ring_distance(goal, 128000000, 16000) == 5);

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    rig.unit.pos_x = 0;
    rig.unit.pos_y = 6;
    rig.unit.pos_z = 1;
    goal.cell = {0, 0};
    goal.inner = 0;
    goal.outer = 64;
    WorldPoint out{};
    out.y = 0x22222222;
    OA_CHECK(path_ring_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 2097152);
    OA_CHECK(out.y == 0x22222222);
    rig.unit.pos_x = 1;
    rig.unit.pos_z = 0;
    out.y = 0x22222222;
    OA_CHECK(path_ring_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 2097152);
    OA_CHECK(out.z == 0);
    OA_CHECK(out.y == 0x22222222);

    std::array<GoalCell, 16> storage{};
    GoalCellList cells{storage, 0};
    path_push_ring_samples(goal, &rig.unit, cells);
    const ExpectCell near_ring[16] = {
        {0, 2},
        {0, -2},
        {2, 0},
        {-2, 0},
        {-1, -2},
        {-1, -1},
        {-2, -1},
        {-2, 1},
        {-1, 1},
        {-1, 2},
        {1, 2},
        {1, 1},
        {2, 1},
        {2, -1},
        {1, -1},
        {1, -2},
    };
    expect_cells(cells, near_ring, 16);

    goal.inner = 0;
    goal.outer = 128;
    path_push_ring_samples(goal, &rig.unit, cells);
    const ExpectCell wide_ring[16] = {
        {0, 4},
        {0, -4},
        {4, 0},
        {-4, 0},
        {-2, -4},
        {-3, -3},
        {-4, -2},
        {-4, 2},
        {-3, 3},
        {-2, 4},
        {2, 4},
        {3, 3},
        {4, 2},
        {4, -2},
        {3, -3},
        {2, -4},
    };
    expect_cells(cells, wide_ring, 16);

    goal.inner = -9;
    goal.outer = -8;
    goal.cell = {0, 0};
    path_push_ring_samples(goal, &rig.unit, cells);
    OA_CHECK(cells.count == 16);
    OA_CHECK(cells.storage[0].x == 0);
    OA_CHECK(cells.storage[0].z == 0);

    goal.cell = {0, 1};
    goal.inner = 0;
    goal.outer = 16;
    path_push_ring_samples(goal, &rig.unit, cells);
    OA_CHECK(cells.storage[0].x == 0);
    OA_CHECK(cells.storage[0].z == 2);

    Account account;
    RingGoal loaded{};
    loaded.inner = 1;
    loaded.outer = 2;
    loaded.outer_squared = 3;
    OA_CHECK(&path_load_ring_goal(loaded, nullptr, &account.saved, "ring") == &loaded);
    OA_CHECK(loaded.inner == 1);
    OA_CHECK(loaded.outer == 2);
    OA_CHECK(loaded.outer_squared == 3);

    RingGoalRecord record{};
    record.cell = {4, 5};
    record.inner = 6;
    record.outer = 7;
    record.outer_squared = 8;
    account.plant("ring", &record, sizeof record);
    loaded.inner = 1;
    OA_CHECK(&path_load_ring_goal(loaded, &rig.navigator, &account.saved, nullptr) == &loaded);
    OA_CHECK(loaded.inner == 1);
    uint8_t still[20] = {};
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, still, 20) == 20);

    OA_CHECK(&path_load_ring_goal(loaded, &rig.navigator, &account.saved, "ring") == &loaded);
    OA_CHECK(loaded.cell.x == 4);
    OA_CHECK(loaded.cell.z == 5);
    OA_CHECK(loaded.inner == 6);
    OA_CHECK(loaded.outer == 7);
    OA_CHECK(loaded.outer_squared == 8);

    OA_CHECK(path_save_ring_goal(loaded, &account.saved, "ring") == 1);
    RingGoalRecord saved{};
    OA_CHECK(bank::bank_blob_size(&account.saved) == 20);
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, &saved, sizeof saved) == sizeof saved);
    OA_CHECK(saved.unused == 0);
    OA_CHECK(saved.cell.x == 4);
    OA_CHECK(saved.cell.z == 5);
    OA_CHECK(saved.inner == 6);
    OA_CHECK(saved.outer == 7);
    OA_CHECK(saved.outer_squared == 8);
    OA_CHECK(path_save_ring_goal(loaded, &account.saved, "ring-out") == 1);
    OA_CHECK(bank::bank_blob_size(&account.saved) == 20);

    account.plant("ring-short", &record, 4);
    loaded.inner = 1;
    OA_CHECK(&path_load_ring_goal(loaded, &rig.navigator, &account.saved, "ring-short") == &loaded);
    OA_CHECK(loaded.inner == 1);

    loaded.inner = 9;
    OA_CHECK(&path_load_ring_goal(loaded, &rig.navigator, nullptr, "ring") == &loaded);
    OA_CHECK(loaded.inner == 9);
}

void check_rect() {
    Rig rig;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    RectGoal goal{};
    OA_CHECK(&path_init_rect_goal(goal, &rig.unit, pack_cell(2, 3), pack_cell(4, 5)) == &goal);
    OA_CHECK(goal.left == 1);
    OA_CHECK(goal.bottom == 2);
    OA_CHECK(goal.right == 6);
    OA_CHECK(goal.top == 8);
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 3;
    OA_CHECK(&path_init_rect_goal(goal, &rig.unit, pack_cell(2, 3), pack_cell(4, 5)) == &goal);
    OA_CHECK(goal.left == 1);
    OA_CHECK(goal.bottom == 0);
    OA_CHECK(goal.right == 6);
    OA_CHECK(goal.top == 8);

    goal.left = 0;
    goal.right = 4;
    goal.bottom = 0;
    goal.top = 4;
    OA_CHECK(path_cell_on_rect(goal, 0, 2) == 1);
    OA_CHECK(path_cell_on_rect(goal, 2, 0) == 1);
    OA_CHECK(path_cell_on_rect(goal, 2, 2) == 0);
    OA_CHECK(path_cell_on_rect(goal, 0, 0) == 1);
    OA_CHECK(path_cell_on_rect(goal, -1, 0) == 0);
    OA_CHECK(path_cell_on_rect(goal, 0, 5) == 0);
    OA_CHECK(path_cell_on_rect(goal, 4, 2) == 1);
    OA_CHECK(path_cell_on_rect(goal, 2, 4) == 1);
    goal.left = 5;
    goal.right = 1;
    goal.bottom = 0;
    goal.top = 4;
    OA_CHECK(path_cell_on_rect(goal, 5, 0) == 1);
    goal.left = 0;
    goal.right = 4;
    goal.bottom = 0;
    goal.top = 4;

    OA_CHECK(path_rect_distance(goal, 2, 2) == 32);
    OA_CHECK(path_rect_distance(goal, -1, 2) == 16);
    OA_CHECK(path_rect_distance(goal, -1, -1) == 22);
    OA_CHECK(path_rect_distance(goal, -3, -1) == 54);
    OA_CHECK(path_rect_distance(goal, 2, -2) == 32);
    goal.left = 0;
    goal.right = 10;
    goal.bottom = 0;
    goal.top = 10;
    OA_CHECK(path_rect_distance(goal, 8, 5) == 32);
    OA_CHECK(path_rect_distance(goal, 12, 5) == 32);
    goal.left = 0;
    goal.right = 4;
    goal.bottom = 0;
    goal.top = 4;

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    rig.unit.cell[0] = 2;
    rig.unit.cell[1] = 2;
    WorldPoint out{};
    out.y = 0x33333333;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 0x200000);
    OA_CHECK(out.y == 0x33333333);

    rig.unit.cell[0] = -1;
    rig.unit.cell[1] = 2;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 0x200000);

    goal.left = 65537;
    rig.unit.cell[0] = 0;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x100000);

    goal.left = 4;
    goal.right = 2;
    goal.bottom = 0;
    goal.top = 10;
    rig.unit.cell[0] = 4;
    rig.unit.cell[1] = 5;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x400000);
    OA_CHECK(out.z == 0x500000);

    goal.left = 0;
    goal.right = 10;
    goal.bottom = 5;
    goal.top = 1;
    rig.unit.cell[0] = 5;
    rig.unit.cell[1] = 5;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x500000);
    OA_CHECK(out.z == 0x500000);

    goal.left = 0;
    goal.right = 6;
    goal.bottom = 0;
    goal.top = 2;
    rig.unit.cell[0] = 3;
    rig.unit.cell[1] = 1;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x300000);
    OA_CHECK(out.z == 0x200000);

    goal.left = 0;
    goal.right = 4;
    goal.bottom = 0;
    goal.top = 10;
    rig.unit.cell[0] = 3;
    rig.unit.cell[1] = 1;
    OA_CHECK(path_rect_world_point(goal, &rig.unit, out) == 1);
    OA_CHECK(out.x == 0x400000);
    OA_CHECK(out.z == 0x100000);

    goal.left = 0;
    goal.right = 2;
    goal.bottom = 0;
    goal.top = 3;
    std::array<GoalCell, 16> storage{};
    GoalCellList cells{storage, 0};
    path_push_rect_edges(goal, cells);
    const ExpectCell border[10] = {
        {0, 0},
        {0, 3},
        {1, 0},
        {1, 3},
        {2, 0},
        {2, 3},
        {0, 1},
        {2, 1},
        {0, 2},
        {2, 2},
    };
    expect_cells(cells, border, 10);

    Account account;
    RectGoal loaded{};
    loaded.left = 9;
    loaded.right = 8;
    loaded.bottom = 7;
    loaded.top = 6;
    account.plant("rect", &loaded, 4);
    OA_CHECK(&path_load_rect_goal(loaded, &account.saved, nullptr) == &loaded);
    OA_CHECK(loaded.left == 9);
    uint8_t closed[4] = {};
    OA_CHECK(bank::bank_blob_read(&account.saved, closed, 4) == 0);

    RectGoalRecord record{};
    record.left = 1;
    record.right = 2;
    record.bottom = 3;
    record.top = 4;
    account.plant("rect", &record, sizeof record);
    OA_CHECK(&path_load_rect_goal(loaded, &account.saved, "rect") == &loaded);
    OA_CHECK(loaded.left == 1);
    OA_CHECK(loaded.right == 2);
    OA_CHECK(loaded.bottom == 3);
    OA_CHECK(loaded.top == 4);

    OA_CHECK(path_save_rect_goal(loaded, &account.saved, "rect") == 1);
    RectGoalRecord saved{};
    OA_CHECK(bank::bank_blob_size(&account.saved) == 20);
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, &saved, sizeof saved) == sizeof saved);
    OA_CHECK(saved.unused == 0);
    OA_CHECK(saved.left == 1);
    OA_CHECK(saved.right == 2);
    OA_CHECK(saved.bottom == 3);
    OA_CHECK(saved.top == 4);
    OA_CHECK(path_save_rect_goal(loaded, &account.saved, "rect-out") == 1);
    OA_CHECK(bank::bank_blob_size(&account.saved) == 20);

    account.plant("rect-short", &record, 4);
    loaded.left = 9;
    OA_CHECK(&path_load_rect_goal(loaded, &account.saved, "rect-short") == &loaded);
    OA_CHECK(loaded.left == 9);

    loaded.left = 9;
    OA_CHECK(&path_load_rect_goal(loaded, nullptr, "rect") == &loaded);
    OA_CHECK(loaded.left == 9);
}

void fill_goal(VtolGoal& goal) {
    goal = VtolGoal{};
    std::memset(goal.carried_prefix, 0x5a, sizeof goal.carried_prefix);
    std::memset(goal.block_after_unit, 0x5a, sizeof goal.block_after_unit);
    std::memset(goal.link_rest, 0x5a, sizeof goal.link_rest);
    goal.flags = 9;
    goal.arrive_radius = 9;
    goal.height_bias = 9;
    goal.stored_heading = 7;
    goal.piece = 9;
    goal.unit = 0x11111111u;
    goal.position_x = 1;
    goal.position_y = 2;
    goal.position_z = 3;
    goal.stand_off = 99;
    goal.carried_prefix[4] = 0xab;
    goal.carried_prefix[5] = 0xab;
    goal.carried_prefix[6] = 0xab;
    goal.carried_prefix[7] = 0xab;
}

void check_widths(const Log& log, int count) {
    const int32_t widths[] = {8, 16, 16, 16, 16, 16, 32, 32, 32};
    OA_CHECK(static_cast<int>(log.bits.size()) == count);
    for (int index = 0; index < count; ++index) {
        OA_CHECK(log.bits[static_cast<std::size_t>(index)].second == widths[index]);
    }
}

void check_airborne() {
    Rig rig;
    rig.unit.pos_x = 11;
    rig.unit.pos_y = 22;
    rig.unit.pos_z = 33;
    rig.unit.slot_index = 0x11;
    rig.unit.flags = k_alive;
    KingdomsUnit bound{};
    bound.slot_index = 0x00ab;
    bound.flags = k_alive;
    bound.pos_x = 99;

    Log log;
    GoalHooks hooks = hooks_of(log);
    VtolGoal goal{};
    fill_goal(goal);
    log.watch = &goal;
    OA_CHECK(
        &path_init_vtol_goal_at_unit(goal, &rig.navigator, &rig.unit, &bound, 0x1234, hooks) ==
        &goal
    );
    OA_CHECK(goal.flags == 5);
    OA_CHECK(goal.piece == 0x1234);
    OA_CHECK(goal.arrive_radius == 0);
    OA_CHECK(goal.height_bias == 0);
    OA_CHECK(goal.stored_heading == 7);
    OA_CHECK(goal.stand_off == 99);
    OA_CHECK(goal.unit == 0x55u);
    OA_CHECK(goal.position_x == 11);
    OA_CHECK(goal.position_y == 22);
    OA_CHECK(goal.position_z == 33);
    OA_CHECK(goal.target == 0x00abu);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.rebinds == 1);
    OA_CHECK(log.rebound == &bound);
    OA_CHECK(log.calls[0] == "link_make");
    OA_CHECK(log.calls[1] == "link_rebind");

    log = Log{};
    hooks = hooks_of(log);
    WorldPoint point{40, 41, 42};
    fill_goal(goal);
    OA_CHECK(&path_init_vtol_goal_at_point(goal, &rig.navigator, point, hooks) == &goal);
    OA_CHECK(goal.flags == 0x20);
    OA_CHECK(goal.piece == -1);
    OA_CHECK(goal.arrive_radius == 0);
    OA_CHECK(goal.height_bias == 0);
    OA_CHECK(goal.position_x == 40);
    OA_CHECK(goal.position_y == 41);
    OA_CHECK(goal.position_z == 42);
    OA_CHECK(goal.unit == 0x55u);
    OA_CHECK(goal.target == 0);
    OA_CHECK(goal.stored_heading == 7);
    OA_CHECK(goal.stand_off == 99);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.rebinds == 0);

    log = Log{};
    hooks = hooks_of(log);
    fill_goal(goal);
    log.watch = &goal;
    OA_CHECK(&path_init_vtol_goal_bound(goal, &rig.navigator, &bound, point, hooks) == &goal);
    OA_CHECK(goal.flags == 0xa3);
    OA_CHECK(goal.piece == -1);
    OA_CHECK(goal.arrive_radius == 0);
    OA_CHECK(goal.height_bias == 0);
    OA_CHECK(goal.position_x == 40);
    OA_CHECK(goal.position_y == 41);
    OA_CHECK(goal.position_z == 42);
    OA_CHECK(goal.unit == 0x55u);
    OA_CHECK(goal.target == 0x00abu);
    OA_CHECK(goal.stored_heading == 7);
    OA_CHECK(goal.stand_off == 99);
    OA_CHECK(log.x_at_rebind == 1);
    OA_CHECK(log.calls[0] == "link_make");
    OA_CHECK(log.calls[1] == "link_rebind");

    log = Log{};
    hooks = hooks_of(log);
    fill_goal(goal);
    std::memcpy(goal.block_after_unit, "\x11\x11\x11\x11", 4);
    goal.target = 0x22222222u;
    std::memcpy(goal.link_rest, "\x33\x33\x33\x33\x44\x44\x44\x44", 8);
    OA_CHECK(&path_init_vtol_goal_at_point(goal, &rig.navigator, point, hooks) == &goal);
    OA_CHECK(log.seen_head == 0x11111111u);
    OA_CHECK(log.seen_unit == 0x22222222u);
    OA_CHECK(log.seen_extra == 0x33333333u);
    OA_CHECK(log.seen_tail == 0x44444444u);
    OA_CHECK(log.seen_make_extra == 0);
    uint32_t stored_head = 0;
    uint32_t stored_extra = 0;
    uint32_t stored_tail = 0;
    std::memcpy(&stored_head, goal.block_after_unit, 4);
    std::memcpy(&stored_extra, goal.link_rest, 4);
    std::memcpy(&stored_tail, goal.link_rest + 4, 4);
    OA_CHECK(stored_head == 0);
    OA_CHECK(goal.target == 0);
    OA_CHECK(stored_extra == 0);
    OA_CHECK(stored_tail == 0);

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x100;
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits.size() == 1);
    OA_CHECK(log.bits[0].first == 0x100);
    OA_CHECK(log.bits[0].second == 8);

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x105;
    goal.piece = -2;
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits.size() == 3);
    OA_CHECK(log.bits[0].first == 0x105);
    OA_CHECK(log.bits[0].second == 8);
    OA_CHECK(log.bits[1].first == -2);
    OA_CHECK(log.bits[1].second == 16);
    OA_CHECK(log.bits[2].first == 0x00ab);
    OA_CHECK(log.bits[2].second == 16);

    bound.flags = 0;
    log = Log{};
    hooks = hooks_of(log);
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits[2].first == 0);
    bound.flags = k_alive | 0x1000u;
    log = Log{};
    hooks = hooks_of(log);
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits[2].first == 0x00ab);
    bound.flags = k_alive;

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0xa3;
    goal.arrive_radius = 3;
    goal.height_bias = 4;
    goal.stored_heading = 5;
    goal.position_x = 6;
    goal.position_y = 7;
    goal.position_z = 8;
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits.size() == 6);
    OA_CHECK(log.bits[3].first == 6);
    OA_CHECK(log.bits[3].second == 32);
    OA_CHECK(log.bits[4].first == 7);
    OA_CHECK(log.bits[4].second == 32);
    OA_CHECK(log.bits[5].first == 8);
    OA_CHECK(log.bits[5].second == 32);

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x10;
    goal.arrive_radius = 21;
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits.size() == 2);
    if (log.bits.size() == 2) {
        OA_CHECK(log.bits[1].first == 21);
        OA_CHECK(log.bits[1].second == 16);
    }

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x40;
    goal.stored_heading = 22;
    path_write_vtol_goal(goal, &bound, &log, hooks);
    OA_CHECK(log.bits.size() == 2);
    if (log.bits.size() == 2) {
        OA_CHECK(log.bits[1].first == 22);
        OA_CHECK(log.bits[1].second == 16);
    }

    std::array<KingdomsUnit, 3> pool{};
    pool[0].flags = k_alive;
    pool[0].slot_index = 0;
    pool[1].flags = k_alive;
    pool[1].slot_index = 1;
    pool[2].flags = k_alive;
    pool[2].slot_index = 2;
    const UnitWindow window{pool.data(), &pool[2]};

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 7, 0};
    VtolGoal read{};
    fill_goal(read);
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(read.unit == 0x55u);
    OA_CHECK(read.carried_prefix[4] == 0);
    OA_CHECK(read.carried_prefix[5] == 0);
    OA_CHECK(read.carried_prefix[6] == 0);
    OA_CHECK(read.carried_prefix[7] == 0);
    OA_CHECK(read.piece == 7);
    OA_CHECK(read.target == 0);
    OA_CHECK(log.rebound == nullptr);
    OA_CHECK(log.rebinds == 1);
    OA_CHECK(log.bits[0].second == 8);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 1};
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(log.rebound == &pool[1]);
    OA_CHECK(read.target == 1);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 2};
    pool[2].flags = k_alive | 0x1000u;
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(log.rebound == nullptr);

    pool[2].flags = k_alive;
    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 2};
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(log.rebound == &pool[2]);
    OA_CHECK(read.target == 2);

    pool[1].flags = 0;
    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 1};
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(log.rebound == nullptr);
    pool[1].flags = k_alive;

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x79, 4, 1, 11, 12, 13, 14, 15, 16};
    fill_goal(read);
    OA_CHECK(&path_read_vtol_goal(read, 0x66u, &log, window, hooks) == &read);
    check_widths(log, 9);
    OA_CHECK(read.flags == 0x79);
    OA_CHECK(read.piece == 4);
    OA_CHECK(read.arrive_radius == 11);
    OA_CHECK(read.height_bias == 12);
    OA_CHECK(read.stored_heading == 13);
    OA_CHECK(read.position_x == 14);
    OA_CHECK(read.position_y == 15);
    OA_CHECK(read.position_z == 16);
    OA_CHECK(read.unit == 0x66u);
    OA_CHECK(log.rebound == &pool[1]);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x20, 60, 61, 62};
    fill_goal(read);
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(read.position_x == 60);
    OA_CHECK(read.position_y == 61);
    OA_CHECK(read.position_z == 62);
    OA_CHECK(read.arrive_radius == 0);
    OA_CHECK(read.height_bias == 0);
    OA_CHECK(read.stored_heading == 0);
    OA_CHECK(log.rebinds == 0);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x00};
    read.position_x = 77;
    OA_CHECK(&path_read_vtol_goal(read, 0x55u, &log, window, hooks) == &read);
    OA_CHECK(read.position_x == 77);
    OA_CHECK(log.bits[0].second == 8);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x79, 4, 9, 11, 12, 13, 14, 15, 16};
    fill_goal(read);
    read.unit = 0x55u;
    OA_CHECK(&path_read_vtol_goal_loose(read, &log, hooks) == &read);
    check_widths(log, 9);
    OA_CHECK(read.piece == 4);
    OA_CHECK(read.target == 0);
    OA_CHECK(log.rebinds == 0);
    OA_CHECK(read.unit == 0x55u);
    OA_CHECK(read.carried_prefix[4] == 0);
    OA_CHECK(read.carried_prefix[7] == 0);
    OA_CHECK(read.position_z == 16);
    OA_CHECK(read.arrive_radius == 11);

    Account account;
    AirborneGoalRecord stored{};
    stored.held_slot = 0x0011;
    stored.link_words[0] = 0x00003322u;
    stored.bound_slot = 0x00ab;
    stored.flags = 0x00cd;
    stored.along = 1;
    stored.across = 2;
    stored.spare = 3;
    stored.range = 4;
    stored.x = 5;
    stored.y = 6;
    stored.z = 7;
    stored.tail = 8;
    account.plant("air", &stored, sizeof stored);
    KingdomsUnit resolved_held{};
    KingdomsUnit resolved_bound{};
    log = Log{};
    hooks = hooks_of(log);
    log.resolved = {&resolved_held, &resolved_bound};
    VtolGoal loaded{};
    fill_goal(loaded);
    log.watch = &loaded;
    OA_CHECK(&path_load_vtol_goal(loaded, &account.saved, "air", hooks) == &loaded);
    OA_CHECK(log.words.size() == 2);
    OA_CHECK(log.words[0] == 0x33220011u);
    OA_CHECK(log.words[1] == 0x00cd00abu);
    OA_CHECK(log.held_seen.size() == 2);
    OA_CHECK(log.held_seen[0] == 0x11111111u);
    OA_CHECK(log.held_seen[1] == 0x33220011u);
    OA_CHECK(loaded.unit == 0x33220011u);
    OA_CHECK(log.rebound == &resolved_bound);
    OA_CHECK(loaded.flags == 0x00cd);
    OA_CHECK(loaded.arrive_radius == 1);
    OA_CHECK(loaded.height_bias == 2);
    OA_CHECK(loaded.stored_heading == 3);
    OA_CHECK(loaded.piece == 4);
    OA_CHECK(loaded.position_x == 5);
    OA_CHECK(loaded.position_y == 6);
    OA_CHECK(loaded.position_z == 7);
    OA_CHECK(loaded.stand_off == 8);
    OA_CHECK(log.makes == 2);
    OA_CHECK(log.unlinks == 1);

    account.plant("air-short", &stored, 4);
    log = Log{};
    hooks = hooks_of(log);
    loaded.flags = 70;
    OA_CHECK(&path_load_vtol_goal(loaded, &account.saved, "air-short", hooks) == &loaded);
    OA_CHECK(loaded.flags == 70);
    OA_CHECK(log.unlinks == 1);

    fill_goal(loaded);
    loaded.flags = 0x00cd;
    loaded.arrive_radius = 1;
    loaded.height_bias = 2;
    loaded.stored_heading = 3;
    loaded.piece = 4;
    loaded.position_x = 5;
    loaded.position_y = 6;
    loaded.position_z = 7;
    loaded.stand_off = 8;
    log = Log{};
    hooks = hooks_of(log);
    OA_CHECK(path_save_vtol_goal(loaded, &rig.unit, &bound, &account.saved, "air", hooks) == 1);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.unlinks == 1);
    AirborneGoalRecord written{};
    OA_CHECK(bank::bank_blob_size(&account.saved) == 0x36);
    bank::bank_blob_seek(&account.saved, 0);
    OA_CHECK(bank::bank_blob_read(&account.saved, &written, sizeof written) == sizeof written);
    const auto* bytes = reinterpret_cast<const uint8_t*>(&written);
    for (int index = 0; index < 8; ++index) {
        OA_CHECK(bytes[index] == 0);
    }
    for (int index = 0x0a; index < 0x1a; ++index) {
        OA_CHECK(bytes[index] == 0);
    }
    OA_CHECK(written.held_slot == 0x0011);
    OA_CHECK(written.bound_slot == 0x00ab);
    OA_CHECK(written.flags == 0x00cd);
    OA_CHECK(written.along == 1);
    OA_CHECK(written.across == 2);
    OA_CHECK(written.spare == 3);
    OA_CHECK(written.range == 4);
    OA_CHECK(written.x == 5);
    OA_CHECK(written.y == 6);
    OA_CHECK(written.z == 7);
    OA_CHECK(written.tail == 8);

    account.plant("kept", &stored, sizeof stored);
    loaded.flags = 70;
    log = Log{};
    hooks = hooks_of(log);
    OA_CHECK(&path_load_vtol_goal(loaded, &account.saved, nullptr, hooks) == &loaded);
    OA_CHECK(loaded.flags == 70);
    uint8_t gone[4] = {};
    OA_CHECK(bank::bank_blob_read(&account.saved, gone, 4) == 0);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        struct rlimit cores{1, 1};
        setrlimit(RLIMIT_CORE, &cores);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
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

void call_missing_circle() {
    CircleGoal goal{};
    (void)path_init_circle_goal(goal, nullptr, 0, 0, 0);
}

void call_missing_ring() {
    RingGoal goal{};
    (void)path_init_ring_goal(goal, nullptr, 0, 0, 0, 0);
}

void call_missing_rect() {
    RectGoal goal{};
    (void)path_init_rect_goal(goal, nullptr, 0, 0);
}

void call_missing_air() {
    VtolGoal goal{};
    GoalNavigator navigator{};
    GoalHooks hooks{};
    (void)path_init_vtol_goal_at_unit(goal, &navigator, nullptr, nullptr, 0, hooks);
}

void call_missing_point() {
    VtolGoal goal{};
    WorldPoint point{};
    GoalHooks hooks{};
    (void)path_init_vtol_goal_at_point(goal, nullptr, point, hooks);
}

void call_missing_bound() {
    VtolGoal goal{};
    WorldPoint point{};
    GoalHooks hooks{};
    (void)path_init_vtol_goal_bound(goal, nullptr, nullptr, point, hooks);
}

void call_unset_write() {
    VtolGoal goal{};
    GoalHooks hooks{};
    path_write_vtol_goal(goal, nullptr, nullptr, hooks);
}

void call_unset_read() {
    VtolGoal goal{};
    GoalHooks hooks{};
    hooks.link_make = on_make_quiet;
    int reader = 0;
    (void)path_read_vtol_goal(goal, 0, &reader, UnitWindow{}, hooks);
}

void call_unset_make() {
    VtolGoal goal{};
    GoalNavigator navigator{};
    WorldPoint point{};
    GoalHooks hooks{};
    (void)path_init_vtol_goal_at_point(goal, &navigator, point, hooks);
}

void call_unset_rebind() {
    VtolGoal goal{};
    GoalNavigator navigator{};
    WorldPoint point{};
    GoalHooks hooks{};
    hooks.link_make = on_make_quiet;
    (void)path_init_vtol_goal_bound(goal, &navigator, nullptr, point, hooks);
}

void call_unset_unlink() {
    VtolGoal goal{};
    GoalHooks hooks{};
    hooks.link_make = on_make_quiet;
    (void)path_save_vtol_goal(goal, nullptr, nullptr, nullptr, "air", hooks);
}

void call_unset_word() {
    Account account;
    AirborneGoalRecord record{};
    account.plant("air", &record, sizeof record);
    VtolGoal goal{};
    GoalHooks hooks{};
    hooks.link_make = on_make_quiet;
    (void)path_load_vtol_goal(goal, &account.saved, "air", hooks);
}

void call_full_circle() {
    CircleGoal goal{};
    GoalCellList cells{};
    path_push_circle_cell(goal, cells);
}

void call_full_ring() {
    KingdomsUnit unit{};
    RingGoal goal{};
    goal.outer = 64;
    std::array<GoalCell, 15> storage{};
    GoalCellList cells{storage, 0};
    path_push_ring_samples(goal, &unit, cells);
}

void call_full_rect() {
    RectGoal goal{};
    goal.right = 1;
    goal.top = 1;
    std::array<GoalCell, 1> storage{};
    GoalCellList cells{storage, 0};
    path_push_rect_edges(goal, cells);
}

void check_ends() {
    expect_program_end("path_init_circle_goal: missing navigator unit\n", call_missing_circle);
    expect_program_end("path_init_ring_goal: missing navigator unit\n", call_missing_ring);
    expect_program_end("path_init_rect_goal: missing navigator unit\n", call_missing_rect);
    expect_program_end("path_init_vtol_goal_at_unit: missing navigator unit\n", call_missing_air);
    expect_program_end(
        "path_init_vtol_goal_at_point: missing navigator unit\n", call_missing_point
    );
    expect_program_end("path_init_vtol_goal_bound: missing navigator unit\n", call_missing_bound);
    expect_program_end("not implemented: write_bits\n", call_unset_write);
    expect_program_end("not implemented: read_bits\n", call_unset_read);
    expect_program_end("not implemented: link_make\n", call_unset_make);
    expect_program_end("not implemented: link_rebind\n", call_unset_rebind);
    expect_program_end("not implemented: link_unlink\n", call_unset_unlink);
    expect_program_end("not implemented: unit_from_word\n", call_unset_word);
    expect_program_end("list full: circle_cells\n", call_full_circle);
    expect_program_end("list full: ring_samples\n", call_full_ring);
    expect_program_end("list full: rect_edges\n", call_full_rect);
}
#endif

// clang-format off
// Reference cases, generated: set vwnhwhghrk, 5 cases. Do not edit by hand.
enum PathCellInCircleBuffer : int8_t { path_cell_in_circle_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCellInCircleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathCellInCircleCase {
    const char* name{};
    PathCellInCircleRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_radius{};
    int32_t goal_radius_squared{};
    int32_t result{};
};
inline constexpr PathCellInCircleCase path_cell_in_circle_cases[] = {
    {"origin", {path_cell_in_circle_goal, 0}, 0, 0, 0, 0, 0, 0, 1},
    {"three four", {path_cell_in_circle_goal, 0}, 3, 4, 0, 0, 0, 25, 1},
    {"just out", {path_cell_in_circle_goal, 0}, 3, 4, 0, 0, 0, 24, 0},
    {"column not row", {path_cell_in_circle_goal, 0}, 0, 0, 0, 5, 0, 25, 1},
    {"wrapped square", {path_cell_in_circle_goal, 0}, 65536, 0, 0, 0, 0, 0, 1},
};
// End of reference cases vwnhwhghrk.
// clang-format on

// clang-format off
// Reference cases, generated: set zgkqrkmmtv, 5 cases. Do not edit by hand.
enum PathCircleDistanceBuffer : int8_t { path_circle_distance_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCircleDistanceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathCircleDistanceCase {
    const char* name{};
    PathCircleDistanceRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_radius{};
    int32_t goal_radius_squared{};
    int32_t result{};
};
inline constexpr PathCircleDistanceCase path_circle_distance_cases[] = {
    {"origin", {path_circle_distance_goal, 0}, 0, 0, 0, 0, 0, 0, 0},
    {"east", {path_circle_distance_goal, 0}, 3, 0, 0, 0, 0, 0, 54},
    {"under radius", {path_circle_distance_goal, 0}, 2, 2, 0, 0, 51, 0, 0},
    {"equal radius", {path_circle_distance_goal, 0}, 2, 2, 0, 0, 50, 0, 0},
    {"one over", {path_circle_distance_goal, 0}, 2, 2, 0, 0, 49, 0, 1},
};
// End of reference cases zgkqrkmmtv.
// clang-format on

// clang-format off
// Reference cases, generated: set xrjryxwpvq, 7 cases. Do not edit by hand.
enum PathCellInRingBuffer : int8_t { path_cell_in_ring_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCellInRingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathCellInRingCase {
    const char* name{};
    PathCellInRingRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    int32_t goal_outer_squared{};
    int32_t result{};
};
inline constexpr PathCellInRingCase path_cell_in_ring_cases[] = {
    {"inside small", {path_cell_in_ring_goal, 0}, 3, 0, 0, 0, 5, 0, 100, 1},
    {"outside square", {path_cell_in_ring_goal, 0}, 11, 0, 0, 0, 5, 0, 100, 0},
    {"centre outside inner", {path_cell_in_ring_goal, 0}, 0, 0, 0, 0, 5, 0, 100, 0},
    {"square met", {path_cell_in_ring_goal, 0}, 3, 0, 0, 0, 0, 0, 9, 1},
    {"wide east", {path_cell_in_ring_goal, 0}, 128000000, 16000, 0, 0, 2048000016, 0, 2147483647, 1},
    {"wide north-east", {path_cell_in_ring_goal, 0}, 98000000, 14000, 0, 0, 1568000016, 0, 2147483647, 1},
    {"wide north", {path_cell_in_ring_goal, 0}, -12000, 72000000, 0, 0, 1152000016, 0, 2147483647, 1},
};
// End of reference cases xrjryxwpvq.
// clang-format on

// clang-format off
// Reference cases, generated: set vgmgvnhswx, 8 cases. Do not edit by hand.
enum PathRingDistanceBuffer : int8_t { path_ring_distance_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathRingDistanceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathRingDistanceCase {
    const char* name{};
    PathRingDistanceRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    int32_t goal_outer_squared{};
    int32_t result{};
};
inline constexpr PathRingDistanceCase path_ring_distance_cases[] = {
    {"centre", {path_ring_distance_goal, 0}, 0, 0, 0, 0, 4, 10, 0, 4},
    {"outside", {path_ring_distance_goal, 0}, 20, 0, 0, 0, 4, 10, 0, 350},
    {"between", {path_ring_distance_goal, 0}, 6, 0, 0, 0, 4, 10, 0, 98},
    {"on the ring", {path_ring_distance_goal, 0}, 3, 0, 0, 0, 5, 100, 0, 0},
    {"wide zero", {path_ring_distance_goal, 0}, 128000000, 16000, 0, 0, 2048000016, 0, 0, 0},
    {"wide swapped", {path_ring_distance_goal, 0}, -16000, 128000000, 0, 0, 2048000016, 0, 0, 0},
    {"wide five", {path_ring_distance_goal, 0}, 128000000, 16000, 0, 0, 2048000021, 0, 0, 5},
    {"large gap", {path_ring_distance_goal, 0}, 134217728, 0, 0, 0, 5, 100, 0, -2147483643},
};
// End of reference cases vgmgvnhswx.
// clang-format on

// clang-format off
// Reference cases, generated: set hmkxpmgmxz, 6 cases. Do not edit by hand.
enum PathCellOnRectBuffer : int8_t { path_cell_on_rect_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCellOnRectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathCellOnRectCase {
    const char* name{};
    PathCellOnRectRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int32_t goal_left{};
    int32_t goal_right{};
    int32_t goal_bottom{};
    int32_t goal_top{};
    int32_t result{};
};
inline constexpr PathCellOnRectCase path_cell_on_rect_cases[] = {
    {"left edge", {path_cell_on_rect_goal, 0}, 0, 2, 0, 4, 0, 4, 1},
    {"right column", {path_cell_on_rect_goal, 0}, 4, 2, 0, 4, 0, 4, 1},
    {"top row", {path_cell_on_rect_goal, 0}, 2, 4, 0, 4, 0, 4, 1},
    {"bottom row", {path_cell_on_rect_goal, 0}, 5, 0, 5, 1, 0, 4, 1},
    {"inside", {path_cell_on_rect_goal, 0}, 2, 2, 0, 4, 0, 4, 0},
    {"outside", {path_cell_on_rect_goal, 0}, -1, 0, 0, 4, 0, 4, 0},
};
// End of reference cases hmkxpmgmxz.
// clang-format on

// clang-format off
// Reference cases, generated: set swqrghmqks, 5 cases. Do not edit by hand.
enum PathRectDistanceBuffer : int8_t { path_rect_distance_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathRectDistanceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathRectDistanceCase {
    const char* name{};
    PathRectDistanceRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int32_t goal_left{};
    int32_t goal_right{};
    int32_t goal_bottom{};
    int32_t goal_top{};
    int32_t result{};
};
inline constexpr PathRectDistanceCase path_rect_distance_cases[] = {
    {"centre", {path_rect_distance_goal, 0}, 2, 2, 0, 4, 0, 4, 32},
    {"nearer right", {path_rect_distance_goal, 0}, 8, 5, 0, 10, 0, 10, 32},
    {"past right", {path_rect_distance_goal, 0}, 12, 5, 0, 10, 0, 10, 32},
    {"outside corner", {path_rect_distance_goal, 0}, -1, -1, 0, 4, 0, 4, 22},
    {"below", {path_rect_distance_goal, 0}, 2, -2, 0, 4, 0, 4, 32},
};
// End of reference cases swqrghmqks.
// Reference cases, generated: set jhjwmqwxjk, 3 cases. Do not edit by hand.
enum PathRingWorldPointBuffer : int8_t { path_ring_world_point_goal, path_ring_world_point_navigator, path_ring_world_point_unit, path_ring_world_point_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathRingWorldPointRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathRingWorldPointCase {
    const char* name{};
    PathRingWorldPointRef goal_arg{};
    PathRingWorldPointRef out_arg{};
    PathRingWorldPointRef goal_nav_ptr{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    PathRingWorldPointRef navigator_unit_ptr{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_footprint_x{};
    int16_t unit_footprint_z{};
    int32_t point_y{};
    int32_t result{};
    /// Index into path_ring_world_point_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PathRingWorldPointCase path_ring_world_point_cases[] = {
    {"known axis", {path_ring_world_point_goal, 0}, {path_ring_world_point_point, 0}, {path_ring_world_point_navigator, 0}, 0, 0, 0, 64, {path_ring_world_point_unit, 0}, 0, 6, 1, 0, 0, 572662306, 1, 0, 1},
    {"on the cell", {path_ring_world_point_goal, 0}, {path_ring_world_point_point, 0}, {path_ring_world_point_navigator, 0}, 1, 0, 0, 16, {path_ring_world_point_unit, 0}, 1048576, 0, 0, 0, 0, 572662306, 1, 1, 2},
    {"off axis", {path_ring_world_point_goal, 0}, {path_ring_world_point_point, 0}, {path_ring_world_point_navigator, 0}, 0, 0, 0, 64, {path_ring_world_point_unit, 0}, 1048576, 0, 2097152, 0, 0, 572662306, 1, 3, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathRingWorldPointChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PathRingWorldPointChange path_ring_world_point_changes[] = {
    {path_ring_world_point_point, 10, 0x20},
    {path_ring_world_point_point, 2, 0x10},
    {path_ring_world_point_point, 10, 0x08},
    {path_ring_world_point_point, 1, 0x63},
    {path_ring_world_point_point, 2, 0x0e},
    {path_ring_world_point_point, 9, 0x95},
    {path_ring_world_point_point, 10, 0x1c},
};
// End of reference cases jhjwmqwxjk.
// clang-format on

void check_recorded() {
    for (const PathCellInCircleCase& item : path_cell_in_circle_cases) {
        CircleGoal goal{};
        goal.cell.x = item.goal_cell_x;
        goal.cell.z = item.goal_cell_z;
        goal.radius = item.goal_radius;
        goal.radius_squared = item.goal_radius_squared;
        OA_CHECK(path_cell_in_circle(goal, item.x, item.z) == item.result);
    }
    for (const PathCircleDistanceCase& item : path_circle_distance_cases) {
        CircleGoal goal{};
        goal.cell.x = item.goal_cell_x;
        goal.cell.z = item.goal_cell_z;
        goal.radius = item.goal_radius;
        goal.radius_squared = item.goal_radius_squared;
        OA_CHECK(path_circle_distance(goal, item.x, item.z) == item.result);
    }
    for (const PathCellInRingCase& item : path_cell_in_ring_cases) {
        RingGoal goal{};
        goal.cell.x = item.goal_cell_x;
        goal.cell.z = item.goal_cell_z;
        goal.inner = item.goal_inner;
        goal.outer = item.goal_outer;
        goal.outer_squared = item.goal_outer_squared;
        OA_CHECK(path_cell_in_ring(goal, item.x, item.z) == item.result);
    }
    for (const PathRingDistanceCase& item : path_ring_distance_cases) {
        RingGoal goal{};
        goal.cell.x = item.goal_cell_x;
        goal.cell.z = item.goal_cell_z;
        goal.inner = item.goal_inner;
        goal.outer = item.goal_outer;
        goal.outer_squared = item.goal_outer_squared;
        OA_CHECK(path_ring_distance(goal, item.x, item.z) == item.result);
    }
    for (const PathCellOnRectCase& item : path_cell_on_rect_cases) {
        RectGoal goal{};
        goal.left = item.goal_left;
        goal.right = item.goal_right;
        goal.bottom = item.goal_bottom;
        goal.top = item.goal_top;
        OA_CHECK(path_cell_on_rect(goal, item.x, item.z) == item.result);
    }
    for (const PathRectDistanceCase& item : path_rect_distance_cases) {
        RectGoal goal{};
        goal.left = item.goal_left;
        goal.right = item.goal_right;
        goal.bottom = item.goal_bottom;
        goal.top = item.goal_top;
        OA_CHECK(path_rect_distance(goal, item.x, item.z) == item.result);
    }
    for (const PathRingWorldPointCase& item : path_ring_world_point_cases) {
        RingGoal goal{};
        goal.cell.x = item.goal_cell_x;
        goal.cell.z = item.goal_cell_z;
        goal.inner = item.goal_inner;
        goal.outer = item.goal_outer;
        KingdomsUnit unit{};
        unit.pos_x = item.unit_pos_x;
        unit.pos_y = item.unit_pos_y;
        unit.pos_z = item.unit_pos_z;
        unit.footprint_x = item.unit_footprint_x;
        unit.footprint_z = item.unit_footprint_z;
        WorldPoint out{};
        out.y = item.point_y;
        OA_CHECK(path_ring_world_point(goal, &unit, out) == item.result);
        uint8_t expect[12] = {};
        std::memcpy(expect + 4, &item.point_y, sizeof item.point_y);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const PathRingWorldPointChange& change =
                path_ring_world_point_changes[item.first_change + index];
            OA_CHECK(change.buffer == path_ring_world_point_point);
            OA_CHECK(change.offset < sizeof expect);
            if (change.offset < sizeof expect) {
                expect[change.offset] = change.value;
            }
        }
        int32_t expect_x = 0;
        int32_t expect_y = 0;
        int32_t expect_z = 0;
        std::memcpy(&expect_x, expect, 4);
        std::memcpy(&expect_y, expect + 4, 4);
        std::memcpy(&expect_z, expect + 8, 4);
        OA_CHECK(out.x == expect_x);
        OA_CHECK(out.y == expect_y);
        OA_CHECK(out.z == expect_z);
    }
}

// clang-format off
// Reference cases, generated: set xwgwzryvyg, 4 cases. Do not edit by hand.
enum KeepPathBuffer : int8_t { keep_path_goal, keep_path_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeepPathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeepPathCase {
    const char* name{};
    KeepPathRef self{};
    KeepPathRef goal_child{};
    uint32_t order_marks{};
    int32_t result{};
};
inline constexpr KeepPathCase keep_path_cases[] = {
    {"0", {keep_path_goal, 0}, {-1, 0}, 0u, 0},
    {"1", {keep_path_goal, 0}, {keep_path_order, 0}, 0u, 0},
    {"2", {keep_path_goal, 0}, {keep_path_order, 0}, 256u, 0},
    {"3", {keep_path_goal, 0}, {keep_path_order, 0}, 4294967295u, 0},
};
// End of reference cases xwgwzryvyg.

// Reference cases, generated: set tmkxsghktt, 7 cases. Do not edit by hand.
enum OnBorderBuffer : int8_t { on_border_goal, on_border_unit, on_border_vt };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OnBorderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OnBorderCase {
    const char* name{};
    OnBorderRef self{};
    OnBorderRef mover{};
    OnBorderRef goal_table{};
    int32_t goal_left{};
    int32_t goal_right{};
    int32_t goal_bottom{};
    int32_t goal_top{};
    int16_t unit_x{};
    int16_t unit_z{};
    int32_t result{};
};
inline constexpr OnBorderCase on_border_cases[] = {
    {"0", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, -4, 3, 1},
    {"1", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, 8, 10, 1},
    {"2", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, -5, 1, 0},
    {"3", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, 3, 0, 0},
    {"4", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, 0, -5, 1},
    {"5", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, 8, 11, 0},
    {"6", {on_border_goal, 0}, {on_border_unit, 0}, {on_border_vt, 0}, -4, 8, -5, 10, 0, 10, 1},
};
// End of reference cases tmkxsghktt.

// clang-format on

void check_rectangle_arrival() {
    for (const auto& row : on_border_cases) {
        const RectGoal goal{{}, row.goal_left, row.goal_right, row.goal_bottom, row.goal_top};
        KingdomsUnit unit{};
        unit.cell[0] = row.unit_x;
        unit.cell[1] = row.unit_z;
        OA_CHECK(path_unit_on_rect(goal, unit) == row.result);
    }
    for (const auto& row : keep_path_cases) {
        OA_CHECK(oa::kingdoms::sim::movement::path_keep_fixed_goal() == row.result);
    }
}

// clang-format off
// Reference cases, generated: set vxvtgmznxt, 49 cases. Do not edit by hand.
enum CircleGridHoldsBuffer : int8_t { circle_grid_holds_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleGridHoldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CircleGridHoldsCase {
    CircleGridHoldsRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_radius{};
    int32_t goal_radius_squared{};
    int32_t result{};
};
inline constexpr CircleGridHoldsCase circle_grid_holds_cases[] = {
    {{circle_grid_holds_goal, 0}, -4, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 2, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 3, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 4, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 5, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 9, -9, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, -4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, -4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 2, -4, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 3, -4, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 4, -4, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 5, -4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 9, -4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, -3, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, -3, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 2, -3, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 3, -3, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 4, -3, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 5, -3, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 9, -3, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, -2, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, -2, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 2, -2, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 3, -2, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 4, -2, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 5, -2, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 9, -2, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, -1, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, -1, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 2, -1, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 3, -1, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 4, -1, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 5, -1, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 9, -1, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, 0, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, 0, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 2, 0, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 3, 0, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 4, 0, 3, -2, 40, 6, 1},
    {{circle_grid_holds_goal, 0}, 5, 0, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 9, 0, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, -4, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 1, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 2, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 3, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 4, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 5, 4, 3, -2, 40, 6, 0},
    {{circle_grid_holds_goal, 0}, 9, 4, 3, -2, 40, 6, 0},
};
// End of reference cases vxvtgmznxt.

// Reference cases, generated: set ztkmhtjrqt, 49 cases. Do not edit by hand.
enum CircleGridCostBuffer : int8_t { circle_grid_cost_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleGridCostRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CircleGridCostCase {
    CircleGridCostRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_radius{};
    int32_t goal_radius_squared{};
    int32_t result{};
};
inline constexpr CircleGridCostCase circle_grid_cost_cases[] = {
    {{circle_grid_cost_goal, 0}, -4, -9, 3, -2, 40, 6, 135},
    {{circle_grid_cost_goal, 0}, 1, -9, 3, -2, 40, 6, 100},
    {{circle_grid_cost_goal, 0}, 2, -9, 3, -2, 40, 6, 93},
    {{circle_grid_cost_goal, 0}, 3, -9, 3, -2, 40, 6, 86},
    {{circle_grid_cost_goal, 0}, 4, -9, 3, -2, 40, 6, 93},
    {{circle_grid_cost_goal, 0}, 5, -9, 3, -2, 40, 6, 100},
    {{circle_grid_cost_goal, 0}, 9, -9, 3, -2, 40, 6, 128},
    {{circle_grid_cost_goal, 0}, -4, -4, 3, -2, 40, 6, 100},
    {{circle_grid_cost_goal, 0}, 1, -4, 3, -2, 40, 6, 10},
    {{circle_grid_cost_goal, 0}, 2, -4, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 3, -4, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 4, -4, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 5, -4, 3, -2, 40, 6, 10},
    {{circle_grid_cost_goal, 0}, 9, -4, 3, -2, 40, 6, 82},
    {{circle_grid_cost_goal, 0}, -4, -3, 3, -2, 40, 6, 93},
    {{circle_grid_cost_goal, 0}, 1, -3, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 2, -3, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 3, -3, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 4, -3, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 5, -3, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 9, -3, 3, -2, 40, 6, 75},
    {{circle_grid_cost_goal, 0}, -4, -2, 3, -2, 40, 6, 86},
    {{circle_grid_cost_goal, 0}, 1, -2, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 2, -2, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 3, -2, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 4, -2, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 5, -2, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 9, -2, 3, -2, 40, 6, 68},
    {{circle_grid_cost_goal, 0}, -4, -1, 3, -2, 40, 6, 93},
    {{circle_grid_cost_goal, 0}, 1, -1, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 2, -1, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 3, -1, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 4, -1, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 5, -1, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 9, -1, 3, -2, 40, 6, 75},
    {{circle_grid_cost_goal, 0}, -4, 0, 3, -2, 40, 6, 100},
    {{circle_grid_cost_goal, 0}, 1, 0, 3, -2, 40, 6, 10},
    {{circle_grid_cost_goal, 0}, 2, 0, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 3, 0, 3, -2, 40, 6, 0},
    {{circle_grid_cost_goal, 0}, 4, 0, 3, -2, 40, 6, 3},
    {{circle_grid_cost_goal, 0}, 5, 0, 3, -2, 40, 6, 10},
    {{circle_grid_cost_goal, 0}, 9, 0, 3, -2, 40, 6, 82},
    {{circle_grid_cost_goal, 0}, -4, 4, 3, -2, 40, 6, 128},
    {{circle_grid_cost_goal, 0}, 1, 4, 3, -2, 40, 6, 82},
    {{circle_grid_cost_goal, 0}, 2, 4, 3, -2, 40, 6, 75},
    {{circle_grid_cost_goal, 0}, 3, 4, 3, -2, 40, 6, 68},
    {{circle_grid_cost_goal, 0}, 4, 4, 3, -2, 40, 6, 75},
    {{circle_grid_cost_goal, 0}, 5, 4, 3, -2, 40, 6, 82},
    {{circle_grid_cost_goal, 0}, 9, 4, 3, -2, 40, 6, 110},
};
// End of reference cases ztkmhtjrqt.

// Reference cases, generated: set gmjxkwthgh, 49 cases. Do not edit by hand.
enum RingGridHoldsBuffer : int8_t { ring_grid_holds_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingGridHoldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RingGridHoldsCase {
    RingGridHoldsRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    int32_t goal_outer_squared{};
    int32_t result{};
};
inline constexpr RingGridHoldsCase ring_grid_holds_cases[] = {
    {{ring_grid_holds_goal, 0}, -4, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 2, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 9, -9, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, -4, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, -4, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, 2, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, -4, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, 9, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, -4, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 2, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 9, -3, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, -4, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 2, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, -2, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 9, -2, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, -4, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 2, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 9, -1, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, -4, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, 0, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, 2, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 4, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, 0, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, 9, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, -4, 4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 1, 4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 2, 4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 3, 4, 3, -2, 40, 96, 36, 1},
    {{ring_grid_holds_goal, 0}, 4, 4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 5, 4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_holds_goal, 0}, 9, 4, 3, -2, 40, 96, 36, 0},
};
// End of reference cases gmjxkwthgh.

// Reference cases, generated: set xrpkxgtpgr, 49 cases. Do not edit by hand.
enum RingGridCostBuffer : int8_t { ring_grid_cost_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingGridCostRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RingGridCostCase {
    RingGridCostRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    int32_t goal_inner{};
    int32_t goal_outer{};
    int32_t goal_outer_squared{};
    int32_t result{};
};
inline constexpr RingGridCostCase ring_grid_cost_cases[] = {
    {{ring_grid_cost_goal, 0}, -4, -9, 3, -2, 40, 96, 36, 79},
    {{ring_grid_cost_goal, 0}, 1, -9, 3, -2, 40, 96, 36, 44},
    {{ring_grid_cost_goal, 0}, 2, -9, 3, -2, 40, 96, 36, 37},
    {{ring_grid_cost_goal, 0}, 3, -9, 3, -2, 40, 96, 36, 30},
    {{ring_grid_cost_goal, 0}, 4, -9, 3, -2, 40, 96, 36, 37},
    {{ring_grid_cost_goal, 0}, 5, -9, 3, -2, 40, 96, 36, 44},
    {{ring_grid_cost_goal, 0}, 9, -9, 3, -2, 40, 96, 36, 72},
    {{ring_grid_cost_goal, 0}, -4, -4, 3, -2, 40, 96, 36, 44},
    {{ring_grid_cost_goal, 0}, 1, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_cost_goal, 0}, 2, -4, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 3, -4, 3, -2, 40, 96, 36, 8},
    {{ring_grid_cost_goal, 0}, 4, -4, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 5, -4, 3, -2, 40, 96, 36, 0},
    {{ring_grid_cost_goal, 0}, 9, -4, 3, -2, 40, 96, 36, 26},
    {{ring_grid_cost_goal, 0}, -4, -3, 3, -2, 40, 96, 36, 37},
    {{ring_grid_cost_goal, 0}, 1, -3, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 2, -3, 3, -2, 40, 96, 36, 18},
    {{ring_grid_cost_goal, 0}, 3, -3, 3, -2, 40, 96, 36, 24},
    {{ring_grid_cost_goal, 0}, 4, -3, 3, -2, 40, 96, 36, 18},
    {{ring_grid_cost_goal, 0}, 5, -3, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 9, -3, 3, -2, 40, 96, 36, 19},
    {{ring_grid_cost_goal, 0}, -4, -2, 3, -2, 40, 96, 36, 30},
    {{ring_grid_cost_goal, 0}, 1, -2, 3, -2, 40, 96, 36, 8},
    {{ring_grid_cost_goal, 0}, 2, -2, 3, -2, 40, 96, 36, 24},
    {{ring_grid_cost_goal, 0}, 3, -2, 3, -2, 40, 96, 36, 40},
    {{ring_grid_cost_goal, 0}, 4, -2, 3, -2, 40, 96, 36, 24},
    {{ring_grid_cost_goal, 0}, 5, -2, 3, -2, 40, 96, 36, 8},
    {{ring_grid_cost_goal, 0}, 9, -2, 3, -2, 40, 96, 36, 12},
    {{ring_grid_cost_goal, 0}, -4, -1, 3, -2, 40, 96, 36, 37},
    {{ring_grid_cost_goal, 0}, 1, -1, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 2, -1, 3, -2, 40, 96, 36, 18},
    {{ring_grid_cost_goal, 0}, 3, -1, 3, -2, 40, 96, 36, 24},
    {{ring_grid_cost_goal, 0}, 4, -1, 3, -2, 40, 96, 36, 18},
    {{ring_grid_cost_goal, 0}, 5, -1, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 9, -1, 3, -2, 40, 96, 36, 19},
    {{ring_grid_cost_goal, 0}, -4, 0, 3, -2, 40, 96, 36, 44},
    {{ring_grid_cost_goal, 0}, 1, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_cost_goal, 0}, 2, 0, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 3, 0, 3, -2, 40, 96, 36, 8},
    {{ring_grid_cost_goal, 0}, 4, 0, 3, -2, 40, 96, 36, 5},
    {{ring_grid_cost_goal, 0}, 5, 0, 3, -2, 40, 96, 36, 0},
    {{ring_grid_cost_goal, 0}, 9, 0, 3, -2, 40, 96, 36, 26},
    {{ring_grid_cost_goal, 0}, -4, 4, 3, -2, 40, 96, 36, 72},
    {{ring_grid_cost_goal, 0}, 1, 4, 3, -2, 40, 96, 36, 26},
    {{ring_grid_cost_goal, 0}, 2, 4, 3, -2, 40, 96, 36, 19},
    {{ring_grid_cost_goal, 0}, 3, 4, 3, -2, 40, 96, 36, 12},
    {{ring_grid_cost_goal, 0}, 4, 4, 3, -2, 40, 96, 36, 19},
    {{ring_grid_cost_goal, 0}, 5, 4, 3, -2, 40, 96, 36, 26},
    {{ring_grid_cost_goal, 0}, 9, 4, 3, -2, 40, 96, 36, 54},
};
// End of reference cases xrpkxgtpgr.

// Reference cases, generated: set shrrwzxwgh, 49 cases. Do not edit by hand.
enum BorderGridHoldsBuffer : int8_t { border_grid_holds_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BorderGridHoldsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BorderGridHoldsCase {
    BorderGridHoldsRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int32_t goal_left{};
    int32_t goal_right{};
    int32_t goal_bottom{};
    int32_t goal_top{};
    int32_t result{};
};
inline constexpr BorderGridHoldsCase border_grid_holds_cases[] = {
    {{border_grid_holds_goal, 0}, -4, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 2, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, -9, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, -4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, -4, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 2, -4, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 3, -4, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 4, -4, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 5, -4, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 9, -4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, -3, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 2, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, -3, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, -2, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 2, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, -2, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, -1, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 2, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, -1, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, 0, 1, 6, -4, 1, 1},
    {{border_grid_holds_goal, 0}, 2, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, 0, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, -4, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 1, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 2, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 3, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 4, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 5, 4, 1, 6, -4, 1, 0},
    {{border_grid_holds_goal, 0}, 9, 4, 1, 6, -4, 1, 0},
};
// End of reference cases shrrwzxwgh.

// Reference cases, generated: set qwzmhmrtvt, 49 cases. Do not edit by hand.
enum BorderGridCostBuffer : int8_t { border_grid_cost_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BorderGridCostRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BorderGridCostCase {
    BorderGridCostRef goal_arg{};
    int32_t x{};
    int32_t z{};
    int32_t goal_left{};
    int32_t goal_right{};
    int32_t goal_bottom{};
    int32_t goal_top{};
    int32_t result{};
};
inline constexpr BorderGridCostCase border_grid_cost_cases[] = {
    {{border_grid_cost_goal, 0}, -4, -9, 1, 6, -4, 1, 110},
    {{border_grid_cost_goal, 0}, 1, -9, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 2, -9, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 3, -9, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 4, -9, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 5, -9, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 9, -9, 1, 6, -4, 1, 98},
    {{border_grid_cost_goal, 0}, -4, -4, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 1, -4, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 2, -4, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 3, -4, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 4, -4, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 5, -4, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 9, -4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, -4, -3, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 1, -3, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 2, -3, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 3, -3, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 4, -3, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 5, -3, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 9, -3, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, -4, -2, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 1, -2, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 2, -2, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 3, -2, 1, 6, -4, 1, 32},
    {{border_grid_cost_goal, 0}, 4, -2, 1, 6, -4, 1, 32},
    {{border_grid_cost_goal, 0}, 5, -2, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 9, -2, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, -4, -1, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 1, -1, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 2, -1, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 3, -1, 1, 6, -4, 1, 32},
    {{border_grid_cost_goal, 0}, 4, -1, 1, 6, -4, 1, 32},
    {{border_grid_cost_goal, 0}, 5, -1, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 9, -1, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, -4, 0, 1, 6, -4, 1, 80},
    {{border_grid_cost_goal, 0}, 1, 0, 1, 6, -4, 1, 0},
    {{border_grid_cost_goal, 0}, 2, 0, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 3, 0, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 4, 0, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 5, 0, 1, 6, -4, 1, 16},
    {{border_grid_cost_goal, 0}, 9, 0, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, -4, 4, 1, 6, -4, 1, 98},
    {{border_grid_cost_goal, 0}, 1, 4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, 2, 4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, 3, 4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, 4, 4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, 5, 4, 1, 6, -4, 1, 48},
    {{border_grid_cost_goal, 0}, 9, 4, 1, 6, -4, 1, 66},
};
// End of reference cases qwzmhmrtvt.

// clang-format on

template <class Case>
CircleGoal circle_of(const Case& c) {
    return {{}, {c.goal_cell_x, c.goal_cell_z}, c.goal_radius, c.goal_radius_squared};
}

template <class Case>
RingGoal ring_of(const Case& c) {
    return {{}, {c.goal_cell_x, c.goal_cell_z}, c.goal_inner, c.goal_outer, c.goal_outer_squared};
}

template <class Case>
RectGoal border_of(const Case& c) {
    return {{}, c.goal_left, c.goal_right, c.goal_bottom, c.goal_top};
}

/// The three goals over one grid of cells, seven columns by seven rows. The
/// Total Annihilation test of its ground goals uses the same goals and cells.
void check_goal_grid() {
    for (const auto& c : circle_grid_holds_cases)
        OA_CHECK(path_cell_in_circle(circle_of(c), c.x, c.z) == c.result);
    for (const auto& c : circle_grid_cost_cases)
        OA_CHECK(path_circle_distance(circle_of(c), c.x, c.z) == c.result);
    for (const auto& c : ring_grid_holds_cases)
        OA_CHECK(path_cell_in_ring(ring_of(c), c.x, c.z) == c.result);
    for (const auto& c : ring_grid_cost_cases)
        OA_CHECK(path_ring_distance(ring_of(c), c.x, c.z) == c.result);
    for (const auto& c : border_grid_holds_cases)
        OA_CHECK(path_cell_on_rect(border_of(c), c.x, c.z) == c.result);
    for (const auto& c : border_grid_cost_cases)
        OA_CHECK(path_rect_distance(border_of(c), c.x, c.z) == c.result);
}

} // namespace

int main() {
    check_goal_grid();
    check_rectangle_arrival();
    check_circle();
    check_ring();
    check_rect();
    check_airborne();
    check_recorded();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

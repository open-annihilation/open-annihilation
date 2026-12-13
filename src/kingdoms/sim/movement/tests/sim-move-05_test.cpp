// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circle, ring, rectangle and airborne goals, against hand-built state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::AirborneGoal;
using oa::kingdoms::sim::movement::AirborneGoalRecord;
using oa::kingdoms::sim::movement::AirborneLink;
using oa::kingdoms::sim::movement::CircleGoal;
using oa::kingdoms::sim::movement::CircleGoalRecord;
using oa::kingdoms::sim::movement::GoalCell;
using oa::kingdoms::sim::movement::GoalCellList;
using oa::kingdoms::sim::movement::GoalHooks;
using oa::kingdoms::sim::movement::GoalNavigator;
using oa::kingdoms::sim::movement::NavPoint;
using oa::kingdoms::sim::movement::RectGoal;
using oa::kingdoms::sim::movement::RectGoalRecord;
using oa::kingdoms::sim::movement::RingGoal;
using oa::kingdoms::sim::movement::RingGoalRecord;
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

struct Log {
    std::vector<std::string> calls;
    std::vector<uint8_t> bytes;
    int32_t cursor{0};
    bool short_read{false};
    std::vector<std::pair<int32_t, int32_t>> bits;
    std::vector<uint32_t> fields;
    std::size_t field_at{0};
    std::vector<uint32_t> words;
    std::vector<KingdomsUnit*> resolved;
    int makes{0};
    int rebinds{0};
    int unlinks{0};
    KingdomsUnit* rebound{nullptr};
};

void on_bind(void* context, void* stream, void* source) {
    (void)stream;
    (void)source;
    static_cast<Log*>(context)->calls.emplace_back("stream_bind");
}

void on_seek(void* context, void* stream, int32_t offset) {
    (void)stream;
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("stream_seek");
    log->cursor = offset;
}

int32_t on_read(void* context, void* stream, void* dest, int32_t size) {
    (void)stream;
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("stream_read");
    if (log->short_read || size < 0 || static_cast<std::size_t>(size) > log->bytes.size()) {
        return 0;
    }
    std::memcpy(dest, log->bytes.data(), static_cast<std::size_t>(size));
    return size;
}

void on_write(void* context, void* stream, const void* src, int32_t size) {
    (void)stream;
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("stream_write");
    log->bytes.assign(static_cast<const uint8_t*>(src), static_cast<const uint8_t*>(src) + size);
}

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
    link->unit = unit;
    link->next = nullptr;
    link->extra = extra;
}

void on_rebind(void* context, AirborneLink* link, KingdomsUnit* unit) {
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("link_rebind");
    log->rebinds += 1;
    log->rebound = unit;
    link->unit = unit;
}

void on_unlink(void* context, AirborneLink* link) {
    (void)link;
    auto* log = static_cast<Log*>(context);
    log->calls.emplace_back("link_unlink");
    log->unlinks += 1;
}

KingdomsUnit* on_word(void* context, uint32_t word, void* stream) {
    (void)stream;
    auto* log = static_cast<Log*>(context);
    log->words.push_back(word);
    if (log->resolved.empty()) {
        return nullptr;
    }
    KingdomsUnit* unit = log->resolved.front();
    log->resolved.erase(log->resolved.begin());
    return unit;
}

GoalHooks hooks_of(Log& log) {
    GoalHooks hooks{};
    hooks.context = &log;
    hooks.stream_bind = on_bind;
    hooks.stream_seek = on_seek;
    hooks.stream_read = on_read;
    hooks.stream_write = on_write;
    hooks.write_bits = on_write_bits;
    hooks.read_bits = on_read_bits;
    hooks.link_make = on_make;
    hooks.link_rebind = on_rebind;
    hooks.link_unlink = on_unlink;
    hooks.unit_from_word = on_word;
    return hooks;
}

struct Rig {
    KingdomsUnit unit{};
    GoalNavigator navigator{};

    Rig() { navigator.unit = &unit; }
};

uint32_t pack_cell(int16_t x, int16_t z) {
    return static_cast<uint16_t>(x) | (static_cast<uint32_t>(static_cast<uint16_t>(z)) << 16);
}

void check_circle() {
    Rig rig;
    CircleGoal goal{};
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 0);
    OA_CHECK(goal.cell.x == 0);
    OA_CHECK(goal.cell.z == 0);
    OA_CHECK(goal.radius == 0);
    OA_CHECK(goal.radius_squared == 0);

    (void)path_init_circle_goal(goal, &rig.navigator, 0x100000, 0, 16);
    OA_CHECK(goal.cell.x == 1);
    OA_CHECK(goal.cell.z == 0);
    OA_CHECK(goal.radius_squared == 1);

    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 20);
    OA_CHECK(goal.radius_squared == 2);
    (void)path_init_circle_goal(goal, &rig.navigator, 0x7ffff, 0, 31);
    OA_CHECK(goal.cell.x == 0);
    OA_CHECK(goal.radius_squared == 4);
    (void)path_init_circle_goal(goal, &rig.navigator, 0x80000, 0, -20);
    OA_CHECK(goal.cell.x == 1);
    OA_CHECK(goal.radius_squared == 2);
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, -4);
    OA_CHECK(goal.radius_squared == 0);
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 29990);
    OA_CHECK(goal.radius_squared == 3513282);
    rig.unit.footprint_x = 2;
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 0);
    OA_CHECK(goal.cell.x == -1);
    rig.unit.footprint_x = 0;
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 30001);
    OA_CHECK(goal.radius_squared == 3515625);
    (void)path_init_circle_goal(goal, &rig.navigator, 0, 0, 65536);
    OA_CHECK(goal.radius_squared == 16777216);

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

    rig.unit.cell[0] = 3;
    rig.unit.cell[1] = 4;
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
    goal.radius = 100;
    OA_CHECK(path_circle_distance(goal, 2, 2) == 0);

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    goal.cell = {1, 0};
    NavPoint out{};
    out.y = 0x22222222;
    OA_CHECK(path_circle_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0x100000);
    OA_CHECK(out.z == 0);
    OA_CHECK(out.y == 0x22222222);
    rig.unit.footprint_x = 1;
    goal.cell = {0, 0};
    OA_CHECK(path_circle_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0x80000);

    std::array<GoalCell, 4> storage{};
    GoalCellList cells{storage, 9};
    goal.cell = {4, 5};
    path_push_circle_cell(goal, cells);
    OA_CHECK(cells.count == 1);
    OA_CHECK(cells.storage[0].x == 4);
    OA_CHECK(cells.storage[0].z == 5);

    Log log;
    GoalHooks hooks = hooks_of(log);
    CircleGoal loaded{};
    loaded.cell = {7, 8};
    loaded.radius = 3;
    loaded.radius_squared = 4;
    (void)path_load_circle_goal(loaded, &rig.navigator, nullptr, &log, hooks);
    OA_CHECK(loaded.cell.x == 7);
    OA_CHECK(loaded.radius == 3);
    OA_CHECK(loaded.radius_squared == 4);
    OA_CHECK(log.calls.empty());

    CircleGoalRecord record{};
    record.cell = {9, 10};
    record.radius = 11;
    record.radius_squared = 12;
    log.bytes.resize(sizeof record);
    std::memcpy(log.bytes.data(), &record, sizeof record);
    (void)path_load_circle_goal(loaded, &rig.navigator, &log, &log, hooks);
    OA_CHECK(loaded.cell.x == 9);
    OA_CHECK(loaded.cell.z == 10);
    OA_CHECK(loaded.radius == 11);
    OA_CHECK(loaded.radius_squared == 12);

    log.short_read = true;
    loaded.radius = 3;
    (void)path_load_circle_goal(loaded, &rig.navigator, &log, &log, hooks);
    OA_CHECK(loaded.radius == 3);

    log = Log{};
    hooks = hooks_of(log);
    loaded.cell = {1, 2};
    loaded.radius = 3;
    loaded.radius_squared = 4;
    int sentinel = 0;
    OA_CHECK(path_save_circle_goal(loaded, &sentinel, &log, &log, hooks) == 1);
    OA_CHECK(log.bytes.size() == 16);
    OA_CHECK(log.bytes[0] == 0);
    OA_CHECK(log.bytes[1] == 0);
    OA_CHECK(log.bytes[2] == 0);
    OA_CHECK(log.bytes[3] == 0);
    CircleGoalRecord saved{};
    std::memcpy(&saved, log.bytes.data(), sizeof saved);
    OA_CHECK(saved.unused == 0);
    OA_CHECK(saved.cell.x == 1);
    OA_CHECK(saved.cell.z == 2);
    OA_CHECK(saved.radius == 3);
    OA_CHECK(saved.radius_squared == 4);
}

void check_ring() {
    Rig rig;
    RingGoal goal{};
    (void)path_init_ring_goal(goal, &rig.navigator, 0, 0, 10, 10);
    OA_CHECK(goal.inner == 10);
    OA_CHECK(goal.outer == 120);
    OA_CHECK(goal.outer_squared == 56);
    (void)path_init_ring_goal(goal, &rig.navigator, 0, 0, 20, 10);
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

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    rig.unit.pos_x = 0;
    rig.unit.pos_y = 6;
    rig.unit.pos_z = 1;
    goal.cell = {0, 0};
    goal.inner = 0;
    goal.outer = 64;
    NavPoint out{};
    out.y = 0x22222222;
    OA_CHECK(path_ring_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 2097152);
    OA_CHECK(out.y == 0x22222222);
    rig.unit.pos_x = 1;
    rig.unit.pos_z = 0;
    out.y = 0x22222222;
    OA_CHECK(path_ring_world_point(goal, out) == 1);
    OA_CHECK(out.x == 2097152);
    OA_CHECK(out.z == 0);
    OA_CHECK(out.y == 0x22222222);

    std::array<GoalCell, 16> storage{};
    GoalCellList cells{storage, 0};
    path_push_ring_samples(goal, cells);
    OA_CHECK(cells.count == 16);
    const std::array<std::pair<int16_t, int16_t>, 16> expect{{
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
    }};
    for (std::size_t index = 0; index < expect.size(); ++index) {
        OA_CHECK(cells.storage[index].x == expect[index].first);
        OA_CHECK(cells.storage[index].z == expect[index].second);
    }

    Log log;
    GoalHooks hooks = hooks_of(log);
    RingGoal loaded{};
    loaded.inner = 1;
    loaded.outer = 2;
    loaded.outer_squared = 3;
    (void)path_load_ring_goal(loaded, nullptr, &log, &log, hooks);
    OA_CHECK(loaded.inner == 1);
    OA_CHECK(log.calls.empty());
    RingGoalRecord record{};
    record.cell = {4, 5};
    record.inner = 6;
    record.outer = 7;
    record.outer_squared = 8;
    log.bytes.resize(sizeof record);
    std::memcpy(log.bytes.data(), &record, sizeof record);
    (void)path_load_ring_goal(loaded, &rig.navigator, &log, &log, hooks);
    OA_CHECK(loaded.cell.x == 4);
    OA_CHECK(loaded.inner == 6);
    OA_CHECK(loaded.outer == 7);
    OA_CHECK(loaded.outer_squared == 8);
    log = Log{};
    hooks = hooks_of(log);
    OA_CHECK(path_save_ring_goal(loaded, nullptr, &log, &log, hooks) == 1);
    OA_CHECK(log.bytes.size() == 20);
    OA_CHECK(log.bytes[0] == 0);
    OA_CHECK(log.bytes[3] == 0);
}

void check_rect() {
    Rig rig;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    RectGoal goal{};
    (void)path_init_rect_goal(goal, &rig.navigator, pack_cell(2, 3), pack_cell(4, 5));
    OA_CHECK(goal.left == 1);
    OA_CHECK(goal.bottom == 2);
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

    OA_CHECK(path_rect_distance(goal, 2, 2) == 32);
    OA_CHECK(path_rect_distance(goal, -1, 2) == 16);
    OA_CHECK(path_rect_distance(goal, -1, -1) == 22);
    OA_CHECK(path_rect_distance(goal, -3, -1) == 54);
    OA_CHECK(path_rect_distance(goal, 2, -2) == 32);

    rig.unit.footprint_x = 0;
    rig.unit.footprint_z = 0;
    rig.unit.cell[0] = 2;
    rig.unit.cell[1] = 2;
    NavPoint out{};
    out.y = 0x33333333;
    OA_CHECK(path_rect_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 0x200000);
    OA_CHECK(out.y == 0x33333333);

    rig.unit.cell[0] = -1;
    rig.unit.cell[1] = 2;
    OA_CHECK(path_rect_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0);
    OA_CHECK(out.z == 0x200000);

    goal.left = 65537;
    rig.unit.cell[0] = 0;
    OA_CHECK(path_rect_world_point(goal, out) == 1);
    OA_CHECK(out.x == 0x100000);

    goal.left = 0;
    goal.right = 2;
    goal.bottom = 0;
    goal.top = 3;
    std::array<GoalCell, 16> storage{};
    GoalCellList cells{storage, 0};
    path_push_rect_edges(goal, cells);
    OA_CHECK(cells.count == 10);
    const std::array<std::pair<int16_t, int16_t>, 10> expect{{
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
    }};
    for (std::size_t index = 0; index < expect.size(); ++index) {
        OA_CHECK(cells.storage[index].x == expect[index].first);
        OA_CHECK(cells.storage[index].z == expect[index].second);
    }

    Log log;
    GoalHooks hooks = hooks_of(log);
    RectGoal loaded{};
    loaded.left = 9;
    (void)path_load_rect_goal(loaded, nullptr, &log, &log, hooks);
    OA_CHECK(log.calls.size() == 3);
    OA_CHECK(loaded.left == 9);
    RectGoalRecord record{};
    record.left = 1;
    record.right = 2;
    record.bottom = 3;
    record.top = 4;
    log.bytes.resize(sizeof record);
    std::memcpy(log.bytes.data(), &record, sizeof record);
    (void)path_load_rect_goal(loaded, nullptr, &log, &log, hooks);
    OA_CHECK(loaded.left == 1);
    OA_CHECK(loaded.right == 2);
    OA_CHECK(loaded.bottom == 3);
    OA_CHECK(loaded.top == 4);
    log = Log{};
    hooks = hooks_of(log);
    OA_CHECK(path_save_rect_goal(loaded, nullptr, &log, &log, hooks) == 1);
    OA_CHECK(log.bytes.size() == 20);
    OA_CHECK(log.bytes[0] == 0);
}

void check_airborne() {
    Rig rig;
    rig.unit.pos_x = 11;
    rig.unit.pos_y = 22;
    rig.unit.pos_z = 33;
    rig.unit.slot_index = 0x11;
    rig.unit.flags = 0x01000000;
    KingdomsUnit bound{};
    bound.slot_index = 0x00ab;
    bound.flags = 0x01000000;
    bound.pos_x = 99;

    Log log;
    GoalHooks hooks = hooks_of(log);
    AirborneGoal goal{};
    goal.spare = 7;
    goal.tail = 99;
    (void)path_init_vtol_goal_at_unit(goal, &rig.navigator, &bound, 0x1234, hooks);
    OA_CHECK(goal.flags == 5);
    OA_CHECK(goal.range == 0x1234);
    OA_CHECK(goal.along == 0);
    OA_CHECK(goal.across == 0);
    OA_CHECK(goal.spare == 7);
    OA_CHECK(goal.tail == 99);
    OA_CHECK(goal.held == &rig.unit);
    OA_CHECK(goal.x == 11);
    OA_CHECK(goal.y == 22);
    OA_CHECK(goal.z == 33);
    OA_CHECK(goal.link.unit == &bound);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.rebinds == 1);
    OA_CHECK(log.calls[0] == "link_make");
    OA_CHECK(log.calls[1] == "link_rebind");

    log = Log{};
    hooks = hooks_of(log);
    NavPoint point{40, 41, 42};
    goal = AirborneGoal{};
    goal.spare = 7;
    (void)path_init_vtol_goal_at_point(goal, &rig.navigator, point, hooks);
    OA_CHECK(goal.flags == 0x20);
    OA_CHECK(goal.range == -1);
    OA_CHECK(goal.x == 40);
    OA_CHECK(goal.y == 41);
    OA_CHECK(goal.z == 42);
    OA_CHECK(goal.held == &rig.unit);
    OA_CHECK(goal.link.unit == nullptr);
    OA_CHECK(goal.spare == 7);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.rebinds == 0);

    log = Log{};
    hooks = hooks_of(log);
    goal = AirborneGoal{};
    (void)path_init_vtol_goal_bound(goal, &rig.navigator, &bound, point, hooks);
    OA_CHECK(goal.flags == 0xa3);
    OA_CHECK(goal.range == -1);
    OA_CHECK(goal.x == 40);
    OA_CHECK(goal.link.unit == &bound);
    OA_CHECK(log.calls[0] == "link_make");
    OA_CHECK(log.calls[1] == "link_rebind");

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x100;
    path_write_vtol_goal(goal, &log, hooks);
    OA_CHECK(log.bits.size() == 1);
    OA_CHECK(log.bits[0].first == 0x100);
    OA_CHECK(log.bits[0].second == 8);

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0x105;
    goal.range = -2;
    goal.link.unit = &bound;
    path_write_vtol_goal(goal, &log, hooks);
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
    path_write_vtol_goal(goal, &log, hooks);
    OA_CHECK(log.bits[2].first == 0);
    bound.flags = 0x01000000 | 0x1000;
    log = Log{};
    hooks = hooks_of(log);
    path_write_vtol_goal(goal, &log, hooks);
    OA_CHECK(log.bits[2].first == 0x00ab);

    log = Log{};
    hooks = hooks_of(log);
    goal.flags = 0xa3;
    goal.along = 3;
    goal.across = 4;
    goal.spare = 5;
    goal.x = 6;
    goal.y = 7;
    goal.z = 8;
    path_write_vtol_goal(goal, &log, hooks);
    OA_CHECK(log.bits.size() == 6);
    OA_CHECK(log.bits[3].first == 6);
    OA_CHECK(log.bits[3].second == 32);
    OA_CHECK(log.bits[5].first == 8);

    std::array<KingdomsUnit, 3> pool{};
    pool[1].flags = 0x01000000;
    pool[1].slot_index = 1;
    pool[2].flags = 0x01000000 | 0x1000;
    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 7, 0};
    AirborneGoal read{};
    KingdomsUnit held{};
    (void)path_read_vtol_goal(read, &held, &log, pool, hooks);
    OA_CHECK(read.held == &held);
    OA_CHECK(read.navigator == nullptr);
    OA_CHECK(read.range == 7);
    OA_CHECK(read.link.unit == nullptr);
    OA_CHECK(log.rebinds == 1);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 1};
    (void)path_read_vtol_goal(read, &held, &log, pool, hooks);
    OA_CHECK(read.link.unit == &pool[1]);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 8, 2};
    (void)path_read_vtol_goal(read, &held, &log, pool, hooks);
    OA_CHECK(read.link.unit == nullptr);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x20, 60, 61, 62};
    read.x = 1;
    read.along = 9;
    (void)path_read_vtol_goal(read, &held, &log, pool, hooks);
    OA_CHECK(read.x == 60);
    OA_CHECK(read.y == 61);
    OA_CHECK(read.z == 62);
    OA_CHECK(read.along == 0);
    OA_CHECK(read.across == 0);
    OA_CHECK(read.spare == 0);
    OA_CHECK(log.rebinds == 0);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x00};
    read.x = 77;
    (void)path_read_vtol_goal(read, &held, &log, pool, hooks);
    OA_CHECK(read.x == 77);

    log = Log{};
    hooks = hooks_of(log);
    log.fields = {0x01, 4, 9};
    read.held = &held;
    (void)path_read_vtol_goal_loose(read, &log, hooks);
    OA_CHECK(read.range == 4);
    OA_CHECK(read.link.unit == nullptr);
    OA_CHECK(log.rebinds == 0);
    OA_CHECK(log.bits.size() == 3);
    OA_CHECK(read.held == &held);

    AirborneGoalRecord stored{};
    stored.held_slot = 0x0011;
    stored.link_bytes[0] = 0x22;
    stored.link_bytes[1] = 0x33;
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
    log = Log{};
    hooks = hooks_of(log);
    log.bytes.resize(sizeof stored);
    std::memcpy(log.bytes.data(), &stored, sizeof stored);
    KingdomsUnit resolved_held{};
    KingdomsUnit resolved_bound{};
    log.resolved = {&resolved_held, &resolved_bound};
    AirborneGoal loaded{};
    (void)path_load_vtol_goal(loaded, &rig.navigator, &log, &log, hooks);
    OA_CHECK(log.words.size() == 2);
    OA_CHECK(log.words[0] == 0x33220011u);
    OA_CHECK(log.words[1] == 0x00cd00abu);
    OA_CHECK(loaded.held == &resolved_held);
    OA_CHECK(loaded.link.unit == &resolved_bound);
    OA_CHECK(loaded.flags == 0x00cd);
    OA_CHECK(loaded.along == 1);
    OA_CHECK(loaded.across == 2);
    OA_CHECK(loaded.spare == 3);
    OA_CHECK(loaded.range == 4);
    OA_CHECK(loaded.x == 5);
    OA_CHECK(loaded.z == 7);
    OA_CHECK(loaded.tail == 8);
    OA_CHECK(log.makes == 2);
    OA_CHECK(log.unlinks == 1);

    log = Log{};
    hooks = hooks_of(log);
    log.short_read = true;
    loaded.flags = 70;
    (void)path_load_vtol_goal(loaded, &rig.navigator, &log, &log, hooks);
    OA_CHECK(loaded.flags == 70);
    OA_CHECK(log.unlinks == 1);

    goal.held = &rig.unit;
    goal.link.unit = &bound;
    goal.flags = 0x00cd;
    goal.along = 1;
    goal.across = 2;
    goal.spare = 3;
    goal.range = 4;
    goal.x = 5;
    goal.y = 6;
    goal.z = 7;
    goal.tail = 8;
    bound.flags = 0x01000000;
    log = Log{};
    hooks = hooks_of(log);
    OA_CHECK(path_save_vtol_goal(goal, nullptr, &log, &log, hooks) == 1);
    OA_CHECK(log.bytes.size() == 0x36);
    OA_CHECK(log.makes == 1);
    OA_CHECK(log.unlinks == 1);
    for (int index = 0; index < 8; ++index) {
        OA_CHECK(log.bytes[static_cast<std::size_t>(index)] == 0);
    }
    for (int index = 0x0a; index < 0x1a; ++index) {
        OA_CHECK(log.bytes[static_cast<std::size_t>(index)] == 0);
    }
    AirborneGoalRecord written{};
    std::memcpy(&written, log.bytes.data(), sizeof written);
    OA_CHECK(written.held_slot == 0x0011);
    OA_CHECK(written.bound_slot == 0x00ab);
    OA_CHECK(written.flags == 0x00cd);
    OA_CHECK(written.tail == 8);
}

#ifndef _WIN32
Log* end_log = nullptr;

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

void call_unset_bind() {
    Rig rig;
    CircleGoal goal{};
    GoalHooks hooks{};
    (void)path_load_circle_goal(goal, &rig.navigator, end_log, end_log, hooks);
}

void call_unset_make() {
    Rig rig;
    AirborneGoal goal{};
    NavPoint point{};
    GoalHooks hooks{};
    (void)path_init_vtol_goal_at_point(goal, &rig.navigator, point, hooks);
}

void call_full_circle() {
    CircleGoal goal{};
    GoalCellList cells{};
    path_push_circle_cell(goal, cells);
}

void call_full_ring() {
    Rig rig;
    RingGoal goal{};
    goal.navigator = &rig.navigator;
    goal.outer = 64;
    std::array<GoalCell, 15> storage{};
    GoalCellList cells{storage, 0};
    path_push_ring_samples(goal, cells);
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
    Log log;
    end_log = &log;
    expect_program_end("not implemented: stream_bind\n", call_unset_bind);
    expect_program_end("not implemented: link_make\n", call_unset_make);
    expect_program_end("list full: circle_cells\n", call_full_circle);
    expect_program_end("list full: ring_samples\n", call_full_ring);
    expect_program_end("list full: rect_edges\n", call_full_rect);
}
#endif

} // namespace

int main() {
    check_circle();
    check_ring();
    check_rect();
    check_airborne();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

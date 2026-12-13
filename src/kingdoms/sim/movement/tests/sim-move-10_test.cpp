// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Waypoint paths, the short remote path, and the flying navigator.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorHooks;
using oa::kingdoms::sim::movement::PathHooks;
using oa::kingdoms::sim::movement::PathMotion;
using oa::kingdoms::sim::movement::PathWaypoint;
using oa::kingdoms::sim::movement::RemotePath;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::VtolNavigator;
using oa::kingdoms::sim::movement::path_clear_dword;
using oa::kingdoms::sim::movement::path_copy_remote_dword;
using oa::kingdoms::sim::movement::path_copy_vtol_pose;
using oa::kingdoms::sim::movement::path_drop_remote_prefix;
using oa::kingdoms::sim::movement::path_drop_waypoint_prefix;
using oa::kingdoms::sim::movement::path_expand_remote_points;
using oa::kingdoms::sim::movement::path_expand_waypoints;
using oa::kingdoms::sim::movement::path_init_path_navigator;
using oa::kingdoms::sim::movement::path_init_remote_path;
using oa::kingdoms::sim::movement::path_init_vtol_navigator;
using oa::kingdoms::sim::movement::path_note_path_active;
using oa::kingdoms::sim::movement::path_poll_path_goal;
using oa::kingdoms::sim::movement::path_store_waypoints;
using oa::kingdoms::sim::movement::path_toggle_nav_bit;

struct Probe {
    std::vector<std::string> calls;
    int32_t accept_return = 0;
    int32_t finished_return = 1;
    std::vector<uint32_t> masks;
    oa_ref32 seen_goal = 0;
    const KingdomsUnit* seen_unit = nullptr;
    int32_t active_arg = -1;
};

struct World {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    std::unique_ptr<KingdomsUnitDef> def = std::make_unique<KingdomsUnitDef>();
    std::unique_ptr<KingdomsPlayer> seat = std::make_unique<KingdomsPlayer>();
    std::array<int32_t, 10> counts{};
    PathMotion motion{};
    uint32_t state = 1;
    Probe probe{};

    World() { def->speed_byte = 2; }

    [[nodiscard]] UnitWindow window() { return UnitWindow{units.data(), &units[1]}; }

    [[nodiscard]] KingdomsUnit& live() { return units[1]; }

    [[nodiscard]] std::span<int32_t, 10> count_span() { return counts; }
};

void set_point(Navigator& nav, int32_t index, int16_t x, int16_t z) {
    if (index == 0) {
        nav.anchor_x = x;
        nav.anchor_z = z;
        return;
    }
    if (index == 1) {
        nav.goal_cell_x = x;
        nav.goal_cell_z = z;
        return;
    }
    PathWaypoint point{x, z};
    std::memcpy(nav.points + static_cast<std::size_t>(index - 2) * 4, &point, sizeof point);
}

[[nodiscard]] PathWaypoint get_point(const Navigator& nav, int32_t index) {
    if (index == 0) {
        return PathWaypoint{nav.anchor_x, nav.anchor_z};
    }
    if (index == 1) {
        return PathWaypoint{nav.goal_cell_x, nav.goal_cell_z};
    }
    PathWaypoint point{};
    std::memcpy(&point, nav.points + static_cast<std::size_t>(index - 2) * 4, sizeof point);
    return point;
}

int32_t on_accepts(void* context, oa_ref32 goal, const KingdomsUnit* unit) {
    auto* probe = static_cast<Probe*>(context);
    probe->calls.emplace_back("accepts");
    probe->seen_goal = goal;
    probe->seen_unit = unit;
    return probe->accept_return;
}

int32_t on_finished(void* context, oa_ref32 goal) {
    auto* probe = static_cast<Probe*>(context);
    probe->calls.emplace_back("finished");
    probe->seen_goal = goal;
    return probe->finished_return;
}

void on_mark(void* context, oa_ref32 goal, uint32_t bits) {
    auto* probe = static_cast<Probe*>(context);
    probe->calls.emplace_back("mark");
    probe->masks.push_back(bits);
    probe->seen_goal = goal;
}

void on_release(void* context, oa_ref32 search, Navigator* navigator) {
    auto* probe = static_cast<Probe*>(context);
    (void)search;
    (void)navigator;
    probe->calls.emplace_back("release");
}

void on_active(void* context, Navigator* navigator, int32_t active) {
    auto* probe = static_cast<Probe*>(context);
    (void)navigator;
    probe->calls.emplace_back("active");
    probe->active_arg = active;
}

[[nodiscard]] PathHooks goal_hooks(Probe& probe) {
    PathHooks hooks;
    hooks.context = &probe;
    hooks.goal_accepts = on_accepts;
    hooks.goal_finished = on_finished;
    return hooks;
}

[[nodiscard]] NavigatorHooks nav_hooks(Probe& probe) {
    NavigatorHooks hooks;
    hooks.context = &probe;
    hooks.mark_goal = on_mark;
    hooks.release_search = on_release;
    hooks.set_navigator_active = on_active;
    return hooks;
}

void check_layout() {
    OA_CHECK(sizeof(PathWaypoint) == 4);
    OA_CHECK(offsetof(PathWaypoint, x) == 0);
    OA_CHECK(offsetof(PathWaypoint, z) == 2);
    OA_CHECK(sizeof(PathMotion) == 0x38);
    OA_CHECK(offsetof(PathMotion, path_hold) == 0x30);
    OA_CHECK(offsetof(PathMotion, move_flags) == 0x36);
    OA_CHECK(sizeof(RemotePath) == 0x24);
    OA_CHECK(offsetof(RemotePath, points) == 0xc);
    OA_CHECK(offsetof(RemotePath, count) == 0x18);
    OA_CHECK(offsetof(RemotePath, spare) == 0x1c);
    OA_CHECK(offsetof(RemotePath, copied) == 0x20);
    RemotePath remote{};
    OA_CHECK(std::size(remote.points) == 3);
    OA_CHECK(sizeof(VtolNavigator) == 0x26);
    OA_CHECK(offsetof(VtolNavigator, pos_x) == 0xc);
    OA_CHECK(offsetof(VtolNavigator, next_x) == 0x18);
    OA_CHECK(offsetof(VtolNavigator, heading) == 0x24);
}

void check_init() {
    World world;
    Navigator nav{};
    nav.kind = 4;
    nav.goal = 9;
    nav.unit = 9;
    nav.flags = 0xff;
    nav.point_count = 3;
    nav.stamp = 5;
    Navigator& built = path_init_path_navigator(nav, &world.live(), world.window());
    OA_CHECK(&built == &nav);
    OA_CHECK(nav.kind == 0);
    OA_CHECK(nav.goal == 0);
    OA_CHECK(nav.unit == 1);
    OA_CHECK(nav.flags == 0xe8);
    OA_CHECK(nav.point_count == 0);
    OA_CHECK(nav.stamp == 0);

    nav.flags = 0x00;
    nav.kind = 4;
    path_init_path_navigator(nav, nullptr, world.window());
    OA_CHECK(nav.flags == 0x08);
    OA_CHECK(nav.unit == 0);
    OA_CHECK(nav.kind == 0);

    nav.flags = 0x17;
    path_init_path_navigator(nav, nullptr, world.window());
    OA_CHECK(nav.flags == 0x08);

    nav.flags = 0x20;
    path_init_path_navigator(nav, nullptr, world.window());
    OA_CHECK(nav.flags == 0x28);
}

void check_store() {
    World world;
    Navigator nav{};
    nav.unit = 1;
    nav.flags = 0x22;
    world.counts[0] = 5;
    world.motion.path_hold = 99;
    std::array<PathWaypoint, 65> points{};
    for (int32_t index = 0; index < 65; ++index) {
        points[static_cast<std::size_t>(index)] = {
            static_cast<int16_t>(index + 1), static_cast<int16_t>(1000 + index)
        };
    }
    auto goals = goal_hooks(world.probe);
    auto marks = nav_hooks(world.probe);
    path_store_waypoints(
        nav,
        points.data(),
        65,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(nav.point_count == 64);
    OA_CHECK(get_point(nav, 0).x == 1);
    OA_CHECK(get_point(nav, 0).z == 1000);
    OA_CHECK(get_point(nav, 63).x == 64);
    OA_CHECK(get_point(nav, 63).z == 1063);
    OA_CHECK(nav.flags == 0x29);
    OA_CHECK(world.counts[0] == 4);
    OA_CHECK(world.motion.path_hold == 0);
    OA_CHECK(world.probe.calls.empty());

    nav.flags = 0x20;
    path_store_waypoints(
        nav,
        points.data(),
        64,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(nav.point_count == 64);
    OA_CHECK(get_point(nav, 63).x == 64);

    nav.flags = 0x20;
    path_store_waypoints(
        nav,
        points.data(),
        63,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(nav.point_count == 63);
    OA_CHECK(get_point(nav, 62).x == 63);
    OA_CHECK(nav.flags == 0x29);

    world.motion.path_hold = 99;
    nav.unit = 0;
    path_store_waypoints(
        nav,
        points.data(),
        1,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(world.motion.path_hold == 99);
    nav.unit = 1;
    path_store_waypoints(
        nav,
        points.data(),
        1,
        nullptr,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(world.motion.path_hold == 99);

    nav.flags = 0x21;
    nav.goal = 0;
    world.probe.calls.clear();
    path_store_waypoints(
        nav,
        points.data(),
        0,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(nav.point_count == 1);
    OA_CHECK(nav.flags == 0x28);
    OA_CHECK(world.probe.calls.empty());

    nav.flags = 0x21;
    nav.goal = 1;
    nav.unit = 1;
    world.probe.accept_return = 0;
    world.probe.calls.clear();
    world.probe.masks.clear();
    path_store_waypoints(
        nav,
        nullptr,
        0,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(world.probe.calls.size() == 2);
    OA_CHECK(world.probe.calls[0] == "accepts");
    OA_CHECK(world.probe.calls[1] == "mark");
    OA_CHECK(world.probe.masks.size() == 1);
    OA_CHECK(world.probe.masks[0] == 0x200);
    OA_CHECK(world.probe.seen_goal == 1);
    OA_CHECK(world.probe.seen_unit == &world.live());

    world.probe.accept_return = 7;
    world.probe.calls.clear();
    world.probe.masks.clear();
    path_store_waypoints(
        nav,
        nullptr,
        0,
        &world.motion,
        *world.seat,
        world.count_span(),
        world.window(),
        goals,
        marks
    );
    OA_CHECK(world.probe.calls.size() == 1);
    OA_CHECK(world.probe.calls[0] == "accepts");
    OA_CHECK(world.probe.masks.empty());
    OA_CHECK(world.probe.seen_unit == &world.live());
}

void check_note() {
    World world;
    Navigator nav{};
    nav.unit = 1;
    world.seat->index = 3;
    path_note_path_active(nav, 1, *world.seat, world.count_span(), world.window());
    OA_CHECK(world.counts[3] == 1);
    OA_CHECK(nav.flags == 0x02);
    path_note_path_active(nav, 2, *world.seat, world.count_span(), world.window());
    OA_CHECK(world.counts[3] == 1);
    path_note_path_active(nav, 0, *world.seat, world.count_span(), world.window());
    OA_CHECK(world.counts[3] == 0);
    OA_CHECK(nav.flags == 0);

    nav.flags = 0;
    world.live().flag_tail = 0x8000011f;
    world.seat->index = 9;
    path_note_path_active(nav, 1, *world.seat, world.count_span(), world.window());
    OA_CHECK(world.counts[9] == 1);
    OA_CHECK(world.live().flag_tail == 0x80000110);
    OA_CHECK(nav.flags == 0x02);

    nav.flags = 0x02;
    world.seat->index = 10;
    world.counts[0] = 4;
    const uint32_t kept = world.live().flag_tail;
    path_note_path_active(nav, 1, *world.seat, world.count_span(), world.window());
    OA_CHECK(world.counts[0] == 4);
    OA_CHECK(world.live().flag_tail == kept);
    OA_CHECK(nav.flags == 0x02);

    nav.flags = 0;
    world.seat->index = 10;
    path_note_path_active(nav, 0, *world.seat, world.count_span(), world.window());
    OA_CHECK(nav.flags == 0);
}

void check_toggle() {
    Navigator nav{};
    path_toggle_nav_bit(nav, 1);
    OA_CHECK(nav.flags == 0x18);
    path_toggle_nav_bit(nav, 2);
    OA_CHECK(nav.flags == 0x18);

    nav.flags = 0x10;
    path_toggle_nav_bit(nav, 1);
    OA_CHECK(nav.flags == 0x10);

    nav.flags = 0x11;
    path_toggle_nav_bit(nav, 0);
    OA_CHECK(nav.flags == 0x09);

    nav.flags = 0x01;
    path_toggle_nav_bit(nav, 0);
    OA_CHECK(nav.flags == 0x01);

    nav.flags = 0;
    path_toggle_nav_bit(nav, -1);
    OA_CHECK(nav.flags == 0x18);
}

void check_drop() {
    Navigator nav{};
    nav.point_count = 4;
    nav.flags = 0x01;
    set_point(nav, 0, 1, 10);
    set_point(nav, 1, 2, 20);
    set_point(nav, 2, 3, 30);
    set_point(nav, 3, 4, 40);
    path_drop_waypoint_prefix(nav, 0);
    OA_CHECK(nav.point_count == 4);
    OA_CHECK(nav.flags == 0x01);
    OA_CHECK(get_point(nav, 0).x == 1);

    path_drop_waypoint_prefix(nav, 1);
    OA_CHECK(nav.point_count == 3);
    OA_CHECK(get_point(nav, 0).x == 2);
    OA_CHECK(get_point(nav, 1).x == 3);
    OA_CHECK(get_point(nav, 2).x == 4);
    OA_CHECK(get_point(nav, 3).x == 4);
    OA_CHECK(nav.flags == 0x09);

    nav.flags = 0x01;
    path_drop_waypoint_prefix(nav, 1);
    OA_CHECK(nav.point_count == 2);
    OA_CHECK(nav.flags == 0x09);
    OA_CHECK(get_point(nav, 0).x == 3);

    nav.flags = 0x21;
    path_drop_waypoint_prefix(nav, 1);
    OA_CHECK(nav.point_count == 1);
    OA_CHECK(nav.flags == 0x28);
    OA_CHECK(get_point(nav, 0).x == 4);

    nav.point_count = 4;
    nav.flags = 0x01;
    set_point(nav, 0, 1, 10);
    set_point(nav, 1, 2, 20);
    set_point(nav, 2, 3, 30);
    set_point(nav, 3, 4, 40);
    path_drop_waypoint_prefix(nav, 4);
    OA_CHECK(nav.point_count == 0);
    OA_CHECK(nav.flags == 0x08);
}

void check_expand() {
    Navigator nav{};
    nav.point_count = 2;
    set_point(nav, 0, 2, -2);
    set_point(nav, 1, 5, 6);
    std::array<int32_t, 12> out{};
    out.fill(0x11111111);
    path_expand_waypoints(nav, out.data(), 0);
    OA_CHECK(out[0] == 0x11111111);
    path_expand_waypoints(nav, out.data(), -3);
    OA_CHECK(out[0] == 0x11111111);
    path_expand_waypoints(nav, out.data(), 1);
    OA_CHECK(out[0] == 0x00020000);
    OA_CHECK(out[1] == 0);
    OA_CHECK(out[2] == static_cast<int32_t>(0xfffe0000));
    OA_CHECK(out[3] == 0x11111111);

    path_expand_waypoints(nav, out.data(), 4);
    OA_CHECK(out[0] == 0x00020000);
    OA_CHECK(out[1] == 0);
    OA_CHECK(out[2] == static_cast<int32_t>(0xfffe0000));
    OA_CHECK(out[3] == 0x00050000);
    OA_CHECK(out[4] == 0);
    OA_CHECK(out[5] == 0x00060000);
    OA_CHECK(out[6] == 0x00050000);
    OA_CHECK(out[9] == 0x00050000);
    OA_CHECK(out[11] == 0x00060000);

    nav.point_count = 0;
    nav.unit = 0x00040003;
    out.fill(0x11111111);
    path_expand_waypoints(nav, out.data(), 2);
    OA_CHECK(out[0] == 0x00030000);
    OA_CHECK(out[1] == 0);
    OA_CHECK(out[2] == 0x00040000);
    OA_CHECK(out[3] == 0x00030000);
    OA_CHECK(out[5] == 0x00040000);
}

void check_remote_and_vtol() {
    World world;
    RemotePath remote{};
    remote.kind = 4;
    remote.goal = 9;
    remote.count = 9;
    remote.spare = 9;
    remote.copied = 9;
    remote.points[0].x = 8;
    path_init_remote_path(remote, &world.live(), world.window());
    OA_CHECK(remote.kind == 0);
    OA_CHECK(remote.goal == 0);
    OA_CHECK(remote.unit == 1);
    OA_CHECK(remote.count == 0);
    OA_CHECK(remote.spare == 0);
    OA_CHECK(remote.copied == 0);
    OA_CHECK(remote.points[0].x == 8);

    remote.count = 3;
    remote.points[0] = {1, 2};
    remote.points[1] = {3, 4};
    remote.points[2] = {5, 6};
    std::array<int32_t, 12> out{};
    path_expand_remote_points(remote, out.data(), 4);
    OA_CHECK(out[0] == 0x00010000);
    OA_CHECK(out[2] == 0x00020000);
    OA_CHECK(out[6] == 0x00050000);
    OA_CHECK(out[9] == 0x00050000);

    remote.unit = 0x00040003;
    remote.count = 0;
    out.fill(0x11111111);
    path_expand_remote_points(remote, out.data(), 2);
    OA_CHECK(out[0] == 0x00030000);
    OA_CHECK(out[2] == 0x00040000);
    OA_CHECK(out[3] == 0x00030000);
    OA_CHECK(out[5] == 0x00040000);

    remote.count = 3;
    remote.points[0] = {1, 2};
    remote.points[1] = {3, 4};
    remote.points[2] = {5, 6};
    path_drop_remote_prefix(remote, 0);
    OA_CHECK(remote.count == 3);
    path_drop_remote_prefix(remote, 1);
    OA_CHECK(remote.count == 2);
    OA_CHECK(remote.points[0].x == 3);
    OA_CHECK(remote.points[1].x == 5);
    OA_CHECK(remote.points[2].x == 5);

    remote.copied = 44;
    int32_t copied = 1;
    path_copy_remote_dword(remote, copied);
    OA_CHECK(copied == 44);
    int32_t slot = 7;
    path_clear_dword(slot);
    OA_CHECK(slot == 0);

    VtolNavigator flying{};
    flying.kind = 4;
    flying.pos_x = 5;
    flying.next_x = 6;
    flying.heading = 9;
    path_init_vtol_navigator(flying, nullptr, world.window());
    OA_CHECK(flying.kind == 0);
    OA_CHECK(flying.unit == 0);
    OA_CHECK(flying.pos_x == 5);
    OA_CHECK(flying.next_x == 6);
    OA_CHECK(flying.heading == 9);

    world.live().pos_x = 11;
    world.live().pos_y = 22;
    world.live().pos_z = 33;
    world.live().heading = 0xabcd;
    flying.kind = 4;
    flying.pos_x = 5;
    flying.next_x = 6;
    flying.next_y = 7;
    flying.next_z = 8;
    path_init_vtol_navigator(flying, &world.live(), world.window());
    OA_CHECK(flying.kind == 0);
    OA_CHECK(flying.unit == 1);
    OA_CHECK(flying.pos_x == 11);
    OA_CHECK(flying.pos_y == 22);
    OA_CHECK(flying.pos_z == 33);
    OA_CHECK(flying.next_x == 0);
    OA_CHECK(flying.next_y == 0);
    OA_CHECK(flying.next_z == 0);
    OA_CHECK(flying.heading == 0xabcd);

    int32_t position[3] = {};
    int32_t next[3] = {1, 1, 1};
    uint16_t heading = 0;
    flying.next_x = 70;
    flying.next_y = 80;
    flying.next_z = 90;
    path_copy_vtol_pose(flying, position, next, heading);
    OA_CHECK(position[0] == 11);
    OA_CHECK(position[1] == 22);
    OA_CHECK(position[2] == 33);
    OA_CHECK(next[0] == 70);
    OA_CHECK(next[1] == 80);
    OA_CHECK(next[2] == 90);
    OA_CHECK(heading == 0xabcd);
}

void poll(World& world, Navigator& nav, uint32_t tick) {
    world.game->sim_tick = tick;
    auto goals = goal_hooks(world.probe);
    auto marks = nav_hooks(world.probe);
    path_poll_path_goal(
        nav,
        *world.game,
        world.state,
        world.count_span(),
        world.motion,
        *world.def,
        *world.seat,
        world.window(),
        goals,
        marks
    );
}

void ready_path(World& world, Navigator& nav) {
    nav.goal = 1;
    nav.unit = 1;
    nav.point_count = 2;
    nav.stamp = 1000;
    set_point(nav, 0, 0, 0);
    set_point(nav, 1, 7, 3);
    world.live().pos_x = 0;
    world.live().pos_z = 0;
    world.def->speed_byte = 2;
    world.def->trait_flags = 0;
    world.def->min_water_depth = 0;
    world.motion.move_flags = 0;
    world.live().flag_tail = 0;
    world.state = 1;
    world.counts[0] = 0;
    nav.flags = 0;
    world.probe = Probe{};
    world.probe.accept_return = 0;
}

void check_arrival() {
    World world;
    Navigator nav{};
    ready_path(world, nav);
    nav.goal = 0;
    world.live().pos_x = 10 << 16;
    world.live().pos_z = 7 << 16;
    const uint32_t state = 0x11111111;
    world.state = state;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 1);
    OA_CHECK(get_point(nav, 0).x == 7);
    OA_CHECK(nav.flags == 0x08);
    OA_CHECK(world.state == state);
    OA_CHECK(world.counts[0] == 0);

    ready_path(world, nav);
    nav.goal = 0;
    world.live().pos_x = 10 << 16;
    world.live().pos_z = 8 << 16;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 2);
    OA_CHECK(nav.flags == 0);

    ready_path(world, nav);
    nav.goal = 0;
    set_point(nav, 1, 0, 3);
    world.live().pos_x = static_cast<int32_t>(0xffff0000u);
    world.live().pos_z = 3 << 16;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 1);

    ready_path(world, nav);
    nav.goal = 0;
    set_point(nav, 1, -32768, 0);
    world.live().pos_x = 32767 << 16;
    world.live().pos_z = 0;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 1);

    ready_path(world, nav);
    world.live().pos_x = 10 << 16;
    world.live().pos_z = 7 << 16;
    world.state = 0x22222222;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 1);
    OA_CHECK(nav.flags == 0x0a);
    OA_CHECK(world.counts[0] == 1);
    OA_CHECK(world.state == 0x22222222);
    OA_CHECK(world.probe.calls.size() == 1);
    OA_CHECK(world.probe.calls[0] == "accepts");

    ready_path(world, nav);
    world.probe.accept_return = 3;
    world.probe.finished_return = 0;
    world.live().pos_x = 10 << 16;
    world.live().pos_z = 7 << 16;
    poll(world, nav, 0);
    OA_CHECK(nav.point_count == 1);
    OA_CHECK(nav.goal == 0);
    OA_CHECK(nav.stamp == 0);
    OA_CHECK(world.counts[0] == 0);
    OA_CHECK(nav.flags == 0x08);
    OA_CHECK(world.probe.calls.size() == 6);
    OA_CHECK(world.probe.calls[0] == "accepts");
    OA_CHECK(world.probe.calls[1] == "mark");
    OA_CHECK(world.probe.calls[2] == "finished");
    OA_CHECK(world.probe.calls[3] == "release");
    OA_CHECK(world.probe.calls[4] == "mark");
    OA_CHECK(world.probe.calls[5] == "active");
    OA_CHECK(world.probe.masks.size() == 2);
    OA_CHECK(world.probe.masks[0] == 0x100);
    OA_CHECK(world.probe.masks[1] == 0x400);
    OA_CHECK(world.probe.active_arg == 0);
    OA_CHECK(world.probe.seen_unit == &world.live());
}

void expect_wait(World& world, Navigator& nav, uint32_t deadline) {
    const uint32_t before = world.state;
    poll(world, nav, deadline - 1);
    OA_CHECK(nav.flags == 0);
    OA_CHECK(world.counts[0] == 0);
    OA_CHECK(world.state == 282475249);
    world.state = before;
    nav.flags = 0;
    poll(world, nav, deadline);
    OA_CHECK(nav.flags == 0x02);
    OA_CHECK(world.counts[0] == 1);
    OA_CHECK(world.state == 282475249);
}

void check_waits() {
    World world;
    Navigator nav{};

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.def->trait_flags = 0x80000;
    world.def->min_water_depth = 1;
    world.motion.move_flags = 0x20;
    expect_wait(world, nav, 1052);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.def->trait_flags = 0x80000;
    world.def->min_water_depth = 0;
    world.motion.move_flags = 0;
    expect_wait(world, nav, 1072);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.move_flags = 1;
    expect_wait(world, nav, 1072);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.move_flags = 0x20;
    expect_wait(world, nav, 1036);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.move_flags = 0x100;
    expect_wait(world, nav, 1036);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.def->trait_flags = 0x80000;
    world.def->min_water_depth = 1;
    world.motion.move_flags = 0x20;
    expect_wait(world, nav, 1076);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.motion.move_flags = 0;
    expect_wait(world, nav, 1136);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.motion.move_flags = 0x100;
    expect_wait(world, nav, 1076);

    ready_path(world, nav);
    world.motion.move_flags = 4;
    world.live().flag_tail = 0x8000011f;
    world.state = 0x33333333;
    poll(world, nav, 50);
    OA_CHECK(nav.flags == 0x02);
    OA_CHECK(world.state == 0x33333333);
    OA_CHECK(world.live().flag_tail == 0x80000110);

    ready_path(world, nav);
    world.motion.move_flags = 1;
    world.live().flag_tail = 0;
    nav.stamp = 5000;
    world.state = 2007237709;
    poll(world, nav, 5119);
    OA_CHECK(nav.flags == 0);
    OA_CHECK(world.state == 2007237709);

    ready_path(world, nav);
    world.live().flag_tail = 4;
    nav.stamp = 5000;
    world.state = 1;
    poll(world, nav, 5120);
    OA_CHECK(nav.flags == 0);
    OA_CHECK(world.state == 1);

    ready_path(world, nav);
    world.live().flag_tail = 8;
    nav.stamp = 5000;
    world.state = 1;
    poll(world, nav, 5120);
    OA_CHECK(world.state == 1);

    ready_path(world, nav);
    world.live().flag_tail = 0x0c;
    nav.stamp = 5000;
    world.state = 1;
    poll(world, nav, 5120);
    OA_CHECK(world.state == 1);
    OA_CHECK(nav.flags == 0);

    ready_path(world, nav);
    world.live().flag_tail = 0;
    nav.stamp = 5000;
    world.state = 2007237709;
    poll(world, nav, 5119);
    OA_CHECK(world.state == 2007237709);
    OA_CHECK(nav.flags == 0);
    poll(world, nav, 5120);
    OA_CHECK(world.state == 823564440);
    OA_CHECK(nav.flags == 0x02);

    ready_path(world, nav);
    world.live().flag_tail = 0;
    nav.stamp = 5000;
    world.state = 1;
    poll(world, nav, 5120);
    OA_CHECK(world.state == 16807);
    OA_CHECK(nav.flags == 0);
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

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    expect_program_end(expected, call);
}

void call_missing_unit() {
    std::array<KingdomsUnit, 2> units{};
    Navigator nav{};
    path_init_path_navigator(nav, &units[0], UnitWindow{units.data(), &units[1]});
}

void call_unset_accepts() {
    auto game = std::make_unique<KingdomsGame>();
    auto def = std::make_unique<KingdomsUnitDef>();
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    PathMotion motion{};
    Navigator nav{};
    nav.goal = 1;
    uint32_t state = 1;
    PathHooks hooks{};
    NavigatorHooks marks{};
    path_poll_path_goal(
        nav,
        *game,
        state,
        counts,
        motion,
        *def,
        *seat,
        UnitWindow{units.data(), &units[1]},
        hooks,
        marks
    );
}

void call_unset_child() {
    auto game = std::make_unique<KingdomsGame>();
    auto def = std::make_unique<KingdomsUnitDef>();
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    PathMotion motion{};
    Navigator nav{};
    nav.goal = 1;
    uint32_t state = 1;
    Probe probe;
    probe.accept_return = 1;
    PathHooks hooks = goal_hooks(probe);
    NavigatorHooks marks = nav_hooks(probe);
    marks.mark_goal = nullptr;
    path_poll_path_goal(
        nav,
        *game,
        state,
        counts,
        motion,
        *def,
        *seat,
        UnitWindow{units.data(), &units[1]},
        hooks,
        marks
    );
}

void call_unset_finished() {
    auto game = std::make_unique<KingdomsGame>();
    auto def = std::make_unique<KingdomsUnitDef>();
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    PathMotion motion{};
    Navigator nav{};
    nav.goal = 1;
    uint32_t state = 1;
    Probe probe;
    probe.accept_return = 1;
    PathHooks hooks = goal_hooks(probe);
    hooks.goal_finished = nullptr;
    NavigatorHooks marks = nav_hooks(probe);
    path_poll_path_goal(
        nav,
        *game,
        state,
        counts,
        motion,
        *def,
        *seat,
        UnitWindow{units.data(), &units[1]},
        hooks,
        marks
    );
}

void call_unset_release() {
    auto game = std::make_unique<KingdomsGame>();
    auto def = std::make_unique<KingdomsUnitDef>();
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    PathMotion motion{};
    Navigator nav{};
    nav.goal = 1;
    uint32_t state = 1;
    Probe probe;
    probe.accept_return = 1;
    probe.finished_return = 0;
    PathHooks hooks = goal_hooks(probe);
    NavigatorHooks marks = nav_hooks(probe);
    marks.release_search = nullptr;
    path_poll_path_goal(
        nav,
        *game,
        state,
        counts,
        motion,
        *def,
        *seat,
        UnitWindow{units.data(), &units[1]},
        hooks,
        marks
    );
}

void call_unset_store_accepts() {
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    Navigator nav{};
    nav.goal = 1;
    PathHooks hooks{};
    NavigatorHooks marks{};
    path_store_waypoints(
        nav, nullptr, 0, nullptr, *seat, counts, UnitWindow{units.data(), &units[1]}, hooks, marks
    );
}

void call_unset_store_child() {
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    Navigator nav{};
    nav.goal = 1;
    nav.unit = 1;
    Probe probe;
    probe.accept_return = 0;
    PathHooks hooks = goal_hooks(probe);
    NavigatorHooks marks = nav_hooks(probe);
    marks.mark_goal = nullptr;
    path_store_waypoints(
        nav, nullptr, 0, nullptr, *seat, counts, UnitWindow{units.data(), &units[1]}, hooks, marks
    );
}

void call_full_counts() {
    auto seat = std::make_unique<KingdomsPlayer>();
    seat->index = 10;
    std::array<int32_t, 10> counts{};
    std::array<KingdomsUnit, 2> units{};
    Navigator nav{};
    path_note_path_active(nav, 1, *seat, counts, UnitWindow{units.data(), &units[1]});
}

void check_ends() {
    expect_program_end("path_init_navigator: navigator unit\n", call_missing_unit);
    expect_named_end("goal_accepts", call_unset_accepts);
    expect_named_end("sim_or_child_flag", call_unset_child);
    expect_named_end("goal_finished", call_unset_finished);
    expect_named_end("release_search", call_unset_release);
    expect_named_end("goal_accepts", call_unset_store_accepts);
    expect_named_end("sim_or_child_flag", call_unset_store_child);
    expect_program_end("list full: active_path_counts\n", call_full_counts);
}
#endif

} // namespace

int main() {
    check_layout();
    check_init();
    check_store();
    check_note();
    check_toggle();
    check_drop();
    check_expand();
    check_remote_and_vtol();
    check_arrival();
    check_waits();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

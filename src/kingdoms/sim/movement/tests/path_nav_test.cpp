// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Waypoint paths, the short remote path, and the flying navigator.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include <cstdio>

namespace {

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorHooks;
using oa::kingdoms::sim::movement::PathHooks;
using oa::kingdoms::sim::movement::Motion;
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
    Motion motion{};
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
    OA_CHECK(sizeof(Motion) == 0x38);
    OA_CHECK(offsetof(Motion, due) == 0x30);
    OA_CHECK(offsetof(Motion, flags) == 0x36);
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
    OA_CHECK(nav.kind == 3u);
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
    OA_CHECK(nav.kind == 3u);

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
    world.motion.due = 99;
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
    OA_CHECK(world.motion.due == 0);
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

    world.motion.due = 99;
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
    OA_CHECK(world.motion.due == 99);
    nav.unit = 1;
    oa::test::expect_return([&] {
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
        OA_CHECK(world.motion.due == 99);
    });
    OA_CHECK(world.motion.due == 99);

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
    OA_CHECK(world.probe.masks.size() == 1 && world.probe.masks[0] == 0x200);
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

void check_drop_values() {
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

void check_drop() {
    oa::test::expect_return(check_drop_values);
}

void check_expand() {
    Navigator nav{};
    nav.point_count = 2;
    set_point(nav, 0, 2, -2);
    set_point(nav, 1, 5, 6);
    std::array<int32_t, 48> out{};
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
    OA_CHECK(out[12] == 0x11111111);

    // A request that is not above zero returns before the count is read.
    // Count zero and count below zero both leave the output as it was.
    oa::test::expect_return([] {
        Navigator empty{};
        set_point(empty, 0, 2, -2);
        empty.point_count = 0;
        std::array<int32_t, 12> held{};
        held.fill(0x11111111);
        path_expand_waypoints(empty, held.data(), 0);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(held[11] == 0x11111111);
        OA_CHECK(empty.point_count == 0);
        OA_CHECK(get_point(empty, 0).x == 2);

        empty.point_count = -1;
        path_expand_waypoints(empty, held.data(), 0);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(empty.point_count == -1);

        empty.point_count = 0;
        path_expand_waypoints(empty, held.data(), -3);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(get_point(empty, 0).x == 2);
    });
}

/// A match keeps these records packed, so one can stand at an odd address.
template <typename Path, typename Start>
void check_odd_address(World& world, Start start) {
    std::array<std::byte, sizeof(Path) + 1> storage{};
    auto& path = *new (storage.data() + 1) Path{};
    path.goal = 9;
    path.unit = 9;
    start(path, &world.live(), world.window());
    OA_CHECK(path.goal == 0);
    OA_CHECK(path.unit == 1);
}

void check_remote_and_vtol() {
    World world;
    check_odd_address<RemotePath>(world, path_init_remote_path);
    check_odd_address<VtolNavigator>(world, path_init_vtol_navigator);
    RemotePath remote{};
    remote.kind = 9;
    remote.goal = 9;
    remote.count = 9;
    remote.spare = 9;
    remote.copied = 9;
    remote.points[0].x = 8;
    path_init_remote_path(remote, &world.live(), world.window());
    OA_CHECK(remote.kind == 4u);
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
    std::array<int32_t, 48> out{};
    out.fill(0x11111111);
    path_expand_remote_points(remote, out.data(), 4);
    OA_CHECK(out[0] == 0x00010000);
    OA_CHECK(out[2] == 0x00020000);
    OA_CHECK(out[6] == 0x00050000);
    OA_CHECK(out[9] == 0x00050000);
    OA_CHECK(out[12] == 0x11111111);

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

    // A request that is not above zero returns before the count is read.
    oa::test::expect_return([] {
        RemotePath quiet{};
        quiet.points[0] = {1, 2};
        quiet.count = 0;
        std::array<int32_t, 12> held{};
        held.fill(0x11111111);
        path_expand_remote_points(quiet, held.data(), 0);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(held[11] == 0x11111111);
        OA_CHECK(quiet.count == 0);
        OA_CHECK(quiet.points[0].x == 1);

        quiet.count = -1;
        path_expand_remote_points(quiet, held.data(), 0);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(quiet.count == -1);

        quiet.count = 0;
        path_expand_remote_points(quiet, held.data(), -3);
        OA_CHECK(held[0] == 0x11111111);
        OA_CHECK(quiet.points[0].x == 1);
    });

    // A drop of the whole count writes zero and leaves the three pairs.
    oa::test::expect_return([] {
        RemotePath whole{};
        whole.points[0] = {1, 2};
        whole.points[1] = {3, 4};
        whole.points[2] = {5, 6};
        whole.count = 3;
        path_drop_remote_prefix(whole, 3);
        OA_CHECK(whole.count == 0);
        OA_CHECK(whole.points[0].x == 1);
        OA_CHECK(whole.points[0].z == 2);
        OA_CHECK(whole.points[1].x == 3);
        OA_CHECK(whole.points[1].z == 4);
        OA_CHECK(whole.points[2].x == 5);
        OA_CHECK(whole.points[2].z == 6);
    });

    remote.copied = 44;
    int32_t copied = 1;
    path_copy_remote_dword(remote, copied);
    OA_CHECK(copied == 44);
    int32_t slot = 7;
    path_clear_dword(slot);
    OA_CHECK(slot == 0);

    oa::test::expect_return([&] {
        VtolNavigator quiet{};
        quiet.kind = 4;
        quiet.pos_x = 5;
        quiet.next_x = 6;
        quiet.heading = 9;
        path_init_vtol_navigator(quiet, nullptr, world.window());
        OA_CHECK(quiet.kind == 5u);
        OA_CHECK(quiet.unit == 0);
        OA_CHECK(quiet.pos_x == 5);
        OA_CHECK(quiet.next_x == 6);
        OA_CHECK(quiet.heading == 9);
    });
    VtolNavigator flying{};
    flying.kind = 4;
    flying.pos_x = 5;
    flying.next_x = 6;
    flying.heading = 9;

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
    OA_CHECK(flying.kind == 5u);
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
    world.motion.flags = 0;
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
    world.motion.flags = 0x20;
    expect_wait(world, nav, 1052);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.def->trait_flags = 0x80000;
    world.def->min_water_depth = 0;
    world.motion.flags = 0;
    expect_wait(world, nav, 1072);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.flags = 1;
    expect_wait(world, nav, 1072);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.flags = 0x20;
    expect_wait(world, nav, 1036);

    ready_path(world, nav);
    world.live().flag_tail = 1;
    world.motion.flags = 0x100;
    expect_wait(world, nav, 1036);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.def->trait_flags = 0x80000;
    world.def->min_water_depth = 1;
    world.motion.flags = 0x20;
    expect_wait(world, nav, 1076);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.motion.flags = 0;
    expect_wait(world, nav, 1136);

    ready_path(world, nav);
    world.live().flag_tail = 2;
    world.motion.flags = 0x100;
    expect_wait(world, nav, 1076);

    ready_path(world, nav);
    world.motion.flags = 4;
    world.live().flag_tail = 0x8000011f;
    world.state = 0x33333333;
    poll(world, nav, 50);
    OA_CHECK(nav.flags == 0x02);
    OA_CHECK(world.state == 0x33333333);
    OA_CHECK(world.live().flag_tail == 0x80000110);

    ready_path(world, nav);
    world.motion.flags = 1;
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

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    oa::test::expect_abort(expected, call);
}

void call_missing_unit() {
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    Navigator nav{};
    nav.unit = 0;
    path_note_path_active(nav, 1, *seat, counts, UnitWindow{units.data(), &units[1]});
}

void call_no_first_unit() {
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<int32_t, 10> counts{};
    KingdomsUnit placed{};
    Navigator nav{};
    nav.unit = 1;
    path_note_path_active(nav, 1, *seat, counts, UnitWindow{nullptr, &placed});
}

void call_poll_missing_unit() {
    World world;
    Navigator nav{};
    nav.point_count = 2;
    poll(world, nav, 0);
}

void call_negative_store() {
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<int32_t, 10> counts{};
    std::array<KingdomsUnit, 2> units{};
    Navigator nav{};
    PathHooks hooks{};
    NavigatorHooks marks{};
    path_store_waypoints(
        nav, nullptr, -1, nullptr, *seat, counts, UnitWindow{units.data(), &units[1]}, hooks, marks
    );
}

void call_drop_past_end() {
    Navigator nav{};
    nav.point_count = 2;
    path_drop_waypoint_prefix(nav, 3);
}

void call_remote_drop_past_end() {
    RemotePath nav{};
    nav.count = 2;
    path_drop_remote_prefix(nav, 3);
}

void call_expand_empty() {
    Navigator nav{};
    nav.point_count = 0;
    int32_t out[6] = {};
    path_expand_waypoints(nav, out, 1);
}

void call_expand_negative() {
    Navigator nav{};
    nav.point_count = -1;
    int32_t out[6] = {};
    path_expand_waypoints(nav, out, 2);
}

void call_remote_expand_empty() {
    RemotePath nav{};
    nav.count = 0;
    int32_t out[6] = {};
    path_expand_remote_points(nav, out, 1);
}

void call_remote_expand_past() {
    RemotePath nav{};
    nav.count = 4;
    int32_t out[6] = {};
    path_expand_remote_points(nav, out, 1);
}

void call_remote_drop_past() {
    RemotePath nav{};
    nav.count = 4;
    path_drop_remote_prefix(nav, 0);
}

void call_unset_accepts() {
    auto game = std::make_unique<KingdomsGame>();
    auto def = std::make_unique<KingdomsUnitDef>();
    auto seat = std::make_unique<KingdomsPlayer>();
    std::array<KingdomsUnit, 2> units{};
    std::array<int32_t, 10> counts{};
    Motion motion{};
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
    Motion motion{};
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
    Motion motion{};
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
    Motion motion{};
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

void call_engage_seat() {
    auto seat = std::make_unique<KingdomsPlayer>();
    seat->index = 10;
    std::array<int32_t, 10> counts{};
    std::array<KingdomsUnit, 2> units{};
    Navigator nav{};
    nav.unit = 1;
    nav.flags = 0;
    path_note_path_active(nav, 1, *seat, counts, UnitWindow{units.data(), &units[1]});
}

void call_release_seat() {
    auto seat = std::make_unique<KingdomsPlayer>();
    seat->index = 10;
    std::array<int32_t, 10> counts{};
    std::array<KingdomsUnit, 2> units{};
    Navigator nav{};
    nav.unit = 1;
    nav.flags = 0x02;
    path_note_path_active(nav, 0, *seat, counts, UnitWindow{units.data(), &units[1]});
}

void check_ends() {
    expect_named_end("path_note_path_active: missing navigator unit", call_missing_unit);
    expect_named_end("path_note_path_active: missing navigator unit", call_no_first_unit);
    expect_named_end("path_poll_path_goal: missing navigator unit", call_poll_missing_unit);
    expect_named_end("goal_accepts", call_unset_accepts);
    expect_named_end("sim_or_child_flag", call_unset_child);
    expect_named_end("goal_finished", call_unset_finished);
    expect_named_end("release_search", call_unset_release);
    expect_named_end("goal_accepts", call_unset_store_accepts);
    expect_named_end("sim_or_child_flag", call_unset_store_child);
    expect_named_end("path_note_path_active: missing active_path_counts", call_engage_seat);
    expect_named_end("path_note_path_active: missing active_path_counts", call_release_seat);
    expect_named_end("path_store_waypoints", call_negative_store);
    expect_named_end("path_drop_waypoint_prefix", call_drop_past_end);
    expect_named_end("path_drop_remote_prefix", call_remote_drop_past_end);
    expect_named_end("path_expand_waypoints", call_expand_empty);
    expect_named_end("path_expand_waypoints", call_expand_negative);
    expect_named_end("path_expand_remote_points", call_remote_expand_empty);
    expect_named_end("path_expand_remote_points", call_remote_expand_past);
    expect_named_end("path_drop_remote_prefix", call_remote_drop_past);
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/movement/tests/cases/path_nav_test.txt"
};

enum PathInitPathNavigatorBuffer : int8_t {
    path_init_path_navigator_nav,
    path_init_path_navigator_units
};

struct PathInitPathNavigatorCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref unit{};
    uint8_t nav_flags{};
    oa::test::Ref result{};
    /// Index into path_init_path_navigator_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_init_path_navigator_cases =
    reference_file.cases<PathInitPathNavigatorCase, 2>("path_init_path_navigator");
inline const auto& path_init_path_navigator_changes =
    reference_file.changes<11>("path_init_path_navigator");

enum PathStoreWaypointsBuffer : int8_t {
    path_store_waypoints_nav,
    path_store_waypoints_points,
    path_store_waypoints_units,
    path_store_waypoints_motion,
    path_store_waypoints_goal,
    path_store_waypoints_klass,
    path_store_waypoints_seat
};

struct PathStoreWaypointsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref pairs{};
    int32_t count{};
    oa::test::Ref nav_goal{};
    oa::test::Ref nav_unit{};
    int16_t nav_ax{};
    int16_t nav_az{};
    int16_t nav_gx{};
    int16_t nav_gz{};
    int32_t nav_point_count{};
    uint32_t nav_stamp{};
    uint8_t nav_flags{};
    int16_t points_x0{};
    int16_t points_z0{};
    int16_t points_x1{};
    int16_t points_z1{};
    oa::test::Ref units_motion{};
    int32_t units_pos_x{};
    int32_t units_pos_y{};
    int32_t units_pos_z{};
    uint16_t units_heading{};
    oa::test::Ref units_defn{};
    oa::test::Ref units_seat{};
    uint32_t units_flag_tail{};
    int32_t motion_due{};
    oa::test::Ref goal_klass{};
    uint32_t klass_accept{};
    uint32_t klass_finished{};
    uint8_t seat_index{};
    int32_t count0{};
    int32_t count1{};
    int32_t count2{};
    int32_t count3{};
    int32_t count4{};
    int32_t count5{};
    int32_t count6{};
    int32_t count7{};
    int32_t count8{};
    int32_t count9{};
    bool count0_written{};
    int32_t count0_after{};
    bool count1_written{};
    int32_t count1_after{};
    bool count2_written{};
    int32_t count2_after{};
    bool count3_written{};
    int32_t count3_after{};
    bool count4_written{};
    int32_t count4_after{};
    bool count5_written{};
    int32_t count5_after{};
    bool count6_written{};
    int32_t count6_after{};
    bool count7_written{};
    int32_t count7_after{};
    bool count8_written{};
    int32_t count8_after{};
    bool count9_written{};
    int32_t count9_after{};
    /// Index into path_store_waypoints_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_store_waypoints_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PathStoreWaypointsCalled : uint8_t { path_store_waypoints_calls_goal_virtual };

inline const auto& path_store_waypoints_cases =
    reference_file.cases<PathStoreWaypointsCase, 2>("path_store_waypoints");
inline const auto& path_store_waypoints_changes = reference_file.changes<9>("path_store_waypoints");
inline const auto& path_store_waypoints_calls =
    reference_file.calls<PathStoreWaypointsCalled, 2, 2>("path_store_waypoints");

enum PathNotePathActiveBuffer : int8_t {
    path_note_path_active_nav,
    path_note_path_active_units,
    path_note_path_active_seat
};

struct PathNotePathActiveCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t active{};
    oa::test::Ref nav_unit{};
    uint8_t nav_flags{};
    oa::test::Ref units_seat{};
    uint32_t units_flag_tail{};
    uint8_t seat_index{};
    int32_t count3{};
    int32_t count0{};
    int32_t count1{};
    int32_t count2{};
    int32_t count4{};
    int32_t count5{};
    int32_t count6{};
    int32_t count7{};
    int32_t count8{};
    int32_t count9{};
    bool count3_written{};
    int32_t count3_after{};
    bool count0_written{};
    int32_t count0_after{};
    bool count1_written{};
    int32_t count1_after{};
    bool count2_written{};
    int32_t count2_after{};
    bool count4_written{};
    int32_t count4_after{};
    bool count5_written{};
    int32_t count5_after{};
    bool count6_written{};
    int32_t count6_after{};
    bool count7_written{};
    int32_t count7_after{};
    bool count8_written{};
    int32_t count8_after{};
    bool count9_written{};
    int32_t count9_after{};
    /// Index into path_note_path_active_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_note_path_active_cases =
    reference_file.cases<PathNotePathActiveCase, 3>("path_note_path_active");
inline const auto& path_note_path_active_changes =
    reference_file.changes<3>("path_note_path_active");

enum PathToggleNavBitBuffer : int8_t { path_toggle_nav_bit_nav };

struct PathToggleNavBitCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t held{};
    uint32_t nav_klass{};
    uint8_t nav_flags{};
    /// Index into path_toggle_nav_bit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_toggle_nav_bit_cases =
    reference_file.cases<PathToggleNavBitCase, 3>("path_toggle_nav_bit");
inline const auto& path_toggle_nav_bit_changes = reference_file.changes<2>("path_toggle_nav_bit");

enum PathDropWaypointPrefixBuffer : int8_t { path_drop_waypoint_prefix_nav };

struct PathDropWaypointPrefixCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t drop{};
    int16_t nav_ax{};
    int16_t nav_az{};
    int16_t nav_gx{};
    int16_t nav_gz{};
    int16_t nav_px{};
    int16_t nav_pz{};
    int32_t nav_point_count{};
    uint8_t nav_flags{};
    /// Index into path_drop_waypoint_prefix_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_drop_waypoint_prefix_cases =
    reference_file.cases<PathDropWaypointPrefixCase, 2>("path_drop_waypoint_prefix");
inline const auto& path_drop_waypoint_prefix_changes =
    reference_file.changes<6>("path_drop_waypoint_prefix");

enum PathExpandWaypointsBuffer : int8_t { path_expand_waypoints_nav, path_expand_waypoints_out };

struct PathExpandWaypointsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref dest{};
    int32_t request{};
    int16_t nav_ax{};
    int16_t nav_az{};
    int16_t nav_gx{};
    int16_t nav_gz{};
    int32_t nav_point_count{};
    /// Index into path_expand_waypoints_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_expand_waypoints_cases =
    reference_file.cases<PathExpandWaypointsCase, 2>("path_expand_waypoints");
inline const auto& path_expand_waypoints_changes =
    reference_file.changes<12>("path_expand_waypoints");

enum PathPollPathGoalBuffer : int8_t {
    path_poll_path_goal_nav,
    path_poll_path_goal_units,
    path_poll_path_goal_motion,
    path_poll_path_goal_defn,
    path_poll_path_goal_seat,
    path_poll_path_goal_goal,
    path_poll_path_goal_klass,
    path_poll_path_goal_world
};

struct PathPollPathGoalCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref nav_goal{};
    oa::test::Ref nav_unit{};
    int16_t nav_ax{};
    int16_t nav_az{};
    int16_t nav_gx{};
    int16_t nav_gz{};
    int32_t nav_point_count{};
    uint32_t nav_stamp{};
    uint8_t nav_flags{};
    oa::test::Ref units_motion{};
    int32_t units_pos_x{};
    int32_t units_pos_y{};
    int32_t units_pos_z{};
    uint16_t units_heading{};
    oa::test::Ref units_defn{};
    oa::test::Ref units_seat{};
    uint32_t units_flag_tail{};
    int32_t motion_due{};
    uint16_t motion_flags{};
    int16_t defn_depth{};
    uint8_t defn_speed{};
    uint32_t defn_trait{};
    uint8_t seat_index{};
    oa::test::Ref goal_klass{};
    uint32_t klass_accept{};
    uint32_t klass_finished{};
    uint32_t world_tick{};
    oa::test::Ref game{};
    uint32_t state{};
    int32_t count0{};
    int32_t count1{};
    int32_t count2{};
    int32_t count3{};
    int32_t count4{};
    int32_t count5{};
    int32_t count6{};
    int32_t count7{};
    int32_t count8{};
    int32_t count9{};
    bool state_written{};
    uint32_t state_after{};
    bool count0_written{};
    int32_t count0_after{};
    bool count1_written{};
    int32_t count1_after{};
    bool count2_written{};
    int32_t count2_after{};
    bool count3_written{};
    int32_t count3_after{};
    bool count4_written{};
    int32_t count4_after{};
    bool count5_written{};
    int32_t count5_after{};
    bool count6_written{};
    int32_t count6_after{};
    bool count7_written{};
    int32_t count7_after{};
    bool count8_written{};
    int32_t count8_after{};
    bool count9_written{};
    int32_t count9_after{};
    /// Index into path_poll_path_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_poll_path_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PathPollPathGoalCalled : uint8_t {
    path_poll_path_goal_calls_goal_virtual,
    path_poll_path_goal_calls_goal_done
};

inline const auto& path_poll_path_goal_cases =
    reference_file.cases<PathPollPathGoalCase, 3>("path_poll_path_goal");
inline const auto& path_poll_path_goal_changes = reference_file.changes<2>("path_poll_path_goal");
inline const auto& path_poll_path_goal_calls =
    reference_file.calls<PathPollPathGoalCalled, 2, 2>("path_poll_path_goal");

enum PathInitRemotePathBuffer : int8_t { path_init_remote_path_nav, path_init_remote_path_units };

struct PathInitRemotePathCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref unit{};
    int16_t nav_px{};
    int32_t nav_count{};
    int32_t nav_spare{};
    int32_t nav_copied{};
    oa::test::Ref result{};
    /// Index into path_init_remote_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_init_remote_path_cases =
    reference_file.cases<PathInitRemotePathCase, 2>("path_init_remote_path");
inline const auto& path_init_remote_path_changes =
    reference_file.changes<15>("path_init_remote_path");

enum PathExpandRemotePointsBuffer : int8_t {
    path_expand_remote_points_nav,
    path_expand_remote_points_out
};

struct PathExpandRemotePointsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref dest{};
    int32_t request{};
    int16_t nav_x0{};
    int16_t nav_z0{};
    int16_t nav_x1{};
    int16_t nav_z1{};
    int16_t nav_x2{};
    int16_t nav_z2{};
    int32_t nav_count{};
    /// Index into path_expand_remote_points_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_expand_remote_points_cases =
    reference_file.cases<PathExpandRemotePointsCase, 1>("path_expand_remote_points");
inline const auto& path_expand_remote_points_changes =
    reference_file.changes<8>("path_expand_remote_points");

enum PathDropRemotePrefixBuffer : int8_t { path_drop_remote_prefix_nav };

struct PathDropRemotePrefixCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t drop{};
    int16_t nav_x0{};
    int16_t nav_z0{};
    int16_t nav_x1{};
    int16_t nav_z1{};
    int16_t nav_x2{};
    int16_t nav_z2{};
    int32_t nav_count{};
    /// Index into path_drop_remote_prefix_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_drop_remote_prefix_cases =
    reference_file.cases<PathDropRemotePrefixCase, 1>("path_drop_remote_prefix");
inline const auto& path_drop_remote_prefix_changes =
    reference_file.changes<5>("path_drop_remote_prefix");

enum PathClearDwordBuffer : int8_t { path_clear_dword_word };

struct PathClearDwordCase {
    const char* name{};
    uint32_t ignored{};
    oa::test::Ref slot{};
    int32_t word_value{};
    /// Index into path_clear_dword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_clear_dword_cases =
    reference_file.cases<PathClearDwordCase, 1>("path_clear_dword");
inline const auto& path_clear_dword_changes = reference_file.changes<1>("path_clear_dword");

enum PathCopyRemoteDwordBuffer : int8_t { path_copy_remote_dword_nav, path_copy_remote_dword_word };

struct PathCopyRemoteDwordCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref out{};
    int32_t nav_copied{};
    int32_t word_value{};
    /// Index into path_copy_remote_dword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_copy_remote_dword_cases =
    reference_file.cases<PathCopyRemoteDwordCase, 1>("path_copy_remote_dword");
inline const auto& path_copy_remote_dword_changes =
    reference_file.changes<1>("path_copy_remote_dword");

enum PathInitVtolNavigatorBuffer : int8_t {
    path_init_vtol_navigator_nav,
    path_init_vtol_navigator_units
};

struct PathInitVtolNavigatorCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref unit{};
    int32_t nav_pos_x{};
    int32_t nav_pos_y{};
    int32_t nav_pos_z{};
    int32_t nav_next_x{};
    int32_t nav_next_y{};
    int32_t nav_next_z{};
    uint16_t nav_heading{};
    int32_t units_pos_x{};
    int32_t units_pos_y{};
    int32_t units_pos_z{};
    uint16_t units_heading{};
    oa::test::Ref result{};
    /// Index into path_init_vtol_navigator_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_init_vtol_navigator_cases =
    reference_file.cases<PathInitVtolNavigatorCase, 2>("path_init_vtol_navigator");
inline const auto& path_init_vtol_navigator_changes =
    reference_file.changes<17>("path_init_vtol_navigator");

enum PathCopyVtolPoseBuffer : int8_t {
    path_copy_vtol_pose_nav,
    path_copy_vtol_pose_position,
    path_copy_vtol_pose_next,
    path_copy_vtol_pose_heading
};

struct PathCopyVtolPoseCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref pos_out{};
    oa::test::Ref next_out{};
    oa::test::Ref head_out{};
    int32_t nav_pos_x{};
    int32_t nav_pos_y{};
    int32_t nav_pos_z{};
    int32_t nav_next_x{};
    int32_t nav_next_y{};
    int32_t nav_next_z{};
    uint16_t nav_heading{};
    /// Index into path_copy_vtol_pose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_copy_vtol_pose_cases =
    reference_file.cases<PathCopyVtolPoseCase, 1>("path_copy_vtol_pose");
inline const auto& path_copy_vtol_pose_changes = reference_file.changes<8>("path_copy_vtol_pose");

// Reference cases for the fourteen routines. A constructor's class word and unit
// word are the kind and the slot, checked on their own.

struct Watched {
    int8_t id = 0;
    std::vector<uint8_t> before;
    const uint8_t* live = nullptr;
};

void watch(std::vector<Watched>& rows, int8_t id, const void* data, std::size_t size) {
    Watched row;
    row.id = id;
    row.live = static_cast<const uint8_t*>(data);
    row.before.assign(row.live, row.live + size);
    rows.push_back(std::move(row));
}

[[nodiscard]] bool class_or_unit_word(uint32_t offset) {
    return offset < 4 || (offset >= 8 && offset < 12);
}

template <typename Change>
void expect_bytes(
    const std::vector<Watched>& rows,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t class_buffer
) {
    std::vector<std::vector<uint8_t>> seen;
    seen.reserve(rows.size());
    for (const Watched& row : rows) {
        seen.emplace_back(row.before.size(), uint8_t{0});
    }
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        const bool skipped =
            class_buffer >= 0 && change.buffer == class_buffer && class_or_unit_word(change.offset);
        std::size_t slot = rows.size();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].id == change.buffer) {
                slot = i;
            }
        }
        OA_CHECK(slot < rows.size());
        if (slot >= rows.size() || change.offset >= rows[slot].before.size()) {
            OA_CHECK(slot < rows.size() && change.offset < rows[slot].before.size());
            continue;
        }
        if (!skipped) {
            OA_CHECK(rows[slot].live[change.offset] == change.value);
        }
        seen[slot][change.offset] = 1;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        for (std::size_t offset = 0; offset < rows[i].before.size(); ++offset) {
            const bool skipped = class_buffer >= 0 && rows[i].id == class_buffer &&
                                 class_or_unit_word(static_cast<uint32_t>(offset));
            if (skipped || seen[i][offset] != 0) {
                continue;
            }
            OA_CHECK(rows[i].live[offset] == rows[i].before[offset]);
        }
    }
}

template <typename Ref>
[[nodiscard]] oa_ref32 unit_slot(const Ref& ref) {
    if (ref.buffer < 0) {
        return 0;
    }
    return static_cast<oa_ref32>(ref.offset / static_cast<int64_t>(sizeof(KingdomsUnit)));
}

template <typename Ref>
[[nodiscard]] KingdomsUnit* unit_of(World& world, const Ref& ref) {
    const oa_ref32 slot = unit_slot(ref);
    if (slot == 0) {
        return nullptr;
    }
    return &world.units[slot];
}

template <typename Ref>
[[nodiscard]] oa_ref32 goal_of(const Ref& ref) {
    return ref.buffer < 0 ? 0 : 1;
}

template <typename Case>
void load_counts(std::array<int32_t, 10>& counts, const Case& row) {
    counts = std::array<int32_t, 10>{
        row.count0,
        row.count1,
        row.count2,
        row.count3,
        row.count4,
        row.count5,
        row.count6,
        row.count7,
        row.count8,
        row.count9
    };
}

template <typename Case>
void expect_case_counts(const std::array<int32_t, 10>& counts, const Case& row) {
    const int32_t before[] = {
        row.count0,
        row.count1,
        row.count2,
        row.count3,
        row.count4,
        row.count5,
        row.count6,
        row.count7,
        row.count8,
        row.count9
    };
    const bool written[] = {
        row.count0_written,
        row.count1_written,
        row.count2_written,
        row.count3_written,
        row.count4_written,
        row.count5_written,
        row.count6_written,
        row.count7_written,
        row.count8_written,
        row.count9_written
    };
    const int32_t after[] = {
        row.count0_after,
        row.count1_after,
        row.count2_after,
        row.count3_after,
        row.count4_after,
        row.count5_after,
        row.count6_after,
        row.count7_after,
        row.count8_after,
        row.count9_after
    };
    for (std::size_t index = 0; index < 10; ++index) {
        OA_CHECK(counts[index] == (written[index] ? after[index] : before[index]));
    }
}

template <typename Call, typename Called>
void expect_virtual_calls(
    World& world, const Call* calls, uint32_t first, uint32_t count, Called accept
) {
    OA_CHECK(world.probe.calls.size() == count);
    if (world.probe.calls.size() != count) {
        return;
    }
    std::size_t masks = 0;
    for (uint32_t index = 0; index < count; ++index) {
        const Call& call = calls[first + index];
        OA_CHECK(call.called == accept);
        OA_CHECK(call.argument_count == 2);
        if (call.arguments[1].buffer < 0) {
            OA_CHECK(world.probe.calls[index] == "mark");
            OA_CHECK(masks < world.probe.masks.size());
            if (masks < world.probe.masks.size()) {
                OA_CHECK(
                    world.probe.masks[masks] == static_cast<uint32_t>(call.arguments[1].offset)
                );
            }
            ++masks;
        } else {
            OA_CHECK(world.probe.calls[index] == "accepts");
            OA_CHECK(world.probe.seen_unit == unit_of(world, call.arguments[1]));
        }
        OA_CHECK(world.probe.seen_goal == goal_of(call.arguments[0]));
    }
}

void check_recorded_init() {
    for (const PathInitPathNavigatorCase& row : path_init_path_navigator_cases) {
        World world;
        Navigator nav{};
        nav.flags = row.nav_flags;
        std::vector<Watched> rows;
        watch(rows, path_init_path_navigator_nav, &nav, sizeof nav);
        watch(rows, path_init_path_navigator_units, world.units.data(), sizeof world.units);
        Navigator& built = path_init_path_navigator(nav, unit_of(world, row.unit), world.window());
        OA_CHECK(&built == &nav);
        OA_CHECK(row.result.offset == 0);
        OA_CHECK(nav.kind == 3u);
        OA_CHECK(nav.unit == unit_slot(row.unit));
        expect_bytes(
            rows,
            path_init_path_navigator_changes,
            row.first_change,
            row.change_count,
            path_init_path_navigator_nav
        );
    }
}

void check_recorded_store() {
    for (const PathStoreWaypointsCase& row : path_store_waypoints_cases) {
        World world;
        Navigator nav{};
        nav.goal = goal_of(row.nav_goal);
        nav.unit = unit_slot(row.nav_unit);
        nav.anchor_x = row.nav_ax;
        nav.anchor_z = row.nav_az;
        nav.goal_cell_x = row.nav_gx;
        nav.goal_cell_z = row.nav_gz;
        nav.point_count = row.nav_point_count;
        nav.stamp = row.nav_stamp;
        nav.flags = row.nav_flags;
        PathWaypoint points[4] = {{row.points_x0, row.points_z0}, {row.points_x1, row.points_z1}};
        world.motion.due = row.motion_due;
        world.live().flag_tail = row.units_flag_tail;
        world.seat->index = row.seat_index;
        load_counts(world.counts, row);
        Motion* motion = row.units_motion.buffer < 0 ? nullptr : &world.motion;
        std::vector<Watched> rows;
        watch(rows, path_store_waypoints_nav, &nav, sizeof nav);
        watch(rows, path_store_waypoints_points, points, sizeof points);
        watch(rows, path_store_waypoints_units, world.units.data(), sizeof world.units);
        watch(rows, path_store_waypoints_motion, &world.motion, sizeof world.motion);
        PathHooks goals = goal_hooks(world.probe);
        NavigatorHooks marks = nav_hooks(world.probe);
        path_store_waypoints(
            nav,
            points,
            row.count,
            motion,
            *world.seat,
            world.count_span(),
            world.window(),
            goals,
            marks
        );
        expect_bytes(
            rows, path_store_waypoints_changes, row.first_change, row.change_count, int8_t{-1}
        );
        expect_case_counts(world.counts, row);
        expect_virtual_calls(
            world,
            path_store_waypoints_calls,
            row.first_call,
            row.call_count,
            path_store_waypoints_calls_goal_virtual
        );
    }
}

void check_recorded_note() {
    for (const PathNotePathActiveCase& row : path_note_path_active_cases) {
        World world;
        Navigator nav{};
        nav.unit = unit_slot(row.nav_unit);
        nav.flags = row.nav_flags;
        world.live().flag_tail = row.units_flag_tail;
        world.seat->index = row.seat_index;
        load_counts(world.counts, row);
        std::vector<Watched> rows;
        watch(rows, path_note_path_active_nav, &nav, sizeof nav);
        watch(rows, path_note_path_active_units, world.units.data(), sizeof world.units);
        path_note_path_active(nav, row.active, *world.seat, world.count_span(), world.window());
        expect_bytes(
            rows, path_note_path_active_changes, row.first_change, row.change_count, int8_t{-1}
        );
        expect_case_counts(world.counts, row);
    }
}

void check_recorded_toggle() {
    for (const PathToggleNavBitCase& row : path_toggle_nav_bit_cases) {
        Navigator nav{};
        nav.flags = row.nav_flags;
        std::vector<Watched> rows;
        watch(rows, path_toggle_nav_bit_nav, &nav, sizeof nav);
        path_toggle_nav_bit(nav, row.held);
        OA_CHECK(nav.kind == 0u);
        expect_bytes(
            rows, path_toggle_nav_bit_changes, row.first_change, row.change_count, int8_t{-1}
        );
        (void)row.nav_klass;
    }
}

void check_recorded_drop() {
    for (const PathDropWaypointPrefixCase& row : path_drop_waypoint_prefix_cases) {
        Navigator nav{};
        nav.anchor_x = row.nav_ax;
        nav.anchor_z = row.nav_az;
        nav.goal_cell_x = row.nav_gx;
        nav.goal_cell_z = row.nav_gz;
        set_point(nav, 2, row.nav_px, row.nav_pz);
        nav.point_count = row.nav_point_count;
        nav.flags = row.nav_flags;
        std::vector<Watched> rows;
        watch(rows, path_drop_waypoint_prefix_nav, &nav, sizeof nav);
        path_drop_waypoint_prefix(nav, row.drop);
        expect_bytes(
            rows, path_drop_waypoint_prefix_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_expand() {
    for (const PathExpandWaypointsCase& row : path_expand_waypoints_cases) {
        Navigator nav{};
        nav.anchor_x = row.nav_ax;
        nav.anchor_z = row.nav_az;
        nav.goal_cell_x = row.nav_gx;
        nav.goal_cell_z = row.nav_gz;
        nav.point_count = row.nav_point_count;
        int32_t out[16] = {};
        std::vector<Watched> rows;
        watch(rows, path_expand_waypoints_nav, &nav, sizeof nav);
        watch(rows, path_expand_waypoints_out, out, sizeof out);
        path_expand_waypoints(nav, out, row.request);
        expect_bytes(
            rows, path_expand_waypoints_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_poll() {
    for (const PathPollPathGoalCase& row : path_poll_path_goal_cases) {
        World world;
        Navigator nav{};
        nav.goal = goal_of(row.nav_goal);
        nav.unit = unit_slot(row.nav_unit);
        nav.anchor_x = row.nav_ax;
        nav.anchor_z = row.nav_az;
        nav.goal_cell_x = row.nav_gx;
        nav.goal_cell_z = row.nav_gz;
        nav.point_count = row.nav_point_count;
        nav.stamp = row.nav_stamp;
        nav.flags = row.nav_flags;
        world.live().pos_x = row.units_pos_x;
        world.live().pos_y = row.units_pos_y;
        world.live().pos_z = row.units_pos_z;
        world.live().heading = row.units_heading;
        world.live().flag_tail = row.units_flag_tail;
        world.motion.due = row.motion_due;
        world.motion.flags = row.motion_flags;
        world.def->min_water_depth = row.defn_depth;
        world.def->speed_byte = row.defn_speed;
        world.def->trait_flags = row.defn_trait;
        world.seat->index = row.seat_index;
        world.game->sim_tick = row.world_tick;
        world.state = row.state;
        load_counts(world.counts, row);
        std::vector<Watched> rows;
        watch(rows, path_poll_path_goal_nav, &nav, sizeof nav);
        watch(rows, path_poll_path_goal_units, world.units.data(), sizeof world.units);
        watch(rows, path_poll_path_goal_motion, &world.motion, sizeof world.motion);
        PathHooks goals = goal_hooks(world.probe);
        NavigatorHooks marks = nav_hooks(world.probe);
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
        expect_bytes(
            rows, path_poll_path_goal_changes, row.first_change, row.change_count, int8_t{-1}
        );
        expect_case_counts(world.counts, row);
        OA_CHECK(world.state == (row.state_written ? row.state_after : row.state));
        expect_virtual_calls(
            world,
            path_poll_path_goal_calls,
            row.first_call,
            row.call_count,
            path_poll_path_goal_calls_goal_virtual
        );
    }
}

void check_recorded_remote_init() {
    for (const PathInitRemotePathCase& row : path_init_remote_path_cases) {
        World world;
        RemotePath nav{};
        nav.points[0].x = row.nav_px;
        nav.count = row.nav_count;
        nav.spare = row.nav_spare;
        nav.copied = row.nav_copied;
        std::vector<Watched> rows;
        watch(rows, path_init_remote_path_nav, &nav, sizeof nav);
        watch(rows, path_init_remote_path_units, world.units.data(), sizeof world.units);
        RemotePath& built = path_init_remote_path(nav, unit_of(world, row.unit), world.window());
        OA_CHECK(&built == &nav);
        OA_CHECK(row.result.offset == 0);
        OA_CHECK(nav.kind == 4u);
        OA_CHECK(nav.unit == unit_slot(row.unit));
        expect_bytes(
            rows,
            path_init_remote_path_changes,
            row.first_change,
            row.change_count,
            path_init_remote_path_nav
        );
    }
}

void check_recorded_remote_expand() {
    for (const PathExpandRemotePointsCase& row : path_expand_remote_points_cases) {
        RemotePath nav{};
        nav.points[0] = {row.nav_x0, row.nav_z0};
        nav.points[1] = {row.nav_x1, row.nav_z1};
        nav.points[2] = {row.nav_x2, row.nav_z2};
        nav.count = row.nav_count;
        int32_t out[16] = {};
        std::vector<Watched> rows;
        watch(rows, path_expand_remote_points_nav, &nav, sizeof nav);
        watch(rows, path_expand_remote_points_out, out, sizeof out);
        path_expand_remote_points(nav, out, row.request);
        expect_bytes(
            rows, path_expand_remote_points_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_remote_drop() {
    for (const PathDropRemotePrefixCase& row : path_drop_remote_prefix_cases) {
        RemotePath nav{};
        nav.points[0] = {row.nav_x0, row.nav_z0};
        nav.points[1] = {row.nav_x1, row.nav_z1};
        nav.points[2] = {row.nav_x2, row.nav_z2};
        nav.count = row.nav_count;
        std::vector<Watched> rows;
        watch(rows, path_drop_remote_prefix_nav, &nav, sizeof nav);
        path_drop_remote_prefix(nav, row.drop);
        expect_bytes(
            rows, path_drop_remote_prefix_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_clear() {
    for (const PathClearDwordCase& row : path_clear_dword_cases) {
        int32_t word = row.word_value;
        std::vector<Watched> rows;
        watch(rows, path_clear_dword_word, &word, sizeof word);
        path_clear_dword(word);
        expect_bytes(
            rows, path_clear_dword_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_copy_remote() {
    for (const PathCopyRemoteDwordCase& row : path_copy_remote_dword_cases) {
        RemotePath nav{};
        nav.copied = row.nav_copied;
        int32_t word = row.word_value;
        std::vector<Watched> rows;
        watch(rows, path_copy_remote_dword_nav, &nav, sizeof nav);
        watch(rows, path_copy_remote_dword_word, &word, sizeof word);
        path_copy_remote_dword(nav, word);
        expect_bytes(
            rows, path_copy_remote_dword_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded_vtol_init() {
    for (const PathInitVtolNavigatorCase& row : path_init_vtol_navigator_cases) {
        World world;
        VtolNavigator nav{};
        nav.pos_x = row.nav_pos_x;
        nav.pos_y = row.nav_pos_y;
        nav.pos_z = row.nav_pos_z;
        nav.next_x = row.nav_next_x;
        nav.next_y = row.nav_next_y;
        nav.next_z = row.nav_next_z;
        nav.heading = row.nav_heading;
        world.live().pos_x = row.units_pos_x;
        world.live().pos_y = row.units_pos_y;
        world.live().pos_z = row.units_pos_z;
        world.live().heading = row.units_heading;
        std::vector<Watched> rows;
        watch(rows, path_init_vtol_navigator_nav, &nav, sizeof nav);
        watch(rows, path_init_vtol_navigator_units, world.units.data(), sizeof world.units);
        VtolNavigator& built =
            path_init_vtol_navigator(nav, unit_of(world, row.unit), world.window());
        OA_CHECK(&built == &nav);
        OA_CHECK(row.result.offset == 0);
        OA_CHECK(nav.kind == 5u);
        OA_CHECK(nav.unit == unit_slot(row.unit));
        expect_bytes(
            rows,
            path_init_vtol_navigator_changes,
            row.first_change,
            row.change_count,
            path_init_vtol_navigator_nav
        );
    }
}

/// A remote unit's navigator lies at any address in the records it is stored in. Its prefix is
/// written whole there, over whatever was in the place before.
void check_init_at_odd_address() {
    constexpr uint32_t stale = 0xcdcdcdcd;
    const auto check = [](auto nav, auto init, uint32_t kind) {
        World world;
        std::array<std::byte, sizeof nav + 1> raw{};
        auto& placed = *new (raw.data() + 1) decltype(nav)(nav);
        init(placed, world);
        OA_CHECK(placed.kind == kind);
        OA_CHECK(placed.goal == 0u);
        OA_CHECK(placed.unit == unit_slot(path_init_remote_path_cases[0].unit));
        OA_CHECK(placed.unit != stale);
    };
    const auto& unit = path_init_remote_path_cases[0].unit;
    RemotePath remote{};
    remote.kind = remote.goal = remote.unit = stale;
    check(
        remote,
        [&](RemotePath& nav, World& world) {
            (void)path_init_remote_path(nav, unit_of(world, unit), world.window());
        },
        4
    );
    VtolNavigator flyer{};
    flyer.kind = flyer.goal = flyer.unit = stale;
    check(
        flyer,
        [&](VtolNavigator& nav, World& world) {
            (void)path_init_vtol_navigator(nav, unit_of(world, unit), world.window());
        },
        5
    );
}

void check_recorded_pose() {
    for (const PathCopyVtolPoseCase& row : path_copy_vtol_pose_cases) {
        VtolNavigator nav{};
        nav.pos_x = row.nav_pos_x;
        nav.pos_y = row.nav_pos_y;
        nav.pos_z = row.nav_pos_z;
        nav.next_x = row.nav_next_x;
        nav.next_y = row.nav_next_y;
        nav.next_z = row.nav_next_z;
        nav.heading = row.nav_heading;
        int32_t position[3] = {};
        int32_t next[3] = {};
        uint16_t heading = 0;
        std::vector<Watched> rows;
        watch(rows, path_copy_vtol_pose_nav, &nav, sizeof nav);
        watch(rows, path_copy_vtol_pose_position, position, sizeof position);
        watch(rows, path_copy_vtol_pose_next, next, sizeof next);
        watch(rows, path_copy_vtol_pose_heading, &heading, sizeof heading);
        path_copy_vtol_pose(nav, position, next, heading);
        expect_bytes(
            rows, path_copy_vtol_pose_changes, row.first_change, row.change_count, int8_t{-1}
        );
    }
}

void check_recorded() {
    check_recorded_init();
    check_recorded_store();
    check_recorded_note();
    check_recorded_toggle();
    check_recorded_drop();
    check_recorded_expand();
    check_recorded_poll();
    check_recorded_remote_init();
    check_recorded_remote_expand();
    check_recorded_remote_drop();
    check_recorded_clear();
    check_recorded_copy_remote();
    check_recorded_vtol_init();
    check_init_at_odd_address();
    check_recorded_pose();
}

// clang-format off
enum ReleaseGroundPathBuffer : int8_t { release_ground_path_game, release_ground_path_service, release_ground_path_nav };

struct ReleaseGroundPathCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref game_search{};
    uint32_t nav_kind{};
    uint8_t nav_flags{};
    oa::test::Ref current{};
    /// Index into release_ground_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_ground_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseGroundPathCalled : uint8_t { release_ground_path_calls_release, release_ground_path_calls_active };

inline const auto& release_ground_path_cases = reference_file.cases<ReleaseGroundPathCase, 2>("release_ground_path");
inline const auto& release_ground_path_changes = reference_file.changes<4>("release_ground_path");
inline const auto& release_ground_path_calls = reference_file.calls<ReleaseGroundPathCalled, 2, 4>("release_ground_path");

// clang-format on

void check_path_release(const ReleaseGroundPathCase& row) {
    namespace movement = oa::kingdoms::sim::movement;
    static KingdomsGame game{};
    game.ai_search = 1;
    Navigator nav{};
    nav.kind = movement::navigator_kind_waypoint_path;
    nav.flags = row.nav_flags;

    struct Calls {
        Navigator& nav;
        uint32_t index;
    } calls{nav, row.first_call};

    NavigatorHooks hooks{};
    hooks.context = &calls;
    hooks.release_search = [](void* ctx, oa_ref32 search, Navigator* path) {
        auto& state = *static_cast<Calls*>(ctx);
        const auto& call = release_ground_path_calls[state.index++];
        OA_CHECK(call.called == release_ground_path_calls_release && search == 1);
        OA_CHECK(call.arguments[0].buffer == release_ground_path_service);
        OA_CHECK(call.arguments[1].buffer == release_ground_path_nav && path == &state.nav);
    };
    hooks.set_navigator_active = [](void* ctx, Navigator* path, int32_t active) {
        auto& state = *static_cast<Calls*>(ctx);
        const auto& call = release_ground_path_calls[state.index++];
        OA_CHECK(call.called == release_ground_path_calls_active);
        OA_CHECK(call.arguments[0].buffer == release_ground_path_nav && path == &state.nav);
        OA_CHECK(call.arguments[1].offset == active);
    };
    movement::path_release_ground_path(nav, game, hooks);
    OA_CHECK(calls.index == row.first_call + row.call_count);
    // The native navigator keeps a kind tag in place of the method table word.
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = release_ground_path_changes[row.first_change + i];
        OA_CHECK(change.buffer == release_ground_path_nav);
        OA_CHECK(change.offset < sizeof(nav.kind));
    }
    OA_CHECK(row.change_count == 2 && nav.kind == movement::navigator_kind_base);
    OA_CHECK(nav.flags == row.nav_flags);
}

// clang-format off
enum PathQueryBuffer : int8_t { path_query_nav };

struct PathQueryCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t nav_flags{};
    uint32_t result{};
};

inline const auto& path_query_cases = reference_file.cases<PathQueryCase, 12>("path_query");

enum PathHeldBuffer : int8_t { path_held_nav };

struct PathHeldCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t nav_flags{};
    uint32_t result{};
};

inline const auto& path_held_cases = reference_file.cases<PathHeldCase, 12>("path_held");

// clang-format on

// clang-format off
enum FaceHeadingBuffer : int8_t { face_heading_motion, face_heading_nav, face_heading_table };

struct FaceHeadingCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t wanted{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    oa::test::Ref nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    /// Index into face_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& face_heading_cases = reference_file.cases<FaceHeadingCase, 10>("face_heading");
inline const auto& face_heading_changes = reference_file.changes<19>("face_heading");

enum ReleaseHeadingBuffer : int8_t { release_heading_motion, release_heading_nav, release_heading_table };

struct ReleaseHeadingCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    oa::test::Ref nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    /// Index into release_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& release_heading_cases = reference_file.cases<ReleaseHeadingCase, 10>("release_heading");
inline const auto& release_heading_changes = reference_file.changes<11>("release_heading");

enum FlyFaceBuffer : int8_t { fly_face_motion, fly_face_nav };

struct FlyFaceCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t wanted{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint8_t nav_flags{};
    /// Index into fly_face_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fly_face_cases = reference_file.cases<FlyFaceCase, 10>("fly_face");
inline const auto& fly_face_changes = reference_file.changes<13>("fly_face");

enum FlyReleaseBuffer : int8_t { fly_release_motion, fly_release_nav };

struct FlyReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint8_t nav_flags{};
    /// Index into fly_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fly_release_cases = reference_file.cases<FlyReleaseCase, 10>("fly_release");
inline const auto& fly_release_changes = reference_file.changes<6>("fly_release");

// clang-format on

template <class Path, class Row, class Change, class Step>
void check_heading(const Row& row, const Change* changes, int8_t record, Step step) {
    namespace movement = oa::kingdoms::sim::movement;
    movement::Motion motion{};
    Path path{};
    motion.rest_heading = row.motion_heading;
    motion.flags = row.motion_flags;
    if constexpr (requires { path.flags; })
        path.flags = row.nav_flags;
    else
        path.flag = row.nav_flags;
    auto expected = motion;
    auto route = path;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        auto* bytes = change.buffer == record ? reinterpret_cast<uint8_t*>(&expected)
                                              : reinterpret_cast<uint8_t*>(&route);
        bytes[change.offset] = change.value;
    }
    step(motion, path);
    OA_CHECK(std::memcmp(&motion, &expected, sizeof(motion)) == 0);
    OA_CHECK(std::memcmp(&path, &route, sizeof(path)) == 0);
}

// clang-format off
enum RemoteStepBuffer : int8_t { remote_step_path, remote_step_unit };

struct RemoteStepCase {
    const char* name{};
    oa::test::Ref nav{};
    oa::test::Ref path_kind{};
    oa::test::Ref path_unit{};
    int16_t path_x0{};
    int16_t path_z0{};
    int16_t path_x1{};
    int16_t path_z1{};
    int16_t path_x2{};
    int16_t path_z2{};
    int32_t path_count{};
    int32_t path_extra{};
    int32_t unit_x{};
    int32_t unit_z{};
    /// Index into remote_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& remote_step_cases = reference_file.cases<RemoteStepCase, 11>("remote_step");
inline const auto& remote_step_changes = reference_file.changes<22>("remote_step");

enum RemoteReadyBuffer : int8_t { remote_ready_path, remote_ready_unit };

struct RemoteReadyCase {
    const char* name{};
    oa::test::Ref nav{};
    oa::test::Ref path_kind{};
    oa::test::Ref path_unit{};
    int16_t path_x0{};
    int16_t path_z0{};
    int16_t path_x1{};
    int16_t path_z1{};
    int16_t path_x2{};
    int16_t path_z2{};
    int32_t path_count{};
    int32_t path_extra{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t result{};
};

inline const auto& remote_ready_cases = reference_file.cases<RemoteReadyCase, 11>("remote_ready");

enum RemoteExtraBuffer : int8_t { remote_extra_path, remote_extra_unit };

struct RemoteExtraCase {
    const char* name{};
    oa::test::Ref nav{};
    oa::test::Ref path_kind{};
    oa::test::Ref path_unit{};
    int16_t path_x0{};
    int16_t path_z0{};
    int16_t path_x1{};
    int16_t path_z1{};
    int16_t path_x2{};
    int16_t path_z2{};
    int32_t path_count{};
    int32_t path_extra{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t result{};
};

inline const auto& remote_extra_cases = reference_file.cases<RemoteExtraCase, 11>("remote_extra");

// clang-format on

void check_remote_segments() {
    namespace movement = oa::kingdoms::sim::movement;
    for (const auto& row : remote_ready_cases) {
        RemotePath path{};
        path.count = row.path_count;
        OA_CHECK(movement::path_remote_ready(path) == row.result);
    }
    for (const auto& row : remote_extra_cases) {
        RemotePath path{};
        path.spare = row.path_extra;
        OA_CHECK(movement::path_remote_extra(path) == row.result);
    }
    for (const auto& row : remote_step_cases) {
        RemotePath path{};
        path.kind = movement::navigator_kind_remote_path;
        path.unit = 1;
        path.count = row.path_count;
        path.spare = row.path_extra;
        path.points[0] = {row.path_x0, row.path_z0};
        path.points[1] = {row.path_x1, row.path_z1};
        path.points[2] = {row.path_x2, row.path_z2};
        KingdomsUnit unit{};
        unit.pos_x = row.unit_x;
        unit.pos_z = row.unit_z;
        auto expected = path;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = remote_step_changes[row.first_change + i];
            OA_CHECK(change.buffer == remote_step_path && change.offset < sizeof expected);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        movement::path_step_remote(path, unit);
        OA_CHECK(std::memcmp(&path, &expected, sizeof path) == 0);
    }
}

enum PathClaimSearchBuffer : int8_t { path_claim_search_nav, path_claim_search_game };

struct PathClaimSearchCase {
    oa::test::Ref path{};
    uint32_t nav_stamp{};
    uint8_t nav_flags{};
    uint32_t game_tick{};
    oa::test::Ref game_ptr{};
    oa::test::Ref result{};
    /// Index into path_claim_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_claim_search_cases =
    reference_file.cases<PathClaimSearchCase, 9>("path_claim_search");
inline const auto& path_claim_search_changes = reference_file.changes<10>("path_claim_search");

/// Checks the selected path and the entire navigator after each attempt.
void check_search_claims() {
    for (const auto& row : path_claim_search_cases) {
        Navigator nav{};
        nav.flags = row.nav_flags;
        nav.stamp = row.nav_stamp;
        auto expected = nav;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = path_claim_search_changes[row.first_change + i];
            OA_CHECK(change.buffer == path_claim_search_nav && change.offset < sizeof expected);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        auto* selected = oa::kingdoms::sim::movement::path_claim_search(nav, row.game_tick);
        OA_CHECK(selected == (row.result.buffer == path_claim_search_nav ? &nav : nullptr));
        OA_CHECK(std::memcmp(&nav, &expected, sizeof nav) == 0);
    }
}

} // namespace

int main() {
    check_search_claims();
    check_remote_segments();
    namespace movement = oa::kingdoms::sim::movement;
    const auto face = [](const auto& row) {
        return [wanted = row.wanted](auto& motion, auto& path) {
            movement::set_rest_heading(motion, path, static_cast<uint16_t>(wanted));
        };
    };
    for (const auto& row : face_heading_cases)
        check_heading<movement::Navigator>(
            row, face_heading_changes, face_heading_motion, face(row)
        );
    for (const auto& row : release_heading_cases)
        check_heading<movement::Navigator>(
            row, release_heading_changes, release_heading_motion, movement::clear_rest_heading
        );
    for (const auto& row : fly_face_cases)
        check_heading<movement::LocalFlyer>(row, fly_face_changes, fly_face_motion, face(row));
    for (const auto& row : fly_release_cases)
        check_heading<movement::LocalFlyer>(
            row, fly_release_changes, fly_release_motion, movement::clear_rest_heading
        );
    for (const auto& row : path_query_cases) {
        oa::kingdoms::sim::movement::Navigator nav{};
        nav.flags = row.nav_flags;
        OA_CHECK(oa::kingdoms::sim::movement::path_has_waypoints(nav) == row.result);
    }
    for (const auto& row : path_held_cases) {
        oa::kingdoms::sim::movement::Navigator nav{};
        nav.flags = row.nav_flags;
        OA_CHECK(
            oa::kingdoms::sim::movement::path_is_held(nav) == static_cast<int32_t>(row.result)
        );
    }
    for (const auto& row : release_ground_path_cases)
        check_path_release(row);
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
    check_recorded();
    check_ends();
    return oa::test::check_exit_status();
}

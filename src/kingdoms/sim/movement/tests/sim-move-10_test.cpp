// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Waypoint paths, the short remote path, and the flying navigator.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <new>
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

/// Runs `call` in a child when the child can fail by crashing.
///
/// A check in the child states the value. The parent only requires that the
/// child returned. A crash there fails that check and leaves this process up.
template <typename Call>
void check_in_child(Call&& call) {
#ifndef _WIN32
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        call();
        _exit(oa::test::check_exit_status());
    }
    int status = 0;
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
#else
    call();
#endif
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
    check_in_child([&] {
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
    check_in_child(check_drop_values);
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
    check_in_child([] {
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
    check_in_child([] {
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
    check_in_child([] {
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

    check_in_child([&] {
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
#endif

// Reference cases, generated: set hjnwnvgvtv, 2 cases. Do not edit by hand.
enum PathInitPathNavigatorBuffer : int8_t {
    path_init_path_navigator_nav,
    path_init_path_navigator_units
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathInitPathNavigatorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathInitPathNavigatorCase {
    const char* name{};
    PathInitPathNavigatorRef self{};
    PathInitPathNavigatorRef unit{};
    uint8_t nav_flags{};
    PathInitPathNavigatorRef result{};
    /// Index into path_init_path_navigator_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathInitPathNavigatorCase path_init_path_navigator_cases[] = {
    {"keeps the held marks",
     {path_init_path_navigator_nav, 0},
     {path_init_path_navigator_units, 312},
     255u,
     {path_init_path_navigator_nav, 0},
     0,
     7},
    {"null unit",
     {path_init_path_navigator_nav, 0},
     {-1, 0},
     23u,
     {path_init_path_navigator_nav, 0},
     7,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathInitPathNavigatorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathInitPathNavigatorChange path_init_path_navigator_changes[] = {
    {path_init_path_navigator_nav, 0, 0x10},
    {path_init_path_navigator_nav, 1, 0xe3},
    {path_init_path_navigator_nav, 2, 0xa3},
    {path_init_path_navigator_nav, 8, 0x38},
    {path_init_path_navigator_nav, 9, 0x13},
    {path_init_path_navigator_nav, 11, 0x38},
    {path_init_path_navigator_nav, 276, 0xe8},
    {path_init_path_navigator_nav, 0, 0x10},
    {path_init_path_navigator_nav, 1, 0xe3},
    {path_init_path_navigator_nav, 2, 0xa3},
    {path_init_path_navigator_nav, 276, 0x08},
};
// End of reference cases hjnwnvgvtv.

// Reference cases, generated: set ppsqvwwsqz, 2 cases. Do not edit by hand.
enum PathStoreWaypointsBuffer : int8_t {
    path_store_waypoints_nav,
    path_store_waypoints_points,
    path_store_waypoints_units,
    path_store_waypoints_motion,
    path_store_waypoints_goal,
    path_store_waypoints_klass,
    path_store_waypoints_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathStoreWaypointsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathStoreWaypointsCase {
    const char* name{};
    PathStoreWaypointsRef self{};
    PathStoreWaypointsRef pairs{};
    int32_t count{};
    PathStoreWaypointsRef nav_goal{};
    PathStoreWaypointsRef nav_unit{};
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
    PathStoreWaypointsRef units_motion{};
    int32_t units_pos_x{};
    int32_t units_pos_y{};
    int32_t units_pos_z{};
    uint16_t units_heading{};
    PathStoreWaypointsRef units_defn{};
    PathStoreWaypointsRef units_seat{};
    uint32_t units_flag_tail{};
    int32_t motion_due{};
    PathStoreWaypointsRef goal_klass{};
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

inline constexpr PathStoreWaypointsCase path_store_waypoints_cases[] = {
    {"two points clear the hold",
     {path_store_waypoints_nav, 0},
     {path_store_waypoints_points, 0},
     2,
     {-1, 0},
     {path_store_waypoints_units, 312},
     0,
     0,
     0,
     0,
     0,
     0u,
     0u,
     1,
     2,
     3,
     4,
     {path_store_waypoints_motion, 0},
     0,
     0,
     0,
     0u,
     {-1, 0},
     {path_store_waypoints_seat, 0},
     0u,
     99,
     {-1, 0},
     14433040u,
     16171280u,
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     7,
     0,
     0},
    {"a reject marks the goal",
     {path_store_waypoints_nav, 0},
     {path_store_waypoints_points, 0},
     0,
     {path_store_waypoints_goal, 0},
     {path_store_waypoints_units, 312},
     0,
     0,
     0,
     0,
     3,
     0u,
     1u,
     0,
     0,
     0,
     0,
     {path_store_waypoints_motion, 0},
     0,
     0,
     0,
     0u,
     {-1, 0},
     {path_store_waypoints_seat, 0},
     0u,
     99,
     {path_store_waypoints_klass, 0},
     14433040u,
     16171280u,
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     7,
     2,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathStoreWaypointsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathStoreWaypointsChange path_store_waypoints_changes[] = {
    {path_store_waypoints_nav, 12, 0x01},
    {path_store_waypoints_nav, 14, 0x02},
    {path_store_waypoints_nav, 16, 0x03},
    {path_store_waypoints_nav, 18, 0x04},
    {path_store_waypoints_nav, 268, 0x02},
    {path_store_waypoints_nav, 276, 0x09},
    {path_store_waypoints_motion, 48, 0x00},
    {path_store_waypoints_nav, 276, 0x08},
    {path_store_waypoints_motion, 48, 0x00},
};

enum PathStoreWaypointsCalled : uint8_t { path_store_waypoints_calls_goal_virtual };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathStoreWaypointsCall {
    PathStoreWaypointsCalled called{};
    uint8_t argument_count{};
    PathStoreWaypointsRef arguments[2]{};
    PathStoreWaypointsRef result{};
};

inline constexpr PathStoreWaypointsCall path_store_waypoints_calls[] = {
    {path_store_waypoints_calls_goal_virtual,
     2,
     {{path_store_waypoints_goal, 0}, {path_store_waypoints_units, 312}},
     {-1, 0}},
    {path_store_waypoints_calls_goal_virtual,
     2,
     {{path_store_waypoints_goal, 0}, {-1, 512}},
     {-1, 0}},
};
// End of reference cases ppsqvwwsqz.

// Reference cases, generated: set trvpxhzkrh, 3 cases. Do not edit by hand.
enum PathNotePathActiveBuffer : int8_t {
    path_note_path_active_nav,
    path_note_path_active_units,
    path_note_path_active_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathNotePathActiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathNotePathActiveCase {
    const char* name{};
    PathNotePathActiveRef self{};
    int32_t active{};
    PathNotePathActiveRef nav_unit{};
    uint8_t nav_flags{};
    PathNotePathActiveRef units_seat{};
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

inline constexpr PathNotePathActiveCase path_note_path_active_cases[] = {
    {"engage clears the order bits",
     {path_note_path_active_nav, 0},
     1,
     {path_note_path_active_units, 312},
     0u,
     {path_note_path_active_seat, 0},
     2147483935u,
     3u,
     5,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     true,
     6,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     2},
    {"release drops the count",
     {path_note_path_active_nav, 0},
     0,
     {path_note_path_active_units, 312},
     2u,
     {path_note_path_active_seat, 0},
     0u,
     3u,
     5,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     true,
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     2,
     1},
    {"already counted",
     {path_note_path_active_nav, 0},
     1,
     {path_note_path_active_units, 312},
     2u,
     {path_note_path_active_seat, 0},
     7u,
     3u,
     5,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathNotePathActiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathNotePathActiveChange path_note_path_active_changes[] = {
    {path_note_path_active_nav, 276, 0x02},
    {path_note_path_active_units, 620, 0x10},
    {path_note_path_active_nav, 276, 0x00},
};
// End of reference cases trvpxhzkrh.

// Reference cases, generated: set npqywkkwzz, 3 cases. Do not edit by hand.
enum PathToggleNavBitBuffer : int8_t { path_toggle_nav_bit_nav };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathToggleNavBitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathToggleNavBitCase {
    const char* name{};
    PathToggleNavBitRef self{};
    int32_t held{};
    uint32_t nav_klass{};
    uint8_t nav_flags{};
    /// Index into path_toggle_nav_bit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathToggleNavBitCase path_toggle_nav_bit_cases[] = {
    {"sets the held mark", {path_toggle_nav_bit_nav, 0}, 1, 10740496u, 0u, 0, 1},
    {"clears the held mark", {path_toggle_nav_bit_nav, 0}, 0, 10740496u, 17u, 1, 1},
    {"already held", {path_toggle_nav_bit_nav, 0}, 1, 10740496u, 16u, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathToggleNavBitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathToggleNavBitChange path_toggle_nav_bit_changes[] = {
    {path_toggle_nav_bit_nav, 276, 0x18},
    {path_toggle_nav_bit_nav, 276, 0x09},
};
// End of reference cases npqywkkwzz.

// Reference cases, generated: set xmzynznyth, 2 cases. Do not edit by hand.
enum PathDropWaypointPrefixBuffer : int8_t { path_drop_waypoint_prefix_nav };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathDropWaypointPrefixRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathDropWaypointPrefixCase {
    const char* name{};
    PathDropWaypointPrefixRef self{};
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

inline constexpr PathDropWaypointPrefixCase path_drop_waypoint_prefix_cases[] = {
    {"a drop of zero", {path_drop_waypoint_prefix_nav, 0}, 0, 1, 10, 2, 20, 3, 30, 3, 1u, 0, 0},
    {"slides the next point down",
     {path_drop_waypoint_prefix_nav, 0},
     1,
     1,
     10,
     2,
     20,
     3,
     30,
     3,
     1u,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathDropWaypointPrefixChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathDropWaypointPrefixChange path_drop_waypoint_prefix_changes[] = {
    {path_drop_waypoint_prefix_nav, 12, 0x02},
    {path_drop_waypoint_prefix_nav, 14, 0x14},
    {path_drop_waypoint_prefix_nav, 16, 0x03},
    {path_drop_waypoint_prefix_nav, 18, 0x1e},
    {path_drop_waypoint_prefix_nav, 268, 0x02},
    {path_drop_waypoint_prefix_nav, 276, 0x09},
};
// End of reference cases xmzynznyth.

// Reference cases, generated: set jqkzxmtryj, 2 cases. Do not edit by hand.
enum PathExpandWaypointsBuffer : int8_t { path_expand_waypoints_nav, path_expand_waypoints_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathExpandWaypointsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathExpandWaypointsCase {
    const char* name{};
    PathExpandWaypointsRef self{};
    PathExpandWaypointsRef dest{};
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

inline constexpr PathExpandWaypointsCase path_expand_waypoints_cases[] = {
    {"one point",
     {path_expand_waypoints_nav, 0},
     {path_expand_waypoints_out, 0},
     1,
     2,
     -2,
     5,
     6,
     2,
     0,
     3},
    {"repeats the last point",
     {path_expand_waypoints_nav, 0},
     {path_expand_waypoints_out, 0},
     4,
     2,
     -2,
     5,
     6,
     2,
     3,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathExpandWaypointsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathExpandWaypointsChange path_expand_waypoints_changes[] = {
    {path_expand_waypoints_out, 2, 0x02},
    {path_expand_waypoints_out, 10, 0xfe},
    {path_expand_waypoints_out, 11, 0xff},
    {path_expand_waypoints_out, 2, 0x02},
    {path_expand_waypoints_out, 10, 0xfe},
    {path_expand_waypoints_out, 11, 0xff},
    {path_expand_waypoints_out, 14, 0x05},
    {path_expand_waypoints_out, 22, 0x06},
    {path_expand_waypoints_out, 26, 0x05},
    {path_expand_waypoints_out, 34, 0x06},
    {path_expand_waypoints_out, 38, 0x05},
    {path_expand_waypoints_out, 46, 0x06},
};
// End of reference cases jqkzxmtryj.

// Reference cases, generated: set jykxjsxngz, 3 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathPollPathGoalRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathPollPathGoalCase {
    const char* name{};
    PathPollPathGoalRef self{};
    PathPollPathGoalRef nav_goal{};
    PathPollPathGoalRef nav_unit{};
    int16_t nav_ax{};
    int16_t nav_az{};
    int16_t nav_gx{};
    int16_t nav_gz{};
    int32_t nav_point_count{};
    uint32_t nav_stamp{};
    uint8_t nav_flags{};
    PathPollPathGoalRef units_motion{};
    int32_t units_pos_x{};
    int32_t units_pos_y{};
    int32_t units_pos_z{};
    uint16_t units_heading{};
    PathPollPathGoalRef units_defn{};
    PathPollPathGoalRef units_seat{};
    uint32_t units_flag_tail{};
    int32_t motion_due{};
    uint16_t motion_flags{};
    int16_t defn_depth{};
    uint8_t defn_speed{};
    uint32_t defn_trait{};
    uint8_t seat_index{};
    PathPollPathGoalRef goal_klass{};
    uint32_t klass_accept{};
    uint32_t klass_finished{};
    uint32_t world_tick{};
    PathPollPathGoalRef game{};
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

inline constexpr PathPollPathGoalCase path_poll_path_goal_cases[] = {
    {"no goal returns",
     {path_poll_path_goal_nav, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0,
     0,
     0u,
     0u,
     {-1, 0},
     0,
     0,
     0,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0u,
     0u,
     0u,
     {-1, 0},
     14433040u,
     16171280u,
     0u,
     {path_poll_path_goal_world, 0},
     1u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     0},
    {"still waiting",
     {path_poll_path_goal_nav, 0},
     {path_poll_path_goal_goal, 0},
     {path_poll_path_goal_units, 312},
     0,
     0,
     7,
     3,
     2,
     1000u,
     0u,
     {path_poll_path_goal_motion, 0},
     0,
     0,
     0,
     0u,
     {path_poll_path_goal_defn, 0},
     {path_poll_path_goal_seat, 0},
     1u,
     0,
     0u,
     0,
     2u,
     0u,
     0u,
     {path_poll_path_goal_klass, 0},
     14433040u,
     16171280u,
     1071u,
     {path_poll_path_goal_world, 0},
     1u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     true,
     282475249u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     1},
    {"the wait ends",
     {path_poll_path_goal_nav, 0},
     {path_poll_path_goal_goal, 0},
     {path_poll_path_goal_units, 312},
     0,
     0,
     7,
     3,
     2,
     1000u,
     0u,
     {path_poll_path_goal_motion, 0},
     0,
     0,
     0,
     0u,
     {path_poll_path_goal_defn, 0},
     {path_poll_path_goal_seat, 0},
     1u,
     0,
     0u,
     0,
     2u,
     0u,
     0u,
     {path_poll_path_goal_klass, 0},
     14433040u,
     16171280u,
     1072u,
     {path_poll_path_goal_world, 0},
     1u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     true,
     282475249u,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     2,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathPollPathGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathPollPathGoalChange path_poll_path_goal_changes[] = {
    {path_poll_path_goal_nav, 276, 0x02},
    {path_poll_path_goal_units, 620, 0x00},
};

enum PathPollPathGoalCalled : uint8_t {
    path_poll_path_goal_calls_goal_virtual,
    path_poll_path_goal_calls_goal_done
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathPollPathGoalCall {
    PathPollPathGoalCalled called{};
    uint8_t argument_count{};
    PathPollPathGoalRef arguments[2]{};
    PathPollPathGoalRef result{};
};

inline constexpr PathPollPathGoalCall path_poll_path_goal_calls[] = {
    {path_poll_path_goal_calls_goal_virtual,
     2,
     {{path_poll_path_goal_goal, 0}, {path_poll_path_goal_units, 312}},
     {-1, 0}},
    {path_poll_path_goal_calls_goal_virtual,
     2,
     {{path_poll_path_goal_goal, 0}, {path_poll_path_goal_units, 312}},
     {-1, 0}},
};
// End of reference cases jykxjsxngz.

// Reference cases, generated: set vtyqzhwmwv, 2 cases. Do not edit by hand.
enum PathInitRemotePathBuffer : int8_t { path_init_remote_path_nav, path_init_remote_path_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathInitRemotePathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathInitRemotePathCase {
    const char* name{};
    PathInitRemotePathRef self{};
    PathInitRemotePathRef unit{};
    int16_t nav_px{};
    int32_t nav_count{};
    int32_t nav_spare{};
    int32_t nav_copied{};
    PathInitRemotePathRef result{};
    /// Index into path_init_remote_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathInitRemotePathCase path_init_remote_path_cases[] = {
    {"clears the three words",
     {path_init_remote_path_nav, 0},
     {path_init_remote_path_units, 312},
     8,
     9,
     9,
     9,
     {path_init_remote_path_nav, 0},
     0,
     9},
    {"null unit",
     {path_init_remote_path_nav, 0},
     {-1, 0},
     8,
     4,
     5,
     6,
     {path_init_remote_path_nav, 0},
     9,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathInitRemotePathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathInitRemotePathChange path_init_remote_path_changes[] = {
    {path_init_remote_path_nav, 0, 0x10},
    {path_init_remote_path_nav, 1, 0xd0},
    {path_init_remote_path_nav, 2, 0xdd},
    {path_init_remote_path_nav, 8, 0x38},
    {path_init_remote_path_nav, 9, 0x12},
    {path_init_remote_path_nav, 11, 0x38},
    {path_init_remote_path_nav, 24, 0x00},
    {path_init_remote_path_nav, 28, 0x00},
    {path_init_remote_path_nav, 32, 0x00},
    {path_init_remote_path_nav, 0, 0x10},
    {path_init_remote_path_nav, 1, 0xd0},
    {path_init_remote_path_nav, 2, 0xdd},
    {path_init_remote_path_nav, 24, 0x00},
    {path_init_remote_path_nav, 28, 0x00},
    {path_init_remote_path_nav, 32, 0x00},
};
// End of reference cases vtyqzhwmwv.

// Reference cases, generated: set zkyvykgvyr, 1 case. Do not edit by hand.
enum PathExpandRemotePointsBuffer : int8_t {
    path_expand_remote_points_nav,
    path_expand_remote_points_out
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathExpandRemotePointsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathExpandRemotePointsCase {
    const char* name{};
    PathExpandRemotePointsRef self{};
    PathExpandRemotePointsRef dest{};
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

inline constexpr PathExpandRemotePointsCase path_expand_remote_points_cases[] = {
    {"repeats the third point",
     {path_expand_remote_points_nav, 0},
     {path_expand_remote_points_out, 0},
     4,
     1,
     2,
     3,
     4,
     5,
     6,
     3,
     0,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathExpandRemotePointsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathExpandRemotePointsChange path_expand_remote_points_changes[] = {
    {path_expand_remote_points_out, 2, 0x01},
    {path_expand_remote_points_out, 10, 0x02},
    {path_expand_remote_points_out, 14, 0x03},
    {path_expand_remote_points_out, 22, 0x04},
    {path_expand_remote_points_out, 26, 0x05},
    {path_expand_remote_points_out, 34, 0x06},
    {path_expand_remote_points_out, 38, 0x05},
    {path_expand_remote_points_out, 46, 0x06},
};
// End of reference cases zkyvykgvyr.

// Reference cases, generated: set nkjxxkyjwr, 1 case. Do not edit by hand.
enum PathDropRemotePrefixBuffer : int8_t { path_drop_remote_prefix_nav };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathDropRemotePrefixRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathDropRemotePrefixCase {
    const char* name{};
    PathDropRemotePrefixRef self{};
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

inline constexpr PathDropRemotePrefixCase path_drop_remote_prefix_cases[] = {
    {"slides one point", {path_drop_remote_prefix_nav, 0}, 1, 1, 2, 3, 4, 5, 6, 3, 0, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathDropRemotePrefixChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathDropRemotePrefixChange path_drop_remote_prefix_changes[] = {
    {path_drop_remote_prefix_nav, 12, 0x03},
    {path_drop_remote_prefix_nav, 14, 0x04},
    {path_drop_remote_prefix_nav, 16, 0x05},
    {path_drop_remote_prefix_nav, 18, 0x06},
    {path_drop_remote_prefix_nav, 24, 0x02},
};
// End of reference cases nkjxxkyjwr.

// Reference cases, generated: set xrhqgrmtyv, 1 case. Do not edit by hand.
enum PathClearDwordBuffer : int8_t { path_clear_dword_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathClearDwordRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathClearDwordCase {
    const char* name{};
    uint32_t ignored{};
    PathClearDwordRef slot{};
    int32_t word_value{};
    /// Index into path_clear_dword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathClearDwordCase path_clear_dword_cases[] = {
    {"stores zero", 0u, {path_clear_dword_word, 0}, 7, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathClearDwordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathClearDwordChange path_clear_dword_changes[] = {
    {path_clear_dword_word, 0, 0x00},
};
// End of reference cases xrhqgrmtyv.

// Reference cases, generated: set tgwpkxzqvx, 1 case. Do not edit by hand.
enum PathCopyRemoteDwordBuffer : int8_t { path_copy_remote_dword_nav, path_copy_remote_dword_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCopyRemoteDwordRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathCopyRemoteDwordCase {
    const char* name{};
    PathCopyRemoteDwordRef self{};
    PathCopyRemoteDwordRef out{};
    int32_t nav_copied{};
    int32_t word_value{};
    /// Index into path_copy_remote_dword_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathCopyRemoteDwordCase path_copy_remote_dword_cases[] = {
    {"copies the word",
     {path_copy_remote_dword_nav, 0},
     {path_copy_remote_dword_word, 0},
     44,
     1,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathCopyRemoteDwordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathCopyRemoteDwordChange path_copy_remote_dword_changes[] = {
    {path_copy_remote_dword_word, 0, 0x2c},
};
// End of reference cases tgwpkxzqvx.

// Reference cases, generated: set rhwknhyjst, 2 cases. Do not edit by hand.
enum PathInitVtolNavigatorBuffer : int8_t {
    path_init_vtol_navigator_nav,
    path_init_vtol_navigator_units
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathInitVtolNavigatorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathInitVtolNavigatorCase {
    const char* name{};
    PathInitVtolNavigatorRef self{};
    PathInitVtolNavigatorRef unit{};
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
    PathInitVtolNavigatorRef result{};
    /// Index into path_init_vtol_navigator_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathInitVtolNavigatorCase path_init_vtol_navigator_cases[] = {
    {"null unit leaves the pose",
     {path_init_vtol_navigator_nav, 0},
     {-1, 0},
     5,
     0,
     0,
     6,
     0,
     0,
     9u,
     0,
     0,
     0,
     0u,
     {path_init_vtol_navigator_nav, 0},
     0,
     3},
    {"copies the unit",
     {path_init_vtol_navigator_nav, 0},
     {path_init_vtol_navigator_units, 312},
     5,
     0,
     0,
     6,
     7,
     8,
     9u,
     11,
     22,
     33,
     43981u,
     {path_init_vtol_navigator_nav, 0},
     3,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathInitVtolNavigatorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathInitVtolNavigatorChange path_init_vtol_navigator_changes[] = {
    {path_init_vtol_navigator_nav, 0, 0x10},
    {path_init_vtol_navigator_nav, 1, 0x0e},
    {path_init_vtol_navigator_nav, 2, 0x91},
    {path_init_vtol_navigator_nav, 0, 0x10},
    {path_init_vtol_navigator_nav, 1, 0x0e},
    {path_init_vtol_navigator_nav, 2, 0x91},
    {path_init_vtol_navigator_nav, 8, 0x38},
    {path_init_vtol_navigator_nav, 9, 0x12},
    {path_init_vtol_navigator_nav, 11, 0x38},
    {path_init_vtol_navigator_nav, 12, 0x0b},
    {path_init_vtol_navigator_nav, 16, 0x16},
    {path_init_vtol_navigator_nav, 20, 0x21},
    {path_init_vtol_navigator_nav, 24, 0x00},
    {path_init_vtol_navigator_nav, 28, 0x00},
    {path_init_vtol_navigator_nav, 32, 0x00},
    {path_init_vtol_navigator_nav, 36, 0xcd},
    {path_init_vtol_navigator_nav, 37, 0xab},
};
// End of reference cases rhwknhyjst.

// Reference cases, generated: set zgwzszxptz, 1 case. Do not edit by hand.
enum PathCopyVtolPoseBuffer : int8_t {
    path_copy_vtol_pose_nav,
    path_copy_vtol_pose_position,
    path_copy_vtol_pose_next,
    path_copy_vtol_pose_heading
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathCopyVtolPoseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathCopyVtolPoseCase {
    const char* name{};
    PathCopyVtolPoseRef self{};
    PathCopyVtolPoseRef pos_out{};
    PathCopyVtolPoseRef next_out{};
    PathCopyVtolPoseRef head_out{};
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

inline constexpr PathCopyVtolPoseCase path_copy_vtol_pose_cases[] = {
    {"copies the pose",
     {path_copy_vtol_pose_nav, 0},
     {path_copy_vtol_pose_position, 0},
     {path_copy_vtol_pose_next, 0},
     {path_copy_vtol_pose_heading, 0},
     11,
     22,
     33,
     70,
     80,
     90,
     43981u,
     0,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathCopyVtolPoseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathCopyVtolPoseChange path_copy_vtol_pose_changes[] = {
    {path_copy_vtol_pose_position, 0, 0x0b},
    {path_copy_vtol_pose_position, 4, 0x16},
    {path_copy_vtol_pose_position, 8, 0x21},
    {path_copy_vtol_pose_next, 0, 0x46},
    {path_copy_vtol_pose_next, 4, 0x50},
    {path_copy_vtol_pose_next, 8, 0x5a},
    {path_copy_vtol_pose_heading, 0, 0xcd},
    {path_copy_vtol_pose_heading, 1, 0xab},
};
// End of reference cases zgwzszxptz.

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
// Reference cases, generated: set pnwrkvygsg, 2 cases. Do not edit by hand.
enum ReleaseGroundPathBuffer : int8_t { release_ground_path_game, release_ground_path_service, release_ground_path_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseGroundPathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseGroundPathCase {
    const char* name{};
    ReleaseGroundPathRef self{};
    ReleaseGroundPathRef game_search{};
    uint32_t nav_kind{};
    uint8_t nav_flags{};
    ReleaseGroundPathRef current{};
    /// Index into release_ground_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_ground_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseGroundPathCase release_ground_path_cases[] = {
    {"counted", {release_ground_path_nav, 0}, {release_ground_path_service, 0}, 10740496u, 10u, {release_ground_path_game, 0}, 0, 2, 0, 2},
    {"idle", {release_ground_path_nav, 0}, {release_ground_path_service, 0}, 10740496u, 8u, {release_ground_path_game, 0}, 2, 2, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseGroundPathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReleaseGroundPathChange release_ground_path_changes[] = {
    {release_ground_path_nav, 1, 0x43},
    {release_ground_path_nav, 2, 0xea},
    {release_ground_path_nav, 1, 0x43},
    {release_ground_path_nav, 2, 0xea},
};
enum ReleaseGroundPathCalled : uint8_t { release_ground_path_calls_release, release_ground_path_calls_active };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseGroundPathCall {
    ReleaseGroundPathCalled called{};
    uint8_t argument_count{};
    ReleaseGroundPathRef arguments[2]{};
    ReleaseGroundPathRef result{};
};
inline constexpr ReleaseGroundPathCall release_ground_path_calls[] = {
    {release_ground_path_calls_release, 2, {{release_ground_path_service, 0}, {release_ground_path_nav, 0}}, {-1, 0}},
    {release_ground_path_calls_active, 2, {{release_ground_path_nav, 0}, {-1, 0}}, {-1, 0}},
    {release_ground_path_calls_release, 2, {{release_ground_path_service, 0}, {release_ground_path_nav, 0}}, {-1, 0}},
    {release_ground_path_calls_active, 2, {{release_ground_path_nav, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pnwrkvygsg.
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
// Reference cases, generated: set gywsqgsgqv, 12 cases. Do not edit by hand.
enum PathQueryBuffer : int8_t { path_query_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathQueryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathQueryCase {
    const char* name{};
    PathQueryRef self{};
    uint8_t nav_flags{};
    uint32_t result{};
};
inline constexpr PathQueryCase path_query_cases[] = {
    {"bits-00", {path_query_nav, 0}, 0u, 0u},
    {"bits-01", {path_query_nav, 0}, 1u, 1u},
    {"bits-02", {path_query_nav, 0}, 2u, 0u},
    {"bits-03", {path_query_nav, 0}, 3u, 1u},
    {"bits-08", {path_query_nav, 0}, 8u, 0u},
    {"bits-09", {path_query_nav, 0}, 9u, 1u},
    {"bits-10", {path_query_nav, 0}, 16u, 0u},
    {"bits-20", {path_query_nav, 0}, 32u, 0u},
    {"bits-40", {path_query_nav, 0}, 64u, 0u},
    {"bits-80", {path_query_nav, 0}, 128u, 0u},
    {"bits-fe", {path_query_nav, 0}, 254u, 0u},
    {"bits-ff", {path_query_nav, 0}, 255u, 1u},
};
// End of reference cases gywsqgsgqv.

// Reference cases, generated: set njxxhhkrwz, 12 cases. Do not edit by hand.
enum PathHeldBuffer : int8_t { path_held_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathHeldRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathHeldCase {
    const char* name{};
    PathHeldRef self{};
    uint8_t nav_flags{};
    uint32_t result{};
};
inline constexpr PathHeldCase path_held_cases[] = {
    {"bits-00", {path_held_nav, 0}, 0u, 0u},
    {"bits-01", {path_held_nav, 0}, 1u, 0u},
    {"bits-02", {path_held_nav, 0}, 2u, 0u},
    {"bits-03", {path_held_nav, 0}, 3u, 0u},
    {"bits-08", {path_held_nav, 0}, 8u, 0u},
    {"bits-09", {path_held_nav, 0}, 9u, 0u},
    {"bits-10", {path_held_nav, 0}, 16u, 1u},
    {"bits-20", {path_held_nav, 0}, 32u, 0u},
    {"bits-40", {path_held_nav, 0}, 64u, 0u},
    {"bits-80", {path_held_nav, 0}, 128u, 0u},
    {"bits-fe", {path_held_nav, 0}, 254u, 1u},
    {"bits-ff", {path_held_nav, 0}, 255u, 1u},
};
// End of reference cases njxxhhkrwz.

// clang-format on

// clang-format off
// Reference cases, generated: set qxytknyvvz, 10 cases. Do not edit by hand.
enum FaceHeadingBuffer : int8_t { face_heading_motion, face_heading_nav, face_heading_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FaceHeadingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FaceHeadingCase {
    const char* name{};
    FaceHeadingRef self{};
    uint32_t wanted{};
    FaceHeadingRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    FaceHeadingRef nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    /// Index into face_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr FaceHeadingCase face_heading_cases[] = {
    {"heading-0", {face_heading_motion, 0}, 0u, {face_heading_nav, 0}, 0, 0u, {face_heading_table, 0}, 0u, 10251536u, 0, 2},
    {"heading-1", {face_heading_motion, 0}, 5u, {face_heading_nav, 0}, 4, 0u, {face_heading_table, 0}, 1u, 10251536u, 2, 3},
    {"heading-2", {face_heading_motion, 0}, 1u, {face_heading_nav, 0}, 1, 16u, {face_heading_table, 0}, 0u, 10251536u, 5, 0},
    {"heading-3", {face_heading_motion, 0}, 2u, {face_heading_nav, 0}, 1, 16u, {face_heading_table, 0}, 2u, 10251536u, 5, 2},
    {"heading-4", {face_heading_motion, 0}, 32768u, {face_heading_nav, 0}, (-32767 - 1), 65535u, {face_heading_table, 0}, 255u, 10251536u, 7, 0},
    {"heading-5", {face_heading_motion, 0}, 65535u, {face_heading_nav, 0}, 32767, 65535u, {face_heading_table, 0}, 16u, 10251536u, 7, 2},
    {"heading-6", {face_heading_motion, 0}, 0u, {face_heading_nav, 0}, -1, 65519u, {face_heading_table, 0}, 64u, 10251536u, 9, 4},
    {"heading-7", {face_heading_motion, 0}, 65536u, {face_heading_nav, 0}, 0, 16u, {face_heading_table, 0}, 128u, 10251536u, 13, 0},
    {"heading-8", {face_heading_motion, 0}, 32769u, {face_heading_nav, 0}, 42, 16u, {face_heading_table, 0}, 0u, 10251536u, 13, 3},
    {"heading-9", {face_heading_motion, 0}, 32767u, {face_heading_nav, 0}, -12, 32768u, {face_heading_table, 0}, 8u, 10251536u, 16, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FaceHeadingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FaceHeadingChange face_heading_changes[] = {
    {face_heading_motion, 54, 0x10},
    {face_heading_nav, 276, 0x08},
    {face_heading_motion, 52, 0x05},
    {face_heading_motion, 54, 0x10},
    {face_heading_nav, 276, 0x09},
    {face_heading_motion, 52, 0x02},
    {face_heading_nav, 276, 0x0a},
    {face_heading_motion, 53, 0xff},
    {face_heading_nav, 276, 0x18},
    {face_heading_motion, 52, 0x00},
    {face_heading_motion, 53, 0x00},
    {face_heading_motion, 54, 0xff},
    {face_heading_nav, 276, 0x48},
    {face_heading_motion, 52, 0x01},
    {face_heading_motion, 53, 0x80},
    {face_heading_nav, 276, 0x08},
    {face_heading_motion, 52, 0xff},
    {face_heading_motion, 53, 0x7f},
    {face_heading_motion, 54, 0x10},
};
// End of reference cases qxytknyvvz.

// Reference cases, generated: set pqnhvkyqnx, 10 cases. Do not edit by hand.
enum ReleaseHeadingBuffer : int8_t { release_heading_motion, release_heading_nav, release_heading_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseHeadingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseHeadingCase {
    const char* name{};
    ReleaseHeadingRef self{};
    ReleaseHeadingRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    ReleaseHeadingRef nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    /// Index into release_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ReleaseHeadingCase release_heading_cases[] = {
    {"heading-0", {release_heading_motion, 0}, {release_heading_nav, 0}, 0, 0u, {release_heading_table, 0}, 0u, 10251536u, 0, 0},
    {"heading-1", {release_heading_motion, 0}, {release_heading_nav, 0}, 4, 0u, {release_heading_table, 0}, 1u, 10251536u, 0, 0},
    {"heading-2", {release_heading_motion, 0}, {release_heading_nav, 0}, 1, 16u, {release_heading_table, 0}, 0u, 10251536u, 0, 2},
    {"heading-3", {release_heading_motion, 0}, {release_heading_nav, 0}, 1, 16u, {release_heading_table, 0}, 2u, 10251536u, 2, 2},
    {"heading-4", {release_heading_motion, 0}, {release_heading_nav, 0}, (-32767 - 1), 65535u, {release_heading_table, 0}, 255u, 10251536u, 4, 1},
    {"heading-5", {release_heading_motion, 0}, {release_heading_nav, 0}, 32767, 65535u, {release_heading_table, 0}, 16u, 10251536u, 5, 2},
    {"heading-6", {release_heading_motion, 0}, {release_heading_nav, 0}, -1, 65519u, {release_heading_table, 0}, 64u, 10251536u, 7, 0},
    {"heading-7", {release_heading_motion, 0}, {release_heading_nav, 0}, 0, 16u, {release_heading_table, 0}, 128u, 10251536u, 7, 2},
    {"heading-8", {release_heading_motion, 0}, {release_heading_nav, 0}, 42, 16u, {release_heading_table, 0}, 0u, 10251536u, 9, 2},
    {"heading-9", {release_heading_motion, 0}, {release_heading_nav, 0}, -12, 32768u, {release_heading_table, 0}, 8u, 10251536u, 11, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseHeadingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReleaseHeadingChange release_heading_changes[] = {
    {release_heading_motion, 54, 0x00},
    {release_heading_nav, 276, 0x08},
    {release_heading_motion, 54, 0x00},
    {release_heading_nav, 276, 0x0a},
    {release_heading_motion, 54, 0xef},
    {release_heading_motion, 54, 0xef},
    {release_heading_nav, 276, 0x18},
    {release_heading_motion, 54, 0x00},
    {release_heading_nav, 276, 0x88},
    {release_heading_motion, 54, 0x00},
    {release_heading_nav, 276, 0x08},
};
// End of reference cases pqnhvkyqnx.

// Reference cases, generated: set yvjxhwstgt, 10 cases. Do not edit by hand.
enum FlyFaceBuffer : int8_t { fly_face_motion, fly_face_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyFaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlyFaceCase {
    const char* name{};
    FlyFaceRef self{};
    uint32_t wanted{};
    FlyFaceRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint8_t nav_flags{};
    /// Index into fly_face_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr FlyFaceCase fly_face_cases[] = {
    {"heading-0", {fly_face_motion, 0}, 0u, {fly_face_nav, 0}, 0, 0u, 0u, 0, 1},
    {"heading-1", {fly_face_motion, 0}, 5u, {fly_face_nav, 0}, 4, 0u, 1u, 1, 2},
    {"heading-2", {fly_face_motion, 0}, 1u, {fly_face_nav, 0}, 1, 16u, 0u, 3, 0},
    {"heading-3", {fly_face_motion, 0}, 2u, {fly_face_nav, 0}, 1, 16u, 2u, 3, 1},
    {"heading-4", {fly_face_motion, 0}, 32768u, {fly_face_nav, 0}, (-32767 - 1), 65535u, 255u, 4, 0},
    {"heading-5", {fly_face_motion, 0}, 65535u, {fly_face_nav, 0}, 32767, 65535u, 16u, 4, 1},
    {"heading-6", {fly_face_motion, 0}, 0u, {fly_face_nav, 0}, -1, 65519u, 64u, 5, 3},
    {"heading-7", {fly_face_motion, 0}, 65536u, {fly_face_nav, 0}, 0, 16u, 128u, 8, 0},
    {"heading-8", {fly_face_motion, 0}, 32769u, {fly_face_nav, 0}, 42, 16u, 0u, 8, 2},
    {"heading-9", {fly_face_motion, 0}, 32767u, {fly_face_nav, 0}, -12, 32768u, 8u, 10, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyFaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlyFaceChange fly_face_changes[] = {
    {fly_face_motion, 54, 0x10},
    {fly_face_motion, 52, 0x05},
    {fly_face_motion, 54, 0x10},
    {fly_face_motion, 52, 0x02},
    {fly_face_motion, 53, 0xff},
    {fly_face_motion, 52, 0x00},
    {fly_face_motion, 53, 0x00},
    {fly_face_motion, 54, 0xff},
    {fly_face_motion, 52, 0x01},
    {fly_face_motion, 53, 0x80},
    {fly_face_motion, 52, 0xff},
    {fly_face_motion, 53, 0x7f},
    {fly_face_motion, 54, 0x10},
};
// End of reference cases yvjxhwstgt.

// Reference cases, generated: set kztwthwptp, 10 cases. Do not edit by hand.
enum FlyReleaseBuffer : int8_t { fly_release_motion, fly_release_nav };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlyReleaseCase {
    const char* name{};
    FlyReleaseRef self{};
    FlyReleaseRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint8_t nav_flags{};
    /// Index into fly_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr FlyReleaseCase fly_release_cases[] = {
    {"heading-0", {fly_release_motion, 0}, {fly_release_nav, 0}, 0, 0u, 0u, 0, 0},
    {"heading-1", {fly_release_motion, 0}, {fly_release_nav, 0}, 4, 0u, 1u, 0, 0},
    {"heading-2", {fly_release_motion, 0}, {fly_release_nav, 0}, 1, 16u, 0u, 0, 1},
    {"heading-3", {fly_release_motion, 0}, {fly_release_nav, 0}, 1, 16u, 2u, 1, 1},
    {"heading-4", {fly_release_motion, 0}, {fly_release_nav, 0}, (-32767 - 1), 65535u, 255u, 2, 1},
    {"heading-5", {fly_release_motion, 0}, {fly_release_nav, 0}, 32767, 65535u, 16u, 3, 1},
    {"heading-6", {fly_release_motion, 0}, {fly_release_nav, 0}, -1, 65519u, 64u, 4, 0},
    {"heading-7", {fly_release_motion, 0}, {fly_release_nav, 0}, 0, 16u, 128u, 4, 1},
    {"heading-8", {fly_release_motion, 0}, {fly_release_nav, 0}, 42, 16u, 0u, 5, 1},
    {"heading-9", {fly_release_motion, 0}, {fly_release_nav, 0}, -12, 32768u, 8u, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlyReleaseChange fly_release_changes[] = {
    {fly_release_motion, 54, 0x00},
    {fly_release_motion, 54, 0x00},
    {fly_release_motion, 54, 0xef},
    {fly_release_motion, 54, 0xef},
    {fly_release_motion, 54, 0x00},
    {fly_release_motion, 54, 0x00},
};
// End of reference cases kztwthwptp.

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
// Reference cases, generated: set xnsjzhzmtj, 11 cases. Do not edit by hand.
enum RemoteStepBuffer : int8_t { remote_step_path, remote_step_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoteStepCase {
    const char* name{};
    RemoteStepRef nav{};
    RemoteStepRef path_kind{};
    RemoteStepRef path_unit{};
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
inline constexpr RemoteStepCase remote_step_cases[] = {
    {"negative", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 0, 0, 70, 99, -1, -1, 123, 65000, 0, 0},
    {"empty", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 0, 0, 70, 99, 0, 0, 123, 65000, 0, 0},
    {"single", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 0, 0, 70, 99, 1, 1, 123, 65000, 0, 0},
    {"near", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 22, 13, 70, 99, 2, 2, 1441915, 916968, 0, 3},
    {"radius", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 25, 17, 70, 99, 3, 9, 1441915, 916968, 3, 5},
    {"outside", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 27, 14, 70, 99, 3, -42, 1441915, 916968, 8, 0},
    {"axial", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, -7, -14, 70, 99, 2, 4, -458629, -524824, 8, 5},
    {"further", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, -7, -15, 70, 99, 2, -99, -458629, -524824, 13, 0},
    {"x alone", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 16, 10, 70, 99, 3, 32767, 655483, 720360, 13, 0},
    {"signed wrap", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 32767, 32767, 70, 99, 3, (-2147483647 - 1), -2147483525, -2147418648, 13, 9},
    {"third close", {remote_step_path, 0}, {-1, 14536720}, {remote_step_unit, 0}, 11, 23, 70, 123, 70, 99, 3, 2147483647, 4587643, 6553064, 22, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoteStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemoteStepChange remote_step_changes[] = {
    {remote_step_path, 12, 0x16},
    {remote_step_path, 14, 0x0d},
    {remote_step_path, 24, 0x01},
    {remote_step_path, 12, 0x19},
    {remote_step_path, 14, 0x11},
    {remote_step_path, 16, 0x46},
    {remote_step_path, 18, 0x63},
    {remote_step_path, 24, 0x02},
    {remote_step_path, 12, 0xf9},
    {remote_step_path, 13, 0xff},
    {remote_step_path, 14, 0xf2},
    {remote_step_path, 15, 0xff},
    {remote_step_path, 24, 0x01},
    {remote_step_path, 12, 0xff},
    {remote_step_path, 13, 0x7f},
    {remote_step_path, 14, 0xff},
    {remote_step_path, 15, 0x7f},
    {remote_step_path, 16, 0x46},
    {remote_step_path, 17, 0x00},
    {remote_step_path, 18, 0x63},
    {remote_step_path, 19, 0x00},
    {remote_step_path, 24, 0x02},
};
// End of reference cases xnsjzhzmtj.
// Reference cases, generated: set tmvzsjsqrr, 11 cases. Do not edit by hand.
enum RemoteReadyBuffer : int8_t { remote_ready_path, remote_ready_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteReadyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoteReadyCase {
    const char* name{};
    RemoteReadyRef nav{};
    RemoteReadyRef path_kind{};
    RemoteReadyRef path_unit{};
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
inline constexpr RemoteReadyCase remote_ready_cases[] = {
    {"negative", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 0, 0, 70, 99, -1, -1, 123, 65000, 0u},
    {"empty", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 0, 0, 70, 99, 0, 0, 123, 65000, 0u},
    {"single", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 0, 0, 70, 99, 1, 1, 123, 65000, 0u},
    {"near", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 22, 13, 70, 99, 2, 2, 1441915, 916968, 1u},
    {"radius", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 25, 17, 70, 99, 3, 9, 1441915, 916968, 1u},
    {"outside", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 27, 14, 70, 99, 3, -42, 1441915, 916968, 1u},
    {"axial", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, -7, -14, 70, 99, 2, 4, -458629, -524824, 1u},
    {"further", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, -7, -15, 70, 99, 2, -99, -458629, -524824, 1u},
    {"x alone", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 16, 10, 70, 99, 3, 32767, 655483, 720360, 1u},
    {"signed wrap", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 32767, 32767, 70, 99, 3, (-2147483647 - 1), -2147483525, -2147418648, 1u},
    {"third close", {remote_ready_path, 0}, {-1, 14536720}, {remote_ready_unit, 0}, 11, 23, 70, 123, 70, 99, 3, 2147483647, 4587643, 6553064, 1u},
};
// End of reference cases tmvzsjsqrr.
// Reference cases, generated: set kvnmygqhsn, 11 cases. Do not edit by hand.
enum RemoteExtraBuffer : int8_t { remote_extra_path, remote_extra_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteExtraRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoteExtraCase {
    const char* name{};
    RemoteExtraRef nav{};
    RemoteExtraRef path_kind{};
    RemoteExtraRef path_unit{};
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
inline constexpr RemoteExtraCase remote_extra_cases[] = {
    {"negative", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 0, 0, 70, 99, -1, -1, 123, 65000, -1},
    {"empty", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 0, 0, 70, 99, 0, 0, 123, 65000, 0},
    {"single", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 0, 0, 70, 99, 1, 1, 123, 65000, 1},
    {"near", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 22, 13, 70, 99, 2, 2, 1441915, 916968, 2},
    {"radius", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 25, 17, 70, 99, 3, 9, 1441915, 916968, 9},
    {"outside", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 27, 14, 70, 99, 3, -42, 1441915, 916968, -42},
    {"axial", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, -7, -14, 70, 99, 2, 4, -458629, -524824, 4},
    {"further", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, -7, -15, 70, 99, 2, -99, -458629, -524824, -99},
    {"x alone", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 16, 10, 70, 99, 3, 32767, 655483, 720360, 32767},
    {"signed wrap", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 32767, 32767, 70, 99, 3, (-2147483647 - 1), -2147483525, -2147418648, (-2147483647 - 1)},
    {"third close", {remote_extra_path, 0}, {-1, 14536720}, {remote_extra_unit, 0}, 11, 23, 70, 123, 70, 99, 3, 2147483647, 4587643, 6553064, 2147483647},
};
// End of reference cases kvnmygqhsn.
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

// Reference cases, generated: set wmhgsvkkzg, 9 cases. Do not edit by hand.
enum PathClaimSearchBuffer : int8_t { path_claim_search_nav, path_claim_search_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathClaimSearchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathClaimSearchCase {
    PathClaimSearchRef path{};
    uint32_t nav_stamp{};
    uint8_t nav_flags{};
    uint32_t game_tick{};
    PathClaimSearchRef game_ptr{};
    PathClaimSearchRef result{};
    /// Index into path_claim_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathClaimSearchCase path_claim_search_cases[] = {
    {{path_claim_search_nav, 0}, 10u, 0u, 25u, {path_claim_search_game, 0}, {-1, 0}, 0, 0},
    {{path_claim_search_nav, 0}, 10u, 1u, 25u, {path_claim_search_game, 0}, {-1, 0}, 0, 0},
    {{path_claim_search_nav, 0}, 10u, 2u, 24u, {path_claim_search_game, 0}, {-1, 0}, 0, 0},
    {{path_claim_search_nav, 0},
     10u,
     2u,
     25u,
     {path_claim_search_game, 0},
     {path_claim_search_nav, 0},
     0,
     1},
    {{path_claim_search_nav, 0},
     10u,
     255u,
     26u,
     {path_claim_search_game, 0},
     {path_claim_search_nav, 0},
     1,
     1},
    {{path_claim_search_nav, 0}, 10u, 253u, 26u, {path_claim_search_game, 0}, {-1, 0}, 2, 0},
    {{path_claim_search_nav, 0}, 4294967288u, 2u, 6u, {path_claim_search_game, 0}, {-1, 0}, 2, 0},
    {{path_claim_search_nav, 0},
     4294967288u,
     2u,
     7u,
     {path_claim_search_game, 0},
     {path_claim_search_nav, 0},
     2,
     4},
    {{path_claim_search_nav, 0},
     10u,
     2u,
     4294967295u,
     {path_claim_search_game, 0},
     {path_claim_search_nav, 0},
     6,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathClaimSearchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathClaimSearchChange path_claim_search_changes[] = {
    {path_claim_search_nav, 272, 0x19},
    {path_claim_search_nav, 272, 0x1a},
    {path_claim_search_nav, 272, 0x07},
    {path_claim_search_nav, 273, 0x00},
    {path_claim_search_nav, 274, 0x00},
    {path_claim_search_nav, 275, 0x00},
    {path_claim_search_nav, 272, 0xff},
    {path_claim_search_nav, 273, 0xff},
    {path_claim_search_nav, 274, 0xff},
    {path_claim_search_nav, 275, 0xff},
};
// End of reference cases wmhgsvkkzg.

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
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

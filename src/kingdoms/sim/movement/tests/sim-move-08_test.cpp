// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Heading a flying goal asks for, and whether the unit has reached it.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/vtol_goal.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::VtolGoal;
using oa::kingdoms::sim::movement::VtolGoalHooks;
using oa::kingdoms::sim::movement::sim_pick_goal_heading;
using oa::kingdoms::sim::movement::sim_unit_reaches_goal;

// Reference cases, generated: set shjgjrjqsr, 10 cases. Do not edit by hand.
enum KeepVtolGoalBuffer : int8_t { keep_vtol_goal_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeepVtolGoalRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KeepVtolGoalCase {
    KeepVtolGoalRef self{};
    uint16_t goal_flags{};
    KeepVtolGoalRef goal_target{};
    uint32_t result{};
};

inline constexpr KeepVtolGoalCase keep_vtol_goal_cases[] = {
    {{keep_vtol_goal_goal, 0}, 0u, {-1, 0}, 0u},
    {{keep_vtol_goal_goal, 0}, 1u, {-1, 0}, 0u},
    {{keep_vtol_goal_goal, 0}, 0u, {-1, 1}, 0u},
    {{keep_vtol_goal_goal, 0}, 1u, {-1, 1}, 1u},
    {{keep_vtol_goal_goal, 0}, 2u, {-1, 1}, 0u},
    {{keep_vtol_goal_goal, 0}, 65534u, {-1, 4294967295}, 0u},
    {{keep_vtol_goal_goal, 0}, 65535u, {-1, 0}, 0u},
    {{keep_vtol_goal_goal, 0}, 129u, {-1, 2147483648}, 1u},
    {{keep_vtol_goal_goal, 0}, 17u, {-1, 65536}, 1u},
    {{keep_vtol_goal_goal, 0}, 256u, {-1, 256}, 0u},
};
// End of reference cases shjgjrjqsr.

void check_goal_retention() {
    for (const auto& item : keep_vtol_goal_cases) {
        VtolGoal goal{};
        goal.flags = item.goal_flags;
        goal.target = static_cast<uint32_t>(item.goal_target.offset);
        const auto keep = oa::kingdoms::sim::movement::path_keep_vtol_goal(goal);
        OA_CHECK(keep == static_cast<int32_t>(item.result));
    }
}

struct PointCall {
    WorldPoint point{};
    int calls = 0;
    const VtolGoal* goal = nullptr;
};

struct HeadingCall {
    WorldPoint sweet{};
    int sweet_calls = 0;
    const KingdomsUnit* target = nullptr;
};

void write_point(void* context, const VtolGoal& goal, WorldPoint& out) {
    auto* call = static_cast<PointCall*>(context);
    call->calls += 1;
    call->goal = &goal;
    out = call->point;
}

void write_sweet(void* context, const KingdomsUnit& target, WorldPoint& out) {
    auto* call = static_cast<HeadingCall*>(context);
    call->sweet_calls += 1;
    call->target = &target;
    out = call->sweet;
}

VtolGoalHooks point_hooks(PointCall& call) {
    VtolGoalHooks hooks{};
    hooks.context = &call;
    hooks.goal_point = write_point;
    return hooks;
}

VtolGoalHooks heading_hooks(HeadingCall& call) {
    VtolGoalHooks hooks{};
    hooks.context = &call;
    hooks.sweet_spot = write_sweet;
    return hooks;
}

void check_layout() {
    OA_CHECK(offsetof(VtolGoal, flags) == 8);
    OA_CHECK(offsetof(VtolGoal, arrive_radius) == 10);
    OA_CHECK(offsetof(VtolGoal, stored_heading) == 14);
    OA_CHECK(offsetof(VtolGoal, unit) == 18);
    OA_CHECK(offsetof(VtolGoal, block_after_unit) == 22);
    OA_CHECK(offsetof(VtolGoal, target) == 26);
    OA_CHECK(offsetof(VtolGoal, link_rest) == 0x1e);
    OA_CHECK(offsetof(VtolGoal, position_x) == 0x26);
    OA_CHECK(offsetof(VtolGoal, stand_off) == 0x32);
    OA_CHECK(sizeof(VtolGoal) == 0x36);
    OA_CHECK(offsetof(WorldPoint, x) == 0);
    OA_CHECK(offsetof(WorldPoint, y) == 4);
    OA_CHECK(offsetof(WorldPoint, z) == 8);
    OA_CHECK(sizeof(WorldPoint) == 12);
}

void expect_heading(
    uint16_t flags, uint16_t stored, uint16_t target_heading, uint16_t want, int32_t result
) {
    KingdomsUnit mover{};
    KingdomsUnit target{};
    target.heading = target_heading;
    VtolGoal goal{};
    goal.flags = flags;
    goal.stored_heading = stored;
    goal.unit = 1;
    goal.target = 2;
    HeadingCall call{};
    uint16_t heading = 0xbeef;
    const int32_t got = sim_pick_goal_heading(goal, &mover, &target, heading, heading_hooks(call));
    OA_CHECK(got == result);
    OA_CHECK(heading == want);
    OA_CHECK(call.sweet_calls == 0);
}

void check_stored_and_target_headings() {
    expect_heading(0, 0x1234, 0x2222, 0xbeef, 0);
    expect_heading(0x0040, 0x1234, 0x2222, 0x1234, 1);
    expect_heading(0x0080, 0x1234, 0x2222, 0x2222, 1);
    expect_heading(0x00c0, 0x1111, 0x2222, 0x1111, 1);
    expect_heading(0x0004, 0x1234, 0x3333, 0x3333, 1);
    expect_heading(0x0044, 0x1111, 0x3333, 0x1111, 1);
    expect_heading(0x0001, 0x1234, 0x2222, 0xbeef, 0);
    expect_heading(0x0002, 0x1234, 0x2222, 0xbeef, 0);
    expect_heading(0x0140, 0x4321, 0x2222, 0x4321, 1);

    VtolGoal goal{};
    goal.flags = 0x00c0;
    goal.stored_heading = 0x1111;
    HeadingCall call{};
    uint16_t heading = 0xbeef;
    KingdomsUnit target{};
    OA_CHECK(sim_pick_goal_heading(goal, nullptr, &target, heading, heading_hooks(call)) == 1);
    OA_CHECK(heading == 0x1111);
    goal.flags = 0x0082;
    OA_CHECK(sim_pick_goal_heading(goal, nullptr, &target, heading, heading_hooks(call)) == 0);
    OA_CHECK(heading == 0x1111);
    OA_CHECK(call.sweet_calls == 0);

    goal.flags = 0x00c0;
    goal.target = 2;
    OA_CHECK(sim_pick_goal_heading(goal, nullptr, nullptr, heading, heading_hooks(call)) == 1);
    OA_CHECK(heading == 0x1111);
}

void check_sweet_spot_heading() {
    KingdomsUnit mover{};
    mover.pos_x = -100;
    mover.pos_y = 2000;
    mover.pos_z = 40;
    KingdomsUnit target{};
    target.heading = 0x2222;
    target.pos_x = 9;
    VtolGoal goal{};
    goal.flags = 0x00c2;
    goal.stored_heading = 0x0001;
    goal.unit = 1;
    goal.target = 2;
    HeadingCall call{};
    call.sweet = WorldPoint{20, 8, -10};
    // From the mover to the sweet spot the signed heading is -12266.
    uint16_t heading[2] = {0xbeef, 0x1234};
    OA_CHECK(sim_pick_goal_heading(goal, &mover, &target, heading[0], heading_hooks(call)) == 1);
    OA_CHECK(heading[0] == 0xd016);
    OA_CHECK(heading[1] == 0x1234);
    OA_CHECK(call.sweet_calls == 1);
    OA_CHECK(call.target == &target);

    goal.flags = 0x0081;
    call = HeadingCall{};
    OA_CHECK(sim_pick_goal_heading(goal, &mover, &target, heading[0], heading_hooks(call)) == 1);
    OA_CHECK(heading[0] == 0x2222);
    OA_CHECK(call.sweet_calls == 0);
}

int32_t reached(
    uint16_t flags,
    int16_t radius,
    const KingdomsUnit& unit,
    const WorldPoint& point,
    const KingdomsUnit* target
) {
    PointCall call{};
    call.point = point;
    VtolGoal goal{};
    goal.flags = flags;
    goal.arrive_radius = radius;
    goal.target = target == nullptr ? 0 : 2;
    const int32_t result = sim_unit_reaches_goal(goal, unit, target, point_hooks(call));
    OA_CHECK(call.calls == 1);
    OA_CHECK(call.goal == &goal);
    return result;
}

void check_radius_rounding() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    // Each distance rounds up to the radius at 53 bits.
    unit.pos_x = 11730286;
    unit.pos_z = 1167924093;
    OA_CHECK(reached(0x0010, 17822, unit, WorldPoint{827, 0, 399}, &target) == 0);
    unit.pos_x = 540981218;
    unit.pos_z = 4502910;
    OA_CHECK(reached(0x0010, 8255, unit, WorldPoint{277, 0, 107}, &target) == 0);
    unit.pos_x = 8148861;
    unit.pos_z = 1397792734;
    OA_CHECK(reached(0x0010, 21329, unit, WorldPoint{-356, 0, -855}, &target) == 0);
}

void check_target_link() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    PointCall call{};
    VtolGoal goal{};
    goal.flags = 0x0005;
    OA_CHECK(sim_unit_reaches_goal(goal, unit, &target, point_hooks(call)) == 0);
    goal.flags = 0x0001;
    goal.target = 2;
    OA_CHECK(sim_unit_reaches_goal(goal, unit, nullptr, point_hooks(call)) == 1);
    OA_CHECK(reached(0x0005, 0, unit, {}, nullptr) == 0);
    OA_CHECK(reached(0x0014, 1, unit, {}, nullptr) == 1);
    OA_CHECK(reached(0x0004, 0, unit, WorldPoint{32769, 0, 0}, nullptr) == 0);
}

void check_arrival() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    target.heading = 10;
    unit.heading = 10;
    const WorldPoint origin{};

    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 1);

    unit.pos_x = 32768;
    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 1);
    unit.pos_x = 32769;
    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 0);
    unit.pos_x = 65536;
    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 0);
    unit.pos_x = 0;
    unit.pos_z = -32768;
    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 1);

    unit = KingdomsUnit{};
    unit.pos_x = 30000;
    unit.pos_z = 40000;
    OA_CHECK(reached(0, 0, unit, origin, nullptr) == 0);

    unit = KingdomsUnit{};
    unit.pos_x = 2147483647;
    WorldPoint wrapped{};
    wrapped.x = static_cast<int32_t>(-2147483647 - 1);
    OA_CHECK(reached(0, 0, unit, wrapped, nullptr) == 1);

    unit = KingdomsUnit{};
    OA_CHECK(reached(0x0010, 1, unit, origin, nullptr) == 1);
    unit.pos_x = 65535;
    OA_CHECK(reached(0x0010, 1, unit, origin, nullptr) == 1);
    unit.pos_x = 65536;
    OA_CHECK(reached(0x0010, 1, unit, origin, nullptr) == 0);
    unit.pos_x = 131072;
    OA_CHECK(reached(0x0010, 2, unit, origin, nullptr) == 0);
    unit.pos_x = 196608;
    OA_CHECK(reached(0x0011, 5, unit, origin, nullptr) == 1);
    unit = KingdomsUnit{};
    OA_CHECK(reached(0x0010, -1, unit, origin, nullptr) == 0);
    OA_CHECK(reached(0x0010, 0, unit, origin, nullptr) == 0);

    unit = KingdomsUnit{};
    OA_CHECK(reached(0x0001, 5, unit, origin, nullptr) == 0);
    OA_CHECK(reached(0x0001, 0, unit, origin, &target) == 1);

    unit.heading = 10;
    target.heading = 11;
    OA_CHECK(reached(0x0004, 0, unit, origin, &target) == 0);
    target.heading = 10;
    OA_CHECK(reached(0x0004, 0, unit, origin, &target) == 1);
    unit.heading = 11;
    OA_CHECK(reached(0x0001, 0, unit, origin, &target) == 1);

    unit = KingdomsUnit{};
    WorldPoint high{};
    unit.pos_y = 65536;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 1);
    unit.pos_y = 65537;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 0);
    unit.pos_y = -65536;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 1);
    unit.pos_y = -65537;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 0);
    unit.pos_y = -2147483647;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 0);
    unit.pos_y = static_cast<int32_t>(-2147483647 - 1);
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 1);
    unit.pos_y = 0;
    high.y = 65537;
    OA_CHECK(reached(0x0008, 0, unit, high, nullptr) == 0);
    OA_CHECK(reached(0x0001, 0, unit, high, &target) == 1);

    unit = KingdomsUnit{};
    unit.heading = 10;
    target.heading = 10;
    unit.pos_y = 100;
    high = WorldPoint{};
    high.y = 100;
    OA_CHECK(reached(0x000d, 0, unit, high, &target) == 1);

    unit = KingdomsUnit{};
    WorldPoint aside{};
    aside.x = 65536;
    OA_CHECK(reached(0, 0, unit, aside, nullptr) == 0);
}

#ifndef _WIN32
void expect_named_end(std::string_view expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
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
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::string_view(buffer, filled) == expected);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_without_point() {
    KingdomsUnit unit{};
    VtolGoal goal{};
    VtolGoalHooks hooks{};
    (void)sim_unit_reaches_goal(goal, unit, nullptr, hooks);
}

void call_without_sweet() {
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.target = 2;
    goal.unit = 1;
    uint16_t heading = 0;
    VtolGoalHooks hooks{};
    (void)sim_pick_goal_heading(goal, &target, &target, heading, hooks);
}

void compare_without_target() {
    KingdomsUnit unit{};
    (void)reached(0x0004, 0, unit, {}, nullptr);
}

void compare_zero_link() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0004;
    PointCall call{};
    (void)sim_unit_reaches_goal(goal, unit, &target, point_hooks(call));
}

void compare_unresolved_target() {
    KingdomsUnit unit{};
    VtolGoal goal{};
    goal.flags = 0x0004;
    goal.target = 2;
    PointCall call{};
    (void)sim_unit_reaches_goal(goal, unit, nullptr, point_hooks(call));
}

void pick_without_target() {
    VtolGoal goal{};
    goal.flags = 0x0080;
    goal.target = 2;
    uint16_t heading = 0;
    (void)sim_pick_goal_heading(goal, nullptr, nullptr, heading, {});
}

void sweet_without_target() {
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.target = 2;
    HeadingCall call{};
    uint16_t heading = 0;
    (void)sim_pick_goal_heading(goal, nullptr, nullptr, heading, heading_hooks(call));
}

void sweet_zero_link() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.target = 2;
    HeadingCall call{};
    uint16_t heading = 0;
    (void)sim_pick_goal_heading(goal, &unit, &target, heading, heading_hooks(call));
}

void sweet_without_unit() {
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.unit = 1;
    goal.target = 2;
    HeadingCall call{};
    uint16_t heading = 0;
    (void)sim_pick_goal_heading(goal, nullptr, &target, heading, heading_hooks(call));
}
#endif

} // namespace

int main() {
    check_goal_retention();
    check_layout();
    check_stored_and_target_headings();
    check_sweet_spot_heading();
    check_arrival();
    check_radius_rounding();
    check_target_link();
#ifndef _WIN32
    expect_named_end("not implemented: goal_point\n", call_without_point);
    expect_named_end("not implemented: sweet_spot\n", call_without_sweet);
    expect_named_end("sim_unit_reaches_goal: missing target unit\n", compare_without_target);
    expect_named_end("sim_unit_reaches_goal: missing target unit\n", compare_unresolved_target);
    expect_named_end("sim_unit_reaches_goal: missing target unit\n", compare_zero_link);
    expect_named_end("sim_pick_goal_heading: missing target unit\n", pick_without_target);
    expect_named_end("sim_pick_goal_heading: missing target unit\n", sweet_without_target);
    expect_named_end("sim_pick_goal_heading: missing steered unit\n", sweet_without_unit);
    expect_named_end("sim_pick_goal_heading: missing steered unit\n", sweet_zero_link);
#endif
    return oa::test::check_exit_status();
}

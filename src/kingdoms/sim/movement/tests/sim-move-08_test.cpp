// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Heading a flying goal asks for, and whether the unit has reached it.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/vtol_goal.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::GoalPoint;
using oa::kingdoms::sim::movement::VtolGoal;
using oa::kingdoms::sim::movement::VtolGoalHooks;
using oa::kingdoms::sim::movement::sim_pick_goal_heading;
using oa::kingdoms::sim::movement::sim_unit_reaches_goal;

struct PointCall {
    GoalPoint point{};
    int calls = 0;
    const VtolGoal* goal = nullptr;
};

struct HeadingCall {
    GoalPoint sweet{};
    uint32_t turned = 0;
    int sweet_calls = 0;
    int heading_calls = 0;
    const KingdomsUnit* target = nullptr;
    GoalPoint from{};
    GoalPoint to{};
};

void write_point(void* context, const VtolGoal& goal, GoalPoint& out) {
    auto* call = static_cast<PointCall*>(context);
    call->calls += 1;
    call->goal = &goal;
    out = call->point;
}

void write_sweet(void* context, const KingdomsUnit& target, GoalPoint& out) {
    auto* call = static_cast<HeadingCall*>(context);
    call->sweet_calls += 1;
    call->target = &target;
    out = call->sweet;
}

uint32_t heading_between(void* context, const GoalPoint& from, const GoalPoint& to) {
    auto* call = static_cast<HeadingCall*>(context);
    call->heading_calls += 1;
    call->from = from;
    call->to = to;
    return call->turned;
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
    hooks.heading_between = heading_between;
    return hooks;
}

void check_layout() {
    OA_CHECK(offsetof(VtolGoal, flags) == 8);
    OA_CHECK(offsetof(VtolGoal, arrive_radius) == 10);
    OA_CHECK(offsetof(VtolGoal, stored_heading) == 14);
    OA_CHECK(offsetof(VtolGoal, unit) == 18);
    OA_CHECK(offsetof(GoalPoint, x) == 0);
    OA_CHECK(offsetof(GoalPoint, y) == 4);
    OA_CHECK(offsetof(GoalPoint, z) == 8);
    OA_CHECK(sizeof(GoalPoint) == 12);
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
    goal.unit = &mover;
    goal.target = &target;
    HeadingCall call{};
    uint16_t heading = 0xbeef;
    const int32_t got = sim_pick_goal_heading(goal, heading, heading_hooks(call));
    OA_CHECK(got == result);
    OA_CHECK(heading == want);
    OA_CHECK(call.sweet_calls == 0);
    OA_CHECK(call.heading_calls == 0);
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
    goal.target = nullptr;
    HeadingCall call{};
    uint16_t heading = 0xbeef;
    OA_CHECK(sim_pick_goal_heading(goal, heading, heading_hooks(call)) == 1);
    OA_CHECK(heading == 0x1111);
    OA_CHECK(call.sweet_calls == 0);
}

void check_sweet_spot_heading() {
    KingdomsUnit mover{};
    mover.pos_x = 1000;
    mover.pos_y = 2000;
    mover.pos_z = 3000;
    KingdomsUnit target{};
    target.heading = 0x2222;
    target.pos_x = 9;
    VtolGoal goal{};
    goal.flags = 0x00c2;
    goal.stored_heading = 0x0001;
    goal.unit = &mover;
    goal.target = &target;
    HeadingCall call{};
    call.sweet = GoalPoint{9, 8, 7};
    call.turned = 0x0001abcd;
    uint16_t heading = 0xbeef;
    OA_CHECK(sim_pick_goal_heading(goal, heading, heading_hooks(call)) == 1);
    OA_CHECK(heading == 0xabcd);
    OA_CHECK(call.sweet_calls == 1);
    OA_CHECK(call.heading_calls == 1);
    OA_CHECK(call.target == &target);
    OA_CHECK(call.from.x == 1000 && call.from.y == 2000 && call.from.z == 3000);
    OA_CHECK(call.to.x == 9 && call.to.y == 8 && call.to.z == 7);

    goal.flags = 0x0081;
    heading = 0xbeef;
    call = HeadingCall{};
    OA_CHECK(sim_pick_goal_heading(goal, heading, heading_hooks(call)) == 1);
    OA_CHECK(heading == 0x2222);
    OA_CHECK(call.sweet_calls == 0);
    OA_CHECK(call.heading_calls == 0);
}

int32_t reached(
    uint16_t flags,
    int16_t radius,
    const KingdomsUnit& unit,
    const GoalPoint& point,
    KingdomsUnit* target
) {
    PointCall call{};
    call.point = point;
    VtolGoal goal{};
    goal.flags = flags;
    goal.arrive_radius = radius;
    goal.unit = nullptr;
    goal.target = target;
    const int32_t result = sim_unit_reaches_goal(goal, unit, point_hooks(call));
    OA_CHECK(call.calls == 1);
    OA_CHECK(call.goal == &goal);
    return result;
}

void check_arrival() {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    target.heading = 10;
    unit.heading = 10;
    const GoalPoint origin{};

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
    GoalPoint wrapped{};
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
    GoalPoint high{};
    unit.pos_y = 65536;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 1);
    unit.pos_y = 65537;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 0);
    unit.pos_y = -65536;
    OA_CHECK(reached(0x0008, 0, unit, origin, nullptr) == 1);
    unit.pos_y = -65537;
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
    high = GoalPoint{};
    high.y = 100;
    OA_CHECK(reached(0x000d, 0, unit, high, &target) == 1);

    unit = KingdomsUnit{};
    GoalPoint aside{};
    aside.x = 65536;
    OA_CHECK(reached(0, 0, unit, aside, nullptr) == 0);
}

#ifndef _WIN32
void expect_named_end(std::string_view name, void (*call)()) {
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
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_without_point() {
    KingdomsUnit unit{};
    VtolGoal goal{};
    VtolGoalHooks hooks{};
    (void)sim_unit_reaches_goal(goal, unit, hooks);
}

void call_without_sweet() {
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.target = &target;
    goal.unit = &target;
    uint16_t heading = 0;
    VtolGoalHooks hooks{};
    (void)sim_pick_goal_heading(goal, heading, hooks);
}

void call_without_heading() {
    KingdomsUnit target{};
    VtolGoal goal{};
    goal.flags = 0x0082;
    goal.target = &target;
    goal.unit = &target;
    HeadingCall recorded{};
    VtolGoalHooks hooks{};
    hooks.context = &recorded;
    hooks.sweet_spot = write_sweet;
    uint16_t heading = 0;
    (void)sim_pick_goal_heading(goal, heading, hooks);
}
#endif

} // namespace

int main() {
    check_layout();
    check_stored_and_target_headings();
    check_sweet_spot_heading();
    check_arrival();
#ifndef _WIN32
    expect_named_end("goal_point", call_without_point);
    expect_named_end("sweet_spot", call_without_sweet);
    expect_named_end("heading_between", call_without_heading);
#endif
    return oa::test::check_exit_status();
}

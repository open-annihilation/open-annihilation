// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grades, footprints, grid links and navigator goals, against hand-built state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include "landing_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

// clang-format off
// Reference cases, generated: set mnqqryghjw, 5 cases. Do not edit by hand.
enum FlyerHasGoalBuffer : int8_t { flyer_has_goal_flyer, flyer_has_goal_goal };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyerHasGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlyerHasGoalCase {
    FlyerHasGoalRef self{};
    FlyerHasGoalRef flyer_goal{};
    FlyerHasGoalRef goal_table{};
    uint32_t result{};
};
inline constexpr FlyerHasGoalCase flyer_has_goal_cases[] = {
    {{flyer_has_goal_flyer, 0}, {-1, 0}, {-1, 0}, 0u},
    {{flyer_has_goal_flyer, 0}, {flyer_has_goal_goal, 0}, {-1, 0}, 1u},
    {{flyer_has_goal_flyer, 0}, {-1, 1}, {-1, 0}, 1u},
    {{flyer_has_goal_flyer, 0}, {-1, 2147483648}, {-1, 0}, 1u},
    {{flyer_has_goal_flyer, 0}, {-1, 4294967295}, {-1, 0}, 1u},
};
// End of reference cases mnqqryghjw.

// Reference cases, generated: set htmqpkqmnx, 16 cases. Do not edit by hand.
enum StepLocalFlyerBuffer : int8_t { step_local_flyer_flyer, step_local_flyer_goal, step_local_flyer_unit, step_local_flyer_motion, step_local_flyer_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepLocalFlyerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StepLocalFlyerCase {
    StepLocalFlyerRef self{};
    StepLocalFlyerRef flyer_goal{};
    StepLocalFlyerRef flyer_unit{};
    int32_t flyer_x{};
    int32_t flyer_y{};
    int32_t flyer_z{};
    uint16_t flyer_heading{};
    uint8_t flyer_carried{};
    uint8_t flyer_flag{};
    StepLocalFlyerRef goal_table{};
    StepLocalFlyerRef unit_motion{};
    uint16_t motion_flags{};
    /// Index into step_local_flyer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_local_flyer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StepLocalFlyerCase step_local_flyer_cases[] = {
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 0u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 0u, 0, 0, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 2u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 1u, 0, 0, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 4u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 2u, 0, 0, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 6u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 3u, 0, 0, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 0u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 1u, 0, 1, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 0u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 2u, 1, 1, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 6u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 0u, 2, 1, 0, 0},
    {{step_local_flyer_flyer, 0}, {-1, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 248u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 65532u, 3, 0, 0, 0},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 254u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 65535u, 3, 22, 0, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 254u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 65533u, 25, 23, 4, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 1u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 2u, 48, 22, 8, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 255u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 3u, 70, 22, 12, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 16u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 4u, 92, 22, 16, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 0u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 3u, 114, 23, 20, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 2u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 0u, 137, 23, 24, 4},
    {{step_local_flyer_flyer, 0}, {step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}, 17, -291, 12000, 75u, 185u, 4u, {step_local_flyer_table, 0}, {step_local_flyer_motion, 0}, 0u, 160, 23, 28, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepLocalFlyerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StepLocalFlyerChange step_local_flyer_changes[] = {
    {step_local_flyer_flyer, 39, 0x01},
    {step_local_flyer_flyer, 39, 0x01},
    {step_local_flyer_flyer, 39, 0x07},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 39, 0xff},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 39, 0x01},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 39, 0x03},
    {step_local_flyer_flyer, 12, 0x2e},
    {step_local_flyer_flyer, 13, 0xfb},
    {step_local_flyer_flyer, 14, 0xff},
    {step_local_flyer_flyer, 15, 0xff},
    {step_local_flyer_flyer, 16, 0x2e},
    {step_local_flyer_flyer, 17, 0x16},
    {step_local_flyer_flyer, 18, 0x00},
    {step_local_flyer_flyer, 19, 0x00},
    {step_local_flyer_flyer, 20, 0x34},
    {step_local_flyer_flyer, 21, 0x23},
    {step_local_flyer_flyer, 24, 0x1d},
    {step_local_flyer_flyer, 25, 0xfb},
    {step_local_flyer_flyer, 26, 0xff},
    {step_local_flyer_flyer, 27, 0xff},
    {step_local_flyer_flyer, 28, 0x51},
    {step_local_flyer_flyer, 29, 0x17},
    {step_local_flyer_flyer, 32, 0x54},
    {step_local_flyer_flyer, 33, 0xf4},
    {step_local_flyer_flyer, 34, 0xff},
    {step_local_flyer_flyer, 35, 0xff},
    {step_local_flyer_flyer, 36, 0xef},
    {step_local_flyer_flyer, 37, 0xbe},
    {step_local_flyer_flyer, 39, 0x05},
};
enum StepLocalFlyerCalled : uint8_t { step_local_flyer_calls_point, step_local_flyer_calls_kind, step_local_flyer_calls_hold, step_local_flyer_calls_notice };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepLocalFlyerCall {
    StepLocalFlyerCalled called{};
    uint8_t argument_count{};
    StepLocalFlyerRef arguments[2]{};
    StepLocalFlyerRef result{};
};
inline constexpr StepLocalFlyerCall step_local_flyer_calls[] = {
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
    {step_local_flyer_calls_point, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 12}}, {-1, 0}},
    {step_local_flyer_calls_kind, 1, {{step_local_flyer_goal, 0}}, {-1, 0}},
    {step_local_flyer_calls_hold, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_flyer, 36}}, {-1, 1}},
    {step_local_flyer_calls_notice, 2, {{step_local_flyer_goal, 0}, {step_local_flyer_unit, 0}}, {-1, 0}},
};
// End of reference cases htmqpkqmnx.

// clang-format on

// clang-format off
// Reference cases, generated: set rshkgvpysx, 5 cases. Do not edit by hand.
struct PathCellFromWorldCase {
    const char* name{};
    int32_t x{};
    int32_t unused_y{};
    int32_t z{};
    uint32_t footprints{};
    uint32_t result{};
};
inline constexpr PathCellFromWorldCase path_cell_from_world_cases[] = {
    {"origin", 0, 99, 0, 0u, 0u},
    {"one cell", 1572864, 0, 1572864, 65537u, 65537u},
    {"wide footprint", 0, 0, 0, 2u, 65535u},
    {"half cell", 524287, 0, 0, 0u, 0u},
    {"packed pair", 0, 0, 1048576, 131074u, 65535u},
};
// End of reference cases rshkgvpysx.
// clang-format on

// clang-format off
// Reference cases, generated: set mvmvqxmgxt, 2 cases. Do not edit by hand.
enum UtilAddVec3Buffer : int8_t { util_add_vec3_words, util_add_vec3_addend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UtilAddVec3Ref {
    int8_t buffer{};
    int64_t offset{};
};
struct UtilAddVec3Case {
    const char* name{};
    UtilAddVec3Ref dest{};
    UtilAddVec3Ref src{};
    int32_t words_x{};
    int32_t words_y{};
    int32_t words_z{};
    int32_t words_tail{};
    int32_t addend_x{};
    int32_t addend_y{};
    int32_t addend_z{};
    UtilAddVec3Ref result{};
    /// Index into util_add_vec3_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr UtilAddVec3Case util_add_vec3_cases[] = {
    {"small", {util_add_vec3_words, 0}, {util_add_vec3_addend, 0}, 1, 2, 3, 9, 4, 5, 6, {util_add_vec3_words, 0}, 0, 3},
    {"wrap", {util_add_vec3_words, 0}, {util_add_vec3_addend, 0}, 2147483647, -1, 0, 0, 1, -1, (-2147483647 - 1), {util_add_vec3_words, 0}, 3, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UtilAddVec3Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UtilAddVec3Change util_add_vec3_changes[] = {
    {util_add_vec3_words, 0, 0x05},
    {util_add_vec3_words, 4, 0x07},
    {util_add_vec3_words, 8, 0x09},
    {util_add_vec3_words, 0, 0x00},
    {util_add_vec3_words, 1, 0x00},
    {util_add_vec3_words, 2, 0x00},
    {util_add_vec3_words, 3, 0x80},
    {util_add_vec3_words, 4, 0xfe},
    {util_add_vec3_words, 11, 0x80},
};
// End of reference cases mvmvqxmgxt.
// clang-format on

// clang-format off
// Reference cases, generated: set jhhmjmwssz, 1 case. Do not edit by hand.
enum SimVisitGridCellBuffer : int8_t { sim_visit_grid_cell_cell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimVisitGridCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimVisitGridCellCase {
    const char* name{};
    SimVisitGridCellRef cell_arg{};
};
inline constexpr SimVisitGridCellCase sim_visit_grid_cell_cases[] = {
    {"untouched", {sim_visit_grid_cell_cell, 0}},
};
// End of reference cases jhhmjmwssz.
// clang-format on

// clang-format off
// Reference cases, generated: set kwrymmppnm, 5 cases. Do not edit by hand.
enum SimFootprintsOverlapBuffer : int8_t { sim_footprints_overlap_left, sim_footprints_overlap_right };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimFootprintsOverlapRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimFootprintsOverlapCase {
    const char* name{};
    SimFootprintsOverlapRef unit_a{};
    SimFootprintsOverlapRef unit_b{};
    int32_t unused{};
    int32_t left_pos_x{};
    int32_t left_pos_z{};
    int16_t left_footprint_x{};
    int16_t left_footprint_z{};
    int32_t right_pos_x{};
    int32_t right_pos_z{};
    int16_t right_footprint_x{};
    int16_t right_footprint_z{};
    uint32_t right_flags{};
    int32_t result{};
};
inline constexpr SimFootprintsOverlapCase sim_footprints_overlap_cases[] = {
    {"same cell", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 99, 0, 0, 0, 0, 0, 0, 0, 0, 1u, 1},
    {"air", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 0, 0, 0, 0, 0, 0, 0, 0, 2u, 0},
    {"just inside half", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 524287, 0, 0, 0, 0, 0, 0, 0, 1u, 1},
    {"just outside half", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 524288, 0, 0, 0, 0, 0, 0, 0, 1u, 0},
    {"apart on z", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 0, 0, 1, 4, 0, 1572864, 1, 4, 1u, 1},
};
// End of reference cases kwrymmppnm.
// clang-format on

// clang-format off
// Reference cases, generated: set pyjmptgqns, 6 cases. Do not edit by hand.
enum PathBindGoalBuffer : int8_t { path_bind_goal_navigator, path_bind_goal_unit, path_bind_goal_goal, path_bind_goal_table, path_bind_goal_game, path_bind_goal_sample };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathBindGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathBindGoalCase {
    const char* name{};
    PathBindGoalRef navigator_arg{};
    PathBindGoalRef goal_arg{};
    PathBindGoalRef navigator_goal{};
    PathBindGoalRef navigator_unit{};
    int32_t navigator_point_count{};
    uint32_t navigator_stamp{};
    uint8_t navigator_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_z{};
    PathBindGoalRef goal_head{};
    uint32_t table_sample{};
    uint32_t game_search{};
    uint32_t game_tick{};
    int32_t sample_x{};
    int32_t sample_y{};
    int32_t sample_z{};
    PathBindGoalRef game_ptr{};
    /// Index into path_bind_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_bind_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PathBindGoalCase path_bind_goal_cases[] = {
    {"row 33547264", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 33547264, 11584, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -33547264, 0, 0, {path_bind_goal_game, 0}, 0, 1, 0, 4},
    {"row 33558849", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 33558849, 11586, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -33558849, 0, 0, {path_bind_goal_game, 0}, 1, 1, 4, 4},
    {"row 64000000", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 64000000, 16000, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -64000000, 0, 0, {path_bind_goal_game, 0}, 2, 1, 8, 4},
    {"row 280830564", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 280830564, 33516, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -280830564, 0, 0, {path_bind_goal_game, 0}, 3, 1, 12, 4},
    {"row 1073676289", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 1073676289, 65534, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -1073676289, 0, 0, {path_bind_goal_game, 0}, 4, 1, 16, 4},
    {"row 102556129", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 102556129, 20254, {path_bind_goal_table, 0}, 8900624u, 0u, 100u, -102556129, 0, 0, {path_bind_goal_game, 0}, 5, 1, 20, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathBindGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PathBindGoalChange path_bind_goal_changes[] = {
    {path_bind_goal_navigator, 276, 0x08},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x08},
};
enum PathBindGoalCalled : uint8_t { path_bind_goal_calls_release, path_bind_goal_calls_mark, path_bind_goal_calls_active, path_bind_goal_calls_sample };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathBindGoalCall {
    PathBindGoalCalled called{};
    uint8_t argument_count{};
    PathBindGoalRef arguments[2]{};
    PathBindGoalRef result{};
};
inline constexpr PathBindGoalCall path_bind_goal_calls[] = {
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
};
// End of reference cases pyjmptgqns.
// clang-format on

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::CellGradeWindow;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::MapWorld;
using oa::kingdoms::sim::map::map_clear_cell_window;
using oa::kingdoms::sim::map::map_grade_rect;
using oa::kingdoms::sim::map::map_grade_rect_with_edges;
using oa::kingdoms::sim::movement::GoalHooks;
using oa::kingdoms::sim::movement::GridCell;
using oa::kingdoms::sim::movement::LocalFlyer;
using oa::kingdoms::sim::movement::RemoteFlyer;
using oa::kingdoms::sim::movement::RemoteGoalTemporary;
using oa::kingdoms::sim::movement::MotionClock;
using oa::kingdoms::sim::movement::MoveMap;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorHooks;
using oa::kingdoms::sim::movement::NavigatorSample;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::map_fill_grade_window;
using oa::kingdoms::sim::movement::map_footprint_is_open;
using oa::kingdoms::sim::movement::not_implemented_routines;
using oa::kingdoms::sim::movement::path_bind_goal;
using oa::kingdoms::sim::movement::path_cell_from_world;
using oa::kingdoms::sim::movement::path_init_local_vtol;
using oa::kingdoms::sim::movement::path_init_navigator;
using oa::kingdoms::sim::movement::path_init_remote_vtol;
using oa::kingdoms::sim::movement::path_read_remote_vtol;
using oa::kingdoms::sim::movement::path_set_goal;
using oa::kingdoms::sim::movement::path_set_local_vtol_goal;
using oa::kingdoms::sim::movement::sim_footprints_overlap;
using oa::kingdoms::sim::movement::sim_link_grid_head;
using oa::kingdoms::sim::movement::sim_retarget_grid_link;
using oa::kingdoms::sim::movement::sim_unlink_grid_unit;
using oa::kingdoms::sim::movement::sim_visit_grid_cell;
using oa::kingdoms::sim::movement::util_add_vec3;

struct World {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::vector<MapPlot> plots;
    std::vector<KingdomsFeature> features;
    std::vector<KingdomsUnit> units;
    std::vector<KingdomsUnitDef> defs;
    std::vector<MotionClock> motions;
    std::vector<uint16_t> sight;

    explicit World(int32_t tiles_x, int32_t tiles_y) {
        game->map_tiles_x = tiles_x;
        game->map_tiles_y = tiles_y;
        game->sea_level = 0;
        plots.assign(static_cast<std::size_t>(tiles_x * tiles_y), MapPlot{});
        for (MapPlot& plot : plots) {
            plot.feature = 0xffff;
        }
        features.resize(2);
        units.resize(4);
        defs.resize(2);
        motions.resize(2);
        sight.assign(64, 0);
        game->feature_def_count = 2;
    }

    [[nodiscard]] MoveMap map() {
        MoveMap out;
        out.game = game.get();
        out.plots = plots.data();
        out.plot_count = static_cast<int32_t>(plots.size());
        out.features = features.data();
        out.units = UnitWindow{units.data(), units.data() + units.size() - 1};
        out.definitions = defs.data();
        out.definition_count = static_cast<int32_t>(defs.size());
        out.sight = sight.data();
        out.sight_count = static_cast<int32_t>(sight.size());
        return out;
    }

    /// The same records as a grade reads them.
    [[nodiscard]] MapWorld terrain() {
        MapWorld out;
        out.game = game.get();
        out.plots = plots.data();
        out.features = features.data();
        out.units = units.data();
        out.units_end = units.data() + units.size() - 1;
        out.definitions = defs.data();
        out.definition_count = static_cast<int32_t>(defs.size());
        out.motions = motions.data();
        out.motion_count = static_cast<int32_t>(motions.size());
        return out;
    }

    [[nodiscard]] UnitWindow window() {
        return UnitWindow{units.data(), units.data() + units.size() - 1};
    }
};

MovementClass open_class() {
    MovementClass move_class;
    move_class.footprint_x = 1;
    move_class.footprint_z = 1;
    move_class.max_water_depth = 10000;
    move_class.min_water_depth = -10000;
    move_class.bad_max_water_depth = 10000;
    move_class.bad_min_water_depth = -10000;
    move_class.max_slope = 255;
    move_class.bad_slope = 255;
    move_class.max_water_slope = 255;
    move_class.bad_water_slope = 255;
    return move_class;
}

struct Hooks {
    std::vector<std::string> log;
    uint32_t marked_bits = 0;
    oa_ref32 marked_goal = 0;
    oa_ref32 search_seen = 0;
    int32_t active = -1;
    int32_t sample_return = 1;
    NavigatorSample sample{};
    std::vector<uint32_t> marks{0, 0};
    int mark_reads = 0;
    std::vector<int32_t> bit_reads;
    int goal_b = 0;
    void* link_seen = nullptr;
    void* goal_b_seen = nullptr;
    int links_made = 0;
    std::vector<int32_t> graded;

    [[nodiscard]] NavigatorHooks navigator() {
        NavigatorHooks hooks;
        hooks.context = this;
        hooks.mark_goal = [](void* context, oa_ref32 goal, uint32_t bits) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("mark");
            self->marked_goal = goal;
            self->marked_bits = bits;
        };
        hooks.release_search = [](void* context, oa_ref32 search, Navigator*) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("release");
            self->search_seen = search;
        };
        hooks.set_navigator_active = [](void* context, Navigator*, int32_t active) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("active");
            self->active = active;
        };
        hooks.sample_goal = [](void* context, oa_ref32, NavigatorSample* sample) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("sample");
            *sample = self->sample;
            return self->sample_return;
        };
        hooks.order_marks = [](void* context, const KingdomsUnit*) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("marks");
            const int index = self->mark_reads++;
            if (index < 0 || static_cast<std::size_t>(index) >= self->marks.size()) {
                return 0u;
            }
            return self->marks[static_cast<std::size_t>(index)];
        };
        hooks.read_bits = [](void* context, void*, int32_t count) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("bits");
            self->bit_reads.push_back(count);
            if (self->bit_reads.size() == 1 && !self->graded.empty()) {
                return self->graded[0];
            }
            return 0;
        };
        hooks.release_goal_link = [](void* context, void* link) {
            auto* self = static_cast<Hooks*>(context);
            self->link_seen = link;
            self->log.push_back("tail");
        };
        hooks.read_goal_b = [](void* context, void*, void* second) {
            auto* self = static_cast<Hooks*>(context);
            self->goal_b += 1;
            self->goal_b_seen = second;
            self->log.push_back("goal-b");
        };
        return hooks;
    }

    [[nodiscard]] GoalHooks goals() {
        GoalHooks hooks;
        hooks.context = this;
        hooks.link_make =
            [](void* context, oa::kingdoms::sim::movement::AirborneLink*, KingdomsUnit*, uint32_t) {
                static_cast<Hooks*>(context)->links_made += 1;
            };
        hooks.read_bits = [](void*, void*, int32_t) { return 0u; };
        return hooks;
    }
};

#ifndef _WIN32
void expect_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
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
    OA_CHECK(child > 0);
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
#endif

void check_cells_and_add() {
    OA_CHECK(path_cell_from_world(0, 99, 0, 0, 0) == 0u);
    OA_CHECK(path_cell_from_world(0x180000, 0, 0x180000, 1, 1) == 0x00010001u);
    OA_CHECK(path_cell_from_world(0, 0, 0, 2, 0) == 0x0000ffffu);
    OA_CHECK(path_cell_from_world(0x7ffff, 0, 0, 0, 0) == 0u);

    int32_t same[3] = {2, 3, 4};
    const int32_t addend[3] = {5, 6, 7};
    OA_CHECK(util_add_vec3(same, addend) == same);
    OA_CHECK(same[0] == 7);
    OA_CHECK(same[1] == 9);
    OA_CHECK(same[2] == 11);

    int32_t overlapped[4] = {1, 10, 100, 1000};
    util_add_vec3(overlapped + 1, overlapped);
    OA_CHECK(overlapped[0] == 1);
    OA_CHECK(overlapped[1] == 11);
    OA_CHECK(overlapped[2] == 111);
    OA_CHECK(overlapped[3] == 1111);
}

void check_overlap() {
    KingdomsUnit left{};
    KingdomsUnit right{};
    left.footprint_x = 1;
    left.footprint_z = 1;
    right.footprint_x = 1;
    right.footprint_z = 1;
    right.flags = 1;
    OA_CHECK(sim_footprints_overlap(left, right, 99) == 1);
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
    right.flags = 2;
    OA_CHECK(sim_footprints_overlap(left, right, 99) == 0);
    right.flags = 6;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.flags = 1;
    right.pos_x = 0x200000;
    right.pos_z = 0;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.pos_x = 0x100000;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 1);

    KingdomsUnit far{};
    KingdomsUnit near{};
    far.pos_x = 0x7fe80000;
    far.pos_z = 0x7fe80000;
    near.pos_x = -0x100000;
    near.pos_z = -0x100000;
    OA_CHECK(sim_footprints_overlap(far, near, 4) == 1);

    left.footprint_x = 2;
    left.footprint_z = 2;
    right.footprint_x = 2;
    right.footprint_z = 2;
    right.flags = 1;
    right.pos_x = 0x280000;
    right.pos_z = 0;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.pos_x = 0;
    right.pos_z = 0x280000;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
}

void check_grid() {
    World world(2, 2);
    UnitWindow units = world.window();
    KingdomsUnit& first = world.units[1];
    KingdomsUnit& second = world.units[2];
    GridCell cell{};
    sim_link_grid_head(cell, first, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(first.chain_next == 0u);
    sim_link_grid_head(cell, second, units);
    OA_CHECK(cell.head == 2u);
    OA_CHECK(second.chain_next == 1u);
    sim_unlink_grid_unit(cell, second, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(second.chain_next == 0u);
    sim_unlink_grid_unit(cell, first, units);
    OA_CHECK(cell.head == 0u);

    GridCell* linked = nullptr;
    GridCell next{};
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(linked == &cell);
    OA_CHECK(cell.head == 1u);
    const oa_ref32 kept = first.chain_next;
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(first.chain_next == kept);
    sim_retarget_grid_link(first, &next, linked, units);
    OA_CHECK(linked == &next);
    OA_CHECK(cell.head == 0u);
    OA_CHECK(next.head == 1u);
    first.carrier = 4;
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(linked == &cell);
    OA_CHECK(next.head == 1u);
    OA_CHECK(cell.head == 0u);
    GridCell visited{};
    sim_visit_grid_cell(nullptr);
    sim_visit_grid_cell(&visited);
    OA_CHECK(visited.head == 0u);
}

void check_grades() {
    World world(4, 4);
    MovementClass move_class = open_class();
    move_class.footprint_x = 2;
    move_class.footprint_z = 2;
    OA_CHECK(map_grade_rect(move_class, -1, 0, 1, 1, nullptr, world.terrain()) == 0);
    OA_CHECK(map_grade_rect(move_class, 0, 0, 4, 1, nullptr, world.terrain()) == 0);
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 0, nullptr, world.terrain()) == 7);
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    // A blocked cell on the next column, then the next row, stays outside a 1 by 1.
    world.features[0].flags = 0x20;
    world.plots[1].feature = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    world.plots[1].feature = 0xffff;
    world.plots[4].feature = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    world.plots[4].feature = 0xffff;
    world.features[0].flags = 0x20;
    world.plots[4].feature = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 2, nullptr, world.terrain()) == 0);
    world.plots[4].feature = 0xffff;
    world.features[0].flags = 0;
    world.plots[0].marks = 0x8000;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 7);
    world.plots[0].marks = 0;
    world.features[0].flags = 0x20;
    world.plots[0].feature = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 0);
    world.features[0].flags = 0x20020;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 1);
    world.plots[0].feature = 0xffff;
    world.features[0].flags = 0;
    world.plots[1].feature = 0xfffe;
    world.plots[1].back_x = 1;
    world.plots[1].back_z = 0;
    world.features[0].flags = 0x20020;
    world.plots[0].feature = 0;
    OA_CHECK(map_grade_rect(move_class, 1, 0, 1, 1, nullptr, world.terrain()) == 1);
    world.plots[0].feature = 0xffff;
    world.plots[1].feature = 0xffff;

    world.game->sea_level = 10;
    world.plots[0].low_height = 0;
    world.plots[0].high_height = 0;
    move_class.max_water_depth = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 0);
    move_class.max_water_depth = 10000;
    world.game->sea_level = 0;
    world.plots[0].low_height = 0;
    world.plots[0].high_height = 20;
    move_class.bad_slope = 5;
    move_class.max_slope = 10;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 0);
    world.plots[0].high_height = 8;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 4);
    world.plots[0].marks = 0x8000;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 7);
    world.plots[0].marks = 0;
    world.plots[0].high_height = 0;
    move_class.bad_slope = 255;
    move_class.max_slope = 255;
    world.game->sea_level = 10;
    move_class.bad_max_water_depth = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 4);
    move_class.bad_max_water_depth = 10000;
    world.game->sea_level = 0;

    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.defs[1].capability_flags = 0x40000000;
    world.plots[0].ground_unit = 1;
    world.plots[0].marks = 0x2000;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 3);
    world.plots[0].marks = 0;
    world.defs[1].capability_flags = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 0);
    world.units[1].motion = 1;
    world.motions[0].stamp = 50;
    move_class.far_tick = 10;
    move_class.near_tick = 100;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 2);
    world.motions[0].stamp = 5;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 0);
    world.motions[0].stamp = 100;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    move_class.noted_unit = 1;
    world.motions[0].stamp = 50;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    world.plots[0].ground_unit = 0;
    move_class.noted_unit = 0;

    OA_CHECK(map_grade_rect_with_edges(move_class, 1, 1, nullptr, world.terrain()) == 4);
    world.features[0].flags = 0x20020;
    world.plots[5].feature = 0;
    OA_CHECK(map_grade_rect_with_edges(move_class, 1, 1, nullptr, world.terrain()) == 1);

    // A 2 by 2 footprint at (1, 1) on a 4 by 4 map puts the east edge off the
    // map, so an open body comes back as 4. The cases below sit inside an
    // 8 by 8 map, where every edge is on the map.
    World wide(8, 8);
    MovementClass wide_class = open_class();
    wide_class.footprint_x = 2;
    wide_class.footprint_z = 2;
    OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 6);
    wide.features[0].flags = 0x20020;
    wide.plots[18].feature = 0;
    OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 1);
    wide.plots[18].feature = 0xffff;
    wide.features[0].flags = 0x20;
    wide.plots[9].feature = 0;
    OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 4);
    wide.plots[9].feature = 0xffff;
    wide.plots[17].feature = 0;
    OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 4);
    wide.plots[17].feature = 0xffff;
    wide.plots[34].feature = 0;
    OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 4);
}

void check_footprint() {
    World world(8, 8);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 4;
    unit.footprint_z = 2;
    unit.seat_byte = 0;
    unit.def = 1;
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;
    world.defs[1].max_slope = 255;
    NavigatorSample position;
    position.x = 0x380000;
    position.y = 12345;
    position.z = 0x480000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.sight[14] = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    const int32_t origin = 4 * 8 + 2;
    // Cells just past the 4 by 2 footprint: the next column on the first row,
    // and the first column two rows down. A 1 by 1 sits one cell east of that
    // origin; a zero extent on either axis leaves its cell unread.
    world.features[0].flags = 0x20;
    world.plots[static_cast<std::size_t>(origin + 4)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin + 4)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin + 16)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin + 16)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin + 8)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin + 8)].feature = 0xffff;
    unit.seat_byte = 31;
    world.plots[static_cast<std::size_t>(origin)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.seat_byte = 0;
    world.plots[static_cast<std::size_t>(origin)].feature = 0xffff;
    world.sight[9] = 1;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    world.plots[35].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    unit.footprint_x = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.footprint_x = 1;
    unit.footprint_z = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.footprint_x = 4;
    unit.footprint_z = 2;
    world.plots[35].feature = 0xffff;
    world.sight[9] = 0;
    world.features[0].flags = 0;
    world.plots[static_cast<std::size_t>(origin)].feature = 0;
    world.features[0].flags = 0x20;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.features[0].flags = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin)].marks = 0x1000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].marks = 0;
    world.units[2].flags = 0x01000000;
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 0;
    world.plots[static_cast<std::size_t>(origin)].air_unit = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].air_unit = 0xffff;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.game->sea_level = 20;
    world.plots[static_cast<std::size_t>(origin)].low_height = 5;
    world.defs[1].max_water_depth = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.defs[1].trait_flags = 0x800;
    world.defs[1].max_water_depth = 10000;
    world.plots[static_cast<std::size_t>(origin)].low_height = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.defs[1].trait_flags = 0x800 | 0x200000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.defs[1].trait_flags = 0;
    world.game->sea_level = 0;
    world.plots[static_cast<std::size_t>(origin)].low_height = 30;
    world.plots[static_cast<std::size_t>(origin)].high_height = 10;
    world.defs[1].max_slope = 5;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].high_height = 40;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    position.x = -1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
}

void check_navigator() {
    World world(2, 2);
    UnitWindow units = world.window();
    Navigator navigator{};
    path_init_navigator(navigator, &world.units[1], units);
    OA_CHECK(navigator.kind == 0u);
    OA_CHECK(navigator.unit == 1u);
    OA_CHECK(navigator.goal == 0u);
    navigator.flags = 1;
    Hooks hooks;
    path_bind_goal(navigator, 0, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.log.empty());
    OA_CHECK(navigator.flags == 1u);

    world.game->ai_search = 42;
    world.game->sim_tick = 10;
    navigator.stamp = 5;
    hooks.sample_return = 0;
    path_bind_goal(navigator, 7, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.search_seen == 42u);
    OA_CHECK(hooks.active == 1);
    OA_CHECK(hooks.marked_goal == 0u);
    OA_CHECK(navigator.goal == 7u);
    OA_CHECK(navigator.flags == 8u);
    OA_CHECK(navigator.stamp == 5u);

    navigator.goal = 3;
    navigator.flags = 0;
    hooks.log.clear();
    path_set_goal(navigator, 9, hooks.navigator());
    OA_CHECK(hooks.marked_goal == 3u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(navigator.goal == 9u);

    navigator.goal = 9;
    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    world.units[1].pos_x = 3;
    world.units[1].pos_z = 4;
    hooks.sample = {};
    hooks.sample_return = 1;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);
    OA_CHECK((navigator.flags & 8u) == 8u);
    OA_CHECK(navigator.stamp == 0u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 1;
    hooks.sample = {};
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    navigator.points[0] = 1;
    navigator.points[1] = 0;
    navigator.points[2] = 1;
    navigator.points[3] = 0;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 3 << 16;
    hooks.sample = {};
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);
    navigator.points[0] = 0;
    navigator.points[2] = 0;

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.stamp = 5;
    world.units[1].node_list = 1;
    world.units[1].pos_x = 0x00050000;
    world.units[1].pos_z = 0x00070000;
    hooks.sample.x = 0x00090000;
    hooks.sample.z = 0x000b0000;
    hooks.marks = {0x10000000u};
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK(navigator.anchor_x == 5);
    OA_CHECK(navigator.anchor_z == 7);
    OA_CHECK(navigator.goal_cell_x == 9);
    OA_CHECK(navigator.goal_cell_z == 11);
    OA_CHECK(navigator.flags == 9u);
    OA_CHECK(navigator.stamp == 5u);

    navigator.point_count = 0;
    navigator.flags = 0;
    hooks.marks = {0u, 0u};
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.mark_reads == 2);
    OA_CHECK(navigator.point_count == 2);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {0u, 0x10400000u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 4);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {0x00400001u, 0x00400001u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 4);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {1u, 1u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 2);

    world.game->sim_tick = 3;
    navigator.stamp = 0xffffffffu;
    navigator.flags = 0;
    navigator.goal = 0;
    hooks.sample_return = 0;
    path_bind_goal(navigator, 1, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.stamp == 0xffffffffu);
}

void store_word(uint8_t* bytes, int16_t word) {
    std::memcpy(bytes, &word, sizeof word);
}

MapWorld world_view(World& world) {
    MapWorld view;
    view.game = world.game.get();
    view.plots = world.plots.data();
    return view;
}

MovementClass open_grader() {
    MovementClass grader;
    grader.max_slope = 255;
    grader.bad_slope = 255;
    grader.max_water_slope = 255;
    grader.bad_water_slope = 255;
    return grader;
}

// clang-format off
// Reference cases, generated: set wwhhmsjvrt, 6 cases. Do not edit by hand.
enum GradePatchBuffer : int8_t { grade_patch_grader, grade_patch_game, grade_patch_plots, grade_patch_output };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradePatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GradePatchCase {
    GradePatchRef arg_grader{};
    int32_t x{};
    int32_t z{};
    int32_t width{};
    int32_t height{};
    GradePatchRef arg_output{};
    int16_t grader_fx{};
    int16_t grader_fz{};
    uint32_t grader_slopes{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    GradePatchRef game_plots{};
    GradePatchRef world{};
    int32_t base_z{};
    int32_t base_x{};
    int32_t slot0{};
    int32_t slot1{};
    int32_t slot2{};
    int32_t slot3{};
    int32_t slot4{};
    int32_t slot5{};
    int32_t slot6{};
    int32_t slot7{};
    int32_t slot8{};
    int32_t slot9{};
    int32_t slot10{};
    int32_t slot11{};
    int32_t slot12{};
    int32_t slot13{};
    int32_t slot14{};
    int32_t slot15{};
    int32_t slot16{};
    int32_t slot17{};
    int32_t slot18{};
    int32_t slot19{};
    int32_t slot20{};
    int32_t slot21{};
    int32_t slot22{};
    int32_t slot23{};
    int32_t slot24{};
    int32_t slot25{};
    int32_t slot26{};
    int32_t slot27{};
    int32_t slot28{};
    int32_t slot29{};
    int32_t slot30{};
    int32_t slot31{};
    int32_t slot32{};
    int32_t slot33{};
    int32_t slot34{};
    int32_t slot35{};
    int32_t slot36{};
    int32_t slot37{};
    int32_t slot38{};
    int32_t slot39{};
    int32_t slot40{};
    int32_t slot41{};
    int32_t slot42{};
    int32_t slot43{};
    int32_t slot44{};
    int32_t slot45{};
    int32_t slot46{};
    int32_t slot47{};
    int32_t slot48{};
    int32_t slot49{};
    int32_t slot50{};
    int32_t slot51{};
    int32_t slot52{};
    int32_t slot53{};
    int32_t slot54{};
    int32_t slot55{};
    int32_t slot56{};
    int32_t slot57{};
    int32_t slot58{};
    int32_t slot59{};
    int32_t slot60{};
    int32_t slot61{};
    int32_t slot62{};
    int32_t slot63{};
    int32_t slot64{};
    int32_t slot65{};
    int32_t slot66{};
    int32_t slot67{};
    int32_t slot68{};
    int32_t slot69{};
    int32_t slot70{};
    int32_t slot71{};
    int32_t slot72{};
    int32_t slot73{};
    int32_t slot74{};
    int32_t slot75{};
    int32_t slot76{};
    int32_t slot77{};
    int32_t slot78{};
    int32_t slot79{};
    int32_t slot80{};
    int32_t slot81{};
    int32_t slot82{};
    int32_t slot83{};
    int32_t slot84{};
    int32_t slot85{};
    int32_t slot86{};
    int32_t slot87{};
    int32_t slot88{};
    int32_t slot89{};
    int32_t slot90{};
    int32_t slot91{};
    int32_t slot92{};
    int32_t slot93{};
    int32_t slot94{};
    int32_t slot95{};
    int32_t slot96{};
    int32_t slot97{};
    int32_t slot98{};
    int32_t slot99{};
    int32_t slot100{};
    int32_t slot101{};
    int32_t slot102{};
    int32_t slot103{};
    int32_t slot104{};
    int32_t slot105{};
    int32_t slot106{};
    int32_t slot107{};
    int32_t slot108{};
    int32_t slot109{};
    int32_t slot110{};
    int32_t slot111{};
    int32_t slot112{};
    int32_t slot113{};
    int32_t slot114{};
    int32_t slot115{};
    int32_t slot116{};
    int32_t slot117{};
    int32_t slot118{};
    int32_t slot119{};
    int32_t slot120{};
    int32_t slot121{};
    int32_t slot122{};
    int32_t slot123{};
    int32_t slot124{};
    int32_t slot125{};
    int32_t slot126{};
    int32_t slot127{};
    int32_t slot128{};
    int32_t slot129{};
    int32_t slot130{};
    int32_t slot131{};
    int32_t slot132{};
    int32_t slot133{};
    int32_t slot134{};
    int32_t slot135{};
    int32_t slot136{};
    int32_t slot137{};
    int32_t slot138{};
    int32_t slot139{};
    int32_t slot140{};
    int32_t slot141{};
    int32_t slot142{};
    int32_t slot143{};
    int32_t slot144{};
    int32_t slot145{};
    int32_t slot146{};
    int32_t slot147{};
    int32_t slot148{};
    int32_t slot149{};
    int32_t slot150{};
    int32_t slot151{};
    int32_t slot152{};
    int32_t slot153{};
    int32_t slot154{};
    int32_t slot155{};
    int32_t slot156{};
    int32_t slot157{};
    int32_t slot158{};
    int32_t slot159{};
    int32_t slot160{};
    int32_t slot161{};
    int32_t slot162{};
    int32_t slot163{};
    int32_t slot164{};
    int32_t slot165{};
    int32_t slot166{};
    int32_t slot167{};
    int32_t slot168{};
    int32_t slot169{};
    int32_t slot170{};
    int32_t slot171{};
    int32_t slot172{};
    int32_t slot173{};
    int32_t slot174{};
    int32_t slot175{};
    int32_t slot176{};
    int32_t slot177{};
    int32_t slot178{};
    int32_t slot179{};
    int32_t slot180{};
    int32_t slot181{};
    int32_t slot182{};
    int32_t slot183{};
    int32_t slot184{};
    int32_t slot185{};
    int32_t slot186{};
    int32_t slot187{};
    int32_t slot188{};
    int32_t slot189{};
    int32_t slot190{};
    int32_t slot191{};
    int32_t slot192{};
    int32_t slot193{};
    int32_t slot194{};
    int32_t slot195{};
    int32_t slot196{};
    int32_t slot197{};
    int32_t slot198{};
    int32_t slot199{};
    int32_t slot200{};
    int32_t slot201{};
    int32_t slot202{};
    int32_t slot203{};
    int32_t slot204{};
    int32_t slot205{};
    int32_t slot206{};
    int32_t slot207{};
    int32_t slot208{};
    int32_t slot209{};
    int32_t slot210{};
    int32_t slot211{};
    int32_t slot212{};
    int32_t slot213{};
    int32_t slot214{};
    int32_t slot215{};
    int32_t slot216{};
    int32_t slot217{};
    int32_t slot218{};
    int32_t slot219{};
    int32_t slot220{};
    int32_t slot221{};
    int32_t slot222{};
    int32_t slot223{};
    int32_t slot224{};
    int32_t slot225{};
    int32_t slot226{};
    int32_t slot227{};
    int32_t slot228{};
    int32_t slot229{};
    int32_t slot230{};
    int32_t slot231{};
    int32_t slot232{};
    int32_t slot233{};
    int32_t slot234{};
    int32_t slot235{};
    int32_t slot236{};
    int32_t slot237{};
    int32_t slot238{};
    int32_t slot239{};
    int32_t slot240{};
    int32_t slot241{};
    int32_t slot242{};
    int32_t slot243{};
    int32_t slot244{};
    int32_t slot245{};
    int32_t slot246{};
    int32_t slot247{};
    int32_t slot248{};
    int32_t slot249{};
    int32_t slot250{};
    int32_t slot251{};
    int32_t slot252{};
    int32_t slot253{};
    int32_t slot254{};
    int32_t slot255{};
    int32_t slot256{};
    int32_t slot257{};
    int32_t slot258{};
    int32_t slot259{};
    int32_t slot260{};
    int32_t slot261{};
    int32_t slot262{};
    int32_t slot263{};
    int32_t slot264{};
    int32_t slot265{};
    int32_t slot266{};
    int32_t slot267{};
    int32_t slot268{};
    int32_t slot269{};
    int32_t slot270{};
    int32_t slot271{};
    int32_t slot272{};
    int32_t slot273{};
    int32_t slot274{};
    int32_t slot275{};
    int32_t slot276{};
    int32_t slot277{};
    int32_t slot278{};
    int32_t slot279{};
    int32_t slot280{};
    int32_t slot281{};
    int32_t slot282{};
    int32_t slot283{};
    int32_t slot284{};
    int32_t slot285{};
    int32_t slot286{};
    int32_t slot287{};
    int32_t slot288{};
    bool base_z_written{};
    int32_t base_z_after{};
    bool base_x_written{};
    int32_t base_x_after{};
    bool slot0_written{};
    int32_t slot0_after{};
    bool slot1_written{};
    int32_t slot1_after{};
    bool slot2_written{};
    int32_t slot2_after{};
    bool slot3_written{};
    int32_t slot3_after{};
    bool slot4_written{};
    int32_t slot4_after{};
    bool slot5_written{};
    int32_t slot5_after{};
    bool slot6_written{};
    int32_t slot6_after{};
    bool slot7_written{};
    int32_t slot7_after{};
    bool slot8_written{};
    int32_t slot8_after{};
    bool slot9_written{};
    int32_t slot9_after{};
    bool slot10_written{};
    int32_t slot10_after{};
    bool slot11_written{};
    int32_t slot11_after{};
    bool slot12_written{};
    int32_t slot12_after{};
    bool slot13_written{};
    int32_t slot13_after{};
    bool slot14_written{};
    int32_t slot14_after{};
    bool slot15_written{};
    int32_t slot15_after{};
    bool slot16_written{};
    int32_t slot16_after{};
    bool slot17_written{};
    int32_t slot17_after{};
    bool slot18_written{};
    int32_t slot18_after{};
    bool slot19_written{};
    int32_t slot19_after{};
    bool slot20_written{};
    int32_t slot20_after{};
    bool slot21_written{};
    int32_t slot21_after{};
    bool slot22_written{};
    int32_t slot22_after{};
    bool slot23_written{};
    int32_t slot23_after{};
    bool slot24_written{};
    int32_t slot24_after{};
    bool slot25_written{};
    int32_t slot25_after{};
    bool slot26_written{};
    int32_t slot26_after{};
    bool slot27_written{};
    int32_t slot27_after{};
    bool slot28_written{};
    int32_t slot28_after{};
    bool slot29_written{};
    int32_t slot29_after{};
    bool slot30_written{};
    int32_t slot30_after{};
    bool slot31_written{};
    int32_t slot31_after{};
    bool slot32_written{};
    int32_t slot32_after{};
    bool slot33_written{};
    int32_t slot33_after{};
    bool slot34_written{};
    int32_t slot34_after{};
    bool slot35_written{};
    int32_t slot35_after{};
    bool slot36_written{};
    int32_t slot36_after{};
    bool slot37_written{};
    int32_t slot37_after{};
    bool slot38_written{};
    int32_t slot38_after{};
    bool slot39_written{};
    int32_t slot39_after{};
    bool slot40_written{};
    int32_t slot40_after{};
    bool slot41_written{};
    int32_t slot41_after{};
    bool slot42_written{};
    int32_t slot42_after{};
    bool slot43_written{};
    int32_t slot43_after{};
    bool slot44_written{};
    int32_t slot44_after{};
    bool slot45_written{};
    int32_t slot45_after{};
    bool slot46_written{};
    int32_t slot46_after{};
    bool slot47_written{};
    int32_t slot47_after{};
    bool slot48_written{};
    int32_t slot48_after{};
    bool slot49_written{};
    int32_t slot49_after{};
    bool slot50_written{};
    int32_t slot50_after{};
    bool slot51_written{};
    int32_t slot51_after{};
    bool slot52_written{};
    int32_t slot52_after{};
    bool slot53_written{};
    int32_t slot53_after{};
    bool slot54_written{};
    int32_t slot54_after{};
    bool slot55_written{};
    int32_t slot55_after{};
    bool slot56_written{};
    int32_t slot56_after{};
    bool slot57_written{};
    int32_t slot57_after{};
    bool slot58_written{};
    int32_t slot58_after{};
    bool slot59_written{};
    int32_t slot59_after{};
    bool slot60_written{};
    int32_t slot60_after{};
    bool slot61_written{};
    int32_t slot61_after{};
    bool slot62_written{};
    int32_t slot62_after{};
    bool slot63_written{};
    int32_t slot63_after{};
    bool slot64_written{};
    int32_t slot64_after{};
    bool slot65_written{};
    int32_t slot65_after{};
    bool slot66_written{};
    int32_t slot66_after{};
    bool slot67_written{};
    int32_t slot67_after{};
    bool slot68_written{};
    int32_t slot68_after{};
    bool slot69_written{};
    int32_t slot69_after{};
    bool slot70_written{};
    int32_t slot70_after{};
    bool slot71_written{};
    int32_t slot71_after{};
    bool slot72_written{};
    int32_t slot72_after{};
    bool slot73_written{};
    int32_t slot73_after{};
    bool slot74_written{};
    int32_t slot74_after{};
    bool slot75_written{};
    int32_t slot75_after{};
    bool slot76_written{};
    int32_t slot76_after{};
    bool slot77_written{};
    int32_t slot77_after{};
    bool slot78_written{};
    int32_t slot78_after{};
    bool slot79_written{};
    int32_t slot79_after{};
    bool slot80_written{};
    int32_t slot80_after{};
    bool slot81_written{};
    int32_t slot81_after{};
    bool slot82_written{};
    int32_t slot82_after{};
    bool slot83_written{};
    int32_t slot83_after{};
    bool slot84_written{};
    int32_t slot84_after{};
    bool slot85_written{};
    int32_t slot85_after{};
    bool slot86_written{};
    int32_t slot86_after{};
    bool slot87_written{};
    int32_t slot87_after{};
    bool slot88_written{};
    int32_t slot88_after{};
    bool slot89_written{};
    int32_t slot89_after{};
    bool slot90_written{};
    int32_t slot90_after{};
    bool slot91_written{};
    int32_t slot91_after{};
    bool slot92_written{};
    int32_t slot92_after{};
    bool slot93_written{};
    int32_t slot93_after{};
    bool slot94_written{};
    int32_t slot94_after{};
    bool slot95_written{};
    int32_t slot95_after{};
    bool slot96_written{};
    int32_t slot96_after{};
    bool slot97_written{};
    int32_t slot97_after{};
    bool slot98_written{};
    int32_t slot98_after{};
    bool slot99_written{};
    int32_t slot99_after{};
    bool slot100_written{};
    int32_t slot100_after{};
    bool slot101_written{};
    int32_t slot101_after{};
    bool slot102_written{};
    int32_t slot102_after{};
    bool slot103_written{};
    int32_t slot103_after{};
    bool slot104_written{};
    int32_t slot104_after{};
    bool slot105_written{};
    int32_t slot105_after{};
    bool slot106_written{};
    int32_t slot106_after{};
    bool slot107_written{};
    int32_t slot107_after{};
    bool slot108_written{};
    int32_t slot108_after{};
    bool slot109_written{};
    int32_t slot109_after{};
    bool slot110_written{};
    int32_t slot110_after{};
    bool slot111_written{};
    int32_t slot111_after{};
    bool slot112_written{};
    int32_t slot112_after{};
    bool slot113_written{};
    int32_t slot113_after{};
    bool slot114_written{};
    int32_t slot114_after{};
    bool slot115_written{};
    int32_t slot115_after{};
    bool slot116_written{};
    int32_t slot116_after{};
    bool slot117_written{};
    int32_t slot117_after{};
    bool slot118_written{};
    int32_t slot118_after{};
    bool slot119_written{};
    int32_t slot119_after{};
    bool slot120_written{};
    int32_t slot120_after{};
    bool slot121_written{};
    int32_t slot121_after{};
    bool slot122_written{};
    int32_t slot122_after{};
    bool slot123_written{};
    int32_t slot123_after{};
    bool slot124_written{};
    int32_t slot124_after{};
    bool slot125_written{};
    int32_t slot125_after{};
    bool slot126_written{};
    int32_t slot126_after{};
    bool slot127_written{};
    int32_t slot127_after{};
    bool slot128_written{};
    int32_t slot128_after{};
    bool slot129_written{};
    int32_t slot129_after{};
    bool slot130_written{};
    int32_t slot130_after{};
    bool slot131_written{};
    int32_t slot131_after{};
    bool slot132_written{};
    int32_t slot132_after{};
    bool slot133_written{};
    int32_t slot133_after{};
    bool slot134_written{};
    int32_t slot134_after{};
    bool slot135_written{};
    int32_t slot135_after{};
    bool slot136_written{};
    int32_t slot136_after{};
    bool slot137_written{};
    int32_t slot137_after{};
    bool slot138_written{};
    int32_t slot138_after{};
    bool slot139_written{};
    int32_t slot139_after{};
    bool slot140_written{};
    int32_t slot140_after{};
    bool slot141_written{};
    int32_t slot141_after{};
    bool slot142_written{};
    int32_t slot142_after{};
    bool slot143_written{};
    int32_t slot143_after{};
    bool slot144_written{};
    int32_t slot144_after{};
    bool slot145_written{};
    int32_t slot145_after{};
    bool slot146_written{};
    int32_t slot146_after{};
    bool slot147_written{};
    int32_t slot147_after{};
    bool slot148_written{};
    int32_t slot148_after{};
    bool slot149_written{};
    int32_t slot149_after{};
    bool slot150_written{};
    int32_t slot150_after{};
    bool slot151_written{};
    int32_t slot151_after{};
    bool slot152_written{};
    int32_t slot152_after{};
    bool slot153_written{};
    int32_t slot153_after{};
    bool slot154_written{};
    int32_t slot154_after{};
    bool slot155_written{};
    int32_t slot155_after{};
    bool slot156_written{};
    int32_t slot156_after{};
    bool slot157_written{};
    int32_t slot157_after{};
    bool slot158_written{};
    int32_t slot158_after{};
    bool slot159_written{};
    int32_t slot159_after{};
    bool slot160_written{};
    int32_t slot160_after{};
    bool slot161_written{};
    int32_t slot161_after{};
    bool slot162_written{};
    int32_t slot162_after{};
    bool slot163_written{};
    int32_t slot163_after{};
    bool slot164_written{};
    int32_t slot164_after{};
    bool slot165_written{};
    int32_t slot165_after{};
    bool slot166_written{};
    int32_t slot166_after{};
    bool slot167_written{};
    int32_t slot167_after{};
    bool slot168_written{};
    int32_t slot168_after{};
    bool slot169_written{};
    int32_t slot169_after{};
    bool slot170_written{};
    int32_t slot170_after{};
    bool slot171_written{};
    int32_t slot171_after{};
    bool slot172_written{};
    int32_t slot172_after{};
    bool slot173_written{};
    int32_t slot173_after{};
    bool slot174_written{};
    int32_t slot174_after{};
    bool slot175_written{};
    int32_t slot175_after{};
    bool slot176_written{};
    int32_t slot176_after{};
    bool slot177_written{};
    int32_t slot177_after{};
    bool slot178_written{};
    int32_t slot178_after{};
    bool slot179_written{};
    int32_t slot179_after{};
    bool slot180_written{};
    int32_t slot180_after{};
    bool slot181_written{};
    int32_t slot181_after{};
    bool slot182_written{};
    int32_t slot182_after{};
    bool slot183_written{};
    int32_t slot183_after{};
    bool slot184_written{};
    int32_t slot184_after{};
    bool slot185_written{};
    int32_t slot185_after{};
    bool slot186_written{};
    int32_t slot186_after{};
    bool slot187_written{};
    int32_t slot187_after{};
    bool slot188_written{};
    int32_t slot188_after{};
    bool slot189_written{};
    int32_t slot189_after{};
    bool slot190_written{};
    int32_t slot190_after{};
    bool slot191_written{};
    int32_t slot191_after{};
    bool slot192_written{};
    int32_t slot192_after{};
    bool slot193_written{};
    int32_t slot193_after{};
    bool slot194_written{};
    int32_t slot194_after{};
    bool slot195_written{};
    int32_t slot195_after{};
    bool slot196_written{};
    int32_t slot196_after{};
    bool slot197_written{};
    int32_t slot197_after{};
    bool slot198_written{};
    int32_t slot198_after{};
    bool slot199_written{};
    int32_t slot199_after{};
    bool slot200_written{};
    int32_t slot200_after{};
    bool slot201_written{};
    int32_t slot201_after{};
    bool slot202_written{};
    int32_t slot202_after{};
    bool slot203_written{};
    int32_t slot203_after{};
    bool slot204_written{};
    int32_t slot204_after{};
    bool slot205_written{};
    int32_t slot205_after{};
    bool slot206_written{};
    int32_t slot206_after{};
    bool slot207_written{};
    int32_t slot207_after{};
    bool slot208_written{};
    int32_t slot208_after{};
    bool slot209_written{};
    int32_t slot209_after{};
    bool slot210_written{};
    int32_t slot210_after{};
    bool slot211_written{};
    int32_t slot211_after{};
    bool slot212_written{};
    int32_t slot212_after{};
    bool slot213_written{};
    int32_t slot213_after{};
    bool slot214_written{};
    int32_t slot214_after{};
    bool slot215_written{};
    int32_t slot215_after{};
    bool slot216_written{};
    int32_t slot216_after{};
    bool slot217_written{};
    int32_t slot217_after{};
    bool slot218_written{};
    int32_t slot218_after{};
    bool slot219_written{};
    int32_t slot219_after{};
    bool slot220_written{};
    int32_t slot220_after{};
    bool slot221_written{};
    int32_t slot221_after{};
    bool slot222_written{};
    int32_t slot222_after{};
    bool slot223_written{};
    int32_t slot223_after{};
    bool slot224_written{};
    int32_t slot224_after{};
    bool slot225_written{};
    int32_t slot225_after{};
    bool slot226_written{};
    int32_t slot226_after{};
    bool slot227_written{};
    int32_t slot227_after{};
    bool slot228_written{};
    int32_t slot228_after{};
    bool slot229_written{};
    int32_t slot229_after{};
    bool slot230_written{};
    int32_t slot230_after{};
    bool slot231_written{};
    int32_t slot231_after{};
    bool slot232_written{};
    int32_t slot232_after{};
    bool slot233_written{};
    int32_t slot233_after{};
    bool slot234_written{};
    int32_t slot234_after{};
    bool slot235_written{};
    int32_t slot235_after{};
    bool slot236_written{};
    int32_t slot236_after{};
    bool slot237_written{};
    int32_t slot237_after{};
    bool slot238_written{};
    int32_t slot238_after{};
    bool slot239_written{};
    int32_t slot239_after{};
    bool slot240_written{};
    int32_t slot240_after{};
    bool slot241_written{};
    int32_t slot241_after{};
    bool slot242_written{};
    int32_t slot242_after{};
    bool slot243_written{};
    int32_t slot243_after{};
    bool slot244_written{};
    int32_t slot244_after{};
    bool slot245_written{};
    int32_t slot245_after{};
    bool slot246_written{};
    int32_t slot246_after{};
    bool slot247_written{};
    int32_t slot247_after{};
    bool slot248_written{};
    int32_t slot248_after{};
    bool slot249_written{};
    int32_t slot249_after{};
    bool slot250_written{};
    int32_t slot250_after{};
    bool slot251_written{};
    int32_t slot251_after{};
    bool slot252_written{};
    int32_t slot252_after{};
    bool slot253_written{};
    int32_t slot253_after{};
    bool slot254_written{};
    int32_t slot254_after{};
    bool slot255_written{};
    int32_t slot255_after{};
    bool slot256_written{};
    int32_t slot256_after{};
    bool slot257_written{};
    int32_t slot257_after{};
    bool slot258_written{};
    int32_t slot258_after{};
    bool slot259_written{};
    int32_t slot259_after{};
    bool slot260_written{};
    int32_t slot260_after{};
    bool slot261_written{};
    int32_t slot261_after{};
    bool slot262_written{};
    int32_t slot262_after{};
    bool slot263_written{};
    int32_t slot263_after{};
    bool slot264_written{};
    int32_t slot264_after{};
    bool slot265_written{};
    int32_t slot265_after{};
    bool slot266_written{};
    int32_t slot266_after{};
    bool slot267_written{};
    int32_t slot267_after{};
    bool slot268_written{};
    int32_t slot268_after{};
    bool slot269_written{};
    int32_t slot269_after{};
    bool slot270_written{};
    int32_t slot270_after{};
    bool slot271_written{};
    int32_t slot271_after{};
    bool slot272_written{};
    int32_t slot272_after{};
    bool slot273_written{};
    int32_t slot273_after{};
    bool slot274_written{};
    int32_t slot274_after{};
    bool slot275_written{};
    int32_t slot275_after{};
    bool slot276_written{};
    int32_t slot276_after{};
    bool slot277_written{};
    int32_t slot277_after{};
    bool slot278_written{};
    int32_t slot278_after{};
    bool slot279_written{};
    int32_t slot279_after{};
    bool slot280_written{};
    int32_t slot280_after{};
    bool slot281_written{};
    int32_t slot281_after{};
    bool slot282_written{};
    int32_t slot282_after{};
    bool slot283_written{};
    int32_t slot283_after{};
    bool slot284_written{};
    int32_t slot284_after{};
    bool slot285_written{};
    int32_t slot285_after{};
    bool slot286_written{};
    int32_t slot286_after{};
    bool slot287_written{};
    int32_t slot287_after{};
    bool slot288_written{};
    int32_t slot288_after{};
    /// Index into grade_patch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GradePatchCase grade_patch_cases[] = {
    {{grade_patch_grader, 0}, 3, 5, 2, 2, {grade_patch_output, 0}, 0, 0, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, 4, true, 2, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 8, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 0, 16},
    {{grade_patch_grader, 0}, 0, 0, 2, 0, {grade_patch_output, 0}, 0, 0, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, -1, true, -1, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 16, 0},
    {{grade_patch_grader, 0}, 0, 0, 1, 1, {grade_patch_output, 0}, 0, 0, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, -1, true, -1, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 16, 4},
    {{grade_patch_grader, 0}, 3, 5, 2, 2, {grade_patch_output, 0}, 1, 1, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, 4, true, 2, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 8, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 20, 16},
    {{grade_patch_grader, 0}, 2, 2, 4, 4, {grade_patch_output, 0}, 3, 2, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, 1, true, 1, true, 7, true, 7, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 8, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 36, 64},
    {{grade_patch_grader, 0}, 0, 3, 2, 4, {grade_patch_output, 0}, 2, 4, 4294967295u, 8u, 8u, 10u, {grade_patch_plots, 0}, {grade_patch_game, 0}, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, 291, true, 2, true, -1, true, 0, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 8, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 7, true, 7, true, 7, true, 7, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, true, 0, 100, 32},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GradePatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GradePatchChange grade_patch_changes[] = {
    {grade_patch_output, 0, 0x07},
    {grade_patch_output, 1, 0x00},
    {grade_patch_output, 2, 0x00},
    {grade_patch_output, 3, 0x00},
    {grade_patch_output, 4, 0x07},
    {grade_patch_output, 5, 0x00},
    {grade_patch_output, 6, 0x00},
    {grade_patch_output, 7, 0x00},
    {grade_patch_output, 8, 0x07},
    {grade_patch_output, 9, 0x00},
    {grade_patch_output, 10, 0x00},
    {grade_patch_output, 11, 0x00},
    {grade_patch_output, 12, 0x07},
    {grade_patch_output, 13, 0x00},
    {grade_patch_output, 14, 0x00},
    {grade_patch_output, 15, 0x00},
    {grade_patch_output, 0, 0x04},
    {grade_patch_output, 1, 0x00},
    {grade_patch_output, 2, 0x00},
    {grade_patch_output, 3, 0x00},
    {grade_patch_output, 0, 0x07},
    {grade_patch_output, 1, 0x00},
    {grade_patch_output, 2, 0x00},
    {grade_patch_output, 3, 0x00},
    {grade_patch_output, 4, 0x06},
    {grade_patch_output, 5, 0x00},
    {grade_patch_output, 6, 0x00},
    {grade_patch_output, 7, 0x00},
    {grade_patch_output, 8, 0x04},
    {grade_patch_output, 9, 0x00},
    {grade_patch_output, 10, 0x00},
    {grade_patch_output, 11, 0x00},
    {grade_patch_output, 12, 0x04},
    {grade_patch_output, 13, 0x00},
    {grade_patch_output, 14, 0x00},
    {grade_patch_output, 15, 0x00},
    {grade_patch_output, 0, 0x06},
    {grade_patch_output, 1, 0x00},
    {grade_patch_output, 2, 0x00},
    {grade_patch_output, 3, 0x00},
    {grade_patch_output, 4, 0x06},
    {grade_patch_output, 5, 0x00},
    {grade_patch_output, 6, 0x00},
    {grade_patch_output, 7, 0x00},
    {grade_patch_output, 8, 0x04},
    {grade_patch_output, 9, 0x00},
    {grade_patch_output, 10, 0x00},
    {grade_patch_output, 11, 0x00},
    {grade_patch_output, 12, 0x00},
    {grade_patch_output, 13, 0x00},
    {grade_patch_output, 14, 0x00},
    {grade_patch_output, 15, 0x00},
    {grade_patch_output, 16, 0x06},
    {grade_patch_output, 17, 0x00},
    {grade_patch_output, 18, 0x00},
    {grade_patch_output, 19, 0x00},
    {grade_patch_output, 20, 0x06},
    {grade_patch_output, 21, 0x00},
    {grade_patch_output, 22, 0x00},
    {grade_patch_output, 23, 0x00},
    {grade_patch_output, 24, 0x04},
    {grade_patch_output, 25, 0x00},
    {grade_patch_output, 26, 0x00},
    {grade_patch_output, 27, 0x00},
    {grade_patch_output, 28, 0x00},
    {grade_patch_output, 29, 0x00},
    {grade_patch_output, 30, 0x00},
    {grade_patch_output, 31, 0x00},
    {grade_patch_output, 32, 0x06},
    {grade_patch_output, 33, 0x00},
    {grade_patch_output, 34, 0x00},
    {grade_patch_output, 35, 0x00},
    {grade_patch_output, 36, 0x06},
    {grade_patch_output, 37, 0x00},
    {grade_patch_output, 38, 0x00},
    {grade_patch_output, 39, 0x00},
    {grade_patch_output, 40, 0x04},
    {grade_patch_output, 41, 0x00},
    {grade_patch_output, 42, 0x00},
    {grade_patch_output, 43, 0x00},
    {grade_patch_output, 44, 0x00},
    {grade_patch_output, 45, 0x00},
    {grade_patch_output, 46, 0x00},
    {grade_patch_output, 47, 0x00},
    {grade_patch_output, 48, 0x04},
    {grade_patch_output, 49, 0x00},
    {grade_patch_output, 50, 0x00},
    {grade_patch_output, 51, 0x00},
    {grade_patch_output, 52, 0x04},
    {grade_patch_output, 53, 0x00},
    {grade_patch_output, 54, 0x00},
    {grade_patch_output, 55, 0x00},
    {grade_patch_output, 56, 0x04},
    {grade_patch_output, 57, 0x00},
    {grade_patch_output, 58, 0x00},
    {grade_patch_output, 59, 0x00},
    {grade_patch_output, 60, 0x00},
    {grade_patch_output, 61, 0x00},
    {grade_patch_output, 62, 0x00},
    {grade_patch_output, 63, 0x00},
    {grade_patch_output, 0, 0x04},
    {grade_patch_output, 1, 0x00},
    {grade_patch_output, 2, 0x00},
    {grade_patch_output, 3, 0x00},
    {grade_patch_output, 4, 0x04},
    {grade_patch_output, 5, 0x00},
    {grade_patch_output, 6, 0x00},
    {grade_patch_output, 7, 0x00},
    {grade_patch_output, 8, 0x00},
    {grade_patch_output, 9, 0x00},
    {grade_patch_output, 10, 0x00},
    {grade_patch_output, 11, 0x00},
    {grade_patch_output, 12, 0x00},
    {grade_patch_output, 13, 0x00},
    {grade_patch_output, 14, 0x00},
    {grade_patch_output, 15, 0x00},
    {grade_patch_output, 16, 0x00},
    {grade_patch_output, 17, 0x00},
    {grade_patch_output, 18, 0x00},
    {grade_patch_output, 19, 0x00},
    {grade_patch_output, 20, 0x00},
    {grade_patch_output, 21, 0x00},
    {grade_patch_output, 22, 0x00},
    {grade_patch_output, 23, 0x00},
    {grade_patch_output, 24, 0x00},
    {grade_patch_output, 25, 0x00},
    {grade_patch_output, 26, 0x00},
    {grade_patch_output, 27, 0x00},
    {grade_patch_output, 28, 0x00},
    {grade_patch_output, 29, 0x00},
    {grade_patch_output, 30, 0x00},
    {grade_patch_output, 31, 0x00},
};
// End of reference cases wwhhmsjvrt.
// clang-format on

/// Compare both the returned rectangle and all cells remembered while grading its edges.
void check_grade_patch(World& world, const GradePatchCase& c) {
    OA_CHECK(world.game->map_tiles_x == static_cast<int32_t>(c.game_width));
    OA_CHECK(world.game->map_tiles_y == static_cast<int32_t>(c.game_height));
    OA_CHECK(world.game->sea_level == c.game_sea);
    auto grader = open_grader();
    grader.footprint_x = c.grader_fx;
    grader.footprint_z = c.grader_fz;
    std::array<int32_t, 16> out{};
    auto storage = std::as_writable_bytes(std::span{out});
    std::fill(storage.begin(), storage.end(), std::byte{0xaa});
    auto expected = out;
    auto expected_bytes = std::as_writable_bytes(std::span{expected});
    for (const auto& change :
         std::span{grade_patch_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == grade_patch_output && change.offset < expected_bytes.size());
        if (change.offset < expected_bytes.size())
            expected_bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    CellGradeWindow window{};
    std::fill(std::begin(window.cells), std::end(window.cells), c.slot0);
    map_fill_grade_window(grader, c.x, c.z, c.width, c.height, out, window, world_view(world));
    OA_CHECK(out == expected);
    OA_CHECK(window.origin_x == c.base_x_after && window.origin_z == c.base_z_after);
    const int32_t remembered[] = {
        c.slot0_after,   c.slot1_after,   c.slot2_after,   c.slot3_after,   c.slot4_after,
        c.slot5_after,   c.slot6_after,   c.slot7_after,   c.slot8_after,   c.slot9_after,
        c.slot10_after,  c.slot11_after,  c.slot12_after,  c.slot13_after,  c.slot14_after,
        c.slot15_after,  c.slot16_after,  c.slot17_after,  c.slot18_after,  c.slot19_after,
        c.slot20_after,  c.slot21_after,  c.slot22_after,  c.slot23_after,  c.slot24_after,
        c.slot25_after,  c.slot26_after,  c.slot27_after,  c.slot28_after,  c.slot29_after,
        c.slot30_after,  c.slot31_after,  c.slot32_after,  c.slot33_after,  c.slot34_after,
        c.slot35_after,  c.slot36_after,  c.slot37_after,  c.slot38_after,  c.slot39_after,
        c.slot40_after,  c.slot41_after,  c.slot42_after,  c.slot43_after,  c.slot44_after,
        c.slot45_after,  c.slot46_after,  c.slot47_after,  c.slot48_after,  c.slot49_after,
        c.slot50_after,  c.slot51_after,  c.slot52_after,  c.slot53_after,  c.slot54_after,
        c.slot55_after,  c.slot56_after,  c.slot57_after,  c.slot58_after,  c.slot59_after,
        c.slot60_after,  c.slot61_after,  c.slot62_after,  c.slot63_after,  c.slot64_after,
        c.slot65_after,  c.slot66_after,  c.slot67_after,  c.slot68_after,  c.slot69_after,
        c.slot70_after,  c.slot71_after,  c.slot72_after,  c.slot73_after,  c.slot74_after,
        c.slot75_after,  c.slot76_after,  c.slot77_after,  c.slot78_after,  c.slot79_after,
        c.slot80_after,  c.slot81_after,  c.slot82_after,  c.slot83_after,  c.slot84_after,
        c.slot85_after,  c.slot86_after,  c.slot87_after,  c.slot88_after,  c.slot89_after,
        c.slot90_after,  c.slot91_after,  c.slot92_after,  c.slot93_after,  c.slot94_after,
        c.slot95_after,  c.slot96_after,  c.slot97_after,  c.slot98_after,  c.slot99_after,
        c.slot100_after, c.slot101_after, c.slot102_after, c.slot103_after, c.slot104_after,
        c.slot105_after, c.slot106_after, c.slot107_after, c.slot108_after, c.slot109_after,
        c.slot110_after, c.slot111_after, c.slot112_after, c.slot113_after, c.slot114_after,
        c.slot115_after, c.slot116_after, c.slot117_after, c.slot118_after, c.slot119_after,
        c.slot120_after, c.slot121_after, c.slot122_after, c.slot123_after, c.slot124_after,
        c.slot125_after, c.slot126_after, c.slot127_after, c.slot128_after, c.slot129_after,
        c.slot130_after, c.slot131_after, c.slot132_after, c.slot133_after, c.slot134_after,
        c.slot135_after, c.slot136_after, c.slot137_after, c.slot138_after, c.slot139_after,
        c.slot140_after, c.slot141_after, c.slot142_after, c.slot143_after, c.slot144_after,
        c.slot145_after, c.slot146_after, c.slot147_after, c.slot148_after, c.slot149_after,
        c.slot150_after, c.slot151_after, c.slot152_after, c.slot153_after, c.slot154_after,
        c.slot155_after, c.slot156_after, c.slot157_after, c.slot158_after, c.slot159_after,
        c.slot160_after, c.slot161_after, c.slot162_after, c.slot163_after, c.slot164_after,
        c.slot165_after, c.slot166_after, c.slot167_after, c.slot168_after, c.slot169_after,
        c.slot170_after, c.slot171_after, c.slot172_after, c.slot173_after, c.slot174_after,
        c.slot175_after, c.slot176_after, c.slot177_after, c.slot178_after, c.slot179_after,
        c.slot180_after, c.slot181_after, c.slot182_after, c.slot183_after, c.slot184_after,
        c.slot185_after, c.slot186_after, c.slot187_after, c.slot188_after, c.slot189_after,
        c.slot190_after, c.slot191_after, c.slot192_after, c.slot193_after, c.slot194_after,
        c.slot195_after, c.slot196_after, c.slot197_after, c.slot198_after, c.slot199_after,
        c.slot200_after, c.slot201_after, c.slot202_after, c.slot203_after, c.slot204_after,
        c.slot205_after, c.slot206_after, c.slot207_after, c.slot208_after, c.slot209_after,
        c.slot210_after, c.slot211_after, c.slot212_after, c.slot213_after, c.slot214_after,
        c.slot215_after, c.slot216_after, c.slot217_after, c.slot218_after, c.slot219_after,
        c.slot220_after, c.slot221_after, c.slot222_after, c.slot223_after, c.slot224_after,
        c.slot225_after, c.slot226_after, c.slot227_after, c.slot228_after, c.slot229_after,
        c.slot230_after, c.slot231_after, c.slot232_after, c.slot233_after, c.slot234_after,
        c.slot235_after, c.slot236_after, c.slot237_after, c.slot238_after, c.slot239_after,
        c.slot240_after, c.slot241_after, c.slot242_after, c.slot243_after, c.slot244_after,
        c.slot245_after, c.slot246_after, c.slot247_after, c.slot248_after, c.slot249_after,
        c.slot250_after, c.slot251_after, c.slot252_after, c.slot253_after, c.slot254_after,
        c.slot255_after, c.slot256_after, c.slot257_after, c.slot258_after, c.slot259_after,
        c.slot260_after, c.slot261_after, c.slot262_after, c.slot263_after, c.slot264_after,
        c.slot265_after, c.slot266_after, c.slot267_after, c.slot268_after, c.slot269_after,
        c.slot270_after, c.slot271_after, c.slot272_after, c.slot273_after, c.slot274_after,
        c.slot275_after, c.slot276_after, c.slot277_after, c.slot278_after, c.slot279_after,
        c.slot280_after, c.slot281_after, c.slot282_after, c.slot283_after, c.slot284_after,
        c.slot285_after, c.slot286_after, c.slot287_after, c.slot288_after
    };
    static_assert(sizeof remembered == sizeof window.cells);
    OA_CHECK(std::memcmp(window.cells, remembered, sizeof remembered) == 0);
}

void check_vtol_and_window() {
    OA_CHECK(sizeof(RemoteFlyer) == 0x27);
    OA_CHECK(sizeof(LocalFlyer) == 0x28);
    OA_CHECK(offsetof(RemoteGoalTemporary, second_goal) == 8);
    OA_CHECK(offsetof(RemoteGoalTemporary, link_unit) == 0x16);

    World world(8, 8);
    world.game->sea_level = 10;
    for (MapPlot& plot : world.plots) {
        plot.low_height = 10;
        plot.high_height = 10;
    }
    world.plots[5 * 8 + 3].marks = 0x8000;
    world.units[1].pos_x = 70;
    world.units[1].pos_y = 71;
    world.units[1].pos_z = 72;
    world.units[1].heading = 73;

    LocalFlyer local{};
    local.flag = 0xff;
    local.carried = 0x5a;
    local.prefix.pos_x = 1;
    path_init_local_vtol(local, &world.units[1], world.window());
    OA_CHECK(local.prefix.kind == 1u);
    OA_CHECK(local.prefix.unit == 1u);
    OA_CHECK(local.prefix.pos_x == 70);
    OA_CHECK(local.prefix.pos_y == 71);
    OA_CHECK(local.prefix.pos_z == 72);
    OA_CHECK(local.prefix.heading == 73);
    OA_CHECK(local.flag == 0xf9u);
    OA_CHECK(local.carried == 0x5au);

    LocalFlyer bare{};
    bare.flag = 0;
    bare.prefix.next_x = 41;
    bare.prefix.next_y = 40;
    bare.prefix.next_z = 43;
    path_init_local_vtol(bare, &world.units[1], world.window());
    OA_CHECK(bare.flag == 1u);
    OA_CHECK(bare.prefix.next_x == 0);
    OA_CHECK(bare.prefix.next_y == 0);
    OA_CHECK(bare.prefix.next_z == 0);
    OA_CHECK(bare.prefix.kind == 1u);

    LocalFlyer held{};
    held.flag = 0;
    held.prefix.pos_x = 21;
    held.prefix.next_x = 31;
    held.prefix.next_y = 32;
    path_init_local_vtol(held, nullptr, UnitWindow{});
    OA_CHECK(held.prefix.pos_x == 21);
    OA_CHECK(held.prefix.next_x == 31);
    OA_CHECK(held.prefix.next_y == 32);
    OA_CHECK(held.flag == 1u);
    OA_CHECK(held.prefix.kind == 1u);

    RemoteFlyer kept{};
    kept.prefix.pos_x = 21;
    kept.prefix.next_z = 23;
    kept.prefix.goal = 9;
    kept.prefix.unit = 3;
    kept.prefix.heading = 24;
    path_init_remote_vtol(kept, nullptr, UnitWindow{});
    OA_CHECK(kept.prefix.pos_x == 21);
    OA_CHECK(kept.prefix.next_z == 23);
    OA_CHECK(kept.prefix.heading == 24);
    OA_CHECK(kept.prefix.goal == 0u);
    OA_CHECK(kept.prefix.unit == 0u);
    OA_CHECK(kept.prefix.kind == 2u);

    Hooks hooks;
    local.prefix.goal = 4;
    path_set_local_vtol_goal(local, 8, hooks.navigator());
    OA_CHECK(local.prefix.goal == 8u);
    OA_CHECK(hooks.marked_goal == 4u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(local.flag == 0xf9u);
    OA_CHECK(local.carried == 0x5au);

    LocalFlyer fresh{};
    fresh.carried = 0x5a;
    fresh.flag = 0;
    hooks.marked_bits = 0;
    path_set_local_vtol_goal(fresh, 3, hooks.navigator());
    OA_CHECK(fresh.prefix.goal == 3u);
    OA_CHECK(hooks.marked_bits == 0u);
    OA_CHECK(fresh.flag == 1u);
    OA_CHECK(fresh.carried == 0x5au);

    RemoteFlyer remote{};
    remote.carried = 0x11;
    remote.prefix.pos_x = 1;
    remote.prefix.pos_y = 2;
    remote.prefix.pos_z = 3;
    path_init_remote_vtol(remote, &world.units[1], world.window());
    OA_CHECK(remote.prefix.kind == 2u);
    OA_CHECK(remote.prefix.unit == 1u);
    OA_CHECK(remote.prefix.pos_x == 70);
    OA_CHECK(remote.prefix.pos_y == 71);
    OA_CHECK(remote.prefix.pos_z == 72);
    OA_CHECK(remote.carried == 0x11u);

    remote.prefix.pos_x = 11;
    remote.prefix.pos_y = 12;
    remote.prefix.pos_z = 13;
    remote.prefix.heading = 14;
    hooks.graded = {1};
    hooks.bit_reads.clear();
    hooks.link_seen = nullptr;
    hooks.links_made = 0;
    NavigatorHooks reading = hooks.navigator();
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(remote.prefix.kind == 2u);
    OA_CHECK(remote.prefix.unit == 0u);
    OA_CHECK(remote.prefix.pos_x == 11);
    OA_CHECK(remote.prefix.pos_y == 12);
    OA_CHECK(remote.prefix.pos_z == 13);
    OA_CHECK(remote.prefix.heading == 14);
    OA_CHECK(hooks.link_seen != nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(hooks.link_seen) % 8u == 6u);
    OA_CHECK(hooks.links_made >= 1);
    OA_CHECK(hooks.goal_b == 0);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[0] == 2);
    OA_CHECK(hooks.bit_reads[1] == 2);

    hooks.graded = {2};
    hooks.bit_reads.clear();
    hooks.goal_b_seen = nullptr;
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(hooks.goal_b == 1);
    OA_CHECK(hooks.goal_b_seen != nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(hooks.goal_b_seen) % 8u == 0u);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);
    OA_CHECK(remote.prefix.pos_x == 11);

    RemoteFlyer typed{};
    typed.prefix.kind = 7;
    hooks.graded.clear();
    hooks.bit_reads.clear();
    path_read_remote_vtol(typed, &hooks, reading, hooks.goals());
    OA_CHECK(typed.prefix.kind == 2u);

    hooks.graded = {0};
    hooks.bit_reads.clear();
    const int goals_before = hooks.goal_b;
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(hooks.goal_b == goals_before);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);

    for (const auto& c : grade_patch_cases)
        check_grade_patch(world, c);
}

void bind_ready(World& world, Navigator& navigator, Hooks& hooks, oa_ref32 goal) {
    navigator.unit = 1;
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, goal, world.window(), *world.game, hooks.navigator());
}

void check_precision() {
    const int32_t rows[][4] = {
        {33547264, 11584, -33547264, 0x08},
        {33558849, 11586, -33558849, 0x09},
        {64000000, 16000, -64000000, 0x09},
        {280830564, 33516, -280830564, 0x09},
        {1073676289, 65534, -1073676289, 0x09},
        {102556129, 20254, -102556129, 0x08},
    };
    for (const auto& row : rows) {
        World world(2, 2);
        world.game->sim_tick = 100;
        world.units[1].pos_x = row[0];
        world.units[1].pos_z = row[1];
        Navigator navigator{};
        navigator.goal = 9;
        navigator.point_count = 3;
        navigator.flags = 0;
        navigator.stamp = 0;
        Hooks hooks;
        hooks.sample_return = 1;
        hooks.sample.x = row[2];
        hooks.sample.z = 0;
        bind_ready(world, navigator, hooks, 9);
        OA_CHECK(navigator.flags == static_cast<uint8_t>(row[3]));
    }
}

void check_bind_edges() {
    World world(2, 2);
    world.game->sim_tick = 100;
    world.game->ai_search = 7;
    UnitWindow units = world.window();
    Navigator navigator{};
    navigator.goal = 7;
    path_init_navigator(navigator, &world.units[1], units);
    OA_CHECK(navigator.goal == 0u);
    OA_CHECK(navigator.unit == 1u);

    Hooks hooks;
    hooks.marked_bits = 0;
    path_set_goal(navigator, 4, hooks.navigator());
    OA_CHECK(navigator.goal == 4u);
    OA_CHECK(hooks.marked_bits == 0u);

    navigator.goal = 5;
    navigator.flags = 1;
    navigator.stamp = 100;
    hooks.marked_bits = 0;
    hooks.active = -1;
    bind_ready(world, navigator, hooks, 0);
    OA_CHECK(hooks.search_seen == 7u);
    OA_CHECK(hooks.marked_goal == 5u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(navigator.goal == 0u);
    OA_CHECK(hooks.active == 0);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.goal = 1;
    navigator.flags = 0xff;
    navigator.point_count = 0;
    navigator.stamp = 100;
    hooks.sample_return = 0;
    bind_ready(world, navigator, hooks, 2);
    OA_CHECK(navigator.flags == 0xfeu);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = -458752;
    world.units[1].pos_z = -196608;
    world.units[1].node_list = 0;
    store_word(navigator.points + 0, -8);
    store_word(navigator.points + 2, -6);
    store_word(navigator.points + 4, 0);
    hooks.sample_return = 1;
    hooks.sample.x = -458752;
    hooks.sample.z = -524288;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x09u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    store_word(navigator.points + 0, -4);
    store_word(navigator.points + 2, -4);
    store_word(navigator.points + 4, -6);
    hooks.sample.x = -131072;
    hooks.sample.z = -196608;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    store_word(navigator.points + 0, 0);
    store_word(navigator.points + 2, 0);
    store_word(navigator.points + 4, 0);
    hooks.sample.x = 0;
    hooks.sample.z = 0;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.goal = 9;
    navigator.stamp = 100;
    world.units[1].node_list = 1;
    world.units[1].pos_x = 0x00050000;
    world.units[1].pos_z = 0x00070000;
    hooks.sample.x = 0x00090000;
    hooks.sample.z = 0x000b0000;
    hooks.sample_return = 1;
    hooks.marks = {0x10000000u, 0x10000000u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK(navigator.anchor_x == 5);
    OA_CHECK(navigator.anchor_z == 7);
    OA_CHECK(navigator.goal_cell_x == 9);
    OA_CHECK(navigator.goal_cell_z == 11);
    OA_CHECK(navigator.flags == 0x09u);

    navigator.flags = 1;
    navigator.point_count = 0;
    navigator.anchor_x = 0;
    navigator.anchor_z = 0;
    navigator.goal = 9;
    hooks.marks = {0x10000000u, 0x10000000u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 0);
    OA_CHECK(navigator.anchor_x == 0);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.goal = 9;
    world.units[1].node_list = 1;
    hooks.sample_return = 0x100;
    hooks.marks = {0u, 0u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK((navigator.flags & 1u) == 1u);
}

void level_plots(World& world, uint8_t height) {
    for (MapPlot& plot : world.plots) {
        plot.low_height = height;
        plot.high_height = height;
        plot.marks = 0;
        plot.feature = 0xffff;
        plot.ground_unit = 0;
    }
}

void check_grade_edges() {
    World world(4, 4);
    MovementClass move_class = open_class();
    OA_CHECK(map_grade_rect(move_class, 0, -1, 1, 0, nullptr, world.terrain()) == 0);
    OA_CHECK(map_grade_rect(move_class, 0, 3, 1, 1, nullptr, world.terrain()) == 0);

    level_plots(world, 0);
    world.units[1].flags = 0;
    world.units[1].motion = 0;
    world.units[1].def = 1;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    world.plots[0].ground_unit = 0;

    world.units[1].flags = 0x01000000;
    world.units[1].motion = 1;
    world.motions[0].stamp = 10;
    move_class.far_tick = 10;
    move_class.near_tick = 100;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 2);
    world.plots[0].ground_unit = 0;
    world.units[1].motion = 0;
    move_class.far_tick = 0;
    move_class.near_tick = 0;

    world.game->sea_level = 10;
    level_plots(world, 10);
    move_class.max_water_depth = 0;
    move_class.min_water_depth = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    move_class.max_water_depth = 10000;
    move_class.min_water_depth = -10000;

    world.game->sea_level = 0;
    level_plots(world, 10);
    world.plots[0].high_height = 15;
    move_class.bad_slope = 5;
    move_class.max_slope = 4;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);

    world.game->sea_level = 20;
    level_plots(world, 10);
    world.plots[0].high_height = 15;
    move_class.bad_slope = 0;
    move_class.max_slope = 255;
    move_class.bad_water_slope = 5;
    move_class.max_water_slope = 4;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 6);
    move_class.bad_water_slope = 255;
    move_class.max_water_slope = 255;

    world.game->sea_level = 0;
    level_plots(world, 0);
    world.plots[0].high_height = 5;
    move_class.bad_slope = 3;
    move_class.max_slope = 5;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 4);
    move_class.bad_slope = 255;
    move_class.max_slope = 255;

    world.game->sea_level = 10;
    level_plots(world, 10);
    world.plots[0].marks = 0x8000;
    move_class.bad_max_water_depth = 0;
    move_class.bad_min_water_depth = 0;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 7);
    move_class.bad_max_water_depth = 10000;
    move_class.bad_min_water_depth = -10000;

    level_plots(world, 10);
    world.game->sea_level = 10;
    move_class.min_water_depth = 0;
    move_class.bad_min_water_depth = 5;
    move_class.max_water_depth = 10000;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 1, 1, nullptr, world.terrain()) == 4);
    move_class.min_water_depth = -10000;
    move_class.bad_min_water_depth = -10000;

    world.game->sea_level = 0;
    level_plots(world, 0);
    world.plots[0].high_height = 8;
    move_class.bad_slope = 5;
    move_class.max_slope = 10;
    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.units[1].motion = 0;
    world.defs[1].capability_flags = 0x40000000;
    world.plots[1].ground_unit = 1;
    world.plots[1].marks = 0x2000;
    OA_CHECK(map_grade_rect(move_class, 0, 0, 2, 1, nullptr, world.terrain()) == 3);
}

void block_plot(World& world, int32_t index) {
    world.features[0].flags = 0x20;
    world.plots[static_cast<std::size_t>(index)].feature = 0;
}

// clang-format off
// Reference cases, generated: set tjnrhnqjhp, 59 cases. Do not edit by hand.
enum RectDirectBuffer : int8_t { rect_direct_grader, rect_direct_plots, rect_direct_game, rect_direct_features, rect_direct_units, rect_direct_motions, rect_direct_definitions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RectDirectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RectDirectCase {
    const char* name{};
    RectDirectRef class_ref{};
    int32_t x{};
    int32_t z{};
    int32_t width{};
    int32_t height{};
    int16_t grader_footprint_x{};
    int16_t grader_footprint_z{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    RectDirectRef grader_noted{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    RectDirectRef game_feature_defs{};
    RectDirectRef game_units_begin{};
    RectDirectRef game_units_end{};
    RectDirectRef game_plots{};
    RectDirectRef units_u2_motion{};
    RectDirectRef units_u3_motion{};
    RectDirectRef units_u5_motion{};
    RectDirectRef units_u6_motion{};
    RectDirectRef units_u1_def{};
    RectDirectRef units_u2_def{};
    RectDirectRef units_u3_def{};
    RectDirectRef units_u4_def{};
    RectDirectRef units_u5_def{};
    RectDirectRef units_u6_def{};
    RectDirectRef game_ptr{};
    int32_t result{};
};
inline constexpr RectDirectCase rect_direct_cases[] = {
    {"1 by 1 at 0, 0", {rect_direct_grader, 0}, 0, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 1, 0", {rect_direct_grader, 0}, 1, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 2, 0", {rect_direct_grader, 0}, 2, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 1},
    {"1 by 1 at 3, 0", {rect_direct_grader, 0}, 3, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 4, 0", {rect_direct_grader, 0}, 4, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 5, 0", {rect_direct_grader, 0}, 5, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 6, 0", {rect_direct_grader, 0}, 6, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 7, 0", {rect_direct_grader, 0}, 7, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 8, 0", {rect_direct_grader, 0}, 8, 0, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 0, 1", {rect_direct_grader, 0}, 0, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 1, 1", {rect_direct_grader, 0}, 1, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 2, 1", {rect_direct_grader, 0}, 2, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 1},
    {"1 by 1 at 3, 1", {rect_direct_grader, 0}, 3, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 4, 1", {rect_direct_grader, 0}, 4, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 5, 1", {rect_direct_grader, 0}, 5, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 6, 1", {rect_direct_grader, 0}, 6, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 7, 1", {rect_direct_grader, 0}, 7, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 8, 1", {rect_direct_grader, 0}, 8, 1, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 0, 2", {rect_direct_grader, 0}, 0, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 3},
    {"1 by 1 at 1, 2", {rect_direct_grader, 0}, 1, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 2},
    {"1 by 1 at 2, 2", {rect_direct_grader, 0}, 2, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 3, 2", {rect_direct_grader, 0}, 3, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 4, 2", {rect_direct_grader, 0}, 4, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 5, 2", {rect_direct_grader, 0}, 5, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 6, 2", {rect_direct_grader, 0}, 6, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 7, 2", {rect_direct_grader, 0}, 7, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 8, 2", {rect_direct_grader, 0}, 8, 2, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 0, 3", {rect_direct_grader, 0}, 0, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 4},
    {"1 by 1 at 1, 3", {rect_direct_grader, 0}, 1, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 2, 3", {rect_direct_grader, 0}, 2, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 3, 3", {rect_direct_grader, 0}, 3, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 4, 3", {rect_direct_grader, 0}, 4, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 5, 3", {rect_direct_grader, 0}, 5, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 6, 3", {rect_direct_grader, 0}, 6, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 7, 3", {rect_direct_grader, 0}, 7, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 8, 3", {rect_direct_grader, 0}, 8, 3, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 0, 4", {rect_direct_grader, 0}, 0, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 1, 4", {rect_direct_grader, 0}, 1, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 4},
    {"1 by 1 at 2, 4", {rect_direct_grader, 0}, 2, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 3, 4", {rect_direct_grader, 0}, 3, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"1 by 1 at 4, 4", {rect_direct_grader, 0}, 4, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 4},
    {"1 by 1 at 5, 4", {rect_direct_grader, 0}, 5, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 1 at 6, 4", {rect_direct_grader, 0}, 6, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 7},
    {"1 by 1 at 7, 4", {rect_direct_grader, 0}, 7, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 4},
    {"1 by 1 at 8, 4", {rect_direct_grader, 0}, 8, 4, 1, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 7},
    {"3 by 3 at 3, 5", {rect_direct_grader, 0}, 3, 5, 3, 3, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"2 by 2 at 0, 5", {rect_direct_grader, 0}, 0, 5, 2, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"2 by 2 at 4, 6", {rect_direct_grader, 0}, 4, 6, 2, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"3 by 2 at 5, 6", {rect_direct_grader, 0}, 5, 6, 3, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 1},
    {"2 by 2 at 1, 6", {rect_direct_grader, 0}, 1, 6, 2, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"9 by 1 at 0, 5", {rect_direct_grader, 0}, 0, 5, 9, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 6},
    {"9 by 9 at 0, 0", {rect_direct_grader, 0}, 0, 0, 9, 9, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"10 by 1 at 0, 5", {rect_direct_grader, 0}, 0, 5, 10, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 2 at 0, 8", {rect_direct_grader, 0}, 0, 8, 1, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"2 by 1 at -1, 5", {rect_direct_grader, 0}, -1, 5, 2, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"1 by 2 at 3, -1", {rect_direct_grader, 0}, 3, -1, 1, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 0},
    {"0 by 1 at 3, 5", {rect_direct_grader, 0}, 3, 5, 0, 1, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 7},
    {"1 by 0 at 3, 5", {rect_direct_grader, 0}, 3, 5, 1, 0, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 7},
    {"2 by 2 at 7, 3", {rect_direct_grader, 0}, 7, 3, 2, 2, 1, 1, 100u, 10u, {rect_direct_units, 1560}, 10, 10, 50u, 3, {rect_direct_features, 0}, {rect_direct_units, 0}, {rect_direct_units, 2184}, {rect_direct_plots, 0}, {rect_direct_motions, 88}, {rect_direct_motions, 132}, {rect_direct_motions, 220}, {rect_direct_motions, 264}, {rect_direct_definitions, 768}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_definitions, 0}, {rect_direct_game, 0}, 4},
};
// End of reference cases tjnrhnqjhp.

// Reference cases, generated: set msxgqhkkwz, 59 cases. Do not edit by hand.
enum RectWindowBuffer : int8_t { rect_window_grader, rect_window_plots, rect_window_game, rect_window_features, rect_window_units, rect_window_motions, rect_window_definitions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RectWindowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RectWindowCase {
    const char* name{};
    RectWindowRef class_ref{};
    int32_t x{};
    int32_t z{};
    int32_t width{};
    int32_t height{};
    int16_t grader_footprint_x{};
    int16_t grader_footprint_z{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    RectWindowRef grader_noted{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    RectWindowRef game_feature_defs{};
    RectWindowRef game_units_begin{};
    RectWindowRef game_units_end{};
    RectWindowRef game_plots{};
    RectWindowRef units_u2_motion{};
    RectWindowRef units_u3_motion{};
    RectWindowRef units_u5_motion{};
    RectWindowRef units_u6_motion{};
    RectWindowRef units_u1_def{};
    RectWindowRef units_u2_def{};
    RectWindowRef units_u3_def{};
    RectWindowRef units_u4_def{};
    RectWindowRef units_u5_def{};
    RectWindowRef units_u6_def{};
    RectWindowRef game_ptr{};
    int32_t result{};
};
inline constexpr RectWindowCase rect_window_cases[] = {
    {"1 by 1 at 0, 0", {rect_window_grader, 0}, 0, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 1, 0", {rect_window_grader, 0}, 1, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 2, 0", {rect_window_grader, 0}, 2, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 1},
    {"1 by 1 at 3, 0", {rect_window_grader, 0}, 3, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 4, 0", {rect_window_grader, 0}, 4, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 5, 0", {rect_window_grader, 0}, 5, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 6, 0", {rect_window_grader, 0}, 6, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 7, 0", {rect_window_grader, 0}, 7, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 8, 0", {rect_window_grader, 0}, 8, 0, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 0, 1", {rect_window_grader, 0}, 0, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 1, 1", {rect_window_grader, 0}, 1, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 2, 1", {rect_window_grader, 0}, 2, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 1},
    {"1 by 1 at 3, 1", {rect_window_grader, 0}, 3, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 4, 1", {rect_window_grader, 0}, 4, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 5, 1", {rect_window_grader, 0}, 5, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 6, 1", {rect_window_grader, 0}, 6, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 7, 1", {rect_window_grader, 0}, 7, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 8, 1", {rect_window_grader, 0}, 8, 1, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 0, 2", {rect_window_grader, 0}, 0, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 3},
    {"1 by 1 at 1, 2", {rect_window_grader, 0}, 1, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 2},
    {"1 by 1 at 2, 2", {rect_window_grader, 0}, 2, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 3, 2", {rect_window_grader, 0}, 3, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 4, 2", {rect_window_grader, 0}, 4, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 5, 2", {rect_window_grader, 0}, 5, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 6, 2", {rect_window_grader, 0}, 6, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 7, 2", {rect_window_grader, 0}, 7, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 8, 2", {rect_window_grader, 0}, 8, 2, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 0, 3", {rect_window_grader, 0}, 0, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 4},
    {"1 by 1 at 1, 3", {rect_window_grader, 0}, 1, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 2, 3", {rect_window_grader, 0}, 2, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 3, 3", {rect_window_grader, 0}, 3, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 4, 3", {rect_window_grader, 0}, 4, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 5, 3", {rect_window_grader, 0}, 5, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 6, 3", {rect_window_grader, 0}, 6, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 7, 3", {rect_window_grader, 0}, 7, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 8, 3", {rect_window_grader, 0}, 8, 3, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 0, 4", {rect_window_grader, 0}, 0, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 1, 4", {rect_window_grader, 0}, 1, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 4},
    {"1 by 1 at 2, 4", {rect_window_grader, 0}, 2, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 3, 4", {rect_window_grader, 0}, 3, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"1 by 1 at 4, 4", {rect_window_grader, 0}, 4, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 4},
    {"1 by 1 at 5, 4", {rect_window_grader, 0}, 5, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 1 at 6, 4", {rect_window_grader, 0}, 6, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 7},
    {"1 by 1 at 7, 4", {rect_window_grader, 0}, 7, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 4},
    {"1 by 1 at 8, 4", {rect_window_grader, 0}, 8, 4, 1, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 7},
    {"3 by 3 at 3, 5", {rect_window_grader, 0}, 3, 5, 3, 3, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"2 by 2 at 0, 5", {rect_window_grader, 0}, 0, 5, 2, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"2 by 2 at 4, 6", {rect_window_grader, 0}, 4, 6, 2, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"3 by 2 at 5, 6", {rect_window_grader, 0}, 5, 6, 3, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 1},
    {"2 by 2 at 1, 6", {rect_window_grader, 0}, 1, 6, 2, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"9 by 1 at 0, 5", {rect_window_grader, 0}, 0, 5, 9, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 6},
    {"9 by 9 at 0, 0", {rect_window_grader, 0}, 0, 0, 9, 9, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"10 by 1 at 0, 5", {rect_window_grader, 0}, 0, 5, 10, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 2 at 0, 8", {rect_window_grader, 0}, 0, 8, 1, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"2 by 1 at -1, 5", {rect_window_grader, 0}, -1, 5, 2, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"1 by 2 at 3, -1", {rect_window_grader, 0}, 3, -1, 1, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 0},
    {"0 by 1 at 3, 5", {rect_window_grader, 0}, 3, 5, 0, 1, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 7},
    {"1 by 0 at 3, 5", {rect_window_grader, 0}, 3, 5, 1, 0, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 7},
    {"2 by 2 at 7, 3", {rect_window_grader, 0}, 7, 3, 2, 2, 1, 1, 100u, 10u, {rect_window_units, 1560}, 10, 10, 50u, 3, {rect_window_features, 0}, {rect_window_units, 0}, {rect_window_units, 2184}, {rect_window_plots, 0}, {rect_window_motions, 88}, {rect_window_motions, 132}, {rect_window_motions, 220}, {rect_window_motions, 264}, {rect_window_definitions, 768}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_definitions, 0}, {rect_window_game, 0}, 4},
};
// End of reference cases msxgqhkkwz.

// Reference cases, generated: set ygyvhktsnr, 55 cases. Do not edit by hand.
enum EdgesDirectBuffer : int8_t { edges_direct_grader, edges_direct_plots, edges_direct_game, edges_direct_features, edges_direct_units, edges_direct_motions, edges_direct_definitions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EdgesDirectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EdgesDirectCase {
    const char* name{};
    EdgesDirectRef class_ref{};
    int32_t x{};
    int32_t z{};
    int16_t grader_footprint_x{};
    int16_t grader_footprint_z{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    EdgesDirectRef grader_noted{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    EdgesDirectRef game_feature_defs{};
    EdgesDirectRef game_units_begin{};
    EdgesDirectRef game_units_end{};
    EdgesDirectRef game_plots{};
    EdgesDirectRef units_u2_motion{};
    EdgesDirectRef units_u3_motion{};
    EdgesDirectRef units_u5_motion{};
    EdgesDirectRef units_u6_motion{};
    EdgesDirectRef units_u1_def{};
    EdgesDirectRef units_u2_def{};
    EdgesDirectRef units_u3_def{};
    EdgesDirectRef units_u4_def{};
    EdgesDirectRef units_u5_def{};
    EdgesDirectRef units_u6_def{};
    EdgesDirectRef game_ptr{};
    int32_t result{};
};
inline constexpr EdgesDirectCase edges_direct_cases[] = {
    {"1 by 1 at 0, 6", {edges_direct_grader, 0}, 0, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 1, 6", {edges_direct_grader, 0}, 1, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 2, 6", {edges_direct_grader, 0}, 2, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 3, 6", {edges_direct_grader, 0}, 3, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 4, 6", {edges_direct_grader, 0}, 4, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 6},
    {"1 by 1 at 5, 6", {edges_direct_grader, 0}, 5, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 6, 6", {edges_direct_grader, 0}, 6, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 7, 6", {edges_direct_grader, 0}, 7, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 8, 6", {edges_direct_grader, 0}, 8, 6, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 0, 7", {edges_direct_grader, 0}, 0, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 1, 7", {edges_direct_grader, 0}, 1, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 2, 7", {edges_direct_grader, 0}, 2, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 0},
    {"1 by 1 at 3, 7", {edges_direct_grader, 0}, 3, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 4, 7", {edges_direct_grader, 0}, 4, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 7},
    {"1 by 1 at 5, 7", {edges_direct_grader, 0}, 5, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 6, 7", {edges_direct_grader, 0}, 6, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 1},
    {"1 by 1 at 7, 7", {edges_direct_grader, 0}, 7, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 8, 7", {edges_direct_grader, 0}, 8, 7, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 0, 8", {edges_direct_grader, 0}, 0, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 1, 8", {edges_direct_grader, 0}, 1, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 2, 8", {edges_direct_grader, 0}, 2, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 3, 8", {edges_direct_grader, 0}, 3, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 4, 8", {edges_direct_grader, 0}, 4, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 5, 8", {edges_direct_grader, 0}, 5, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 6, 8", {edges_direct_grader, 0}, 6, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 7, 8", {edges_direct_grader, 0}, 7, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 8, 8", {edges_direct_grader, 0}, 8, 8, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 0, 5", {edges_direct_grader, 0}, 0, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 1, 5", {edges_direct_grader, 0}, 1, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 2, 5", {edges_direct_grader, 0}, 2, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 3, 5", {edges_direct_grader, 0}, 3, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 4, 5", {edges_direct_grader, 0}, 4, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 5, 5", {edges_direct_grader, 0}, 5, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 6, 5", {edges_direct_grader, 0}, 6, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 7, 5", {edges_direct_grader, 0}, 7, 5, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 0, 6", {edges_direct_grader, 0}, 0, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 1, 6", {edges_direct_grader, 0}, 1, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 0},
    {"2 by 2 at 2, 6", {edges_direct_grader, 0}, 2, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 0},
    {"2 by 2 at 3, 6", {edges_direct_grader, 0}, 3, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 4, 6", {edges_direct_grader, 0}, 4, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 5, 6", {edges_direct_grader, 0}, 5, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 1},
    {"2 by 2 at 6, 6", {edges_direct_grader, 0}, 6, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 1},
    {"2 by 2 at 7, 6", {edges_direct_grader, 0}, 7, 6, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 0, 7", {edges_direct_grader, 0}, 0, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 1, 7", {edges_direct_grader, 0}, 1, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 0},
    {"2 by 2 at 2, 7", {edges_direct_grader, 0}, 2, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 0},
    {"2 by 2 at 3, 7", {edges_direct_grader, 0}, 3, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 4, 7", {edges_direct_grader, 0}, 4, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"2 by 2 at 5, 7", {edges_direct_grader, 0}, 5, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 1},
    {"2 by 2 at 6, 7", {edges_direct_grader, 0}, 6, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 1},
    {"2 by 2 at 7, 7", {edges_direct_grader, 0}, 7, 7, 2, 2, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 8, 3", {edges_direct_grader, 0}, 8, 3, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 7, 4", {edges_direct_grader, 0}, 7, 4, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 4, 0", {edges_direct_grader, 0}, 4, 0, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
    {"1 by 1 at 5, 1", {edges_direct_grader, 0}, 5, 1, 1, 1, 100u, 10u, {edges_direct_units, 1560}, 10, 10, 50u, 3, {edges_direct_features, 0}, {edges_direct_units, 0}, {edges_direct_units, 2184}, {edges_direct_plots, 0}, {edges_direct_motions, 88}, {edges_direct_motions, 132}, {edges_direct_motions, 220}, {edges_direct_motions, 264}, {edges_direct_definitions, 768}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_definitions, 0}, {edges_direct_game, 0}, 4},
};
// End of reference cases ygyvhktsnr.

// Reference cases, generated: set gypmjzvzmj, 55 cases. Do not edit by hand.
enum EdgesWindowBuffer : int8_t { edges_window_grader, edges_window_plots, edges_window_game, edges_window_features, edges_window_units, edges_window_motions, edges_window_definitions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EdgesWindowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EdgesWindowCase {
    const char* name{};
    EdgesWindowRef class_ref{};
    int32_t x{};
    int32_t z{};
    int16_t grader_footprint_x{};
    int16_t grader_footprint_z{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    EdgesWindowRef grader_noted{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    EdgesWindowRef game_feature_defs{};
    EdgesWindowRef game_units_begin{};
    EdgesWindowRef game_units_end{};
    EdgesWindowRef game_plots{};
    EdgesWindowRef units_u2_motion{};
    EdgesWindowRef units_u3_motion{};
    EdgesWindowRef units_u5_motion{};
    EdgesWindowRef units_u6_motion{};
    EdgesWindowRef units_u1_def{};
    EdgesWindowRef units_u2_def{};
    EdgesWindowRef units_u3_def{};
    EdgesWindowRef units_u4_def{};
    EdgesWindowRef units_u5_def{};
    EdgesWindowRef units_u6_def{};
    EdgesWindowRef game_ptr{};
    int32_t result{};
};
inline constexpr EdgesWindowCase edges_window_cases[] = {
    {"1 by 1 at 0, 6", {edges_window_grader, 0}, 0, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 1, 6", {edges_window_grader, 0}, 1, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 2, 6", {edges_window_grader, 0}, 2, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 3, 6", {edges_window_grader, 0}, 3, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 4, 6", {edges_window_grader, 0}, 4, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 6},
    {"1 by 1 at 5, 6", {edges_window_grader, 0}, 5, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 6, 6", {edges_window_grader, 0}, 6, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 7, 6", {edges_window_grader, 0}, 7, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 8, 6", {edges_window_grader, 0}, 8, 6, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 0, 7", {edges_window_grader, 0}, 0, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 1, 7", {edges_window_grader, 0}, 1, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 2, 7", {edges_window_grader, 0}, 2, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 0},
    {"1 by 1 at 3, 7", {edges_window_grader, 0}, 3, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 4, 7", {edges_window_grader, 0}, 4, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 7},
    {"1 by 1 at 5, 7", {edges_window_grader, 0}, 5, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 6, 7", {edges_window_grader, 0}, 6, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 1},
    {"1 by 1 at 7, 7", {edges_window_grader, 0}, 7, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 8, 7", {edges_window_grader, 0}, 8, 7, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 0, 8", {edges_window_grader, 0}, 0, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 1, 8", {edges_window_grader, 0}, 1, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 2, 8", {edges_window_grader, 0}, 2, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 3, 8", {edges_window_grader, 0}, 3, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 4, 8", {edges_window_grader, 0}, 4, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 5, 8", {edges_window_grader, 0}, 5, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 6, 8", {edges_window_grader, 0}, 6, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 7, 8", {edges_window_grader, 0}, 7, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 8, 8", {edges_window_grader, 0}, 8, 8, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 0, 5", {edges_window_grader, 0}, 0, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 1, 5", {edges_window_grader, 0}, 1, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 2, 5", {edges_window_grader, 0}, 2, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 3, 5", {edges_window_grader, 0}, 3, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 4, 5", {edges_window_grader, 0}, 4, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 5, 5", {edges_window_grader, 0}, 5, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 6, 5", {edges_window_grader, 0}, 6, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 7, 5", {edges_window_grader, 0}, 7, 5, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 0, 6", {edges_window_grader, 0}, 0, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 1, 6", {edges_window_grader, 0}, 1, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 0},
    {"2 by 2 at 2, 6", {edges_window_grader, 0}, 2, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 0},
    {"2 by 2 at 3, 6", {edges_window_grader, 0}, 3, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 4, 6", {edges_window_grader, 0}, 4, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 5, 6", {edges_window_grader, 0}, 5, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 1},
    {"2 by 2 at 6, 6", {edges_window_grader, 0}, 6, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 1},
    {"2 by 2 at 7, 6", {edges_window_grader, 0}, 7, 6, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 0, 7", {edges_window_grader, 0}, 0, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 1, 7", {edges_window_grader, 0}, 1, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 0},
    {"2 by 2 at 2, 7", {edges_window_grader, 0}, 2, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 0},
    {"2 by 2 at 3, 7", {edges_window_grader, 0}, 3, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 4, 7", {edges_window_grader, 0}, 4, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"2 by 2 at 5, 7", {edges_window_grader, 0}, 5, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 1},
    {"2 by 2 at 6, 7", {edges_window_grader, 0}, 6, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 1},
    {"2 by 2 at 7, 7", {edges_window_grader, 0}, 7, 7, 2, 2, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 8, 3", {edges_window_grader, 0}, 8, 3, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 7, 4", {edges_window_grader, 0}, 7, 4, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 4, 0", {edges_window_grader, 0}, 4, 0, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
    {"1 by 1 at 5, 1", {edges_window_grader, 0}, 5, 1, 1, 1, 100u, 10u, {edges_window_units, 1560}, 10, 10, 50u, 3, {edges_window_features, 0}, {edges_window_units, 0}, {edges_window_units, 2184}, {edges_window_plots, 0}, {edges_window_motions, 88}, {edges_window_motions, 132}, {edges_window_motions, 220}, {edges_window_motions, 264}, {edges_window_definitions, 768}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_definitions, 0}, {edges_window_game, 0}, 4},
};
// End of reference cases gypmjzvzmj.
// clang-format on

/// The map behind the recorded rectangles and footprints.
///
/// Rows 0 to 4 hold one kind of cell each: features and continuations, one of
/// them to an anchor without a feature, then gates and occupants, then water,
/// slopes and roads. Open ground follows, with a blocking and a decaying
/// feature and a road.
template <class Case>
World graded_map(const Case& c) {
    constexpr int32_t plain = 0xffff;
    World world(c.game_tiles_x, c.game_tiles_y);
    world.game->sea_level = c.game_sea;
    world.game->feature_def_count = c.game_feature_count;
    for (MapPlot& plot : world.plots) {
        plot.low_height = 60;
        plot.high_height = 60;
    }
    const auto at = [&](int32_t x, int32_t z) -> MapPlot& {
        return world.plots[static_cast<std::size_t>(z * c.game_tiles_x + x)];
    };
    const auto feature = [&](int32_t x, int32_t z, int32_t word, uint8_t back_x, uint8_t back_z) {
        at(x, z).feature = static_cast<uint16_t>(word);
        at(x, z).back_x = back_x;
        at(x, z).back_z = back_z;
    };
    feature(1, 0, 0, 0, 0);
    feature(2, 0, 1, 0, 0);
    feature(3, 0, 2, 0, 0);
    feature(4, 0, 0xfffe, 1, 0);
    feature(1, 1, 0xfffe, 0, 1);
    feature(2, 1, 0xfffe, 0, 1);
    feature(5, 0, plain, 0, 0);
    feature(5, 1, 0xfffe, 0, 1);
    feature(6, 1, 0xfffa, 0, 0);
    feature(7, 1, 3, 0, 0);
    feature(2, 7, 0, 0, 0);
    feature(6, 7, 1, 0, 0);

    const uint16_t occupants[] = {1, 2, 3, 4, 5, 6, 7, 1};
    for (int32_t x = 0; x < 8; ++x)
        at(x, 2).ground_unit = occupants[x];
    at(0, 2).marks = 0x2000;

    const auto ground = [&](int32_t x, int32_t z, uint8_t low, uint8_t high, uint16_t marks) {
        at(x, z).low_height = low;
        at(x, z).high_height = high;
        at(x, z).marks = marks;
    };
    ground(0, 3, 35, 35, 0x8000);
    ground(0, 4, 45, 45, 0);
    ground(1, 4, 35, 35, 0);
    ground(2, 4, 15, 15, 0);
    ground(3, 4, 60, 65, 0);
    ground(4, 4, 60, 68, 0);
    ground(5, 4, 60, 72, 0);
    ground(6, 4, 60, 68, 0x8000);
    ground(7, 4, 45, 55, 0);
    ground(8, 4, 60, 60, 0x8000);
    ground(4, 7, 60, 60, 0x8000);

    world.features.resize(3);
    world.features[0].flags = 0x20;
    world.features[1].flags = 0x20020;
    world.units.assign(8, KingdomsUnit{});
    for (std::size_t slot = 1; slot < 7; ++slot)
        world.units[slot].flags = 0x01000000;
    world.defs[1].capability_flags = 0x40000000;
    world.units[1].def = static_cast<oa_ref32>(c.units_u1_def.offset / 768);
    const uint32_t stamps[] = {0, 0, 50, 5, 0, 5, 100, 5};
    world.motions.resize(std::size(stamps));
    for (std::size_t slot = 0; slot < std::size(stamps); ++slot)
        world.motions[slot].stamp = stamps[slot];
    const auto motion = [](const auto& ref) { return static_cast<oa_ref32>(ref.offset / 44 + 1); };
    world.units[2].motion = motion(c.units_u2_motion);
    world.units[3].motion = motion(c.units_u3_motion);
    world.units[5].motion = motion(c.units_u5_motion);
    world.units[6].motion = motion(c.units_u6_motion);
    return world;
}

template <class Case>
MovementClass graded_class(const Case& c) {
    MovementClass grader;
    grader.footprint_x = c.grader_footprint_x;
    grader.footprint_z = c.grader_footprint_z;
    grader.max_water_depth = 30;
    grader.min_water_depth = -10000;
    grader.bad_max_water_depth = 10;
    grader.bad_min_water_depth = -10000;
    grader.max_slope = 10;
    grader.bad_slope = 5;
    grader.max_water_slope = 12;
    grader.bad_water_slope = 8;
    grader.near_tick = c.grader_near_tick;
    grader.far_tick = c.grader_far_tick;
    grader.noted_unit = static_cast<uint32_t>(c.grader_noted.offset / 312);
    return grader;
}

/// Every recorded case, each cell graded afresh.
template <class Cases, class Grade>
void check_without_window(const Cases& cases, Grade grade) {
    World world = graded_map(cases[0]);
    for (const auto& c : cases) {
        const int32_t got = grade(c, graded_class(c), nullptr, world.terrain());
        if (got != c.result)
            std::fprintf(stderr, "%s without a window: %d\n", c.name, got);
        OA_CHECK(got == c.result);
    }
}

/// Every recorded case with an empty window, then with one that keeps the
/// grades of the cases before it.
template <class Cases, class Grade>
void check_with_window(const Cases& cases, Grade grade) {
    World world = graded_map(cases[0]);
    CellGradeWindow kept{};
    map_clear_cell_window(kept, -1, -1);
    for (const auto& c : cases) {
        CellGradeWindow fresh{};
        map_clear_cell_window(fresh, -1, -1);
        const int32_t first = grade(c, graded_class(c), &fresh, world.terrain());
        const int32_t again = grade(c, graded_class(c), &kept, world.terrain());
        if (first != c.result || again != c.result)
            std::fprintf(stderr, "%s with a window: %d, %d\n", c.name, first, again);
        OA_CHECK(first == c.result);
        OA_CHECK(again == c.result);
    }
}

/// One map, graded with and without the window.
void check_graded_map() {
    const auto rectangle = [](const auto& c,
                              const MovementClass& grader,
                              CellGradeWindow* window,
                              const MapWorld& world) {
        return map_grade_rect(grader, c.x, c.z, c.width, c.height, window, world);
    };
    const auto footprint = [](const auto& c,
                              const MovementClass& grader,
                              CellGradeWindow* window,
                              const MapWorld& world) {
        return map_grade_rect_with_edges(grader, c.x, c.z, window, world);
    };
    check_without_window(rect_direct_cases, rectangle);
    check_with_window(rect_window_cases, rectangle);
    check_without_window(edges_direct_cases, footprint);
    check_with_window(edges_window_cases, footprint);
}

void check_edge_corners() {
    World wide(8, 8);
    MovementClass wide_class = open_class();
    wide_class.footprint_x = 2;
    wide_class.footprint_z = 2;
    const int32_t corners[] = {11, 20, 33, 12};
    for (int32_t index : corners) {
        block_plot(wide, index);
        OA_CHECK(map_grade_rect_with_edges(wide_class, 2, 2, nullptr, wide.terrain()) == 4);
        wide.plots[static_cast<std::size_t>(index)].feature = 0xffff;
    }
}

void open_unit(World& world, KingdomsUnit& unit) {
    unit.def = 1;
    unit.seat_byte = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;
    world.defs[1].max_slope = 255;
    world.sight[0] = 1;
}

void check_open_edges() {
    World narrow(1, 1);
    KingdomsUnit& one = narrow.units[1];
    one.footprint_x = 0;
    one.footprint_z = 0;
    one.seat_byte = 0;
    NavigatorSample at_bound;
    at_bound.x = 0x7ffff;
    at_bound.z = 0;
    OA_CHECK(map_footprint_is_open(one, at_bound, narrow.map()) == 1);
    at_bound.x = 0x80000;
    OA_CHECK(map_footprint_is_open(one, at_bound, narrow.map()) == 0);

    World world(4, 4);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 0;
    NavigatorSample position;
    position.x = 0x300000;
    position.z = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    position.x = 0;
    position.z = 0x300000;
    unit.footprint_x = 0;
    unit.footprint_z = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);

    position.x = 0;
    position.z = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.seat_byte = 16;
    world.sight[0] = 0xffff;
    world.plots[0].marks = 0x1000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[0].marks = 0;
    unit.seat_byte = 0;
    world.sight[0] = 1;

    world.game->sea_level = 0;
    world.plots[0].low_height = 10;
    world.plots[0].high_height = 15;
    world.defs[1].max_slope = 5;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);

    world.plots[0].low_height = 0;
    world.plots[0].high_height = 0;
    world.defs[1].max_slope = 255;
    world.defs[1].max_water_depth = 0;
    world.defs[1].min_water_depth = -10;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);

    world.defs[1].max_water_depth = 10;
    world.defs[1].min_water_depth = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;

    unit.flags = 0x01000000;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[0].ground_unit = 0;
    unit.flags = 0;

    world.game->feature_def_count = 2;
    world.plots[0].feature = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[0].feature = 0xffff;

    world.plots[1].feature = 0xfffe;
    world.plots[1].back_x = 1;
    world.plots[1].back_z = 0;
    world.plots[0].feature = 0xffff;
    position.x = 0x100000;
    world.features[0].flags = 0x20;
    world.plots[3].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
}

void check_landing() {
    for (const LandingCase& c : landing_cases) {
        World world(c.game_width, c.game_depth);
        world.game->sea_level = c.game_sea;
        world.game->feature_def_count = c.game_count;
        world.plots[7] = MapPlot{
            .ground_unit = c.terrain_ground0,
            .air_unit = c.terrain_air0,
            .high_height = c.terrain_high0,
            .low_height = c.terrain_low0,
            .feature = c.terrain_feature0,
            .back_z = c.terrain_backz0,
            .back_x = c.terrain_backx0,
            .marks = c.terrain_marks0
        };
        world.plots[8] = MapPlot{
            .ground_unit = c.terrain_ground1,
            .air_unit = c.terrain_air1,
            .high_height = c.terrain_high1,
            .low_height = c.terrain_low1,
            .feature = c.terrain_feature1,
            .back_z = c.terrain_backz1,
            .back_x = c.terrain_backx1,
            .marks = c.terrain_marks1
        };
        world.features[0].flags = c.features_bits0;
        world.features[1].flags = c.features_bits1;
        world.units[1].flags = c.units_flags1;
        world.units[2].flags = c.units_flags2;
        world.units[3].flags = c.units_flags3;
        KingdomsUnit& unit = world.units[1];
        unit.footprint_x = c.units_columns;
        unit.footprint_z = c.units_rows;
        unit.seat_byte = c.units_seat;
        unit.def = 1;
        KingdomsUnitDef& def = world.defs[1];
        def.max_water_depth = c.kind_deep;
        def.min_water_depth = c.kind_shallow;
        def.max_slope = c.kind_slope;
        def.max_water_slope = c.kind_wet_slope;
        def.trait_flags = c.kind_traits;
        std::copy(std::begin(c.sight_word), std::end(c.sight_word), world.sight.begin());
        NavigatorSample position{};
        position.x = c.point_x;
        position.y = c.point_y;
        position.z = c.point_z;
        const int32_t open = map_footprint_is_open(unit, position, world.map());
        if (open != c.result)
            std::fprintf(stderr, "%s: %d\n", c.name, open);
        OA_CHECK(open == c.result);
    }
}

void check_lists_and_overlap() {
    World world(2, 2);
    UnitWindow units = world.window();
    GridCell cell{};
    sim_link_grid_head(cell, world.units[3], units);
    sim_link_grid_head(cell, world.units[2], units);
    sim_link_grid_head(cell, world.units[1], units);
    sim_unlink_grid_unit(cell, world.units[3], units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(world.units[1].chain_next == 2u);
    OA_CHECK(world.units[2].chain_next == 0u);
    OA_CHECK(world.units[3].chain_next == 0u);

    GridCell again{};
    sim_link_grid_head(again, world.units[1], units);
    sim_link_grid_head(again, world.units[2], units);
    GridCell* linked = &again;
    sim_retarget_grid_link(world.units[1], &again, linked, units);
    OA_CHECK(again.head == 2u);
    OA_CHECK(world.units[2].chain_next == 1u);
    OA_CHECK(world.units[1].chain_next == 0u);

    KingdomsUnit left{};
    KingdomsUnit right{};
    right.flags = 1;
    left.pos_x = 0x7ffff;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
    left.pos_x = 0x80000;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 0);

    left.pos_x = 0;
    left.footprint_x = 1;
    left.footprint_z = 4;
    right.footprint_x = 1;
    right.footprint_z = 4;
    right.pos_z = 0x180000;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
}

void check_names() {
    bool saw_flyer = false;
    for (const std::string_view name : not_implemented_routines()) {
        OA_CHECK(name != "path_cell_from_world");
        OA_CHECK(name != "map_fill_grade_window");
        OA_CHECK(name != "sim_retarget_grid_link");
        if (name == "sim_step_flyers_second" || name == "sim_step_flyers_first")
            saw_flyer = true;
    }
    OA_CHECK(!saw_flyer);
}

#ifndef _WIN32
void call_missing_link() {
    World world(2, 2);
    GridCell cell{};
    cell.head = 5;
    sim_unlink_grid_unit(cell, world.units[1], world.window());
}

void call_unset_mark() {
    World world(2, 2);
    Navigator navigator{};
    navigator.goal = 1;
    NavigatorHooks hooks;
    path_set_goal(navigator, 2, hooks);
}

void call_null_cell() {
    World world(2, 2);
    GridCell cell{};
    GridCell* linked = &cell;
    sim_link_grid_head(cell, world.units[1], world.window());
    sim_retarget_grid_link(world.units[1], nullptr, linked, world.window());
}

void call_missing_nav() {
    World world(2, 2);
    Navigator navigator{};
    navigator.point_count = 3;
    Hooks hooks;
    hooks.sample_return = 1;
    path_bind_goal(navigator, 4, world.window(), *world.game, hooks.navigator());
}

void call_short_grades() {
    World world(4, 4);
    CellGradeWindow window{};
    std::span<int32_t> grades;
    map_fill_grade_window(open_grader(), 0, 0, 1, 1, grades, window, world_view(world));
}

void call_grade_match() {
    const MapWorld map{};
    (void)map_grade_rect(open_class(), 0, 0, 1, 1, nullptr, map);
}

void call_grade_plot() {
    World world(2, 2);
    MapWorld map = world.terrain();
    map.plots = nullptr;
    (void)map_grade_rect(open_class(), 0, 0, 1, 1, nullptr, map);
}

void call_grade_feature() {
    World world(2, 2);
    world.plots[0].feature = 0;
    MapWorld map = world.terrain();
    map.features = nullptr;
    (void)map_grade_rect(open_class(), 0, 0, 1, 1, nullptr, map);
}

void call_grade_definition() {
    World world(2, 2);
    world.units[1].flags = 0x01000000;
    world.units[1].def = 2;
    world.plots[0].ground_unit = 1;
    (void)map_grade_rect(open_class(), 0, 0, 1, 1, nullptr, world.terrain());
}

void call_grade_motion() {
    World world(2, 2);
    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.units[1].motion = 1;
    world.plots[0].ground_unit = 1;
    MapWorld map = world.terrain();
    map.motions = nullptr;
    (void)map_grade_rect(open_class(), 0, 0, 1, 1, nullptr, map);
}

void call_open_match() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    NavigatorSample position{};
    MoveMap map = world.map();
    map.game = nullptr;
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_definition() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.seat_byte = 0;
    unit.def = 0;
    world.sight[0] = 1;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, world.map());
}

void call_open_feature() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 1;
    world.plots[0].feature = 0;
    MoveMap map = world.map();
    map.features = nullptr;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_plot() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 1;
    MoveMap map = world.map();
    map.plot_count = 0;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_sight() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    MoveMap map = world.map();
    map.sight = nullptr;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_init_slot() {
    World world(2, 2);
    Navigator navigator{};
    path_init_navigator(navigator, &world.units[0], world.window());
}

void call_far_point() {
    World world(2, 2);
    Navigator navigator{};
    navigator.point_count = 80;
    Hooks hooks;
    hooks.sample_return = 1;
    path_bind_goal(navigator, 1, world.window(), *world.game, hooks.navigator());
}

void call_fill_north() {
    World world(4, 4);
    int32_t grades[1] = {};
    CellGradeWindow window{};
    map_fill_grade_window(open_grader(), 0, -1, 1, 1, grades, window, world_view(world));
}

void call_fill_no_plots() {
    World world(4, 4);
    int32_t grades[1] = {};
    CellGradeWindow window{};
    MapWorld view = world_view(world);
    view.plots = nullptr;
    map_fill_grade_window(open_grader(), 0, 0, 1, 1, grades, window, view);
}

void call_fill_east() {
    World world(4, 4);
    int32_t grades[2] = {};
    CellGradeWindow window{};
    map_fill_grade_window(open_grader(), 3, 0, 2, 1, grades, window, world_view(world));
}

void call_fill_south() {
    World world(4, 4);
    int32_t grades[2] = {};
    CellGradeWindow window{};
    map_fill_grade_window(open_grader(), 0, 3, 1, 2, grades, window, world_view(world));
}

void call_link_stray() {
    World world(2, 2);
    GridCell cell{};
    KingdomsUnit stray{};
    sim_link_grid_head(cell, stray, world.window());
}

void check_ends() {
    expect_end("sim_unlink_grid_unit: grid link\n", call_missing_link);
    expect_end("not implemented: mark_goal\n", call_unset_mark);
    expect_end("sim_retarget_grid_link: grid cell\n", call_null_cell);
    expect_end("path_bind_goal: navigator unit\n", call_missing_nav);
    expect_end("map_fill_grade_window: grade window\n", call_short_grades);
    expect_end("not implemented: match\n", call_grade_match);
    expect_end("not implemented: plots\n", call_grade_plot);
    expect_end("not implemented: feature_defs\n", call_grade_feature);
    expect_end("not implemented: unit_definition\n", call_grade_definition);
    expect_end("not implemented: motion\n", call_grade_motion);
    expect_end("map_footprint_is_open: match\n", call_open_match);
    expect_end("map_footprint_is_open: unit definition\n", call_open_definition);
    expect_end("map_footprint_is_open: feature definition\n", call_open_feature);
    expect_end("map_footprint_is_open: map plot\n", call_open_plot);
    expect_end("map_footprint_is_open: sight word\n", call_open_sight);
    expect_end("path_init_navigator: navigator unit\n", call_init_slot);
    expect_end("path_bind_goal: navigator points\n", call_far_point);
    expect_end("map_fill_grade_window: map plot\n", call_fill_north);
    expect_end("map_fill_grade_window: map plot\n", call_fill_east);
    expect_end("map_fill_grade_window: map plot\n", call_fill_south);
    expect_end("sim_link_grid_head: navigator unit\n", call_link_stray);
    expect_end("map_fill_grade_window: map plot\n", call_fill_no_plots);
}
#endif

void check_recorded() {
    for (const PathCellFromWorldCase& item : path_cell_from_world_cases) {
        const auto footprint_x = static_cast<int16_t>(item.footprints);
        const auto footprint_z = static_cast<int16_t>(item.footprints >> 16);
        OA_CHECK(
            path_cell_from_world(item.x, item.unused_y, item.z, footprint_x, footprint_z) ==
            item.result
        );
    }
    for (const UtilAddVec3Case& item : util_add_vec3_cases) {
        int32_t before[4] = {item.words_x, item.words_y, item.words_z, item.words_tail};
        uint8_t expect[16]{};
        std::memcpy(expect, before, sizeof expect);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const UtilAddVec3Change& change = util_add_vec3_changes[item.first_change + index];
            OA_CHECK(change.buffer == util_add_vec3_words);
            expect[change.offset] = change.value;
        }
        const int32_t addend[3] = {item.addend_x, item.addend_y, item.addend_z};
        int32_t dest[4]{};
        std::memcpy(dest, before, sizeof dest);
        OA_CHECK(util_add_vec3(dest, addend) == dest);
        OA_CHECK(item.result.buffer == util_add_vec3_words);
        OA_CHECK(item.result.offset == 0);
        OA_CHECK(std::memcmp(dest, expect, sizeof expect) == 0);
    }
    for (const SimVisitGridCellCase& item : sim_visit_grid_cell_cases) {
        GridCell cell{};
        OA_CHECK(item.cell_arg.buffer == sim_visit_grid_cell_cell);
        OA_CHECK(item.cell_arg.offset == 0);
        sim_visit_grid_cell(&cell);
    }
    for (const SimFootprintsOverlapCase& item : sim_footprints_overlap_cases) {
        KingdomsUnit left{};
        KingdomsUnit right{};
        left.pos_x = item.left_pos_x;
        left.pos_z = item.left_pos_z;
        left.footprint_x = item.left_footprint_x;
        left.footprint_z = item.left_footprint_z;
        right.pos_x = item.right_pos_x;
        right.pos_z = item.right_pos_z;
        right.footprint_x = item.right_footprint_x;
        right.footprint_z = item.right_footprint_z;
        right.flags = item.right_flags;
        OA_CHECK(sim_footprints_overlap(left, right, item.unused) == item.result);
    }
    for (const PathBindGoalCase& item : path_bind_goal_cases) {
        World world(2, 2);
        world.game->sim_tick = item.game_tick;
        world.game->ai_search = item.game_search;
        world.units[1].pos_x = item.unit_pos_x;
        world.units[1].pos_z = item.unit_pos_z;
        Navigator navigator{};
        navigator.goal = 9;
        navigator.point_count = item.navigator_point_count;
        navigator.flags = item.navigator_flags;
        navigator.stamp = item.navigator_stamp;
        Hooks hooks;
        hooks.sample_return = 1;
        hooks.sample.x = item.sample_x;
        hooks.sample.y = item.sample_y;
        hooks.sample.z = item.sample_z;
        bind_ready(world, navigator, hooks, 9);
        OA_CHECK(item.change_count == 1u);
        const PathBindGoalChange& change = path_bind_goal_changes[item.first_change];
        OA_CHECK(change.buffer == path_bind_goal_navigator);
        OA_CHECK(change.offset == 276u);
        OA_CHECK(navigator.flags == change.value);
        OA_CHECK(item.call_count == 4u);
        const PathBindGoalCall& marked = path_bind_goal_calls[item.first_call + 1];
        OA_CHECK(marked.called == path_bind_goal_calls_mark);
        OA_CHECK(marked.arguments[1].offset == 1024);
        const PathBindGoalCall& active = path_bind_goal_calls[item.first_call + 2];
        OA_CHECK(active.called == path_bind_goal_calls_active);
        OA_CHECK(active.arguments[1].offset == 1);
    }
}

struct FlightSample {
    std::span<const StepLocalFlyerCall> calls;
    const KingdomsUnit& unit;

    int32_t take(StepLocalFlyerCalled id, int buffer = -1, int offset = 0) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return 0;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == id);
        OA_CHECK(call.argument_count == (buffer == -1 ? 1 : 2));
        OA_CHECK(call.arguments[0].buffer == step_local_flyer_goal);
        OA_CHECK(call.arguments[0].offset == 0);
        if (buffer != -1) {
            OA_CHECK(call.arguments[1].buffer == buffer);
            OA_CHECK(call.arguments[1].offset == offset);
        }
        return static_cast<int32_t>(call.result.offset);
    }
};

void check_flight_sample() {
    namespace movement = oa::kingdoms::sim::movement;
    namespace map = oa::kingdoms::sim::map;
    for (const auto& c : flyer_has_goal_cases) {
        movement::FlyerPrefix prefix{};
        prefix.goal = c.flyer_goal.buffer == flyer_has_goal_goal
                          ? 7u
                          : static_cast<oa_ref32>(c.flyer_goal.offset);
        OA_CHECK(movement::path_flyer_has_goal(prefix) == c.result);
    }
    auto game = std::make_unique<KingdomsGame>();
    const KingdomsUnit unit{};
    const KingdomsUnitDef def{};
    for (const auto& c : step_local_flyer_cases) {
        LocalFlyer flyer{};
        auto& p = flyer.prefix;
        p.goal = c.flyer_goal.buffer == step_local_flyer_goal ? 7u : 0u;
        p.unit = 1;
        p.pos_x = c.flyer_x;
        p.pos_y = c.flyer_y;
        p.pos_z = c.flyer_z;
        p.heading = c.flyer_heading;
        flyer.carried = c.flyer_carried;
        flyer.flag = c.flyer_flag;
        movement::Motion motion{};
        motion.flags = c.motion_flags;

        auto expected = flyer;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (const auto& change :
             std::span{step_local_flyer_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == step_local_flyer_flyer);
            bytes[change.offset] = std::byte{change.value};
        }
        FlightSample log{
            std::span{step_local_flyer_calls}.subspan(c.first_call, c.call_count), unit
        };
        map::TrackHooks hooks{};
        hooks.context = &log;
        hooks.write_point = [](void* context, map::CellPoint& point) {
            static_cast<FlightSample*>(context)->take(
                step_local_flyer_calls_point, step_local_flyer_flyer, 12
            );
            point = {-1234, 5678, 9012};
        };
        hooks.cruise_kind = [](void* context) {
            return static_cast<FlightSample*>(context)->take(step_local_flyer_calls_kind);
        };
        hooks.hold_heading = [](void* context, uint16_t* heading) {
            *heading = 0xbeef;
            return static_cast<FlightSample*>(context)->take(
                step_local_flyer_calls_hold, step_local_flyer_flyer, 36
            );
        };
        hooks.notice = [](void* context, const KingdomsUnit& actor) {
            auto& sample = *static_cast<FlightSample*>(context);
            OA_CHECK(&actor == &sample.unit);
            return sample.take(step_local_flyer_calls_notice, step_local_flyer_unit);
        };
        movement::path_step_local_vtol(flyer, motion, *game, unit, def, 0, hooks);
        OA_CHECK(log.calls.empty());
        OA_CHECK(std::memcmp(&flyer, &expected, sizeof(flyer)) == 0);
    }
}

// clang-format off
// Reference cases, generated: set qgxxhmprpt, 5 cases. Do not edit by hand.
enum RemoteGoalBuffer : int8_t { remote_goal_path };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoteGoalCase {
    const char* name{};
    RemoteGoalRef nav{};
    uint32_t next{};
    uint32_t path_goal{};
    /// Index into remote_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remote_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RemoteGoalCase remote_goal_cases[] = {
    {"0 to 0", {remote_goal_path, 0}, 0u, 0u, 0, 0, 0, 0},
    {"0 to 9", {remote_goal_path, 0}, 9u, 0u, 0, 1, 0, 0},
    {"3 to 9", {remote_goal_path, 0}, 9u, 3u, 1, 1, 0, 1},
    {"9 to 9", {remote_goal_path, 0}, 9u, 9u, 2, 0, 1, 1},
    {"5 to 0", {remote_goal_path, 0}, 0u, 5u, 2, 1, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoteGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemoteGoalChange remote_goal_changes[] = {
    {remote_goal_path, 4, 0x09},
    {remote_goal_path, 4, 0x09},
    {remote_goal_path, 4, 0x00},
};
enum RemoteGoalCalled : uint8_t { remote_goal_calls_mark };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemoteGoalCall {
    RemoteGoalCalled called{};
    uint8_t argument_count{};
    RemoteGoalRef arguments[2]{};
    RemoteGoalRef result{};
};
inline constexpr RemoteGoalCall remote_goal_calls[] = {
    {remote_goal_calls_mark, 2, {{-1, 3}, {-1, 1024}}, {-1, 0}},
    {remote_goal_calls_mark, 2, {{-1, 9}, {-1, 1024}}, {-1, 0}},
    {remote_goal_calls_mark, 2, {{-1, 5}, {-1, 1024}}, {-1, 0}},
};
// End of reference cases qgxxhmprpt.
// clang-format on

void check_remote_goal() {
    for (const auto& row : remote_goal_cases) {
        Hooks hooks{};
        oa::kingdoms::sim::movement::RemotePath path{};
        path.goal = row.path_goal;
        auto expected = path;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = remote_goal_changes[row.first_change + i];
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        path_set_goal(path, row.next, hooks.navigator());
        OA_CHECK(std::memcmp(&path, &expected, sizeof path) == 0);
        OA_CHECK(hooks.log.size() == row.call_count);
        if (row.call_count) {
            const auto& args = remote_goal_calls[row.first_call].arguments;
            OA_CHECK(hooks.marked_goal == args[0].offset);
            OA_CHECK(hooks.marked_bits == args[1].offset);
        }
    }
}
} // namespace

int main() {
    check_remote_goal();
    check_cells_and_add();
    check_overlap();
    check_grid();
    check_grades();
    check_footprint();
    check_navigator();
    check_vtol_and_window();
    check_flight_sample();
    check_precision();
    check_recorded();
    check_bind_edges();
    check_grade_edges();
    check_edge_corners();
    check_graded_map();
    check_open_edges();
    check_landing();
    check_lists_and_overlap();
    check_names();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flying orders, their stored bytes and the unit links and range reads they request.
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/orders/air_patrol.hpp"
#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include "oa/kingdoms/sim/orders/vtol_flight.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::orders;
using map::CellPoint;

static_assert(std::is_same_v<OrderTarget, AirPatrolGoal>);
static_assert(std::is_same_v<OrderTarget, FlightGoal>);
static_assert(std::is_same_v<OrderTarget, AirGoal>);
static_assert(std::is_same_v<OrderTarget, map::AimPosition>);
static_assert(std::is_same_v<OrderTarget, movement::VtolGoal>);
static_assert(std::is_same_v<OrderTarget::Saved, movement::AirborneGoalRecord>);

// Reference cases, generated: set hsqkgnkmmz, 1 case. Do not edit by hand.
enum BearingBuffer : int8_t { bearing_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BearingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BearingCase {
    BearingRef goal_ref{};
    uint16_t value{};
    uint16_t goal_flags{};
    /// Index into bearing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BearingCase bearing_cases[] = {
    {{bearing_goal, 0}, 51948u, 35075u, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BearingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BearingChange bearing_changes[] = {
    {bearing_goal, 8, 0x43},
    {bearing_goal, 14, 0xec},
    {bearing_goal, 15, 0xca},
};

// End of reference cases hsqkgnkmmz.
// Reference cases, generated: set rgxqjsrvvx, 1 case. Do not edit by hand.
enum RadiusBuffer : int8_t { radius_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadiusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadiusCase {
    RadiusRef goal_ref{};
    int16_t value{};
    uint16_t goal_flags{};
    /// Index into radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RadiusCase radius_cases[] = {
    {{radius_goal, 0}, -721, 35075u, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadiusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadiusChange radius_changes[] = {
    {radius_goal, 8, 0x13},
    {radius_goal, 10, 0x2f},
    {radius_goal, 11, 0xfd},
};

// End of reference cases rgxqjsrvvx.
// Reference cases, generated: set tvzyzvppsg, 6 cases. Do not edit by hand.
enum AltitudeBuffer : int8_t { altitude_goal, altitude_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AltitudeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AltitudeCase {
    AltitudeRef goal_ref{};
    int16_t value{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    uint8_t game_sea{};
    AltitudeRef match{};
    /// Index into altitude_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into altitude_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AltitudeCase altitude_cases[] = {
    {{altitude_goal, 0}, 17, 32770u, {65536, 77, 196608}, 5u, {altitude_game, 0}, 0, 2, 0, 0},
    {{altitude_goal, 0}, -10, 33u, {65536, 77, 196608}, 8u, {altitude_game, 0}, 2, 6, 0, 1},
    {{altitude_goal, 0}, 12, 32u, {65536, 77, 196608}, 4u, {altitude_game, 0}, 8, 4, 1, 2},
    {{altitude_goal, 0}, 510, 32u, {65536, 77, 196608}, 0u, {altitude_game, 0}, 12, 6, 3, 2},
    {{altitude_goal, 0}, 32767, 32u, {65536, 77, 196608}, 1u, {altitude_game, 0}, 18, 5, 5, 1},
    {{altitude_goal, 0}, 85, 32u, {65536, 77, 196608}, 6u, {altitude_game, 0}, 23, 4, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AltitudeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AltitudeChange altitude_changes[] = {
    {altitude_goal, 8, 0x0a},  {altitude_goal, 12, 0x11}, {altitude_goal, 8, 0x29},
    {altitude_goal, 12, 0xf6}, {altitude_goal, 13, 0xff}, {altitude_goal, 42, 0x00},
    {altitude_goal, 44, 0xfe}, {altitude_goal, 45, 0xff}, {altitude_goal, 8, 0x28},
    {altitude_goal, 12, 0x0c}, {altitude_goal, 42, 0x00}, {altitude_goal, 44, 0x22},
    {altitude_goal, 8, 0x28},  {altitude_goal, 12, 0xfe}, {altitude_goal, 13, 0x01},
    {altitude_goal, 42, 0x00}, {altitude_goal, 44, 0xff}, {altitude_goal, 45, 0x01},
    {altitude_goal, 8, 0x28},  {altitude_goal, 12, 0xff}, {altitude_goal, 13, 0x7f},
    {altitude_goal, 42, 0x00}, {altitude_goal, 45, 0x80}, {altitude_goal, 8, 0x28},
    {altitude_goal, 12, 0x55}, {altitude_goal, 42, 0x00}, {altitude_goal, 44, 0x5b},
};

enum AltitudeCalled : uint8_t { altitude_calls_sample };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AltitudeCall {
    AltitudeCalled called{};
    uint8_t argument_count{};
    AltitudeRef arguments[1]{};
    AltitudeRef result{};
};

inline constexpr AltitudeCall altitude_calls[] = {
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 3}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 22}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 22}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 9}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 9}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 1}},
    {altitude_calls_sample, 1, {{altitude_goal, 38}}, {-1, 6}},
};

// End of reference cases tvzyzvppsg.
// Reference cases, generated: set tjghmqyhrg, 4 cases. Do not edit by hand.
enum FollowBuffer : int8_t {
    follow_goal,
    follow_order,
    follow_target,
    follow_unit,
    follow_definition,
    follow_weapon
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FollowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FollowCase {
    FollowRef goal_ref{};
    FollowRef order_ref{};
    FollowRef target_ref{};
    FollowRef goal_order{};
    uint32_t goal_owner{};
    uint16_t goal_flags{};
    int16_t goal_radius{};
    int16_t goal_altitude{};
    int32_t goal_distance{};
    FollowRef order_unit{};
    uint32_t order_bound{};
    FollowRef order_link{};
    uint32_t order_token{};
    FollowRef target_definition{};
    uint32_t target_flags{};
    int32_t unit_point[3]{};
    FollowRef unit_weapon{};
    uint32_t unit_flags{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    FollowRef result{};
    /// Index into follow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into follow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FollowCase follow_cases[] = {
    {{follow_goal, 0},
     {follow_order, 0},
     {follow_target, 0},
     {follow_order, 0},
     939528448u,
     32768u,
     52,
     123,
     678,
     {follow_unit, 0},
     939529216u,
     {follow_target, 0},
     939528704u,
     {follow_definition, 0},
     16777216u,
     {69, -800, 422},
     {follow_weapon, 0},
     134217728u,
     0u,
     132,
     {follow_goal, 0},
     0,
     17,
     0,
     2},
    {{follow_goal, 0},
     {follow_order, 0},
     {follow_target, 0},
     {follow_order, 0},
     939528448u,
     32768u,
     52,
     123,
     678,
     {follow_unit, 0},
     939529216u,
     {follow_target, 0},
     939528704u,
     {follow_definition, 0},
     16777216u,
     {69, -800, 422},
     {follow_weapon, 0},
     0u,
     2048u,
     132,
     {follow_goal, 0},
     17,
     20,
     2,
     2},
    {{follow_goal, 0},
     {follow_order, 0},
     {follow_target, 0},
     {follow_order, 0},
     939528448u,
     32768u,
     52,
     123,
     678,
     {follow_unit, 0},
     939529216u,
     {follow_target, 0},
     939528704u,
     {follow_definition, 0},
     16777216u,
     {69, -800, 422},
     {follow_weapon, 0},
     134217728u,
     2048u,
     0,
     {follow_goal, 0},
     37,
     20,
     4,
     3},
    {{follow_goal, 0},
     {follow_order, 0},
     {follow_target, 0},
     {follow_order, 0},
     939528448u,
     32768u,
     52,
     123,
     678,
     {follow_unit, 0},
     939529216u,
     {follow_target, 0},
     939528704u,
     {follow_definition, 0},
     16777216u,
     {69, -800, 422},
     {follow_weapon, 0},
     134217728u,
     2048u,
     345,
     {follow_goal, 0},
     57,
     21,
     7,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FollowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FollowChange follow_changes[] = {
    {follow_goal, 8, 0x01},  {follow_goal, 9, 0x00},  {follow_goal, 10, 0x00},
    {follow_goal, 12, 0x00}, {follow_goal, 16, 0xff}, {follow_goal, 17, 0xff},
    {follow_goal, 19, 0x14}, {follow_goal, 21, 0x38}, {follow_goal, 27, 0x12},
    {follow_goal, 29, 0x38}, {follow_goal, 38, 0x45}, {follow_goal, 42, 0xe0},
    {follow_goal, 43, 0xfc}, {follow_goal, 44, 0xff}, {follow_goal, 45, 0xff},
    {follow_goal, 46, 0xa6}, {follow_goal, 47, 0x01}, {follow_goal, 8, 0x07},
    {follow_goal, 9, 0x00},  {follow_goal, 10, 0x00}, {follow_goal, 12, 0x00},
    {follow_goal, 16, 0xff}, {follow_goal, 17, 0xff}, {follow_goal, 19, 0x14},
    {follow_goal, 21, 0x38}, {follow_goal, 27, 0x12}, {follow_goal, 29, 0x38},
    {follow_goal, 38, 0x45}, {follow_goal, 42, 0xe0}, {follow_goal, 43, 0xfc},
    {follow_goal, 44, 0xff}, {follow_goal, 45, 0xff}, {follow_goal, 46, 0xa6},
    {follow_goal, 47, 0x01}, {follow_goal, 50, 0x00}, {follow_goal, 51, 0x00},
    {follow_goal, 52, 0x64}, {follow_goal, 8, 0x07},  {follow_goal, 9, 0x00},
    {follow_goal, 10, 0x00}, {follow_goal, 12, 0x00}, {follow_goal, 16, 0xff},
    {follow_goal, 17, 0xff}, {follow_goal, 19, 0x14}, {follow_goal, 21, 0x38},
    {follow_goal, 27, 0x12}, {follow_goal, 29, 0x38}, {follow_goal, 38, 0x45},
    {follow_goal, 42, 0xe0}, {follow_goal, 43, 0xfc}, {follow_goal, 44, 0xff},
    {follow_goal, 45, 0xff}, {follow_goal, 46, 0xa6}, {follow_goal, 47, 0x01},
    {follow_goal, 50, 0x00}, {follow_goal, 51, 0x00}, {follow_goal, 52, 0x64},
    {follow_goal, 8, 0x07},  {follow_goal, 9, 0x00},  {follow_goal, 10, 0x00},
    {follow_goal, 12, 0x00}, {follow_goal, 16, 0xff}, {follow_goal, 17, 0xff},
    {follow_goal, 19, 0x14}, {follow_goal, 21, 0x38}, {follow_goal, 27, 0x12},
    {follow_goal, 29, 0x38}, {follow_goal, 38, 0x45}, {follow_goal, 42, 0xe0},
    {follow_goal, 43, 0xfc}, {follow_goal, 44, 0xff}, {follow_goal, 45, 0xff},
    {follow_goal, 46, 0xa6}, {follow_goal, 47, 0x01}, {follow_goal, 50, 0x00},
    {follow_goal, 51, 0x00}, {follow_goal, 52, 0x59}, {follow_goal, 53, 0x01},
};

enum FollowCalled : uint8_t { follow_calls_init, follow_calls_bind, follow_calls_slot };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FollowCall {
    FollowCalled called{};
    uint8_t argument_count{};
    FollowRef arguments[3]{};
    FollowRef result{};
};

inline constexpr FollowCall follow_calls[] = {
    {follow_calls_init, 3, {{follow_goal, 22}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {follow_calls_bind, 2, {{follow_goal, 22}, {follow_target, 0}}, {-1, 0}},
    {follow_calls_init, 3, {{follow_goal, 22}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {follow_calls_bind, 2, {{follow_goal, 22}, {follow_target, 0}}, {-1, 0}},
    {follow_calls_init, 3, {{follow_goal, 22}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {follow_calls_bind, 2, {{follow_goal, 22}, {follow_target, 0}}, {-1, 0}},
    {follow_calls_slot, 1, {{follow_unit, 0}}, {-1, 305397761}},
    {follow_calls_init, 3, {{follow_goal, 22}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {follow_calls_bind, 2, {{follow_goal, 22}, {follow_target, 0}}, {-1, 0}},
    {follow_calls_slot, 1, {{follow_unit, 0}}, {-1, 305397761}},
    {follow_calls_slot, 1, {{follow_unit, 0}}, {-1, 305397761}},
};

// End of reference cases tjghmqyhrg.
// Reference cases, generated: set tgyqhgsgmy, 1 case. Do not edit by hand.
enum SeekBuffer : int8_t { seek_goal, seek_order, seek_start, seek_delta };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeekCase {
    SeekRef goal_ref{};
    SeekRef order_ref{};
    SeekRef start_ref{};
    SeekRef delta_ref{};
    uint32_t goal_owner{};
    SeekRef goal_order{};
    uint16_t goal_flags{};
    uint16_t goal_hold{};
    uint16_t goal_heading{};
    uint32_t order_bound{};
    int32_t start_point[3]{};
    int32_t delta_step[3]{};
    SeekRef result{};
    /// Index into seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SeekCase seek_cases[] = {
    {{seek_goal, 0},
     {seek_order, 0},
     {seek_start, 0},
     {seek_delta, 0},
     939528448u,
     {seek_order, 0},
     11u,
     234u,
     456u,
     54321u,
     {111, 222, 333},
     {-123, 456, 98765},
     {seek_goal, 0},
     0,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeekChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeekChange seek_changes[] = {
    {seek_goal, 8, 0x00},
    {seek_goal, 10, 0x6f},
    {seek_goal, 14, 0xde},
    {seek_goal, 18, 0x4d},
    {seek_goal, 19, 0x01},
    {seek_goal, 22, 0x85},
    {seek_goal, 23, 0xff},
    {seek_goal, 24, 0xff},
    {seek_goal, 25, 0xff},
    {seek_goal, 26, 0xc8},
    {seek_goal, 27, 0x01},
    {seek_goal, 30, 0xcd},
    {seek_goal, 31, 0x81},
    {seek_goal, 32, 0x01},
    {seek_goal, 34, 0x00},
    {seek_goal, 40, 0x31},
    {seek_goal, 41, 0xd4},
};

// End of reference cases tgyqhgsgmy.
// Reference cases, generated: set jwgrymtkjr, 10 cases. Do not edit by hand.
enum AdvanceBuffer : int8_t {
    advance_goal,
    advance_out,
    advance_unit,
    advance_motion,
    advance_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdvanceCase {
    AdvanceRef goal_ref{};
    AdvanceRef out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    AdvanceRef goal_unit{};
    AdvanceRef unit_motion{};
    AdvanceRef unit_definition{};
    uint16_t motion_flags{};
    uint16_t definition_rate{};
    int32_t definition_road{};
    int32_t definition_water{};
    int32_t result{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AdvanceCase advance_cases[] = {
    {{advance_goal, 0},
     {advance_out, 0},
     0u,
     {2147483640, 35, -2147483640},
     {101, 19, -222},
     31000u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     1211u,
     98304,
     32768,
     1,
     0,
     15},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     0u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     1024u,
     98304,
     32768,
     1,
     15,
     9},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     12345u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     8192u,
     98304,
     32768,
     1,
     24,
     16},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     53000u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     2048u,
     8192u,
     98304,
     32768,
     1,
     40,
     14},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     12345u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     4096u,
     8192u,
     98304,
     32768,
     1,
     54,
     15},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     65510u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     6144u,
     8192u,
     98304,
     32768,
     1,
     69,
     11},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {100000, 19, -300000},
     17111u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     6144u,
     50177u,
     98304,
     32768,
     1,
     80,
     21},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {-200000, 19, 300000},
     120u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     0u,
     98304,
     32768,
     1,
     101,
     14},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     12u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     8192u,
     98304,
     32768,
     1,
     115,
     14},
    {{advance_goal, 0},
     {advance_out, 0},
     1u,
     {2147483640, 35, -2147483640},
     {0, 19, -65536},
     32768u,
     {advance_unit, 0},
     {advance_motion, 0},
     {advance_definition, 0},
     0u,
     8192u,
     98304,
     32768,
     1,
     129,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdvanceChange advance_changes[] = {
    {advance_goal, 10, 0x5d}, {advance_goal, 11, 0x00}, {advance_goal, 12, 0x00},
    {advance_goal, 13, 0x80}, {advance_goal, 18, 0x2a}, {advance_goal, 19, 0xff},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_out, 0, 0xf8},
    {advance_out, 1, 0xff},   {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},
    {advance_out, 4, 0x23},   {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_out, 0, 0xf8},
    {advance_out, 1, 0xff},   {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},
    {advance_out, 4, 0x23},   {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_goal, 22, 0xe8},
    {advance_goal, 23, 0xe6}, {advance_goal, 24, 0xff}, {advance_goal, 25, 0xff},
    {advance_goal, 26, 0x00}, {advance_goal, 30, 0x3c}, {advance_goal, 31, 0x01},
    {advance_out, 0, 0xf8},   {advance_out, 1, 0xff},   {advance_out, 2, 0xff},
    {advance_out, 3, 0x7f},   {advance_out, 4, 0x23},   {advance_out, 8, 0x08},
    {advance_out, 11, 0x80},  {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f},
    {advance_goal, 22, 0x90}, {advance_goal, 23, 0x25}, {advance_goal, 26, 0x00},
    {advance_goal, 30, 0xc5}, {advance_goal, 31, 0x02}, {advance_out, 0, 0xf8},
    {advance_out, 1, 0xff},   {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},
    {advance_out, 4, 0x23},   {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_goal, 22, 0x70},
    {advance_goal, 23, 0xf3}, {advance_goal, 24, 0xff}, {advance_goal, 25, 0xff},
    {advance_goal, 26, 0x00}, {advance_goal, 30, 0x4f}, {advance_out, 0, 0xf8},
    {advance_out, 1, 0xff},   {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},
    {advance_out, 4, 0x23},   {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_goal, 22, 0xa3},
    {advance_goal, 26, 0x00}, {advance_out, 0, 0xf8},   {advance_out, 1, 0xff},
    {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},   {advance_out, 4, 0x23},
    {advance_out, 8, 0x08},   {advance_out, 11, 0x80},  {advance_goal, 10, 0x98},
    {advance_goal, 11, 0x86}, {advance_goal, 12, 0x01}, {advance_goal, 13, 0x80},
    {advance_goal, 18, 0x28}, {advance_goal, 19, 0x6c}, {advance_goal, 20, 0xfb},
    {advance_goal, 21, 0x7f}, {advance_goal, 22, 0xaa}, {advance_goal, 23, 0xfb},
    {advance_goal, 24, 0x00}, {advance_goal, 26, 0x00}, {advance_goal, 30, 0xa5},
    {advance_goal, 31, 0x46}, {advance_out, 0, 0xf8},   {advance_out, 1, 0xff},
    {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},   {advance_out, 4, 0x23},
    {advance_out, 8, 0x08},   {advance_out, 11, 0x80},  {advance_goal, 10, 0xb8},
    {advance_goal, 11, 0xf2}, {advance_goal, 12, 0xfc}, {advance_goal, 18, 0xe8},
    {advance_goal, 19, 0x93}, {advance_goal, 20, 0x04}, {advance_goal, 26, 0x00},
    {advance_out, 0, 0xf8},   {advance_out, 1, 0xff},   {advance_out, 2, 0xff},
    {advance_out, 3, 0x7f},   {advance_out, 4, 0x23},   {advance_out, 8, 0x08},
    {advance_out, 11, 0x80},  {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f},
    {advance_goal, 22, 0xb5}, {advance_goal, 23, 0xff}, {advance_goal, 24, 0xff},
    {advance_goal, 25, 0xff}, {advance_goal, 26, 0x00}, {advance_out, 0, 0xf8},
    {advance_out, 1, 0xff},   {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},
    {advance_out, 4, 0x23},   {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
    {advance_goal, 20, 0xff}, {advance_goal, 21, 0x7f}, {advance_goal, 22, 0x18},
    {advance_goal, 23, 0x19}, {advance_goal, 26, 0x00}, {advance_goal, 30, 0x3c},
    {advance_goal, 31, 0x01}, {advance_out, 0, 0xf8},   {advance_out, 1, 0xff},
    {advance_out, 2, 0xff},   {advance_out, 3, 0x7f},   {advance_out, 4, 0x23},
    {advance_out, 8, 0x08},   {advance_out, 11, 0x80},
};

// End of reference cases jwgrymtkjr.
// Reference cases, generated: set hjmhnqpjpk, 7 cases. Do not edit by hand.
enum NearBuffer : int8_t { near_goal, near_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NearCase {
    NearRef goal_ref{};
    NearRef unit_ref{};
    int32_t goal_point[3]{};
    int32_t unit_point[3]{};
    int32_t result{};
};

inline constexpr NearCase near_cases[] = {
    {{near_goal, 0}, {near_unit, 0}, {11, 3, 17}, {11, 5, 3145745}, 0},
    {{near_goal, 0}, {near_unit, 0}, {0, 3, 11}, {3145727, 5, 11}, 1},
    {{near_goal, 0}, {near_unit, 0}, {999, 3, -3}, {3000000, 5, 3000000}, 0},
    {{near_goal, 0}, {near_unit, 0}, {0, 3, 0}, {0, 5, 3145727}, 1},
    {{near_goal, 0}, {near_unit, 0}, {0, 3, 0}, {3145728, 5, 0}, 0},
    {{near_goal, 0}, {near_unit, 0}, {2147483640, 3, -2147483640}, {-2147483640, 5, 2147483640}, 1},
    {{near_goal, 0}, {near_unit, 0}, {12345, 3, 77}, {2222222, 5, 2000000}, 1},
};

// End of reference cases hjmhnqpjpk.
// Reference cases, generated: set rqywxngjgt, 4 cases. Do not edit by hand.
enum FacingBuffer : int8_t { facing_goal, facing_out, facing_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FacingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FacingCase {
    FacingRef goal_ref{};
    FacingRef out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    uint16_t goal_heading{};
    FacingRef goal_unit{};
    int32_t unit_point[3]{};
    uint16_t unit_heading{};
    int32_t result{};
    /// Index into facing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FacingCase facing_cases[] = {
    {{facing_goal, 0},
     {facing_out, 0},
     0u,
     {2, 44, 12},
     4444u,
     {facing_unit, 0},
     {20, 8, 17},
     2121u,
     1,
     0,
     2},
    {{facing_goal, 0},
     {facing_out, 0},
     1u,
     {2, 44, 12},
     4444u,
     {facing_unit, 0},
     {30, 8, 17},
     2121u,
     1,
     2,
     2},
    {{facing_goal, 0},
     {facing_out, 0},
     0u,
     {2, 44, 12},
     4444u,
     {facing_unit, 0},
     {4000000, 8, 17},
     2121u,
     1,
     4,
     1},
    {{facing_goal, 0},
     {facing_out, 0},
     1u,
     {2, 44, 12},
     4444u,
     {facing_unit, 0},
     {4000000, 8, 17},
     2121u,
     1,
     5,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FacingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FacingChange facing_changes[] = {
    {facing_out, 0, 0x49},
    {facing_out, 1, 0x08},
    {facing_out, 0, 0x5c},
    {facing_out, 1, 0x11},
    {facing_out, 1, 0x40},
    {facing_out, 1, 0x40},
};
// End of reference cases rqywxngjgt.

/// Checks the entire record, including bytes that should have stayed put.
template <class T, class Case, class Changes>
void check_image(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    using Bytes = std::array<uint8_t, sizeof(T)>;
    auto expected = std::bit_cast<Bytes>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::bit_cast<Bytes>(after) == expected);
}

CellPoint point(const int32_t (&v)[3]) {
    return {v[0], v[1], v[2]};
}

void set_position(KingdomsUnit& unit, const int32_t (&v)[3]) {
    unit.pos_x = v[0];
    unit.pos_y = v[1];
    unit.pos_z = v[2];
}

void setters() {
    for (const auto& c : bearing_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        auto before = g;
        air_goal_set_bearing(g, c.value);
        check_image(before, g, c, bearing_changes, bearing_goal);
    }
    for (const auto& c : radius_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        auto before = g;
        air_goal_set_arrival_radius(g, c.value);
        check_image(before, g, c, radius_changes, radius_goal);
    }
    for (const auto& c : altitude_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        g.position_x = c.goal_point[0];
        g.position_y = c.goal_point[1];
        g.position_z = c.goal_point[2];
        auto before = g;
        KingdomsGame game{};
        game.sea_level = c.game_sea;
        game.map_tiles_x = 2;
        game.map_tiles_y = 2;
        std::array<map::MapPlot, 4> plots{};
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = altitude_calls[c.first_call + i];
            OA_CHECK(call.called == altitude_calls_sample && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == altitude_goal && call.arguments[0].offset == 38);
            for (auto& plot : plots)
                plot.height = static_cast<uint8_t>(call.result.offset);
        }
        air_goal_set_altitude(g, c.value, game, plots);
        check_image(before, g, c, altitude_changes, altitude_goal);
    }
}

struct Match {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnitDef def{};
    KingdomsWeapon weapon{};
    movement::Motion motion{};
    oa_ref32 flying{};
    oa_ref32 linked{};
    uint32_t next{};
    uint32_t end{};

    const FollowCall& take(FollowCalled which, int count) {
        OA_CHECK(next < end);
        if (next >= end)
            return follow_calls[0];
        const auto& call = follow_calls[next++];
        OA_CHECK(call.called == which && call.argument_count == count);
        return call;
    }

    static Match& get(void* ctx) { return *static_cast<Match*>(ctx); }

    FlyingGoalHooks tables() {
        FlyingGoalHooks hooks{};
        hooks.context = this;
        hooks.unit = [](void* ctx, oa_ref32 ref) -> KingdomsUnit& {
            auto& m = get(ctx);
            OA_CHECK(ref == m.flying || ref == m.linked);
            return ref == m.flying ? m.unit : m.target;
        };
        hooks.definition = [](void* ctx, oa_ref32 ref) -> const KingdomsUnitDef& {
            auto& m = get(ctx);
            OA_CHECK(ref == (m.linked == 0 ? m.unit.def : m.target.def));
            return m.def;
        };
        hooks.motion = [](void* ctx, oa_ref32 ref) -> const movement::Motion& {
            auto& m = get(ctx);
            OA_CHECK(ref == m.unit.motion);
            return m.motion;
        };
        hooks.selected_slot = [](void* ctx, const KingdomsUnit& unit) {
            auto& m = get(ctx);
            const auto& call = m.take(follow_calls_slot, 1);
            OA_CHECK(call.arguments[0].buffer == follow_unit && &unit == &m.unit);
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.weapon = [](void* ctx, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == follow_weapon);
            return get(ctx).weapon;
        };
        return hooks;
    }

    movement::GoalHooks links() {
        movement::GoalHooks hooks{};
        hooks.context = this;
        hooks.link_make =
            [](void* ctx, movement::AirborneLink* link, KingdomsUnit* unit, uint32_t extra) {
                auto& m = get(ctx);
                const auto& call = m.take(follow_calls_init, 3);
                OA_CHECK(call.arguments[0].buffer == follow_goal && call.arguments[0].offset == 22);
                OA_CHECK(
                    unit == nullptr && call.arguments[1].offset == 0 &&
                    extra == call.arguments[2].offset
                );
                *link = {};
            };
        hooks.link_rebind = [](void* ctx, movement::AirborneLink* link, KingdomsUnit* unit) {
            auto& m = get(ctx);
            const auto& call = m.take(follow_calls_bind, 2);
            OA_CHECK(call.arguments[0].buffer == follow_goal && call.arguments[0].offset == 22);
            OA_CHECK(call.arguments[1].buffer == follow_target && unit == &m.target);
            OA_CHECK(link->unit == 0);
            link->unit = m.linked;
        };
        return hooks;
    }
};

void follow() {
    for (const auto& c : follow_cases) {
        Match m{};
        m.flying = c.order_bound;
        m.linked = c.order_token;
        m.next = c.first_call;
        m.end = m.next + c.call_count;
        m.target.def = c.target_definition.buffer;
        m.target.flags = c.target_flags;
        m.def.trait_flags = c.definition_traits;
        set_position(m.unit, c.unit_point);
        m.unit.flags = c.unit_flags;
        m.unit.weapons[1].weapon = c.unit_weapon.buffer;
        m.weapon.range = c.weapon_range;
        KingdomsOrder order{};
        order.self = c.goal_owner;
        order.bound = c.order_bound;
        OrderTarget g{};
        g.flags = c.goal_flags;
        g.arrival_radius = c.goal_radius;
        g.altitude = c.goal_altitude;
        g.stand_off = c.goal_distance;
        auto before = g;
        // Goal kinds use the queue's kind codes and the owner uses its slot.
        before.owner = {2, c.goal_owner};
        auto& result = air_goal_follow_unit(g, order, m.target, m.links(), m.tables());
        OA_CHECK(c.result.buffer == follow_goal && &result == &g);
        OA_CHECK(m.next == m.end);
        check_image(before, g, c, follow_changes, follow_goal);
    }
}

/// Bound point goals also install a fresh link before following the target.
void bound_point() {
    const auto& c = follow_cases[0];
    Match m{};
    m.linked = c.order_token;
    m.target.flags = c.target_flags;
    m.next = c.first_call;
    m.end = m.next + c.call_count;
    movement::GoalNavigator navigator{};
    navigator.unit = c.order_bound;
    OrderTarget goal{};
    auto& result = movement::path_init_vtol_goal_bound(
        goal, &navigator, &m.target, point(c.unit_point), m.links()
    );
    OA_CHECK(&result == &goal && m.next == m.end && goal.target == c.order_token);
}

/// A missing table or an invalid slot must stop before any out-of-bounds access.
void invalid_table() {
#ifndef _WIN32
    for (bool bad_slot : {false, true}) {
        const pid_t child = fork();
        OA_CHECK(child >= 0);
        if (child == 0) {
            std::signal(SIGABRT, [](int) { _exit(77); });
            Match m{};
            const auto& c = follow_cases[3];
            m.flying = c.order_bound;
            m.linked = c.order_token;
            m.target.flags = c.target_flags;
            m.def.trait_flags = c.definition_traits;
            m.unit.flags = c.unit_flags;
            m.next = c.first_call;
            m.end = m.next + c.call_count;
            KingdomsOrder order{};
            order.bound = c.order_bound;
            OrderTarget goal{};
            auto hooks = m.tables();
            hooks.selected_slot = nullptr;
            if (bad_slot)
                hooks.selected_slot = [](void*, const KingdomsUnit&) { return 3u; };
            air_goal_follow_unit(goal, order, m.target, m.links(), hooks);
            _exit(1);
        }
        if (child > 0) {
            int status{};
            OA_CHECK(waitpid(child, &status, 0) == child);
            OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
        }
    }
#endif
}

void seek() {
    for (const auto& c : seek_cases) {
        KingdomsOrder order{};
        order.self = c.goal_owner;
        order.bound = c.order_bound;
        SeekGoal g{};
        g.flags = c.goal_flags;
        g.heading = c.goal_heading;
        g.hold = c.goal_hold;
        auto before = g;
        before.owner = {3, c.goal_owner};
        auto& result = air_goal_seek(g, order, point(c.start_point), point(c.delta_step));
        OA_CHECK(c.result.buffer == seek_goal && &result == &g);
        check_image(before, g, c, seek_changes, seek_goal);
    }
    for (const auto& c : advance_cases) {
        Match m{};
        m.flying = c.goal_unit.buffer;
        m.unit.def = c.unit_definition.buffer;
        m.unit.motion = c.unit_motion.buffer;
        m.def.turn_rate = c.definition_rate;
        m.def.road_multiplier = c.definition_road;
        m.def.water_multiplier = c.definition_water;
        m.motion.flags = c.motion_flags;
        SeekGoal g{};
        g.unit = m.flying;
        g.flags = c.goal_flags;
        g.point = point(c.goal_point);
        g.step = point(c.goal_step);
        g.heading = c.goal_heading;
        auto before = g;
        CellPoint out{};
        OA_CHECK(air_goal_step(g, out, m.tables()) == c.result);
        check_image(before, g, c, advance_changes, advance_goal);
        check_image(CellPoint{}, out, c, advance_changes, advance_out);
    }
    for (const auto& c : near_cases) {
        SeekGoal g{};
        g.point = point(c.goal_point);
        KingdomsUnit unit{};
        set_position(unit, c.unit_point);
        OA_CHECK(air_goal_near(g, unit) == c.result);
    }
    for (const auto& c : facing_cases) {
        Match m{};
        m.flying = c.goal_unit.buffer;
        m.unit.heading = c.unit_heading;
        set_position(m.unit, c.unit_point);
        SeekGoal g{};
        g.unit = m.flying;
        g.flags = c.goal_flags;
        g.point = point(c.goal_point);
        g.heading = c.goal_heading;
        uint16_t heading{};
        OA_CHECK(air_goal_heading(g, heading, m.tables()) == c.result);
        check_image(uint16_t{}, heading, c, facing_changes, facing_out);
    }
}
} // namespace

int main() {
    setters();
    follow();
    bound_point();
    invalid_table();
    seek();
    return oa::test::check_exit_status();
}

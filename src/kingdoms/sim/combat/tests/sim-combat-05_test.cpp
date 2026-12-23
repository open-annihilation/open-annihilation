// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hail bursts, beam targets, ground launch and the three wandering pictures.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;

// Reference cases, generated: set zzqxjmrzhj, 10 cases. Do not edit by hand.
enum AreaBuffer : int8_t { area_hail, area_shot, area_game, area_weapon, area_child, area_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AreaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AreaCase {
    const char* name{};
    AreaRef arg_hail{};
    AreaRef arg_shot{};
    int32_t hail_rate{};
    AreaRef shot_weapon{};
    AreaRef shot_child{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    uint32_t shot_end{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t weapon_art{};
    uint32_t weapon_explosion{};
    uint32_t weapon_flags{};
    uint32_t weapon_delay{};
    uint32_t stream_seed{};
    AreaRef match{};
    /// Index into area_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into area_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AreaCase area_cases[] = {
    {"both due",
     {area_hail, 0},
     {area_shot, 0},
     3,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     1u,
     1u,
     100u,
     100u,
     201u,
     432u,
     324u,
     65536u,
     7u,
     983u,
     {area_game, 0},
     0,
     6,
     0,
     5},
    {"drained with impact",
     {area_hail, 0},
     {area_shot, 0},
     7,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     1u,
     1u,
     100u,
     120u,
     201u,
     432u,
     324u,
     0u,
     7u,
     917u,
     {area_game, 0},
     6,
     6,
     5,
     3},
    {"outside window",
     {area_hail, 0},
     {area_shot, 0},
     5,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     0u,
     0u,
     100u,
     121u,
     201u,
     432u,
     324u,
     0u,
     7u,
     1u,
     {area_game, 0},
     12,
     8,
     8,
     1},
    {"no trail",
     {area_hail, 0},
     {area_shot, 0},
     31,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     2u,
     0u,
     100u,
     99u,
     201u,
     432u,
     324u,
     0u,
     7u,
     367u,
     {area_game, 0},
     20,
     4,
     9,
     4},
    {"wait",
     {area_hail, 0},
     {area_shot, 0},
     9,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     2u,
     2u,
     100u,
     99u,
     201u,
     432u,
     324u,
     0u,
     7u,
     7u,
     {area_game, 0},
     24,
     2,
     13,
     1},
    {"wrap",
     {area_hail, 0},
     {area_shot, 0},
     1,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     2147483648u,
     2147483648u,
     4294967295u,
     0u,
     201u,
     432u,
     324u,
     0u,
     7u,
     7u,
     {area_game, 0},
     26,
     8,
     14,
     1},
    {"negative rate",
     {area_hail, 0},
     {area_shot, 0},
     -3,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     0u,
     0u,
     100u,
     80u,
     201u,
     432u,
     324u,
     0u,
     7u,
     8u,
     {area_game, 0},
     34,
     12,
     15,
     5},
    {"one per second",
     {area_hail, 0},
     {area_shot, 0},
     1,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     1u,
     1u,
     101u,
     100u,
     201u,
     432u,
     324u,
     0u,
     7u,
     2427u,
     {area_game, 0},
     46,
     6,
     20,
     5},
    {"released while waiting",
     {area_hail, 0},
     {area_shot, 0},
     1,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     3u,
     8u,
     100u,
     99u,
     201u,
     432u,
     324u,
     0u,
     7u,
     917u,
     {area_game, 0},
     52,
     6,
     25,
     2},
    {"released after burst",
     {area_hail, 0},
     {area_shot, 0},
     1,
     {area_weapon, 0},
     {area_child, 0},
     2147483632u,
     52u,
     2147483656u,
     3u,
     1u,
     101u,
     100u,
     201u,
     432u,
     324u,
     0u,
     7u,
     2427u,
     {area_game, 0},
     58,
     10,
     27,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AreaChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AreaChange area_changes[] = {
    {area_shot, 104, 0x0a},  {area_shot, 108, 0x0a},  {area_stream, 20, 0x09},
    {area_stream, 21, 0x09}, {area_stream, 22, 0x5b}, {area_stream, 23, 0xd6},
    {area_shot, 104, 0x04},  {area_shot, 108, 0x00},  {area_shot, 173, 0x00},
    {area_shot, 174, 0x00},  {area_shot, 175, 0x00},  {area_shot, 216, 0x02},
    {area_shot, 104, 0xff},  {area_shot, 105, 0xff},  {area_shot, 106, 0xff},
    {area_shot, 107, 0xff},  {area_shot, 108, 0xff},  {area_shot, 109, 0xff},
    {area_shot, 110, 0xff},  {area_shot, 111, 0xff},  {area_shot, 104, 0x01},
    {area_stream, 20, 0x61}, {area_stream, 21, 0xb3}, {area_stream, 23, 0xcf},
    {area_shot, 104, 0x01},  {area_shot, 108, 0x01},  {area_shot, 104, 0xff},
    {area_shot, 105, 0xff},  {area_shot, 106, 0xff},  {area_shot, 107, 0x7f},
    {area_shot, 108, 0xff},  {area_shot, 109, 0xff},  {area_shot, 110, 0xff},
    {area_shot, 111, 0x7f},  {area_shot, 104, 0xf6},  {area_shot, 105, 0xff},
    {area_shot, 106, 0xff},  {area_shot, 107, 0xff},  {area_shot, 108, 0xf6},
    {area_shot, 109, 0xff},  {area_shot, 110, 0xff},  {area_shot, 111, 0xff},
    {area_stream, 20, 0xc2}, {area_stream, 21, 0xce}, {area_stream, 22, 0x0a},
    {area_stream, 23, 0x6e}, {area_shot, 104, 0x1e},  {area_shot, 108, 0x1e},
    {area_stream, 20, 0xcd}, {area_stream, 21, 0xdb}, {area_stream, 22, 0x15},
    {area_stream, 23, 0xaa}, {area_shot, 104, 0x02},  {area_shot, 108, 0x07},
    {area_shot, 173, 0x00},  {area_shot, 174, 0x00},  {area_shot, 175, 0x00},
    {area_shot, 216, 0x02},  {area_shot, 104, 0x02},  {area_shot, 108, 0x1e},
    {area_shot, 173, 0x00},  {area_shot, 174, 0x00},  {area_shot, 175, 0x00},
    {area_shot, 216, 0x02},  {area_stream, 20, 0xcd}, {area_stream, 21, 0xdb},
    {area_stream, 22, 0x15}, {area_stream, 23, 0xaa},
};

enum AreaCalled : uint8_t {
    area_calls_stream,
    area_calls_burst,
    area_calls_reap,
    area_calls_release,
    area_calls_impact
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AreaCall {
    AreaCalled called{};
    uint8_t argument_count{};
    AreaRef arguments[6]{};
    AreaRef result{};
};

inline constexpr AreaCall area_calls[] = {
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_burst,
     6,
     {{area_child, 0}, {-1, 1}, {-2, 0}, {-1, 432}, {-1, 324}, {-1, 7}},
     {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_impact, 5, {{area_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 0}},
    {area_calls_release, 1, {{area_shot, 0}}, {-1, 0}},
    {area_calls_impact, 5, {{area_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_burst,
     6,
     {{area_child, 0}, {-1, 1}, {-2, 0}, {-1, 432}, {-1, 324}, {-1, 4294967295}},
     {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_burst,
     6,
     {{area_child, 0}, {-1, 1}, {-2, 0}, {-1, 432}, {-1, 324}, {-1, 4294967295}},
     {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_impact, 5, {{area_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_burst,
     6,
     {{area_child, 0}, {-1, 1}, {-2, 0}, {-1, 432}, {-1, 324}, {-1, 4294967295}},
     {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 1}},
    {area_calls_impact, 5, {{area_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 0}},
    {area_calls_release, 1, {{area_shot, 0}}, {-1, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_stream, 0, {}, {area_stream, 0}},
    {area_calls_burst,
     6,
     {{area_child, 0}, {-1, 1}, {-2, 0}, {-1, 432}, {-1, 324}, {-1, 4294967295}},
     {-1, 0}},
    {area_calls_reap, 1, {{area_child, 0}}, {-1, 0}},
    {area_calls_release, 1, {{area_shot, 0}}, {-1, 0}},
};

// End of reference cases zzqxjmrzhj.
// Reference cases, generated: set jzppgqhtvh, 3 cases. Do not edit by hand.
enum ArmBuffer : int8_t { arm_wander, arm_shot, arm_unit, arm_game, arm_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ArmRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ArmCase {
    const char* name{};
    ArmRef arg_wander{};
    ArmRef arg_shot{};
    uint32_t wander_start{};
    uint32_t wander_loop{};
    uint32_t wander_end{};
    uint32_t wander_duration{};
    uint32_t wander_interval{};
    ArmRef shot_weapon{};
    ArmRef shot_owner{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_dx{};
    uint32_t shot_dy{};
    uint32_t shot_dz{};
    uint32_t shot_art{};
    uint32_t shot_ready{};
    uint32_t shot_due{};
    uint32_t shot_end{};
    uint32_t shot_seed{};
    /// Bit pattern.
    uint32_t shot_spread_x{};
    /// Bit pattern.
    uint32_t shot_spread_z{};
    uint32_t shot_base_x{};
    uint32_t shot_base_y{};
    uint32_t shot_base_z{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint32_t weapon_steps{};
    ArmRef match{};
    /// Index into arm_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into arm_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ArmCase arm_cases[] = {
    {"initial",
     {arm_wander, 0},
     {arm_shot, 0},
     0u,
     20u,
     30u,
     23u,
     9u,
     {arm_weapon, 0},
     {arm_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     10u,
     3u,
     {arm_game, 0},
     0,
     15,
     0,
     1},
    {"wrap",
     {arm_wander, 0},
     {arm_shot, 0},
     0u,
     20u,
     30u,
     23u,
     9u,
     {arm_weapon, 0},
     {arm_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     0u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     4294967290u,
     3u,
     {arm_game, 0},
     15,
     14,
     1,
     1},
    {"upper half",
     {arm_wander, 0},
     {arm_shot, 0},
     0u,
     20u,
     30u,
     23u,
     9u,
     {arm_weapon, 0},
     {arm_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     4027725208u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     10u,
     3u,
     {arm_game, 0},
     29,
     16,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ArmChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ArmChange arm_changes[] = {
    {arm_shot, 28, 0x3a},  {arm_shot, 29, 0xc5},  {arm_shot, 30, 0xf8},  {arm_shot, 31, 0x7f},
    {arm_shot, 32, 0x3f},  {arm_shot, 36, 0x08},  {arm_shot, 37, 0xe2},  {arm_shot, 38, 0xfd},
    {arm_shot, 62, 0x02},  {arm_shot, 100, 0x13}, {arm_shot, 112, 0x21}, {arm_shot, 184, 0x9a},
    {arm_shot, 185, 0x36}, {arm_shot, 186, 0xcb}, {arm_shot, 187, 0x45}, {arm_shot, 29, 0x40},
    {arm_shot, 30, 0x07},  {arm_shot, 31, 0x80},  {arm_shot, 32, 0x3f},  {arm_shot, 36, 0x35},
    {arm_shot, 37, 0xf2},  {arm_shot, 38, 0xf1},  {arm_shot, 62, 0x02},  {arm_shot, 100, 0x03},
    {arm_shot, 112, 0x11}, {arm_shot, 184, 0xff}, {arm_shot, 185, 0xff}, {arm_shot, 186, 0xff},
    {arm_shot, 187, 0x7f}, {arm_shot, 28, 0x31},  {arm_shot, 29, 0x7d},  {arm_shot, 30, 0xff},
    {arm_shot, 31, 0x7f},  {arm_shot, 32, 0x3f},  {arm_shot, 36, 0x1b},  {arm_shot, 37, 0x57},
    {arm_shot, 38, 0x09},  {arm_shot, 39, 0x00},  {arm_shot, 62, 0x02},  {arm_shot, 100, 0x13},
    {arm_shot, 112, 0x21}, {arm_shot, 184, 0xc9}, {arm_shot, 185, 0xf7}, {arm_shot, 186, 0xec},
    {arm_shot, 187, 0x0d},
};

enum ArmCalled : uint8_t { arm_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ArmCall {
    ArmCalled called{};
    uint8_t argument_count{};
    ArmRef arguments[3]{};
    ArmRef result{};
};

inline constexpr ArmCall arm_calls[] = {
    {arm_calls_start, 3, {{arm_shot, 60}, {-1, 20}, {-1, 0}}, {-1, 0}},
    {arm_calls_start, 3, {{arm_shot, 60}, {-1, 20}, {-1, 0}}, {-1, 0}},
    {arm_calls_start, 3, {{arm_shot, 60}, {-1, 20}, {-1, 0}}, {-1, 0}},
};

// End of reference cases jzppgqhtvh.
// Reference cases, generated: set gvsmxtnjjx, 2 cases. Do not edit by hand.
enum AttachBuffer : int8_t {
    attach_hail,
    attach_shot,
    attach_unit,
    attach_slot,
    attach_game,
    attach_emitter,
    attach_nodes
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttachRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AttachCase {
    const char* name{};
    AttachRef arg_hail{};
    AttachRef arg_shot{};
    AttachRef arg_unit{};
    AttachRef arg_slot{};
    uint32_t hail_duration{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    uint32_t game_tick{};
    uint32_t emitter_count{};
    AttachRef nodes_head{};
    AttachRef match{};
    AttachRef available{};
    /// Index into attach_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AttachCase attach_cases[] = {
    {"claim child",
     {attach_hail, 0},
     {attach_shot, 0},
     {attach_unit, 0},
     {attach_slot, 0},
     4294967280u,
     987u,
     564u,
     432u,
     55u,
     23u,
     97u,
     12u,
     {attach_nodes, 56},
     {attach_game, 0},
     {attach_nodes, 0},
     0,
     24,
     0,
     2},
    {"no child",
     {attach_hail, 0},
     {attach_shot, 0},
     {attach_unit, 0},
     {attach_slot, 0},
     18u,
     33u,
     99u,
     82u,
     4u,
     3u,
     97u,
     0u,
     {-1, 0},
     {attach_game, 0},
     {attach_nodes, 0},
     24,
     9,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttachChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AttachChange attach_changes[] = {
    {attach_shot, 4, 0xdb},     {attach_shot, 5, 0x03},     {attach_shot, 8, 0x34},
    {attach_shot, 9, 0x02},     {attach_shot, 12, 0xb0},    {attach_shot, 13, 0x01},
    {attach_shot, 96, 0x62},    {attach_shot, 100, 0x61},   {attach_shot, 104, 0x14},
    {attach_shot, 108, 0x00},   {attach_shot, 112, 0x51},   {attach_shot, 116, 0x61},
    {attach_shot, 173, 0xb5},   {attach_shot, 174, 0x01},   {attach_shot, 175, 0x38},
    {attach_emitter, 9, 0xb6},  {attach_emitter, 10, 0x01}, {attach_emitter, 11, 0x38},
    {attach_emitter, 12, 0x00}, {attach_emitter, 16, 0x1e}, {attach_nodes, 0, 0x00},
    {attach_nodes, 5, 0xb6},    {attach_nodes, 6, 0x01},    {attach_nodes, 7, 0x38},
    {attach_shot, 4, 0x21},     {attach_shot, 8, 0x63},     {attach_shot, 12, 0x52},
    {attach_shot, 96, 0x62},    {attach_shot, 100, 0x61},   {attach_shot, 104, 0x14},
    {attach_shot, 108, 0x00},   {attach_shot, 112, 0x73},   {attach_shot, 116, 0x61},
};

enum AttachCalled : uint8_t {
    attach_calls_initialise,
    attach_calls_claim,
    attach_calls_page,
    attach_calls_register_page
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AttachCall {
    AttachCalled called{};
    uint8_t argument_count{};
    AttachRef arguments[4]{};
    AttachRef result{};
};

inline constexpr AttachCall attach_calls[] = {
    {attach_calls_initialise,
     4,
     {{attach_hail, 0}, {attach_shot, 0}, {attach_unit, 0}, {attach_slot, 0}},
     {-1, 0}},
    {attach_calls_claim, 1, {{-1, 20}}, {attach_emitter, 0}},
    {attach_calls_initialise,
     4,
     {{attach_hail, 0}, {attach_shot, 0}, {attach_unit, 0}, {attach_slot, 0}},
     {-1, 0}},
    {attach_calls_claim, 1, {{-1, 20}}, {-1, 0}},
};

// End of reference cases gvsmxtnjjx.
// Reference cases, generated: set vnntxyrgpz, 1 case. Do not edit by hand.
enum ChildDrawBuffer : int8_t { child_draw_hail, child_draw_shot, child_draw_child };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChildDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChildDrawCase {
    const char* name{};
    ChildDrawRef arg_hail{};
    ChildDrawRef arg_shot{};
    ChildDrawRef shot_child{};
    /// Index into child_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChildDrawCase child_draw_cases[] = {
    {"draw child", {child_draw_hail, 0}, {child_draw_shot, 0}, {child_draw_child, 0}, 0, 1},
};

enum ChildDrawCalled : uint8_t { child_draw_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChildDrawCall {
    ChildDrawCalled called{};
    uint8_t argument_count{};
    ChildDrawRef arguments[1]{};
    ChildDrawRef result{};
};

inline constexpr ChildDrawCall child_draw_calls[] = {
    {child_draw_calls_draw, 1, {{child_draw_child, 0}}, {-1, 0}},
};

// End of reference cases vnntxyrgpz.
// Reference cases, generated: set mmhzwqwjky, 8 cases. Do not edit by hand.
enum ConvertBuffer : int8_t {
    convert_bolt,
    convert_shot,
    convert_unit,
    convert_game,
    convert_weapon,
    convert_stream,
    convert_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConvertRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConvertCase {
    const char* name{};
    ConvertRef arg_bolt{};
    ConvertRef arg_shot{};
    ConvertRef shot_weapon{};
    ConvertRef shot_owner{};
    uint32_t shot_due{};
    uint32_t shot_stamp{};
    uint32_t shot_index{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t stream_seed{};
    ConvertRef match{};
    /// Index into convert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into convert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ConvertCase convert_cases[] = {
    {"dead",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     0u,
     33u,
     101u,
     7u,
     {convert_game, 0},
     0,
     1,
     0,
     1},
    {"disabled",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16781312u,
     33u,
     101u,
     9u,
     {convert_game, 0},
     1,
     1,
     1,
     1},
    {"waiting",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     34u,
     32u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777217u,
     33u,
     101u,
     29u,
     {convert_game, 0},
     2,
     0,
     2,
     0},
    {"empty",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     33u,
     101u,
     294u,
     {convert_game, 0},
     2,
     18,
     2,
     5},
    {"foreign",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     50u,
     76u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     77u,
     101u,
     6473u,
     {convert_game, 0},
     20,
     6,
     7,
     3},
    {"far edge",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     12u,
     40u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     33u,
     65535u,
     3724u,
     {convert_game, 0},
     26,
     18,
     10,
     4},
    {"late",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     4294967295u,
     4294967295u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     4294967295u,
     101u,
     439u,
     {convert_game, 0},
     44,
     21,
     14,
     5},
    {"impact only",
     {convert_bolt, 0},
     {convert_shot, 0},
     {convert_weapon, 0},
     {convert_unit, 0},
     13u,
     12u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     12u,
     101u,
     17u,
     {convert_game, 0},
     65,
     0,
     19,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConvertChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConvertChange convert_changes[] = {
    {convert_shot, 216, 0x02},  {convert_shot, 216, 0x02},  {convert_shot, 16, 0x2d},
    {convert_shot, 17, 0xf6},   {convert_shot, 18, 0xf9},   {convert_shot, 19, 0x7f},
    {convert_shot, 20, 0x7b},   {convert_shot, 24, 0x4e},   {convert_shot, 25, 0x8e},
    {convert_shot, 26, 0xdf},   {convert_shot, 27, 0x7f},   {convert_shot, 104, 0x26},
    {convert_shot, 180, 0xff},  {convert_shot, 181, 0xff},  {convert_shot, 182, 0xff},
    {convert_shot, 183, 0x7f},  {convert_stream, 20, 0xd0}, {convert_stream, 21, 0x08},
    {convert_stream, 22, 0x07}, {convert_stream, 23, 0x56}, {convert_shot, 104, 0x37},
    {convert_shot, 180, 0x03},  {convert_stream, 20, 0xe8}, {convert_stream, 21, 0xb6},
    {convert_stream, 22, 0xb8}, {convert_stream, 23, 0x52}, {convert_shot, 16, 0x6d},
    {convert_shot, 17, 0x16},   {convert_shot, 18, 0x1e},   {convert_shot, 19, 0x39},
    {convert_shot, 20, 0x7b},   {convert_shot, 24, 0x76},   {convert_shot, 25, 0x4e},
    {convert_shot, 26, 0x7d},   {convert_shot, 27, 0xc3},   {convert_shot, 104, 0x11},
    {convert_shot, 180, 0xff},  {convert_shot, 181, 0xff},  {convert_shot, 182, 0xff},
    {convert_shot, 183, 0x7f},  {convert_stream, 20, 0x66}, {convert_stream, 21, 0xf1},
    {convert_stream, 22, 0xe0}, {convert_stream, 23, 0xe1}, {convert_shot, 16, 0x95},
    {convert_shot, 17, 0xef},   {convert_shot, 18, 0xfc},   {convert_shot, 19, 0x7f},
    {convert_shot, 20, 0x7b},   {convert_shot, 24, 0x5e},   {convert_shot, 25, 0x6f},
    {convert_shot, 26, 0xf5},   {convert_shot, 27, 0x7f},   {convert_shot, 104, 0x04},
    {convert_shot, 105, 0x00},  {convert_shot, 106, 0x00},  {convert_shot, 107, 0x00},
    {convert_shot, 180, 0xff},  {convert_shot, 181, 0xff},  {convert_shot, 182, 0xff},
    {convert_shot, 183, 0x7f},  {convert_stream, 20, 0xe9}, {convert_stream, 21, 0xf5},
    {convert_stream, 22, 0xfd}, {convert_stream, 23, 0x9d},
};

enum ConvertCalled : uint8_t {
    convert_calls_release,
    convert_calls_impact,
    convert_calls_visit,
    convert_calls_stream,
    convert_calls_discard
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConvertCall {
    ConvertCalled called{};
    uint8_t argument_count{};
    ConvertRef arguments[5]{};
    ConvertRef result{};
};

inline constexpr ConvertCall convert_calls[] = {
    {convert_calls_release, 1, {{convert_shot, 0}}, {-1, 0}},
    {convert_calls_release, 1, {{convert_shot, 0}}, {-1, 0}},
    {convert_calls_impact, 5, {{convert_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {convert_calls_visit, 3, {{convert_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {convert_calls_visit, 3, {{convert_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_discard, 1, {{convert_list, 0}}, {-1, 0}},
    {convert_calls_visit, 3, {{convert_unit, 104}, {-1, 2147418112}, {-2, 0}}, {-1, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {convert_calls_impact, 5, {{convert_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {convert_calls_visit, 3, {{convert_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_stream, 0, {}, {convert_stream, 0}},
    {convert_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {convert_calls_impact, 5, {{convert_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases mmhzwqwjky.
// Reference cases, generated: set zjjmwpzgvp, 1 case. Do not edit by hand.
enum DispatchDrawBuffer : int8_t { dispatch_draw_hail, dispatch_draw_shot, dispatch_draw_child };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DispatchDrawCase {
    const char* name{};
    DispatchDrawRef arg_hail{};
    DispatchDrawRef arg_shot{};
    DispatchDrawRef shot_child{};
    /// Index into dispatch_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DispatchDrawCase dispatch_draw_cases[] = {
    {"draw child",
     {dispatch_draw_hail, 0},
     {dispatch_draw_shot, 0},
     {dispatch_draw_child, 0},
     0,
     1},
};

enum DispatchDrawCalled : uint8_t { dispatch_draw_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchDrawCall {
    DispatchDrawCalled called{};
    uint8_t argument_count{};
    DispatchDrawRef arguments[1]{};
    DispatchDrawRef result{};
};

inline constexpr DispatchDrawCall dispatch_draw_calls[] = {
    {dispatch_draw_calls_draw, 1, {{dispatch_draw_child, 0}}, {-1, 0}},
};

// End of reference cases zjjmwpzgvp.
// Reference cases, generated: set pxpvtgsqpm, 2 cases. Do not edit by hand.
enum DispatchPulseBuffer : int8_t {
    dispatch_pulse_hail,
    dispatch_pulse_shot,
    dispatch_pulse_game,
    dispatch_pulse_child,
    dispatch_pulse_weapon,
    dispatch_pulse_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchPulseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DispatchPulseCase {
    const char* name{};
    DispatchPulseRef arg_hail{};
    DispatchPulseRef arg_shot{};
    int32_t hail_rate{};
    DispatchPulseRef shot_child{};
    uint32_t shot_first{};
    uint32_t shot_second{};
    DispatchPulseRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t game_tick{};
    DispatchPulseRef game_mission{};
    uint32_t weapon_sound_class{};
    DispatchPulseRef match{};
    /// Index into dispatch_pulse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DispatchPulseCase dispatch_pulse_cases[] = {
    {"between bursts",
     {dispatch_pulse_hail, 0},
     {dispatch_pulse_shot, 0},
     3,
     {dispatch_pulse_child, 0},
     2u,
     2u,
     {dispatch_pulse_weapon, 0},
     11,
     12,
     13,
     0u,
     {dispatch_pulse_mission, 0},
     4294967295u,
     {dispatch_pulse_game, 0},
     0,
     2,
     0,
     1},
    {"impact after reap",
     {dispatch_pulse_hail, 0},
     {dispatch_pulse_shot, 0},
     3,
     {dispatch_pulse_child, 0},
     1u,
     2u,
     {dispatch_pulse_weapon, 0},
     11,
     12,
     13,
     0u,
     {dispatch_pulse_mission, 0},
     4294967295u,
     {dispatch_pulse_game, 0},
     2,
     2,
     1,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DispatchPulseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DispatchPulseChange dispatch_pulse_changes[] = {
    {dispatch_pulse_shot, 104, 0x01},
    {dispatch_pulse_shot, 108, 0x01},
    {dispatch_pulse_shot, 104, 0x0a},
    {dispatch_pulse_shot, 108, 0x01},
};

enum DispatchPulseCalled : uint8_t {
    dispatch_pulse_calls_reap,
    dispatch_pulse_calls_plot,
    dispatch_pulse_calls_sound,
    dispatch_pulse_calls_wide
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchPulseCall {
    DispatchPulseCalled called{};
    uint8_t argument_count{};
    DispatchPulseRef arguments[3]{};
    DispatchPulseRef result{};
};

inline constexpr DispatchPulseCall dispatch_pulse_calls[] = {
    {dispatch_pulse_calls_reap, 1, {{dispatch_pulse_child, 0}}, {-1, 1}},
    {dispatch_pulse_calls_reap, 1, {{dispatch_pulse_child, 0}}, {-1, 1}},
    {dispatch_pulse_calls_plot, 1, {{dispatch_pulse_shot, 4}}, {-1, 0}},
    {dispatch_pulse_calls_sound, 3, {{-1, 0}, {-1, 4}, {dispatch_pulse_shot, 4}}, {-1, 0}},
    {dispatch_pulse_calls_wide, 2, {{dispatch_pulse_shot, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases pxpvtgsqpm.
// Reference cases, generated: set hkpsmynryy, 8 cases. Do not edit by hand.
enum FreezeBuffer : int8_t {
    freeze_bolt,
    freeze_shot,
    freeze_unit,
    freeze_game,
    freeze_weapon,
    freeze_stream,
    freeze_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreezeCase {
    const char* name{};
    FreezeRef arg_bolt{};
    FreezeRef arg_shot{};
    FreezeRef shot_weapon{};
    FreezeRef shot_owner{};
    uint32_t shot_due{};
    uint32_t shot_stamp{};
    uint32_t shot_index{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    uint32_t stream_seed{};
    FreezeRef match{};
    /// Index into freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FreezeCase freeze_cases[] = {
    {"dead",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     0u,
     33u,
     101u,
     7u,
     {freeze_game, 0},
     0,
     1,
     0,
     1},
    {"disabled",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16781312u,
     33u,
     101u,
     9u,
     {freeze_game, 0},
     1,
     1,
     1,
     1},
    {"waiting",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     34u,
     32u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777217u,
     33u,
     101u,
     29u,
     {freeze_game, 0},
     2,
     0,
     2,
     0},
    {"empty",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     33u,
     33u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     33u,
     101u,
     294u,
     {freeze_game, 0},
     2,
     18,
     2,
     5},
    {"foreign",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     50u,
     76u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     77u,
     101u,
     6473u,
     {freeze_game, 0},
     20,
     6,
     7,
     3},
    {"far edge",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     12u,
     40u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     33u,
     65535u,
     3724u,
     {freeze_game, 0},
     26,
     18,
     10,
     4},
    {"late",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     4294967295u,
     4294967295u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     4294967295u,
     101u,
     439u,
     {freeze_game, 0},
     44,
     21,
     14,
     5},
    {"impact only",
     {freeze_bolt, 0},
     {freeze_shot, 0},
     {freeze_weapon, 0},
     {freeze_unit, 0},
     13u,
     12u,
     15u,
     2147483653u,
     123u,
     2147483646u,
     16777216u,
     12u,
     101u,
     17u,
     {freeze_game, 0},
     65,
     0,
     19,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FreezeChange freeze_changes[] = {
    {freeze_shot, 216, 0x02},  {freeze_shot, 216, 0x02},  {freeze_shot, 16, 0x2d},
    {freeze_shot, 17, 0xf6},   {freeze_shot, 18, 0xf9},   {freeze_shot, 19, 0x7f},
    {freeze_shot, 20, 0x7b},   {freeze_shot, 24, 0x4e},   {freeze_shot, 25, 0x8e},
    {freeze_shot, 26, 0xdf},   {freeze_shot, 27, 0x7f},   {freeze_shot, 104, 0x26},
    {freeze_shot, 180, 0xff},  {freeze_shot, 181, 0xff},  {freeze_shot, 182, 0xff},
    {freeze_shot, 183, 0x7f},  {freeze_stream, 20, 0xd0}, {freeze_stream, 21, 0x08},
    {freeze_stream, 22, 0x07}, {freeze_stream, 23, 0x56}, {freeze_shot, 104, 0x37},
    {freeze_shot, 180, 0x03},  {freeze_stream, 20, 0xe8}, {freeze_stream, 21, 0xb6},
    {freeze_stream, 22, 0xb8}, {freeze_stream, 23, 0x52}, {freeze_shot, 16, 0x6d},
    {freeze_shot, 17, 0x16},   {freeze_shot, 18, 0x1e},   {freeze_shot, 19, 0x39},
    {freeze_shot, 20, 0x7b},   {freeze_shot, 24, 0x76},   {freeze_shot, 25, 0x4e},
    {freeze_shot, 26, 0x7d},   {freeze_shot, 27, 0xc3},   {freeze_shot, 104, 0x11},
    {freeze_shot, 180, 0xff},  {freeze_shot, 181, 0xff},  {freeze_shot, 182, 0xff},
    {freeze_shot, 183, 0x7f},  {freeze_stream, 20, 0x66}, {freeze_stream, 21, 0xf1},
    {freeze_stream, 22, 0xe0}, {freeze_stream, 23, 0xe1}, {freeze_shot, 16, 0x95},
    {freeze_shot, 17, 0xef},   {freeze_shot, 18, 0xfc},   {freeze_shot, 19, 0x7f},
    {freeze_shot, 20, 0x7b},   {freeze_shot, 24, 0x5e},   {freeze_shot, 25, 0x6f},
    {freeze_shot, 26, 0xf5},   {freeze_shot, 27, 0x7f},   {freeze_shot, 104, 0x04},
    {freeze_shot, 105, 0x00},  {freeze_shot, 106, 0x00},  {freeze_shot, 107, 0x00},
    {freeze_shot, 180, 0xff},  {freeze_shot, 181, 0xff},  {freeze_shot, 182, 0xff},
    {freeze_shot, 183, 0x7f},  {freeze_stream, 20, 0xe9}, {freeze_stream, 21, 0xf5},
    {freeze_stream, 22, 0xfd}, {freeze_stream, 23, 0x9d},
};

enum FreezeCalled : uint8_t {
    freeze_calls_release,
    freeze_calls_impact,
    freeze_calls_visit,
    freeze_calls_stream,
    freeze_calls_discard
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreezeCall {
    FreezeCalled called{};
    uint8_t argument_count{};
    FreezeRef arguments[5]{};
    FreezeRef result{};
};

inline constexpr FreezeCall freeze_calls[] = {
    {freeze_calls_release, 1, {{freeze_shot, 0}}, {-1, 0}},
    {freeze_calls_release, 1, {{freeze_shot, 0}}, {-1, 0}},
    {freeze_calls_impact, 5, {{freeze_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {freeze_calls_visit, 3, {{freeze_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {freeze_calls_visit, 3, {{freeze_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_discard, 1, {{freeze_list, 0}}, {-1, 0}},
    {freeze_calls_visit, 3, {{freeze_unit, 104}, {-1, 2147418112}, {-2, 0}}, {-1, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {freeze_calls_impact, 5, {{freeze_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
    {freeze_calls_visit, 3, {{freeze_unit, 104}, {-1, 3276800}, {-2, 0}}, {-1, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_stream, 0, {}, {freeze_stream, 0}},
    {freeze_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {freeze_calls_impact, 5, {{freeze_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases hkpsmynryy.
// Reference cases, generated: set mttqzryxtg, 6 cases. Do not edit by hand.
enum GroundBuffer : int8_t {
    ground_wander,
    ground_shot,
    ground_unit,
    ground_slot,
    ground_weapon,
    ground_defn,
    ground_side,
    ground_machine,
    ground_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundCase {
    const char* name{};
    GroundRef arg_wander{};
    GroundRef arg_shot{};
    GroundRef arg_unit{};
    GroundRef arg_slot{};
    uint32_t wander_variation{};
    GroundRef shot_weapon{};
    uint32_t shot_target_x{};
    uint32_t shot_target_z{};
    uint32_t shot_base_y{};
    uint32_t unit_x{};
    uint32_t unit_z{};
    GroundRef unit_definition{};
    GroundRef unit_machine{};
    uint16_t slot_a{};
    uint16_t slot_b{};
    uint32_t weapon_step{};
    uint32_t weapon_count{};
    uint32_t weapon_flags{};
    uint32_t weapon_delay{};
    GroundRef defn_side{};
    uint32_t side_nimbus{};
    uint32_t game_tick{};
    GroundRef match{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroundCase ground_cases[] = {
    {"unit axis",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     2687009u,
     2752603u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     65432u,
     1u,
     0u,
     7u,
     {ground_side, 0},
     0u,
     5u,
     {ground_game, 0},
     0,
     18,
     0,
     0},
    {"oblique",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     6619169u,
     4849755u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     999999u,
     3u,
     0u,
     7u,
     {ground_side, 0},
     0u,
     10u,
     {ground_game, 0},
     18,
     29,
     0,
     0},
    {"delayed",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     1966113u,
     5832795u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     4044427537u,
     2u,
     262144u,
     7u,
     {ground_side, 0},
     55u,
     4294967292u,
     {ground_game, 0},
     47,
     34,
     0,
     1},
    {"absent",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     4587553u,
     131163u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     70001u,
     4u,
     262144u,
     7u,
     {ground_side, 0},
     0u,
     144u,
     {ground_game, 0},
     81,
     30,
     1,
     0},
    {"same",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     2621473u,
     2752603u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     286u,
     1u,
     0u,
     7u,
     {ground_side, 0},
     0u,
     4u,
     {ground_game, 0},
     111,
     18,
     1,
     0},
    {"negative",
     {ground_wander, 0},
     {ground_shot, 0},
     {ground_unit, 0},
     {ground_slot, 0},
     31u,
     {ground_weapon, 0},
     1376289u,
     2424923u,
     7u,
     2626102u,
     2752592u,
     {ground_defn, 0},
     {ground_machine, 0},
     65283u,
     35158u,
     4294967295u,
     3u,
     0u,
     7u,
     {ground_side, 0},
     0u,
     55u,
     {ground_game, 0},
     129,
     31,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GroundChange ground_changes[] = {
    {ground_shot, 4, 0x36},   {ground_shot, 5, 0x12},   {ground_shot, 6, 0x48},
    {ground_shot, 10, 0xff},  {ground_shot, 11, 0xff},  {ground_shot, 12, 0x50},
    {ground_shot, 14, 0x2a},  {ground_shot, 96, 0x06},  {ground_shot, 116, 0x05},
    {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff}, {ground_shot, 186, 0x56},
    {ground_shot, 187, 0x89}, {ground_shot, 194, 0xf8}, {ground_shot, 195, 0x41},
    {ground_shot, 196, 0x98}, {ground_shot, 197, 0xff}, {ground_shot, 200, 0x00},
    {ground_shot, 4, 0x9d},   {ground_shot, 5, 0x68},   {ground_shot, 6, 0x44},
    {ground_shot, 10, 0xff},  {ground_shot, 11, 0xff},  {ground_shot, 12, 0xe6},
    {ground_shot, 13, 0xdd},  {ground_shot, 14, 0x38},  {ground_shot, 96, 0x0b},
    {ground_shot, 116, 0x0a}, {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff},
    {ground_shot, 186, 0x56}, {ground_shot, 187, 0x89}, {ground_shot, 188, 0x9f},
    {ground_shot, 189, 0x6a}, {ground_shot, 190, 0x66}, {ground_shot, 191, 0x41},
    {ground_shot, 192, 0x9f}, {ground_shot, 193, 0x9d}, {ground_shot, 194, 0xdb},
    {ground_shot, 195, 0x41}, {ground_shot, 196, 0x7f}, {ground_shot, 197, 0x89},
    {ground_shot, 198, 0x28}, {ground_shot, 200, 0x00}, {ground_shot, 204, 0xee},
    {ground_shot, 205, 0x43}, {ground_shot, 206, 0x15}, {ground_shot, 4, 0x65},
    {ground_shot, 5, 0x69},   {ground_shot, 6, 0x21},   {ground_shot, 10, 0xff},
    {ground_shot, 11, 0xff},  {ground_shot, 12, 0xf4},  {ground_shot, 13, 0x4c},
    {ground_shot, 14, 0x49},  {ground_shot, 96, 0x04},  {ground_shot, 116, 0xfc},
    {ground_shot, 117, 0xff}, {ground_shot, 118, 0xff}, {ground_shot, 119, 0xff},
    {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff}, {ground_shot, 186, 0x56},
    {ground_shot, 187, 0x89}, {ground_shot, 188, 0xfd}, {ground_shot, 189, 0x91},
    {ground_shot, 190, 0xf2}, {ground_shot, 191, 0x41}, {ground_shot, 192, 0x5b},
    {ground_shot, 193, 0x71}, {ground_shot, 194, 0xce}, {ground_shot, 195, 0xc0},
    {ground_shot, 196, 0xd2}, {ground_shot, 197, 0x9e}, {ground_shot, 198, 0xf0},
    {ground_shot, 199, 0xd0}, {ground_shot, 200, 0x00}, {ground_shot, 204, 0xc1},
    {ground_shot, 205, 0xae}, {ground_shot, 206, 0x2e}, {ground_shot, 207, 0xdd},
    {ground_shot, 4, 0x69},   {ground_shot, 5, 0x45},   {ground_shot, 6, 0x3b},
    {ground_shot, 10, 0xff},  {ground_shot, 11, 0xff},  {ground_shot, 12, 0xb7},
    {ground_shot, 13, 0x66},  {ground_shot, 14, 0x10},  {ground_shot, 96, 0x91},
    {ground_shot, 116, 0x90}, {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff},
    {ground_shot, 186, 0x56}, {ground_shot, 187, 0x89}, {ground_shot, 188, 0x66},
    {ground_shot, 189, 0x66}, {ground_shot, 190, 0xc6}, {ground_shot, 191, 0xc1},
    {ground_shot, 192, 0xcd}, {ground_shot, 193, 0xcc}, {ground_shot, 194, 0x94},
    {ground_shot, 195, 0x41}, {ground_shot, 196, 0x42}, {ground_shot, 197, 0x90},
    {ground_shot, 198, 0x02}, {ground_shot, 200, 0x00}, {ground_shot, 204, 0xfd},
    {ground_shot, 205, 0x94}, {ground_shot, 206, 0xfc}, {ground_shot, 207, 0xff},
    {ground_shot, 4, 0x36},   {ground_shot, 5, 0x12},   {ground_shot, 6, 0x28},
    {ground_shot, 10, 0xff},  {ground_shot, 11, 0xff},  {ground_shot, 12, 0x50},
    {ground_shot, 14, 0x2a},  {ground_shot, 96, 0x05},  {ground_shot, 116, 0x04},
    {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff}, {ground_shot, 186, 0x56},
    {ground_shot, 187, 0x89}, {ground_shot, 190, 0xc0}, {ground_shot, 191, 0xff},
    {ground_shot, 194, 0xc0}, {ground_shot, 195, 0xff}, {ground_shot, 200, 0x00},
    {ground_shot, 4, 0xf0},   {ground_shot, 5, 0x1f},   {ground_shot, 6, 0x09},
    {ground_shot, 10, 0xff},  {ground_shot, 11, 0xff},  {ground_shot, 12, 0x81},
    {ground_shot, 13, 0xdb},  {ground_shot, 14, 0x21},  {ground_shot, 96, 0x38},
    {ground_shot, 116, 0x37}, {ground_shot, 184, 0x03}, {ground_shot, 185, 0xff},
    {ground_shot, 186, 0x56}, {ground_shot, 187, 0x89}, {ground_shot, 188, 0x15},
    {ground_shot, 189, 0x75}, {ground_shot, 190, 0xfc}, {ground_shot, 191, 0xc0},
    {ground_shot, 192, 0xa0}, {ground_shot, 193, 0xd5}, {ground_shot, 194, 0xef},
    {ground_shot, 195, 0xc1}, {ground_shot, 196, 0x03}, {ground_shot, 197, 0xce},
    {ground_shot, 198, 0x6d}, {ground_shot, 199, 0x08}, {ground_shot, 200, 0x00},
    {ground_shot, 204, 0xf4}, {ground_shot, 205, 0x86}, {ground_shot, 206, 0xd9},
    {ground_shot, 207, 0xbe},
};

enum GroundCalled : uint8_t { ground_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundCall {
    GroundCalled called{};
    uint8_t argument_count{};
    GroundRef arguments[3]{};
    GroundRef result{};
};

inline constexpr GroundCall ground_calls[] = {
    {ground_calls_start, 3, {{ground_machine, 420}, {-1, 55}, {-1, 0}}, {-1, 0}},
};

// End of reference cases mttqzryxtg.
// Reference cases, generated: set sznrrkwwyk, 15 cases. Do not edit by hand.
enum PhasedBuffer : int8_t { phased_wander, phased_shot, phased_unit, phased_game, phased_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PhasedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PhasedCase {
    const char* name{};
    PhasedRef arg_wander{};
    PhasedRef arg_shot{};
    uint32_t wander_start{};
    uint32_t wander_loop{};
    uint32_t wander_end{};
    uint32_t wander_duration{};
    uint32_t wander_interval{};
    PhasedRef shot_weapon{};
    PhasedRef shot_owner{};
    uint32_t shot_x{};
    uint32_t shot_y{};
    uint32_t shot_z{};
    uint32_t shot_dx{};
    uint32_t shot_dy{};
    uint32_t shot_dz{};
    uint32_t shot_art{};
    uint32_t shot_ready{};
    uint32_t shot_due{};
    uint32_t shot_end{};
    uint32_t shot_seed{};
    /// Bit pattern.
    uint32_t shot_spread_x{};
    /// Bit pattern.
    uint32_t shot_spread_z{};
    uint32_t shot_base_x{};
    uint32_t shot_base_y{};
    uint32_t shot_base_z{};
    uint32_t unit_x{};
    uint32_t unit_y{};
    uint32_t unit_z{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    uint32_t weapon_steps{};
    PhasedRef match{};
    /// Index into phased_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into phased_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PhasedCase phased_cases[] = {
    {"waiting",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     9u,
     3u,
     {phased_game, 0},
     0,
     0,
     0,
     0},
    {"owner gone",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     0u,
     9u,
     3u,
     {phased_game, 0},
     0,
     1,
     0,
     1},
    {"disabled",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16781312u,
     9u,
     3u,
     {phased_game, 0},
     1,
     1,
     1,
     1},
    {"start",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     10u,
     3u,
     {phased_game, 0},
     2,
     2,
     2,
     1},
    {"no start",
     {phased_wander, 0},
     {phased_shot, 0},
     0u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     10u,
     3u,
     {phased_game, 0},
     4,
     15,
     3,
     1},
    {"starting",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     10u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     19,
     0,
     4,
     1},
    {"ready",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     10u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     19,
     16,
     5,
     2},
    {"ending",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     30u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     35,
     6,
     7,
     1},
    {"finished",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     30u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     41,
     3,
     8,
     2},
    {"flight",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     44,
     18,
     10,
     2},
    {"no change",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     13u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     62,
     6,
     12,
     2},
    {"end now",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     12u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     68,
     20,
     14,
     3},
    {"expire",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     0u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     11u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     88,
     19,
     17,
     3},
    {"stationary",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     12u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     0u,
     {phased_game, 0},
     107,
     12,
     20,
     2},
    {"late change",
     {phased_wander, 0},
     {phased_shot, 0},
     10u,
     20u,
     30u,
     23u,
     9u,
     {phased_weapon, 0},
     {phased_unit, 0},
     2147483647u,
     68u,
     73u,
     5u,
     9u,
     4294967280u,
     20u,
     10u,
     9u,
     14u,
     179u,
     0x40e80000u,
     0xc1520000u,
     2147483654u,
     63u,
     4294906420u,
     0u,
     0u,
     0u,
     16777216u,
     12u,
     3u,
     {phased_game, 0},
     119,
     18,
     22,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PhasedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PhasedChange phased_changes[] = {
    {phased_shot, 216, 0x02}, {phased_shot, 216, 0x02}, {phased_shot, 62, 0x02},
    {phased_shot, 68, 0x0a},  {phased_shot, 28, 0x3a},  {phased_shot, 29, 0xc5},
    {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},  {phased_shot, 32, 0x3f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 62, 0x02},  {phased_shot, 100, 0x13}, {phased_shot, 112, 0x21},
    {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36}, {phased_shot, 186, 0xcb},
    {phased_shot, 187, 0x45}, {phased_shot, 28, 0x3a},  {phased_shot, 29, 0xc5},
    {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},  {phased_shot, 32, 0x3f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 62, 0x02},  {phased_shot, 68, 0x14},  {phased_shot, 100, 0x15},
    {phased_shot, 112, 0x23}, {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36},
    {phased_shot, 186, 0xcb}, {phased_shot, 187, 0x45}, {phased_shot, 4, 0x0e},
    {phased_shot, 5, 0x00},   {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},
    {phased_shot, 8, 0x5f},   {phased_shot, 12, 0x19},  {phased_shot, 60, 0x01},
    {phased_shot, 68, 0x00},  {phased_shot, 216, 0x02}, {phased_shot, 4, 0x0e},
    {phased_shot, 5, 0x00},   {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},
    {phased_shot, 8, 0x5f},   {phased_shot, 12, 0x19},  {phased_shot, 28, 0x3a},
    {phased_shot, 29, 0xc5},  {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 100, 0x15}, {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36},
    {phased_shot, 186, 0xcb}, {phased_shot, 187, 0x45}, {phased_shot, 4, 0x0e},
    {phased_shot, 5, 0x00},   {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},
    {phased_shot, 8, 0x5f},   {phased_shot, 12, 0x19},  {phased_shot, 4, 0x0e},
    {phased_shot, 5, 0x00},   {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},
    {phased_shot, 8, 0x5f},   {phased_shot, 12, 0x19},  {phased_shot, 28, 0x3a},
    {phased_shot, 29, 0xc5},  {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 62, 0x02},  {phased_shot, 68, 0x1e},  {phased_shot, 100, 0x15},
    {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36}, {phased_shot, 186, 0xcb},
    {phased_shot, 187, 0x45}, {phased_shot, 4, 0x0e},   {phased_shot, 5, 0x00},
    {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},   {phased_shot, 8, 0x5f},
    {phased_shot, 12, 0x19},  {phased_shot, 28, 0x3a},  {phased_shot, 29, 0xc5},
    {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},  {phased_shot, 36, 0x08},
    {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},  {phased_shot, 100, 0x15},
    {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36}, {phased_shot, 186, 0xcb},
    {phased_shot, 187, 0x45}, {phased_shot, 216, 0x02}, {phased_shot, 28, 0x3a},
    {phased_shot, 29, 0xc5},  {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 100, 0x15}, {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36},
    {phased_shot, 186, 0xcb}, {phased_shot, 187, 0x45}, {phased_shot, 4, 0x0e},
    {phased_shot, 5, 0x00},   {phased_shot, 6, 0x00},   {phased_shot, 7, 0x80},
    {phased_shot, 8, 0x5f},   {phased_shot, 12, 0x19},  {phased_shot, 28, 0x3a},
    {phased_shot, 29, 0xc5},  {phased_shot, 30, 0xf8},  {phased_shot, 31, 0x7f},
    {phased_shot, 36, 0x08},  {phased_shot, 37, 0xe2},  {phased_shot, 38, 0xfd},
    {phased_shot, 100, 0x12}, {phased_shot, 184, 0x9a}, {phased_shot, 185, 0x36},
    {phased_shot, 186, 0xcb}, {phased_shot, 187, 0x45},
};

enum PhasedCalled : uint8_t {
    phased_calls_start,
    phased_calls_advance,
    phased_calls_impact,
    phased_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PhasedCall {
    PhasedCalled called{};
    uint8_t argument_count{};
    PhasedRef arguments[5]{};
    PhasedRef result{};
};

inline constexpr PhasedCall phased_calls[] = {
    {phased_calls_release, 1, {{phased_shot, 0}}, {-1, 0}},
    {phased_calls_release, 1, {{phased_shot, 0}}, {-1, 0}},
    {phased_calls_start, 3, {{phased_shot, 60}, {-1, 10}, {-1, 0}}, {-1, 0}},
    {phased_calls_start, 3, {{phased_shot, 60}, {-1, 20}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_start, 3, {{phased_shot, 60}, {-1, 20}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_release, 1, {{phased_shot, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {phased_calls_start, 3, {{phased_shot, 60}, {-1, 30}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {phased_calls_release, 1, {{phased_shot, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {phased_calls_advance, 1, {{phased_shot, 60}}, {-1, 0}},
    {phased_calls_impact, 5, {{phased_shot, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases sznrrkwwyk.

// Reference cases, generated: set rhhpnkymvw, 2 cases. Do not edit by hand.
enum PulseMarkBuffer : int8_t { pulse_mark_shot, pulse_mark_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PulseMarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PulseMarkCase {
    const char* name{};
    PulseMarkRef shot_ptr{};
    int32_t second{};
    int32_t third{};
    PulseMarkRef shot_owner{};
    uint32_t shot_flags{};
    uint32_t unit_bits{};
    /// Index into pulse_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PulseMarkCase pulse_mark_cases[] = {
    {"live", {pulse_mark_shot, 0}, 3, 1, {pulse_mark_unit, 0}, 0u, 0u, 0, 1},
    {"released", {pulse_mark_shot, 0}, 3, 1, {pulse_mark_unit, 0}, 2u, 0u, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PulseMarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PulseMarkChange pulse_mark_changes[] = {
    {pulse_mark_unit, 211, 0x01},
    {pulse_mark_unit, 211, 0x01},
};

// End of reference cases rhhpnkymvw.
// Reference cases, generated: set rxnvgyyyzy, 1 case. Do not edit by hand.
enum ScoreMindBuffer : int8_t {
    score_mind_shot,
    score_mind_weapon,
    score_mind_owner,
    score_mind_unit,
    score_mind_definition,
    score_mind_game,
    score_mind_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreMindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScoreMindCase {
    const char* name{};
    ScoreMindRef input_shot{};
    ScoreMindRef input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    ScoreMindRef shot_weapon{};
    ScoreMindRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    ScoreMindRef unit_def{};
    uint8_t unit_seat{};
    uint32_t definition_capabilities{};
    uint32_t runtime_seed{};
    ScoreMindRef match{};
    int32_t result{};
};

inline constexpr ScoreMindCase score_mind_cases[] = {
    {"capture immune",
     {score_mind_shot, 0},
     {score_mind_unit, 0},
     0x00000000u,
     {score_mind_weapon, 0},
     {score_mind_owner, 0},
     0u,
     0,
     0,
     1u,
     {0, 0, 0},
     {score_mind_definition, 0},
     1u,
     1048576u,
     7u,
     {score_mind_game, 0},
     0},
};

// End of reference cases rxnvgyyyzy.
// Reference cases, generated: set qjzjnmnggr, 1 case. Do not edit by hand.
enum ScoreFreezeBuffer : int8_t {
    score_freeze_shot,
    score_freeze_weapon,
    score_freeze_owner,
    score_freeze_unit,
    score_freeze_definition,
    score_freeze_game,
    score_freeze_runtime
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreFreezeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScoreFreezeCase {
    const char* name{};
    ScoreFreezeRef input_shot{};
    ScoreFreezeRef input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    ScoreFreezeRef shot_weapon{};
    ScoreFreezeRef shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    ScoreFreezeRef unit_def{};
    uint8_t unit_seat{};
    uint32_t definition_capabilities{};
    uint32_t runtime_seed{};
    ScoreFreezeRef match{};
    int32_t result{};
    /// Index into score_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into score_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScoreFreezeCase score_freeze_cases[] = {
    {"capture immune",
     {score_freeze_shot, 0},
     {score_freeze_unit, 0},
     0x00000000u,
     {score_freeze_weapon, 0},
     {score_freeze_owner, 0},
     0u,
     0,
     0,
     1u,
     {0, 0, 0},
     {score_freeze_definition, 0},
     1u,
     1048576u,
     7u,
     {score_freeze_game, 0},
     1,
     0,
     3,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScoreFreezeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScoreFreezeChange score_freeze_changes[] = {
    {score_freeze_runtime, 20, 0xae},
    {score_freeze_runtime, 21, 0x7a},
    {score_freeze_runtime, 22, 0x3d},
};

enum ScoreFreezeCalled : uint8_t {
    score_freeze_calls_level,
    score_freeze_calls_state,
    score_freeze_calls_take,
    score_freeze_calls_hit,
    score_freeze_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScoreFreezeCall {
    ScoreFreezeCalled called{};
    uint8_t argument_count{};
    ScoreFreezeRef arguments[1]{};
    ScoreFreezeRef result{};
};

inline constexpr ScoreFreezeCall score_freeze_calls[] = {
    {score_freeze_calls_level, 1, {{score_freeze_unit, 0}}, {-1, 0}},
    {score_freeze_calls_state, 0, {}, {score_freeze_runtime, 0}},
};
// End of reference cases qjzjnmnggr.

// Reference cases, generated: set rstpkxntyw, 10 cases. Do not edit by hand.
enum StartRingsBuffer : int8_t {
    start_rings_remote,
    start_rings_shot,
    start_rings_art,
    start_rings_game,
    start_rings_weapon,
    start_rings_emitter,
    start_rings_sentinel
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartRingsCase {
    const char* name{};
    StartRingsRef arg_remote{};
    StartRingsRef arg_shot{};
    StartRingsRef remote_radius_begin{};
    StartRingsRef remote_radius_end{};
    int32_t remote_sprites{};
    int32_t remote_rings{};
    int32_t remote_duration{};
    int32_t remote_delay{};
    StartRingsRef shot_emitter{};
    StartRingsRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_remaining{};
    uint32_t shot_deadline{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    StartRingsRef emitter_operations{};
    StartRingsRef emitter_head{};
    uint32_t emitter_size{};
    uint32_t emitter_limit{};
    StartRingsRef active{};
    /// Index into start_rings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartRingsCase start_rings_cases[] = {
    {"no art",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {-1, 0},
     {-1, 0},
     8,
     2,
     30,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     127u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     0,
     0,
     0,
     0},
    {"empty list",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 0},
     8,
     2,
     30,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     127u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     0,
     0,
     0,
     0},
    {"one ring",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 4},
     8,
     1,
     7,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     65u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     0,
     13,
     0,
     3},
    {"two rings",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 8},
     14,
     2,
     30,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     190u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     13,
     12,
     3,
     3},
    {"three rings",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 12},
     12,
     3,
     13,
     17,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     391u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     25,
     13,
     6,
     3},
    {"clock wraps",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 8},
     8,
     2,
     1,
     5,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     4294967293u,
     65535u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     38,
     12,
     9,
     3},
    {"negative duration",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 4},
     8,
     1,
     -3,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     93u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     50,
     13,
     12,
     3},
    {"zero duration",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 4},
     8,
     1,
     0,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     16u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     63,
     13,
     15,
     3},
    {"long duration",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 12},
     8,
     3,
     65543,
     9,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     257u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     76,
     13,
     18,
     3},
    {"empty burst",
     {start_rings_remote, 0},
     {start_rings_shot, 0},
     {start_rings_art, 0},
     {start_rings_art, 4},
     0,
     2,
     30,
     0,
     {-1, 0},
     {start_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     8u,
     {-1, 0},
     {-1, 0},
     77u,
     99u,
     {start_rings_game, 0},
     89,
     11,
     21,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartRingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartRingsChange start_rings_changes[] = {
    {start_rings_shot, 177, 0xb4},   {start_rings_shot, 178, 0x01},
    {start_rings_shot, 179, 0x38},   {start_rings_shot, 208, 0x00},
    {start_rings_shot, 212, 0x6d},   {start_rings_emitter, 0, 0x10},
    {start_rings_emitter, 1, 0xeb},  {start_rings_emitter, 2, 0xd5},
    {start_rings_emitter, 9, 0xb5},  {start_rings_emitter, 10, 0x01},
    {start_rings_emitter, 11, 0x38}, {start_rings_emitter, 12, 0x00},
    {start_rings_emitter, 16, 0x08}, {start_rings_shot, 177, 0xb4},
    {start_rings_shot, 178, 0x01},   {start_rings_shot, 179, 0x38},
    {start_rings_shot, 212, 0x6d},   {start_rings_emitter, 0, 0x10},
    {start_rings_emitter, 1, 0xeb},  {start_rings_emitter, 2, 0xd5},
    {start_rings_emitter, 9, 0xb5},  {start_rings_emitter, 10, 0x01},
    {start_rings_emitter, 11, 0x38}, {start_rings_emitter, 12, 0x00},
    {start_rings_emitter, 16, 0x1c}, {start_rings_shot, 177, 0xb4},
    {start_rings_shot, 178, 0x01},   {start_rings_shot, 179, 0x38},
    {start_rings_shot, 208, 0x02},   {start_rings_shot, 212, 0x75},
    {start_rings_emitter, 0, 0x10},  {start_rings_emitter, 1, 0xeb},
    {start_rings_emitter, 2, 0xd5},  {start_rings_emitter, 9, 0xb5},
    {start_rings_emitter, 10, 0x01}, {start_rings_emitter, 11, 0x38},
    {start_rings_emitter, 12, 0x00}, {start_rings_emitter, 16, 0x24},
    {start_rings_shot, 177, 0xb4},   {start_rings_shot, 178, 0x01},
    {start_rings_shot, 179, 0x38},   {start_rings_shot, 212, 0x02},
    {start_rings_emitter, 0, 0x10},  {start_rings_emitter, 1, 0xeb},
    {start_rings_emitter, 2, 0xd5},  {start_rings_emitter, 9, 0xb5},
    {start_rings_emitter, 10, 0x01}, {start_rings_emitter, 11, 0x38},
    {start_rings_emitter, 12, 0x00}, {start_rings_emitter, 16, 0x10},
    {start_rings_shot, 177, 0xb4},   {start_rings_shot, 178, 0x01},
    {start_rings_shot, 179, 0x38},   {start_rings_shot, 208, 0x00},
    {start_rings_shot, 212, 0x6d},   {start_rings_emitter, 0, 0x10},
    {start_rings_emitter, 1, 0xeb},  {start_rings_emitter, 2, 0xd5},
    {start_rings_emitter, 9, 0xb5},  {start_rings_emitter, 10, 0x01},
    {start_rings_emitter, 11, 0x38}, {start_rings_emitter, 12, 0x00},
    {start_rings_emitter, 16, 0x08}, {start_rings_shot, 177, 0xb4},
    {start_rings_shot, 178, 0x01},   {start_rings_shot, 179, 0x38},
    {start_rings_shot, 208, 0x00},   {start_rings_shot, 212, 0x6d},
    {start_rings_emitter, 0, 0x10},  {start_rings_emitter, 1, 0xeb},
    {start_rings_emitter, 2, 0xd5},  {start_rings_emitter, 9, 0xb5},
    {start_rings_emitter, 10, 0x01}, {start_rings_emitter, 11, 0x38},
    {start_rings_emitter, 12, 0x00}, {start_rings_emitter, 16, 0x08},
    {start_rings_shot, 177, 0xb4},   {start_rings_shot, 178, 0x01},
    {start_rings_shot, 179, 0x38},   {start_rings_shot, 208, 0x02},
    {start_rings_shot, 212, 0x6d},   {start_rings_emitter, 0, 0x10},
    {start_rings_emitter, 1, 0xeb},  {start_rings_emitter, 2, 0xd5},
    {start_rings_emitter, 9, 0xb5},  {start_rings_emitter, 10, 0x01},
    {start_rings_emitter, 11, 0x38}, {start_rings_emitter, 12, 0x00},
    {start_rings_emitter, 16, 0x18}, {start_rings_shot, 177, 0xb4},
    {start_rings_shot, 178, 0x01},   {start_rings_shot, 179, 0x38},
    {start_rings_emitter, 0, 0x10},  {start_rings_emitter, 1, 0xeb},
    {start_rings_emitter, 2, 0xd5},  {start_rings_emitter, 9, 0xb5},
    {start_rings_emitter, 10, 0x01}, {start_rings_emitter, 11, 0x38},
    {start_rings_emitter, 12, 0x00}, {start_rings_emitter, 16, 0x00},
};

enum StartRingsCalled : uint8_t {
    start_rings_calls_claim,
    start_rings_calls_head,
    start_rings_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartRingsCall {
    StartRingsCalled called{};
    uint8_t argument_count{};
    StartRingsRef arguments[6]{};
    StartRingsRef result{};
};

inline constexpr StartRingsCall start_rings_calls[] = {
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 8},
      {start_rings_shot, 40},
      {-1, 7},
      {-1, 299593},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 14},
      {start_rings_shot, 40},
      {-1, 30},
      {-1, 207530},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 12},
      {start_rings_shot, 40},
      {-1, 13},
      {-1, 983040},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 8},
      {start_rings_shot, 40},
      {-1, 1},
      {-1, 2147418112},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 8},
      {start_rings_shot, 40},
      {-1, 4294967293},
      {-1, 4293962411},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 8},
      {start_rings_shot, 40},
      {-1, 0},
      {-1, 0},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 8},
      {start_rings_shot, 40},
      {-1, 65543},
      {-1, 1198372},
      {start_rings_remote, 24}},
     {-1, 0}},
    {start_rings_calls_claim, 1, {{-1, 20}}, {start_rings_emitter, 0}},
    {start_rings_calls_head,
     3,
     {{start_rings_emitter, 4}, {-1, 0}, {-1, 0}},
     {start_rings_sentinel, 0}},
    {start_rings_calls_emit,
     6,
     {{start_rings_emitter, 0},
      {-1, 0},
      {start_rings_shot, 40},
      {-1, 30},
      {-1, 8738},
      {start_rings_remote, 24}},
     {-1, 0}},
};
// End of reference cases rstpkxntyw.

// Reference cases, generated: set jqmzqwyntk, 9 cases. Do not edit by hand.
enum StepRingsBuffer : int8_t {
    step_rings_remote,
    step_rings_shot,
    step_rings_art,
    step_rings_game,
    step_rings_weapon,
    step_rings_emitter
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepRingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepRingsCase {
    const char* name{};
    StepRingsRef arg_remote{};
    StepRingsRef arg_shot{};
    StepRingsRef remote_radius_begin{};
    StepRingsRef remote_radius_end{};
    int32_t remote_sprites{};
    int32_t remote_rings{};
    int32_t remote_duration{};
    int32_t remote_delay{};
    StepRingsRef shot_emitter{};
    StepRingsRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_remaining{};
    uint32_t shot_deadline{};
    uint32_t game_tick{};
    uint16_t weapon_area{};
    StepRingsRef active{};
    /// Index into step_rings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepRingsCase step_rings_cases[] = {
    {"no art",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {-1, 0},
     {-1, 0},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     0,
     0},
    {"empty list",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 0},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     0,
     0},
    {"before",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 4},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     99u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     0,
     1},
    {"after",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 4},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     101u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     1,
     1},
    {"spent",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 4},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     0,
     100u,
     100u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     2,
     1},
    {"below zero",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 4},
     8,
     2,
     30,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     -1,
     100u,
     100u,
     127u,
     {step_rings_game, 0},
     0,
     0,
     3,
     1},
    {"last ring",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 4},
     8,
     2,
     7,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     100u,
     100u,
     65u,
     {step_rings_game, 0},
     0,
     2,
     4,
     2},
    {"next ring",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 12},
     9,
     3,
     30,
     17,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     2,
     100u,
     100u,
     190u,
     {step_rings_game, 0},
     2,
     2,
     6,
     2},
    {"clock wraps",
     {step_rings_remote, 0},
     {step_rings_shot, 0},
     {step_rings_art, 0},
     {step_rings_art, 8},
     8,
     2,
     1,
     9,
     {step_rings_emitter, 0},
     {step_rings_weapon, 0},
     -65536,
     987,
     354545,
     1,
     4294967293u,
     4294967293u,
     65535u,
     {step_rings_game, 0},
     4,
     5,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepRingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepRingsChange step_rings_changes[] = {
    {step_rings_shot, 208, 0x00},
    {step_rings_shot, 212, 0x6d},
    {step_rings_shot, 208, 0x01},
    {step_rings_shot, 212, 0x75},
    {step_rings_shot, 208, 0x00},
    {step_rings_shot, 212, 0x06},
    {step_rings_shot, 213, 0x00},
    {step_rings_shot, 214, 0x00},
    {step_rings_shot, 215, 0x00},
};

enum StepRingsCalled : uint8_t { step_rings_calls_emit, step_rings_calls_step };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepRingsCall {
    StepRingsCalled called{};
    uint8_t argument_count{};
    StepRingsRef arguments[6]{};
    StepRingsRef result{};
};

inline constexpr StepRingsCall step_rings_calls[] = {
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_emit,
     6,
     {{step_rings_emitter, 0},
      {-1, 8},
      {step_rings_shot, 40},
      {-1, 7},
      {-1, 299593},
      {step_rings_remote, 24}},
     {-1, 0}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_emit,
     6,
     {{step_rings_emitter, 0},
      {-1, 9},
      {step_rings_shot, 40},
      {-1, 30},
      {-1, 207530},
      {step_rings_remote, 24}},
     {-1, 0}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
    {step_rings_calls_emit,
     6,
     {{step_rings_emitter, 0},
      {-1, 8},
      {step_rings_shot, 40},
      {-1, 1},
      {-1, 2147418112},
      {step_rings_remote, 24}},
     {-1, 0}},
    {step_rings_calls_step, 1, {{step_rings_emitter, 0}}, {-1, 1}},
};
// End of reference cases jqmzqwyntk.

// Reference cases, generated: set yjrsrzykzj, 4 cases. Do not edit by hand.
enum DrawRingsBuffer : int8_t {
    draw_rings_remote,
    draw_rings_shot,
    draw_rings_art,
    draw_rings_emitter,
    draw_rings_holder,
    draw_rings_surface,
    draw_rings_ops
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawRingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawRingsCase {
    const char* name{};
    DrawRingsRef arg_remote{};
    DrawRingsRef arg_shot{};
    DrawRingsRef remote_radius_begin{};
    DrawRingsRef remote_radius_end{};
    DrawRingsRef shot_emitter{};
    DrawRingsRef surface_operations{};
    /// Index into draw_rings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawRingsCase draw_rings_cases[] = {
    {"no art",
     {draw_rings_remote, 0},
     {draw_rings_shot, 0},
     {-1, 0},
     {-1, 0},
     {draw_rings_emitter, 0},
     {draw_rings_ops, 0},
     0,
     0},
    {"empty list",
     {draw_rings_remote, 0},
     {draw_rings_shot, 0},
     {draw_rings_art, 0},
     {draw_rings_art, 0},
     {draw_rings_emitter, 0},
     {draw_rings_ops, 0},
     0,
     0},
    {"single art",
     {draw_rings_remote, 0},
     {draw_rings_shot, 0},
     {draw_rings_art, 0},
     {draw_rings_art, 4},
     {draw_rings_emitter, 0},
     {draw_rings_ops, 0},
     0,
     6},
    {"three images",
     {draw_rings_remote, 0},
     {draw_rings_shot, 0},
     {draw_rings_art, 0},
     {draw_rings_art, 12},
     {draw_rings_emitter, 0},
     {draw_rings_ops, 0},
     6,
     6},
};

enum DrawRingsCalled : uint8_t {
    draw_rings_calls_current,
    draw_rings_calls_lock,
    draw_rings_calls_state,
    draw_rings_calls_draw,
    draw_rings_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawRingsCall {
    DrawRingsCalled called{};
    uint8_t argument_count{};
    DrawRingsRef arguments[2]{};
    DrawRingsRef result{};
};

inline constexpr DrawRingsCall draw_rings_calls[] = {
    {draw_rings_calls_current, 0, {}, {draw_rings_holder, 0}},
    {draw_rings_calls_lock, 1, {{draw_rings_holder, 0}}, {draw_rings_surface, 0}},
    {draw_rings_calls_state, 2, {{draw_rings_surface, 0}, {-1, 5}}, {-1, 0}},
    {draw_rings_calls_draw, 1, {{draw_rings_emitter, 0}}, {-1, 0}},
    {draw_rings_calls_current, 0, {}, {draw_rings_holder, 0}},
    {draw_rings_calls_unlock, 1, {{draw_rings_holder, 0}}, {-1, 0}},
    {draw_rings_calls_current, 0, {}, {draw_rings_holder, 0}},
    {draw_rings_calls_lock, 1, {{draw_rings_holder, 0}}, {draw_rings_surface, 0}},
    {draw_rings_calls_state, 2, {{draw_rings_surface, 0}, {-1, 5}}, {-1, 0}},
    {draw_rings_calls_draw, 1, {{draw_rings_emitter, 0}}, {-1, 0}},
    {draw_rings_calls_current, 0, {}, {draw_rings_holder, 0}},
    {draw_rings_calls_unlock, 1, {{draw_rings_holder, 0}}, {-1, 0}},
};
// End of reference cases yjrsrzykzj.

// Reference cases, generated: set nrjygtmpms, 3 cases. Do not edit by hand.
enum WaveDrawBuffer : int8_t { wave_draw_game, wave_draw_behavior, wave_draw_shot };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaveDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaveDrawCase {
    const char* name{};
    WaveDrawRef arg_behavior{};
    WaveDrawRef arg_shot{};
    uint32_t game_tick{};
    uint32_t shot_ready{};
    WaveDrawRef clock{};
    /// Index into wave_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaveDrawCase wave_draw_cases[] = {
    {"30", {wave_draw_behavior, 0}, {wave_draw_shot, 0}, 30u, 31u, {wave_draw_game, 0}, 0, 0},
    {"31", {wave_draw_behavior, 0}, {wave_draw_shot, 0}, 31u, 31u, {wave_draw_game, 0}, 0, 1},
    {"32", {wave_draw_behavior, 0}, {wave_draw_shot, 0}, 32u, 31u, {wave_draw_game, 0}, 1, 1},
};

enum WaveDrawCalled : uint8_t { wave_draw_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaveDrawCall {
    WaveDrawCalled called{};
    uint8_t argument_count{};
    WaveDrawRef arguments[2]{};
    WaveDrawRef result{};
};

inline constexpr WaveDrawCall wave_draw_calls[] = {
    {wave_draw_calls_draw, 2, {{wave_draw_behavior, 0}, {wave_draw_shot, 0}}, {-1, 0}},
    {wave_draw_calls_draw, 2, {{wave_draw_behavior, 0}, {wave_draw_shot, 0}}, {-1, 0}},
};
// End of reference cases nrjygtmpms.

// Reference cases, generated: set jvwzsmxyyk, 4 cases. Do not edit by hand.
enum WaveLaunchBuffer : int8_t {
    wave_launch_game,
    wave_launch_behavior,
    wave_launch_shot,
    wave_launch_unit,
    wave_launch_slot,
    wave_launch_spell,
    wave_launch_kind,
    wave_launch_side,
    wave_launch_machine
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaveLaunchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaveLaunchCase {
    const char* name{};
    WaveLaunchRef arg_behavior{};
    WaveLaunchRef arg_shot{};
    WaveLaunchRef arg_unit{};
    WaveLaunchRef arg_slot{};
    uint32_t game_tick{};
    WaveLaunchRef shot_weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    WaveLaunchRef unit_definition{};
    WaveLaunchRef unit_machine{};
    uint32_t spell_flags{};
    int32_t spell_delay{};
    WaveLaunchRef kind_side{};
    uint32_t side_nimbus{};
    WaveLaunchRef clock{};
    /// Index into wave_launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wave_launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaveLaunchCase wave_launch_cases[] = {
    {"plain",
     {wave_launch_behavior, 0},
     {wave_launch_shot, 0},
     {wave_launch_unit, 0},
     {wave_launch_slot, 0},
     31u,
     {wave_launch_spell, 0},
     -423,
     813,
     1877,
     {wave_launch_kind, 0},
     {wave_launch_machine, 0},
     0u,
     4,
     {wave_launch_side, 0},
     93u,
     {wave_launch_game, 0},
     0,
     14,
     0,
     0},
    {"no art",
     {wave_launch_behavior, 0},
     {wave_launch_shot, 0},
     {wave_launch_unit, 0},
     {wave_launch_slot, 0},
     37u,
     {wave_launch_spell, 0},
     -423,
     813,
     1877,
     {wave_launch_kind, 0},
     {wave_launch_machine, 0},
     262144u,
     6,
     {wave_launch_side, 0},
     0u,
     {wave_launch_game, 0},
     14,
     14,
     0,
     0},
    {"buildup",
     {wave_launch_behavior, 0},
     {wave_launch_shot, 0},
     {wave_launch_unit, 0},
     {wave_launch_slot, 0},
     419u,
     {wave_launch_spell, 0},
     -423,
     813,
     1877,
     {wave_launch_kind, 0},
     {wave_launch_machine, 0},
     262144u,
     17,
     {wave_launch_side, 0},
     93u,
     {wave_launch_game, 0},
     28,
     16,
     0,
     1},
    {"wrap",
     {wave_launch_behavior, 0},
     {wave_launch_shot, 0},
     {wave_launch_unit, 0},
     {wave_launch_slot, 0},
     4294967290u,
     {wave_launch_spell, 0},
     -423,
     813,
     1877,
     {wave_launch_kind, 0},
     {wave_launch_machine, 0},
     262144u,
     11,
     {wave_launch_side, 0},
     93u,
     {wave_launch_game, 0},
     44,
     17,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WaveLaunchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WaveLaunchChange wave_launch_changes[] = {
    {wave_launch_shot, 4, 0x59},   {wave_launch_shot, 5, 0xfe},   {wave_launch_shot, 6, 0xff},
    {wave_launch_shot, 7, 0xff},   {wave_launch_shot, 8, 0x2d},   {wave_launch_shot, 9, 0x03},
    {wave_launch_shot, 12, 0x55},  {wave_launch_shot, 13, 0x07},  {wave_launch_shot, 84, 0xa8},
    {wave_launch_shot, 85, 0xba},  {wave_launch_shot, 86, 0x01},  {wave_launch_shot, 87, 0x38},
    {wave_launch_shot, 96, 0x20},  {wave_launch_shot, 116, 0x1f}, {wave_launch_shot, 4, 0x59},
    {wave_launch_shot, 5, 0xfe},   {wave_launch_shot, 6, 0xff},   {wave_launch_shot, 7, 0xff},
    {wave_launch_shot, 8, 0x2d},   {wave_launch_shot, 9, 0x03},   {wave_launch_shot, 12, 0x55},
    {wave_launch_shot, 13, 0x07},  {wave_launch_shot, 84, 0xa8},  {wave_launch_shot, 85, 0xba},
    {wave_launch_shot, 86, 0x01},  {wave_launch_shot, 87, 0x38},  {wave_launch_shot, 96, 0x26},
    {wave_launch_shot, 116, 0x25}, {wave_launch_shot, 4, 0x59},   {wave_launch_shot, 5, 0xfe},
    {wave_launch_shot, 6, 0xff},   {wave_launch_shot, 7, 0xff},   {wave_launch_shot, 8, 0x2d},
    {wave_launch_shot, 9, 0x03},   {wave_launch_shot, 12, 0x55},  {wave_launch_shot, 13, 0x07},
    {wave_launch_shot, 84, 0xa8},  {wave_launch_shot, 85, 0xba},  {wave_launch_shot, 86, 0x01},
    {wave_launch_shot, 87, 0x38},  {wave_launch_shot, 96, 0xb5},  {wave_launch_shot, 97, 0x01},
    {wave_launch_shot, 116, 0xa3}, {wave_launch_shot, 117, 0x01}, {wave_launch_shot, 4, 0x59},
    {wave_launch_shot, 5, 0xfe},   {wave_launch_shot, 6, 0xff},   {wave_launch_shot, 7, 0xff},
    {wave_launch_shot, 8, 0x2d},   {wave_launch_shot, 9, 0x03},   {wave_launch_shot, 12, 0x55},
    {wave_launch_shot, 13, 0x07},  {wave_launch_shot, 84, 0xa8},  {wave_launch_shot, 85, 0xba},
    {wave_launch_shot, 86, 0x01},  {wave_launch_shot, 87, 0x38},  {wave_launch_shot, 96, 0x06},
    {wave_launch_shot, 116, 0xfa}, {wave_launch_shot, 117, 0xff}, {wave_launch_shot, 118, 0xff},
    {wave_launch_shot, 119, 0xff},
};

enum WaveLaunchCalled : uint8_t { wave_launch_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaveLaunchCall {
    WaveLaunchCalled called{};
    uint8_t argument_count{};
    WaveLaunchRef arguments[3]{};
    WaveLaunchRef result{};
};

inline constexpr WaveLaunchCall wave_launch_calls[] = {
    {wave_launch_calls_start, 3, {{wave_launch_machine, 420}, {-1, 93}, {-1, 0}}, {-1, 0}},
    {wave_launch_calls_start, 3, {{wave_launch_machine, 420}, {-1, 93}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jvwzsmxyyk.

// Reference cases, generated: set rqxpvswzrr, 3 cases. Do not edit by hand.
enum WavePulseBuffer : int8_t { wave_pulse_game, wave_pulse_behavior, wave_pulse_shot };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WavePulseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WavePulseCase {
    const char* name{};
    WavePulseRef arg_behavior{};
    WavePulseRef arg_shot{};
    uint32_t game_tick{};
    uint32_t shot_strike{};
    WavePulseRef clock{};
    /// Index into wave_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WavePulseCase wave_pulse_cases[] = {
    {"44", {wave_pulse_behavior, 0}, {wave_pulse_shot, 0}, 44u, 45u, {wave_pulse_game, 0}, 0, 0},
    {"45", {wave_pulse_behavior, 0}, {wave_pulse_shot, 0}, 45u, 45u, {wave_pulse_game, 0}, 0, 1},
    {"46", {wave_pulse_behavior, 0}, {wave_pulse_shot, 0}, 46u, 45u, {wave_pulse_game, 0}, 1, 0},
};

enum WavePulseCalled : uint8_t { wave_pulse_calls_impact };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WavePulseCall {
    WavePulseCalled called{};
    uint8_t argument_count{};
    WavePulseRef arguments[5]{};
    WavePulseRef result{};
};

inline constexpr WavePulseCall wave_pulse_calls[] = {
    {wave_pulse_calls_impact,
     5,
     {{wave_pulse_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases rqxpvswzrr.

// Reference cases, generated: set qzrmhpvspx, 9 cases. Do not edit by hand.
enum WaveStepBuffer : int8_t { wave_step_game, wave_step_behavior, wave_step_unit, wave_step_shot };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaveStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaveStepCase {
    const char* name{};
    WaveStepRef arg_behavior{};
    WaveStepRef arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    WaveStepRef shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    WaveStepRef clock{};
    /// Index into wave_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wave_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaveStepCase wave_step_cases[] = {
    {"waiting",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     32u,
     30,
     27,
     16777216u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     0u,
     0u,
     0u,
     {wave_step_game, 0},
     0,
     0,
     0,
     0},
    {"gone",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     32u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     0u,
     0u,
     0u,
     {wave_step_game, 0},
     0,
     0,
     0,
     1},
    {"disabled",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     32u,
     30,
     27,
     16781312u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     0u,
     0u,
     0u,
     {wave_step_game, 0},
     0,
     0,
     1,
     1},
    {"begin",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     33u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     51u,
     0u,
     0u,
     0u,
     {wave_step_game, 0},
     0,
     13,
     2,
     1},
    {"pulse",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     63u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     33u,
     63u,
     90u,
     {wave_step_game, 0},
     13,
     0,
     3,
     2},
    {"after",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     64u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     33u,
     63u,
     90u,
     {wave_step_game, 0},
     13,
     0,
     5,
     1},
    {"before end",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     89u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     33u,
     63u,
     90u,
     {wave_step_game, 0},
     13,
     0,
     6,
     1},
    {"end",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     90u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     33u,
     63u,
     90u,
     {wave_step_game, 0},
     13,
     0,
     7,
     1},
    {"late",
     {wave_step_behavior, 0},
     {wave_step_shot, 0},
     91u,
     30,
     27,
     0u,
     33u,
     {wave_step_unit, 0},
     19,
     -21,
     35,
     -524291,
     445,
     129,
     0u,
     33u,
     63u,
     90u,
     {wave_step_game, 0},
     13,
     0,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WaveStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WaveStepChange wave_step_changes[] = {
    {wave_step_shot, 4, 0xfd},
    {wave_step_shot, 5, 0xff},
    {wave_step_shot, 6, 0xf7},
    {wave_step_shot, 7, 0xff},
    {wave_step_shot, 8, 0xbd},
    {wave_step_shot, 9, 0x01},
    {wave_step_shot, 10, 0x00},
    {wave_step_shot, 11, 0x00},
    {wave_step_shot, 12, 0x81},
    {wave_step_shot, 68, 0x00},
    {wave_step_shot, 104, 0x21},
    {wave_step_shot, 108, 0x3f},
    {wave_step_shot, 112, 0x5a},
};

enum WaveStepCalled : uint8_t {
    wave_step_calls_release,
    wave_step_calls_begin,
    wave_step_calls_rings,
    wave_step_calls_impact
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaveStepCall {
    WaveStepCalled called{};
    uint8_t argument_count{};
    WaveStepRef arguments[5]{};
    WaveStepRef result{};
};

inline constexpr WaveStepCall wave_step_calls[] = {
    {wave_step_calls_release, 1, {{wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_release, 1, {{wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_begin, 2, {{wave_step_behavior, 0}, {wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_rings, 2, {{wave_step_behavior, 0}, {wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_impact, 5, {{wave_step_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {wave_step_calls_rings, 2, {{wave_step_behavior, 0}, {wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_rings, 2, {{wave_step_behavior, 0}, {wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_release, 1, {{wave_step_shot, 0}}, {-1, 0}},
    {wave_step_calls_release, 1, {{wave_step_shot, 0}}, {-1, 0}},
};
// End of reference cases qzrmhpvspx.

// Reference cases, generated: set snrsnrxvxh, 4 cases. Do not edit by hand.
enum QuakeDrawBuffer : int8_t { quake_draw_game, quake_draw_behavior, quake_draw_shot };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QuakeDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QuakeDrawCase {
    const char* name{};
    QuakeDrawRef arg_behavior{};
    QuakeDrawRef arg_shot{};
    uint32_t game_tick{};
    int32_t game_left{};
    int32_t game_top{};
    uint32_t shot_ready{};
    uint32_t shot_sequence{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    QuakeDrawRef clock{};
    /// Index into quake_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QuakeDrawCase quake_draw_cases[] = {
    {"30",
     {quake_draw_behavior, 0},
     {quake_draw_shot, 0},
     30u,
     55,
     71,
     31u,
     71u,
     6218801,
     2023224,
     6990966,
     {quake_draw_game, 0},
     0,
     0},
    {"31",
     {quake_draw_behavior, 0},
     {quake_draw_shot, 0},
     31u,
     55,
     71,
     31u,
     71u,
     6218801,
     2023224,
     6990966,
     {quake_draw_game, 0},
     0,
     3},
    {"32",
     {quake_draw_behavior, 0},
     {quake_draw_shot, 0},
     32u,
     55,
     71,
     31u,
     71u,
     6218801,
     2023224,
     6990966,
     {quake_draw_game, 0},
     3,
     3},
    {"33",
     {quake_draw_behavior, 0},
     {quake_draw_shot, 0},
     33u,
     55,
     71,
     31u,
     0u,
     6218801,
     2023224,
     6990966,
     {quake_draw_game, 0},
     6,
     1},
};

enum QuakeDrawCalled : uint8_t {
    quake_draw_calls_draw,
    quake_draw_calls_clip,
    quake_draw_calls_frame,
    quake_draw_calls_sprite
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QuakeDrawCall {
    QuakeDrawCalled called{};
    uint8_t argument_count{};
    QuakeDrawRef arguments[6]{};
    QuakeDrawRef result{};
};

inline constexpr QuakeDrawCall quake_draw_calls[] = {
    {quake_draw_calls_clip, 3, {{quake_draw_game, 106052}, {-1, 39}, {-1, 20}}, {-1, 1}},
    {quake_draw_calls_frame, 1, {{quake_draw_shot, 60}}, {-1, 58}},
    {quake_draw_calls_sprite,
     6,
     {{-1, 58}, {-1, 39}, {-1, 20}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {quake_draw_calls_clip, 3, {{quake_draw_game, 106052}, {-1, 39}, {-1, 20}}, {-1, 1}},
    {quake_draw_calls_frame, 1, {{quake_draw_shot, 60}}, {-1, 58}},
    {quake_draw_calls_sprite,
     6,
     {{-1, 58}, {-1, 39}, {-1, 20}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {quake_draw_calls_draw, 2, {{quake_draw_behavior, 0}, {quake_draw_shot, 0}}, {-1, 0}},
};
// End of reference cases snrsnrxvxh.

// Reference cases, generated: set xjzpxhsvsj, 7 cases. Do not edit by hand.
enum QuakePulseBuffer : int8_t {
    quake_pulse_game,
    quake_pulse_behavior,
    quake_pulse_shot,
    quake_pulse_spell
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QuakePulseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QuakePulseCase {
    const char* name{};
    QuakePulseRef arg_behavior{};
    QuakePulseRef arg_shot{};
    uint32_t game_tick{};
    QuakePulseRef shot_weapon{};
    uint32_t shot_first{};
    int32_t spell_period{};
    QuakePulseRef clock{};
    /// Index into quake_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QuakePulseCase quake_pulse_cases[] = {
    {"9",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     9u,
     {quake_pulse_spell, 0},
     9u,
     7,
     {quake_pulse_game, 0},
     0,
     1},
    {"15",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     15u,
     {quake_pulse_spell, 0},
     9u,
     7,
     {quake_pulse_game, 0},
     1,
     0},
    {"16",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     16u,
     {quake_pulse_spell, 0},
     9u,
     7,
     {quake_pulse_game, 0},
     1,
     1},
    {"17",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     17u,
     {quake_pulse_spell, 0},
     9u,
     7,
     {quake_pulse_game, 0},
     2,
     0},
    {"23",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     23u,
     {quake_pulse_spell, 0},
     9u,
     7,
     {quake_pulse_game, 0},
     2,
     1},
    {"2",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     2u,
     {quake_pulse_spell, 0},
     4294967291u,
     7,
     {quake_pulse_game, 0},
     3,
     1},
    {"3",
     {quake_pulse_behavior, 0},
     {quake_pulse_shot, 0},
     3u,
     {quake_pulse_spell, 0},
     4294967291u,
     7,
     {quake_pulse_game, 0},
     4,
     0},
};

enum QuakePulseCalled : uint8_t { quake_pulse_calls_impact };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QuakePulseCall {
    QuakePulseCalled called{};
    uint8_t argument_count{};
    QuakePulseRef arguments[5]{};
    QuakePulseRef result{};
};

inline constexpr QuakePulseCall quake_pulse_calls[] = {
    {quake_pulse_calls_impact,
     5,
     {{quake_pulse_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {quake_pulse_calls_impact,
     5,
     {{quake_pulse_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {quake_pulse_calls_impact,
     5,
     {{quake_pulse_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {quake_pulse_calls_impact,
     5,
     {{quake_pulse_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases xjzpxhsvsj.

// Reference cases, generated: set nztygyxsym, 13 cases. Do not edit by hand.
enum QuakeStepBuffer : int8_t {
    quake_step_game,
    quake_step_behavior,
    quake_step_unit,
    quake_step_shot,
    quake_step_spell
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QuakeStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QuakeStepCase {
    const char* name{};
    QuakeStepRef arg_behavior{};
    QuakeStepRef arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t behavior_art{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    QuakeStepRef shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    QuakeStepRef shot_weapon{};
    int32_t shot_dx{};
    int32_t shot_dy{};
    int32_t shot_dz{};
    uint32_t shot_frame{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    int32_t spell_period{};
    QuakeStepRef clock{};
    /// Index into quake_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into quake_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QuakeStepCase quake_step_cases[] = {
    {"launch",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     33u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     0u,
     0u,
     0u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     0,
     12,
     0,
     1},
    {"near",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     33u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     2490478,
     4390568,
     1376445,
     0u,
     0u,
     0u,
     0u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     12,
     9,
     1,
     2},
    {"slope",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     33u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     -180073,
     2601999,
     21908845,
     0u,
     0u,
     0u,
     0u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     21,
     13,
     3,
     1},
    {"zero",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     33u,
     90,
     90,
     0u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     0u,
     0u,
     0u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     34,
     11,
     4,
     1},
    {"flight",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     34u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     71u,
     0u,
     0u,
     39u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     45,
     8,
     5,
     1},
    {"arrival",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     39u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     71u,
     0u,
     0u,
     39u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     53,
     12,
     6,
     2},
    {"last_frame",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     39u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     71u,
     0u,
     0u,
     39u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     65,
     13,
     8,
     2},
    {"late",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     40u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     71u,
     0u,
     0u,
     39u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     78,
     12,
     10,
     2},
    {"wrap",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     34u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     -2147483647,
     2147483647,
     2147483640,
     786445,
     4653153,
     2818032,
     71u,
     0u,
     0u,
     39u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     90,
     12,
     12,
     1},
    {"early",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     68u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     39u,
     129u,
     219u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     102,
     0,
     13,
     1},
    {"shock",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     69u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     39u,
     129u,
     219u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     102,
     0,
     14,
     2},
    {"again",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     99u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     39u,
     129u,
     219u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     102,
     0,
     16,
     2},
    {"finish",
     {quake_step_behavior, 0},
     {quake_step_shot, 0},
     219u,
     90,
     90,
     71u,
     16777216u,
     33u,
     {quake_step_unit, 0},
     2490469,
     4390868,
     1376433,
     786445,
     4653153,
     2818032,
     0u,
     39u,
     129u,
     219u,
     {quake_step_spell, 0},
     -122899,
     71013,
     46301,
     0u,
     181333u,
     2,
     30,
     {quake_step_game, 0},
     102,
     0,
     18,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QuakeStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QuakeStepChange quake_step_changes[] = {
    {quake_step_shot, 28, 0xc0},  {quake_step_shot, 29, 0xcc},  {quake_step_shot, 30, 0xfa},
    {quake_step_shot, 32, 0xe8},  {quake_step_shot, 33, 0xcc},  {quake_step_shot, 34, 0x00},
    {quake_step_shot, 36, 0x3b},  {quake_step_shot, 37, 0x66},  {quake_step_shot, 38, 0x04},
    {quake_step_shot, 62, 0x02},  {quake_step_shot, 68, 0x47},  {quake_step_shot, 112, 0x26},
    {quake_step_shot, 4, 0x6e},   {quake_step_shot, 8, 0xa8},   {quake_step_shot, 9, 0xfe},
    {quake_step_shot, 12, 0xbd},  {quake_step_shot, 62, 0x02},  {quake_step_shot, 68, 0x47},
    {quake_step_shot, 104, 0x21}, {quake_step_shot, 108, 0x7b}, {quake_step_shot, 112, 0xd5},
    {quake_step_shot, 28, 0x1b},  {quake_step_shot, 29, 0x49},  {quake_step_shot, 30, 0xff},
    {quake_step_shot, 32, 0x7c},  {quake_step_shot, 33, 0x85},  {quake_step_shot, 34, 0xff},
    {quake_step_shot, 35, 0xff},  {quake_step_shot, 36, 0x2d},  {quake_step_shot, 37, 0x7e},
    {quake_step_shot, 38, 0x05},  {quake_step_shot, 62, 0x02},  {quake_step_shot, 68, 0x47},
    {quake_step_shot, 112, 0x5a}, {quake_step_shot, 4, 0x0d},   {quake_step_shot, 6, 0x0c},
    {quake_step_shot, 8, 0x61},   {quake_step_shot, 9, 0x00},   {quake_step_shot, 10, 0x47},
    {quake_step_shot, 12, 0xf0},  {quake_step_shot, 13, 0xff},  {quake_step_shot, 14, 0x2a},
    {quake_step_shot, 104, 0x21}, {quake_step_shot, 108, 0x7b}, {quake_step_shot, 112, 0xd5},
    {quake_step_shot, 4, 0x52},   {quake_step_shot, 5, 0x20},   {quake_step_shot, 6, 0x24},
    {quake_step_shot, 8, 0x39},   {quake_step_shot, 9, 0x15},   {quake_step_shot, 10, 0x44},
    {quake_step_shot, 12, 0x8e},  {quake_step_shot, 13, 0xb5},  {quake_step_shot, 4, 0x0d},
    {quake_step_shot, 6, 0x0c},   {quake_step_shot, 8, 0x61},   {quake_step_shot, 9, 0x00},
    {quake_step_shot, 10, 0x47},  {quake_step_shot, 12, 0xf0},  {quake_step_shot, 13, 0xff},
    {quake_step_shot, 14, 0x2a},  {quake_step_shot, 68, 0x00},  {quake_step_shot, 104, 0x27},
    {quake_step_shot, 108, 0x81}, {quake_step_shot, 112, 0xdb}, {quake_step_shot, 4, 0x0d},
    {quake_step_shot, 6, 0x0c},   {quake_step_shot, 8, 0x61},   {quake_step_shot, 9, 0x00},
    {quake_step_shot, 10, 0x47},  {quake_step_shot, 12, 0xf0},  {quake_step_shot, 13, 0xff},
    {quake_step_shot, 14, 0x2a},  {quake_step_shot, 60, 0x01},  {quake_step_shot, 68, 0x00},
    {quake_step_shot, 104, 0x27}, {quake_step_shot, 108, 0x81}, {quake_step_shot, 112, 0xdb},
    {quake_step_shot, 4, 0x0d},   {quake_step_shot, 6, 0x0c},   {quake_step_shot, 8, 0x61},
    {quake_step_shot, 9, 0x00},   {quake_step_shot, 10, 0x47},  {quake_step_shot, 12, 0xf0},
    {quake_step_shot, 13, 0xff},  {quake_step_shot, 14, 0x2a},  {quake_step_shot, 68, 0x00},
    {quake_step_shot, 104, 0x28}, {quake_step_shot, 108, 0x82}, {quake_step_shot, 112, 0xdc},
    {quake_step_shot, 4, 0xee},   {quake_step_shot, 5, 0x1f},   {quake_step_shot, 6, 0xfe},
    {quake_step_shot, 7, 0x7f},   {quake_step_shot, 8, 0x64},   {quake_step_shot, 9, 0x15},
    {quake_step_shot, 10, 0x01},  {quake_step_shot, 11, 0x80},  {quake_step_shot, 12, 0xd5},
    {quake_step_shot, 13, 0xb4},  {quake_step_shot, 14, 0x00},  {quake_step_shot, 15, 0x80},
};

enum QuakeStepCalled : uint8_t {
    quake_step_calls_release,
    quake_step_calls_begin,
    quake_step_calls_rings,
    quake_step_calls_impact,
    quake_step_calls_start,
    quake_step_calls_advance
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QuakeStepCall {
    QuakeStepCalled called{};
    uint8_t argument_count{};
    QuakeStepRef arguments[5]{};
    QuakeStepRef result{};
};

inline constexpr QuakeStepCall quake_step_calls[] = {
    {quake_step_calls_start, 3, {{quake_step_shot, 60}, {-1, 71}, {-1, 0}}, {-1, 0}},
    {quake_step_calls_start, 3, {{quake_step_shot, 60}, {-1, 71}, {-1, 0}}, {-1, 0}},
    {quake_step_calls_begin, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_start, 3, {{quake_step_shot, 60}, {-1, 71}, {-1, 0}}, {-1, 0}},
    {quake_step_calls_begin, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_advance, 1, {{quake_step_shot, 60}}, {-1, 0}},
    {quake_step_calls_advance, 1, {{quake_step_shot, 60}}, {-1, 0}},
    {quake_step_calls_begin, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_advance, 1, {{quake_step_shot, 60}}, {-1, 0}},
    {quake_step_calls_begin, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_advance, 1, {{quake_step_shot, 60}}, {-1, 0}},
    {quake_step_calls_begin, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_advance, 1, {{quake_step_shot, 60}}, {-1, 0}},
    {quake_step_calls_rings, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_rings, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_impact,
     5,
     {{quake_step_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {quake_step_calls_rings, 2, {{quake_step_behavior, 0}, {quake_step_shot, 0}}, {-1, 0}},
    {quake_step_calls_impact,
     5,
     {{quake_step_shot, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {quake_step_calls_release, 1, {{quake_step_shot, 0}}, {-1, 0}},
};
// End of reference cases nztygyxsym.

/// Builds the complete expected record from the bytes that changed.
template <class Record>
Record after(Record initial, const auto& row, const auto& changes, int buffer, size_t start = 0) {
    auto bytes = std::as_writable_bytes(std::span{&initial, 1});
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer != buffer)
            continue;
        const auto index = change.offset - start;
        OA_CHECK(index < bytes.size());
        if (index < bytes.size())
            bytes[index] = std::byte{change.value};
    }
    return initial;
}

void compare(const char* name, const auto& expected, const auto& actual) {
    const auto a = std::as_bytes(std::span{&expected, 1});
    const auto b = std::as_bytes(std::span{&actual, 1});
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            std::fprintf(
                stderr, "%s byte %zu expected %u got %u\n", name, i, unsigned(a[i]), unsigned(b[i])
            );
            OA_CHECK(a[i] == b[i]);
        }
    }
}

void put(auto& block, auto value) {
    static_assert(sizeof(block) == sizeof(value));
    std::memcpy(block, &value, sizeof(value));
}

enum class Event {
    bolt,
    launch,
    burst,
    reap,
    draw,
    release,
    sound,
    impact,
    visit,
    start,
    advance,
    nimbus,
    shake
};

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit owner{};
    KingdomsUnitDef defs[3]{};
    KingdomsWeapon weapons[2]{};
    KingdomsShot shot{};
    ShotEnv env{};
    uint32_t seed{};
    std::vector<Event> events{};
    map::CellPoint point{};
    int32_t radius{};
    int32_t count{};
    oa_ref32 art{};
    int32_t explosion{};
    int32_t delay{};
    PulseTimes at_release{};
    uint8_t remain{1};
    bool clear{};
    map::ImpactScore score{};
    const DispatchPulseCall* expected_sound{};
    int32_t level{};
    int level_calls{};
    KingdomsUnit victim{};
    KingdomsUnit targets[5]{};
    const KingdomsUnit* storage[5]{};

    static Fixture& get(void* context) { return *static_cast<Fixture*>(context); }

    Fixture() {
        env.game = game.get();
        env.units = {&owner, &owner};
        env.weapons = {weapons, 2};
        env.definitions = {defs, 2};
        env.random_state = &seed;
        shot.owner = 1;
        shot.weapon = 1;
        weapons[1].sound_hit_class = 0xffffffff;
        env.calls.context = this;
        env.calls.release_shot = [](void* context, KingdomsShot& hit) {
            auto& f = get(context);
            OA_CHECK(&hit == &f.shot);
            f.events.push_back(Event::release);
            std::memcpy(&f.at_release, hit.block_after_tick, sizeof(f.at_release));
            hit.object_b = 0;
            hit.flags |= 2;
        };
        env.effects.play_sound =
            [](void* context, uint16_t sound, int32_t channel, const map::CellPoint& point) {
                auto& f = get(static_cast<ShotEnv*>(context)->calls.context);
                OA_CHECK(
                    point.x == f.shot.live_x && point.y == f.shot.live_y && point.z == f.shot.live_z
                );
                if (f.expected_sound) {
                    f.events.push_back(Event::sound);
                    const auto& args = f.expected_sound->arguments;
                    OA_CHECK(sound == args[0].offset && channel == args[1].offset);
                    OA_CHECK(
                        args[2].buffer == dispatch_pulse_shot &&
                        args[2].offset == offsetof(KingdomsShot, live_x)
                    );
                }
            };
        env.calls.veteran_level = [](void* context, const KingdomsUnit& unit) {
            auto& f = get(context);
            OA_CHECK(&unit == &f.victim);
            ++f.level_calls;
            return f.level;
        };
        env.effects.scatter_wide =
            [](const map::ImpactHooks& hooks, KingdomsShot& hit, map::ImpactScore score) {
                auto& f = get(static_cast<ShotEnv*>(hooks.context)->calls.context);
                OA_CHECK(&hit == &f.shot);
                f.events.push_back(Event::impact);
                f.score = score;
                OA_CHECK(hooks.scatter != nullptr && hooks.mark != nullptr);
                if (!hooks.mark)
                    return;
                const auto flags = hit.flags;
                const auto mark =
                    std::ranges::find(pulse_mark_cases, flags, &PulseMarkCase::shot_flags);
                OA_CHECK(mark != std::end(pulse_mark_cases));
                if (mark == std::end(pulse_mark_cases))
                    return;
                OA_CHECK(f.owner.dirty_bits == mark->unit_bits);
                const auto expected = after(f.owner, *mark, pulse_mark_changes, pulse_mark_unit);
                hooks.mark(hooks.context, 0, hit, mark->second, mark->third);
                compare(mark->name, expected, f.owner);
            };
        env.calls.start_art = [](void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
            auto& f = get(context);
            OA_CHECK(state == f.shot.weapon_art_state);
            OA_CHECK(frame == 0);
            f.art = art;
            f.events.push_back(Event::start);
            put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 2, 0, {}, art});
        };
        env.calls.step_art = [](void* context, uint8_t* state) {
            auto& f = get(context);
            OA_CHECK(state == f.shot.weapon_art_state);
            f.events.push_back(Event::advance);
            if (f.clear)
                put(f.shot.weapon_art_state, KingdomsFeatureCursor{1, 0, 0, {}, 0});
        };
    }

    HailHooks hail_hooks() {
        HailHooks hooks{};
        hooks.context = this;
        hooks.launch = [](void* context,
                          const KingdomsHailBehavior&,
                          KingdomsShot& shot,
                          const KingdomsUnit& unit,
                          const KingdomsWeaponSlot&) {
            auto& f = get(context);
            OA_CHECK(&shot == &f.shot && &unit == &f.owner);
            f.events.push_back(Event::launch);
            shot.live_x = unit.pos_x;
            shot.live_y = unit.pos_y;
            shot.live_z = unit.pos_z;
            shot.ready_tick = f.game->sim_tick + 1;
            shot.smoke_due = static_cast<int32_t>(f.game->sim_tick);
        };
        hooks.burst = [](void* context,
                         oa_ref32 child,
                         int32_t count,
                         const map::CellPoint& point,
                         oa_ref32 art,
                         int32_t explosion,
                         int32_t delay) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::burst);
            f.point = point;
            f.count = count;
            f.art = art;
            f.explosion = explosion;
            f.delay = delay;
        };
        hooks.reap = [](void* context, oa_ref32 child) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::reap);
            return f.remain;
        };
        hooks.draw = [](void* context, oa_ref32 child) {
            auto& f = get(context);
            OA_CHECK(child == f.shot.object_b);
            f.events.push_back(Event::draw);
        };
        return hooks;
    }

    BeamHooks beam_hooks() {
        BeamHooks hooks{};
        hooks.context = this;
        hooks.storage = storage;
        hooks.visit = [](void* context,
                         const map::CellPoint& point,
                         int32_t radius,
                         void (*accept)(void*, const KingdomsUnit&),
                         void* data) {
            auto& f = get(context);
            f.events.push_back(Event::visit);
            OA_CHECK(
                point.x == f.owner.pos_x && point.y == f.owner.pos_y && point.z == f.owner.pos_z
            );
            f.radius = radius;
            accept(data, f.owner);
            for (int i = 0; i < f.count; ++i) {
                auto& target = f.targets[i];
                target.type_index = 3;
                target.seat_byte = 1;
                accept(data, target);
            }
        };
        return hooks;
    }
};

/// One match-owned emitter. Keep its slot distinct from the weapon and art references.
struct RingProbe {
    static constexpr oa_ref32 slot = 13;
    std::vector<Event> events{};
    uint32_t limit{};
    map::CellPoint point{};
    int32_t count{};
    int32_t duration{};
    int32_t speed{};

    RingHooks hooks() {
        RingHooks result{};
        result.context = this;
        result.create = [](void* context, uint32_t capacity) {
            auto& probe = *static_cast<RingProbe*>(context);
            probe.events.push_back(Event::launch);
            probe.limit = capacity;
            return slot;
        };
        result.emit = [](void* context,
                         oa_ref32 emitter,
                         int32_t sprites,
                         const map::CellPoint& centre,
                         int32_t life,
                         int32_t velocity) {
            auto& probe = *static_cast<RingProbe*>(context);
            OA_CHECK(emitter == slot);
            probe.events.push_back(Event::burst);
            probe.point = centre;
            probe.count = sprites;
            probe.duration = life;
            probe.speed = velocity;
        };
        result.step = [](void* context, oa_ref32 emitter) {
            OA_CHECK(emitter == slot);
            static_cast<RingProbe*>(context)->events.push_back(Event::reap);
        };
        result.draw = [](void* context, oa_ref32 emitter) {
            OA_CHECK(emitter == slot);
            static_cast<RingProbe*>(context)->events.push_back(Event::draw);
        };
        return result;
    }
};

/// Map a case's art range into the match's nonzero byte references.
KingdomsRemoteBehavior ring_art(const auto& c) {
    KingdomsRemoteBehavior remote{};
    if (c.remote_radius_begin.buffer >= 0) {
        remote.radius_begin = 1 + static_cast<oa_ref32>(c.remote_radius_begin.offset);
        remote.radius_end = 1 + static_cast<oa_ref32>(c.remote_radius_end.offset);
    }
    return remote;
}

KingdomsRemoteBehavior prepare_ring(Fixture& f, const auto& c) {
    auto remote = ring_art(c);
    remote.sprite_count = c.remote_sprites;
    remote.ring_count = c.remote_rings;
    remote.ring_duration = c.remote_duration;
    remote.ring_delay = c.remote_delay;
    f.game->sim_tick = c.game_tick;
    f.weapons[1].area_of_effect = c.weapon_area;
    f.shot.pos_a = c.shot_x;
    f.shot.pos_b = c.shot_y;
    f.shot.pos_c = c.shot_z;
    f.shot.object_c = c.shot_emitter.buffer >= 0 ? RingProbe::slot : 0;
    put(f.shot.block_after_wander_seed, RingSchedule{{}, c.shot_remaining, c.shot_deadline});
    return remote;
}

void check_burst(const RingProbe& probe, const auto& c, const auto& call) {
    OA_CHECK(probe.point.x == c.shot_x && probe.point.y == c.shot_y && probe.point.z == c.shot_z);
    OA_CHECK(static_cast<uint32_t>(probe.count) == call.arguments[1].offset);
    OA_CHECK(static_cast<uint32_t>(probe.duration) == call.arguments[3].offset);
    OA_CHECK(static_cast<uint32_t>(probe.speed) == call.arguments[4].offset);
}

void test_remote_rings() {
    for (const auto& c : start_rings_cases) {
        Fixture f;
        RingProbe probe;
        const auto remote = prepare_ring(f, c);
        auto expected = after(f.shot, c, start_rings_changes, start_rings_shot);
        sim_start_remote_rings(remote, f.shot, f.env, probe.hooks());
        if (c.call_count) {
            // The match claims the emitter and its list together.
            HailEmitter emitter{};
            emitter.count = c.emitter_size;
            emitter.limit = c.emitter_limit;
            const auto claimed = after(emitter, c, start_rings_changes, start_rings_emitter);
            OA_CHECK(expected.object_c != 0 && claimed.head != 0 && claimed.count == 0);
            OA_CHECK(probe.limit == claimed.limit);
            expected.object_c = RingProbe::slot;
            OA_CHECK((probe.events == std::vector{Event::launch, Event::burst}));
            check_burst(probe, c, start_rings_calls[c.first_call + c.call_count - 1]);
        } else {
            OA_CHECK(probe.events.empty());
        }
        compare(c.name, expected, f.shot);
    }
    for (const auto& c : step_rings_cases) {
        Fixture f;
        RingProbe probe;
        const auto remote = prepare_ring(f, c);
        const auto expected = after(f.shot, c, step_rings_changes, step_rings_shot);
        sim_step_remote_rings(remote, f.shot, f.env, probe.hooks());
        std::vector<Event> order;
        for (const auto& call : std::span{step_rings_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == step_rings_calls_emit) {
                order.push_back(Event::burst);
                check_burst(probe, c, call);
            } else {
                order.push_back(Event::reap);
            }
        }
        OA_CHECK(probe.events == order);
        compare(c.name, expected, f.shot);
    }
    for (const auto& c : draw_rings_cases) {
        RingProbe probe;
        KingdomsShot shot{};
        shot.object_c = RingProbe::slot;
        render_draw_remote_rings(ring_art(c), shot, probe.hooks());
        std::vector<Event> order;
        for (const auto& call : std::span{draw_rings_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == draw_rings_calls_draw)
                order.push_back(Event::draw);
        }
        OA_CHECK(probe.events == order);
    }
}

void test_attach() {
    for (const auto& c : attach_cases) {
        Fixture f;
        auto& s = f.shot;
        f.game->sim_tick = c.game_tick;
        s.pos_a = static_cast<int32_t>(c.shot_x);
        s.pos_b = static_cast<int32_t>(c.shot_y);
        s.pos_c = static_cast<int32_t>(c.shot_z);
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        KingdomsHailBehavior hail{};
        hail.duration = static_cast<int32_t>(c.hail_duration);
        const auto& init = attach_calls[c.first_call];
        const auto& claim = attach_calls[c.first_call + 1];
        OA_CHECK(c.call_count == 2 && init.called == attach_calls_initialise);
        OA_CHECK(
            claim.called == attach_calls_claim && claim.arguments[0].offset == sizeof(HailEmitter)
        );
        const bool available = claim.result.buffer == attach_emitter;
        auto expected = after(s, c, attach_changes, attach_shot);
        HailEmitter emitter{};
        emitter.count = c.emitter_count;
        HailNode head{};
        auto expected_emitter = after(emitter, c, attach_changes, attach_emitter);
        head.next = expected_emitter.head + static_cast<uint32_t>(c.nodes_head.offset);
        const auto expected_head = after(head, c, attach_changes, attach_nodes);
        HailSlot slot{available ? &emitter : nullptr, &head, 9, 13, 17};
        sim_attach_hail_emitter(hail, s, f.owner, {}, slot, *f.game, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::launch});
        if (available) {
            OA_CHECK(expected.object_b != 0 && expected_emitter.head != 0);
            OA_CHECK(
                expected_head.next == expected_emitter.head &&
                expected_head.previous == expected_emitter.head
            );
            expected.object_b = 9;
            expected_emitter.operations = 17;
            expected_emitter.head = 13;
            OA_CHECK(head.next == 13 && head.previous == 13);
        }
        compare(c.name, expected_emitter, emitter);
        compare(c.name, expected, s);
    }
}

void test_dispatch() {
    for (const auto& c : dispatch_pulse_cases) {
        Fixture f;
        KingdomsHailBehavior hail{};
        hail.particles_per_second = c.hail_rate;
        f.game->sim_tick = c.game_tick;
        f.weapons[1].sound_hit_class = c.weapon_sound_class;
        auto& shot = f.shot;
        shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        shot.live_x = c.shot_x;
        shot.live_y = c.shot_y;
        shot.live_z = c.shot_z;
        put(shot.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        const auto expected = after(shot, c, dispatch_pulse_changes, dispatch_pulse_shot);
        bool scored = false;
        std::vector<Event> order;
        for (const auto& call :
             std::span{dispatch_pulse_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case dispatch_pulse_calls_reap:
                OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
                f.remain = static_cast<uint8_t>(call.result.offset);
                order.push_back(Event::reap);
                break;
            case dispatch_pulse_calls_plot:
                OA_CHECK(call.result.offset == 0 && f.env.plots.empty());
                break;
            case dispatch_pulse_calls_sound:
                f.expected_sound = &call;
                order.push_back(Event::sound);
                break;
            case dispatch_pulse_calls_wide:
                OA_CHECK(call.arguments[0].buffer == dispatch_pulse_shot);
                scored = call.arguments[1].offset != 0;
                order.push_back(Event::impact);
                break;
            }
        }
        sim_forward_hail_slot_34(hail, shot, f.env, f.hail_hooks());
        compare(c.name, expected, shot);
        OA_CHECK(f.events == order);
        OA_CHECK((f.score != nullptr) == scored);
    }
    for (const auto& c : dispatch_draw_cases) {
        Fixture f;
        const auto& call = dispatch_draw_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && call.called == dispatch_draw_calls_draw);
        f.shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
        sim_forward_hail_slot_38(f.shot, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::draw});
    }
    for (const auto& c : child_draw_cases) {
        Fixture f;
        const auto& call = child_draw_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && call.called == child_draw_calls_draw);
        f.shot.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        OA_CHECK(call.arguments[0].buffer == c.shot_child.buffer);
        sim_step_hail_child(f.shot, f.hail_hooks());
        OA_CHECK(f.events == std::vector{Event::draw});
    }
}

void test_hail() {
    constexpr map::CellPoint points[] = {
        {2144911368, 52, 2143925152},
        {2146559848, 52, 2143594296},
        {2147414952, 52, 2141913776},
        {2145389040, 52, 2147380744},
        {2145389040, 52, 2147380744}
    };
    // At release the burst clock has already changed but the impact clock has not.
    constexpr PulseTimes released[] = {{1, 0}, {3, 7}, {3, 30}};
    size_t releases = 0;
    size_t index = 0;
    for (const auto& c : area_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.seed = c.stream_seed;
        KingdomsHailBehavior hail{};
        hail.particles_per_second = c.hail_rate;
        auto& s = f.shot;
        s.pos_a = static_cast<int32_t>(c.shot_x);
        s.pos_b = static_cast<int32_t>(c.shot_y);
        s.pos_c = static_cast<int32_t>(c.shot_z);
        s.object_b = static_cast<oa_ref32>(c.shot_child.buffer);
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_second});
        auto& w = f.weapons[1];
        w.area_of_effect = c.weapon_area;
        w.weapon_art = c.weapon_art;
        w.explosion_class = static_cast<int32_t>(c.weapon_explosion);
        w.smoke_delay = static_cast<int32_t>(c.weapon_delay);
        w.flags = c.weapon_flags;
        auto expected = after(s, c, area_changes, area_shot);
        std::vector<Event> order;
        const AreaCall* burst = nullptr;
        for (const auto& call : std::span{area_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case area_calls_stream:
                break;
            case area_calls_burst:
                order.push_back(Event::burst);
                burst = &call;
                break;
            case area_calls_reap:
                order.push_back(Event::reap);
                f.remain = static_cast<uint8_t>(call.result.offset);
                break;
            case area_calls_release:
                order.push_back(Event::release);
                expected.object_b = 0;
                break;
            case area_calls_impact:
                order.push_back(Event::impact);
                break;
            }
        }
        sim_pulse_area_shot(hail, s, f.env, f.hail_hooks());
        compare(c.name, expected, s);
        OA_CHECK(f.events == order && !f.score);
        OA_CHECK(f.seed == after(c.stream_seed, c, area_changes, area_stream, 20));
        if (!f.remain)
            compare(c.name, released[releases++], f.at_release);
        if (burst) {
            const auto& a = burst->arguments;
            OA_CHECK(f.count == a[1].offset && f.art == a[3].offset);
            OA_CHECK(f.explosion == a[4].offset && static_cast<uint32_t>(f.delay) == a[5].offset);
            compare(c.name, points[index++], f.point);
        }
    }
    OA_CHECK(index == std::size(points));
    OA_CHECK(releases == std::size(released));
}

void check_score(Fixture& f, const auto& c) {
    auto& victim = f.victim;
    victim = {};
    victim.motion = c.unit_motion;
    victim.def = 1;
    victim.seat_byte = c.unit_seat;
    f.defs[1].capability_flags = c.definition_capabilities;
    OA_CHECK(f.shot.owner_byte == c.shot_seat);
    f.seed = c.runtime_seed;
    auto expected_seed = c.runtime_seed;
    if constexpr (requires { c.first_call; }) {
        const auto& level = score_freeze_calls[c.first_call];
        const auto& state = score_freeze_calls[c.first_call + 1];
        OA_CHECK(c.call_count == 2 && level.called == score_freeze_calls_level);
        OA_CHECK(level.arguments[0].buffer == c.input_unit.buffer);
        OA_CHECK(
            state.called == score_freeze_calls_state && state.result.buffer == score_freeze_runtime
        );
        f.level = static_cast<int32_t>(level.result.offset);
        expected_seed = after(c.runtime_seed, c, score_freeze_changes, score_freeze_runtime, 20);
    }
    f.level_calls = 0;
    const auto result = f.score(&f.env, f.shot, victim, std::bit_cast<float>(c.scale));
    OA_CHECK(result == c.result);
    OA_CHECK(f.seed == expected_seed);
    if constexpr (requires { c.first_call; })
        OA_CHECK(f.level_calls == 1);
    else
        OA_CHECK(f.level_calls == 0);
}

// clang-format off
// Reference cases, generated: set znrmzrjhwm, 2 cases. Do not edit by hand.
enum BoltExpiryBuffer : int8_t { bolt_expiry_game, bolt_expiry_behavior, bolt_expiry_unit, bolt_expiry_shot, bolt_expiry_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoltExpiryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BoltExpiryCase {
    const char* name{};
    BoltExpiryRef arg_behavior{};
    BoltExpiryRef arg_shot{};
    uint32_t game_tick{};
    int32_t behavior_buildup{};
    int32_t behavior_decay{};
    uint32_t behavior_art{};
    uint32_t unit_flags{};
    uint32_t shot_ready{};
    BoltExpiryRef shot_owner{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_a{};
    int32_t shot_b{};
    int32_t shot_c{};
    uint32_t shot_sequence{};
    uint32_t shot_first{};
    uint32_t shot_strike{};
    uint32_t shot_end{};
    BoltExpiryRef shot_weapon{};
    int32_t shot_dx{};
    int32_t shot_dy{};
    int32_t shot_dz{};
    uint32_t shot_frame{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    int32_t spell_period{};
    BoltExpiryRef clock{};
    /// Index into bolt_expiry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BoltExpiryCase bolt_expiry_cases[] = {
    {"mind", {bolt_expiry_behavior, 0}, {bolt_expiry_shot, 0}, 4294967295u, 90, 90, 71u, 16777216u, 33u, {bolt_expiry_unit, 0}, 2490469, 4390868, 1376433, 786445, 4653153, 2818032, 0u, 39u, 129u, 0u, {bolt_expiry_spell, 0}, -122899, 71013, 46301, 0u, 181333u, 2, 30, {bolt_expiry_game, 0}, 0, 1},
    {"freeze", {bolt_expiry_behavior, 0}, {bolt_expiry_shot, 0}, 4294967295u, 90, 90, 71u, 16777216u, 33u, {bolt_expiry_unit, 0}, 2490469, 4390868, 1376433, 786445, 4653153, 2818032, 0u, 39u, 129u, 0u, {bolt_expiry_spell, 0}, -122899, 71013, 46301, 0u, 181333u, 2, 30, {bolt_expiry_game, 0}, 1, 1},
};
enum BoltExpiryCalled : uint8_t { bolt_expiry_calls_release, bolt_expiry_calls_begin, bolt_expiry_calls_rings, bolt_expiry_calls_impact, bolt_expiry_calls_start, bolt_expiry_calls_advance };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoltExpiryCall {
    BoltExpiryCalled called{};
    uint8_t argument_count{};
    BoltExpiryRef arguments[1]{};
    BoltExpiryRef result{};
};
inline constexpr BoltExpiryCall bolt_expiry_calls[] = {
    {bolt_expiry_calls_release, 1, {{bolt_expiry_shot, 0}}, {-1, 0}},
    {bolt_expiry_calls_release, 1, {{bolt_expiry_shot, 0}}, {-1, 0}},
};
// End of reference cases znrmzrjhwm.
// clang-format on

/// A wrapped deadline expires the outer wave before either pulse can run.
void test_bolt_expiry() {
    for (const auto& c : bolt_expiry_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        f.shot.ready_tick = c.shot_ready;
        f.shot.next_tick = c.shot_end;
        put(f.shot.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        const auto kind = c.name[0] == 'm' ? WaveImpact::convert : WaveImpact::freeze;
        auto area = f.beam_hooks();
        sim_step_wave({}, f.shot, f.env, {}, kind, &area);
        OA_CHECK(
            c.call_count == 1 && bolt_expiry_calls[c.first_call].called == bolt_expiry_calls_release
        );
        OA_CHECK(f.events == std::vector<Event>{Event::release});
    }
}

void test_beam(
    const auto& cases,
    const auto& calls,
    const auto& changes,
    WaveImpact schedule,
    const auto& scores
) {
    const auto replay = [&](const auto& c, bool through_wave) {
        Fixture f;
        f.owner.flags = c.unit_flags;
        f.owner.pos_x = static_cast<int32_t>(c.unit_x);
        f.owner.pos_y = static_cast<int32_t>(c.unit_y);
        f.owner.pos_z = static_cast<int32_t>(c.unit_z);
        f.game->sim_tick = c.game_tick;
        f.seed = c.stream_seed;
        f.weapons[1].area_of_effect = c.weapon_area;
        if (through_wave)
            f.shot.next_tick = c.game_tick + 1;
        put(f.shot.block_after_tick, PulseTimes{c.shot_due, c.shot_stamp});
        put(f.shot.block_after_objects, c.shot_index);
        const auto expected = after(f.shot, c, changes, c.arg_shot.buffer);
        std::vector<Event> order;
        bool struck = false;
        int64_t radius = 0;
        for (const auto& call : std::span{calls}.subspan(c.first_call, c.call_count)) {
            switch (static_cast<int>(call.called)) {
            case convert_calls_release:
                order.push_back(Event::release);
                break;
            case convert_calls_impact:
                order.push_back(Event::impact);
                struck = call.arguments[4].buffer == -3;
                break;
            case convert_calls_visit:
                order.push_back(Event::visit);
                radius = call.arguments[1].offset;
                break;
            case convert_calls_discard:
                if (call.arguments[0].buffer == convert_list)
                    f.count = 5;
                break;
            }
        }
        auto area = f.beam_hooks();
        if (through_wave)
            sim_step_wave({}, f.shot, f.env, {}, schedule, &area);
        else if (schedule == WaveImpact::convert)
            sim_pulse_convert_beam(f.shot, f.env, area);
        else
            sim_pulse_kind15_beam(f.shot, f.env, area);
        compare(c.name, expected, f.shot);
        OA_CHECK(f.events == order && f.radius == radius);
        OA_CHECK(f.seed == after(c.stream_seed, c, changes, convert_stream, 20));
        OA_CHECK((f.score != nullptr) == struck);
        if (f.score) {
            for (const auto& score : scores)
                check_score(f, score);
        }
    };
    for (const auto& c : cases) {
        replay(c, false);
        // A pulse can be reached through a live wave only with a later deadline.
        // At the last unsigned tick test_bolt_expiry checks the enclosing wave.
        if (c.game_tick < UINT32_MAX)
            replay(c, true);
    }
}

#ifndef _WIN32
void check_stop(const auto& run) {
    const auto child = fork();
    if (child == 0) {
        std::signal(SIGABRT, [](int) { _exit(77); });
        run();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
    }
}

void test_missing_records() {
    Fixture f;
    KingdomsSide side{};
    LaunchSide entries[] = {{&side, 0}};
    LaunchSite site{};
    site.sides = entries;
    f.weapons[1].flags = 0x40000;
    const auto launch = [&] { sim_launch_ground_shot({}, f.shot, f.owner, {}, site, f.env, {}); };
    f.owner.def = 1;
    // Give both excluded slots a valid side so a bad definition cannot
    // be mistaken for a missing side. Only slot 1 belongs to the table.
    for (auto& def : f.defs)
        def.side = 1;
    for (auto ref : {0u, 2u}) {
        check_stop([&] {
            f.shot.weapon = ref;
            launch();
        });
        check_stop([&] {
            f.owner.def = ref;
            launch();
        });
        check_stop([&] {
            f.defs[1].side = ref;
            launch();
        });
    }
    check_stop([&] { sim_step_hail_child(f.shot, {}); });
    f.env.calls.start_art = nullptr;
    check_stop([&] { sim_arm_shot_effect({}, f.shot, f.env); });
}
#endif

void test_ground() {
    for (const auto& c : ground_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.pos_x = static_cast<int32_t>(c.unit_x);
        f.owner.pos_z = static_cast<int32_t>(c.unit_z);
        f.owner.def = 1;
        f.owner.script_machine = 7;
        f.defs[1].side = 1;
        KingdomsSide side{};
        side.nimbus = c.side_nimbus;
        LaunchSide sides[] = {{&side, 0}};
        LaunchSite site{};
        site.sides = sides;
        auto& w = f.weapons[1];
        w.flags = c.weapon_flags;
        w.velocity_step = c.weapon_step;
        w.velocity_divisor = static_cast<int32_t>(c.weapon_count);
        w.nimbus_time = static_cast<int32_t>(c.weapon_delay);
        KingdomsWanderingBehavior wander{};
        wander.max_variation = static_cast<int32_t>(c.wander_variation);
        KingdomsWeaponSlot slot{};
        slot.aim_a = c.slot_a;
        slot.aim_b = c.slot_b;
        auto& s = f.shot;
        s.pos_a = static_cast<int32_t>(c.shot_target_x);
        s.pos_c = static_cast<int32_t>(c.shot_target_z);
        WanderPath path{};
        path.base_y = static_cast<int32_t>(c.shot_base_y);
        put(s.block_after_wander_seed, path);
        const auto expected = after(s, c, ground_changes, ground_shot);
        FlightHooks calls{};
        calls.context = &f;
        calls.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& f = Fixture::get(context);
            OA_CHECK(machine == 7 && frame == 0);
            f.events.push_back(Event::nimbus);
            f.art = art;
        };
        sim_launch_ground_shot(wander, s, f.owner, slot, site, f.env, calls);
        compare(c.name, expected, s);
        OA_CHECK(f.events.size() == c.call_count);
        if (c.call_count)
            OA_CHECK(f.art == ground_calls[c.first_call].arguments[1].offset);
    }
}

void test_wander(const auto& cases, const auto& calls, const auto& changes, bool arm) {
    for (const auto& c : cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        f.weapons[1].velocity_divisor = static_cast<int32_t>(c.weapon_steps);
        f.clear = std::string_view(c.name) == "ready" || std::string_view(c.name) == "finished";
        KingdomsWanderingBehavior wander{};
        wander.wander_start_art = c.wander_start;
        wander.wander_loop_art = c.wander_loop;
        wander.wander_end_art = c.wander_end;
        wander.wander_duration = static_cast<int32_t>(c.wander_duration);
        wander.variation_time = static_cast<int32_t>(c.wander_interval);
        auto& s = f.shot;
        s.live_x = static_cast<int32_t>(c.shot_x);
        s.live_y = static_cast<int32_t>(c.shot_y);
        s.live_z = static_cast<int32_t>(c.shot_z);
        s.step_component_a = static_cast<int32_t>(c.shot_dx);
        s.step_y = static_cast<int32_t>(c.shot_dy);
        s.step_component_b = static_cast<int32_t>(c.shot_dz);
        s.tick = c.shot_due;
        s.next_tick = c.shot_end;
        s.ready_tick = c.shot_ready;
        s.wander_seed = c.shot_seed;
        put(s.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_art});
        put(s.block_after_wander_seed,
            WanderPath{
                std::bit_cast<float>(c.shot_spread_x),
                std::bit_cast<float>(c.shot_spread_z),
                static_cast<int32_t>(c.shot_base_x),
                static_cast<int32_t>(c.shot_base_y),
                static_cast<int32_t>(c.shot_base_z),
                {}
            });
        const auto expected = after(s, c, changes, c.arg_shot.buffer);
        std::vector<Event> order;
        int64_t art = 0;
        for (const auto& call : std::span{calls}.subspan(c.first_call, c.call_count)) {
            switch (static_cast<int>(call.called)) {
            case phased_calls_start:
                order.push_back(Event::start);
                art = call.arguments[1].offset;
                break;
            case phased_calls_advance:
                order.push_back(Event::advance);
                break;
            case phased_calls_release:
                order.push_back(Event::release);
                break;
            case phased_calls_impact:
                order.push_back(Event::impact);
                break;
            }
        }
        if (arm)
            sim_arm_shot_effect(wander, s, f.env);
        else
            sim_step_phased_shot(wander, s, f.env);
        compare(c.name, expected, s);
        OA_CHECK(order == f.events && f.art == art && !f.score);
    }
}

void test_wave_launch() {
    for (const auto& c : wave_launch_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.owner.pos_x = c.unit_x;
        f.owner.pos_y = c.unit_y;
        f.owner.pos_z = c.unit_z;
        f.owner.def = 1;
        f.owner.script_machine = 7;
        f.defs[1].side = 1;
        f.weapons[1].flags = c.spell_flags;
        f.weapons[1].nimbus_time = c.spell_delay;
        KingdomsSide side{};
        side.nimbus = c.side_nimbus;
        LaunchSide sides[] = {{&side, 29}};
        LaunchSite site{};
        site.sides = sides;
        auto expected = after(f.shot, c, wave_launch_changes, wave_launch_shot);
        // The match uses a palette reference instead of the case's side pointer.
        OA_CHECK(expected.palette != 0);
        expected.palette = 29;
        FlightHooks hooks{};
        hooks.context = &f;
        hooks.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& f = Fixture::get(context);
            OA_CHECK(machine == 7);
            f.events.push_back(Event::nimbus);
            f.art = art;
            f.delay = frame;
        };
        sim_launch_remote_shot(f.shot, f.owner, site, f.env, hooks);
        compare(c.name, expected, f.shot);
        OA_CHECK(f.events.size() == c.call_count);
        if (c.call_count) {
            const auto& args = wave_launch_calls[c.first_call].arguments;
            OA_CHECK(args[0].buffer == wave_launch_machine && args[0].offset == 420);
            OA_CHECK(f.art == args[1].offset && f.delay == args[2].offset);
        }
    }
}

/// Observe the explosion and damage separately through the actual map resolver.
void wave_impacts(Fixture& f) {
    f.weapons[1].explosion_class = 37;
    f.env.effects.spawn_effect =
        [](void* context, const map::CellPoint& point, int32_t kind, int32_t) {
            auto& f = Fixture::get(static_cast<ShotEnv*>(context)->calls.context);
            OA_CHECK(
                kind == 37 && point.x == f.shot.live_x && point.y == f.shot.live_y &&
                point.z == f.shot.live_z
            );
            f.events.push_back(Event::burst);
        };
    f.env.effects.scatter_wide =
        [](const map::ImpactHooks& hooks, KingdomsShot& shot, map::ImpactScore score) {
            auto& f = Fixture::get(static_cast<ShotEnv*>(hooks.context)->calls.context);
            OA_CHECK(&shot == &f.shot && !score);
            f.events.push_back(Event::impact);
        };
    f.env.calls.release_shot = [](void* context, KingdomsShot& shot) {
        auto& f = Fixture::get(context);
        OA_CHECK(&shot == &f.shot);
        f.events.push_back(Event::release);
    };
}

void expect_wave_hit(std::vector<Event>& events, const auto& args) {
    OA_CHECK(args[1].offset == 0 && args[2].offset == 0 && args[4].offset == 0);
    if (args[3].offset == 1)
        events.push_back(Event::burst);
    events.push_back(Event::impact);
}

// clang-format off
// Reference cases, generated: set ywjmxphmmn, 8 cases. Do not edit by hand.
enum BoltDrawBuffer : int8_t { bolt_draw_game, bolt_draw_behavior, bolt_draw_shot };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoltDrawRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BoltDrawCase {
    const char* name{};
    BoltDrawRef arg_behavior{};
    BoltDrawRef arg_shot{};
    uint32_t game_tick{};
    int32_t game_left{};
    int32_t game_top{};
    uint32_t shot_ready{};
    uint32_t shot_sequence{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    BoltDrawRef clock{};
    /// Index into bolt_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BoltDrawCase bolt_draw_cases[] = {
    {"mind 30", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 30u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 0, 0},
    {"mind 31", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 31u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 0, 2},
    {"mind 32", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 32u, 55, 71, 31u, 71u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 2, 3},
    {"mind 33", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 33u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 5, 2},
    {"freeze 30", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 30u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 7, 0},
    {"freeze 31", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 31u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 7, 2},
    {"freeze 32", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 32u, 55, 71, 31u, 71u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 9, 3},
    {"freeze 33", {bolt_draw_behavior, 0}, {bolt_draw_shot, 0}, 33u, 55, 71, 31u, 0u, 6218801, 2023224, 6990966, {bolt_draw_game, 0}, 12, 2},
};
enum BoltDrawCalled : uint8_t { bolt_draw_calls_draw, bolt_draw_calls_clip, bolt_draw_calls_frame, bolt_draw_calls_sprite, bolt_draw_calls_mind, bolt_draw_calls_freeze };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoltDrawCall {
    BoltDrawCalled called{};
    uint8_t argument_count{};
    BoltDrawRef arguments[6]{};
    BoltDrawRef result{};
};
inline constexpr BoltDrawCall bolt_draw_calls[] = {
    {bolt_draw_calls_mind, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_draw, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_clip, 3, {{bolt_draw_game, 106052}, {-1, 39}, {-1, 20}}, {-1, 1}},
    {bolt_draw_calls_frame, 1, {{bolt_draw_shot, 60}}, {-1, 58}},
    {bolt_draw_calls_sprite, 6, {{-1, 58}, {-1, 39}, {-1, 20}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {bolt_draw_calls_mind, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_draw, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_freeze, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_draw, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_clip, 3, {{bolt_draw_game, 106052}, {-1, 39}, {-1, 20}}, {-1, 1}},
    {bolt_draw_calls_frame, 1, {{bolt_draw_shot, 60}}, {-1, 58}},
    {bolt_draw_calls_sprite, 6, {{-1, 58}, {-1, 39}, {-1, 20}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {bolt_draw_calls_freeze, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
    {bolt_draw_calls_draw, 2, {{bolt_draw_behavior, 0}, {bolt_draw_shot, 0}}, {-1, 0}},
};
// End of reference cases ywjmxphmmn.
// clang-format on

/// Check the order of the bolt and ring pictures, including the travelling phase.
void test_bolt_draw() {
    for (const auto& c : bolt_draw_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        RingHooks hooks{};
        hooks.context = &f;
        hooks.picture = [](void* context, map::CellPoint, KingdomsFeatureCursor) {
            Fixture::get(context).events.push_back(Event::advance);
        };
        hooks.bolt = [](void* context) { Fixture::get(context).events.push_back(Event::bolt); };
        hooks.draw = [](void* context, oa_ref32) {
            Fixture::get(context).events.push_back(Event::draw);
        };
        const auto kind = c.name[0] == 'm' ? WaveImpact::convert : WaveImpact::freeze;
        render_draw_wave(remote, f.shot, f.env, hooks, kind);
        std::vector<Event> events;
        for (const auto& call : std::span{bolt_draw_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == bolt_draw_calls_mind || call.called == bolt_draw_calls_freeze)
                events.push_back(Event::bolt);
            if (call.called == bolt_draw_calls_draw)
                events.push_back(Event::draw);
            if (call.called == bolt_draw_calls_sprite)
                events.push_back(Event::advance);
        }
        OA_CHECK(f.events == events);
    }
}

/// Records the first ring and subsequent advances alongside the shot events.
RingHooks wave_hooks(Fixture& f) {
    RingHooks hooks{};
    hooks.context = &f;
    hooks.create = [](void*, uint32_t) -> oa_ref32 { return 19; };
    hooks.emit =
        [](void* context, oa_ref32 link, int32_t, const map::CellPoint&, int32_t, int32_t) {
            OA_CHECK(link == 19);
            Fixture::get(context).events.push_back(Event::launch);
        };
    hooks.step = [](void* context, oa_ref32 link) {
        OA_CHECK(link == 19);
        Fixture::get(context).events.push_back(Event::reap);
    };
    return hooks;
}

/// Observe the camera request before the impact effects.
void quake_impacts(Fixture& f) {
    wave_impacts(f);
    f.env.effects.shake_visible = [](void* context, const map::CellPoint& point) -> int32_t {
        const auto& hit = Fixture::get(static_cast<ShotEnv*>(context)->calls.context).shot;
        OA_CHECK(point.x == hit.live_x && point.y == hit.live_y && point.z == hit.live_z);
        return 1;
    };
    f.env.effects.shake = [](void* context, int32_t, int32_t duration) {
        auto& fixture = Fixture::get(static_cast<ShotEnv*>(context)->calls.context);
        fixture.delay = duration;
        fixture.events.push_back(Event::shake);
    };
}

/// Checks the repeated shock independently of the flight and ring lifetime.
void test_earthquake() {
    for (const auto& c : quake_pulse_cases) {
        Fixture f;
        quake_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.weapons[1].shake_duration = c.spell_period;
        put(f.shot.block_after_tick, PulseTimes{c.shot_first, 0});
        const auto initial = f.shot;
        sim_pulse_earthquake(f.shot, f.env);
        compare(c.name, initial, f.shot);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_pulse_calls}.subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == quake_pulse_shot);
            OA_CHECK(f.delay == c.spell_period);
            events.push_back(Event::shake);
            expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : quake_step_cases) {
        Fixture f;
        f.clear = std::string_view(c.name) == "last_frame";
        quake_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        auto& weapon = f.weapons[1];
        weapon.velocity_step = c.spell_step;
        weapon.velocity_divisor = c.spell_divisor;
        weapon.shake_duration = c.spell_period;
        auto& s = f.shot;
        s.live_x = c.shot_x;
        s.live_y = c.shot_y;
        s.live_z = c.shot_z;
        s.pos_a = c.shot_a;
        s.pos_b = c.shot_b;
        s.pos_c = c.shot_c;
        s.step_component_a = c.shot_dx;
        s.step_y = c.shot_dy;
        s.step_component_b = c.shot_dz;
        s.ready_tick = c.shot_ready;
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        put(s.weapon_art_state,
            KingdomsFeatureCursor{static_cast<uint16_t>(c.shot_frame), 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.shot_art = c.behavior_art;
        remote.buildup_time = c.behavior_buildup;
        remote.decay_time = c.behavior_decay;
        const auto initial = s;
        const auto expected = after(s, c, quake_step_changes, quake_step_shot);
        sim_step_wave(remote, s, f.env, {}, WaveImpact::earthquake);
        compare(c.name, expected, s);
        // Replay with the emitter attached to check the order of picture, ring and hit calls.
        s = initial;
        s.object_c = 19;
        f.events.clear();
        remote.radius_begin = 1;
        remote.radius_end = 5;
        sim_step_wave(remote, s, f.env, wave_hooks(f), WaveImpact::earthquake);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_step_calls}.subspan(c.first_call, c.call_count)) {
            const auto& args = call.arguments;
            switch (call.called) {
            case quake_step_calls_start:
                OA_CHECK(
                    args[0].buffer == quake_step_shot && args[1].offset == f.art &&
                    args[2].offset == 0
                );
                events.push_back(Event::start);
                break;
            case quake_step_calls_advance:
                OA_CHECK(args[0].buffer == quake_step_shot);
                events.push_back(Event::advance);
                break;
            case quake_step_calls_release:
                events.push_back(Event::release);
                break;
            case quake_step_calls_begin:
                events.push_back(Event::launch);
                break;
            case quake_step_calls_rings:
                events.push_back(Event::reap);
                break;
            case quake_step_calls_impact:
                OA_CHECK(f.delay == c.spell_period);
                events.push_back(Event::shake);
                expect_wave_hit(events, args);
                break;
            }
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : quake_draw_cases) {
        Fixture f;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        f.shot.live_x = c.shot_x;
        f.shot.live_y = c.shot_y;
        f.shot.live_z = c.shot_z;
        put(f.shot.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        auto hooks = wave_hooks(f);
        hooks.picture = [](void* context, map::CellPoint point, KingdomsFeatureCursor cursor) {
            auto& f = Fixture::get(context);
            f.point = point;
            f.art = cursor.sequence;
            f.events.push_back(Event::advance);
        };
        hooks.draw = [](void* context, oa_ref32) {
            Fixture::get(context).events.push_back(Event::draw);
        };
        render_draw_wave(remote, f.shot, f.env, hooks);
        std::vector<Event> events;
        for (const auto& call : std::span{quake_draw_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == quake_draw_calls_draw)
                events.push_back(Event::draw);
            if (call.called == quake_draw_calls_sprite) {
                events.push_back(Event::advance);
                OA_CHECK(f.art == c.shot_sequence);
                OA_CHECK(f.point.x == c.shot_x && f.point.y == c.shot_y && f.point.z == c.shot_z);
            }
        }
        OA_CHECK(f.events == events);
    }
}

void test_wave() {
    for (const auto& c : wave_pulse_cases) {
        Fixture f;
        wave_impacts(f);
        f.game->sim_tick = c.game_tick;
        put(f.shot.block_after_tick, PulseTimes{0, c.shot_strike});
        const auto initial = f.shot;
        sim_pulse_wave(f.shot, f.env);
        compare(c.name, initial, f.shot);
        std::vector<Event> events;
        for (const auto& call : std::span{wave_pulse_calls}.subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == wave_pulse_shot);
            expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : wave_step_cases) {
        Fixture f;
        wave_impacts(f);
        f.game->sim_tick = c.game_tick;
        f.owner.flags = c.unit_flags;
        auto& s = f.shot;
        s.live_x = c.shot_x;
        s.live_y = c.shot_y;
        s.live_z = c.shot_z;
        s.pos_a = c.shot_a;
        s.pos_b = c.shot_b;
        s.pos_c = c.shot_c;
        s.ready_tick = c.shot_ready;
        s.next_tick = c.shot_end;
        put(s.block_after_tick, PulseTimes{c.shot_first, c.shot_strike});
        put(s.weapon_art_state, KingdomsFeatureCursor{0, 0, 0, {}, c.shot_sequence});
        KingdomsRemoteBehavior remote{};
        remote.buildup_time = c.behavior_buildup;
        remote.decay_time = c.behavior_decay;
        const auto expected = after(s, c, wave_step_changes, wave_step_shot);
        sim_step_wave(remote, s, f.env, {});
        compare(c.name, expected, s);
        std::vector<Event> events;
        for (const auto& call : std::span{wave_step_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == wave_step_calls_release)
                events.push_back(Event::release);
            else if (call.called == wave_step_calls_impact)
                expect_wave_hit(events, call.arguments);
        }
        OA_CHECK(f.events == events);
        // With pictures attached, the ring must advance before the impact.
        remote.radius_begin = 1;
        remote.radius_end = 5;
        const auto hooks = wave_hooks(f);
        s.object_c = 19;
        f.events.clear();
        events.clear();
        sim_step_wave(remote, s, f.env, hooks);
        for (const auto& call : std::span{wave_step_calls}.subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case wave_step_calls_release:
                events.push_back(Event::release);
                break;
            case wave_step_calls_begin:
                events.push_back(Event::launch);
                break;
            case wave_step_calls_rings:
                events.push_back(Event::reap);
                break;
            case wave_step_calls_impact:
                expect_wave_hit(events, call.arguments);
                break;
            }
        }
        OA_CHECK(f.events == events);
    }
    for (const auto& c : wave_draw_cases) {
        Fixture f;
        RingProbe probe;
        f.game->sim_tick = c.game_tick;
        f.shot.ready_tick = c.shot_ready;
        f.shot.object_c = RingProbe::slot;
        KingdomsRemoteBehavior remote{};
        remote.radius_begin = 1;
        remote.radius_end = 5;
        render_draw_wave(remote, f.shot, f.env, probe.hooks());
        OA_CHECK(probe.events.size() == c.call_count);
        if (c.call_count) {
            const auto& call = wave_draw_calls[c.first_call];
            OA_CHECK(call.arguments[1].buffer == wave_draw_shot);
            OA_CHECK(probe.events == std::vector{Event::draw});
        }
    }
}

} // namespace

int main() {
#ifndef _WIN32
    test_missing_records();
#endif
    test_wave_launch();
    test_wave();
    test_earthquake();
    test_bolt_draw();
    test_bolt_expiry();
    test_remote_rings();
    test_attach();
    test_dispatch();
    test_hail();
    test_beam(convert_cases, convert_calls, convert_changes, WaveImpact::convert, score_mind_cases);
    test_beam(freeze_cases, freeze_calls, freeze_changes, WaveImpact::freeze, score_freeze_cases);
    test_ground();
    test_wander(arm_cases, arm_calls, arm_changes, true);
    test_wander(phased_cases, phased_calls, phased_changes, false);
    return oa::test::check_exit_status();
}

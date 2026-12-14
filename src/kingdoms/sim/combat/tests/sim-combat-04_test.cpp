// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shot dispatch, footprint edges, aim, launch and flight through contact and expiry.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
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

// Reference cases, generated: set kvnpqpzwpr, 10 cases. Do not edit by hand.
enum AimBuffer : int8_t { aim_unit, aim_slot, aim_vec, aim_weapon };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AimCase {
    AimRef arg_unit{};
    AimRef arg_slot{};
    AimRef arg_vec{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    AimRef slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    /// Index into aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AimCase aim_cases[] = {
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     50000u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     196608,
     262144,
     262144,
     0,
     0u,
     0u,
     0,
     0,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     99u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0,
     4,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     100u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     0,
     589824,
     0,
     0u,
     0u,
     0,
     8,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     45000u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65536,
     1,
     0,
     0,
     0u,
     0u,
     0,
     12,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     32768u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65536,
     -1,
     0,
     0,
     0u,
     0u,
     0,
     16,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     1u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     -65536,
     -262144,
     -131072,
     0,
     0u,
     0u,
     0,
     20,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     0u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     655360,
     0,
     0,
     0,
     0u,
     0u,
     0,
     24,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     0u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     327680,
     0,
     0,
     0u,
     0u,
     0,
     28,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     65535u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     2147483647,
     (-2147483647 - 1),
     2147483647,
     0,
     0u,
     0u,
     0,
     32,
     4},
    {{aim_unit, 0},
     {aim_slot, 0},
     {aim_vec, 0},
     0,
     0,
     0,
     0u,
     0,
     0,
     {aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65535,
     65537,
     1,
     0,
     0u,
     0u,
     0,
     36,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AimChange aim_changes[] = {
    {aim_slot, 22, 0xe8}, {aim_slot, 23, 0x56}, {aim_slot, 24, 0x82}, {aim_slot, 25, 0xe4},
    {aim_slot, 22, 0x9d}, {aim_slot, 23, 0xff}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0x00},
    {aim_slot, 22, 0x9c}, {aim_slot, 23, 0xff}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0x00},
    {aim_slot, 22, 0x38}, {aim_slot, 23, 0x90}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0x00},
    {aim_slot, 22, 0x00}, {aim_slot, 23, 0xc0}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0x20},
    {aim_slot, 22, 0xe3}, {aim_slot, 23, 0x92}, {aim_slot, 24, 0x1c}, {aim_slot, 25, 0x2d},
    {aim_slot, 22, 0x00}, {aim_slot, 23, 0x40}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0x00},
    {aim_slot, 22, 0x00}, {aim_slot, 23, 0x00}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0xc0},
    {aim_slot, 22, 0x01}, {aim_slot, 23, 0x20}, {aim_slot, 24, 0x97}, {aim_slot, 25, 0x55},
    {aim_slot, 22, 0x00}, {aim_slot, 23, 0x40}, {aim_slot, 24, 0x00}, {aim_slot, 25, 0xc0},
};

// End of reference cases kvnpqpzwpr.
// Reference cases, generated: set khgvgvwgtq, 10 cases. Do not edit by hand.
enum ArcAimBuffer : int8_t {
    arc_aim_arc,
    arc_aim_unit,
    arc_aim_slot,
    arc_aim_vec,
    arc_aim_weapon,
    arc_aim_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ArcAimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ArcAimCase {
    ArcAimRef arg_arc{};
    ArcAimRef arg_unit{};
    ArcAimRef arg_slot{};
    ArcAimRef arg_vec{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    ArcAimRef slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    ArcAimRef world{};
    /// Index into arc_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ArcAimCase arc_aim_cases[] = {
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     0,
     0x3f800000u,
     0,
     0,
     0,
     50000u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     196608,
     262144,
     262144,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     0,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     1,
     0x3f800000u,
     0,
     0,
     0,
     99u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     0,
     0,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     4,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     0,
     0x3f800000u,
     0,
     0,
     0,
     100u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     0,
     589824,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     8,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     1,
     0x3f800000u,
     0,
     0,
     0,
     45000u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65536,
     1,
     0,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     12,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     0,
     0x3f800000u,
     0,
     0,
     0,
     32768u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65536,
     -1,
     0,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     16,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     1,
     0x3f800000u,
     0,
     0,
     0,
     1u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     -65536,
     -262144,
     -131072,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     20,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     0,
     0x3f800000u,
     0,
     0,
     0,
     0u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     655360,
     0,
     0,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     24,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     1,
     0x3f800000u,
     0,
     0,
     0,
     0u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     0,
     327680,
     0,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     28,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     0,
     0x3f800000u,
     0,
     0,
     0,
     65535u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     2147483647,
     (-2147483647 - 1),
     2147483647,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     32,
     4},
    {{arc_aim_arc, 0},
     {arc_aim_unit, 0},
     {arc_aim_slot, 0},
     {arc_aim_vec, 0},
     1,
     0x3f800000u,
     0,
     0,
     0,
     0u,
     0,
     0,
     {arc_aim_weapon, 0},
     1122u,
     12345u,
     0u,
     65535,
     65537,
     1,
     0,
     0u,
     98304u,
     2,
     65536,
     0u,
     {arc_aim_game, 0},
     36,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ArcAimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ArcAimChange arc_aim_changes[] = {
    {arc_aim_slot, 22, 0xe8}, {arc_aim_slot, 23, 0x56}, {arc_aim_slot, 24, 0x00},
    {arc_aim_slot, 25, 0x00}, {arc_aim_slot, 22, 0x9d}, {arc_aim_slot, 23, 0xff},
    {arc_aim_slot, 24, 0x00}, {arc_aim_slot, 25, 0x00}, {arc_aim_slot, 22, 0x9c},
    {arc_aim_slot, 23, 0xff}, {arc_aim_slot, 24, 0x00}, {arc_aim_slot, 25, 0x20},
    {arc_aim_slot, 22, 0x38}, {arc_aim_slot, 23, 0x90}, {arc_aim_slot, 24, 0xbb},
    {arc_aim_slot, 25, 0x3d}, {arc_aim_slot, 22, 0x00}, {arc_aim_slot, 23, 0xc0},
    {arc_aim_slot, 24, 0x44}, {arc_aim_slot, 25, 0x02}, {arc_aim_slot, 22, 0xe3},
    {arc_aim_slot, 23, 0x92}, {arc_aim_slot, 24, 0xb6}, {arc_aim_slot, 25, 0x3b},
    {arc_aim_slot, 22, 0x00}, {arc_aim_slot, 23, 0x40}, {arc_aim_slot, 24, 0x00},
    {arc_aim_slot, 25, 0x00}, {arc_aim_slot, 22, 0x00}, {arc_aim_slot, 23, 0x00},
    {arc_aim_slot, 24, 0x00}, {arc_aim_slot, 25, 0x00}, {arc_aim_slot, 22, 0x01},
    {arc_aim_slot, 23, 0x20}, {arc_aim_slot, 24, 0x00}, {arc_aim_slot, 25, 0x00},
    {arc_aim_slot, 22, 0x00}, {arc_aim_slot, 23, 0x40}, {arc_aim_slot, 24, 0x96},
    {arc_aim_slot, 25, 0x3d},
};

// End of reference cases khgvgvwgtq.
// Reference cases, generated: set xnpqrqwzry, 6 cases. Do not edit by hand.
enum DropBuffer : int8_t {
    drop_side,
    drop_defn,
    drop_machine,
    drop_unit,
    drop_slot,
    drop_weapon,
    drop_shot,
    drop_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropCase {
    DropRef arg_shot{};
    DropRef arg_unit{};
    DropRef arg_slot{};
    uint32_t side_nimbus{};
    DropRef defn_side{};
    uint16_t unit_heading{};
    DropRef unit_defn{};
    DropRef unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    DropRef slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    DropRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    DropRef shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    DropRef world{};
    /// Index into drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DropCase drop_cases[] = {
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     777u,
     {drop_side, 0},
     0u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     0u,
     0u,
     252u,
     40,
     0u,
     65536u,
     2,
     9,
     0u,
     98u,
     1,
     0u,
     0u,
     {drop_weapon, 0},
     -34001,
     200000,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     55u,
     {drop_game, 0},
     0,
     22,
     0,
     1},
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     777u,
     {drop_side, 0},
     2731u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     8192u,
     4096u,
     253u,
     111,
     262144u,
     123456u,
     3,
     9,
     97u,
     98u,
     5,
     42u,
     0u,
     {drop_weapon, 0},
     -34001,
     -800000,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     55u,
     {drop_game, 0},
     22,
     21,
     1,
     3},
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     0u,
     {drop_side, 0},
     32768u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     32768u,
     16384u,
     254u,
     555,
     262144u,
     65536u,
     1,
     9,
     97u,
     98u,
     6,
     0u,
     44u,
     {drop_weapon, 0},
     -34001,
     700000,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     55u,
     {drop_game, 0},
     43,
     21,
     4,
     3},
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     777u,
     {drop_side, 0},
     65000u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     60000u,
     60000u,
     255u,
     25000,
     1u,
     234567u,
     1,
     9,
     97u,
     0u,
     4,
     42u,
     44u,
     {drop_weapon, 0},
     -34001,
     199990,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     55u,
     {drop_game, 0},
     64,
     22,
     7,
     4},
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     777u,
     {drop_side, 0},
     9876u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     789u,
     32768u,
     252u,
     83,
     262145u,
     98304u,
     5,
     9,
     97u,
     98u,
     4,
     0u,
     0u,
     {drop_weapon, 0},
     -34001,
     1200000,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     4294967295u,
     {drop_game, 0},
     86,
     24,
     11,
     2},
    {{drop_shot, 0},
     {drop_unit, 0},
     {drop_slot, 0},
     0u,
     {drop_side, 0},
     0u,
     {drop_defn, 0},
     {drop_machine, 0},
     101,
     200000,
     303,
     {drop_weapon, 0},
     0u,
     8192u,
     253u,
     17,
     0u,
     32768u,
     2,
     9,
     97u,
     98u,
     -1,
     42u,
     0u,
     {drop_weapon, 0},
     -34001,
     2147483647,
     80134,
     1234567u,
     {5, 6, 7},
     {drop_side, 0},
     12345,
     55u,
     {drop_game, 0},
     110,
     20,
     13,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DropChange drop_changes[] = {
    {drop_shot, 4, 0x65},   {drop_shot, 8, 0x40},   {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},
    {drop_shot, 12, 0x2f},  {drop_shot, 13, 0x01},  {drop_shot, 28, 0xca},  {drop_shot, 29, 0x7a},
    {drop_shot, 30, 0xff},  {drop_shot, 31, 0xff},  {drop_shot, 36, 0xd7},  {drop_shot, 37, 0x37},
    {drop_shot, 38, 0x01},  {drop_shot, 52, 0x00},  {drop_shot, 54, 0x00},  {drop_shot, 56, 0x00},
    {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},  {drop_shot, 116, 0x37}, {drop_shot, 147, 0x00},
    {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00}, {drop_shot, 4, 0x65},   {drop_shot, 8, 0x40},
    {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},  {drop_shot, 12, 0x2f},  {drop_shot, 13, 0x01},
    {drop_shot, 28, 0xe7},  {drop_shot, 29, 0xf4},  {drop_shot, 30, 0xff},  {drop_shot, 31, 0xff},
    {drop_shot, 36, 0xfc},  {drop_shot, 37, 0x19},  {drop_shot, 52, 0x00},  {drop_shot, 54, 0x00},
    {drop_shot, 56, 0x00},  {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},  {drop_shot, 116, 0x37},
    {drop_shot, 147, 0x62}, {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00}, {drop_shot, 4, 0x65},
    {drop_shot, 8, 0x40},   {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},  {drop_shot, 12, 0x2f},
    {drop_shot, 13, 0x01},  {drop_shot, 28, 0x33},  {drop_shot, 29, 0xf1},  {drop_shot, 30, 0xff},
    {drop_shot, 31, 0xff},  {drop_shot, 36, 0xa6},  {drop_shot, 37, 0x22},  {drop_shot, 52, 0x00},
    {drop_shot, 54, 0x00},  {drop_shot, 56, 0x00},  {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},
    {drop_shot, 116, 0x37}, {drop_shot, 147, 0x61}, {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00},
    {drop_shot, 4, 0x65},   {drop_shot, 8, 0x40},   {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},
    {drop_shot, 12, 0x2f},  {drop_shot, 13, 0x01},  {drop_shot, 28, 0xca},  {drop_shot, 29, 0x7a},
    {drop_shot, 30, 0xff},  {drop_shot, 31, 0xff},  {drop_shot, 36, 0xd7},  {drop_shot, 37, 0x37},
    {drop_shot, 38, 0x01},  {drop_shot, 52, 0x00},  {drop_shot, 54, 0x00},  {drop_shot, 56, 0x00},
    {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},  {drop_shot, 116, 0x37}, {drop_shot, 147, 0x61},
    {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00}, {drop_shot, 4, 0x65},   {drop_shot, 8, 0x40},
    {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},  {drop_shot, 12, 0x2f},  {drop_shot, 13, 0x01},
    {drop_shot, 28, 0xe7},  {drop_shot, 29, 0xf4},  {drop_shot, 30, 0xff},  {drop_shot, 31, 0xff},
    {drop_shot, 36, 0xfc},  {drop_shot, 37, 0x19},  {drop_shot, 52, 0x00},  {drop_shot, 54, 0x00},
    {drop_shot, 56, 0x00},  {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},  {drop_shot, 116, 0xff},
    {drop_shot, 117, 0xff}, {drop_shot, 118, 0xff}, {drop_shot, 119, 0xff}, {drop_shot, 147, 0x62},
    {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00}, {drop_shot, 4, 0x65},   {drop_shot, 8, 0x40},
    {drop_shot, 9, 0x0d},   {drop_shot, 10, 0x03},  {drop_shot, 12, 0x2f},  {drop_shot, 13, 0x01},
    {drop_shot, 28, 0xc7},  {drop_shot, 29, 0xff},  {drop_shot, 30, 0xff},  {drop_shot, 31, 0xff},
    {drop_shot, 36, 0x87},  {drop_shot, 52, 0x00},  {drop_shot, 54, 0x00},  {drop_shot, 56, 0x00},
    {drop_shot, 57, 0xc0},  {drop_shot, 84, 0xa8},  {drop_shot, 116, 0x37}, {drop_shot, 147, 0x62},
    {drop_shot, 148, 0x00}, {drop_shot, 149, 0x00},
};

enum DropCalled : uint8_t { drop_calls_query, drop_calls_level, drop_calls_art };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropCall {
    DropCalled called{};
    uint8_t argument_count{};
    DropRef arguments[4]{};
    DropRef result{};
};

inline constexpr DropCall drop_calls[] = {
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 0}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 1}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_level, 1, {{drop_unit, 0}}, {-1, 5}},
    {drop_calls_art, 3, {{drop_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 2}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_level, 1, {{drop_unit, 0}}, {-1, 5}},
    {drop_calls_art, 3, {{drop_shot, 72}, {-1, 44}, {-1, 0}}, {-1, 0}},
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 3}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_level, 1, {{drop_unit, 0}}, {-1, 5}},
    {drop_calls_art, 3, {{drop_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
    {drop_calls_art, 3, {{drop_shot, 72}, {-1, 44}, {-1, 0}}, {-1, 0}},
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 0}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_level, 1, {{drop_unit, 0}}, {-1, 5}},
    {drop_calls_query,
     4,
     {{drop_unit, 0}, {drop_shot, 4}, {drop_shot, 1}, {-1, 4294967295}},
     {-1, 0}},
    {drop_calls_level, 1, {{drop_unit, 0}}, {-1, 5}},
    {drop_calls_art, 3, {{drop_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
};

// End of reference cases xnpqrqwzry.
// Reference cases, generated: set ytxjjpvsqj, 54 cases. Do not edit by hand.
enum ElevationBuffer : int8_t { elevation_arc, elevation_vec, elevation_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ElevationRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ElevationCase {
    ElevationRef arg_arc{};
    ElevationRef arg_vec{};
    /// Bit pattern.
    uint32_t speed{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    /// Bit pattern.
    uint32_t vec_x{};
    /// Bit pattern.
    uint32_t vec_y{};
    /// Bit pattern.
    uint32_t vec_z{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    ElevationRef world{};
    uint16_t result{};
};

inline constexpr ElevationCase elevation_cases[] = {
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0x3f800000u,
     0x00000000u,
     0x40000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     8192u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0x40000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40a00000u,
     0,
     0x3f800000u,
     0x40400000u,
     0x40800000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     8192u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0x3f800000u,
     0xc1100000u,
     0xbf800000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     5071u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40000000u,
     0,
     0x3fc00000u,
     0x40000000u,
     0xc0c00000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     57382u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     0,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x40a00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65537,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65535,
     0u,
     {elevation_game, 0},
     8163u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40c80000u,
     0,
     0x3fa00000u,
     0x3f900000u,
     0x41100000u,
     0xc0f80000u,
     29001,
     0u,
     {elevation_game, 0},
     9537u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0xbf800000u,
     0x41b80000u,
     0xc1600000u,
     0x40c00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0x3f800000u,
     0x3f800000u,
     0xbf800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     16384u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0x3f800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     0,
     0xbf800000u,
     0x40400000u,
     0xc0a00000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     51258u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     0,
     0x3fe66666u,
     0x40800000u,
     0x00000000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     2730u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     0,
     0xbf800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     0u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x00000000u,
     0,
     0xbf800000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0x3f800000u,
     0x00000000u,
     0x40000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     8192u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0x40000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40a00000u,
     1,
     0x3f800000u,
     0x40400000u,
     0x40800000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     15229u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0x3f800000u,
     0xc1100000u,
     0xbf800000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     10157u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40000000u,
     1,
     0x3fc00000u,
     0x40000000u,
     0xc0c00000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     13798u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     1,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x40a00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65537,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65535,
     0u,
     {elevation_game, 0},
     8220u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40c80000u,
     1,
     0x3fa00000u,
     0x3f900000u,
     0x41100000u,
     0xc0f80000u,
     29001,
     0u,
     {elevation_game, 0},
     15761u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0xbf800000u,
     0x41b80000u,
     0xc1600000u,
     0x40c00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0x3f800000u,
     0x3f800000u,
     0xbf800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     0u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0x3f800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     1,
     0xbf800000u,
     0x40400000u,
     0xc0a00000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     55239u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     1,
     0x3fe66666u,
     0x40800000u,
     0x00000000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     13653u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     1,
     0xbf800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     49152u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x00000000u,
     1,
     0xbf800000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0x3f800000u,
     0x00000000u,
     0x40000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     8192u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0x40000000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40a00000u,
     -1,
     0x3f800000u,
     0x40400000u,
     0x40800000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     15229u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0x3f800000u,
     0xc1100000u,
     0xbf800000u,
     0x00000000u,
     65536,
     0u,
     {elevation_game, 0},
     10157u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40000000u,
     -1,
     0x3fc00000u,
     0x40000000u,
     0xc0c00000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     13798u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     -1,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0x40a00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65537,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0x3f800000u,
     0x41100000u,
     0x00000000u,
     0x00000000u,
     65535,
     0u,
     {elevation_game, 0},
     8220u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40c80000u,
     -1,
     0x3fa00000u,
     0x3f900000u,
     0x41100000u,
     0xc0f80000u,
     29001,
     0u,
     {elevation_game, 0},
     15761u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0xbf800000u,
     0x41b80000u,
     0xc1600000u,
     0x40c00000u,
     65536,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0x3f800000u,
     0x3f800000u,
     0xbf800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     0u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0x3f800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40800000u,
     -1,
     0xbf800000u,
     0x40400000u,
     0xc0a00000u,
     0x40800000u,
     65536,
     0u,
     {elevation_game, 0},
     55239u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x40400000u,
     -1,
     0x3fe66666u,
     0x40800000u,
     0x00000000u,
     0x40400000u,
     32768,
     0u,
     {elevation_game, 0},
     13653u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x3f800000u,
     -1,
     0xbf800000u,
     0x3f800000u,
     0x3f800000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     49152u},
    {{elevation_arc, 0},
     {elevation_vec, 0},
     0x00000000u,
     -1,
     0xbf800000u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     0,
     0u,
     {elevation_game, 0},
     32768u},
};

// End of reference cases ytxjjpvsqj.
// Reference cases, generated: set pvwttqmvhy, 12 cases. Do not edit by hand.
enum FlightBuffer : int8_t {
    flight_shot,
    flight_weapon,
    flight_unit,
    flight_arc,
    flight_game,
    flight_thread,
    flight_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlightCase {
    FlightRef arg_arc{};
    FlightRef arg_shot{};
    FlightRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_vx{};
    int32_t shot_vy{};
    int32_t shot_vz{};
    int16_t shot_roll{};
    int16_t shot_yaw{};
    int16_t shot_pitch{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    FlightRef shot_owner{};
    uint8_t shot_done{};
    uint32_t shot_effect{};
    uint8_t shot_seat{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    int32_t weapon_steps{};
    uint16_t weapon_roll{};
    uint16_t weapon_yaw{};
    uint16_t weapon_pitch{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    uint16_t unit_heading{};
    uint32_t unit_flags{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    FlightRef game_mission{};
    FlightRef world{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlightCase flight_cases[] = {
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     0,
     12,
     0,
     4},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     3,
     4,
     0,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     0,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     12,
     4,
     4,
     3},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     0,
     -1,
     0,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     65536u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     0,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     16,
     4,
     7,
     4},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     0,
     1,
     0,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     0,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     20,
     3,
     11,
     3},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     65536u,
     7,
     2,
     0u,
     1u,
     1u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     23,
     11,
     14,
     5},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     3,
     1u,
     0u,
     0u,
     48u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     34,
     10,
     19,
     4},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     2u,
     0u,
     0u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     44,
     9,
     23,
     3},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     3u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     53,
     9,
     26,
     7},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     2147483647,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     4,
     243u,
     29000u,
     40000u,
     0u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     62,
     15,
     33,
     4},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     0,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     77,
     0,
     37,
     2},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     0,
     0,
     0,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0xbfc00000u,
     1001,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     77,
     6,
     39,
     3},
    {{flight_arc, 0},
     {flight_shot, 0},
     {flight_weapon, 0},
     101,
     420000,
     -200000,
     0,
     0,
     0,
     32767,
     30123,
     -100,
     10u,
     15u,
     {flight_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     0,
     11u,
     {flight_mission, 0},
     {flight_game, 0},
     83,
     3,
     42,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlightChange flight_changes[] = {
    {flight_shot, 4, 0x33},   {flight_shot, 5, 0x08},   {flight_shot, 8, 0xf7},
    {flight_shot, 9, 0x6a},   {flight_shot, 12, 0xc6},  {flight_shot, 13, 0xec},
    {flight_shot, 32, 0x07},  {flight_shot, 33, 0xfd},  {flight_shot, 34, 0xff},
    {flight_shot, 35, 0xff},  {flight_shot, 56, 0xd7},  {flight_shot, 57, 0xe9},
    {flight_shot, 4, 0x68},   {flight_shot, 8, 0xa4},   {flight_shot, 56, 0xc8},
    {flight_shot, 57, 0x25},  {flight_shot, 8, 0x9f},   {flight_shot, 56, 0x00},
    {flight_shot, 57, 0xc0},  {flight_shot, 116, 0x07}, {flight_shot, 8, 0xa1},
    {flight_shot, 56, 0x00},  {flight_shot, 57, 0x40},  {flight_shot, 4, 0x4c},
    {flight_shot, 5, 0x04},   {flight_shot, 8, 0xf0},   {flight_shot, 9, 0x6d},
    {flight_shot, 12, 0xc3},  {flight_shot, 13, 0xef},  {flight_shot, 32, 0x50},
    {flight_shot, 33, 0x05},  {flight_shot, 54, 0xac},  {flight_shot, 56, 0x9d},
    {flight_shot, 116, 0x07}, {flight_shot, 4, 0x1a},   {flight_shot, 5, 0x0c},
    {flight_shot, 8, 0x57},   {flight_shot, 9, 0x7b},   {flight_shot, 12, 0xc9},
    {flight_shot, 13, 0xe9},  {flight_shot, 32, 0x8f},  {flight_shot, 33, 0x02},
    {flight_shot, 52, 0x02},  {flight_shot, 53, 0x80},  {flight_shot, 4, 0x4c},
    {flight_shot, 5, 0x04},   {flight_shot, 8, 0xf0},   {flight_shot, 9, 0x6d},
    {flight_shot, 12, 0xc3},  {flight_shot, 13, 0xef},  {flight_shot, 32, 0x50},
    {flight_shot, 33, 0x05},  {flight_shot, 54, 0xad},  {flight_shot, 4, 0x4c},
    {flight_shot, 5, 0x04},   {flight_shot, 8, 0xf0},   {flight_shot, 9, 0x6d},
    {flight_shot, 12, 0xc3},  {flight_shot, 13, 0xef},  {flight_shot, 32, 0x50},
    {flight_shot, 33, 0x05},  {flight_shot, 56, 0x9f},  {flight_shot, 4, 0x9b},
    {flight_shot, 5, 0x0f},   {flight_shot, 6, 0x00},   {flight_shot, 7, 0x80},
    {flight_shot, 8, 0x50},   {flight_shot, 9, 0x8a},   {flight_shot, 12, 0xcc},
    {flight_shot, 13, 0xe6},  {flight_shot, 32, 0x51},  {flight_shot, 33, 0x05},
    {flight_shot, 52, 0xcb},  {flight_shot, 53, 0x83},  {flight_shot, 54, 0xcb},
    {flight_shot, 55, 0x3a},  {flight_shot, 57, 0x70},  {flight_shot, 8, 0x7d},
    {flight_shot, 9, 0x6e},   {flight_shot, 32, 0xdd},  {flight_shot, 33, 0x05},
    {flight_shot, 56, 0x00},  {flight_shot, 57, 0x40},  {flight_shot, 56, 0x00},
    {flight_shot, 57, 0x00},  {flight_thread, 8, 0x21},
};

enum FlightCalled : uint8_t {
    flight_calls_probe,
    flight_calls_release,
    flight_calls_art,
    flight_calls_advance,
    flight_calls_grid,
    flight_calls_smoke,
    flight_calls_plot,
    flight_calls_sound,
    flight_calls_flash,
    flight_calls_damage,
    flight_calls_thread_data
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlightCall {
    FlightCalled called{};
    uint8_t argument_count{};
    FlightRef arguments[3]{};
    FlightRef result{};
};

inline constexpr FlightCall flight_calls[] = {
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_smoke, 2, {{flight_shot, 4}, {-1, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 1}},
    {flight_calls_release, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_smoke, 2, {{flight_shot, 4}, {-1, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 1}},
    {flight_calls_release, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 2}},
    {flight_calls_plot, 1, {{flight_shot, 4}}, {-1, 0}},
    {flight_calls_release, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_sound, 3, {{-1, 33}, {-1, 4}, {flight_shot, 4}}, {-1, 0}},
    {flight_calls_flash, 3, {{flight_shot, 4}, {-1, 0}, {-1, 59}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
    {flight_calls_thread_data, 0, {}, {flight_thread, 0}},
    {flight_calls_probe, 1, {{flight_shot, 0}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 60}}, {-1, 0}},
    {flight_calls_advance, 1, {{flight_shot, 72}}, {-1, 0}},
};

// End of reference cases pvwttqmvhy.
// Reference cases, generated: set pyztrkwjhz, 50 cases. Do not edit by hand.
enum FootprintBuffer : int8_t { footprint_unit, footprint_vec };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FootprintCase {
    FootprintRef arg_unit{};
    FootprintRef arg_vec{};
    uint32_t unused{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t result{};
};

inline constexpr FootprintCase footprint_cases[] = {
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, -1, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, -1, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 1048576, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, 1048576, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, -1048577, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, -2097153, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 2097152, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, 2097152, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 1, 1, 0, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 0, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, -1, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 0, 999, -1, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 1048576, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 0, 999, 1048576, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, -1048577, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 0, 999, -2097153, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 2097152, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 524287, 0, 524288, 0u, 2, 4, 0, 999, 2097152, 1},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     524287,
     0,
     524288,
     0u,
     2,
     4,
     524287,
     999,
     524288,
     1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 0, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, -1, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 0, 999, -1, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 1048576, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 0, 999, 1048576, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, -1048577, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 0, 999, -2097153, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 2097152, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, 0, 999, 2097152, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, -1, 0, -1048576, 0u, 3, 2, -1, 999, -1048576, 1},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     0,
     999,
     0,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     -1,
     999,
     0,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     0,
     999,
     -1,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     1048576,
     999,
     0,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     0,
     999,
     1048576,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     -1048577,
     999,
     0,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     0,
     999,
     -2097153,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     2097152,
     999,
     0,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     0,
     999,
     2097152,
     0},
    {{footprint_unit, 0},
     {footprint_vec, 0},
     0u,
     2147483647,
     0,
     (-2147483647 - 1),
     0u,
     2,
     1,
     2147483647,
     999,
     (-2147483647 - 1),
     1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, -1, 999, 0, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, -1, 1},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 1048576, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, 1048576, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, -1048577, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, -2097153, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 2097152, 999, 0, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, 2097152, 0},
    {{footprint_unit, 0}, {footprint_vec, 0}, 0u, 0, 0, 0, 0u, 0, 0, 0, 999, 0, 1},
};

// End of reference cases pyztrkwjhz.
// Reference cases, generated: set xqgjmtzpgz, 6 cases. Do not edit by hand.
enum IdleBuffer : int8_t { idle_pool, idle_weapon, idle_behavior, idle_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IdleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IdleCase {
    IdleRef pool_a{};
    IdleRef pool_b{};
    IdleRef pool_c{};
    IdleRef pool_d{};
    uint16_t pool_wait_a{};
    uint16_t pool_wait_b{};
    uint16_t pool_wait_c{};
    uint16_t pool_wait_d{};
    IdleRef weapon_behavior{};
    IdleRef behavior_table{};
    int32_t count{};
    IdleRef pool_base{};
    bool count_written{};
    int32_t count_after{};
    /// Index into idle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr IdleCase idle_cases[] = {
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     0u,
     0u,
     0u,
     0u,
     {idle_behavior, 0},
     {idle_ops, 0},
     -1,
     {idle_pool, 0},
     false,
     0,
     0,
     0},
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     0u,
     0u,
     0u,
     0u,
     {idle_behavior, 0},
     {idle_ops, 0},
     0,
     {idle_pool, 0},
     false,
     0,
     0,
     0},
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     0u,
     1u,
     2u,
     3u,
     {idle_behavior, 0},
     {idle_ops, 0},
     1,
     {idle_pool, 0},
     false,
     0,
     0,
     1},
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     1u,
     0u,
     0u,
     1u,
     {idle_behavior, 0},
     {idle_ops, 0},
     3,
     {idle_pool, 0},
     false,
     0,
     1,
     2},
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     0u,
     65535u,
     256u,
     0u,
     {idle_behavior, 0},
     {idle_ops, 0},
     4,
     {idle_pool, 0},
     false,
     0,
     3,
     2},
    {{idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     {idle_weapon, 0},
     1u,
     1u,
     1u,
     1u,
     {idle_behavior, 0},
     {idle_ops, 0},
     4,
     {idle_pool, 0},
     false,
     0,
     5,
     0},
};

enum IdleCalled : uint8_t { idle_calls_step };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IdleCall {
    IdleCalled called{};
    uint8_t argument_count{};
    IdleRef arguments[2]{};
    IdleRef result{};
};

inline constexpr IdleCall idle_calls[] = {
    {idle_calls_step, 2, {{idle_behavior, 0}, {idle_pool, 0}}, {-1, 0}},
    {idle_calls_step, 2, {{idle_behavior, 0}, {idle_pool, 220}}, {-1, 0}},
    {idle_calls_step, 2, {{idle_behavior, 0}, {idle_pool, 440}}, {-1, 0}},
    {idle_calls_step, 2, {{idle_behavior, 0}, {idle_pool, 0}}, {-1, 0}},
    {idle_calls_step, 2, {{idle_behavior, 0}, {idle_pool, 660}}, {-1, 0}},
};

// End of reference cases xqgjmtzpgz.
// Reference cases, generated: set xkzhqqzynm, 6 cases. Do not edit by hand.
enum LaunchBuffer : int8_t {
    launch_side,
    launch_defn,
    launch_machine,
    launch_unit,
    launch_slot,
    launch_weapon,
    launch_shot,
    launch_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LaunchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LaunchCase {
    LaunchRef arg_shot{};
    LaunchRef arg_unit{};
    LaunchRef arg_slot{};
    uint32_t side_nimbus{};
    LaunchRef defn_side{};
    uint16_t unit_heading{};
    LaunchRef unit_defn{};
    LaunchRef unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    LaunchRef slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    LaunchRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    LaunchRef shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    LaunchRef world{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LaunchCase launch_cases[] = {
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     777u,
     {launch_side, 0},
     0u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     0u,
     0u,
     252u,
     40,
     0u,
     65536u,
     2,
     9,
     0u,
     98u,
     1,
     0u,
     0u,
     {launch_weapon, 0},
     -34001,
     200000,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     55u,
     {launch_game, 0},
     0,
     15,
     0,
     1},
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     777u,
     {launch_side, 0},
     2731u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     8192u,
     4096u,
     253u,
     111,
     262144u,
     123456u,
     3,
     9,
     97u,
     98u,
     5,
     42u,
     0u,
     {launch_weapon, 0},
     -34001,
     -800000,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     55u,
     {launch_game, 0},
     15,
     23,
     1,
     3},
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     0u,
     {launch_side, 0},
     32768u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     32768u,
     16384u,
     254u,
     555,
     262144u,
     65536u,
     1,
     9,
     97u,
     98u,
     6,
     0u,
     44u,
     {launch_weapon, 0},
     -34001,
     700000,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     55u,
     {launch_game, 0},
     38,
     16,
     4,
     3},
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     777u,
     {launch_side, 0},
     65000u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     60000u,
     60000u,
     255u,
     25000,
     1u,
     234567u,
     1,
     9,
     97u,
     0u,
     4,
     42u,
     44u,
     {launch_weapon, 0},
     -34001,
     199990,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     55u,
     {launch_game, 0},
     54,
     27,
     7,
     4},
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     777u,
     {launch_side, 0},
     9876u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     789u,
     32768u,
     252u,
     83,
     262145u,
     98304u,
     5,
     9,
     97u,
     98u,
     4,
     0u,
     0u,
     {launch_weapon, 0},
     -34001,
     1200000,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     4294967295u,
     {launch_game, 0},
     81,
     27,
     11,
     2},
    {{launch_shot, 0},
     {launch_unit, 0},
     {launch_slot, 0},
     0u,
     {launch_side, 0},
     0u,
     {launch_defn, 0},
     {launch_machine, 0},
     101,
     200000,
     303,
     {launch_weapon, 0},
     0u,
     8192u,
     253u,
     17,
     0u,
     32768u,
     2,
     9,
     97u,
     98u,
     -1,
     42u,
     0u,
     {launch_weapon, 0},
     -34001,
     2147483647,
     80134,
     1234567u,
     {5, 6, 7},
     {launch_side, 0},
     12345,
     55u,
     {launch_game, 0},
     108,
     19,
     13,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LaunchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LaunchChange launch_changes[] = {
    {launch_shot, 4, 0x65},   {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},
    {launch_shot, 10, 0x03},  {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},
    {launch_shot, 38, 0x01},  {launch_shot, 52, 0x00},  {launch_shot, 54, 0x00},
    {launch_shot, 56, 0x00},  {launch_shot, 84, 0xa8},  {launch_shot, 116, 0x37},
    {launch_shot, 147, 0x00}, {launch_shot, 148, 0x00}, {launch_shot, 149, 0x00},
    {launch_shot, 4, 0x65},   {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},
    {launch_shot, 10, 0x03},  {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},
    {launch_shot, 28, 0xee},  {launch_shot, 29, 0x80},  {launch_shot, 30, 0x01},
    {launch_shot, 32, 0x8d},  {launch_shot, 33, 0xb8},  {launch_shot, 36, 0x56},
    {launch_shot, 37, 0xe0},  {launch_shot, 52, 0x00},  {launch_shot, 54, 0xab},
    {launch_shot, 55, 0x2a},  {launch_shot, 56, 0x00},  {launch_shot, 57, 0x10},
    {launch_shot, 84, 0xa8},  {launch_shot, 116, 0x37}, {launch_shot, 147, 0x62},
    {launch_shot, 148, 0x00}, {launch_shot, 149, 0x00}, {launch_shot, 4, 0x65},
    {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},   {launch_shot, 10, 0x03},
    {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},  {launch_shot, 34, 0x01},
    {launch_shot, 52, 0x00},  {launch_shot, 54, 0x00},  {launch_shot, 56, 0x00},
    {launch_shot, 57, 0x40},  {launch_shot, 84, 0xa8},  {launch_shot, 116, 0x37},
    {launch_shot, 147, 0x61}, {launch_shot, 148, 0x00}, {launch_shot, 149, 0x00},
    {launch_shot, 4, 0x65},   {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},
    {launch_shot, 10, 0x03},  {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},
    {launch_shot, 28, 0x31},  {launch_shot, 29, 0x48},  {launch_shot, 30, 0xfe},
    {launch_shot, 31, 0xff},  {launch_shot, 32, 0x9e},  {launch_shot, 33, 0x32},
    {launch_shot, 34, 0xfe},  {launch_shot, 35, 0xff},  {launch_shot, 36, 0x37},
    {launch_shot, 37, 0x92},  {launch_shot, 38, 0x02},  {launch_shot, 52, 0x00},
    {launch_shot, 54, 0x48},  {launch_shot, 55, 0xe8},  {launch_shot, 56, 0x60},
    {launch_shot, 57, 0xea},  {launch_shot, 84, 0xa8},  {launch_shot, 116, 0x37},
    {launch_shot, 147, 0x61}, {launch_shot, 148, 0x00}, {launch_shot, 149, 0x00},
    {launch_shot, 4, 0x65},   {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},
    {launch_shot, 10, 0x03},  {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},
    {launch_shot, 28, 0x18},  {launch_shot, 29, 0xb9},  {launch_shot, 30, 0xfe},
    {launch_shot, 31, 0xff},  {launch_shot, 36, 0x94},  {launch_shot, 37, 0x36},
    {launch_shot, 38, 0xff},  {launch_shot, 39, 0xff},  {launch_shot, 52, 0x00},
    {launch_shot, 54, 0xa9},  {launch_shot, 55, 0x29},  {launch_shot, 56, 0x00},
    {launch_shot, 57, 0x80},  {launch_shot, 84, 0xa8},  {launch_shot, 116, 0xff},
    {launch_shot, 117, 0xff}, {launch_shot, 118, 0xff}, {launch_shot, 119, 0xff},
    {launch_shot, 147, 0x62}, {launch_shot, 148, 0x00}, {launch_shot, 149, 0x00},
    {launch_shot, 4, 0x65},   {launch_shot, 8, 0x40},   {launch_shot, 9, 0x0d},
    {launch_shot, 10, 0x03},  {launch_shot, 12, 0x2f},  {launch_shot, 13, 0x01},
    {launch_shot, 32, 0x84},  {launch_shot, 33, 0x5a},  {launch_shot, 36, 0x84},
    {launch_shot, 37, 0x5a},  {launch_shot, 52, 0x00},  {launch_shot, 54, 0x00},
    {launch_shot, 56, 0x00},  {launch_shot, 57, 0x20},  {launch_shot, 84, 0xa8},
    {launch_shot, 116, 0x37}, {launch_shot, 147, 0x62}, {launch_shot, 148, 0x00},
    {launch_shot, 149, 0x00},
};

enum LaunchCalled : uint8_t { launch_calls_query, launch_calls_level, launch_calls_art };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LaunchCall {
    LaunchCalled called{};
    uint8_t argument_count{};
    LaunchRef arguments[4]{};
    LaunchRef result{};
};

inline constexpr LaunchCall launch_calls[] = {
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 1}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_level, 1, {{launch_unit, 0}}, {-1, 5}},
    {launch_calls_art, 3, {{launch_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 2}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_level, 1, {{launch_unit, 0}}, {-1, 5}},
    {launch_calls_art, 3, {{launch_shot, 72}, {-1, 44}, {-1, 0}}, {-1, 0}},
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 3}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_level, 1, {{launch_unit, 0}}, {-1, 5}},
    {launch_calls_art, 3, {{launch_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
    {launch_calls_art, 3, {{launch_shot, 72}, {-1, 44}, {-1, 0}}, {-1, 0}},
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 4294967040}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_level, 1, {{launch_unit, 0}}, {-1, 5}},
    {launch_calls_query,
     4,
     {{launch_unit, 0}, {launch_shot, 4}, {-1, 1}, {-1, 4294967295}},
     {-1, 0}},
    {launch_calls_level, 1, {{launch_unit, 0}}, {-1, 5}},
    {launch_calls_art, 3, {{launch_shot, 60}, {-1, 42}, {-1, 0}}, {-1, 0}},
};

// End of reference cases xkzhqqzynm.
// Reference cases, generated: set xjphhgjyhg, 13 cases. Do not edit by hand.
enum PointRangeBuffer : int8_t {
    point_range_arc,
    point_range_unit,
    point_range_vec,
    point_range_weapon,
    point_range_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointRangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PointRangeCase {
    PointRangeRef arg_arc{};
    PointRangeRef arg_unit{};
    PointRangeRef arg_vec{};
    PointRangeRef arg_weapon{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    PointRangeRef world{};
    int32_t result{};
};

inline constexpr PointRangeCase point_range_cases[] = {
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     -65536,
     131072,
     0,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     0},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     5,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     4,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     0},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     0,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     10,
     16384u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     10,
     32768u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     10,
     16384u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     655360,
     -65536,
     131072,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     655360,
     0,
     131072,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     0},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     720896,
     -65536,
     131072,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     0},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     -131072,
     720896,
     10,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     1},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     65536,
     655360,
     9,
     0u,
     65536u,
     3,
     65536,
     0u,
     {point_range_game, 0},
     0},
    {{point_range_arc, 0},
     {point_range_unit, 0},
     {point_range_vec, 0},
     {point_range_weapon, 0},
     0,
     0x3f800000u,
     2147483647,
     0,
     0,
     0u,
     0,
     0,
     (-2147483647 - 1),
     0,
     0,
     1,
     0u,
     2147516416u,
     2,
     65536,
     0u,
     {point_range_game, 0},
     1},
};

// End of reference cases xjphhgjyhg.
// Reference cases, generated: set nygwwysvvs, 3 cases. Do not edit by hand.
enum StrikeBuffer : int8_t { strike_shot, strike_weapon, strike_game, strike_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StrikeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StrikeCase {
    StrikeRef arg_shot{};
    StrikeRef shot_weapon{};
    uint8_t shot_seat{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    StrikeRef game_mission{};
    StrikeRef world{};
    /// Index into strike_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StrikeCase strike_cases[] = {
    {{strike_shot, 0},
     {strike_weapon, 0},
     10u,
     33u,
     59,
     4294967295u,
     0,
     {strike_mission, 0},
     {strike_game, 0},
     0,
     2},
    {{strike_shot, 0},
     {strike_weapon, 0},
     10u,
     33u,
     59,
     4294967295u,
     0,
     {strike_mission, 0},
     {strike_game, 0},
     2,
     2},
    {{strike_shot, 0},
     {strike_weapon, 0},
     10u,
     33u,
     59,
     4294967295u,
     0,
     {strike_mission, 0},
     {strike_game, 0},
     4,
     6},
};

enum StrikeCalled : uint8_t {
    strike_calls_probe,
    strike_calls_release,
    strike_calls_plot,
    strike_calls_sound,
    strike_calls_flash,
    strike_calls_damage
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StrikeCall {
    StrikeCalled called{};
    uint8_t argument_count{};
    StrikeRef arguments[3]{};
    StrikeRef result{};
};

inline constexpr StrikeCall strike_calls[] = {
    {strike_calls_probe, 1, {{strike_shot, 0}}, {-1, 0}},
    {strike_calls_release, 1, {{strike_shot, 0}}, {-1, 0}},
    {strike_calls_probe, 1, {{strike_shot, 0}}, {-1, 1}},
    {strike_calls_release, 1, {{strike_shot, 0}}, {-1, 0}},
    {strike_calls_probe, 1, {{strike_shot, 0}}, {-1, 2}},
    {strike_calls_plot, 1, {{strike_shot, 4}}, {-1, 0}},
    {strike_calls_release, 1, {{strike_shot, 0}}, {-1, 0}},
    {strike_calls_sound, 3, {{-1, 33}, {-1, 4}, {strike_shot, 4}}, {-1, 0}},
    {strike_calls_flash, 3, {{strike_shot, 4}, {-1, 0}, {-1, 59}}, {-1, 0}},
    {strike_calls_release, 1, {{strike_shot, 0}}, {-1, 0}},
};

// End of reference cases nygwwysvvs.
// Reference cases, generated: set rvmrtrjgxt, 6 cases. Do not edit by hand.
enum TimedBuffer : int8_t {
    timed_side,
    timed_defn,
    timed_machine,
    timed_unit,
    timed_slot,
    timed_weapon,
    timed_shot,
    timed_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TimedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TimedCase {
    TimedRef arg_shot{};
    TimedRef arg_unit{};
    TimedRef arg_slot{};
    uint32_t side_nimbus{};
    TimedRef defn_side{};
    uint16_t unit_heading{};
    TimedRef unit_defn{};
    TimedRef unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    TimedRef slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    TimedRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    TimedRef shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    TimedRef world{};
    /// Index into timed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into timed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TimedCase timed_cases[] = {
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     777u,
     {timed_side, 0},
     0u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     0u,
     0u,
     252u,
     40,
     0u,
     65536u,
     2,
     9,
     0u,
     98u,
     1,
     0u,
     0u,
     {timed_weapon, 0},
     -34001,
     200000,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     55u,
     {timed_game, 0},
     0,
     17,
     0,
     1},
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     777u,
     {timed_side, 0},
     2731u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     8192u,
     4096u,
     253u,
     111,
     262144u,
     123456u,
     3,
     9,
     97u,
     98u,
     5,
     42u,
     0u,
     {timed_weapon, 0},
     -34001,
     -800000,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     55u,
     {timed_game, 0},
     17,
     27,
     1,
     3},
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     0u,
     {timed_side, 0},
     32768u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     32768u,
     16384u,
     254u,
     555,
     262144u,
     65536u,
     1,
     9,
     97u,
     98u,
     6,
     0u,
     44u,
     {timed_weapon, 0},
     -34001,
     700000,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     55u,
     {timed_game, 0},
     44,
     21,
     4,
     2},
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     777u,
     {timed_side, 0},
     65000u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     60000u,
     60000u,
     255u,
     25000,
     1u,
     234567u,
     1,
     9,
     97u,
     0u,
     4,
     42u,
     44u,
     {timed_weapon, 0},
     -34001,
     199990,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     55u,
     {timed_game, 0},
     65,
     29,
     6,
     2},
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     777u,
     {timed_side, 0},
     9876u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     789u,
     32768u,
     252u,
     83,
     262145u,
     98304u,
     5,
     9,
     97u,
     98u,
     4,
     0u,
     0u,
     {timed_weapon, 0},
     -34001,
     1200000,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     4294967295u,
     {timed_game, 0},
     94,
     30,
     8,
     3},
    {{timed_shot, 0},
     {timed_unit, 0},
     {timed_slot, 0},
     0u,
     {timed_side, 0},
     0u,
     {timed_defn, 0},
     {timed_machine, 0},
     101,
     200000,
     303,
     {timed_weapon, 0},
     0u,
     8192u,
     253u,
     17,
     0u,
     32768u,
     2,
     9,
     97u,
     98u,
     -1,
     42u,
     0u,
     {timed_weapon, 0},
     -34001,
     2147483647,
     80134,
     1234567u,
     {5, 6, 7},
     {timed_side, 0},
     12345,
     55u,
     {timed_game, 0},
     124,
     23,
     11,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TimedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TimedChange timed_changes[] = {
    {timed_shot, 4, 0x65},   {timed_shot, 8, 0x40},   {timed_shot, 9, 0x0d},
    {timed_shot, 10, 0x03},  {timed_shot, 12, 0x2f},  {timed_shot, 13, 0x01},
    {timed_shot, 38, 0x01},  {timed_shot, 52, 0x00},  {timed_shot, 54, 0x00},
    {timed_shot, 56, 0x00},  {timed_shot, 84, 0xa8},  {timed_shot, 96, 0x38},
    {timed_shot, 112, 0x4d}, {timed_shot, 116, 0x37}, {timed_shot, 147, 0x00},
    {timed_shot, 148, 0x00}, {timed_shot, 149, 0x00}, {timed_shot, 4, 0x65},
    {timed_shot, 8, 0x40},   {timed_shot, 9, 0x0d},   {timed_shot, 10, 0x03},
    {timed_shot, 12, 0x2f},  {timed_shot, 13, 0x01},  {timed_shot, 28, 0xee},
    {timed_shot, 29, 0x80},  {timed_shot, 30, 0x01},  {timed_shot, 32, 0x73},
    {timed_shot, 33, 0x47},  {timed_shot, 34, 0xff},  {timed_shot, 35, 0xff},
    {timed_shot, 36, 0x56},  {timed_shot, 37, 0xe0},  {timed_shot, 52, 0x00},
    {timed_shot, 54, 0x00},  {timed_shot, 55, 0x20},  {timed_shot, 56, 0x00},
    {timed_shot, 57, 0xf0},  {timed_shot, 84, 0xa8},  {timed_shot, 96, 0x41},
    {timed_shot, 112, 0x57}, {timed_shot, 116, 0x37}, {timed_shot, 147, 0x62},
    {timed_shot, 148, 0x00}, {timed_shot, 149, 0x00}, {timed_shot, 4, 0x65},
    {timed_shot, 8, 0x40},   {timed_shot, 9, 0x0d},   {timed_shot, 10, 0x03},
    {timed_shot, 12, 0x2f},  {timed_shot, 13, 0x01},  {timed_shot, 34, 0xff},
    {timed_shot, 35, 0xff},  {timed_shot, 52, 0x00},  {timed_shot, 54, 0x00},
    {timed_shot, 55, 0x80},  {timed_shot, 56, 0x00},  {timed_shot, 57, 0xc0},
    {timed_shot, 84, 0xa8},  {timed_shot, 96, 0x38},  {timed_shot, 112, 0x64},
    {timed_shot, 113, 0x02}, {timed_shot, 116, 0x37}, {timed_shot, 147, 0x61},
    {timed_shot, 148, 0x00}, {timed_shot, 149, 0x00}, {timed_shot, 4, 0x65},
    {timed_shot, 8, 0x40},   {timed_shot, 9, 0x0d},   {timed_shot, 10, 0x03},
    {timed_shot, 12, 0x2f},  {timed_shot, 13, 0x01},  {timed_shot, 28, 0x31},
    {timed_shot, 29, 0x48},  {timed_shot, 30, 0xfe},  {timed_shot, 31, 0xff},
    {timed_shot, 32, 0x62},  {timed_shot, 33, 0xcd},  {timed_shot, 34, 0x01},
    {timed_shot, 36, 0x37},  {timed_shot, 37, 0x92},  {timed_shot, 38, 0x02},
    {timed_shot, 52, 0x00},  {timed_shot, 54, 0x60},  {timed_shot, 55, 0xea},
    {timed_shot, 56, 0xa0},  {timed_shot, 57, 0x15},  {timed_shot, 84, 0xa8},
    {timed_shot, 96, 0x38},  {timed_shot, 112, 0xac}, {timed_shot, 113, 0x08},
    {timed_shot, 116, 0x37}, {timed_shot, 147, 0x61}, {timed_shot, 148, 0x00},
    {timed_shot, 149, 0x00}, {timed_shot, 4, 0x65},   {timed_shot, 8, 0x40},
    {timed_shot, 9, 0x0d},   {timed_shot, 10, 0x03},  {timed_shot, 12, 0x2f},
    {timed_shot, 13, 0x01},  {timed_shot, 28, 0x18},  {timed_shot, 29, 0xb9},
    {timed_shot, 30, 0xfe},  {timed_shot, 31, 0xff},  {timed_shot, 36, 0x94},
    {timed_shot, 37, 0x36},  {timed_shot, 38, 0xff},  {timed_shot, 39, 0xff},
    {timed_shot, 52, 0x00},  {timed_shot, 54, 0x15},  {timed_shot, 55, 0x03},
    {timed_shot, 56, 0x00},  {timed_shot, 57, 0x80},  {timed_shot, 84, 0xa8},
    {timed_shot, 96, 0x09},  {timed_shot, 112, 0x21}, {timed_shot, 113, 0x22},
    {timed_shot, 116, 0xff}, {timed_shot, 117, 0xff}, {timed_shot, 118, 0xff},
    {timed_shot, 119, 0xff}, {timed_shot, 147, 0x62}, {timed_shot, 148, 0x00},
    {timed_shot, 149, 0x00}, {timed_shot, 4, 0x65},   {timed_shot, 8, 0x40},
    {timed_shot, 9, 0x0d},   {timed_shot, 10, 0x03},  {timed_shot, 12, 0x2f},
    {timed_shot, 13, 0x01},  {timed_shot, 32, 0x7c},  {timed_shot, 33, 0xa5},
    {timed_shot, 34, 0xff},  {timed_shot, 35, 0xff},  {timed_shot, 36, 0x84},
    {timed_shot, 37, 0x5a},  {timed_shot, 52, 0x00},  {timed_shot, 54, 0x00},
    {timed_shot, 56, 0x00},  {timed_shot, 57, 0xe0},  {timed_shot, 84, 0xa8},
    {timed_shot, 96, 0x38},  {timed_shot, 112, 0x51}, {timed_shot, 116, 0x37},
    {timed_shot, 147, 0x62}, {timed_shot, 148, 0x00}, {timed_shot, 149, 0x00},
};

enum TimedCalled : uint8_t { timed_calls_query, timed_calls_level, timed_calls_art };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TimedCall {
    TimedCalled called{};
    uint8_t argument_count{};
    TimedRef arguments[4]{};
    TimedRef result{};
};

inline constexpr TimedCall timed_calls[] = {
    {timed_calls_query, 4, {{timed_unit, 0}, {timed_shot, 4}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {timed_calls_query, 4, {{timed_unit, 0}, {timed_shot, 4}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {timed_calls_level, 1, {{timed_unit, 0}}, {-1, 5}},
    {timed_calls_art, 3, {{timed_machine, 420}, {-1, 777}, {-1, 0}}, {-1, 0}},
    {timed_calls_query, 4, {{timed_unit, 0}, {timed_shot, 4}, {-1, 2}, {-1, 4294967295}}, {-1, 0}},
    {timed_calls_level, 1, {{timed_unit, 0}}, {-1, 5}},
    {timed_calls_query, 4, {{timed_unit, 0}, {timed_shot, 4}, {-1, 3}, {-1, 4294967295}}, {-1, 0}},
    {timed_calls_level, 1, {{timed_unit, 0}}, {-1, 5}},
    {timed_calls_query,
     4,
     {{timed_unit, 0}, {timed_shot, 4}, {-1, 4294967040}, {-1, 4294967295}},
     {-1, 0}},
    {timed_calls_level, 1, {{timed_unit, 0}}, {-1, 5}},
    {timed_calls_art, 3, {{timed_machine, 420}, {-1, 777}, {-1, 0}}, {-1, 0}},
    {timed_calls_query, 4, {{timed_unit, 0}, {timed_shot, 4}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {timed_calls_level, 1, {{timed_unit, 0}}, {-1, 5}},
};

// End of reference cases rvmrtrjgxt.
// Reference cases, generated: set zkrjstpzwj, 26 cases. Do not edit by hand.
enum TurnBuffer : int8_t { turn_shot, turn_weapon, turn_unit, turn_arc, turn_game, turn_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TurnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TurnCase {
    TurnRef arg_arc{};
    TurnRef arg_shot{};
    TurnRef shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_vx{};
    int32_t shot_vy{};
    int32_t shot_vz{};
    int16_t shot_roll{};
    int16_t shot_yaw{};
    int16_t shot_pitch{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    TurnRef shot_owner{};
    uint8_t shot_done{};
    uint32_t shot_effect{};
    uint8_t shot_seat{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    int32_t weapon_steps{};
    uint16_t weapon_roll{};
    uint16_t weapon_yaw{};
    uint16_t weapon_pitch{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    uint16_t unit_heading{};
    uint32_t unit_flags{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    TurnRef game_mission{};
    TurnRef world{};
    /// Index into turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TurnCase turn_cases[] = {
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     0u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     0,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16781312u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     1,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     2,
     0},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     0u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     2,
     0},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777217u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     2,
     0},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     0u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16785408u,
     0,
     0x3fa00000u,
     6789,
     9u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     2,
     0},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     0u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     2,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16781312u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     0,
     3,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     0,
     3,
     4,
     2},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     0u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     3,
     3,
     6,
     0},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777217u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     6,
     3,
     6,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     5u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     0u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16785408u,
     0,
     0x3fa00000u,
     6789,
     10u,
     {turn_mission, 0},
     {turn_game, 0},
     9,
     3,
     7,
     1},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     10u,
     10u,
     65536u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     12,
     7,
     8,
     6},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     1u,
     0u,
     10u,
     65536u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     19,
     1,
     14,
     4},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     2147483647,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     12u,
     10u,
     0u,
     7,
     2,
     2u,
     3u,
     4u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     0u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     20,
     12,
     18,
     5},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     12u,
     {turn_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     0u,
     0u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     32,
     6,
     23,
     2},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     11u,
     {turn_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     0,
     25,
     3},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     10u,
     {turn_unit, 0},
     0u,
     13u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     0,
     28,
     4},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     10u,
     {turn_unit, 0},
     0u,
     13u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     0,
     32,
     3},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     1u,
     0u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     0,
     35,
     3},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     2u,
     11u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     0,
     38,
     3},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     8u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     38,
     7,
     41,
     7},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     1,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     45,
     7,
     48,
     6},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     0u,
     10u,
     0u,
     7,
     0,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     11u,
     {turn_mission, 0},
     {turn_game, 0},
     52,
     0,
     54,
     2},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     101,
     420000,
     -200000,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     0u,
     12u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     4294967295u,
     {turn_mission, 0},
     {turn_game, 0},
     52,
     0,
     56,
     4},
    {{turn_arc, 0},
     {turn_shot, 0},
     {turn_weapon, 0},
     1100,
     423481,
     -200765,
     999,
     3481,
     -765,
     32767,
     30123,
     -100,
     10u,
     15u,
     {turn_unit, 0},
     1u,
     8u,
     10u,
     0u,
     7,
     2,
     0u,
     0u,
     0u,
     48u,
     47u,
     33u,
     59,
     4294967295u,
     0,
     9456u,
     16777216u,
     0,
     0x3fa00000u,
     6789,
     12u,
     {turn_mission, 0},
     {turn_game, 0},
     52,
     0,
     60,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TurnChange turn_changes[] = {
    {turn_shot, 54, 0x9b},  {turn_shot, 55, 0x9a},  {turn_shot, 151, 0x00}, {turn_shot, 54, 0x9b},
    {turn_shot, 55, 0x9a},  {turn_shot, 151, 0x00}, {turn_shot, 54, 0x9b},  {turn_shot, 55, 0x9a},
    {turn_shot, 151, 0x00}, {turn_shot, 54, 0x9b},  {turn_shot, 55, 0x9a},  {turn_shot, 151, 0x00},
    {turn_shot, 4, 0x33},   {turn_shot, 5, 0x08},   {turn_shot, 8, 0xd2},   {turn_shot, 9, 0x83},
    {turn_shot, 12, 0xc6},  {turn_shot, 13, 0xec},  {turn_shot, 116, 0x07}, {turn_shot, 116, 0x07},
    {turn_shot, 4, 0xcd},   {turn_shot, 5, 0x07},   {turn_shot, 6, 0x00},   {turn_shot, 7, 0x80},
    {turn_shot, 8, 0xd2},   {turn_shot, 9, 0x83},   {turn_shot, 12, 0xc6},  {turn_shot, 13, 0xec},
    {turn_shot, 52, 0x03},  {turn_shot, 53, 0x80},  {turn_shot, 54, 0xb1},  {turn_shot, 56, 0xa4},
    {turn_shot, 4, 0x33},   {turn_shot, 5, 0x08},   {turn_shot, 8, 0xd2},   {turn_shot, 9, 0x83},
    {turn_shot, 12, 0xc6},  {turn_shot, 13, 0xec},  {turn_shot, 4, 0x4c},   {turn_shot, 5, 0x04},
    {turn_shot, 8, 0x39},   {turn_shot, 9, 0x76},   {turn_shot, 12, 0xc3},  {turn_shot, 13, 0xef},
    {turn_shot, 151, 0x01}, {turn_shot, 4, 0x4c},   {turn_shot, 5, 0x04},   {turn_shot, 8, 0x39},
    {turn_shot, 9, 0x76},   {turn_shot, 12, 0xc3},  {turn_shot, 13, 0xef},  {turn_shot, 151, 0x01},
};

enum TurnCalled : uint8_t {
    turn_calls_probe,
    turn_calls_release,
    turn_calls_art,
    turn_calls_advance,
    turn_calls_grid,
    turn_calls_smoke,
    turn_calls_plot,
    turn_calls_sound,
    turn_calls_flash,
    turn_calls_damage
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TurnCall {
    TurnCalled called{};
    uint8_t argument_count{};
    TurnRef arguments[3]{};
    TurnRef result{};
};

inline constexpr TurnCall turn_calls[] = {
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_art, 3, {{turn_shot, 60}, {-1, 48}, {-1, 0}}, {-1, 0}},
    {turn_calls_art, 3, {{turn_shot, 72}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {turn_calls_art, 3, {{turn_shot, 60}, {-1, 48}, {-1, 0}}, {-1, 0}},
    {turn_calls_art, 3, {{turn_shot, 72}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_smoke, 2, {{turn_shot, 4}, {-1, 0}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 10}, {-1, 1}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_smoke, 2, {{turn_shot, 4}, {-1, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 12}, {-1, 1}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 1}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 1}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 13}, {-1, 0}}, {-1, 256}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 13}, {-1, 0}}, {-1, 257}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 11}, {-1, 0}}, {-1, 1}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 8}, {-1, 1}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 2}},
    {turn_calls_plot, 1, {{turn_shot, 4}}, {-1, 0}},
    {turn_calls_sound, 3, {{-1, 33}, {-1, 4}, {turn_shot, 4}}, {-1, 0}},
    {turn_calls_flash, 3, {{turn_shot, 4}, {-1, 0}, {-1, 59}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_probe, 1, {{turn_shot, 0}}, {-1, 2}},
    {turn_calls_plot, 1, {{turn_shot, 4}}, {-1, 0}},
    {turn_calls_sound, 3, {{-1, 33}, {-1, 4}, {turn_shot, 4}}, {-1, 0}},
    {turn_calls_flash, 3, {{turn_shot, 4}, {-1, 0}, {-1, 59}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 12}, {-1, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 60}}, {-1, 0}},
    {turn_calls_advance, 1, {{turn_shot, 72}}, {-1, 0}},
    {turn_calls_grid, 2, {{-1, 8}, {-1, 0}}, {-1, 0}},
    {turn_calls_release, 1, {{turn_shot, 0}}, {-1, 0}},
};

// End of reference cases zkrjstpzwj.
// Reference cases, generated: set pgwskrmsts, 13 cases. Do not edit by hand.
enum UnitRangeBuffer : int8_t {
    unit_range_arc,
    unit_range_unit,
    unit_range_target,
    unit_range_weapon,
    unit_range_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitRangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitRangeCase {
    UnitRangeRef arg_arc{};
    UnitRangeRef arg_unit{};
    UnitRangeRef arg_target{};
    UnitRangeRef arg_weapon{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    UnitRangeRef world{};
    int32_t result{};
};

inline constexpr UnitRangeCase unit_range_cases[] = {
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     -65536,
     131072,
     0u,
     0,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     0u,
     5,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     1},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     0u,
     4,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     0u,
     0,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     1},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     0u,
     10,
     16384u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     2u,
     10,
     32768u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     262144,
     -65536,
     393216,
     2u,
     10,
     16384u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     1},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     655360,
     -65536,
     131072,
     0u,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     1},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     655360,
     0,
     131072,
     0u,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     720896,
     -65536,
     131072,
     0u,
     100,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     -131072,
     720896,
     0u,
     10,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     1},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     65536,
     -65536,
     131072,
     0u,
     0,
     0,
     65536,
     65536,
     655360,
     0u,
     9,
     0u,
     65536u,
     3,
     65536,
     0u,
     {unit_range_game, 0},
     0},
    {{unit_range_arc, 0},
     {unit_range_unit, 0},
     {unit_range_target, 0},
     {unit_range_weapon, 0},
     0,
     0x3f800000u,
     2147483647,
     0,
     0,
     0u,
     0,
     0,
     (-2147483647 - 1),
     0,
     0,
     0u,
     1,
     0u,
     2147516416u,
     2,
     65536,
     0u,
     {unit_range_game, 0},
     1},
};
// End of reference cases pgwskrmsts.

template <class Record, class Sample, class Change>
void check_bytes(
    Record before, const Record& actual, const Sample& row, const Change* changes, int buffer
) {
    auto bytes = std::as_writable_bytes(std::span{&before, 1});
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        // A stationary shot also sets a math error in thread storage.
        // Only the pitch belongs to the match.
        if constexpr (std::is_same_v<Sample, FlightCase>) {
            if (change.buffer == flight_thread)
                continue;
        }
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < bytes.size());
        bytes[change.offset] = std::byte{change.value};
    }
    const auto after = std::as_bytes(std::span{&actual, 1});
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] != after[i])
            std::fprintf(
                stderr,
                "case at change %u, byte %zu expected %u got %u\n",
                row.first_change,
                i,
                std::to_integer<unsigned>(bytes[i]),
                std::to_integer<unsigned>(after[i])
            );
        OA_CHECK(bytes[i] == after[i]);
    }
}

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    ShotPool pool{};
    KingdomsWeapon weapons[2]{};
    KingdomsUnitDef definitions[2]{};
    KingdomsUnit unit{};
    KingdomsFeature feature{};
    KingdomsSide sides[2]{};
    LaunchSide bindings[2]{{&sides[0], 37}, {&sides[1], 91}};
    ShotEnv env{};
    FlightHooks hooks{};
    LaunchSite site{};
    KingdomsShot& shot = pool.shots[0];
    KingdomsWeapon& weapon = weapons[1];

    Fixture() {
        env.game = game.get();
        env.pool = &pool;
        env.weapons = {weapons, 2};
        env.definitions = {definitions, 2};
        env.units = {&unit, &unit};
        env.features = &feature;
        unit.def = 1;
        shot.weapon = 1;
        definitions[1].side = 1;
        site.sides = bindings;
    }

    template <class Case>
    void set_unit(const Case& row) {
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        unit.heading = row.unit_heading;
    }

    template <class Case>
    void set_weapon(const Case& row) {
        weapon.velocity_step = row.weapon_speed;
        weapon.velocity_divisor = row.weapon_steps;
        weapon.flags = row.weapon_flags;
        weapon.range = row.weapon_reach;
        game->gravity = row.game_gravity;
    }
};

KingdomsBallisticBehavior arc_of(const auto& row) {
    return {0, row.arc_lob, std::bit_cast<float>(row.arc_factor)};
}

map::CellPoint point_of(const auto& row) {
    return {row.vec_x, row.vec_y, row.vec_z};
}

void check_ranges() {
    Fixture f;
    for (const auto& row : footprint_cases) {
        f.set_unit(row);
        f.unit.footprint_x = row.unit_width;
        f.unit.footprint_z = row.unit_depth;
        OA_CHECK(sim_point_in_footprint(f.unit, point_of(row)) == row.result);
    }
    for (const auto& row : elevation_cases) {
        f.game->gravity = row.game_gravity;
        const oa::base::geometry::Vec3f delta{
            std::bit_cast<float>(row.vec_x),
            std::bit_cast<float>(row.vec_y),
            std::bit_cast<float>(row.vec_z)
        };
        OA_CHECK(
            sim_ballistic_elevation(arc_of(row), delta, std::bit_cast<float>(row.speed), *f.game) ==
            row.result
        );
    }
    for (const auto& row : point_range_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        OA_CHECK(
            sim_ballistic_point_in_range(arc_of(row), f.unit, point_of(row), f.weapon, *f.game) ==
            row.result
        );
    }
    for (const auto& row : unit_range_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        KingdomsUnit target{};
        target.pos_x = row.target_x;
        target.pos_y = row.target_y;
        target.pos_z = row.target_z;
        target.flags = row.target_flags;
        OA_CHECK(
            sim_ballistic_target_in_range(arc_of(row), f.unit, target, f.weapon, *f.game) ==
            row.result
        );
    }
}

KingdomsWeaponSlot slot_of(const auto& row) {
    KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    slot.aim_a = row.slot_yaw;
    slot.aim_b = row.slot_pitch;
    slot.flags = row.slot_flags;
    return slot;
}

void check_aim() {
    Fixture f;
    for (const auto& row : arc_aim_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        auto slot = slot_of(row);
        sim_store_ballistic_aim(arc_of(row), f.unit, slot, point_of(row), f.env);
        check_bytes(slot_of(row), slot, row, arc_aim_changes, arc_aim_slot);
    }
    for (const auto& row : aim_cases) {
        f.set_unit(row);
        auto slot = slot_of(row);
        sim_store_aim_angles(f.unit, slot, point_of(row));
        check_bytes(slot_of(row), slot, row, aim_changes, aim_slot);
    }
}

void check_idle() {
    struct Walk {
        Fixture f{};
        uint32_t next{};
    };

    for (const auto& row : idle_cases) {
        Walk w;
        auto& pool = w.f.pool;
        pool.count = row.count;
        pool.shots[0].burst_left = row.pool_wait_a;
        pool.shots[1].burst_left = row.pool_wait_b;
        pool.shots[2].burst_left = row.pool_wait_c;
        pool.shots[3].burst_left = row.pool_wait_d;
        for (auto& shot : pool.shots)
            shot.weapon = 1;
        w.f.weapon.behavior = idle_behavior;
        w.next = row.first_call;
        w.f.hooks.context = &w;
        w.f.hooks.step = [](void* context, oa_ref32 behavior, KingdomsShot& shot) {
            auto& walk = *static_cast<Walk*>(context);
            OA_CHECK(walk.next < std::size(idle_calls));
            if (walk.next >= std::size(idle_calls))
                return;
            const auto& call = idle_calls[walk.next++];
            OA_CHECK(behavior == static_cast<oa_ref32>(call.arguments[0].buffer));
            OA_CHECK(((&shot - walk.f.pool.shots) * 220) == call.arguments[1].offset);
        };
        sim_step_idle_shots(w.f.env, w.f.hooks);
        OA_CHECK(w.next == row.first_call + row.call_count);
        OA_CHECK(pool.count == row.count);
    }
}

enum class Action {
    query,
    level,
    art,
    nimbus,
    probe,
    release,
    sound,
    explosion,
    advance,
    grid,
    smoke
};

struct Event {
    Action action{};
    int64_t first{};
    int64_t second{};
    bool operator==(const Event&) const = default;
};

struct Scene {
    Fixture f{};
    std::vector<Event> seen{};
    std::vector<Event> expected{};
    int64_t level{};
    int64_t result{};
    int64_t grid{};
    map::MapPlot plot{};

    int64_t picture(uint8_t* state) const {
        if (state == f.shot.weapon_art_state)
            return 60;
        OA_CHECK(state == f.shot.weapon_shadow_state);
        return 72;
    }

    Scene() {
        f.env.calls.context = this;
        f.hooks.context = this;
        f.site.script_calls.context = this;
        f.site.script_calls.query_script = [](void* context,
                                              oa_ref32 script,
                                              const char* name,
                                              int32_t* first,
                                              int32_t* second,
                                              int32_t* third,
                                              int32_t* fourth) -> int32_t {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(script == scene.f.unit.script);
            OA_CHECK(std::string_view(name) == "QueryWeapon");
            OA_CHECK(*first == 0 && !third && !fourth);
            scene.seen.push_back({Action::query, *second});
            *first = -1;
            return 1;
        };
        f.env.calls.veteran_level = [](void* context, const KingdomsUnit& unit) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(&unit == &scene.f.unit);
            scene.seen.push_back({Action::level});
            return static_cast<int32_t>(scene.level);
        };
        f.env.calls.start_art = [](void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(frame == 0);
            scene.seen.push_back({Action::art, scene.picture(state), art});
        };
        f.hooks.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(frame == 0);
            scene.seen.push_back({Action::nimbus, machine, art});
        };
        f.env.calls.emit_smoke = [](void* context, int32_t* point, int32_t kind) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(
                point[0] == scene.f.shot.live_x && point[1] == scene.f.shot.live_y &&
                point[2] == scene.f.shot.live_z
            );
            scene.seen.push_back({Action::smoke, kind});
        };
        f.env.calls.step_art = [](void* context, uint8_t* state) {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::advance, scene.picture(state)});
        };
        f.hooks.step_grid = [](void* context, oa_ref32 effect, int32_t active) {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::grid, effect, active});
            return static_cast<uint8_t>(scene.grid);
        };
        f.env.calls.plot_at = [](void* context, const int32_t* point) -> const map::MapPlot* {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::probe});
            OA_CHECK(
                point[0] == scene.f.shot.live_x && point[1] == scene.f.shot.live_y &&
                point[2] == scene.f.shot.live_z
            );
            if (scene.result == 1)
                return nullptr;
            return &scene.plot;
        };
        f.env.calls.release_shot = [](void* context, KingdomsShot& shot) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(&shot == &scene.f.shot);
            scene.seen.push_back({Action::release});
        };
        f.env.effects.play_sound =
            [](void* context, uint16_t sound, int32_t channel, const map::CellPoint& point) {
                auto& scene = *static_cast<Scene*>(static_cast<ShotEnv*>(context)->calls.context);
                scene.check_point(point);
                scene.seen.push_back({Action::sound, sound, channel});
            };
        f.env.effects.spawn_effect =
            [](void* context, const map::CellPoint& point, int32_t effect, int32_t light) {
                auto& scene = *static_cast<Scene*>(static_cast<ShotEnv*>(context)->calls.context);
                scene.check_point(point);
                scene.seen.push_back({Action::explosion, effect, light});
            };
    }

    void check_point(const map::CellPoint& point) const {
        OA_CHECK(point.x == f.shot.live_x && point.y == f.shot.live_y && point.z == f.shot.live_z);
    }

    void set_impact(const auto& row) {
        f.shot.owner_byte = row.shot_seat;
        f.weapon.sound_hit_class = row.weapon_sound;
        f.weapon.explosion_class = row.weapon_explosion;
        f.weapon.sound_hit = row.weapon_hit_sound;
        f.weapon.lightmap = row.weapon_light;
    }

    void expect_probe(const auto& call, int buffer) {
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 0);
        const auto answer = call.result.offset;
        result = answer;
        expected.push_back({Action::probe});
        // Use an empty cell. A sea above the live point stops a ground shot.
        f.game->sea_level = result == 2 ? 100 : 0;
        f.weapon.flags |= result == 0 ? 2048u : 0u;
    }

    void expect_release(const auto& call, int buffer) {
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 0);
        expected.push_back({Action::release});
    }

    void expect_plot(const auto& call, int buffer) {
        // The map looks up the live point directly in the empty plot span.
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 4);
        OA_CHECK(call.result.offset == 0 && f.env.plots.empty());
    }

    void expect_sound(const auto& call, int buffer) {
        const auto* args = call.arguments;
        OA_CHECK(args[2].buffer == buffer && args[2].offset == 4);
        expected.push_back({Action::sound, args[0].offset, args[1].offset});
    }

    void expect_flash(const auto& call, int buffer) {
        const auto* args = call.arguments;
        OA_CHECK(args[0].buffer == buffer && args[0].offset == 4);
        expected.push_back({Action::explosion, args[1].offset, args[2].offset});
    }
};

template <class Case, class Change, class Call, class Launch>
void check_launch(const Case& row, const Change* changes, const Call* calls, Launch launch) {
    for (oa_ref32 side_id : {1u, 2u}) {
        Scene scene;
        auto& f = scene.f;
        f.set_unit(row);
        f.set_weapon(row);
        f.game->sim_tick = row.game_tick;
        f.unit.script = 93;
        f.unit.script_machine = static_cast<uint32_t>(row.unit_machine.buffer);
        OA_CHECK(row.defn_side.buffer == row.shot_palette.buffer);
        OA_CHECK(row.defn_side.offset == 0 && row.shot_palette.offset == 0);
        f.definitions[1].side = side_id;
        f.sides[side_id - 1].nimbus = row.side_nimbus;
        f.weapon.model = row.weapon_model;
        f.weapon.veteran_model = row.weapon_veteran;
        f.weapon.veteran_level = row.weapon_threshold;
        f.weapon.nimbus_time = row.weapon_delay;
        f.weapon.weapon_art = row.weapon_art;
        f.weapon.shadow = row.weapon_shadow;
        f.shot.pos_a = row.shot_x;
        f.shot.pos_b = row.shot_y;
        f.shot.pos_c = row.shot_z;
        f.shot.roll = row.shot_angles[0];
        f.shot.spray_base = row.shot_angles[1];
        f.shot.spray_heading = row.shot_angles[2];
        f.shot.model = row.shot_model;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            const auto* args = call.arguments;
            switch (static_cast<int>(call.called)) {
            case launch_calls_query:
                OA_CHECK(
                    args[0].buffer == row.arg_unit.buffer && args[1].buffer == row.arg_shot.buffer
                );
                OA_CHECK(args[1].offset == 4 && args[3].offset == 4294967295);
                scene.expected.push_back({Action::query, static_cast<uint8_t>(args[2].offset)});
                break;
            case launch_calls_level:
                OA_CHECK(args[0].buffer == row.arg_unit.buffer);
                scene.expected.push_back({Action::level});
                scene.level = call.result.offset;
                break;
            case launch_calls_art:
                OA_CHECK(args[2].offset == 0);
                if (args[0].buffer == row.unit_machine.buffer) {
                    OA_CHECK(args[0].offset == 420);
                    scene.expected.push_back({Action::nimbus, args[0].buffer, args[1].offset});
                } else {
                    OA_CHECK(args[0].buffer == row.arg_shot.buffer);
                    scene.expected.push_back({Action::art, args[0].offset, args[1].offset});
                }
                break;
            default:
                OA_CHECK(false);
            }
        }
        const auto before = f.shot;
        launch(f, slot_of(row));
        OA_CHECK(scene.seen == scene.expected);
        // Both references start at the same side. Compare the changed bytes
        // relative to that side after resolving the returned palette slot.
        OA_CHECK(f.shot.palette == (side_id == 1 ? 37u : 91u));
        auto normalized = f.shot;
        for (const auto& binding : f.bindings) {
            if (binding.palette == f.shot.palette) {
                OA_CHECK(binding.side == &f.sides[side_id - 1]);
                normalized.palette = offsetof(KingdomsSide, palette);
            }
        }
        check_bytes(before, normalized, row, changes, row.arg_shot.buffer);
    }
}

void check_launches() {
    for (const auto& row : launch_cases)
        check_launch(
            row, launch_changes, launch_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
                sim_init_ballistic_velocity(f.shot, f.unit, slot, f.site, f.env);
            }
        );
    for (const auto& row : drop_cases)
        check_launch(row, drop_changes, drop_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
            sim_init_interpolated_shot(f.shot, f.unit, slot, f.site, f.env);
        });
    for (const auto& row : timed_cases)
        check_launch(
            row, timed_changes, timed_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
                sim_init_timed_shot(f.shot, f.unit, slot, f.site, f.env, f.hooks);
            }
        );
}

// Reference cases, generated: set spnmjtvgqk, 4 cases. Do not edit by hand.
enum DirectBuffer : int8_t {
    direct_shot,
    direct_owner,
    direct_target,
    direct_weapon,
    direct_game,
    direct_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirectCase {
    DirectRef arg_shot{};
    DirectRef shot_weapon{};
    DirectRef shot_owner{};
    DirectRef shot_hit{};
    uint8_t shot_seat{};
    uint32_t shot_flags{};
    uint32_t owner_marks{};
    DirectRef owner_player{};
    uint8_t owner_seat{};
    uint8_t target_seat{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    DirectRef game_mission{};
    DirectRef world{};
    /// Index into direct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into direct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DirectCase direct_cases[] = {
    {{direct_shot, 0},
     {direct_weapon, 0},
     {direct_owner, 0},
     {direct_target, 0},
     1u,
     0u,
     0u,
     {direct_game, 9492},
     1u,
     2u,
     4294967295u,
     7,
     {direct_mission, 0},
     {direct_game, 0},
     0,
     1,
     0,
     7},
    {{direct_shot, 0},
     {direct_weapon, 0},
     {direct_owner, 0},
     {direct_target, 0},
     3u,
     4u,
     0u,
     {direct_game, 10036},
     3u,
     2u,
     4294967295u,
     7,
     {direct_mission, 0},
     {direct_game, 0},
     1,
     1,
     7,
     7},
    {{direct_shot, 0},
     {direct_weapon, 0},
     {direct_owner, 0},
     {direct_target, 0},
     9u,
     12u,
     0u,
     {direct_game, 11668},
     9u,
     2u,
     4294967295u,
     7,
     {direct_mission, 0},
     {direct_game, 0},
     2,
     1,
     14,
     7},
    {{direct_shot, 0},
     {direct_weapon, 0},
     {direct_owner, 0},
     {direct_target, 0},
     1u,
     4u,
     0u,
     {direct_game, 11940},
     10u,
     2u,
     4294967295u,
     7,
     {direct_mission, 0},
     {direct_game, 0},
     3,
     1,
     21,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DirectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DirectChange direct_changes[] = {
    {direct_owner, 210, 0x20},
    {direct_owner, 210, 0x40},
    {direct_owner, 210, 0x80},
    {direct_owner, 210, 0x40},
};

enum DirectCalled : uint8_t {
    direct_calls_probe,
    direct_calls_plot,
    direct_calls_release,
    direct_calls_sound,
    direct_calls_flash,
    direct_calls_damage
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirectCall {
    DirectCalled called{};
    uint8_t argument_count{};
    DirectRef arguments[3]{};
    DirectRef result{};
};

inline constexpr DirectCall direct_calls[] = {
    {direct_calls_probe, 1, {{direct_shot, 0}}, {-1, 2}},
    {direct_calls_plot, 1, {{direct_shot, 4}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_sound, 3, {{-1, 0}, {-1, 4}, {direct_shot, 4}}, {-1, 0}},
    {direct_calls_flash, 3, {{direct_shot, 4}, {-1, 7}, {-1, 0}}, {-1, 0}},
    {direct_calls_damage, 3, {{direct_shot, 0}, {direct_target, 0}, {-1, 1065353216}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_probe, 1, {{direct_shot, 0}}, {-1, 2}},
    {direct_calls_plot, 1, {{direct_shot, 4}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_sound, 3, {{-1, 0}, {-1, 4}, {direct_shot, 4}}, {-1, 0}},
    {direct_calls_flash, 3, {{direct_shot, 4}, {-1, 7}, {-1, 0}}, {-1, 0}},
    {direct_calls_damage, 3, {{direct_shot, 0}, {direct_target, 0}, {-1, 1065353216}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_probe, 1, {{direct_shot, 0}}, {-1, 2}},
    {direct_calls_plot, 1, {{direct_shot, 4}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_sound, 3, {{-1, 0}, {-1, 4}, {direct_shot, 4}}, {-1, 0}},
    {direct_calls_flash, 3, {{direct_shot, 4}, {-1, 7}, {-1, 0}}, {-1, 0}},
    {direct_calls_damage, 3, {{direct_shot, 0}, {direct_target, 0}, {-1, 1065353216}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_probe, 1, {{direct_shot, 0}}, {-1, 2}},
    {direct_calls_plot, 1, {{direct_shot, 4}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
    {direct_calls_sound, 3, {{-1, 0}, {-1, 4}, {direct_shot, 4}}, {-1, 0}},
    {direct_calls_flash, 3, {{direct_shot, 4}, {-1, 7}, {-1, 0}}, {-1, 0}},
    {direct_calls_damage, 3, {{direct_shot, 0}, {direct_target, 0}, {-1, 1065353216}}, {-1, 0}},
    {direct_calls_release, 1, {{direct_shot, 0}}, {-1, 0}},
};
// End of reference cases spnmjtvgqk.

void check_direct() {
    for (const auto& row : direct_cases) {
        Scene scene;
        auto& f = scene.f;
        KingdomsUnit units[2]{};
        f.env.units = {units, units + 1};
        auto& owner = units[0];
        auto& target = units[1];
        owner.dirty_bits = row.owner_marks;
        owner.seat = row.owner_seat + 1u;
        owner.seat_byte = row.owner_seat;
        target.flags = 0x01000000;
        target.seat_byte = row.target_seat;
        target.def = 1;
        f.shot.owner = 1;
        f.shot.flags = row.shot_flags;
        f.shot.hit_unit = 2;
        scene.plot.ground_unit = 1;
        f.env.calls.hits_unit = [](void*, oa_ref32) -> int32_t { return 1; };
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = direct_calls[row.first_call + i];
            switch (call.called) {
            case direct_calls_probe:
                scene.expect_probe(call, direct_shot);
                break;
            case direct_calls_plot:
                scene.expect_plot(call, direct_shot);
                break;
            case direct_calls_release:
                scene.expect_release(call, direct_shot);
                break;
            case direct_calls_sound:
                scene.expect_sound(call, direct_shot);
                break;
            case direct_calls_flash:
                scene.expect_flash(call, direct_shot);
                break;
            case direct_calls_damage:
                OA_CHECK(call.arguments[1].buffer == direct_target);
                OA_CHECK(call.result.offset == 0);
                break;
            }
        }
        f.shot.owner_byte = row.shot_seat;
        f.weapon.sound_hit_class = row.weapon_sound;
        f.weapon.explosion_class = row.weapon_explosion;
        const auto before = owner;
        const auto initial = f.shot;
        sim_strike_and_release(f.shot, f.env);
        OA_CHECK(scene.seen == scene.expected);
        check_bytes(before, owner, row, direct_changes, direct_owner);
        OA_CHECK(std::memcmp(&initial, &f.shot, sizeof(initial)) == 0);
    }
}

void check_strikes() {
    for (const auto& row : strike_cases) {
        Scene scene;
        scene.set_impact(row);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = strike_calls[row.first_call + i];
            switch (call.called) {
            case strike_calls_probe:
                scene.expect_probe(call, strike_shot);
                break;
            case strike_calls_plot:
                scene.expect_plot(call, strike_shot);
                break;
            case strike_calls_release:
                scene.expect_release(call, strike_shot);
                break;
            case strike_calls_sound:
                scene.expect_sound(call, strike_shot);
                break;
            case strike_calls_flash:
                scene.expect_flash(call, strike_shot);
                break;
            case strike_calls_damage:
                OA_CHECK(false);
                break;
            }
        }
        const auto before = scene.f.shot;
        sim_strike_and_release(scene.f.shot, scene.f.env);
        OA_CHECK(scene.seen == scene.expected);
        OA_CHECK(std::memcmp(&before, &scene.f.shot, sizeof(before)) == 0);
    }
}

void start_step(Scene& scene, const auto& row) {
    scene.set_impact(row);
    auto& f = scene.f;
    f.game->sim_tick = row.game_tick;
    f.game->gravity = row.game_gravity;
    f.unit.heading = row.unit_heading;
    f.unit.flags = row.unit_flags;
    f.weapon.velocity_divisor = row.weapon_steps;
    f.weapon.flags = row.weapon_flags;
    f.weapon.smoke_delay = row.weapon_delay;
    f.weapon.spin_roll = row.weapon_roll;
    f.weapon.spin_heading = row.weapon_yaw;
    f.weapon.spin_pitch = row.weapon_pitch;
    f.weapon.weapon_art = row.weapon_art;
    f.weapon.shadow = row.weapon_shadow;
    auto& shot = f.shot;
    shot.owner = 1;
    shot.live_x = row.shot_x;
    shot.live_y = row.shot_y;
    shot.live_z = row.shot_z;
    shot.step_component_a = row.shot_vx;
    shot.step_y = row.shot_vy;
    shot.step_component_b = row.shot_vz;
    shot.roll = row.shot_roll;
    shot.spray_base = row.shot_yaw;
    shot.spray_heading = row.shot_pitch;
    shot.ready_tick = row.shot_ready;
    shot.next_tick = row.shot_end;
    shot.effect = row.shot_effect;
    shot.stopped = row.shot_done;
}

// Both flight paths use the same calls, apart from the math library.
static_assert(
    static_cast<int>(turn_calls_probe) == static_cast<int>(flight_calls_probe) &&
    static_cast<int>(turn_calls_release) == static_cast<int>(flight_calls_release) &&
    static_cast<int>(turn_calls_art) == static_cast<int>(flight_calls_art) &&
    static_cast<int>(turn_calls_advance) == static_cast<int>(flight_calls_advance) &&
    static_cast<int>(turn_calls_grid) == static_cast<int>(flight_calls_grid) &&
    static_cast<int>(turn_calls_smoke) == static_cast<int>(flight_calls_smoke) &&
    static_cast<int>(turn_calls_plot) == static_cast<int>(flight_calls_plot) &&
    static_cast<int>(turn_calls_sound) == static_cast<int>(flight_calls_sound) &&
    static_cast<int>(turn_calls_flash) == static_cast<int>(flight_calls_flash) &&
    static_cast<int>(turn_calls_damage) == static_cast<int>(flight_calls_damage)
);

template <class Case, class Change, class Call, class Step>
void check_step(
    Scene& scene, const Case& row, const Change* changes, const Call* calls, Step step
) {
    auto& f = scene.f;
    auto& shot = f.shot;
    scene.seen.clear();
    scene.expected.clear();
    f.game->sim_tick = row.game_tick;
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const auto& call = calls[row.first_call + i];
        const auto* args = call.arguments;
        switch (static_cast<int>(call.called)) {
        case flight_calls_thread_data:
            // The math library requests thread storage for zero length.
            OA_CHECK(row.shot_vx == 0 && row.shot_vy == 0 && row.shot_vz == 0);
            break;
        case flight_calls_probe:
            scene.expect_probe(call, row.arg_shot.buffer);
            break;
        case flight_calls_plot:
            scene.expect_plot(call, row.arg_shot.buffer);
            break;
        case flight_calls_release:
            scene.expect_release(call, row.arg_shot.buffer);
            break;
        case flight_calls_sound:
            scene.expect_sound(call, row.arg_shot.buffer);
            break;
        case flight_calls_flash:
            scene.expect_flash(call, row.arg_shot.buffer);
            break;
        case flight_calls_art:
            OA_CHECK(args[2].offset == 0);
            scene.expected.push_back({Action::art, args[0].offset, args[1].offset});
            break;
        case flight_calls_advance:
            scene.expected.push_back({Action::advance, args[0].offset});
            break;
        case flight_calls_smoke:
            OA_CHECK(args[0].offset == 4);
            scene.expected.push_back({Action::smoke, args[1].offset});
            break;
        case flight_calls_grid:
            scene.grid = call.result.offset;
            scene.expected.push_back({Action::grid, args[0].offset, args[1].offset});
            break;
        default:
            OA_CHECK(false);
        }
    }
    const auto before = shot;
    step(f);
    OA_CHECK(scene.seen == scene.expected);
    check_bytes(before, shot, row, changes, row.arg_shot.buffer);
}

void check_steps() {
    for (const auto& row : flight_cases) {
        Scene scene;
        start_step(scene, row);
        check_step(scene, row, flight_changes, flight_calls, [&](Fixture& f) {
            sim_step_ballistic_shot(arc_of(row), f.shot, f.env);
        });
    }
    const auto turn = [](Fixture& f) { sim_step_turned_shot(f.shot, f.env, f.hooks); };
    for (const auto& row : turn_cases) {
        Scene scene;
        start_step(scene, row);
        check_step(scene, row, turn_changes, turn_calls, turn);
        if (&row == &turn_cases[21]) {
            // The very next tick drains this same shot without another probe.
            const auto& next = turn_cases[25];
            const auto& shot = scene.f.shot;
            OA_CHECK(shot.stopped == next.shot_done);
            OA_CHECK(
                shot.live_x == next.shot_x && shot.live_y == next.shot_y &&
                shot.live_z == next.shot_z
            );
            check_step(scene, next, turn_changes, turn_calls, turn);
        }
    }
}
#ifndef _WIN32
// Invalid table references and missing dispatch must stop before the next slot.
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

void check_requirements() {
    Scene scene;
    auto& f = scene.f;
    f.pool.count = 1;
    check_stop([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.hooks.step = [](void*, oa_ref32, KingdomsShot&) {};
    f.env.weapons.count = 1;
    check_stop([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.env.weapons.count = 2;
    f.shot.weapon = 0;
    check_stop([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.shot.weapon = 1;
    f.env.definitions.count = 1;
    check_stop([&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    });
    f.env.definitions.count = 2;
    // Even a populated first entry cannot make a null definition valid.
    f.definitions[0].side = 1;
    f.unit.def = 0;
    check_stop([&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    });
    f.unit.def = 1;
    const auto launch = [&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    };
    f.definitions[1].side = 0;
    check_stop(launch);
    f.definitions[1].side = 3;
    check_stop(launch);
    f.definitions[1].side = 1;
    f.bindings[0].side = nullptr;
    check_stop(launch);
    f.bindings[0].side = &f.sides[0];
    f.bindings[0].palette = 0;
    check_stop(launch);
    f.bindings[0].palette = 37;
    check_stop([&] {
        sim_init_timed_shot(f.shot, f.unit, slot_of(timed_cases[0]), f.site, f.env, f.hooks);
    });
    KingdomsUnit units[2]{};
    f.env.units = {units, units + 1};
    units[1].flags = 0x01000000;
    units[1].seat_byte = 1;
    units[1].def = 1;
    scene.plot.ground_unit = 1;
    f.env.calls.hits_unit = [](void*, oa_ref32) -> int32_t { return 1; };
    f.shot.owner = 1;
    f.weapon.sound_hit_class = 0xffffffffu;
    units[0].seat = 12;
    check_stop([&] { sim_strike_and_release(f.shot, f.env); });
}
#endif
} // namespace

int main() {
    check_ranges();
    check_aim();
    check_idle();
    check_launches();
    check_strikes();
    check_direct();
    check_steps();
#ifndef _WIN32
    check_requirements();
#endif
    return oa::test::check_exit_status();
}

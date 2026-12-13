// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.
//
// Every case below states what the two routines did for one set of inputs: the result, the
// bytes of the order they changed, the generator state they left, and each call they made to a
// routine outside them, with its arguments and what it answered. The test builds the same
// inputs, answers each call as the case says, and checks all of it. The calls to the order
// queue (a new order, its queueing, its release, the nearby builder, the chosen order) are made
// to the queue's own routines; they show as the orders those routines leave in the store and the
// unit's queue. The nearby builder is asked for too: every case here has the unit's fire order set
// so that the question is answered without a search, and finds nobody.

#include "oa/kingdoms/sim/orders/air_patrol.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace orders = oa::kingdoms::sim::orders;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::CellPoint;
using orders::KingdomsOrder;
using orders::OrderQueueEnv;

namespace {

/// A position a recorded call was given, with the call's row in its block and the argument it was.
struct PointRow {
    uint32_t call{};
    uint8_t argument{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

// clang-format off
// Reference cases, generated: set xxvwjqjjgv, 166 cases. Do not edit by hand.
enum VtolPatrolBuffer : int8_t { vtol_patrol_unit, vtol_patrol_definition, vtol_patrol_weapon, vtol_patrol_motion, vtol_patrol_order, vtol_patrol_target, vtol_patrol_target_definition, vtol_patrol_linked, vtol_patrol_other, vtol_patrol_first_block, vtol_patrol_second_block, vtol_patrol_goal, vtol_patrol_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolPatrolRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolPatrolCase {
    const char* name{};
    VtolPatrolRef unit_ref{};
    VtolPatrolRef order_ref{};
    uint32_t events{};
    uint32_t esi{};
    VtolPatrolRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_foot{};
    uint16_t unit_heading{};
    int32_t unit_alt{};
    uint8_t unit_stage{};
    uint32_t unit_flags{};
    uint16_t definition_run{};
    int16_t definition_cruise{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    uint8_t weapon_flags{};
    int16_t motion_pace{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    VtolPatrolRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    VtolPatrolRef order_next{};
    uint8_t target_activity{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    uint32_t target_definition_traits{};
    uint32_t linked_marks{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    int32_t game_gravity{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into vtol_patrol_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_patrol_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolPatrolCase vtol_patrol_cases[] = {
    {"patrol step 2 length at 53 bits", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 16385u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 285224837, 0, 33577603, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 275382695u, 0, 2, 0, 7},
    {"patrol step 4 hold gravity 589824 cruise 242 pace 1", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 242, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 2, false, 0, 2, 4, 7, 6},
    {"patrol step 4 hold gravity 589824 cruise 242 pace 2", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 242, 2048u, 1000, 32u, 2, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 2, false, 0, 6, 4, 13, 6},
    {"patrol step 4 hold gravity 589824 cruise 242 pace 3", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 242, 2048u, 1000, 32u, 3, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 2, false, 0, 10, 4, 19, 6},
    {"patrol step 4 hold gravity 1179648 cruise 121 pace 1", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 121, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 1179648, 32767, 1000u, 2, false, 0, 14, 4, 25, 6},
    {"patrol step 4 negative gravity", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 7u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, -65536, 32767, 1000u, 2, false, 0, 18, 4, 31, 6},
    {"patrol step 4 negative cruise altitude", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 7u, -5, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 65536, 32767, 1000u, 2, false, 0, 22, 4, 37, 6},
    {"patrol step 4 zero gravity", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 7u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 0, 32767, 1000u, 2, false, 0, 26, 4, 43, 6},
    {"patrol step 4 negative pace", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 7u, 100, 2048u, 1000, 32u, -3, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 65536, 32767, 1000u, 2, false, 0, 30, 4, 49, 6},
    {"patrol step 1 at the approach distance", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 1u, 0u, {-1, 0}, 48234496, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 34, 0, 55, 5},
    {"patrol step 1 just inside the approach distance", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 1u, 0u, {-1, 0}, 48234495, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 34, 2, 60, 10},
    {"patrol step 1 inside, heading zero", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 1u, 0u, {-1, 0}, 48234495, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 36, 2, 70, 10},
    {"patrol step 2 draw on a table step", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 130569u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 285224837, 0, 33577603, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 46989536u, 38, 2, 80, 7},
    {"patrol step 5 heading a quarter turn", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 3u, 100, 2048u, 1000, 32u, 1, 5u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 40, 2, 87, 11},
    {"patrol step 6 heading a quarter turn", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 16384u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 2, false, 0, 42, 3, 98, 8},
    {"patrol leash length equals the limit", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 1048576, 0, 2097152, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 11, 32, 0, 0, 5, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 45, 0, 106, 1},
    {"patrol hold bit cleared by a draw of 25", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 25u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 420175u, 45, 1, 107, 2},
    {"patrol hold bit kept by a draw of 25", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127785u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 198848u, 46, 0, 109, 2},
    {"patrol leaves, target withheld", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16781315u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 46, 0, 111, 5},
    {"patrol leaves, target alive", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 46, 0, 116, 5},
    {"patrol leaves, squad linked", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 46, 0, 121, 1},
    {"patrol leaves, no standing fire order", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 150994944u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 46, 0, 122, 1},
    {"patrol step 4 high stage, target and no extra", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 1009410666u, 46, 6, 123, 6},
    {"patrol step 4 high stage, extra and no target", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 1009410666u, 52, 4, 129, 6},
    {"patrol step 4 high stage, no builder found", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 44252162u, 56, 6, 135, 7},
    {"patrol step 4 high stage, the draw sends no builder", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 3u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 807347327u, 62, 6, 142, 6},
    {"patrol step 4 high stage with a high event", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 256u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 1094416179u, 68, 4, 148, 6},
    {"patrol outside the span, linked marks 00000001", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 1u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 154, 3},
    {"patrol outside the span, linked marks 01000000", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 16777216u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 157, 2},
    {"patrol outside the span, linked marks 01000001", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 16777217u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 159, 2},
    {"patrol outside the span, linked marks 04000000", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 67108864u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 161, 3},
    {"patrol outside the span, linked marks 05000000", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 83886080u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 164, 3},
    {"patrol outside the span, linked marks 00000000", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 8, true, 30778u, 72, 0, 167, 3},
    {"patrol step 2 length, rounding of the east square", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 141801u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 1593469343, 0, 33610587, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 235765760u, 72, 2, 170, 7},
    {"patrol step 2 length, rounding of the north square", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 141801u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 16833371, 0, 1610246559, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 235765760u, 74, 2, 177, 7},
    {"patrol step 2 length, rounding of the sum", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 141801u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 1819538427, 0, 33614478, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 235765760u, 76, 2, 184, 7},
    {"patrol step 2 length, rounding of the root", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 141801u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 1782264463, 0, 33613854, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 235765760u, 78, 2, 191, 7},
    {"patrol step 4 hold, rounding of the quotient", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 5618, 2048u, 1000, 32u, -11281, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 2359296, 32767, 1000u, 2, false, 0, 80, 4, 198, 6},
    {"patrol step 4 hold, rounding of the quotient again", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 961, 2048u, 1000, 32u, 7390, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 1179648, 32767, 1000u, 2, false, 0, 84, 4, 204, 6},
    {"patrol step 4 hold, rounding of the product by 30", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 1058, 2048u, 1000, 32u, 3234, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 1638400, 32767, 1000u, 2, false, 0, 88, 4, 210, 6},
    {"patrol step 4 hold, rounding of the product by the pace", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 23536, 2048u, 1000, 32u, -22574, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 36, 32767, 1000u, 2, false, 0, 92, 4, 216, 6},
    {"recorded 0", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1235093636u, 1595979959u, {vtol_patrol_motion, 0}, 614260965, 121823439, 44121881, 5, 23013u, 1873200756, 233u, 150994944u, 32768u, 0, 67584u, 3, 58u, 0, 5u, 3371673554u, {vtol_patrol_target, 0}, 614262434, 1113024788, 31790780, -32202, -20040, 39424398, 101, 0, 3929838760u, {-1, 0}, 216u, 829064611, 57193150, -1717364250, 16779971u, 158u, 67168390u, 4096, 3276, 1179648, 1873200756, 4294967040u, 1, true, 1564419883u, 96, 16, 222, 11},
    {"recorded 1", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 793641088u, 2001802701u, {vtol_patrol_motion, 0}, -121988679, 120968243, 403075343, 2, 13339u, 1685972409, 255u, 151257088u, 2u, 285, 2049u, 1, 125u, -30, 7u, 527340867u, {vtol_patrol_target, 0}, -902919759, 269700545, 18912830, -11784, -31368, -624550523, 99, 0, 393523336u, {-1, 0}, 210u, 287918507, 17628008, 166207554, 16779809u, 2112u, 67118973u, 0, 256, 618596, 1685972409, 4294967040u, 7, false, 0, 112, 12, 233, 2},
    {"recorded 2", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1858601089u, 999020793u, {vtol_patrol_motion, 0}, 412396212, 39316567, 161994173, 15, 31780u, 121655812, 127u, 151257088u, 32768u, 0, 0u, 32767, 39u, 30, 7u, 2529522599u, {-1, 0}, 770879503, 146981986, 804737522, -23341, 11933, 2147483647, 100, 0, 2412919039u, {-1, 0}, 3u, 35677731, 1408824905, 237155705, 16780515u, 76u, 83890801u, 28746, 0, 1, 121655812, 4294967040u, 7, true, 1515315705u, 124, 0, 235, 2},
    {"recorded 4", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 405275648u, 1171850971u, {vtol_patrol_motion, 0}, 461492568, -52780174, 497986332, (-32767 - 1), 59577u, 1282704153, 127u, 151257088u, 0u, 32767, 2049u, 5, 107u, -1, 2u, 735698597u, {vtol_patrol_target, 0}, 461491493, 122941731, 497988498, -10106, 8981, 3, 0, 0, 2135370833u, {-1, 0}, 143u, 1809333155, 63775385, 489303344, 16777299u, 12u, 83915453u, 0, 0, 947403, 1282704153, 4294967040u, 5, false, 0, 124, 0, 237, 5},
    {"recorded 5", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1481771268u, 1915786541u, {vtol_patrol_motion, 0}, 802935844, 1681140026, 20971256, 32767, 55045u, 2049046820, 5u, 151912448u, 2u, 100, 67584u, -363451558, 56u, -30, 5u, 2336310943u, {-1, 0}, 780850293, 66370964, 20968654, 30305, -788, 1, 1, 0, 796276361u, {-1, 0}, 72u, 40957788, 1542910919, 36812715, 16778243u, 102u, 83889427u, 0, 0, 1179648, 968314508, 4294967040u, 5, false, 0, 124, 0, 242, 6},
    {"recorded 6", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3502377345u, 180850553u, {vtol_patrol_motion, 0}, 624258200, 224270695, 57096416, 45, 52072u, 225573896, 255u, 151650304u, 3u, 50, 67585u, 32767, 171u, -30, 1u, 2463883254u, {vtol_patrol_target, 0}, 598085324, 32435922, 1737230279, 9878, -19323, 1, 100, 0, 4108206564u, {-1, 0}, 202u, 29340121, 1056756591, -1177164932, 16780386u, 13u, 8969u, 26524, 0, 1, 0, 0u, 1, false, 0, 124, 12, 248, 5},
    {"recorded 7", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3175612416u, 387718599u, {vtol_patrol_motion, 0}, 42309417, 27882253, -889499541, 1, 65467u, 463831075, 0u, 151257088u, 1u, 10785, 2049u, 3, 227u, 7, 2u, 1838308349u, {vtol_patrol_target, 0}, 741697025, 46733597, -889502827, 23487, 32425, 169669021, -803680206, 0, 4207963016u, {-1, 0}, 24u, 42557757, 76151609, 204474259, 16778115u, 216u, 16796468u, 0, 4096, 377030534, 0, 123456u, 1, true, 2006667189u, 136, 16, 253, 7},
    {"recorded 9", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1213595780u, 1433428113u, {vtol_patrol_motion, 0}, 49847143, 8688534, 1186657543, 26, 52736u, 0, 5u, 151257088u, 1u, 32767, 65537u, 32767, 247u, -30, 9u, 1510009614u, {vtol_patrol_target, 0}, 717112022, 958031624, 1190109874, -8904, 7981, 1, 1, 0, 1050800003u, {-1, 0}, 96u, 452696333, -322817178, 14813168, 16781121u, 2090u, 49492u, 17185, 4096, 196608, 0, 1000u, 7, true, 1154743145u, 152, 12, 260, 2},
    {"recorded 10", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3504406673u, 2031687761u, {vtol_patrol_motion, 0}, 688206953, 66884218, 1570477905, 2, 35658u, 0, 4u, 151650304u, 2u, 1, 67585u, 32767, 169u, 7, 128u, 3339010811u, {vtol_patrol_target, 0}, 47106671, -1179964356, 586171753, 9719, -17071, -372083500, 1, 0, 778888138u, {-1, 0}, 131u, 25774341, 38554082, -410394188, 16780947u, 2175u, 83907774u, 32767, 0, 589824, 0, 0u, 7, true, 1586211827u, 164, 12, 262, 7},
    {"recorded 11", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3215196416u, 1598372601u, {vtol_patrol_motion, 0}, -1670190328, -1954414237, 40451924, (-32767 - 1), 29347u, 0, 1u, 151257088u, 3u, 100, 2049u, 3, 34u, 30, 4u, 3706850080u, {-1, 0}, 1798542286, 903898258, 75797844, 10577, -26630, 1, 99, 5000, 283011247u, {vtol_patrol_linked, 0}, 131u, 1529760013, 1706535754, 37446989, 16779299u, 2072u, 16821409u, 0, 32767, 1179648, 0, 1000u, 5, false, 0, 176, 0, 269, 1},
    {"recorded 12", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3918662656u, 544745855u, {vtol_patrol_motion, 0}, 55135694, 34065206, 474442489, 1, 24176u, 814120498, 1u, 151912448u, 1u, 335, 2048u, 3, 122u, 2, 3u, 4232395356u, {vtol_patrol_target, 0}, 46714024, 29804441, 14666485, -12093, -29125, 2147483647, 0, 50, 3868457427u, {-1, 0}, 249u, 812561569, 262526344, 555250748, 16780611u, 236u, 16792337u, 0, 0, 1, 0, 1574388053u, 5, false, 0, 176, 12, 270, 1},
    {"recorded 13", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1540753925u, 671525001u, {vtol_patrol_motion, 0}, 819431910, 816095781, -2033533735, 35, 61554u, 602863607, 231u, 151650304u, 1u, 1, 1u, 3, 37u, 2, 128u, 3309780449u, {vtol_patrol_target, 0}, 213212964, 1046501540, 1875132778, -11426, 258, -1, 0, 0, 3221706841u, {-1, 0}, 155u, 645459125, 1884692285, 61357108, 16780691u, 203u, 43695u, 0, 24814, 7476, 602863607, 2042900634u, 7, false, 0, 188, 12, 271, 2},
    {"recorded 14", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1724254208u, 1166971957u, {vtol_patrol_motion, 0}, 44622313, 1695426154, 998775305, (-32767 - 1), 26801u, 1429614552, 4u, 150994944u, 295u, 100, 67585u, 1100011627, 175u, 0, 3u, 4080274840u, {vtol_patrol_target, 0}, 208314442, 737995743, 998773408, -3608, -16430, -1, 100, 0, 4136257779u, {-1, 0}, 155u, 42703317, 1227180676, 1313848932, 16780915u, 2207u, 67109646u, 256, 32767, 2, 1754955870, 4294967040u, 7, false, 0, 200, 13, 273, 7},
    {"recorded 15", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 644415504u, 999244379u, {vtol_patrol_motion, 0}, -1192334533, 250522491, 600430870, 32767, 33288u, 1153266649, 255u, 151650304u, 222u, 32767, 67584u, 3, 224u, 2, 1u, 733689382u, {vtol_patrol_target, 0}, 89928073, 1776907699, 40192116, -30097, 1820, -1, -1, 0, 1769509161u, {-1, 0}, 81u, 683580259, 784779572, -1272924267, 3025u, 86u, 16779115u, 4096, 23771, 486943, 32767, 123456u, 5, false, 0, 213, 0, 280, 5},
    {"recorded 16", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 132775936u, 605605099u, {vtol_patrol_motion, 0}, 1731945885, 36237407, 64232598, -1, 11361u, 32767, 1u, 151257088u, 32768u, 50, 0u, 5, 53u, 0, 5u, 3963256491u, {-1, 0}, 244769615, 978851509, 64231992, -28102, -7194, -1, 1, 5000, 1115842025u, {-1, 0}, 160u, -1833368244, 251365189, 1023239109, 16780304u, 185u, 45234u, 256, 14335, 196608, 32767, 0u, 5, false, 0, 213, 0, 285, 1},
    {"recorded 17", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1803290644u, 1089288667u, {vtol_patrol_motion, 0}, 311478239, 21790445, 41583557, 0, 53921u, 419663244, 1u, 151257088u, 2u, 0, 65536u, 2108647253, 162u, -658, 1u, 2304544782u, {vtol_patrol_target, 0}, 311480900, 626604962, 41579846, -2406, -18326, 1171816108, 101, 1, 3144766723u, {-1, 0}, 248u, 14977756, 953506562, 643251952, 16780835u, 11u, 83931666u, 4096, 14353, 953885, 1894786218, 3478320392u, 5, false, 0, 213, 12, 286, 1},
    {"recorded 19", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2001078272u, 470385679u, {vtol_patrol_motion, 0}, 28857650, 648251910, 536921455, 1, 37226u, 0, 128u, 151257088u, 32768u, 417, 67584u, 0, 108u, 7, 1u, 2280251902u, {vtol_patrol_target, 0}, 54314452, 136554188, 536918126, 12317, 4045, 1, 100, 70000, 1820307784u, {-1, 0}, 1u, 1730065745, 1659554166, 66575402, 16777395u, 2152u, 16830376u, 0, 0, 2, 0, 4294967040u, 1, true, 884802346u, 225, 12, 287, 5},
    {"recorded 20", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 739639300u, 377055563u, {vtol_patrol_motion, 0}, 713247217, 859300041, 806470726, (-32767 - 1), 48532u, 1780249219, 6u, 151261184u, 65535u, 0, 67585u, -3, 167u, -1, 255u, 2224248343u, {-1, 0}, 1110702369, 35016692, 12612191, -25929, 32157, 2147483647, -1901839048, -1, 4075398069u, {vtol_patrol_linked, 0}, 219u, 1867108097, 851760916, 407392003, 16780993u, 215u, 16779066u, 4096, 0, 589824, 1256836909, 0u, 5, false, 0, 237, 0, 292, 1},
    {"recorded 23", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2478638080u, 371894373u, {vtol_patrol_motion, 0}, 1123680045, 1063524595, 1012045325, 11, 63057u, 32767, 1u, 151912448u, 1u, 2564, 67585u, 1, 41u, 1, 6u, 3359205592u, {vtol_patrol_target, 0}, 1123680782, 138380705, 51292473, -5134, -2134, 0, -1, 0, 35500296u, {vtol_patrol_linked, 0}, 121u, 1671809815, 534500390, 58244478, 16780419u, 120u, 67115103u, 30593, 1168, 589824, 32767, 602165815u, 0, false, 0, 237, 12, 293, 6},
    {"recorded 26", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1411778561u, 688794909u, {vtol_patrol_motion, 0}, 40290089, 17560890, 56142239, 41, 25545u, 0, 127u, 151257088u, 38310u, 14117, 2048u, 30462, 244u, 1487, 7u, 2179970648u, {-1, 0}, 40286585, 1958495193, 56145718, -10899, -28174, -1, 100, 0, 2497075163u, {vtol_patrol_linked, 0}, 99u, 28050298, 17378410, 337192084, 16777555u, 21u, 83934675u, 256, 20600, 196608, 0, 1000u, 5, false, 0, 249, 0, 299, 1},
    {"recorded 27", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 524288149u, 602259495u, {vtol_patrol_motion, 0}, 533967760, 50567806, -795131708, 2, 30403u, 1280459313, 4u, 151257088u, 65535u, 1, 2049u, 458, 126u, 23638, 8u, 750970029u, {vtol_patrol_target, 0}, 533969271, 69666518, 1031025962, -25099, 20518, 3, -1, 50, 3426779321u, {-1, 0}, 170u, 714275698, 407421763, 603668312, 16780529u, 2u, 83902098u, 32767, 0, 1, 32767, 1000u, 5, false, 0, 249, 12, 300, 1},
    {"recorded 29", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 4191684740u, 1219049981u, {vtol_patrol_motion, 0}, 64353411, 791596203, 687770300, 0, 51260u, 1139317733, 255u, 151257088u, 1u, 1, 67585u, 8344, 187u, -1, 0u, 908590937u, {vtol_patrol_target, 0}, 64352336, 52329266, 687771817, 8178, -18648, -1, -1, -2061769599, 31116770u, {-1, 0}, 88u, 37029401, 1736371060, 2072972340, 16779954u, 2187u, 83901900u, 256, 4096, 2, 0, 4294967040u, 5, false, 0, 261, 12, 301, 1},
    {"recorded 31", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3833987072u, 69286353u, {-1, 0}, 147089425, 849894691, 1976334381, 2, 62989u, 0, 1u, 151257088u, 0u, 0, 67585u, 0, 247u, 19407, 0u, 4162173938u, {vtol_patrol_target, 0}, 123894669, 138489519, 287241892, 19931, -23359, 3, 99, 70000, 4112103673u, {vtol_patrol_linked, 0}, 72u, 161188785, 812101258, 1726021562, 16780947u, 232u, 16792598u, 32767, 4096, 2, 0, 123456u, 7, false, 0, 273, 12, 302, 2},
    {"recorded 33", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 365824017u, 1805047727u, {vtol_patrol_motion, 0}, 21263766, 27048241, 23756850, 1, 53041u, 654359237, 0u, 151523328u, 0u, 32767, 67584u, 2, 230u, -32430, 3u, 589630652u, {vtol_patrol_target, 0}, 1229351501, 419080613, 23760636, -13330, 12883, 3, 100, 70000, 370651763u, {-1, 0}, 192u, 25338693, 473086185, 807264833, 16780417u, 2269u, 83902386u, 25347, 4096, 1179648, 654359237, 0u, 1, false, 0, 285, 12, 304, 2},
    {"recorded 34", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1011679872u, 266959951u, {vtol_patrol_motion, 0}, 53287259, 15097013, 62951294, (-32767 - 1), 8638u, 57841167, 4u, 151257088u, 1u, 0, 2048u, -1, 40u, -30, 4u, 2445404555u, {-1, 0}, 53291046, 309513729, 37644787, -32136, -31596, 1, -1, 0, 1425935204u, {-1, 0}, 195u, 54066254, 79885883, 42521857, 16780641u, 23u, 62021u, 256, 0, 1, 57841167, 123456u, 5, false, 0, 297, 0, 306, 6},
    {"recorded 36", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3579905025u, 948767129u, {vtol_patrol_motion, 0}, 52946077, 64444540, 435187245, -1, 28725u, 1850624684, 127u, 150994944u, 36122u, 6365, 67584u, 3, 175u, 22352, 6u, 923818725u, {vtol_patrol_target, 0}, 397105370, 1281265734, 42379276, 4596, 457, -5096574, 1, 0, 3508041843u, {-1, 0}, 41u, 246940510, 374967057, 1056015385, 16778291u, 94u, 67129120u, 9453, 32767, 589824, 1902073294, 123456u, 2, false, 0, 297, 17, 312, 8},
    {"recorded 41", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1222640644u, 1152444999u, {vtol_patrol_motion, 0}, 20085930, 1508747994, -951525031, 39, 7654u, 1267719481, 127u, 151257088u, 216u, 100, 0u, 3, 54u, -30, 6u, 3347772365u, {vtol_patrol_target, 0}, 20089700, 51125763, -951521486, -8641, -23697, -1, 99, -1, 1184060283u, {-1, 0}, 155u, 551259111, 336933587, 574575443, 16777617u, 111u, 16797229u, 256, 32767, 1179648, 0, 1000u, 5, false, 0, 314, 11, 320, 1},
    {"recorded 43", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3184984384u, 1683199161u, {-1, 0}, 666863119, 65260526, 31351414, 0, 62033u, 1725677155, 127u, 151912448u, 30u, 50, 65536u, 294, 56u, 7, 0u, 1266324480u, {vtol_patrol_target, 0}, 666861014, 585039485, 47226316, 1987, 6506, 2147483647, -605161551, 0, 117598698u, {-1, 0}, 242u, 638945965, 44941893, 15734241, 16779649u, 161u, 53122u, 32767, 256, 589824, 1725677155, 0u, 0, false, 0, 325, 2, 321, 1},
    {"recorded 44", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 180227156u, 92710197u, {vtol_patrol_motion, 0}, 382834198, -1885933701, 1072865326, 0, 25677u, 0, 15u, 151257088u, 32768u, 50, 67585u, 1347419301, 160u, 0, 4u, 1932655158u, {vtol_patrol_target, 0}, 363101700, -1685242791, 942147860, -24552, 2804, -1, 0, 0, 805342222u, {-1, 0}, 65u, -720937999, 662684293, 55912287, 16777587u, 32u, 16801144u, 0, 32767, 2, 0, 0u, 0, false, 0, 327, 2, 322, 1},
    {"recorded 47", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 129302532u, 655107551u, {vtol_patrol_motion, 0}, 1272897176, 954440241, 648820017, 5, 6425u, 32767, 6u, 151257088u, 42u, 4954, 67584u, 5, 235u, 0, 5u, 514047170u, {vtol_patrol_target, 0}, 1296247694, 949762263, 55875996, -12944, -24342, -1, 100, 0, 4066436317u, {-1, 0}, 35u, 148840799, 48152878, -1720115655, 16780179u, 18u, 16840787u, 32767, 256, 2, 32767, 1000u, 1, false, 0, 329, 16, 323, 11},
    {"recorded 51", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1804863488u, 398231975u, {-1, 0}, 670681106, 828212309, 38754342, 1, 15119u, 432896294, 127u, 151261184u, 32768u, 0, 2048u, 3, 59u, 30, 0u, 338861263u, {-1, 0}, 738297054, 46890355, 341253601, 31814, 577, 2, -1, 0, 3981049903u, {-1, 0}, 187u, 1013907788, 1994643777, 55125817, 16778722u, 88u, 16825521u, 256, 32767, 196608, 163654574, 4294967040u, 7, true, 1525759773u, 345, 0, 334, 2},
    {"recorded 53", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3275688064u, 752400243u, {vtol_patrol_motion, 0}, 685447840, 1341055188, 719451708, -1, 5721u, 2051924170, 128u, 151650304u, 65535u, 0, 67584u, 3, 36u, -30, 5u, 1854053586u, {-1, 0}, 39589972, 1965063776, 15663951, -8265, 624, 0, 101, 0, 3985636592u, {-1, 0}, 138u, 1414643925, 19878997, 17116781, 16779443u, 187u, 83895856u, 1773, 256, 7476, 0, 123456u, 0, true, 1207170565u, 345, 0, 336, 6},
    {"recorded 54", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1786185857u, 597741455u, {vtol_patrol_motion, 0}, 43039594, 38081859, 443874464, 32767, 39404u, 0, 1u, 151257088u, 3u, 27056, 67584u, 12333, 103u, -30, 255u, 688032703u, {vtol_patrol_target, 0}, 61135846, 33617181, 149153976, -11354, -29933, -1, 0, 0, 3764445238u, {-1, 0}, 176u, 17034763, 1047602705, 1711806017, 16780338u, 2266u, 67140031u, 256, 32767, 7476, 0, 2352028385u, 0, false, 0, 345, 13, 342, 6},
    {"recorded 55", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3922460688u, 964151723u, {vtol_patrol_motion, 0}, 337797625, 64226297, 35758064, -1, 28210u, 32767, 1u, 150994944u, 3u, 0, 0u, 1, 49u, 1, 6u, 542808922u, {-1, 0}, 337794418, 24864964, 5695813, 26286, 3653, 2, 0, 0, 4158934779u, {-1, 0}, 192u, 999342835, 382135003, 1281283188, 16779251u, 2131u, 16778920u, 32767, 256, 455, 32767, 0u, 5, false, 0, 358, 0, 348, 5},
    {"recorded 56", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 4173334528u, 737612337u, {vtol_patrol_motion, 0}, 929840569, 1836900084, 28644906, -1, 38818u, 1990026035, 128u, 150994944u, 2u, 10629, 67584u, 942, 107u, 1, 2u, 2016674047u, {vtol_patrol_target, 0}, 929836829, 932220387, 28648433, 19416, -7276, -2056745220, 0, 70000, 3327872254u, {vtol_patrol_linked, 0}, 129u, 1412724821, 161806662, 310817284, 16777747u, 2190u, 16822484u, 32767, 4096, 1, 1990026035, 4294967040u, 0, false, 0, 358, 13, 353, 6},
    {"recorded 58", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1730150416u, 2014668843u, {vtol_patrol_motion, 0}, 476500715, 47970449, 39739119, -1, 63788u, 32767, 4u, 151257088u, 32768u, 1, 2048u, 0, 182u, 2, 6u, 3473498390u, {-1, 0}, 820635496, 64896092, 13263417, 15082, 32151, 793814681, 449737242, 0, 2636758500u, {-1, 0}, 145u, 297058127, 1801234523, 1626202232, 16779169u, 242u, 57352u, 32767, 256, 196608, 32767, 80716523u, 2, true, 1164582052u, 371, 5, 359, 8},
    {"recorded 61", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 852033553u, 55820291u, {vtol_patrol_motion, 0}, 54559126, 2074671010, 1399488994, 0, 51527u, 1364154117, 128u, 151257088u, 2u, 0, 67584u, -956936232, 101u, -1, 128u, 3865095585u, {vtol_patrol_target, 0}, 54561695, 1058017379, 1978021527, -12896, 11568, 1, 99, 0, 2218333551u, {-1, 0}, 194u, 401914258, 394759585, 60914619, 16780099u, 187u, 83923962u, 3232, 256, 589824, 1550960978, 0u, 7, false, 0, 376, 13, 367, 7},
    {"recorded 63", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3449159936u, 913345227u, {vtol_patrol_motion, 0}, 1018066838, 62250368, 701501072, 0, 41638u, 156254528, 255u, 151257088u, 12624u, 31692, 2049u, 0, 184u, -1, 8u, 720698580u, {vtol_patrol_target, 0}, 1009062261, 46202888, 781944949, 30066, 16263, -1, 0, 0, 2756905586u, {-1, 0}, 185u, 133267388, 22867008, 1112746858, 16777906u, 2132u, 83946810u, 17640, 0, 458759, 156254528, 4220006257u, 0, false, 0, 389, 13, 374, 6},
    {"recorded 64", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 51838992u, 1681515041u, {vtol_patrol_motion, 0}, 14901802, 1492274927, 192361048, 1, 16877u, 0, 255u, 151523328u, 65535u, 412, 65537u, 32767, 226u, 30, 4u, 336715699u, {vtol_patrol_target, 0}, 755022143, -24136664, 1106790401, -24055, 23346, 1, 101, 1596967244, 3538222313u, {-1, 0}, 163u, 71493953, 27481592, 50739630, 16779747u, 251u, 16786630u, 256, 7294, 7476, 0, 0u, 2, false, 0, 402, 14, 380, 6},
    {"recorded 67", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 473237504u, 68242031u, {vtol_patrol_motion, 0}, 256224576, 1028510863, 41025913, 20, 27157u, 1383826903, 255u, 0u, 2u, 32767, 67585u, 29948, 191u, 30, 5u, 2157284024u, {vtol_patrol_target, 0}, 23835689, 473636107, 56636677, -5302, -24222, 2, 100, 0, 1792827708u, {vtol_patrol_linked, 0}, 145u, 27730939, 941863791, 833197459, 16779603u, 249u, 16802427u, 32767, 32767, 7476, 1383826903, 1000u, 7, false, 0, 416, 0, 386, 0},
    {"recorded 68", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2035026240u, 1592556505u, {vtol_patrol_motion, 0}, 1733698105, 447040402, 1272653611, 1, 57700u, 32767, 247u, 151257088u, 37791u, 50, 67584u, -3, 46u, -30, 2u, 1808980103u, {-1, 0}, 1733698082, 166171050, 832362504, -20890, 13773, 2, -1904041916, 0, 2332643693u, {-1, 0}, 72u, 41901005, 15828615, 364365627, 16780755u, 44u, 67160058u, 4096, 11578, 455, 32767, 123456u, 0, false, 0, 416, 3, 386, 1},
    {"recorded 70", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2239105026u, 1177910259u, {vtol_patrol_motion, 0}, 13830180, 21435369, 16911328, 2, 50670u, 588351056, 1u, 0u, 65535u, 50, 2048u, -3, 248u, 7, 8u, 4031673600u, {-1, 0}, 225757072, 47555472, 48105756, -7573, -21504, 0, -1, 0, 937193811u, {-1, 0}, 190u, 44376783, -748672813, 938995243, 16778643u, 143u, 16827779u, 32767, 0, 196608, 93148590, 1143676930u, 7, false, 0, 419, 0, 387, 0},
    {"recorded 72", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1293486080u, 978617395u, {vtol_patrol_motion, 0}, -507738074, 55540262, -160186828, 5, 60468u, 700569052, 128u, 151257088u, 32768u, 100, 0u, 2, 60u, 30, 128u, 3617403686u, {vtol_patrol_target, 0}, -516436511, 557548299, -160187718, 28091, 27345, 0, 99, 50, 857890047u, {-1, 0}, 248u, 1228249711, 17593570, 57007907, 16779728u, 2159u, 12084u, 256, 256, 317167, 32767, 0u, 5, false, 0, 419, 0, 387, 6},
    {"recorded 73", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 945553553u, 313985281u, {vtol_patrol_motion, 0}, 935494899, -950863996, 343931490, 5, 5879u, 810372800, 4u, 151257088u, 0u, 10719, 67585u, 3, 101u, -30, 2u, 3208701713u, {vtol_patrol_target, 0}, -1322700702, 181583747, 319915315, 22256, -22374, 3, -1, -1, 1930105256u, {vtol_patrol_linked, 0}, 16u, 822217390, 45420487, 62235940, 16781187u, 36u, 83918645u, 256, 32767, 65536, 470443913, 123456u, 5, false, 0, 419, 12, 393, 1},
    {"recorded 74", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2362901377u, 2015856571u, {vtol_patrol_motion, 0}, 48953682, 1045858281, 1381013967, -1, 60053u, 1249556446, 230u, 151650304u, 317u, 18628, 2048u, 3, 90u, 2, 5u, 96119948u, {vtol_patrol_target, 0}, 48952408, 40690027, 1381009899, -6207, 7427, -1, 100, 0, 3933106637u, {-1, 0}, 18u, 1574112676, 735075148, 23384735, 16782691u, 2109u, 16825256u, 10430, 32767, 589824, 1249556446, 4294967040u, 5, false, 0, 431, 0, 394, 5},
    {"recorded 76", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2294153748u, 247660005u, {vtol_patrol_motion, 0}, 139237718, 58276420, 432160453, 2, 16623u, 591109409, 6u, 151912448u, 28017u, 32767, 134219777u, 14329, 176u, 4419, 128u, 2666952225u, {-1, 0}, 113647553, 62001820, -16598189, 18102, 29993, -2003949422, 99, 0, 1869239428u, {-1, 0}, 112u, 45038397, 184450228, 12617795, 16778787u, 39u, 16813833u, 32767, 4096, 65536, 1107823987, 123456u, 0, true, 598396149u, 431, 0, 399, 6},
    {"recorded 78", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 782960656u, 1805388761u, {vtol_patrol_motion, 0}, 467118032, 88200831, 1915305664, -1, 36814u, 1438127522, 127u, 150994944u, 0u, 1, 2048u, 32767, 249u, 1, 1u, 2968228143u, {-1, 0}, 1348471107, -479330547, 34746035, 10759, -13398, 0, 99, 0, 4075692677u, {-1, 0}, 56u, 378421059, 1470175960, -1878730248, 16780513u, 2136u, 67119088u, 3821, 0, 455, 32767, 0u, 5, false, 0, 431, 0, 405, 6},
    {"recorded 79", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3753639945u, 469654043u, {vtol_patrol_motion, 0}, 22926540, 25097049, 63926258, 32767, 22755u, 0, 0u, 151257088u, 3u, 10630, 67584u, 5, 234u, -30, 7u, 4077139975u, {vtol_patrol_target, 0}, 22924438, 23639850, 14479528, 15085, 29385, -1440424379, 0, 70000, 2110972051u, {-1, 0}, 170u, 1606959085, 909844900, 349761337, 16779187u, 94u, 16834080u, 256, 32767, 1179648, 0, 0u, 5, false, 0, 431, 0, 411, 5},
    {"recorded 93", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1485963265u, 888196131u, {vtol_patrol_motion, 0}, -2119496171, 1777773042, -267985959, 5, 19033u, 32767, 1u, 0u, 45630u, 23703, 2048u, 32767, 232u, 2, 4u, 1771602676u, {-1, 0}, -2136282989, 41281559, 2047393045, -27377, 28300, 0, 1531156845, 0, 1036172697u, {-1, 0}, 250u, 50655457, -1888563521, 610465487, 16778371u, 2058u, 67156122u, 6529, 12919, 385454, 32767, 1513001324u, 7, false, 0, 431, 0, 416, 0},
    {"recorded 96", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2493710596u, 125682941u, {vtol_patrol_motion, 0}, 50868008, 39995941, 31715894, 5, 48196u, 1075997411, 6u, 151261184u, 2u, 100, 2048u, 0, 47u, 0, 6u, 3988379446u, {vtol_patrol_target, 0}, 50869827, 37138317, 31718308, 18995, -13969, 0, 1, 0, 486509657u, {-1, 0}, 16u, 60038119, -1329696524, 762458268, 16777235u, 9u, 83899474u, 19578, 4096, 7476, 1075997411, 4294967040u, 8, true, 1376764386u, 431, 11, 416, 3},
    {"recorded 107", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2385510406u, 374323729u, {vtol_patrol_motion, 0}, 1740503312, 44363325, -28108141, -1, 45496u, 1663733458, 127u, 151257088u, 378u, 5595, 0u, 3, 176u, 7, 6u, 1660567613u, {vtol_patrol_target, 0}, 1740505022, 1965164876, -42426217, -14173, 7829, 1, 99, 70000, 1998111293u, {-1, 0}, 162u, 718110048, 52741213, 66844829, 16777795u, 2197u, 67150464u, 0, 0, 589824, 32767, 1000u, 5, false, 0, 442, 0, 419, 6},
    {"recorded 114", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3669753876u, 1672859617u, {vtol_patrol_motion, 0}, 19499903, 1030802735, 58535937, 1, 26215u, 0, 255u, 151257088u, 32768u, 21146, 67584u, 204, 122u, 2, 5u, 406409643u, {vtol_patrol_target, 0}, 35791082, 935787062, 829165555, 27438, -16097, 1, 99, 0, 4203251079u, {-1, 0}, 42u, 592335456, 49451386, 23043524, 16779713u, 226u, 39258u, 4096, 32767, 857863631, 0, 0u, 7, true, 895676395u, 442, 12, 425, 7},
    {"recorded 120", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 642779137u, 1893606785u, {vtol_patrol_motion, 0}, 1473363382, 43225596, 2004013646, 1, 17223u, 1899868197, 127u, 0u, 0u, 25394, 2048u, 3, 117u, 7, 7u, 388729290u, {-1, 0}, 1473365857, 384652536, 2018588864, -19073, 8839, 1, 101, 70000, 1815654560u, {vtol_patrol_linked, 0}, 169u, 50613491, 15340237, 495100459, 3523u, 124u, 39645u, 4096, 256, 455, 1899868197, 2011217438u, 7, false, 0, 454, 0, 432, 0},
    {"recorded 128", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1872103684u, 1205082657u, {vtol_patrol_motion, 0}, 455759051, 406479026, 40655049, 52, 20748u, 1487754374, 128u, 151257088u, 2u, 13188, 2049u, -3, 246u, 7, 8u, 1431650615u, {-1, 0}, 455755037, 547333052, 40656601, -9795, -24134, 0, 100, 0, 3894535288u, {-1, 0}, 153u, 1838249015, 1671306866, 51493760, 16781201u, 149u, 83909973u, 24972, 7960, 589824, 1487754374, 749811398u, 7, true, 905941342u, 454, 0, 432, 2},
    {"recorded 139", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1063780481u, 674291433u, {vtol_patrol_motion, 0}, 706042459, 442218015, 44345913, 2, 41140u, 0, 4u, 151650304u, 32768u, 50, 67585u, 5, 33u, 2, 4u, 2056515010u, {vtol_patrol_target, 0}, 21580741, 446091488, -1786999542, -29705, -19847, 1, 100, 0, 1623911496u, {-1, 0}, 195u, 890378216, 38663905, -1960246656, 16778755u, 2050u, 67133865u, 32767, 5658, 7476, 0, 4294967040u, 0, false, 0, 454, 13, 434, 6},
    {"recorded 142", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3167685776u, 822714279u, {vtol_patrol_motion, 0}, 588071273, 1934494130, 58640687, 1, 7470u, 620063717, 5u, 151257088u, 3u, 32496, 2049u, 24252, 245u, 2, 7u, 1740867591u, {-1, 0}, 588072691, 656847088, 1178302678, -31539, 15271, 2, 101, 0, 276334169u, {-1, 0}, 138u, 4970568, 684923511, 928682995, 16782242u, 44u, 31864u, 256, 32767, 65536, 620063717, 368814382u, 5, false, 0, 467, 0, 440, 6},
    {"recorded 144", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 434700420u, 745154657u, {vtol_patrol_motion, 0}, 1911204980, 1261789665, 935438344, -1, 21745u, 509378519, 0u, 151912448u, 2u, 0, 67584u, 1920, 176u, -30, 8u, 1209548713u, {vtol_patrol_target, 0}, 1942933274, 1193688445, 953190642, -8474, 27535, -1, 0, 0, 3535791456u, {-1, 0}, 19u, 31626382, 1139682307, 60832862, 16779170u, 2239u, 16830405u, 6573, 20758, 1179648, 0, 0u, 7, false, 0, 467, 12, 446, 2},
    {"recorded 151", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2875328513u, 1000088563u, {vtol_patrol_motion, 0}, 339123034, 1550304952, 48591603, 17, 59160u, 0, 127u, 151257088u, 0u, 100, 1u, 32767, 55u, -1, 128u, 2343768767u, {vtol_patrol_target, 0}, 333715872, 310881435, 79730205, -5390, -25757, 2147483647, 828474638, 70000, 4130404379u, {-1, 0}, 211u, 483599985, 1541328347, 60368314, 16779024u, 2113u, 67129296u, 0, 0, 1, 0, 1000u, 5, false, 0, 479, 0, 448, 5},
    {"recorded 154", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2972909697u, 1281659029u, {-1, 0}, 1031868505, 28990645, 1325263102, -1, 46164u, 32767, 64u, 150994944u, 3u, 1, 134219776u, 9014, 62u, -1, 0u, 885825064u, {vtol_patrol_target, 0}, 62145698, 42768579, 41968967, 10041, -7172, 0, -1, 0, 303470904u, {vtol_patrol_linked, 0}, 202u, -1608402665, 49829656, 1865630841, 16779379u, 2089u, 16805641u, 256, 256, 2, 32767, 4294967040u, 7, false, 0, 479, 12, 453, 7},
    {"recorded 155", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3184134164u, 586851665u, {vtol_patrol_motion, 0}, 63980890, -439139018, -388923033, 32767, 36060u, 32767, 1u, 151257088u, 0u, 0, 65537u, -3, 172u, 2, 1u, 142743823u, {-1, 0}, 94499921, 881806033, -388925383, 4226, -7190, 0, 100, 0, 2935478676u, {-1, 0}, 114u, 645019562, 61034596, 925297435, 16779283u, 2226u, 5687u, 0, 14695, 2, 32767, 987467689u, 1, true, 1971026631u, 491, 2, 460, 10},
    {"recorded 158", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 151650689u, 814104519u, {vtol_patrol_motion, 0}, 212380650, 26065283, 17426997, 32767, 44034u, 1714220072, 1u, 0u, 143u, 0, 2048u, -1613748242, 247u, -1, 1u, 147549435u, {-1, 0}, 1994798108, 702358234, 17423079, -20322, 25203, 0, 101, 5000, 3242602549u, {-1, 0}, 43u, 828274650, 56636557, 1923176034, 16779859u, 2256u, 64112u, 0, 9555, 589824, 1714220072, 0u, 7, false, 0, 493, 0, 470, 0},
    {"recorded 159", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3472687232u, 1562743473u, {vtol_patrol_motion, 0}, 453518034, 1340127926, 286958249, (-32767 - 1), 8739u, 1458558935, 6u, 151257088u, 5037u, 100, 2048u, 1221891295, 63u, -1, 4u, 270454819u, {vtol_patrol_target, 0}, 49551584, 458798201, 286955936, 23550, 17705, -1, 99, 70000, 1226457333u, {-1, 0}, 18u, 1381157708, 700436506, 52126672, 16777779u, 2230u, 16832448u, 256, 0, 1179648, 0, 788857271u, 0, true, 1304547901u, 493, 12, 470, 6},
    {"recorded 170", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3415672961u, 667876695u, {vtol_patrol_motion, 0}, 65309828, 734650294, 975833545, (-32767 - 1), 49564u, 1698962383, 128u, 151912448u, 18722u, 0, 2048u, 5, 232u, 1, 4u, 1051996946u, {vtol_patrol_target, 0}, 65306109, 743022130, 958770961, -28988, -32287, 2, -597495349, 0, 203568893u, {-1, 0}, 154u, -266964586, 1509154833, 55798777, 16778529u, 2255u, 67113911u, 17137, 0, 1179648, 1698962383, 1000u, 2, true, 106589996u, 505, 16, 476, 6},
    {"recorded 171", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3544580485u, 1632117325u, {vtol_patrol_motion, 0}, 501525761, 27495659, 1715495774, 51, 59635u, 0, 6u, 151257088u, 32768u, 32767, 2049u, 3, 42u, 30, 0u, 3034636750u, {-1, 0}, 501528471, 696668419, 1409185909, 15146, 26107, 3, 100, 0, 2130882649u, {-1, 0}, 99u, -818009492, 15818222, 1172712810, 16779987u, 153u, 83943053u, 4096, 6388, 1, 0, 4294967040u, 8, true, 1187258144u, 521, 0, 482, 3},
    {"recorded 174", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1386349056u, 1582388083u, {vtol_patrol_motion, 0}, 1172685224, 1771407176, 1092676113, 32767, 21316u, 0, 255u, 151257088u, 3u, 1, 2048u, 32767, 121u, 7, 3u, 3951873452u, {vtol_patrol_target, 0}, 1199172389, 1358358694, 19874798, -12979, -22875, 3, 1360147317, 0, 3920879948u, {-1, 0}, 43u, 2037342008, 1475918158, 25883402, 16778899u, 229u, 83948254u, 32767, 3388, 65536, 0, 4294967040u, 1, true, 759026533u, 521, 11, 485, 2},
    {"recorded 176", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2538143760u, 2078516441u, {vtol_patrol_motion, 0}, 57630729, 705969747, 946204102, 32767, 40808u, 1444077170, 127u, 151650304u, 2u, 167, 1u, -1, 252u, 7, 1u, 2178845482u, {-1, 0}, 57629076, 1945911744, 456170346, -7747, 13116, 0, 99, 70000, 1776051622u, {-1, 0}, 177u, 21536376, -1194035904, 723820292, 16781058u, 56u, 16830938u, 12238, 0, 589824, 810052099, 518889732u, 8, true, 509338138u, 532, 0, 487, 3},
    {"recorded 181", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 217645077u, 268696773u, {vtol_patrol_motion, 0}, 69044045, -212461918, 437705346, 0, 40677u, 799736004, 127u, 134217728u, 0u, 358, 2048u, 19693, 54u, 30, 5u, 3316852165u, {-1, 0}, 69046270, 1409354725, 413285960, -32138, -10824, 0, 100, 1533405264, 1193952345u, {-1, 0}, 75u, 30926611, 1799452310, 704727529, 16777891u, 108u, 16809290u, 19514, 0, 1179648, 1811025496, 0u, 7, false, 0, 532, 1, 490, 7},
    {"recorded 190", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1493827648u, 867842491u, {vtol_patrol_motion, 0}, 617460457, -705944716, 39516794, 5, 27560u, 191879738, 128u, 151912448u, 0u, 32767, 67585u, 0, 191u, 0, 6u, 1106024342u, {vtol_patrol_target, 0}, 619042536, 1212748951, 39516156, 30963, -21284, 1, -1, 0, 2561181006u, {-1, 0}, 32u, 411544112, 92654770, 48317975, 16778531u, 2088u, 36056u, 256, 18047, 196608, 191879738, 1000u, 0, false, 0, 533, 3, 497, 1},
    {"recorded 192", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 802883584u, 226016289u, {vtol_patrol_motion, 0}, 50422152, -656521533, 595627512, 1, 57437u, 690249080, 0u, 151650304u, 0u, 50, 0u, 0, 63u, 15838, 7u, 3140608963u, {vtol_patrol_target, 0}, 56900157, 37903369, 29032869, -6947, 30305, 2147483647, -1328070646, 0, 3317424318u, {-1, 0}, 184u, 643227399, 45868757, 60680064, 16781234u, 231u, 16793224u, 8557, 0, 64835496, 690249080, 0u, 0, false, 0, 536, 12, 498, 6},
    {"recorded 201", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1385037952u, 1825459371u, {vtol_patrol_motion, 0}, 877849961, 549054701, 303237031, 9, 55972u, 32767, 5u, 151257088u, 0u, 100, 2049u, 32767, 185u, 20165, 2u, 1129368888u, {vtol_patrol_target, 0}, 892565426, 630353635, 889236934, -13358, 14425, 3, 100, 70000, 4009570729u, {-1, 0}, 224u, 129471402, 27501645, -1541758264, 16777809u, 2102u, 22950u, 32767, 256, 641504822, 32767, 3830992097u, 7, true, 1544267355u, 548, 12, 504, 7},
    {"recorded 207", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 146342212u, 1571146509u, {vtol_patrol_motion, 0}, 52741668, 722429806, 20000159, 0, 42560u, 0, 1u, 134217728u, 0u, 32767, 2049u, 1341, 62u, -1, 5u, 3448157677u, {vtol_patrol_target, 0}, 707547149, -1154426868, 19999885, -30823, 9216, 2, 0, -1594854864, 924453356u, {-1, 0}, 154u, 283245230, 55933161, 814312004, 16779682u, 163u, 67122074u, 4096, 16545, 65536, 0, 0u, 0, false, 0, 560, 1, 511, 1},
    {"recorded 214", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3729064064u, 756053029u, {vtol_patrol_motion, 0}, 2099217281, 302092784, -1151266225, 45, 9732u, 1509475891, 4u, 151650304u, 1u, 100, 67585u, 0, 191u, 2, 3u, 2649701770u, {-1, 0}, 2099214807, 740113013, 1091402202, 25025, 24167, 2, 99, 0, 1245077549u, {-1, 0}, 202u, 27359628, 1788621252, 41537009, 16777731u, 195u, 83899175u, 32767, 32767, 2, 32767, 4294967040u, 8, true, 322519104u, 561, 0, 512, 3},
    {"recorded 216", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1955332736u, 1473108951u, {vtol_patrol_motion, 0}, 66379730, 267955495, 1501613691, 3, 6730u, 1679413213, 158u, 151257088u, 0u, 50, 2049u, 0, 254u, 1, 0u, 962066734u, {vtol_patrol_target, 0}, 66380386, 1729056800, 1501614030, 17285, 19573, 0, 99, 50, 2783484274u, {-1, 0}, 41u, 1524822703, 34327530, 39026709, 16778672u, 2087u, 16822599u, 4096, 32767, 1179648, 0, 1374359449u, 5, false, 0, 561, 0, 515, 5},
    {"recorded 223", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 145096833u, 1089671131u, {vtol_patrol_motion, 0}, 35393211, 5187391, 884615836, 5, 29171u, 1964552288, 255u, 151650304u, 0u, 532, 2048u, -1, 236u, -1, 4u, 2996648118u, {-1, 0}, 26781594, 53543460, 34830396, 16001, -7295, 1, 99, 2022105080, 2289144292u, {-1, 0}, 202u, 2105654154, 1508227668, 67081002, 16779235u, 81u, 83947396u, 0, 256, 682054, 1964552288, 1000u, 2, true, 362157101u, 561, 4, 520, 6},
    {"recorded 224", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2455503104u, 257706673u, {vtol_patrol_motion, 0}, 443550826, 1716516121, 58876746, 1, 55012u, 1589537210, 0u, 151257088u, 3u, 100, 2048u, -1, 186u, 1, 3u, 1617124561u, {vtol_patrol_target, 0}, 414361012, 645436193, 369002734, 11044, 12073, 2, 99, 0, 3000485878u, {-1, 0}, 235u, 59956362, 1232998694, 234648641, 16777378u, 130u, 26283u, 256, 10101, 2, 0, 123456u, 0, false, 0, 565, 13, 526, 6},
    {"recorded 225", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 407699461u, 1768855519u, {vtol_patrol_motion, 0}, 64572147, 35407389, 1299016906, 0, 64158u, 0, 0u, 0u, 65535u, 1, 67585u, -3, 117u, -30, 3u, 1452977383u, {vtol_patrol_target, 0}, 64574905, 1813943994, 1299020865, -6540, -23516, 0, 1, 0, 2670600546u, {-1, 0}, 251u, 576029267, -1663243346, 615024254, 16780929u, 2048u, 49358u, 0, 256, 7476, 0, 1000u, 7, false, 0, 578, 0, 532, 0},
    {"recorded 228", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 4103798849u, 955230071u, {vtol_patrol_motion, 0}, 549337526, 646094214, 51508376, 2, 9492u, 831234295, 0u, 151261184u, 3u, 273, 2049u, -1, 55u, -1, 9u, 736139726u, {-1, 0}, 576903723, 19764021, 30758853, -12722, 3972, 3, 0, 0, 2594013493u, {-1, 0}, 121u, 55206390, 108684426, 142604990, 16780531u, 22u, 16805829u, 22254, 32767, 589824, 0, 3378261760u, 0, false, 0, 578, 5, 532, 1},
    {"recorded 232", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1988493440u, 1694327639u, {vtol_patrol_motion, 0}, 63839993, 48160485, 1471286585, 1, 40665u, 386972834, 127u, 151257088u, 2u, 32767, 2048u, -3, 250u, 1, 8u, 3489169036u, {vtol_patrol_target, 0}, 19308308, -67771, 14943824, 23954, -22828, 0, 1, 554966781, 3895323751u, {-1, 0}, 233u, 490176963, 42654342, 95047304, 16780259u, 2155u, 16808297u, 25354, 0, 7476, 0, 1000u, 7, true, 931469453u, 583, 12, 533, 7},
    {"recorded 247", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 6750864u, 683334815u, {vtol_patrol_motion, 0}, 21161499, 17414925, 56072451, 32767, 25052u, 32767, 5u, 151257088u, 65535u, 1534, 67585u, 27725, 39u, -1, 0u, 435974030u, {vtol_patrol_target, 0}, -7461602, 16826275, -554550328, -4309, -3518, 2, 787649739, 0, 3768218962u, {-1, 0}, 201u, 531771455, 627175393, -569864610, 16780595u, 2131u, 16780657u, 10851, 4096, 2, 32767, 123456u, 1, false, 0, 595, 11, 540, 3},
    {"recorded 250", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 719388684u, 417731923u, {-1, 0}, 208341216, 1636300477, 26728100, (-32767 - 1), 55013u, 32767, 30u, 151650304u, 0u, 558, 67585u, 0, 241u, 0, 0u, 2882833805u, {vtol_patrol_target, 0}, 1616934575, 724188808, 30031931, -30737, -6728, 0, 0, 70000, 1378978216u, {-1, 0}, 107u, 283127419, 501274400, 12855345, 16778499u, 2071u, 83932397u, 27078, 256, 455, 32767, 123456u, 5, false, 0, 606, 0, 543, 6},
    {"recorded 260", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3511353472u, 483177265u, {vtol_patrol_motion, 0}, 18530214, 29607888, 737730226, 32767, 9966u, 2114951220, 128u, 151650304u, 65535u, 50, 67585u, 1809895199, 43u, -1, 4u, 4158712279u, {vtol_patrol_target, 0}, 40436111, 53556977, 707795079, 19997, 7298, 1, 99, 0, 2301001960u, {-1, 0}, 121u, 132646895, 945000527, 24203377, 16779683u, 253u, 67165527u, 32767, 256, 196608, 2114951220, 123456u, 8, true, 1124623548u, 606, 12, 549, 3},
    {"recorded 264", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 901777553u, 542715011u, {vtol_patrol_motion, 0}, 52535525, 877721561, 582067236, 1, 24241u, 0, 127u, 151257088u, 65535u, 50, 2048u, 0, 119u, 7, 2u, 978327632u, {-1, 0}, 985352426, 676572980, 807081519, 1183, -29400, -1, 100, 170590120, 1871101432u, {-1, 0}, 176u, 2006436064, 254500519, 405536991, 16778083u, 36u, 67163483u, 256, 4096, 1, 0, 1000u, 8, true, 1048141068u, 618, 0, 552, 3},
    {"recorded 267", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 285147136u, 860104025u, {vtol_patrol_motion, 0}, 35820671, 1044870399, 454217814, 32767, 24096u, 1193279385, 127u, 151257088u, 32707u, 549, 67585u, 1, 44u, -30, 8u, 2703548972u, {vtol_patrol_target, 0}, 58738927, 37451037, 480701078, 31343, -6689, 0, -1, 937674483, 2477865185u, {-1, 0}, 64u, 625778509, 674271648, 849489795, 16780115u, 55u, 83910957u, 32767, 23180, 589824, 32767, 2841508408u, 7, false, 0, 618, 13, 555, 7},
    {"recorded 273", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1281097857u, 823349363u, {vtol_patrol_motion, 0}, 390762017, -617563085, 148244878, 5, 4913u, 0, 127u, 0u, 0u, 1, 2049u, 2899, 167u, 0, 9u, 1702777857u, {-1, 0}, 378448522, 376625984, 143682851, 5656, -12404, 1446865494, 99, 0, 3607724298u, {-1, 0}, 0u, 1762554610, 840116744, 59912072, 16779282u, 172u, 16818669u, 1611, 32767, 1179648, 0, 4294967040u, 7, false, 0, 631, 0, 562, 0},
    {"recorded 274", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1632174080u, 1739897243u, {vtol_patrol_motion, 0}, 1420287786, 40263481, 430365402, 0, 32882u, 0, 5u, 151912448u, 32768u, 2520, 2048u, 1, 189u, 0, 4u, 1574631156u, {-1, 0}, 919123113, 53316952, 420573540, -15380, 24589, 1, 0, 0, 406556811u, {-1, 0}, 227u, 762868251, 1158802788, -1528040682, 16777907u, 2213u, 67121598u, 32767, 0, 330808875, 0, 1000u, 8, true, 75582194u, 631, 0, 562, 7},
    {"recorded 275", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2179530772u, 683273093u, {vtol_patrol_motion, 0}, 367565274, 805218542, 189037073, -1, 1018u, 143556763, 0u, 151650304u, 32768u, 23, 67585u, 5, 251u, 0, 2u, 3012743660u, {vtol_patrol_target, 0}, 367567131, -138043227, 189036335, 25444, -27713, 3, 403315867, 0, 4088967480u, {-1, 0}, 58u, 46224663, 712222747, 1761085037, 16777971u, 2184u, 16779137u, 256, 0, 65536, 0, 4294967040u, 7, false, 0, 631, 13, 569, 7},
    {"recorded 290", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2598436885u, 1767753889u, {vtol_patrol_motion, 0}, 894129254, 28149197, 20264442, 32767, 7741u, 1268957708, 0u, 151650304u, 0u, 1, 67585u, 3, 100u, 17572, 6u, 1973760152u, {vtol_patrol_target, 0}, 861759407, 130630953, 27300240, -31456, -422, 2, -1, 0, 2779980226u, {vtol_patrol_linked, 0}, 243u, 983529885, 1436234738, 818352381, 16780962u, 98u, 67160603u, 256, 4096, 1, 1268957708, 766747878u, 7, false, 0, 644, 13, 576, 7},
    {"recorded 294", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3316449280u, 1677724455u, {vtol_patrol_motion, 0}, 151582987, -822550467, -342807106, -1, 9023u, 32767, 127u, 151257088u, 2u, 450, 67585u, 0, 177u, -1, 4u, 4172091575u, {vtol_patrol_target, 0}, 151584131, 1596392412, 454033159, -4555, -14288, 2147483647, 0, 70000, 3777087940u, {-1, 0}, 193u, 997434104, 606966282, 885953970, 16778353u, 64u, 19431u, 0, 256, 65536, 32767, 123456u, 4, true, 804794246u, 657, 20, 583, 6},
    {"recorded 296", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3111190673u, 615075865u, {vtol_patrol_motion, 0}, 333049153, -1420042765, 670100981, -1, 44766u, 0, 4u, 151257088u, 0u, 32767, 67585u, 2, 99u, -1, 4u, 3949146143u, {vtol_patrol_target, 0}, 302707120, 1936744791, 669681052, 26600, -7196, 0, -1, 0, 739617110u, {-1, 0}, 16u, 940710345, -415254396, 1676580547, 435u, 53u, 16838456u, 0, 256, 65536, 0, 4294967040u, 5, false, 0, 677, 0, 589, 5},
    {"recorded 310", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3863740944u, 222541023u, {vtol_patrol_motion, 0}, 48447839, 18452649, 920841703, 5, 15216u, 505291151, 128u, 151257088u, 1u, 32767, 1u, 1592, 189u, -30, 5u, 1746071073u, {-1, 0}, 68826596, -204118463, 925645028, -32656, -15771, 2, -1, 0, 222056861u, {-1, 0}, 83u, 14857401, 191231779, 250844980, 16777394u, 41u, 48886u, 20099, 15890, 228306, 505291151, 123456u, 8, true, 1477944134u, 677, 0, 594, 3},
    {"recorded 321", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 981205124u, 350026797u, {vtol_patrol_motion, 0}, 563051921, 42730786, 1003728718, 5, 38097u, 1074081046, 127u, 151257088u, 32768u, 32767, 67584u, 13871, 36u, 2, 8u, 78983315u, {-1, 0}, 547297278, 37358804, 677693435, 27843, 20776, 0, 101, 0, 1397850814u, {-1, 0}, 50u, -1179386046, 706279717, 435310252, 16779810u, 105u, 67122900u, 4096, 256, 455, 1074081046, 0u, 5, false, 0, 677, 0, 597, 6},
    {"recorded 323", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2067202056u, 1094576213u, {vtol_patrol_motion, 0}, -1085209584, 282053653, 32793936, 2, 25334u, 1047714349, 255u, 151650304u, 0u, 1, 67585u, 0, 250u, 1, 3u, 2294456339u, {-1, 0}, -1088765938, 540748688, 32793218, 7871, 9115, 0, 0, 50, 2534792374u, {-1, 0}, 250u, 810098218, 28310843, 26561389, 16780739u, 2096u, 67127372u, 8656, 256, 1179648, 1741924002, 123456u, 5, false, 0, 677, 0, 603, 5},
    {"recorded 343", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3009742352u, 1047711137u, {vtol_patrol_motion, 0}, 240727498, 61174515, 36052526, -1, 48204u, 1691543639, 201u, 151650304u, 0u, 21962, 67584u, 0, 115u, 7, 4u, 2209345299u, {vtol_patrol_target, 0}, 959138046, 23004325, 36053264, -19024, -17640, 2147483647, 100, 0, 2962759845u, {-1, 0}, 57u, 55435608, 462272194, 1343850479, 16778546u, 2188u, 16820517u, 0, 256, 196608, 1691543639, 123456u, 1, false, 0, 677, 12, 608, 2},
    {"recorded 361", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 372441088u, 1955780653u, {vtol_patrol_motion, 0}, 107917416, -400422606, 687909081, 0, 36319u, 1696328731, 128u, 151257088u, 6u, 1, 67584u, 32767, 35u, -28467, 7u, 3410628080u, {vtol_patrol_target, 0}, 83050747, 771453232, 687907326, 2362, 23452, -524043621, 99, 0, 1339819730u, {-1, 0}, 209u, 60161290, 700429087, 703017565, 16780291u, 12u, 16786803u, 256, 256, 171314, 1150700751, 1000u, 0, true, 1420733989u, 689, 11, 610, 6},
    {"recorded 409", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 4135912065u, 1084371727u, {vtol_patrol_motion, 0}, 66935385, 1888691701, 552497486, 32767, 11862u, 1317333605, 5u, 151912448u, 310u, 32767, 2049u, 107899232, 56u, 7, 2u, 177453332u, {-1, 0}, 1408102231, 72358827, 536052622, -10588, -14460, -1, -229494526, 0, 256235940u, {-1, 0}, 147u, 110553529, 911109117, 13792195, 16779171u, 224u, 53328u, 0, 23886, 589824, 1317333605, 3801067186u, 0, true, 1489387247u, 700, 0, 616, 6},
    {"recorded 440", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 719652992u, 545674253u, {vtol_patrol_motion, 0}, 839025946, 849916459, 2024677351, -1, 8409u, 32767, 6u, 151650304u, 65535u, 50, 2048u, 32767, 33u, 0, 0u, 372667399u, {vtol_patrol_target, 0}, 809464336, 595034570, 2042532304, 6256, -6653, -1, -1, 0, 534722699u, {-1, 0}, 25u, 918989033, 2042084652, 51618426, 16780483u, 2153u, 16822824u, 256, 4096, 738114042, 32767, 3094264164u, 1, true, 1391997481u, 700, 12, 622, 3},
    {"recorded 443", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 835715076u, 824451367u, {vtol_patrol_motion, 0}, 1848573673, 528188612, 13311536, 24, 166u, 0, 128u, 151912448u, 3u, 32767, 2048u, 1507, 164u, 7, 1u, 3905525965u, {-1, 0}, 1848574764, 113333061, 56020184, 14333, -30875, 2, 99, 0, 2771563696u, {-1, 0}, 9u, -1773987450, 227772913, 870889254, 16777507u, 2097u, 16816635u, 32767, 32767, 455, 0, 123456u, 0, false, 0, 712, 1, 625, 6},
    {"recorded 444", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2054817792u, 454853845u, {vtol_patrol_motion, 0}, 762888732, 43583103, 778865284, 34, 20199u, 0, 5u, 0u, 3u, 552, 67585u, 2, 224u, -1, 0u, 1794773758u, {-1, 0}, 762885446, -178136305, 23069074, -5400, 51, 3, 101, 0, 1967198599u, {-1, 0}, 32u, 740986460, 529967585, 59371429, 16777251u, 2262u, 16812021u, 0, 32767, 589824, 0, 123456u, 7, false, 0, 713, 0, 631, 0},
    {"recorded 446", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3813933184u, 1260551197u, {vtol_patrol_motion, 0}, 749270676, 266528473, 44774372, 5, 58465u, 992900813, 5u, 151912448u, 304u, 17857, 2048u, 2, 169u, -30, 9u, 1921501560u, {vtol_patrol_target, 0}, 1013495327, -197158023, 44771015, -12960, -24946, 0, 99, 1500395901, 1746379895u, {-1, 0}, 217u, -567892701, 52445113, -1049105504, 16779107u, 2288u, 83939189u, 4096, 8355, 589824, 0, 0u, 8, true, 1157790324u, 713, 12, 631, 3},
    {"recorded 452", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 138479621u, 2038658793u, {vtol_patrol_motion, 0}, 42143993, 538430435, 771473104, 2, 15043u, 32767, 4u, 151257088u, 2u, 32767, 67585u, 2, 108u, 1, 0u, 1274670466u, {vtol_patrol_target, 0}, 2063017183, 1111659113, 781302068, -15600, -12447, 2147483647, -1, 70000, 2173045950u, {-1, 0}, 176u, 373161192, 254232145, 23498795, 16779139u, 2073u, 83944760u, 7003, 32767, 700146, 32767, 3565832041u, 0, false, 0, 725, 13, 634, 6},
    {"recorded 454", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2931621957u, 2137278299u, {vtol_patrol_motion, 0}, 46105310, -38159719, 26088673, 32767, 17054u, 0, 4u, 151257088u, 329u, 32767, 2049u, 786, 186u, 7, 8u, 3935371553u, {-1, 0}, 22963709, 718978599, 50855803, 24422, -27112, -1, 0, 0, 1068319790u, {-1, 0}, 125u, 59874532, 45777612, 2079835693, 16778387u, 239u, 38264u, 6578, 256, 65536, 0, 123456u, 0, false, 0, 738, 3, 640, 1},
    {"recorded 457", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1215103360u, 1070903459u, {vtol_patrol_motion, 0}, 167912470, 864744961, 583272003, 45, 41625u, 0, 4u, 151912448u, 0u, 32767, 0u, 1695, 245u, -30, 5u, 2216153470u, {vtol_patrol_target, 0}, 167916531, 1509582330, 615183153, -26136, 32567, -1, 100, 0, 2474499014u, {vtol_patrol_linked, 0}, 99u, 44154058, 13846858, 59131609, 16777331u, 86u, 27810u, 0, 5721, 65536, 0, 0u, 0, false, 0, 741, 13, 641, 6},
    {"recorded 460", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1919942849u, 1477574601u, {vtol_patrol_motion, 0}, 271497918, 842311582, 27003511, 0, 36053u, 1109536693, 128u, 151650304u, 3u, 12966, 67585u, 1, 187u, 2, 7u, 50421976u, {-1, 0}, 271501482, 47459574, 27000557, 28037, -19047, 2147483647, 101, 0, 1616491803u, {-1, 0}, 241u, -1195318825, 2069293578, 58796254, 16780897u, 111u, 83932738u, 256, 256, 7476, 1109536693, 4294967040u, 0, false, 0, 754, 5, 647, 1},
    {"recorded 483", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1266550913u, 719309771u, {vtol_patrol_motion, 0}, 30952340, 36085909, 43054572, (-32767 - 1), 24421u, 0, 128u, 151650304u, 58900u, 242, 2048u, 5, 65u, 21425, 8u, 3805239804u, {vtol_patrol_target, 0}, 21026289, 30121894, 43057424, -1022, -23433, 0, -900743372, -2006121853, 2419257964u, {-1, 0}, 202u, 753083114, -1888525238, 32128530, 16780659u, 68u, 83913113u, 32767, 32767, 455, 0, 1000u, 5, false, 0, 759, 0, 648, 5},
    {"recorded 500", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 769261697u, 649662919u, {vtol_patrol_motion, 0}, 320535652, 125856082, 66258272, 1, 49759u, 525803296, 6u, 151650304u, 0u, 0, 2048u, 5, 233u, 1, 3u, 756444002u, {vtol_patrol_target, 0}, 35852042, 26115771, 88629220, -19336, -32451, 2, 101, 0, 159234260u, {vtol_patrol_linked, 0}, 243u, 294314049, -753620922, 919733477, 16778947u, 108u, 83890520u, 32767, 0, 1, 525803296, 1999701137u, 0, true, 1077818285u, 759, 12, 653, 6},
    {"recorded 521", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2191918208u, 1624211779u, {vtol_patrol_motion, 0}, 56579148, 446225762, 49620399, 29, 29271u, 0, 4u, 151257088u, 28982u, 32767, 1u, 32767, 162u, 30, 4u, 2081316124u, {-1, 0}, 24522943, 19022710, 41624797, -29305, 12697, 1, 101, 70000, 769154451u, {-1, 0}, 200u, 194558149, 1010370182, 53041878, 16779491u, 122u, 25788u, 0, 4096, 65536, 0, 3970105247u, 1, true, 1462732636u, 771, 0, 659, 2},
    {"recorded 571", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1911291904u, 149173763u, {vtol_patrol_motion, 0}, 2122262166, 244465034, 25106593, (-32767 - 1), 63835u, 1459365482, 0u, 151257088u, 3u, 50, 2048u, 32767, 228u, -12351, 1u, 2144722656u, {vtol_patrol_target, 0}, 54262301, 42440694, 44219270, 17994, 32351, -1, 0, 70000, 2710046055u, {vtol_patrol_linked, 0}, 114u, 844169178, 19594438, 2126710282, 16779281u, 195u, 83890068u, 256, 256, 65536, 1459365482, 0u, 1, false, 0, 771, 14, 661, 10},
    {"recorded 581", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 566954020u, 1661435767u, {vtol_patrol_motion, 0}, 1790433201, 16127028, 66764482, 4, 64985u, 419624212, 127u, 0u, 32768u, 1, 67584u, 32767, 38u, 30, 2u, 563482029u, {vtol_patrol_target, 0}, 1017814505, 41409339, 1278593433, 14143, -5598, 0, 100, 1, 3734918255u, {-1, 0}, 105u, 706418051, 1420833629, -1141230297, 16780067u, 2184u, 16783577u, 256, 256, 7476, 1905521607, 0u, 7, false, 0, 785, 0, 671, 0},
    {"recorded 585", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1889076357u, 1495730147u, {vtol_patrol_motion, 0}, 20941251, 12968562, 842008590, (-32767 - 1), 32889u, 0, 128u, 151257088u, 250u, 10153, 0u, 3, 115u, -1, 8u, 1006864995u, {vtol_patrol_target, 0}, 47628288, 764693669, 819108362, 8368, 6672, -453231548, 99, 0, 2089506082u, {-1, 0}, 128u, 42123623, 24998067, 844385825, 16778355u, 133u, 11398u, 3797, 256, 7476, 0, 147288492u, 0, true, 293008847u, 785, 11, 671, 6},
    {"recorded 629", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1828784128u, 1295316017u, {vtol_patrol_motion, 0}, 35455187, 842229791, 57266134, (-32767 - 1), 11497u, 1523791380, 0u, 151257088u, 0u, 10123, 2048u, 1, 33u, 7, 7u, 1026116819u, {vtol_patrol_target, 0}, 17245356, 60106225, 1571485968, -985, 12059, 2, 100, 1881299122, 623920255u, {-1, 0}, 97u, 416772298, 1517494944, 156782079, 16780403u, 2118u, 83919517u, 256, 9369, 2, 940192287, 3535184304u, 7, false, 0, 796, 13, 677, 7},
    {"recorded 632", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 6225936u, 1554671485u, {vtol_patrol_motion, 0}, 58598241, 812682092, 1391865654, 5, 24519u, 1269276563, 1u, 151257088u, 32768u, 30391, 2049u, 895, 46u, 2, 4u, 564789469u, {-1, 0}, -508342269, -1742245599, -821881773, -13093, -16534, 1, -1, 0, 3271855576u, {-1, 0}, 75u, 695978043, 1161744020, 100153948, 16780307u, 2174u, 83899602u, 0, 4096, 1, 1252237052, 4294967040u, 2, false, 0, 809, 6, 684, 6},
    {"recorded 709", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3645177872u, 1196319663u, {vtol_patrol_motion, 0}, -1605447943, 16420325, -128579777, 32767, 25510u, 0, 4u, 151257088u, 0u, 1, 67585u, -3, 45u, 1, 0u, 3652194472u, {vtol_patrol_target, 0}, -1605450808, 38516975, 1622158493, -19046, -13459, 0, 100, 0, 4278061169u, {-1, 0}, 56u, 1307989553, 58905196, 399450718, 16779475u, 157u, 16831397u, 32767, 0, 65536, 0, 0u, 0, true, 1802672827u, 815, 12, 690, 6},
    {"recorded 714", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 941621376u, 1923159605u, {vtol_patrol_motion, 0}, 33747737, 55510828, 747260357, 1, 30586u, 211288863, 255u, 151523328u, 2u, 491, 67584u, 3, 185u, 1, 2u, 4114416404u, {-1, 0}, 25759783, 952472581, 729167889, -31849, 21610, 0, 100, 70000, 3394794248u, {-1, 0}, 75u, 873046805, 1835119372, 607890156, 16778242u, 61u, 16818961u, 32767, 32767, 1179648, 32767, 1000u, 5, false, 0, 827, 0, 696, 6},
    {"recorded 794", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2984050692u, 1052022475u, {vtol_patrol_motion, 0}, 52652919, 59480410, 918138620, (-32767 - 1), 43868u, 1259896983, 5u, 0u, 65535u, 0, 67585u, 5, 228u, 1, 6u, 809121277u, {vtol_patrol_target, 0}, -518494033, 844055583, 692072201, 684, -1659, 3, 101, 0, 963749919u, {-1, 0}, 161u, 637434550, 1750104331, 1280939912, 16780323u, 2138u, 83896807u, 4096, 256, 7476, 32767, 1000u, 7, false, 0, 827, 0, 702, 0},
    {"recorded 841", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1120468996u, 1746491139u, {vtol_patrol_motion, 0}, 23205717, 292036836, 63009370, 47, 61103u, 0, 127u, 151650304u, 0u, 4189, 2049u, 18784, 50u, -30, 4u, 1128533334u, {-1, 0}, 800231341, 939766840, 40690950, 19506, 3240, 2147483647, 101, 0, 1659754959u, {vtol_patrol_linked, 0}, 112u, 28407685, 1821528418, 1059472601, 16780755u, 2131u, 83950663u, 32767, 4248, 196608, 0, 4294967040u, 7, false, 0, 827, 1, 702, 7},
    {"recorded 1010", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2866219024u, 1979116523u, {vtol_patrol_motion, 0}, 2114286960, 973095797, -1300398845, 32767, 22626u, 887996687, 240u, 151257088u, 0u, 50, 2049u, 567557146, 60u, 30, 1u, 3324883512u, {vtol_patrol_target, 0}, 401276837, -1685824520, 30258007, 2550, 19582, 0, 100, 70000, 3351785786u, {-1, 0}, 179u, -400583400, 665245991, 24116078, 16779827u, 10u, 16839424u, 0, 17833, 455, 433680138, 0u, 7, false, 0, 828, 12, 709, 7},
    {"recorded 1023", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3571583057u, 1974909019u, {vtol_patrol_motion, 0}, 9286848, 1011046073, 42853756, 0, 49108u, 1996754159, 128u, 151257088u, 0u, 100, 134283264u, -3, 45u, 2, 3u, 3290605889u, {-1, 0}, 51254497, 17820711, 42851874, -23842, 29139, -1, 0, 0, 4233538673u, {-1, 0}, 160u, 959164725, 377919415, 91203350, 16777843u, 218u, 83948689u, 23096, 4096, 2, 32767, 1000u, 0, false, 0, 840, 2, 716, 1},
    {"recorded 1029", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2922775041u, 1910183993u, {vtol_patrol_motion, 0}, 448294753, 11143690, 669333199, 44, 51716u, 0, 5u, 150994944u, 5345u, 50, 67585u, 1759, 173u, 30, 4u, 4242248580u, {vtol_patrol_target, 0}, 1791453914, 101007896, 662511448, 9437, -24940, 1, 1, 0, 2518156476u, {-1, 0}, 99u, 62133871, 1785348152, 931406098, 16781011u, 2274u, 16839950u, 32767, 4096, 1179648, 0, 1000u, 4, true, 832173814u, 842, 19, 717, 7},
    {"recorded 1112", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3083862032u, 926493557u, {vtol_patrol_motion, 0}, 36277425, 43956187, 857424832, 33, 31889u, 0, 119u, 151650304u, 32768u, 532, 2048u, 2, 227u, 1, 3u, 48299034u, {vtol_patrol_target, 0}, 36273858, 131049607, 857424029, -25616, -32165, 3, -1683067696, 1, 2708720703u, {-1, 0}, 93u, 826104055, 66766250, 43625120, 16780963u, 20u, 5255u, 32767, 32767, 1179648, 0, 4294967040u, 5, false, 0, 861, 0, 724, 6},
    {"recorded 1227", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2912160340u, 1043908253u, {vtol_patrol_motion, 0}, 459330784, 27913832, 1531352240, -1, 65353u, 1209280507, 1u, 134217728u, 2u, 0, 67584u, -831502827, 115u, 15294, 1u, 551080667u, {vtol_patrol_target, 0}, 459327082, 946760622, 904300622, -8234, 32294, 1, -1714385754, 70000, 2227557489u, {-1, 0}, 97u, 199103820, -1817027945, 54613515, 16780451u, 16u, 67147158u, 4096, 256, 7476, 1209280507, 0u, 0, false, 0, 861, 1, 730, 1},
    {"recorded 1308", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 4278585472u, 659474525u, {vtol_patrol_motion, 0}, 1092356656, 611813071, 420270074, 2, 2688u, 786392576, 0u, 151650304u, 3u, 0, 1u, 9606, 248u, -9504, 8u, 1590836454u, {vtol_patrol_target, 0}, 1119336565, 25522582, 420270041, 2879, -24263, 2, 99, 0, 1018538444u, {-1, 0}, 129u, -1528055769, 1073508070, 22893022, 16777762u, 93u, 67155405u, 32767, 15653, 188377741, 786392576, 0u, 8, true, 625239508u, 862, 11, 731, 3},
    {"recorded 1328", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 191824001u, 1370850075u, {vtol_patrol_motion, 0}, 36776026, 1808614918, 1735761955, -1, 49218u, 32767, 6u, 151257088u, 65535u, 0, 67584u, 1, 49u, -30, 1u, 3743272359u, {vtol_patrol_target, 0}, 49815977, 100354301, 1735763544, 24524, -2288, 0, 1, 0, 1536542973u, {-1, 0}, 171u, 506831286, 62719827, 274413182, 16779203u, 2226u, 16780465u, 4096, 0, 196608, 32767, 1000u, 7, true, 1672645509u, 873, 12, 734, 7},
    {"recorded 1342", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2916092564u, 1743515223u, {vtol_patrol_motion, 0}, 151835254, -564410811, 310833462, 2, 4733u, 1271929472, 4u, 150994944u, 0u, 15193, 2049u, -1, 191u, 2, 7u, 1880593484u, {vtol_patrol_target, 0}, 151833010, 58001339, 293989706, 17376, -14318, 1, 101, 70000, 748566711u, {-1, 0}, 42u, 59199034, 438572579, 1340312914, 16780019u, 151u, 67128147u, 32767, 23903, 196608, 1347066541, 1000u, 8, true, 845989646u, 885, 12, 741, 3},
    {"recorded 1420", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 877133957u, 1436070267u, {vtol_patrol_motion, 0}, 2135430253, 925353885, 162547115, (-32767 - 1), 11981u, 330147224, 5u, 151257088u, 0u, 4428, 67584u, 5, 42u, 0, 4u, 2387905114u, {vtol_patrol_target, 0}, 47835821, 62344035, 162544099, 12426, 4753, 2147483647, 101, 0, 661058574u, {-1, 0}, 137u, 62615674, 434455798, -326273371, 16777410u, 220u, 54354u, 4096, 4096, 821291, 0, 3693006852u, 8, true, 882386087u, 897, 12, 744, 8},
    {"recorded 1595", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1561395216u, 1909043775u, {vtol_patrol_motion, 0}, 42395220, 649827461, 420123879, 1, 2226u, 1726360071, 4u, 151257088u, 1u, 0, 67584u, 1, 246u, -1, 7u, 2756585448u, {vtol_patrol_target, 0}, 23373729, 47233113, 420120521, -966, 19568, 3, -1, 0, 1878618257u, {-1, 0}, 35u, 13078066, 861606287, 43823056, 16779745u, 203u, 83944335u, 5487, 5913, 2, 1726360071, 123456u, 7, true, 1893040245u, 909, 12, 752, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolPatrolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolPatrolChange vtol_patrol_changes[] = {
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 5, 0x03},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 93, 0x00},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 37, 0x05},
    {vtol_patrol_order, 45, 0x06},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 37, 0x05},
    {vtol_patrol_order, 45, 0x06},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 37, 0x05},
    {vtol_patrol_order, 45, 0x06},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x69},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 34, 0xa3},
    {vtol_patrol_order, 35, 0x85},
    {vtol_patrol_order, 36, 0x6a},
    {vtol_patrol_order, 37, 0x31},
    {vtol_patrol_order, 38, 0xbe},
    {vtol_patrol_order, 39, 0xb2},
    {vtol_patrol_order, 40, 0x68},
    {vtol_patrol_order, 41, 0x03},
    {vtol_patrol_order, 42, 0xe6},
    {vtol_patrol_order, 43, 0x19},
    {vtol_patrol_order, 44, 0xa3},
    {vtol_patrol_order, 45, 0x99},
    {vtol_patrol_order, 34, 0xab},
    {vtol_patrol_order, 35, 0x49},
    {vtol_patrol_order, 36, 0x29},
    {vtol_patrol_order, 37, 0x11},
    {vtol_patrol_order, 38, 0x68},
    {vtol_patrol_order, 39, 0xfb},
    {vtol_patrol_order, 40, 0x0c},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0x42},
    {vtol_patrol_order, 43, 0x20},
    {vtol_patrol_order, 44, 0xe8},
    {vtol_patrol_order, 45, 0x09},
    {vtol_patrol_order, 34, 0xd9},
    {vtol_patrol_order, 35, 0xb1},
    {vtol_patrol_order, 36, 0xbf},
    {vtol_patrol_order, 37, 0x01},
    {vtol_patrol_order, 38, 0x6f},
    {vtol_patrol_order, 39, 0xd3},
    {vtol_patrol_order, 40, 0xfc},
    {vtol_patrol_order, 41, 0x3e},
    {vtol_patrol_order, 42, 0x7c},
    {vtol_patrol_order, 43, 0xe3},
    {vtol_patrol_order, 44, 0xd5},
    {vtol_patrol_order, 45, 0xb9},
    {vtol_patrol_order, 6, 0x68},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 34, 0x3d},
    {vtol_patrol_order, 35, 0x61},
    {vtol_patrol_order, 36, 0x89},
    {vtol_patrol_order, 37, 0x02},
    {vtol_patrol_order, 38, 0x39},
    {vtol_patrol_order, 39, 0xfb},
    {vtol_patrol_order, 40, 0x89},
    {vtol_patrol_order, 41, 0x04},
    {vtol_patrol_order, 42, 0x93},
    {vtol_patrol_order, 43, 0x07},
    {vtol_patrol_order, 44, 0x30},
    {vtol_patrol_order, 45, 0x0c},
    {vtol_patrol_order, 34, 0x0d},
    {vtol_patrol_order, 35, 0x99},
    {vtol_patrol_order, 36, 0xfb},
    {vtol_patrol_order, 37, 0x1a},
    {vtol_patrol_order, 38, 0x66},
    {vtol_patrol_order, 39, 0x33},
    {vtol_patrol_order, 40, 0xc2},
    {vtol_patrol_order, 41, 0xec},
    {vtol_patrol_order, 42, 0xf0},
    {vtol_patrol_order, 43, 0x07},
    {vtol_patrol_order, 44, 0xe2},
    {vtol_patrol_order, 45, 0x00},
    {vtol_patrol_order, 34, 0x05},
    {vtol_patrol_order, 35, 0x49},
    {vtol_patrol_order, 36, 0x89},
    {vtol_patrol_order, 37, 0x01},
    {vtol_patrol_order, 38, 0xe2},
    {vtol_patrol_order, 39, 0x49},
    {vtol_patrol_order, 40, 0x4c},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0xb4},
    {vtol_patrol_order, 43, 0xe1},
    {vtol_patrol_order, 44, 0x89},
    {vtol_patrol_order, 45, 0xe7},
    {vtol_patrol_order, 34, 0xa1},
    {vtol_patrol_order, 35, 0xb4},
    {vtol_patrol_order, 36, 0x6e},
    {vtol_patrol_order, 37, 0x30},
    {vtol_patrol_order, 38, 0x88},
    {vtol_patrol_order, 39, 0xd5},
    {vtol_patrol_order, 40, 0xa5},
    {vtol_patrol_order, 41, 0x0f},
    {vtol_patrol_order, 42, 0x3c},
    {vtol_patrol_order, 43, 0x74},
    {vtol_patrol_order, 44, 0x18},
    {vtol_patrol_order, 45, 0x21},
    {vtol_patrol_order, 34, 0xb5},
    {vtol_patrol_order, 35, 0xec},
    {vtol_patrol_order, 36, 0x78},
    {vtol_patrol_order, 37, 0x26},
    {vtol_patrol_order, 38, 0x3d},
    {vtol_patrol_order, 39, 0x1f},
    {vtol_patrol_order, 40, 0x56},
    {vtol_patrol_order, 41, 0x70},
    {vtol_patrol_order, 42, 0x34},
    {vtol_patrol_order, 43, 0x3c},
    {vtol_patrol_order, 44, 0xa8},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 34, 0xd5},
    {vtol_patrol_order, 35, 0x99},
    {vtol_patrol_order, 36, 0x8b},
    {vtol_patrol_order, 37, 0x02},
    {vtol_patrol_order, 38, 0x84},
    {vtol_patrol_order, 39, 0x4a},
    {vtol_patrol_order, 40, 0x25},
    {vtol_patrol_order, 41, 0x49},
    {vtol_patrol_order, 42, 0x64},
    {vtol_patrol_order, 43, 0xbe},
    {vtol_patrol_order, 44, 0x4f},
    {vtol_patrol_order, 45, 0x4e},
    {vtol_patrol_order, 93, 0xfe},
    {vtol_patrol_order, 34, 0xdc},
    {vtol_patrol_order, 35, 0x8a},
    {vtol_patrol_order, 36, 0xe4},
    {vtol_patrol_order, 37, 0x00},
    {vtol_patrol_order, 38, 0x02},
    {vtol_patrol_order, 39, 0x5b},
    {vtol_patrol_order, 40, 0xd5},
    {vtol_patrol_order, 41, 0x38},
    {vtol_patrol_order, 42, 0xf0},
    {vtol_patrol_order, 43, 0x3e},
    {vtol_patrol_order, 44, 0x57},
    {vtol_patrol_order, 45, 0x26},
    {vtol_patrol_order, 34, 0x51},
    {vtol_patrol_order, 35, 0xb5},
    {vtol_patrol_order, 36, 0x1e},
    {vtol_patrol_order, 37, 0x67},
    {vtol_patrol_order, 38, 0x76},
    {vtol_patrol_order, 39, 0xc9},
    {vtol_patrol_order, 40, 0xea},
    {vtol_patrol_order, 41, 0x62},
    {vtol_patrol_order, 42, 0x2a},
    {vtol_patrol_order, 43, 0xdc},
    {vtol_patrol_order, 44, 0xf7},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 34, 0x17},
    {vtol_patrol_order, 35, 0xcb},
    {vtol_patrol_order, 36, 0xa5},
    {vtol_patrol_order, 37, 0x63},
    {vtol_patrol_order, 38, 0x26},
    {vtol_patrol_order, 39, 0xd4},
    {vtol_patrol_order, 40, 0xdb},
    {vtol_patrol_order, 41, 0x1f},
    {vtol_patrol_order, 42, 0x7e},
    {vtol_patrol_order, 43, 0xbd},
    {vtol_patrol_order, 44, 0x78},
    {vtol_patrol_order, 93, 0x0a},
    {vtol_patrol_order, 34, 0x72},
    {vtol_patrol_order, 35, 0xfb},
    {vtol_patrol_order, 36, 0x92},
    {vtol_patrol_order, 37, 0x2a},
    {vtol_patrol_order, 38, 0x43},
    {vtol_patrol_order, 39, 0xc3},
    {vtol_patrol_order, 40, 0x48},
    {vtol_patrol_order, 41, 0x18},
    {vtol_patrol_order, 42, 0x58},
    {vtol_patrol_order, 43, 0x3f},
    {vtol_patrol_order, 44, 0xfb},
    {vtol_patrol_order, 45, 0x23},
    {vtol_patrol_order, 34, 0x19},
    {vtol_patrol_order, 35, 0x06},
    {vtol_patrol_order, 36, 0x35},
    {vtol_patrol_order, 37, 0x02},
    {vtol_patrol_order, 38, 0x74},
    {vtol_patrol_order, 39, 0xeb},
    {vtol_patrol_order, 40, 0x7e},
    {vtol_patrol_order, 41, 0x67},
    {vtol_patrol_order, 42, 0x34},
    {vtol_patrol_order, 43, 0x0c},
    {vtol_patrol_order, 44, 0x8f},
    {vtol_patrol_order, 45, 0x7b},
    {vtol_patrol_order, 34, 0xb1},
    {vtol_patrol_order, 35, 0x8b},
    {vtol_patrol_order, 36, 0x9b},
    {vtol_patrol_order, 37, 0x09},
    {vtol_patrol_order, 38, 0x8a},
    {vtol_patrol_order, 39, 0xae},
    {vtol_patrol_order, 40, 0x67},
    {vtol_patrol_order, 41, 0x30},
    {vtol_patrol_order, 42, 0xba},
    {vtol_patrol_order, 43, 0xff},
    {vtol_patrol_order, 44, 0xe0},
    {vtol_patrol_order, 45, 0x66},
    {vtol_patrol_order, 34, 0x45},
    {vtol_patrol_order, 35, 0xa3},
    {vtol_patrol_order, 36, 0x82},
    {vtol_patrol_order, 37, 0x01},
    {vtol_patrol_order, 38, 0xe9},
    {vtol_patrol_order, 39, 0xb8},
    {vtol_patrol_order, 40, 0x32},
    {vtol_patrol_order, 41, 0x1c},
    {vtol_patrol_order, 42, 0x41},
    {vtol_patrol_order, 43, 0xe2},
    {vtol_patrol_order, 44, 0x1d},
    {vtol_patrol_order, 45, 0x30},
    {vtol_patrol_order, 5, 0x03},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 34, 0x5e},
    {vtol_patrol_order, 35, 0x03},
    {vtol_patrol_order, 36, 0xb8},
    {vtol_patrol_order, 37, 0x0e},
    {vtol_patrol_order, 38, 0x11},
    {vtol_patrol_order, 39, 0x8b},
    {vtol_patrol_order, 40, 0x59},
    {vtol_patrol_order, 41, 0x16},
    {vtol_patrol_order, 42, 0x19},
    {vtol_patrol_order, 43, 0x84},
    {vtol_patrol_order, 44, 0xf1},
    {vtol_patrol_order, 45, 0x3e},
    {vtol_patrol_order, 34, 0xe7},
    {vtol_patrol_order, 36, 0xdb},
    {vtol_patrol_order, 37, 0x20},
    {vtol_patrol_order, 38, 0xd3},
    {vtol_patrol_order, 39, 0x32},
    {vtol_patrol_order, 40, 0x15},
    {vtol_patrol_order, 41, 0x14},
    {vtol_patrol_order, 42, 0x53},
    {vtol_patrol_order, 43, 0x53},
    {vtol_patrol_order, 44, 0x3f},
    {vtol_patrol_order, 45, 0x22},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 6, 0x37},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 34, 0x5f},
    {vtol_patrol_order, 35, 0x21},
    {vtol_patrol_order, 36, 0xdf},
    {vtol_patrol_order, 37, 0x08},
    {vtol_patrol_order, 38, 0x2e},
    {vtol_patrol_order, 39, 0xc1},
    {vtol_patrol_order, 40, 0xde},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0x39},
    {vtol_patrol_order, 43, 0x1e},
    {vtol_patrol_order, 44, 0x79},
    {vtol_patrol_order, 45, 0x99},
    {vtol_patrol_order, 34, 0x0b},
    {vtol_patrol_order, 35, 0xee},
    {vtol_patrol_order, 36, 0x03},
    {vtol_patrol_order, 37, 0x01},
    {vtol_patrol_order, 38, 0x11},
    {vtol_patrol_order, 39, 0x26},
    {vtol_patrol_order, 40, 0x71},
    {vtol_patrol_order, 41, 0x3e},
    {vtol_patrol_order, 42, 0x41},
    {vtol_patrol_order, 43, 0x16},
    {vtol_patrol_order, 44, 0x08},
    {vtol_patrol_order, 45, 0x66},
    {vtol_patrol_order, 93, 0xe8},
    {vtol_patrol_order, 34, 0x55},
    {vtol_patrol_order, 35, 0x78},
    {vtol_patrol_order, 36, 0x34},
    {vtol_patrol_order, 37, 0x54},
    {vtol_patrol_order, 38, 0x46},
    {vtol_patrol_order, 39, 0xf9},
    {vtol_patrol_order, 40, 0xa4},
    {vtol_patrol_order, 41, 0x09},
    {vtol_patrol_order, 42, 0x04},
    {vtol_patrol_order, 43, 0xb2},
    {vtol_patrol_order, 44, 0x86},
    {vtol_patrol_order, 45, 0x12},
    {vtol_patrol_order, 93, 0xce},
    {vtol_patrol_order, 5, 0x03},
    {vtol_patrol_order, 6, 0x42},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 34, 0x92},
    {vtol_patrol_order, 35, 0xb9},
    {vtol_patrol_order, 36, 0xf4},
    {vtol_patrol_order, 37, 0x17},
    {vtol_patrol_order, 38, 0xa1},
    {vtol_patrol_order, 39, 0x8d},
    {vtol_patrol_order, 40, 0x87},
    {vtol_patrol_order, 41, 0x17},
    {vtol_patrol_order, 42, 0xbb},
    {vtol_patrol_order, 43, 0x7b},
    {vtol_patrol_order, 44, 0xa1},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 93, 0x8c},
    {vtol_patrol_order, 34, 0xbc},
    {vtol_patrol_order, 35, 0x7f},
    {vtol_patrol_order, 36, 0xf1},
    {vtol_patrol_order, 37, 0x07},
    {vtol_patrol_order, 38, 0x40},
    {vtol_patrol_order, 39, 0xec},
    {vtol_patrol_order, 40, 0x5c},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0x6a},
    {vtol_patrol_order, 43, 0x2b},
    {vtol_patrol_order, 44, 0x53},
    {vtol_patrol_order, 45, 0x42},
    {vtol_patrol_order, 93, 0xac},
    {vtol_patrol_order, 6, 0xfb},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 34, 0x41},
    {vtol_patrol_order, 35, 0xe9},
    {vtol_patrol_order, 36, 0x42},
    {vtol_patrol_order, 37, 0x04},
    {vtol_patrol_order, 38, 0xf8},
    {vtol_patrol_order, 39, 0x55},
    {vtol_patrol_order, 40, 0xa3},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0xae},
    {vtol_patrol_order, 43, 0x39},
    {vtol_patrol_order, 44, 0x06},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 10, 0x41},
    {vtol_patrol_order, 11, 0xe2},
    {vtol_patrol_order, 12, 0x01},
    {vtol_patrol_order, 34, 0xae},
    {vtol_patrol_order, 35, 0x0a},
    {vtol_patrol_order, 36, 0x02},
    {vtol_patrol_order, 37, 0x31},
    {vtol_patrol_order, 38, 0xc7},
    {vtol_patrol_order, 39, 0x0f},
    {vtol_patrol_order, 40, 0xb5},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0x24},
    {vtol_patrol_order, 43, 0xa5},
    {vtol_patrol_order, 44, 0xb5},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 34, 0xe7},
    {vtol_patrol_order, 35, 0x1b},
    {vtol_patrol_order, 36, 0x94},
    {vtol_patrol_order, 38, 0xf4},
    {vtol_patrol_order, 39, 0x70},
    {vtol_patrol_order, 40, 0xbe},
    {vtol_patrol_order, 41, 0xb0},
    {vtol_patrol_order, 42, 0x9c},
    {vtol_patrol_order, 43, 0x30},
    {vtol_patrol_order, 44, 0x72},
    {vtol_patrol_order, 45, 0x2d},
    {vtol_patrol_order, 34, 0x60},
    {vtol_patrol_order, 35, 0x52},
    {vtol_patrol_order, 36, 0x4e},
    {vtol_patrol_order, 37, 0x23},
    {vtol_patrol_order, 38, 0x7a},
    {vtol_patrol_order, 39, 0x91},
    {vtol_patrol_order, 40, 0xf2},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0xc4},
    {vtol_patrol_order, 43, 0x9d},
    {vtol_patrol_order, 44, 0x5f},
    {vtol_patrol_order, 45, 0x01},
    {vtol_patrol_order, 34, 0xe8},
    {vtol_patrol_order, 35, 0x17},
    {vtol_patrol_order, 36, 0x12},
    {vtol_patrol_order, 37, 0x35},
    {vtol_patrol_order, 38, 0xe1},
    {vtol_patrol_order, 39, 0xf6},
    {vtol_patrol_order, 40, 0x4d},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0x80},
    {vtol_patrol_order, 43, 0x02},
    {vtol_patrol_order, 44, 0x29},
    {vtol_patrol_order, 45, 0x8b},
    {vtol_patrol_order, 93, 0x68},
    {vtol_patrol_order, 34, 0x8e},
    {vtol_patrol_order, 35, 0x94},
    {vtol_patrol_order, 36, 0xe2},
    {vtol_patrol_order, 37, 0x01},
    {vtol_patrol_order, 38, 0x03},
    {vtol_patrol_order, 39, 0x2c},
    {vtol_patrol_order, 40, 0xee},
    {vtol_patrol_order, 41, 0x43},
    {vtol_patrol_order, 42, 0x5e},
    {vtol_patrol_order, 43, 0x3c},
    {vtol_patrol_order, 44, 0xa0},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 34, 0x17},
    {vtol_patrol_order, 35, 0xb9},
    {vtol_patrol_order, 36, 0x21},
    {vtol_patrol_order, 37, 0xa0},
    {vtol_patrol_order, 38, 0x18},
    {vtol_patrol_order, 39, 0x57},
    {vtol_patrol_order, 40, 0xf8},
    {vtol_patrol_order, 42, 0x79},
    {vtol_patrol_order, 43, 0x44},
    {vtol_patrol_order, 44, 0x33},
    {vtol_patrol_order, 45, 0x6f},
    {vtol_patrol_order, 93, 0x1a},
    {vtol_patrol_order, 6, 0x4f},
    {vtol_patrol_order, 7, 0x1f},
    {vtol_patrol_order, 34, 0x4c},
    {vtol_patrol_order, 35, 0xcb},
    {vtol_patrol_order, 36, 0x52},
    {vtol_patrol_order, 37, 0x52},
    {vtol_patrol_order, 38, 0x1a},
    {vtol_patrol_order, 39, 0xd0},
    {vtol_patrol_order, 40, 0xbf},
    {vtol_patrol_order, 41, 0x29},
    {vtol_patrol_order, 42, 0xd0},
    {vtol_patrol_order, 43, 0x63},
    {vtol_patrol_order, 44, 0x1b},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 6, 0x7b},
    {vtol_patrol_order, 7, 0x37},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 34, 0x96},
    {vtol_patrol_order, 35, 0x71},
    {vtol_patrol_order, 36, 0x16},
    {vtol_patrol_order, 37, 0xf0},
    {vtol_patrol_order, 38, 0x11},
    {vtol_patrol_order, 39, 0xe0},
    {vtol_patrol_order, 40, 0xf3},
    {vtol_patrol_order, 41, 0x59},
    {vtol_patrol_order, 42, 0xf9},
    {vtol_patrol_order, 43, 0x6b},
    {vtol_patrol_order, 44, 0x53},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 34, 0x38},
    {vtol_patrol_order, 35, 0x5f},
    {vtol_patrol_order, 36, 0x6f},
    {vtol_patrol_order, 37, 0x79},
    {vtol_patrol_order, 38, 0x4e},
    {vtol_patrol_order, 39, 0xb9},
    {vtol_patrol_order, 40, 0xf8},
    {vtol_patrol_order, 41, 0x57},
    {vtol_patrol_order, 42, 0x0a},
    {vtol_patrol_order, 43, 0xf3},
    {vtol_patrol_order, 44, 0x8a},
    {vtol_patrol_order, 93, 0x4f},
    {vtol_patrol_order, 6, 0x97},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 34, 0x07},
    {vtol_patrol_order, 35, 0xdf},
    {vtol_patrol_order, 36, 0x56},
    {vtol_patrol_order, 37, 0x26},
    {vtol_patrol_order, 38, 0xd5},
    {vtol_patrol_order, 39, 0xe6},
    {vtol_patrol_order, 40, 0xbb},
    {vtol_patrol_order, 42, 0x80},
    {vtol_patrol_order, 43, 0xe7},
    {vtol_patrol_order, 44, 0x9d},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 93, 0xcd},
    {vtol_patrol_order, 34, 0xaa},
    {vtol_patrol_order, 35, 0x93},
    {vtol_patrol_order, 36, 0xb7},
    {vtol_patrol_order, 37, 0x07},
    {vtol_patrol_order, 38, 0x4d},
    {vtol_patrol_order, 39, 0xa4},
    {vtol_patrol_order, 40, 0xa3},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0xc8},
    {vtol_patrol_order, 43, 0xa2},
    {vtol_patrol_order, 44, 0x1a},
    {vtol_patrol_order, 45, 0xa4},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 6, 0xff},
    {vtol_patrol_order, 7, 0x3f},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 34, 0x8a},
    {vtol_patrol_order, 35, 0xdc},
    {vtol_patrol_order, 36, 0x92},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0x26},
    {vtol_patrol_order, 39, 0x11},
    {vtol_patrol_order, 40, 0x7e},
    {vtol_patrol_order, 41, 0x49},
    {vtol_patrol_order, 42, 0x41},
    {vtol_patrol_order, 43, 0x74},
    {vtol_patrol_order, 44, 0xfc},
    {vtol_patrol_order, 45, 0x0d},
    {vtol_patrol_order, 93, 0xba},
    {vtol_patrol_order, 6, 0xcf},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 11, 0x2f},
    {vtol_patrol_order, 12, 0x5c},
    {vtol_patrol_order, 13, 0xc9},
    {vtol_patrol_order, 34, 0xc3},
    {vtol_patrol_order, 35, 0x81},
    {vtol_patrol_order, 36, 0x37},
    {vtol_patrol_order, 37, 0x1d},
    {vtol_patrol_order, 38, 0x86},
    {vtol_patrol_order, 39, 0xda},
    {vtol_patrol_order, 40, 0x8a},
    {vtol_patrol_order, 41, 0x02},
    {vtol_patrol_order, 42, 0x88},
    {vtol_patrol_order, 43, 0x4e},
    {vtol_patrol_order, 44, 0xaa},
    {vtol_patrol_order, 45, 0x05},
    {vtol_patrol_order, 34, 0x3f},
    {vtol_patrol_order, 35, 0x30},
    {vtol_patrol_order, 36, 0xb2},
    {vtol_patrol_order, 37, 0x1f},
    {vtol_patrol_order, 38, 0xe1},
    {vtol_patrol_order, 39, 0xef},
    {vtol_patrol_order, 40, 0x61},
    {vtol_patrol_order, 41, 0x25},
    {vtol_patrol_order, 42, 0x5e},
    {vtol_patrol_order, 43, 0x8e},
    {vtol_patrol_order, 44, 0x08},
    {vtol_patrol_order, 34, 0xef},
    {vtol_patrol_order, 35, 0x07},
    {vtol_patrol_order, 36, 0xe8},
    {vtol_patrol_order, 37, 0x07},
    {vtol_patrol_order, 38, 0x4f},
    {vtol_patrol_order, 39, 0x90},
    {vtol_patrol_order, 40, 0x53},
    {vtol_patrol_order, 41, 0x38},
    {vtol_patrol_order, 42, 0x71},
    {vtol_patrol_order, 43, 0x50},
    {vtol_patrol_order, 44, 0x71},
    {vtol_patrol_order, 45, 0x01},
    {vtol_patrol_order, 34, 0x4d},
    {vtol_patrol_order, 35, 0x9f},
    {vtol_patrol_order, 36, 0x4c},
    {vtol_patrol_order, 37, 0x25},
    {vtol_patrol_order, 38, 0xa0},
    {vtol_patrol_order, 39, 0x91},
    {vtol_patrol_order, 40, 0x30},
    {vtol_patrol_order, 41, 0x28},
    {vtol_patrol_order, 42, 0x83},
    {vtol_patrol_order, 43, 0x2f},
    {vtol_patrol_order, 44, 0xa2},
    {vtol_patrol_order, 45, 0x32},
    {vtol_patrol_order, 93, 0x9b},
    {vtol_patrol_order, 34, 0x17},
    {vtol_patrol_order, 35, 0x55},
    {vtol_patrol_order, 36, 0xc1},
    {vtol_patrol_order, 37, 0x02},
    {vtol_patrol_order, 38, 0x1b},
    {vtol_patrol_order, 39, 0xa8},
    {vtol_patrol_order, 40, 0x73},
    {vtol_patrol_order, 41, 0x2a},
    {vtol_patrol_order, 42, 0x6d},
    {vtol_patrol_order, 43, 0x06},
    {vtol_patrol_order, 44, 0xf8},
    {vtol_patrol_order, 45, 0x68},
    {vtol_patrol_order, 93, 0xfb},
    {vtol_patrol_order, 34, 0x9d},
    {vtol_patrol_order, 35, 0x79},
    {vtol_patrol_order, 36, 0x9f},
    {vtol_patrol_order, 37, 0x3a},
    {vtol_patrol_order, 38, 0xf2},
    {vtol_patrol_order, 39, 0x33},
    {vtol_patrol_order, 40, 0x9b},
    {vtol_patrol_order, 41, 0x55},
    {vtol_patrol_order, 42, 0xfd},
    {vtol_patrol_order, 43, 0x10},
    {vtol_patrol_order, 44, 0xc7},
    {vtol_patrol_order, 45, 0x30},
    {vtol_patrol_order, 93, 0xad},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 7, 0x00},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 10, 0x41},
    {vtol_patrol_order, 11, 0xe2},
    {vtol_patrol_order, 12, 0x01},
    {vtol_patrol_order, 34, 0xf8},
    {vtol_patrol_order, 35, 0xa2},
    {vtol_patrol_order, 36, 0x73},
    {vtol_patrol_order, 37, 0x3b},
    {vtol_patrol_order, 38, 0x0a},
    {vtol_patrol_order, 39, 0x92},
    {vtol_patrol_order, 40, 0x2d},
    {vtol_patrol_order, 41, 0x24},
    {vtol_patrol_order, 42, 0xb2},
    {vtol_patrol_order, 43, 0x95},
    {vtol_patrol_order, 44, 0xce},
    {vtol_patrol_order, 45, 0x34},
    {vtol_patrol_order, 34, 0x58},
    {vtol_patrol_order, 35, 0xe1},
    {vtol_patrol_order, 36, 0x4d},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0xc2},
    {vtol_patrol_order, 39, 0xb6},
    {vtol_patrol_order, 40, 0x8d},
    {vtol_patrol_order, 41, 0x1b},
    {vtol_patrol_order, 42, 0xef},
    {vtol_patrol_order, 43, 0x87},
    {vtol_patrol_order, 44, 0x19},
    {vtol_patrol_order, 45, 0x50},
    {vtol_patrol_order, 34, 0x0a},
    {vtol_patrol_order, 35, 0xfd},
    {vtol_patrol_order, 36, 0x95},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0x1f},
    {vtol_patrol_order, 39, 0xb3},
    {vtol_patrol_order, 40, 0xbf},
    {vtol_patrol_order, 41, 0x29},
    {vtol_patrol_order, 42, 0x5d},
    {vtol_patrol_order, 43, 0x32},
    {vtol_patrol_order, 44, 0xe7},
    {vtol_patrol_order, 34, 0xe9},
    {vtol_patrol_order, 35, 0xa8},
    {vtol_patrol_order, 36, 0xc6},
    {vtol_patrol_order, 37, 0x36},
    {vtol_patrol_order, 38, 0x2c},
    {vtol_patrol_order, 39, 0xbd},
    {vtol_patrol_order, 40, 0xb7},
    {vtol_patrol_order, 41, 0x79},
    {vtol_patrol_order, 42, 0x7a},
    {vtol_patrol_order, 43, 0xa2},
    {vtol_patrol_order, 44, 0x13},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 93, 0xad},
    {vtol_patrol_order, 34, 0x23},
    {vtol_patrol_order, 35, 0xa5},
    {vtol_patrol_order, 36, 0x26},
    {vtol_patrol_order, 37, 0xde},
    {vtol_patrol_order, 38, 0xb9},
    {vtol_patrol_order, 39, 0x3f},
    {vtol_patrol_order, 40, 0x20},
    {vtol_patrol_order, 41, 0x03},
    {vtol_patrol_order, 42, 0xa0},
    {vtol_patrol_order, 43, 0xeb},
    {vtol_patrol_order, 44, 0x77},
    {vtol_patrol_order, 45, 0xc1},
    {vtol_patrol_order, 34, 0xe8},
    {vtol_patrol_order, 35, 0xfc},
    {vtol_patrol_order, 36, 0x3d},
    {vtol_patrol_order, 37, 0x16},
    {vtol_patrol_order, 38, 0x51},
    {vtol_patrol_order, 39, 0x46},
    {vtol_patrol_order, 40, 0x27},
    {vtol_patrol_order, 41, 0x0f},
    {vtol_patrol_order, 42, 0x2b},
    {vtol_patrol_order, 43, 0x90},
    {vtol_patrol_order, 44, 0x66},
    {vtol_patrol_order, 45, 0x01},
    {vtol_patrol_order, 93, 0x89},
    {vtol_patrol_order, 10, 0x41},
    {vtol_patrol_order, 11, 0xe2},
    {vtol_patrol_order, 12, 0x01},
    {vtol_patrol_order, 34, 0xca},
    {vtol_patrol_order, 35, 0xbc},
    {vtol_patrol_order, 36, 0xa1},
    {vtol_patrol_order, 37, 0x02},
    {vtol_patrol_order, 38, 0x4a},
    {vtol_patrol_order, 39, 0x49},
    {vtol_patrol_order, 40, 0xd3},
    {vtol_patrol_order, 41, 0x00},
    {vtol_patrol_order, 42, 0xd9},
    {vtol_patrol_order, 43, 0x46},
    {vtol_patrol_order, 44, 0x86},
    {vtol_patrol_order, 45, 0x03},
    {vtol_patrol_order, 93, 0x9b},
    {vtol_patrol_order, 6, 0xd9},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 11, 0xff},
    {vtol_patrol_order, 12, 0xff},
    {vtol_patrol_order, 13, 0xff},
    {vtol_patrol_order, 34, 0x41},
    {vtol_patrol_order, 35, 0xe0},
    {vtol_patrol_order, 36, 0x8a},
    {vtol_patrol_order, 37, 0x11},
    {vtol_patrol_order, 38, 0x46},
    {vtol_patrol_order, 39, 0xa8},
    {vtol_patrol_order, 40, 0x14},
    {vtol_patrol_order, 41, 0xd3},
    {vtol_patrol_order, 42, 0xe5},
    {vtol_patrol_order, 43, 0x04},
    {vtol_patrol_order, 44, 0xd2},
    {vtol_patrol_order, 45, 0x36},
    {vtol_patrol_order, 6, 0xe2},
    {vtol_patrol_order, 7, 0xdf},
    {vtol_patrol_order, 34, 0xda},
    {vtol_patrol_order, 35, 0xff},
    {vtol_patrol_order, 36, 0x50},
    {vtol_patrol_order, 37, 0x32},
    {vtol_patrol_order, 38, 0xc6},
    {vtol_patrol_order, 39, 0xfc},
    {vtol_patrol_order, 40, 0x2a},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0x0a},
    {vtol_patrol_order, 43, 0x06},
    {vtol_patrol_order, 44, 0xc3},
    {vtol_patrol_order, 45, 0x7e},
    {vtol_patrol_order, 34, 0x67},
    {vtol_patrol_order, 35, 0xc1},
    {vtol_patrol_order, 36, 0x82},
    {vtol_patrol_order, 38, 0xb3},
    {vtol_patrol_order, 39, 0x70},
    {vtol_patrol_order, 40, 0x7d},
    {vtol_patrol_order, 41, 0x01},
    {vtol_patrol_order, 42, 0x21},
    {vtol_patrol_order, 43, 0x4e},
    {vtol_patrol_order, 44, 0x54},
    {vtol_patrol_order, 45, 0x32},
    {vtol_patrol_order, 34, 0xca},
    {vtol_patrol_order, 35, 0x70},
    {vtol_patrol_order, 36, 0xd7},
    {vtol_patrol_order, 37, 0x18},
    {vtol_patrol_order, 38, 0xa0},
    {vtol_patrol_order, 39, 0x22},
    {vtol_patrol_order, 40, 0x73},
    {vtol_patrol_order, 41, 0x5a},
    {vtol_patrol_order, 42, 0xff},
    {vtol_patrol_order, 43, 0x4d},
    {vtol_patrol_order, 44, 0x58},
    {vtol_patrol_order, 45, 0x09},
    {vtol_patrol_order, 93, 0x2d},
    {vtol_patrol_order, 6, 0xfd},
    {vtol_patrol_order, 7, 0x07},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 11, 0xff},
    {vtol_patrol_order, 12, 0xff},
    {vtol_patrol_order, 13, 0xff},
    {vtol_patrol_order, 34, 0x31},
    {vtol_patrol_order, 35, 0x56},
    {vtol_patrol_order, 36, 0xf6},
    {vtol_patrol_order, 37, 0x4d},
    {vtol_patrol_order, 38, 0x6c},
    {vtol_patrol_order, 39, 0xd2},
    {vtol_patrol_order, 40, 0x82},
    {vtol_patrol_order, 41, 0x03},
    {vtol_patrol_order, 42, 0x5e},
    {vtol_patrol_order, 43, 0x22},
    {vtol_patrol_order, 44, 0xcf},
    {vtol_patrol_order, 45, 0x17},
    {vtol_patrol_order, 93, 0x6a},
    {vtol_patrol_order, 34, 0x18},
    {vtol_patrol_order, 35, 0x95},
    {vtol_patrol_order, 36, 0x1f},
    {vtol_patrol_order, 37, 0xe8},
    {vtol_patrol_order, 38, 0x27},
    {vtol_patrol_order, 39, 0xd9},
    {vtol_patrol_order, 40, 0xa6},
    {vtol_patrol_order, 41, 0x27},
    {vtol_patrol_order, 42, 0x6e},
    {vtol_patrol_order, 43, 0xfb},
    {vtol_patrol_order, 44, 0x6f},
    {vtol_patrol_order, 93, 0xcf},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 5, 0x01},
    {vtol_patrol_order, 6, 0x01},
    {vtol_patrol_order, 7, 0x00},
    {vtol_patrol_order, 8, 0x00},
    {vtol_patrol_order, 9, 0x00},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
    {vtol_patrol_order, 34, 0x6f},
    {vtol_patrol_order, 35, 0x16},
    {vtol_patrol_order, 36, 0xb4},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0x38},
    {vtol_patrol_order, 39, 0x40},
    {vtol_patrol_order, 40, 0x6a},
    {vtol_patrol_order, 41, 0x6a},
    {vtol_patrol_order, 42, 0x12},
    {vtol_patrol_order, 43, 0x21},
    {vtol_patrol_order, 44, 0x84},
    {vtol_patrol_order, 45, 0x37},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 34, 0x27},
    {vtol_patrol_order, 36, 0xeb},
    {vtol_patrol_order, 37, 0xa4},
    {vtol_patrol_order, 38, 0xe6},
    {vtol_patrol_order, 39, 0x6e},
    {vtol_patrol_order, 40, 0xfc},
    {vtol_patrol_order, 41, 0x3f},
    {vtol_patrol_order, 42, 0xde},
    {vtol_patrol_order, 43, 0x51},
    {vtol_patrol_order, 44, 0x5d},
    {vtol_patrol_order, 45, 0x01},
    {vtol_patrol_order, 34, 0xb6},
    {vtol_patrol_order, 35, 0xa1},
    {vtol_patrol_order, 36, 0x35},
    {vtol_patrol_order, 37, 0x1e},
    {vtol_patrol_order, 38, 0x53},
    {vtol_patrol_order, 39, 0x07},
    {vtol_patrol_order, 40, 0xbd},
    {vtol_patrol_order, 41, 0x03},
    {vtol_patrol_order, 42, 0x7e},
    {vtol_patrol_order, 43, 0x36},
    {vtol_patrol_order, 44, 0x5b},
    {vtol_patrol_order, 45, 0x10},
    {vtol_patrol_order, 34, 0x3a},
    {vtol_patrol_order, 35, 0x4e},
    {vtol_patrol_order, 36, 0x87},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0x23},
    {vtol_patrol_order, 39, 0x16},
    {vtol_patrol_order, 40, 0x24},
    {vtol_patrol_order, 41, 0x1a},
    {vtol_patrol_order, 42, 0x52},
    {vtol_patrol_order, 43, 0x8d},
    {vtol_patrol_order, 44, 0xe3},
    {vtol_patrol_order, 45, 0x4f},
    {vtol_patrol_order, 34, 0x7a},
    {vtol_patrol_order, 35, 0x70},
    {vtol_patrol_order, 36, 0xbb},
    {vtol_patrol_order, 37, 0x03},
    {vtol_patrol_order, 38, 0xf6},
    {vtol_patrol_order, 39, 0x44},
    {vtol_patrol_order, 40, 0xe5},
    {vtol_patrol_order, 41, 0x19},
    {vtol_patrol_order, 42, 0xa5},
    {vtol_patrol_order, 43, 0x76},
    {vtol_patrol_order, 44, 0x8d},
    {vtol_patrol_order, 45, 0xec},
    {vtol_patrol_order, 34, 0x32},
    {vtol_patrol_order, 35, 0x8e},
    {vtol_patrol_order, 36, 0xc7},
    {vtol_patrol_order, 37, 0x00},
    {vtol_patrol_order, 38, 0x8f},
    {vtol_patrol_order, 39, 0x11},
    {vtol_patrol_order, 40, 0x5b},
    {vtol_patrol_order, 41, 0x33},
    {vtol_patrol_order, 42, 0xd0},
    {vtol_patrol_order, 43, 0xaf},
    {vtol_patrol_order, 44, 0x9c},
    {vtol_patrol_order, 45, 0x02},
};
enum VtolPatrolCalled : uint8_t { vtol_patrol_calls_selected, vtol_patrol_calls_busy, vtol_patrol_calls_clear_busy, vtol_patrol_calls_aim_unit, vtol_patrol_calls_aim_point, vtol_patrol_calls_clear_target, vtol_patrol_calls_heading, vtol_patrol_calls_alloc, vtol_patrol_calls_free, vtol_patrol_calls_name, vtol_patrol_calls_construct, vtol_patrol_calls_destroy, vtol_patrol_calls_queue_head, vtol_patrol_calls_queue_front, vtol_patrol_calls_span, vtol_patrol_calls_rewrite, vtol_patrol_calls_begin_flight, vtol_patrol_calls_goal_point, vtol_patrol_calls_goal_target, vtol_patrol_calls_hold, vtol_patrol_calls_replace, vtol_patrol_calls_pick, vtol_patrol_calls_chosen };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolPatrolCall {
    VtolPatrolCalled called{};
    uint8_t argument_count{};
    VtolPatrolRef arguments[13]{};
    VtolPatrolRef result{};
};
inline constexpr VtolPatrolCall vtol_patrol_calls[] = {
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 8192}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 221}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 441}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 661}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 111}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 8}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 8}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 8}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 4294966032}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 74496}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 74496}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 16384}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 74496}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 8192}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 74496}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_aim_point, 3, {{vtol_patrol_unit, 0}, {vtol_patrol_order, 34}, {-1, 0}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 16384}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_clear_target, 2, {{vtol_patrol_unit, 0}, {-1, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_pick, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 240}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 320}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 24576}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 24576}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 24576}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 24576}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 4288988368}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-2, 0}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 892585}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 2320912276}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4262487042}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4262487042}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 4262487042}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4262487042}},
    {vtol_patrol_calls_aim_point, 3, {{vtol_patrol_unit, 0}, {vtol_patrol_order, 34}, {-1, 2}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 306818389}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1136558592}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 457191426}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4279773696}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 656528641}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1108807424}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1108807424}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 1108807424}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4122373377}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 2564370774}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 852376321}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2111145217}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2199303936}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1473186562}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 305666817}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1827988482}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1965045248}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3280100097}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4285202946}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3637007873}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3637007873}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3637007873}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2427492864}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3823068673}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3018775809}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 704801282}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 207931648}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 688980225}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4208161536}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2970358018}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1417992194}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1417992194}},
    {vtol_patrol_calls_clear_target, 2, {{vtol_patrol_unit, 0}, {-1, 2}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2891116288}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 829385474}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1147423488}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 559680002}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 559680002}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 559680002}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 559680002}},
    {vtol_patrol_calls_aim_point, 3, {{vtol_patrol_unit, 0}, {vtol_patrol_order, 34}, {-1, 2}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 574288783}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 662551553}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2538100480}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2876931841}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2424072192}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 727519233}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1531981314}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1531981314}},
    {vtol_patrol_calls_clear_target, 2, {{vtol_patrol_unit, 0}, {-1, 2}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 379801600}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 483664640}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 843409153}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_target, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_target, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 142027}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 265209858}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1909239296}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1509056002}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2703527168}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2213428737}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 719061504}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1893533185}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3042760448}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 318288896}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 597889537}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3911603457}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2213354498}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 840809217}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2130808834}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1287167232}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1581389826}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1685570560}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1685570560}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 1685570560}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 1387293594}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1903116800}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4216579842}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_target, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_target, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 18723}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4056375041}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1581458688}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2187906818}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 562565633}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3245902081}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3199536129}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3939301890}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1005245954}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2788486658}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3601447937}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1468533506}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 4294966994}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3167008768}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2853483778}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2303078401}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3510016770}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_begin_flight, 4, {{vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1788624128}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1918291969}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 95250177}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4028068096}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1823611650}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 320}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4252590338}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 938202624}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1156994304}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 224}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 777472001}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3663858177}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 439626753}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 729058818}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3075317504}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3840115202}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3215578882}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3460422145}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_begin_flight, 4, {{vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1234747905}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3366073090}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3237669632}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2373572354}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 983706114}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 323489026}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2783781378}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3538799104}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2562278658}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3818806017}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3818806017}},
    {vtol_patrol_calls_clear_busy, 2, {{vtol_patrol_unit, 0}, {-1, 3818806017}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 4045712974}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 960}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1723088384}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 574211842}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1439771392}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 3819624}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3097441025}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2428408320}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2298277376}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3450801666}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2396922114}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4003796226}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_pick, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 928}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 550454786}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {vtol_patrol_target, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3954142465}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2583772160}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2551571714}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1148896258}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 803559169}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_pick, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 4294443280}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 391610370}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
};
// End of reference cases xxvwjqjjgv.
// clang-format on

// clang-format off
// Reference cases, generated: set xjstggvvkm, 136 cases. Do not edit by hand.
enum AirToAirBuffer : int8_t { air_to_air_unit, air_to_air_definition, air_to_air_weapon, air_to_air_motion, air_to_air_order, air_to_air_target, air_to_air_target_definition, air_to_air_linked, air_to_air_other, air_to_air_first_block, air_to_air_second_block, air_to_air_goal, air_to_air_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AirToAirRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AirToAirCase {
    const char* name{};
    AirToAirRef unit_ref{};
    AirToAirRef order_ref{};
    uint32_t events{};
    uint32_t esi{};
    AirToAirRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_foot{};
    uint16_t unit_heading{};
    int32_t unit_alt{};
    uint8_t unit_stage{};
    uint32_t unit_flags{};
    uint16_t definition_run{};
    int16_t definition_cruise{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    uint8_t weapon_flags{};
    int16_t motion_pace{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    AirToAirRef order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    AirToAirRef order_next{};
    uint8_t target_activity{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    uint32_t target_definition_traits{};
    uint32_t linked_marks{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    int32_t game_gravity{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into air_to_air_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_to_air_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AirToAirCase air_to_air_cases[] = {
    {"air step 6 turn left on a table step", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 16480u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 517285846u, 0, 2, 0, 7},
    {"air step 6 turn right on a table step", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 3u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 49247u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 847425747u, 2, 2, 7, 7},
    {"air step 7 clamp low x high z", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 1048576, 0, 536870912, 1, 4660u, 32767, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 7u, 4096u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 2, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 512, 589824, 32767, 1000u, 2, false, 0, 4, 2, 14, 8},
    {"air step 7 clamp high x low z", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 536870912, 0, 1048576, 1, 4660u, 32767, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 7u, 4096u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 2, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 512, 589824, 32767, 1000u, 2, false, 0, 6, 2, 22, 8},
    {"air leaves, squad linked", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2u, 610839777u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 0u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {air_to_air_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 5, false, 0, 8, 0, 30, 1},
    {"air step 4 high stage, target and no extra", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 0u, 1, 4u, 0u, {air_to_air_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 1009410666u, 8, 6, 31, 7},
    {"air step 4 high stage, extra and no target", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 0u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 1009410666u, 14, 4, 38, 7},
    {"air step 4 high stage, no builder found", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 0u, 1, 4u, 0u, {air_to_air_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 4, true, 44252162u, 18, 6, 45, 8},
    {"air step 4 low stage with a high event", {air_to_air_unit, 0}, {air_to_air_order, 0}, 256u, 610839777u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 24, 0, 53, 3},
    {"air step 3 hold from the range", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 24, 4, 56, 7},
    {"air step 3 hold from the attack run", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 7u, 100, 2048u, 1000, 0u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, false, 0, 28, 4, 63, 7},
    {"air step 5 length equals the limit", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 49545216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 5u, 0u, {-1, 0}, 16777216, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 1, true, 1412299379u, 32, 3, 70, 7},
    {"air step 5 count not set, far away", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 1090519040, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 5u, 0u, {-1, 0}, 16777216, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, 2, true, 1412299379u, 35, 4, 77, 7},
    {"recorded 0", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3175219333u, 457346881u, {air_to_air_motion, 0}, 734728832, 1979052712, 1024637812, (-32767 - 1), 12073u, 0, 1u, 151257088u, 2u, 204, 2048u, 2, 28u, 0, 255u, 3920618830u, {air_to_air_target, 0}, 734728138, 1308775029, 430094846, 20158, -16470, 3, 1, 0, 1368777781u, {-1, 0}, 163u, 857945313, 513198614, 760871015, 16778707u, 164u, 22240u, 32767, 32767, 1179648, 0, 2397089859u, 7, false, 0, 39, 12, 84, 3},
    {"recorded 1", {air_to_air_unit, 0}, {air_to_air_order, 0}, 30998548u, 398453753u, {air_to_air_motion, 0}, 1229981442, 117895166, 66956572, 5, 1156u, 614917629, 0u, 151257088u, 1u, 11731, 2049u, 2, 91u, 7, 7u, 1996989164u, {air_to_air_target, 0}, 412505751, 1050397986, 66955156, 25407, 18921, -1, 100, 5000, 1933361897u, {-1, 0}, 170u, -1355181613, 39458195, 963575092, 16778963u, 108u, 16788004u, 256, 0, 589824, 32767, 1000u, 5, false, 0, 51, 12, 87, 2},
    {"recorded 2", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3254517828u, 726525111u, {air_to_air_motion, 0}, 44931620, 136858438, 47896201, 32767, 19943u, 1133481314, 5u, 151912448u, 32768u, 32767, 2049u, 1229964233, 154u, 30, 3u, 684449327u, {air_to_air_target, 0}, 63995018, 909153211, 47900097, -23983, -11241, 3, 1, 0, 945131142u, {-1, 0}, 82u, 1181195048, 22018641, 555338049, 16780787u, 109u, 54309u, 32767, 256, 706571890, 582883635, 1000u, 0, false, 0, 63, 2, 89, 2},
    {"recorded 3", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1534658560u, 481650081u, {air_to_air_motion, 0}, 718075725, 951898446, 47716122, 2, 5638u, 32767, 128u, 151650304u, 1u, 0, 134285312u, 1, 24u, 1, 7u, 1283882151u, {-1, 0}, 718072778, 38891659, 23660695, -12522, 15851, 2, -1, 70000, 376898869u, {-1, 0}, 217u, 1630533461, 30048396, 23230170, 16779987u, 78u, 16817138u, 27921, 32602, 589824, 32767, 123456u, 7, false, 0, 65, 0, 91, 0},
    {"recorded 5", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3716153345u, 728080667u, {air_to_air_motion, 0}, 13548419, 988004336, 12948636, 0, 48720u, 756954596, 128u, 151257088u, 65535u, 0, 67585u, -3, 213u, 0, 8u, 3589525839u, {air_to_air_target, 0}, 13550640, -1284222112, 1307919153, 9662, 22370, 2, 100, 50, 1068796302u, {-1, 0}, 155u, 288970496, 41230090, -2119701353, 16781123u, 150u, 17341u, 256, 9946, 65536, 756954596, 4294967040u, 5, false, 0, 65, 12, 91, 2},
    {"recorded 6", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1147338752u, 1758208287u, {air_to_air_motion, 0}, -1010695625, 1814027373, 15930846, (-32767 - 1), 17730u, 1860574656, 255u, 151257088u, 65535u, 100, 134219777u, 5, 150u, -30, 255u, 3108234135u, {air_to_air_target, 0}, -1023912698, 339719535, 15934810, 28009, 22019, 1, 0, 0, 2165880205u, {-1, 0}, 186u, 34445337, -390449170, -718729136, 16779731u, 63u, 16793607u, 0, 0, 1179648, 1860574656, 1016149426u, 7, false, 0, 77, 0, 93, 0},
    {"recorded 7", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3157001216u, 1483842699u, {air_to_air_motion, 0}, 1737585665, 882773271, 283451409, (-32767 - 1), 44938u, 173268930, 0u, 151257088u, 235u, 1, 67584u, 2, 143u, 1, 4u, 3464055695u, {air_to_air_target, 0}, 40152427, 390389146, 283455460, 16859, -17792, 1, 1, 0, 3321366937u, {-1, 0}, 254u, 137456834, 1389261004, 594005788, 16777971u, 176u, 2785u, 4096, 22145, 7476, 173268930, 1000u, 5, false, 0, 77, 0, 93, 5},
    {"recorded 8", {air_to_air_unit, 0}, {air_to_air_order, 0}, 825753728u, 403303273u, {air_to_air_motion, 0}, 55482395, 1834671787, 160162590, 1, 4816u, 32767, 5u, 151261184u, 2u, 100, 134219777u, 32767, 23u, 1, 2u, 1690385995u, {air_to_air_target, 0}, 41399897, 1496203503, 160161147, -13433, -22827, 2147483647, 0, 0, 695257290u, {air_to_air_linked, 0}, 24u, 866186622, 223459374, 17250585, 16780003u, 44u, 83911043u, 20048, 0, 2, 32767, 123456u, 7, false, 0, 77, 0, 98, 0},
    {"recorded 9", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3470460932u, 2025061583u, {air_to_air_motion, 0}, 748477755, 66633770, 21593396, 1, 41974u, 0, 127u, 150994944u, 1u, 32767, 67584u, 919, 199u, -1, 6u, 2111123118u, {air_to_air_target, 0}, 748474125, -2058253004, 17264381, -11258, -16996, 2, 99, 591869886, 1631897627u, {air_to_air_linked, 0}, 209u, 28709829, -1129597668, 25110545, 16778083u, 247u, 83896047u, 4096, 0, 65536, 0, 4294967040u, 0, false, 0, 77, 12, 98, 7},
    {"recorded 10", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4100653200u, 195501629u, {air_to_air_motion, 0}, 1033061642, 13246493, -2063206653, 5, 45636u, 1648025102, 127u, 151257088u, 0u, 0, 2048u, 13289, 73u, 30, 0u, 1343069284u, {-1, 0}, 1036441650, 1962334786, 368571764, -31135, 5410, -1, 1, 0, 4047926406u, {air_to_air_linked, 0}, 226u, -504972113, 2117605418, 444810644, 16780211u, 246u, 16810303u, 256, 0, 589824, 1648025102, 4294967040u, 1, false, 0, 89, 0, 105, 4},
    {"recorded 11", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3513450752u, 999062895u, {air_to_air_motion, 0}, 683614193, -1338703522, 14419755, -1, 61531u, 0, 128u, 151257088u, 1u, 100, 2048u, 2, 194u, 1675, 5u, 2854077314u, {air_to_air_target, 0}, 685811251, 52746029, 6843068, -22061, -11246, 2147483647, 101, 1, 644822400u, {-1, 0}, 18u, 42278774, 586901797, -69498058, 16779793u, 94u, 83941244u, 32767, 256, 7476, 0, 0u, 5, false, 0, 89, 12, 109, 2},
    {"recorded 13", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3659202581u, 1935722439u, {air_to_air_motion, 0}, 39587270, 1201220647, 28214303, -1, 2842u, 1868747512, 4u, 151650304u, 0u, 1, 2048u, 941, 29u, 7, 128u, 1829934355u, {air_to_air_target, 0}, 39590921, 840727843, -786666541, -1196, 21885, 2147483647, 0, 0, 2645073125u, {-1, 0}, 179u, 456741982, 292294652, 921686776, 16780050u, 111u, 83941427u, 21027, 28590, 455, 1868747512, 4294967040u, 7, true, 1457263870u, 101, 12, 111, 3},
    {"recorded 14", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2917138452u, 1345062957u, {air_to_air_motion, 0}, 856462705, 58232288, 40527983, 1, 18068u, 1552858945, 4u, 151650304u, 32768u, 0, 0u, 97, 200u, -1, 3u, 865732134u, {-1, 0}, -1093569613, 797295653, 40529999, -23543, -32262, -1, 99, 1, 3774950458u, {-1, 0}, 33u, 61268548, 1928503733, 219765365, 16778371u, 32u, 83911131u, 27210, 32767, 455, 32767, 123456u, 5, false, 0, 113, 0, 114, 2},
    {"recorded 16", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3406104720u, 712574287u, {air_to_air_motion, 0}, 968189519, 939322679, 190724991, -1, 7220u, 49238331, 255u, 151650304u, 1u, 100, 2049u, -1, 149u, 2, 255u, 772810760u, {air_to_air_target, 0}, 968186713, 1729509608, 190721675, -8851, 31612, 0, 1, -333543337, 1296378178u, {air_to_air_linked, 0}, 161u, 48935239, 667750088, 930991333, 16778609u, 113u, 16792688u, 0, 27866, 589824, 49238331, 123456u, 5, false, 0, 113, 12, 116, 2},
    {"recorded 17", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2822310036u, 771567587u, {air_to_air_motion, 0}, 1624442564, 23341349, 315851599, 32767, 25260u, 634136609, 6u, 151257088u, 2u, 32767, 67585u, 0, 66u, 1, 9u, 1694371798u, {air_to_air_target, 0}, 533087985, 204814098, 63946559, 16269, -23710, 2, 99, 0, 1584529607u, {-1, 0}, 3u, 539454368, 1808596492, 15764412, 16778435u, 177u, 16795495u, 0, 256, 196608, 634136609, 0u, 7, true, 1230174123u, 125, 12, 118, 8},
    {"recorded 18", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1056507968u, 1116796453u, {air_to_air_motion, 0}, 53412216, -1141861228, 1809825592, (-32767 - 1), 48539u, 32767, 251u, 151257088u, 0u, 7332, 2049u, 32767, 17u, -1, 6u, 781467538u, {-1, 0}, 22133270, 979511839, 1837545743, 6544, 7204, 1, 99, 70000, 1466107350u, {-1, 0}, 226u, 738558786, 306877059, 28831775, 16778483u, 245u, 16787080u, 0, 4096, 420051, 32767, 1000u, 0, false, 0, 137, 3, 126, 2},
    {"recorded 19", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2139750400u, 2053297693u, {air_to_air_motion, 0}, 606912129, 2015683514, 19658961, 5, 52634u, 0, 4u, 151257088u, 0u, 182, 2049u, 1261, 213u, 7, 5u, 2623842748u, {air_to_air_target, 0}, 579711208, 1173032557, 37266328, -26317, 15445, -1, 99, 0, 3810161911u, {air_to_air_linked, 0}, 58u, 58307920, 17005896, 392256349, 16777235u, 182u, 83949190u, 0, 0, 422858, 0, 123456u, 2, true, 1859602608u, 140, 19, 128, 7},
    {"recorded 20", {air_to_air_unit, 0}, {air_to_air_order, 0}, 424214533u, 1569258387u, {air_to_air_motion, 0}, -2059613214, 738200518, 25369297, 2, 42356u, 736248204, 51u, 151257088u, 331u, 100, 65537u, -1, 10u, 0, 3u, 840919609u, {-1, 0}, 24209919, 1915422723, 872782, 17540, 19724, 3, 100, 0, 2394090392u, {-1, 0}, 185u, 507353431, 33727903, 558740358, 16780835u, 101u, 37032u, 4086, 32767, 65536, 736248204, 1000u, 5, false, 0, 159, 0, 135, 6},
    {"recorded 21", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4279435524u, 2035822377u, {air_to_air_motion, 0}, 48050416, 33749806, 764532255, 0, 44404u, 0, 5u, 151650304u, 2u, 1, 65536u, 1, 95u, 2, 4u, 2308491883u, {air_to_air_target, 0}, 21046772, 701389991, 744738658, -18059, -14290, 1, -1, 0, 3001694295u, {air_to_air_linked, 0}, 160u, 45951353, 2129911736, 55384220, 16778707u, 26u, 16821154u, 256, 256, 1179648, 0, 123456u, 1, false, 0, 159, 12, 141, 3},
    {"recorded 23", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1468531712u, 392499633u, {air_to_air_motion, 0}, 363767082, 50739497, 608585275, 0, 4047u, 32767, 1u, 151257088u, 190u, 100, 67585u, 15305, 13u, 0, 4u, 4164422037u, {-1, 0}, 397204128, 1032527935, 608589097, 18372, 19040, 3, -1, -2000156155, 489687484u, {-1, 0}, 250u, 33219909, 42620328, 303902483, 16777443u, 92u, 25683u, 32767, 8074, 455, 32767, 1000u, 5, false, 0, 171, 0, 144, 2},
    {"recorded 25", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2518286356u, 487238923u, {air_to_air_motion, 0}, -982598929, 37349555, 846283392, -1, 25450u, 1751663143, 255u, 151257088u, 0u, 0, 67584u, -456794988, 201u, 0, 7u, 879288742u, {air_to_air_target, 0}, -982602021, 908395312, 846283425, 19104, -27558, 0, 1, 0, 2718536266u, {-1, 0}, 32u, 1086050354, 264673899, 929235131, 16781123u, 108u, 16819605u, 256, 32697, 589824, 0, 4294967040u, 2, false, 0, 171, 14, 146, 3},
    {"recorded 26", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3744989184u, 1226510295u, {air_to_air_motion, 0}, -1181499669, 66193148, 12914684, 32767, 31791u, 438947639, 5u, 151261184u, 357u, 100, 0u, -3, 157u, 1, 6u, 3212753397u, {-1, 0}, -1168947090, 443209831, 485222497, -29007, 27240, 2147483647, 0, 0, 2079476986u, {-1, 0}, 90u, 2008337146, -174480108, 415175449, 16778083u, 36u, 67154871u, 256, 32767, 1179648, 438947639, 0u, 1, true, 1303992234u, 185, 4, 149, 7},
    {"recorded 28", {air_to_air_unit, 0}, {air_to_air_order, 0}, 231672016u, 1898503401u, {air_to_air_motion, 0}, 62254697, 921918822, 32316044, 1, 42095u, 32767, 127u, 151650304u, 0u, 0, 2048u, 1, 64u, 2, 1u, 2027427100u, {-1, 0}, 62253448, 132272253, 32317333, -26002, -32478, 1, 1, 0, 347656630u, {air_to_air_linked, 0}, 208u, -387405510, -1444843964, 1164863212, 16780930u, 70u, 62107u, 0, 256, 455, 32767, 123456u, 0, false, 0, 189, 4, 156, 2},
    {"recorded 29", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2836660816u, 1810349149u, {air_to_air_motion, 0}, 872140487, 2133961090, -242361226, 0, 41906u, 2032334751, 255u, 151257088u, 32768u, 1, 67584u, -3, 210u, 2, 5u, 1533812073u, {-1, 0}, 1836186984, 42072079, 786666261, 7981, -27449, -1, 100, 0, 1581146574u, {air_to_air_linked, 0}, 146u, 840974638, -1140732135, 943599544, 16779921u, 14u, 83926262u, 19028, 0, 1179648, 2032334751, 4294967040u, 0, false, 0, 193, 4, 158, 2},
    {"recorded 30", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3080978432u, 1004778571u, {air_to_air_motion, 0}, 837892916, 63882871, 785271960, 32767, 362u, 32767, 6u, 151523328u, 2u, 1, 67585u, 1, 254u, -1, 1u, 3582564306u, {air_to_air_target, 0}, 829280470, 523512601, 762174571, 24325, -25472, -1, 100, 0, 4097101245u, {air_to_air_linked, 0}, 137u, 27750462, 748051702, 290920696, 16777267u, 210u, 39626u, 32767, 4096, 196608, 32767, 1000u, 5, false, 0, 197, 0, 160, 1},
    {"recorded 31", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2803564688u, 731803853u, {air_to_air_motion, 0}, 1057352037, 417821494, -1611624983, 0, 25077u, 32767, 0u, 151257088u, 65535u, 32767, 2048u, 3, 153u, -24015, 2u, 2569044811u, {air_to_air_target, 0}, 1054567539, 1037382084, 49648015, 8727, -24410, -1, 0, 0, 2831482222u, {air_to_air_linked, 0}, 35u, 699409715, 1231237085, 1174111482, 16780449u, 54u, 83925861u, 32767, 32767, 65536, 32767, 1039949309u, 8, true, 788511002u, 197, 12, 161, 4},
    {"recorded 32", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3459844224u, 1679585107u, {air_to_air_motion, 0}, 55923524, 552423548, -82157688, (-32767 - 1), 58865u, 0, 5u, 151257088u, 0u, 100, 67584u, 929, 80u, -1, 7u, 655040908u, {air_to_air_target, 0}, 55920259, 190835098, 24438595, -32370, 5599, 0, 1, 70000, 1546782784u, {air_to_air_linked, 0}, 170u, 926290394, 385901844, 13125518, 16780978u, 1u, 67143906u, 256, 341, 2, 0, 123456u, 2, true, 114353534u, 209, 14, 165, 3},
    {"recorded 34", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1155532801u, 1742269815u, {air_to_air_motion, 0}, 1003488984, 836588223, 983656241, 32767, 38023u, 1942851126, 128u, 151257088u, 2u, 0, 65536u, 1956, 93u, -30, 5u, 912616320u, {air_to_air_target, 0}, 1003492698, 795399119, 983656080, -19863, -6132, 2, 101, 0, 4258231584u, {-1, 0}, 121u, 807765392, 1729557701, 23082682, 16780883u, 129u, 67153484u, 256, 0, 196608, 32767, 123456u, 1, true, 1962275927u, 223, 16, 168, 7},
    {"recorded 39", {air_to_air_unit, 0}, {air_to_air_order, 0}, 310050960u, 526598061u, {air_to_air_motion, 0}, 727525478, 55401173, 1074027546, 1, 52054u, 1847497545, 4u, 151257088u, 3u, 50, 65537u, 5, 215u, -30, 1u, 3004037613u, {-1, 0}, 707572445, -922329741, 401023653, 3401, 3445, 0, 0, 0, 2683049132u, {-1, 0}, 0u, 51370323, 46089644, 48507660, 16777875u, 180u, 83898773u, 14874, 4096, 589824, 1847497545, 4294967040u, 8, true, 753501940u, 239, 0, 175, 4},
    {"recorded 42", {air_to_air_unit, 0}, {air_to_air_order, 0}, 729677968u, 906141085u, {air_to_air_motion, 0}, 583622060, 701576995, 828314305, 1, 10590u, 32767, 4u, 151257088u, 32768u, 0, 2048u, 0, 27u, -30, 1u, 1725261681u, {air_to_air_target, 0}, 592149987, 43207209, 17963938, 15075, 9414, 1, 99, 70000, 564180096u, {-1, 0}, 251u, 60569986, 977552962, 20572664, 16778160u, 103u, 67116379u, 256, 26496, 1, 32767, 2241915336u, 5, false, 0, 239, 0, 179, 5},
    {"recorded 44", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3379495568u, 957978321u, {air_to_air_motion, 0}, 427279164, 402674797, -1177345548, (-32767 - 1), 2819u, 1973189428, 0u, 151650304u, 384u, 100, 0u, 0, 219u, 1, 5u, 3560141046u, {-1, 0}, 427279071, 258505520, -1182368945, -26528, -7832, 0, 99, 0, 1965568041u, {-1, 0}, 203u, 9339977, 165353676, -134837602, 16781057u, 70u, 67159215u, 0, 4096, 1179648, 0, 1000u, 7, false, 0, 239, 1, 184, 8},
    {"recorded 47", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4006086657u, 1429899569u, {air_to_air_motion, 0}, 23439152, 604083704, 308988187, 0, 33962u, 397250664, 68u, 151257088u, 2u, 211, 134219776u, 1255, 10u, -30, 0u, 4167127286u, {air_to_air_target, 0}, 23437001, 1961441303, 280286629, 21772, 14671, 2147483647, -1, 0, 3939169549u, {-1, 0}, 91u, 46361076, 48607740, 896503605, 16777283u, 183u, 83919246u, 32767, 19914, 535313755, 964043184, 4294967040u, 7, false, 0, 240, 0, 192, 0},
    {"recorded 48", {air_to_air_unit, 0}, {air_to_air_order, 0}, 101515264u, 1965886575u, {air_to_air_motion, 0}, -1634460605, 12792890, 725587737, (-32767 - 1), 35153u, 32767, 255u, 151257088u, 18724u, 50, 2049u, 5802, 201u, -1, 4u, 1096433517u, {air_to_air_target, 0}, 53360127, 406237796, 725588041, -19096, -11139, 3, -1, 70000, 2702209411u, {-1, 0}, 169u, 382649853, 14131093, 814370302, 16778995u, 140u, 16829500u, 32767, 0, 1, 32767, 0u, 4, false, 0, 240, 14, 192, 3},
    {"recorded 49", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2716401664u, 599648511u, {air_to_air_motion, 0}, 2076530553, 369237281, 1986014554, -1, 1128u, 0, 128u, 151261184u, 13015u, 32767, 2049u, 1111, 155u, 30, 8u, 3811702067u, {air_to_air_target, 0}, 36895171, 72376935, 1986017056, -3412, -27989, 737386440, -1, 0, 1355741540u, {-1, 0}, 233u, 24826233, 741326956, 59905098, 16780211u, 190u, 83899826u, 18466, 256, 65536, 0, 2599112528u, 7, false, 0, 254, 13, 195, 8},
    {"recorded 53", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2864318464u, 854705671u, {air_to_air_motion, 0}, 333930240, 436371312, 979190805, 32767, 40486u, 32767, 1u, 151650304u, 3u, 1103, 67584u, -1, 77u, -1, 7u, 310348205u, {-1, 0}, 1056080707, 29354985, 979188011, -9246, -29016, 2, 101, 70000, 1848881327u, {air_to_air_linked, 0}, 186u, 807349842, 1601124290, 919170346, 16780418u, 14u, 83889847u, 0, 0, 455, 32767, 123456u, 2, true, 520097714u, 267, 2, 203, 8},
    {"recorded 54", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1370292308u, 2043032337u, {air_to_air_motion, 0}, -479336081, 416005790, 902494284, 1, 65237u, 0, 5u, 151650304u, 0u, 0, 67585u, -1, 32u, -1, 5u, 1581745688u, {air_to_air_target, 0}, -479332297, 243221296, 902493034, 31019, -10771, 0, -1, 0, 1555531950u, {-1, 0}, 242u, 1377115840, 968724511, 693006225, 16778754u, 160u, 83932892u, 0, 23988, 521777232, 0, 123456u, 5, false, 0, 269, 0, 211, 6},
    {"recorded 60", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4174121988u, 1473627437u, {air_to_air_motion, 0}, 202908717, 1173877607, 50799130, 57, 22741u, 32767, 6u, 151257088u, 1u, 32767, 2049u, 1, 4u, -1, 255u, 1743721189u, {air_to_air_target, 0}, 202908775, 781976996, 50802544, -25028, 24596, 0, -1, 0, 597165588u, {-1, 0}, 50u, 358205322, 820263494, 30544569, 16780752u, 117u, 16819317u, 4096, 4096, 455, 32767, 123456u, 5, false, 0, 269, 0, 217, 6},
    {"recorded 62", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1566507521u, 711066031u, {air_to_air_motion, 0}, -1702804628, 40900381, -153543159, 1, 12922u, 154837477, 128u, 151257088u, 65535u, 50, 2049u, 1, 213u, -30, 8u, 843403467u, {air_to_air_target, 0}, -1702806645, 47826021, 1422400454, 25880, 11810, 2, -1, 0, 523489467u, {-1, 0}, 27u, 26510509, 361822602, 665369923, 16779171u, 85u, 57350u, 8180, 4096, 363974138, 154837477, 132686057u, 8, true, 140287462u, 269, 12, 223, 4},
    {"recorded 68", {air_to_air_unit, 0}, {air_to_air_order, 0}, 440795904u, 577904297u, {air_to_air_motion, 0}, 2062231884, 1848061006, 1839448042, (-32767 - 1), 19520u, 1703948721, 255u, 151650304u, 1u, 30640, 2048u, 0, 196u, 2, 7u, 1885840169u, {air_to_air_target, 0}, 664868242, 2133235441, 1839446478, -11734, 8764, 3, -1, 1938141465, 809043762u, {air_to_air_linked, 0}, 2u, 1714019356, 31543124, 56856625, 16778915u, 220u, 15610u, 32767, 0, 1, 1703948721, 1000u, 2, false, 0, 281, 14, 227, 8},
    {"recorded 69", {air_to_air_unit, 0}, {air_to_air_order, 0}, 410322432u, 182786165u, {air_to_air_motion, 0}, 2842004, 564293751, 22891731, 32767, 42611u, 1079986296, 4u, 151257088u, 42272u, 0, 134219776u, -1, 218u, -1, 3u, 1061308454u, {-1, 0}, 2840112, 391809418, 87994604, -3421, 14138, 0, 1112605323, 5000, 4029051034u, {-1, 0}, 123u, 257171379, 578459803, 612092979, 16778241u, 158u, 16820675u, 0, 32767, 196608, 32767, 1000u, 7, false, 0, 295, 0, 235, 0},
    {"recorded 75", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4293656576u, 107160833u, {air_to_air_motion, 0}, -846288386, 55611036, 1911948497, 32767, 26609u, 1007199728, 128u, 151257088u, 166u, 32767, 67584u, 1083, 147u, -28099, 0u, 4009768074u, {-1, 0}, -846285348, 63081021, 1903904929, -7924, 2641, 3, 101, 5000, 108681579u, {air_to_air_linked, 0}, 1u, 47145511, 260806464, 357383886, 16778448u, 174u, 83943471u, 256, 28487, 455, 1007199728, 123456u, 5, false, 0, 295, 0, 235, 2},
    {"recorded 80", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1974140928u, 2024018133u, {air_to_air_motion, 0}, 461695786, 1426530948, 777312152, (-32767 - 1), 17667u, 1783059208, 1u, 151257088u, 1u, 50, 67585u, 2, 75u, 1, 1u, 3425946654u, {air_to_air_target, 0}, 461696222, 17424746, 777313909, 10929, -11586, 2, -1, 70000, 1134537669u, {-1, 0}, 194u, 51667673, 61053790, 60799597, 16779955u, 196u, 67138010u, 256, 256, 2, 32767, 3719365105u, 1, false, 0, 295, 12, 237, 4},
    {"recorded 82", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3943303168u, 488611651u, {air_to_air_motion, 0}, 12481706, 306360530, 471195473, -1, 13230u, 1934352155, 6u, 151257088u, 3u, 32767, 2048u, 5, 149u, 1, 3u, 1096244999u, {-1, 0}, 42886051, 897267069, 481345273, 27196, -20113, -1, -1, 70000, 3500460301u, {-1, 0}, 168u, 1021357681, 585945686, -1520302464, 16777521u, 88u, 83896770u, 4096, 256, 868930, 1934352155, 123456u, 1, false, 0, 307, 7, 241, 7},
    {"recorded 83", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3944022016u, 42965099u, {air_to_air_motion, 0}, 1484635484, -911778139, 191691090, 62, 37145u, 32767, 0u, 151257088u, 2u, 341, 2048u, -1, 8u, -30078, 8u, 204225662u, {air_to_air_target, 0}, 1498822895, 126180925, 191692088, 29663, -28881, 2, 101, 0, 1694166334u, {-1, 0}, 49u, 167602493, 553442076, 644424883, 16777218u, 247u, 8804u, 32767, 3692, 65536, 32767, 123456u, 7, false, 0, 314, 12, 248, 3},
    {"recorded 84", {air_to_air_unit, 0}, {air_to_air_order, 0}, 328663425u, 1930529747u, {air_to_air_motion, 0}, 1349083517, 83427403, 20484889, 2, 34230u, 1028015646, 38u, 151257088u, 0u, 0, 2049u, 0, 74u, -30, 0u, 579687232u, {air_to_air_target, 0}, 1349087328, 46631943, 40806537, -5626, -6221, -225227663, 0, 0, 3163203808u, {-1, 0}, 26u, 46738367, 63949921, 784551138, 16778529u, 83u, 83913779u, 12251, 32767, 455, 32767, 1000u, 1, true, 83035306u, 326, 12, 251, 4},
    {"recorded 85", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3928753156u, 475906573u, {air_to_air_motion, 0}, 261938446, 1540282564, 45438100, 39, 32029u, 32767, 0u, 151257088u, 3u, 32767, 67584u, 2, 13u, 0, 6u, 46547357u, {-1, 0}, 261942095, 30246376, 68113607, 26633, 17739, 2147483647, 0, 5000, 278525211u, {air_to_air_linked, 0}, 50u, 62396886, 1602983308, 666596130, 16780547u, 97u, 83893457u, 0, 23621, 1027714921, 32767, 4294967040u, 5, false, 0, 338, 0, 255, 2},
    {"recorded 86", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1901789188u, 741885277u, {air_to_air_motion, 0}, 612315620, 428201818, 1922666107, 32767, 24972u, 1102325908, 128u, 150994944u, 0u, 1, 67585u, 1, 0u, -9774, 8u, 1195759671u, {-1, 0}, 628971674, 59213329, 1929181672, -27981, -5639, 0, 1, 2067887130, 418144545u, {-1, 0}, 24u, 470995026, 33215413, 444340660, 16778003u, 191u, 48491u, 32767, 4096, 589824, 1102325908, 1000u, 7, true, 575796057u, 338, 0, 257, 8},
    {"recorded 87", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3017867268u, 1813624787u, {air_to_air_motion, 0}, 965823504, 219371170, 27962642, (-32767 - 1), 15139u, 0, 0u, 151650304u, 3u, 100, 67585u, 0, 218u, 7, 1u, 3800091059u, {air_to_air_target, 0}, 1995468918, 45254798, 27966487, 13842, 15267, 2, 99, 0, 3353234843u, {-1, 0}, 250u, 682476329, -1060518017, 898984745, 16779315u, 156u, 67153357u, 0, 11879, 455, 0, 1000u, 0, false, 0, 338, 13, 265, 7},
    {"recorded 90", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1438842884u, 819517205u, {air_to_air_motion, 0}, 385822479, 1919985285, 60939079, 26, 4165u, 32767, 127u, 151650304u, 50u, 50, 67585u, 17737, 121u, 7, 0u, 3852324584u, {-1, 0}, 561565986, 2044203188, 20543412, 3219, 600, 3, 100, 0, 1618934253u, {-1, 0}, 104u, 1503236955, 1032783850, 1767569614, 16780530u, 197u, 13561u, 4096, 32767, 455, 32767, 123456u, 5, false, 0, 351, 0, 272, 5},
    {"recorded 91", {air_to_air_unit, 0}, {air_to_air_order, 0}, 167772177u, 128270963u, {air_to_air_motion, 0}, 243538946, 19860883, 45260807, 2, 35006u, 32767, 255u, 151257088u, 32768u, 0, 2048u, 3, 139u, 1, 2u, 4273154833u, {air_to_air_target, 0}, 57539354, 1777015486, 66259365, 3827, -26204, -1, 0, 0, 1948245017u, {-1, 0}, 219u, 1469507709, 38470803, 803984912, 16778483u, 133u, 83923283u, 4096, 32646, 196608, 32767, 4086336583u, 1, false, 0, 351, 12, 277, 7},
    {"recorded 98", {air_to_air_unit, 0}, {air_to_air_order, 0}, 193331201u, 282199371u, {air_to_air_motion, 0}, 2112082737, 1451463135, 2022355794, 2, 55382u, 0, 0u, 151912448u, 71u, 50, 67584u, 0, 53u, -1, 6u, 4128918210u, {air_to_air_target, 0}, 837599931, 15809721, 2022356075, 23081, -10029, 2147483647, 100, 0, 1826444759u, {-1, 0}, 99u, 31836151, 580248709, 330057943, 16779217u, 2286u, 57827u, 0, 256, 1179648, 0, 1000u, 5, false, 0, 363, 0, 284, 5},
    {"recorded 100", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3412197388u, 1742639365u, {air_to_air_motion, 0}, 64144617, 62000255, 458848913, 32767, 9386u, 0, 5u, 151257088u, 2u, 100, 65537u, -3, 79u, 7, 7u, 3736469338u, {-1, 0}, 1048529040, 407152162, -2110859796, -2912, -24558, -1443605945, 1, 1, 1084705607u, {-1, 0}, 162u, 653574034, 268770254, 23475267, 16778706u, 2u, 67121569u, 0, 4096, 196608, 0, 4294967040u, 5, false, 0, 363, 0, 289, 6},
    {"recorded 104", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1474232320u, 422743057u, {-1, 0}, -392315818, 170078999, 252060681, -1, 13992u, 1719444806, 13u, 151257088u, 32768u, 50, 2049u, -1, 17u, -1, 0u, 202023270u, {-1, 0}, -392319442, 93782827, 252058954, -13124, 30396, 0, -1, 70000, 3961929973u, {-1, 0}, 83u, -2081204407, 22080022, 13667010, 16780227u, 169u, 36896u, 32767, 256, 669900, 0, 4294967040u, 7, true, 1166654723u, 363, 0, 295, 3},
    {"recorded 105", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2859794581u, 667869857u, {air_to_air_motion, 0}, 509174787, 32314060, 31575357, (-32767 - 1), 22210u, 1207853982, 5u, 151650304u, 139u, 53, 67585u, 3, 74u, -30, 1u, 59490087u, {-1, 0}, 14019511, 344861225, 31573091, -9147, 22683, 1, 0, 0, 91024709u, {air_to_air_linked, 0}, 74u, 896591805, 1034596794, 1701418324, 16780083u, 140u, 83938289u, 32767, 256, 589824, 327467519, 4294967040u, 7, false, 0, 363, 1, 298, 8},
    {"recorded 106", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2354906260u, 921930207u, {air_to_air_motion, 0}, -1243795444, 1064603563, 306380818, 0, 56077u, 75898624, 127u, 150994944u, 0u, 13894, 2048u, 2, 129u, 1, 3u, 1739643455u, {air_to_air_target, 0}, -1243794045, 504105708, 313182972, 10691, -5944, 2, 0, 0, 989545770u, {-1, 0}, 203u, 63851262, 467556515, 1716481393, 16778290u, 122u, 67140085u, 0, 4096, 455, 75898624, 123456u, 8, true, 786475944u, 364, 12, 306, 4},
    {"recorded 111", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3735814144u, 905716895u, {air_to_air_motion, 0}, 117730163, 617349813, 987344484, -1, 48497u, 32767, 128u, 151257088u, 0u, 50, 67584u, -3, 91u, 2, 3u, 3011881106u, {air_to_air_target, 0}, 51287381, 434333908, -1618983806, 19556, 19343, 2, 0, 0, 294763670u, {air_to_air_linked, 0}, 218u, 379943831, 888455648, 21395049, 16781091u, 8u, 43546u, 32767, 0, 196608, 32767, 0u, 0, false, 0, 376, 13, 310, 7},
    {"recorded 118", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2973368576u, 1859340115u, {air_to_air_motion, 0}, 658326207, 584202695, 1833575763, (-32767 - 1), 2256u, 578534549, 5u, 151650304u, 3u, 14482, 67585u, 1482597582, 4u, 0, 0u, 4137205992u, {air_to_air_target, 0}, 654294378, 913452671, 1860966536, 4525, -16820, 2, 1390393922, -1077950506, 3936986920u, {-1, 0}, 246u, 983977768, 859241117, 19091452, 16779763u, 2071u, 51751u, 4096, 0, 2, 0, 0u, 5, false, 0, 389, 0, 317, 6},
    {"recorded 121", {air_to_air_unit, 0}, {air_to_air_order, 0}, 552011792u, 552606013u, {air_to_air_motion, 0}, 539365736, 18257382, 452299011, 5, 5686u, 32767, 6u, 150994944u, 46146u, 3214, 2048u, 22673, 200u, -1, 4u, 441312515u, {air_to_air_target, 0}, 506403211, 1029683661, 996714468, 22570, -29612, 2147483647, 101, 0, 775441771u, {-1, 0}, 129u, 47073027, 33784732, -76563564, 16779379u, 216u, 6121u, 8328, 0, 455, 32767, 701145102u, 4, true, 1982907524u, 389, 21, 323, 7},
    {"recorded 125", {air_to_air_unit, 0}, {air_to_air_order, 0}, 86769792u, 1402506749u, {air_to_air_motion, 0}, 47731428, 47811678, 477537140, (-32767 - 1), 40997u, 32767, 185u, 151257088u, 32768u, 17885, 2048u, 1, 199u, 0, 2u, 327826488u, {air_to_air_target, 0}, 23186995, 304016925, 2070958290, -9479, -20685, -1, -1, 70000, 3687817373u, {-1, 0}, 209u, 38140235, 43161520, 705485864, 16780801u, 90u, 67151739u, 0, 21071, 1179648, 32767, 576224775u, 1, true, 1150420971u, 410, 12, 330, 7},
    {"recorded 131", {air_to_air_unit, 0}, {air_to_air_order, 0}, 610074689u, 641401653u, {air_to_air_motion, 0}, 581985694, 1045432, 1238924305, 2, 7581u, 1921289848, 127u, 151257088u, 54027u, 32767, 2049u, 0, 152u, 2, 2u, 3996288365u, {air_to_air_target, 0}, 581987727, 19858786, 1238920955, -14222, 8199, 3, 99, 1, 1252880889u, {-1, 0}, 225u, 121052408, 435095608, 267213964, 16778771u, 246u, 83926194u, 32767, 4096, 1179648, 699661646, 4189937193u, 0, false, 0, 422, 4, 337, 2},
    {"recorded 138", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3032419589u, 996357521u, {air_to_air_motion, 0}, 44498676, -1685498134, 17296070, -1, 22586u, 32767, 4u, 0u, 38484u, 1, 2048u, 5454, 85u, -14077, 8u, 2240276476u, {air_to_air_target, 0}, 44501636, 23725237, 81142849, 15273, 19371, 3, 100, 0, 2005873921u, {-1, 0}, 115u, 25548267, 13895303, -1616086227, 16777891u, 218u, 83904776u, 32767, 256, 455, 32767, 2482405835u, 7, false, 0, 426, 0, 339, 0},
    {"recorded 140", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3500409136u, 974722469u, {air_to_air_motion, 0}, 39762843, 2033193801, -1854502644, -1, 62690u, 0, 1u, 151257088u, 2u, 1, 2048u, 8412, 197u, 1, 5u, 432091300u, {air_to_air_target, 0}, 15627683, 13312189, -1864155947, -16157, 22159, 0, 1490053648, 70000, 3179873522u, {-1, 0}, 129u, 62217046, 840166612, 1408709200, 16779267u, 198u, 67132152u, 8895, 5739, 455, 0, 3634720820u, 5, false, 0, 426, 0, 339, 5},
    {"recorded 144", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1435107332u, 252433711u, {air_to_air_motion, 0}, 29075391, 412607381, 789793475, 32767, 25136u, 0, 1u, 151257088u, 25437u, 0, 67585u, 2, 130u, 30, 2u, 1514523573u, {air_to_air_target, 0}, 29076569, 791918926, 802738524, 13013, 1432, 0, 99, 0, 902829263u, {-1, 0}, 137u, 1406561328, 63027281, -613911180, 16780083u, 2194u, 67126160u, 21653, 256, 1179648, 0, 460119026u, 5, false, 0, 426, 0, 344, 6},
    {"recorded 148", {air_to_air_unit, 0}, {air_to_air_order, 0}, 555220993u, 1953865815u, {air_to_air_motion, 0}, 1030392714, 950048899, 18243245, 32767, 25026u, 375047374, 6u, 151257088u, 299u, 50, 2048u, -3, 59u, 2, 1u, 101990475u, {air_to_air_target, 0}, 22678592, 43898949, 18242314, 4674, -9922, 3, 0, 265510415, 185863613u, {-1, 0}, 177u, 46893833, -1300841594, 66547837, 16778931u, 149u, 67125413u, 256, 32767, 65536, 375047374, 123456u, 5, false, 0, 426, 0, 350, 6},
    {"recorded 149", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1165426945u, 1182801943u, {air_to_air_motion, 0}, 506665380, 663815311, -785475784, (-32767 - 1), 26543u, 32767, 128u, 151257088u, 23500u, 13717, 65536u, 2, 205u, -30, 7u, 3119217484u, {air_to_air_target, 0}, 504143736, 46124251, -786351276, 17753, -23456, 2147483647, 101, 0, 803975992u, {-1, 0}, 17u, 1062390545, 447077669, 625609654, 16784627u, 231u, 16781933u, 0, 4096, 522262432, 32767, 1000u, 5, false, 0, 426, 0, 356, 5},
    {"recorded 151", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2339833861u, 124992153u, {air_to_air_motion, 0}, 713755566, 29324733, 1585350900, 32767, 54428u, 0, 1u, 151257088u, 2u, 32767, 67585u, 3, 242u, -1, 2u, 130086035u, {air_to_air_target, 0}, -758208435, 32112465, 1585354973, -24947, 28577, -1, -607416212, 0, 4277005741u, {-1, 0}, 203u, 882916370, 33072902, 559684624, 16778577u, 100u, 83911699u, 32767, 4096, 7476, 0, 1000u, 5, false, 0, 426, 0, 361, 5},
    {"recorded 152", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1697841169u, 468754601u, {air_to_air_motion, 0}, 918800398, 54535767, 63972887, 0, 13384u, 238375578, 255u, 151912448u, 3u, 5752, 2049u, 5, 98u, -4436, 8u, 839085049u, {-1, 0}, 918803825, 864690248, 87850596, 25707, -12366, -914128904, 1, 70000, 2110836686u, {-1, 0}, 96u, 291629167, 345740188, 1496537473, 16781027u, 237u, 83928481u, 31031, 4096, 589824, 0, 123456u, 5, false, 0, 426, 0, 366, 5},
    {"recorded 153", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3270183044u, 324044223u, {air_to_air_motion, 0}, 1295813427, 30011146, 180067439, 2, 2467u, 338013655, 5u, 151650304u, 65535u, 32767, 65536u, 26, 144u, 7, 4u, 449692090u, {-1, 0}, 326856678, 15215867, -1906416733, 3413, -28413, 3, 99, 1870504568, 1710711939u, {-1, 0}, 90u, 50711962, 896653999, 735158182, 16777667u, 107u, 16802299u, 4096, 4096, 7476, 1537247002, 0u, 8, true, 1128189546u, 426, 0, 371, 8},
    {"recorded 154", {air_to_air_unit, 0}, {air_to_air_order, 0}, 619118612u, 1082592941u, {air_to_air_motion, 0}, 31791538, 4599051, 1590447286, 2, 39426u, 1448533238, 6u, 151650304u, 2u, 50, 67584u, -1, 30u, 31523, 2u, 2311069239u, {-1, 0}, 34775107, 43442596, 1610549973, -22809, 4298, 1, 100, 50, 1080905817u, {-1, 0}, 213u, 25665155, 64150868, 115521084, 3907u, 223u, 83938923u, 256, 4096, 455, 1448533238, 0u, 5, false, 0, 426, 0, 379, 2},
    {"recorded 156", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2582448192u, 589935549u, {air_to_air_motion, 0}, 630755863, 557060256, 33393627, 1, 16011u, 8147513, 6u, 151650304u, 3u, 32767, 2049u, 1, 80u, 0, 128u, 250965488u, {-1, 0}, 630759268, 22713876, 701456702, 1291, 11891, 2147483647, 101, 70000, 3189473737u, {-1, 0}, 99u, 239109120, 19657074, -643709771, 16781089u, 10u, 16812971u, 256, 0, 455, 0, 1000u, 0, false, 0, 426, 3, 381, 2},
    {"recorded 157", {air_to_air_unit, 0}, {air_to_air_order, 0}, 78708752u, 1631372417u, {air_to_air_motion, 0}, 968840359, 894397536, 393053048, 33, 28475u, 1508785543, 4u, 151257088u, 110u, 27856, 65537u, 5, 30u, 1, 4u, 4076587776u, {air_to_air_target, 0}, 968836608, 1725746805, 393052639, 6427, -32304, 3, 1, 0, 1662665850u, {air_to_air_linked, 0}, 19u, 227277916, 2019771414, -1438435287, 16780995u, 190u, 38816u, 0, 256, 589824, 1508785543, 123456u, 0, false, 0, 429, 13, 383, 7},
    {"recorded 161", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3433498640u, 1214930607u, {air_to_air_motion, 0}, 43565153, -1909482221, 36445272, 0, 47211u, 32767, 1u, 151257088u, 65535u, 286, 65536u, 5, 1u, 7, 128u, 1348478266u, {-1, 0}, 65854308, 475693729, 36446700, 11958, -3834, 2147483647, 1, 70000, 2945242539u, {-1, 0}, 24u, 267449134, 64851406, 979300107, 16778291u, 253u, 16827721u, 256, 4096, 2, 32767, 0u, 0, true, 1064196173u, 442, 0, 390, 7},
    {"recorded 163", {air_to_air_unit, 0}, {air_to_air_order, 0}, 824115200u, 943292687u, {air_to_air_motion, 0}, 698425332, 515598676, 20085342, 0, 35996u, 750536724, 0u, 151257088u, 65535u, 830, 2048u, 2, 7u, -1, 4u, 2690242119u, {-1, 0}, 723254905, 141886404, 13541964, 358, 23869, 2147483647, 101, 0, 2019755309u, {-1, 0}, 218u, 728968329, 10790476, 28647962, 16778257u, 98u, 83928559u, 8852, 0, 589824, 32767, 1000u, 0, true, 1195908255u, 442, 0, 397, 7},
    {"recorded 170", {air_to_air_unit, 0}, {air_to_air_order, 0}, 493488128u, 935143123u, {air_to_air_motion, 0}, 354867538, 49660241, 508976040, 2, 31162u, 1532826495, 63u, 151912448u, 3u, 50, 2048u, 3, 64u, 1, 7u, 960924730u, {air_to_air_target, 0}, 407540829, 2145678489, 508973774, -31738, -11526, -1, 1, 0, 180965684u, {air_to_air_linked, 0}, 33u, 767149182, 1605593382, 796497224, 16780995u, 160u, 16783059u, 32767, 256, 65536, 1532826495, 1000u, 0, true, 1665139515u, 442, 12, 404, 7},
    {"recorded 173", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2009007121u, 2114318285u, {air_to_air_motion, 0}, -2039207531, -1383077045, 541897178, 5, 48694u, 0, 1u, 151257088u, 32768u, 32767, 67584u, 1328045922, 13u, -5122, 8u, 2075859722u, {air_to_air_target, 0}, 61703799, 464305447, 531731782, -13572, 14818, 2, 100, 0, 2859105712u, {-1, 0}, 138u, 46083539, 333232415, 188453420, 16777313u, 134u, 17628u, 4096, 4096, 1179648, 0, 123456u, 7, true, 935509086u, 454, 12, 411, 3},
    {"recorded 181", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2663579797u, 1352015951u, {air_to_air_motion, 0}, 36204684, 55007742, 25954605, 5, 12397u, 32767, 4u, 151257088u, 2u, 0, 67584u, 32767, 76u, -5308, 255u, 890629626u, {air_to_air_target, 0}, 453783120, 56499963, 58379424, 29782, 22473, 1, 1, 0, 3264066139u, {-1, 0}, 154u, -1617361126, 225838743, 50961931, 16778707u, 151u, 83914890u, 0, 32767, 1179648, 32767, 0u, 0, false, 0, 466, 12, 414, 7},
    {"recorded 182", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1040252928u, 1543627021u, {air_to_air_motion, 0}, 52643416, 36837430, 47155298, -1, 65188u, 466250730, 128u, 151257088u, 270u, 100, 2049u, 1, 10u, 30, 4u, 3724793375u, {air_to_air_target, 0}, 52639795, -809800777, 40533954, 7818, -945, 2, 69443903, 0, 298398734u, {air_to_air_linked, 0}, 26u, 423953787, -1805492654, 568048469, 16778849u, 176u, 16778786u, 256, 32767, 1, 1996395272, 4294967040u, 7, false, 0, 478, 13, 421, 8},
    {"recorded 188", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3784313040u, 1702197357u, {air_to_air_motion, 0}, 1166391555, 837772638, 828344910, 5, 30010u, 565985725, 5u, 151257088u, 1u, 24326, 65536u, 0, 210u, 0, 7u, 2695711087u, {air_to_air_target, 0}, 1166388334, 16418701, 46846461, 14168, -11571, -1, 100, 0, 2084452778u, {-1, 0}, 178u, 1381481224, 24204655, 218576996, 16779762u, 241u, 43665u, 27611, 32767, 998292115, 1722447071, 123456u, 0, false, 0, 491, 3, 429, 2},
    {"recorded 191", {air_to_air_unit, 0}, {air_to_air_order, 0}, 242483220u, 1503632591u, {air_to_air_motion, 0}, 62003380, 1763577610, 983271047, (-32767 - 1), 25097u, 0, 127u, 0u, 1u, 100, 67584u, 655, 90u, 7, 5u, 571780464u, {-1, 0}, 73255019, 1247644830, 952434106, 5867, 29464, 2147483647, 0, -1, 2068588782u, {-1, 0}, 104u, -1670653839, 845485859, 64485507, 16780817u, 105u, 11534u, 256, 32767, 1179648, 0, 123456u, 7, false, 0, 494, 0, 431, 0},
    {"recorded 207", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1694630032u, 1125858399u, {air_to_air_motion, 0}, 60495533, 597209160, 663216256, 0, 20203u, 563957665, 208u, 150994944u, 1u, 0, 67584u, 1, 144u, -1, 3u, 2622382342u, {-1, 0}, 60493323, 378060919, 651763848, -4552, 1932, 0, 170914414, 1005379655, 3443349851u, {-1, 0}, 40u, 1580859150, 1912227322, 35802875, 16779235u, 79u, 83888926u, 4096, 29624, 65536, 56250477, 0u, 1, true, 823698276u, 494, 5, 431, 7},
    {"recorded 211", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2096433152u, 37466403u, {air_to_air_motion, 0}, 103518857, 413589205, 1048475065, 5, 39500u, 0, 0u, 151257088u, 1u, 0, 67584u, 3, 214u, 30, 7u, 1468691440u, {-1, 0}, -814971039, 377015748, 1048476582, -1881, -29794, 0, 99, 0, 3114580145u, {-1, 0}, 217u, 1205881793, 1270755688, -1474750209, 16782403u, 247u, 16832364u, 0, 5951, 7476, 0, 123456u, 8, true, 485126650u, 499, 0, 438, 4},
    {"recorded 219", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3128885252u, 240465231u, {air_to_air_motion, 0}, 832754216, 265191505, 61101941, (-32767 - 1), 19928u, 0, 39u, 151650304u, 65535u, 1, 2049u, -132689374, 217u, -1, 4u, 982294453u, {air_to_air_target, 0}, 832755936, 29183780, 46220081, -10715, -20755, 0, 0, 0, 2617791725u, {-1, 0}, 9u, 548706025, 82471035, 87527747, 16778817u, 85u, 15955u, 256, 256, 697496493, 0, 0u, 8, true, 2082397410u, 499, 12, 442, 4},
    {"recorded 232", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4071686273u, 280903565u, {air_to_air_motion, 0}, 902186012, 817092619, 63813229, 0, 59083u, 32767, 5u, 151257088u, 3u, 0, 2049u, -3, 79u, -13560, 3u, 2982865508u, {-1, 0}, 900479111, 34785791, -1478288550, -29585, -11658, 2, 101, 0, 2925222189u, {air_to_air_linked, 0}, 104u, 48973789, 67019220, 58500402, 16778291u, 172u, 12524u, 32767, 256, 196608, 32767, 123456u, 0, true, 977160849u, 511, 0, 446, 7},
    {"recorded 234", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3886154112u, 1123765815u, {air_to_air_motion, 0}, 391988229, 20430568, 50764816, 2, 45288u, 1828349251, 123u, 151257088u, 21164u, 10434, 134285312u, 2, 10u, 1, 4u, 3445051029u, {-1, 0}, 358648260, 24358428, 28068041, -6528, 12587, 2, 1592733552, 1, 2439036414u, {air_to_air_linked, 0}, 98u, -1796542718, 1066130838, 902798130, 16780754u, 178u, 24093u, 4096, 32767, 760858672, 0, 1000u, 7, false, 0, 511, 0, 453, 0},
    {"recorded 238", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2106001408u, 859067947u, {air_to_air_motion, 0}, 193916195, 17415079, 1002835581, 5, 58435u, 999867563, 236u, 134217728u, 32768u, 1, 2048u, 5, 222u, -30, 1u, 3947912951u, {air_to_air_target, 0}, 193919386, 47306341, 724633794, 20610, 18628, 2147483647, 0, 0, 971003001u, {-1, 0}, 99u, 177707680, 53933262, 16046361, 16778403u, 151u, 83925476u, 4096, 0, 455, 1107087611, 1000u, 1, true, 822426448u, 511, 12, 453, 4},
    {"recorded 247", {air_to_air_unit, 0}, {air_to_air_order, 0}, 312017408u, 1661245121u, {air_to_air_motion, 0}, 880283104, 828838016, 1324262552, 32767, 10386u, 960067759, 127u, 134217728u, 0u, 121, 67585u, 357189296, 18u, 2, 0u, 3966740632u, {air_to_air_target, 0}, 53057689, 647055002, 60056958, 23119, 24085, -1, 562206245, 0, 610115860u, {-1, 0}, 17u, 25888582, 39856404, 1948749276, 16778467u, 162u, 16833423u, 4096, 256, 65536, 960067759, 1000u, 0, false, 0, 523, 13, 457, 7},
    {"recorded 249", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2715025412u, 2059314025u, {air_to_air_motion, 0}, 47441429, 41067599, 906982149, -1, 2761u, 32767, 1u, 151257088u, 32768u, 233, 67584u, 32767, 77u, -17722, 128u, 3219492740u, {air_to_air_target, 0}, 41743428, 46870575, 817514312, -26696, -23005, 0, 101, 0, 571805731u, {-1, 0}, 216u, 52598022, -1767390205, 44753257, 16777523u, 35u, 16777572u, 0, 13678, 196608, 32767, 1000u, 7, false, 0, 536, 13, 464, 8},
    {"recorded 257", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2537881732u, 1823644027u, {air_to_air_motion, 0}, 589121304, 1424352634, 41731917, -1, 25642u, 1941087078, 127u, 0u, 2u, 50, 2049u, 757808429, 223u, 7, 6u, 3040469778u, {-1, 0}, 621278594, -1099003185, 12485948, -22064, 1750, 2, 0, 5000, 87129106u, {-1, 0}, 192u, 55448434, 745640280, 66415845, 16778449u, 133u, 16800978u, 5380, 4096, 2, 1506940688, 0u, 7, false, 0, 549, 0, 472, 0},
    {"recorded 261", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1808401920u, 541496217u, {air_to_air_motion, 0}, 793448811, 36349479, 1114867769, 5, 12662u, 1651685382, 127u, 151257088u, 32768u, 100, 67584u, 2, 79u, 1, 7u, 1522924562u, {air_to_air_target, 0}, 795447532, 777950237, 51302484, -11720, -5427, 3, -68241026, 0, 3014970754u, {air_to_air_linked, 0}, 2u, 714252466, 230100549, 64147580, 16780897u, 243u, 83914280u, 9940, 0, 2, 0, 0u, 7, false, 0, 549, 11, 472, 8},
    {"recorded 264", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2764571136u, 1906825657u, {air_to_air_motion, 0}, 379530610, 675840564, 969077341, 2, 34268u, 854228282, 0u, 151257088u, 2u, 100, 134219776u, 0, 136u, 7, 1u, 1752077560u, {air_to_air_target, 0}, 55156613, 41013817, 972365202, -3544, 20715, 0, 99, 0, 382528674u, {-1, 0}, 235u, 799546940, 537198535, 100886003, 16780866u, 29u, 16797613u, 32767, 4096, 1, 395482157, 714938402u, 7, false, 0, 560, 0, 480, 0},
    {"recorded 268", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2039089184u, 1562016687u, {air_to_air_motion, 0}, 455507494, 553034294, 339093672, 32767, 50926u, 1957474191, 255u, 151257088u, 9316u, 50, 2049u, 1745343244, 10u, -1, 128u, 1120307251u, {-1, 0}, 468794272, 452081679, 339093944, -10961, -25365, 2, -1185456488, 0, 632219879u, {-1, 0}, 171u, 198104257, 966058445, -257149964, 16777683u, 2268u, 16800159u, 4096, 256, 196608, 32767, 1000u, 5, false, 0, 560, 0, 480, 5},
    {"recorded 270", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3573088260u, 647425079u, {air_to_air_motion, 0}, 251867910, 379285103, 20292285, 32767, 54239u, 244366977, 5u, 151650304u, 2u, 435, 2049u, 32767, 19u, -30, 6u, 975599998u, {air_to_air_target, 0}, 251868786, 489174945, 1054006036, 18540, 18251, 0, -1, 0, 3098210604u, {-1, 0}, 2u, 681107490, -1539269943, 51832638, 16777442u, 111u, 67139260u, 256, 4096, 2, 679879154, 3932112841u, 0, true, 2121147051u, 560, 12, 485, 7},
    {"recorded 271", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1531707521u, 1091355317u, {air_to_air_motion, 0}, 19556117, 11090786, 538563143, (-32767 - 1), 8865u, 1878390232, 6u, 151912448u, 2u, 32767, 67584u, 5, 14u, 1, 2u, 1959207826u, {-1, 0}, 21281676, 40188552, 568529953, 15632, -9111, 0, -1, 0, 4283473252u, {-1, 0}, 32u, 156810467, -756913731, 448620845, 16779859u, 152u, 83896190u, 4096, 32767, 778419796, 0, 123456u, 1, true, 750983792u, 572, 0, 492, 7},
    {"recorded 300", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2652965008u, 1401254517u, {air_to_air_motion, 0}, 34285742, 1312462101, 5742507, 1, 44524u, 0, 4u, 151650304u, 0u, 1, 0u, 1, 11u, 7, 4u, 458713314u, {-1, 0}, 821294542, 1280482759, 53201958, 15173, 12980, 1263247633, -997292986, 0, 2642333142u, {-1, 0}, 129u, -1160907802, -543824904, 262485901, 16777393u, 149u, 32660u, 32767, 32767, 1, 0, 1000u, 4, true, 1578994217u, 572, 4, 499, 3},
    {"recorded 304", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2374568448u, 535631197u, {air_to_air_motion, 0}, 896629231, 53744128, 31791207, 21, 52146u, 620890686, 6u, 151257088u, 166u, 50, 67584u, 20464, 202u, 30, 5u, 2877478791u, {-1, 0}, 303365303, 849544345, 987144613, 18408, 14923, 3, 1, 0, 3512713628u, {-1, 0}, 128u, 955616983, 1076649541, 48007593, 16780611u, 2253u, 28362u, 0, 32767, 179964566, 620890686, 4294967040u, 0, false, 0, 576, 1, 502, 7},
    {"recorded 305", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3105095696u, 291049497u, {air_to_air_motion, 0}, 679140828, -718552855, 968116307, 2, 55961u, 0, 5u, 134217728u, 43u, 598, 2049u, 731, 156u, 30, 5u, 2635245484u, {-1, 0}, 936604426, 739202998, 997943861, 15080, 27222, 2147483647, 1, 70000, 948818131u, {-1, 0}, 235u, 1468998023, -423525307, 310840889, 16780593u, 191u, 83891134u, 256, 32767, 585807517, 0, 123456u, 8, true, 1848631860u, 577, 0, 509, 4},
    {"recorded 309", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1981939716u, 1457127881u, {air_to_air_motion, 0}, 43095094, 376942785, 27347409, 2, 18911u, 1438402270, 6u, 151257088u, 22341u, 100, 2049u, 5, 78u, 30, 4u, 3621840642u, {-1, 0}, 18756635, 35629467, 34112127, -21177, -27294, 1, 0, 0, 3402571135u, {-1, 0}, 241u, 691697674, 754296598, 151912545, 16784162u, 95u, 16834676u, 32767, 4096, 854937, 1438402270, 4294967040u, 7, true, 44785579u, 577, 0, 513, 8},
    {"recorded 319", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2421096448u, 1688433469u, {-1, 0}, 47169229, 2114823670, 65811547, -1, 25819u, 32767, 1u, 151912448u, 54443u, 531, 2048u, 3, 134u, 2, 0u, 3637920395u, {air_to_air_target, 0}, 56289192, 154786510, 33550603, 6606, -13875, 0, -1, 70000, 3090426029u, {air_to_air_linked, 0}, 130u, 81459420, 206993643, 53058148, 16780962u, 133u, 16796496u, 256, 5452, 196608, 32767, 4294967040u, 0, true, 652402025u, 577, 12, 521, 7},
    {"recorded 326", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2236874772u, 1655075429u, {-1, 0}, 1112897456, 15824733, 13801098, 32767, 1106u, 430873853, 1u, 151261184u, 32768u, 1, 2049u, 3, 82u, 7, 0u, 1138297771u, {air_to_air_target, 0}, 981691727, 438792386, 20212580, 19037, 449, 1, 1, 0, 53085282u, {-1, 0}, 90u, 21864239, 19206577, 522572663, 16778402u, 216u, 16784517u, 4096, 27127, 589824, 430873853, 4294967040u, 7, false, 0, 589, 12, 528, 3},
    {"recorded 331", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1779302416u, 1433863973u, {air_to_air_motion, 0}, -1322444031, 36467507, 732950771, 5, 15614u, 1205848886, 6u, 151257088u, 1u, 50, 67584u, 3, 164u, 0, 4u, 2428548387u, {-1, 0}, -1322448098, 1284782435, 763123377, -10034, 15554, 1, 1942643883, 0, 3160062971u, {-1, 0}, 51u, 32783184, 30187254, 316679524, 16780800u, 253u, 67160249u, 4096, 32767, 1179648, 0, 4294967040u, 5, false, 0, 601, 0, 531, 6},
    {"recorded 332", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2075983889u, 386051859u, {air_to_air_motion, 0}, 523339299, 18411023, 140632688, 32767, 23579u, 32767, 127u, 151257088u, 3u, 153, 67585u, 1, 209u, 7, 6u, 1625603306u, {air_to_air_target, 0}, 552944180, 37575165, 140635194, 30872, -19106, -1, 0, 0, 3589559644u, {-1, 0}, 18u, 2047329403, 842328190, 905530271, 2883u, 161u, 1496u, 256, 0, 65536, 32767, 123456u, 5, false, 0, 601, 0, 537, 6},
    {"recorded 350", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2210070528u, 1680996475u, {air_to_air_motion, 0}, 177807640, 43459913, 1318563070, 5, 8196u, 0, 128u, 150994944u, 27u, 0, 2049u, 0, 85u, 30, 5u, 4238323090u, {air_to_air_target, 0}, 148997513, -1135558712, 1300080396, 13573, 6945, 1, 99, 0, 974950081u, {air_to_air_linked, 0}, 17u, 31561519, 34526462, 175373462, 16780211u, 192u, 55411u, 22305, 14383, 196608, 0, 1000u, 7, true, 212895393u, 601, 11, 543, 8},
    {"recorded 352", {air_to_air_unit, 0}, {air_to_air_order, 0}, 107283024u, 290075241u, {air_to_air_motion, 0}, 246060717, 1460689615, 416124567, (-32767 - 1), 24205u, 1934347222, 4u, 151650304u, 1u, 1, 2048u, 5, 69u, 0, 4u, 1676550300u, {air_to_air_target, 0}, 246059910, 164722486, 416123900, -24124, 15647, 2147483647, 0, -1, 1118588385u, {-1, 0}, 160u, -648996131, 896490734, 340789609, 16779427u, 139u, 16806908u, 32767, 32767, 1179648, 0, 2727073507u, 0, false, 0, 612, 5, 551, 2},
    {"recorded 373", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2339504129u, 747708667u, {air_to_air_motion, 0}, 26552764, 544695821, 1846995689, -1, 56641u, 0, 128u, 151257088u, 32768u, 100, 67585u, -1, 215u, 2, 6u, 4071641150u, {-1, 0}, 37969094, 52103766, 14308337, -6254, -13172, 0, 0, 70000, 2070557966u, {-1, 0}, 217u, 502812560, 52673172, 651779556, 16778849u, 251u, 67142565u, 18879, 4096, 589824, 0, 0u, 8, true, 1812747672u, 617, 0, 553, 4},
    {"recorded 383", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4100128769u, 1773401621u, {air_to_air_motion, 0}, 895806052, 897414512, -852119622, 13, 21722u, 666521700, 1u, 151257088u, 1u, 0, 67584u, 1444971882, 135u, 0, 6u, 1618554644u, {air_to_air_target, 0}, 895802292, -1599553733, -873180992, 22878, -3542, 0, 1, 0, 4133441944u, {-1, 0}, 138u, 42591377, 1770176574, 18920824, 16777250u, 53u, 83946846u, 11798, 6118, 395048161, 0, 2137096295u, 7, false, 0, 617, 13, 557, 8},
    {"recorded 401", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1364132225u, 747011403u, {air_to_air_motion, 0}, 808956043, 911196384, 419065537, 5, 56093u, 663388653, 128u, 151257088u, 2u, 50, 2048u, 32767, 11u, 0, 2u, 3007713256u, {air_to_air_target, 0}, 835987999, -582802183, 425882534, 19208, 29485, -1, 0, 303473453, 915123526u, {-1, 0}, 129u, 51846988, 27631935, 28121386, 16777377u, 127u, 16840023u, 32767, 4096, 499701, 663388653, 1000u, 0, false, 0, 630, 13, 565, 7},
    {"recorded 443", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3452567812u, 1409164039u, {air_to_air_motion, 0}, 25056315, 1059116097, 59929396, -1, 57849u, 32767, 6u, 134217728u, 3u, 32767, 0u, 0, 139u, 30, 7u, 2185314022u, {-1, 0}, -809990039, 39043316, 2135324607, 23604, -8535, 0, 99, 70000, 642162928u, {-1, 0}, 18u, 30984213, 1392286093, 608725486, 16780499u, 157u, 67126020u, 30227, 0, 65536, 32767, 1000u, 0, false, 0, 643, 1, 572, 7},
    {"recorded 449", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2766733317u, 1297289279u, {air_to_air_motion, 0}, -2143013629, -449171419, -290279499, 1, 50199u, 960492268, 128u, 151257088u, 282u, 28181, 67585u, -1086541301, 22u, -30, 2u, 143936506u, {-1, 0}, -2114974331, 40111237, -57757704, -29269, -25801, -1, -498446340, 0, 387213728u, {-1, 0}, 177u, -618299735, -1851393646, 19125853, 16778723u, 245u, 67128499u, 16362, 32767, 533083246, 0, 4294967040u, 1, false, 0, 644, 0, 579, 7},
    {"recorded 450", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1995571716u, 403414575u, {air_to_air_motion, 0}, 54732162, 559305630, 34524725, -1, 38297u, 0, 127u, 151650304u, 0u, 0, 67585u, 3, 196u, -30, 4u, 4224193896u, {air_to_air_target, 0}, 54733692, -925306596, 34527940, 23937, 6109, 0, 101, 0, 1784365523u, {-1, 0}, 83u, 24225269, 674976836, 61107404, 16781075u, 125u, 83937328u, 27609, 4096, 65536, 0, 123456u, 1, true, 582888446u, 644, 12, 586, 3},
    {"recorded 488", {air_to_air_unit, 0}, {air_to_air_order, 0}, 98566145u, 742946637u, {air_to_air_motion, 0}, 51968329, 243893833, 489919888, (-32767 - 1), 23108u, 663771256, 128u, 151650304u, 2u, 100, 2049u, 22516, 27u, 30, 8u, 1903526464u, {air_to_air_target, 0}, 51965639, 40852014, 480629980, 25937, -10192, 3, 1, 0, 2765125293u, {-1, 0}, 105u, 34013184, 447776518, 1883500195, 16782307u, 49u, 67153663u, 0, 4096, 589824, 1046887288, 123456u, 5, false, 0, 656, 0, 589, 6},
    {"recorded 620", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2966488080u, 789457355u, {air_to_air_motion, 0}, 571118974, 281042155, 390776255, 5, 42464u, 32767, 6u, 151523328u, 2u, 310, 2049u, 3, 24u, 7, 2u, 2014254399u, {-1, 0}, -1953380587, 18897881, 1283006168, -15143, 2286, -1, 0, 0, 2849939739u, {-1, 0}, 104u, 639998150, 947498925, 56725817, 16777555u, 202u, 16782005u, 26252, 0, 196608, 32767, 3251444420u, 7, true, 1255794319u, 656, 0, 595, 8},
    {"recorded 644", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4051435781u, 1444168113u, {air_to_air_motion, 0}, 31217372, 853188063, 1346196746, 0, 61548u, 0, 128u, 151257088u, 0u, 0, 67584u, 1285, 221u, 1, 1u, 500657101u, {-1, 0}, 17002262, 771938420, 1346199303, 3467, 26286, 0, 99, 0, 2113680569u, {-1, 0}, 163u, -2022513549, 36141218, 135967073, 16781042u, 154u, 67140157u, 26402, 32767, 1179648, 0, 4294967040u, 0, true, 1273296797u, 656, 0, 603, 7},
    {"recorded 707", {air_to_air_unit, 0}, {air_to_air_order, 0}, 634716692u, 1143501697u, {air_to_air_motion, 0}, 1487988037, 1880567197, 497963056, 2, 1540u, 1233784046, 255u, 151523328u, 21172u, 4, 65537u, 3, 8u, 30, 3u, 1896883473u, {-1, 0}, 1517554270, 1062426046, 497963528, 29704, -30098, 2, 100, 0, 3222150240u, {air_to_air_linked, 0}, 52u, 1393295818, -253971641, 63304676, 16779267u, 69u, 67173492u, 5292, 15173, 455, 1233784046, 1000u, 7, false, 0, 656, 1, 610, 8},
    {"recorded 735", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3029794817u, 1812152129u, {air_to_air_motion, 0}, 62379842, 46679520, 263489619, 2, 52081u, 457940821, 127u, 151650304u, 32768u, 100, 67584u, 3, 135u, 1, 3u, 4049368367u, {air_to_air_target, 0}, 1000032972, 39676530, 263486549, -29766, -3031, -1923214149, 1, 50, 2363943291u, {-1, 0}, 83u, 16242148, -555824707, 50844570, 803u, 203u, 45398u, 6952, 32767, 1, 457940821, 1000u, 5, false, 0, 657, 0, 618, 6},
    {"recorded 768", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1908475908u, 1040791371u, {air_to_air_motion, 0}, 63562897, 23129512, 625501319, 2, 58272u, 32767, 128u, 150994944u, 32768u, 32767, 2048u, -3, 0u, 30, 128u, 3076340362u, {air_to_air_target, 0}, 52950090, 55315924, 647829076, 4512, -3381, 2147483647, -1, 0, 3126311464u, {-1, 0}, 195u, 294109755, 336385461, 260901546, 16780387u, 116u, 26555u, 256, 32767, 455, 32767, 4294967040u, 8, true, 1326267582u, 657, 12, 624, 4},
    {"recorded 839", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1476788357u, 1918997269u, {air_to_air_motion, 0}, 41423484, 1011078585, 742098866, 2, 9159u, 32767, 0u, 151650304u, 32768u, 32767, 67584u, 0, 206u, -29721, 2u, 3855902834u, {air_to_air_target, 0}, 41424570, 44577291, 742097633, -19190, 287, 0, 0, 70000, 1325085440u, {air_to_air_linked, 0}, 130u, 582063941, 21283578, 20027621, 16777507u, 225u, 67142016u, 4096, 23012, 455, 32767, 4294967040u, 0, true, 1677689437u, 669, 12, 628, 7},
    {"recorded 896", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3923968208u, 740166343u, {air_to_air_motion, 0}, 1017460505, 21172118, 1066510555, 2, 48335u, 32767, 128u, 151650304u, 21741u, 32767, 67584u, 3, 158u, 26870, 0u, 2360897627u, {air_to_air_target, 0}, 1017460945, 1507251347, 1447020403, 8698, -21170, 1254546682, 100, 0, 1479924055u, {-1, 0}, 24u, 687477303, 31474027, 833153529, 16779409u, 111u, 16808236u, 32767, 18581, 443425182, 32767, 4294967040u, 0, false, 0, 681, 4, 635, 2},
    {"recorded 1025", {air_to_air_unit, 0}, {air_to_air_order, 0}, 465305876u, 529196265u, {air_to_air_motion, 0}, 951125020, 270423215, -783703862, 1, 46921u, 0, 255u, 151650304u, 65535u, 32767, 0u, 32767, 156u, 1, 2u, 1261991209u, {air_to_air_target, 0}, 951121324, 722234621, 671646992, -10279, 30194, 2147483647, 0, 0, 1188064238u, {-1, 0}, 96u, 380830113, 1075485029, 993033844, 16778595u, 177u, 67119579u, 256, 256, 196608, 0, 1670791140u, 7, false, 0, 685, 13, 637, 8},
    {"recorded 1026", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3304259712u, 2050838071u, {air_to_air_motion, 0}, -1295346365, 2028202403, 29508868, -1, 17904u, 32767, 6u, 150994944u, 359u, 24054, 2048u, -766420546, 211u, -30, 6u, 1883953228u, {air_to_air_target, 0}, -1308579563, 187178297, 29509581, 8543, 30193, 2130041572, 100, 0, 4276351124u, {air_to_air_linked, 0}, 176u, 32308005, 38886139, 58355643, 16780546u, 41u, 23242u, 0, 32767, 1028470197, 32767, 123456u, 7, true, 1322924947u, 698, 12, 645, 8},
    {"recorded 1190", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3177316421u, 1267599563u, {air_to_air_motion, 0}, 983608083, 1622355658, 220509666, 2, 9224u, 1990819388, 0u, 151650304u, 32768u, 1, 67584u, 1, 0u, -30, 8u, 1190137331u, {air_to_air_target, 0}, 1017115884, -176218241, 220511676, -6191, 7725, 1, -1, -1, 122424473u, {air_to_air_linked, 0}, 136u, 314255502, 840336595, -784575571, 16779411u, 68u, 16834809u, 0, 4096, 455, 522168987, 4294967040u, 0, false, 0, 710, 4, 653, 2},
    {"recorded 1304", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3800301713u, 970363509u, {air_to_air_motion, 0}, 37625545, 272403431, 46130711, 0, 14631u, 32767, 1u, 151257088u, 2u, 50, 2048u, 722864734, 1u, -1, 8u, 1340444710u, {air_to_air_target, 0}, 34012899, 1012608504, 200378376, 16148, 22403, 2147483647, -1, 0, 1437948028u, {air_to_air_linked, 0}, 176u, 810473381, 45533680, 16498039, 16777459u, 95u, 23588u, 4096, 256, 863747, 32767, 0u, 0, false, 0, 714, 13, 655, 7},
    {"recorded 1550", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3929210881u, 2003321995u, {air_to_air_motion, 0}, 32691047, 34534253, 1784444566, (-32767 - 1), 9691u, 0, 6u, 150994944u, 0u, 1, 2048u, 2, 196u, -30, 5u, 2715742209u, {-1, 0}, 32691100, 43405599, 1791703101, 23599, 743, 3, 2120254563, 70000, 2643036582u, {-1, 0}, 235u, 22868180, 993731210, 428505525, 16781283u, 88u, 19537u, 18743, 15376, 1179648, 0, 280115311u, 0, true, 1584152299u, 727, 0, 662, 7},
    {"recorded 1736", {air_to_air_unit, 0}, {air_to_air_order, 0}, 251789316u, 475522545u, {air_to_air_motion, 0}, 919449866, 703299141, 1981229544, 5, 14746u, 497286735, 200u, 151912448u, 2u, 100, 2048u, 1, 221u, 0, 0u, 707980398u, {air_to_air_target, 0}, 111902063, 23349380, 587992964, 9906, -21879, 1, 0, 0, 3952773126u, {-1, 0}, 106u, 985746435, 936205961, 433567598, 16780897u, 194u, 16838612u, 32767, 0, 455, 444067458, 4294967040u, 8, true, 1320763328u, 727, 12, 669, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AirToAirChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AirToAirChange air_to_air_changes[] = {
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 7, 0x17},
    {air_to_air_order, 78, 0x03},
    {air_to_air_order, 7, 0x17},
    {air_to_air_order, 78, 0x03},
    {air_to_air_order, 5, 0x01},
    {air_to_air_order, 6, 0x01},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 37, 0x05},
    {air_to_air_order, 45, 0x06},
    {air_to_air_order, 5, 0x01},
    {air_to_air_order, 6, 0x01},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 5, 0x01},
    {air_to_air_order, 6, 0x01},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 37, 0x05},
    {air_to_air_order, 45, 0x06},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 10, 0xf7},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 10, 0xf7},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 78, 0x01},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 10, 0xf7},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 34, 0xe1},
    {air_to_air_order, 35, 0x34},
    {air_to_air_order, 36, 0x23},
    {air_to_air_order, 37, 0x33},
    {air_to_air_order, 38, 0x16},
    {air_to_air_order, 39, 0xca},
    {air_to_air_order, 40, 0x96},
    {air_to_air_order, 41, 0x1e},
    {air_to_air_order, 42, 0x67},
    {air_to_air_order, 43, 0xf8},
    {air_to_air_order, 44, 0x59},
    {air_to_air_order, 45, 0x2d},
    {air_to_air_order, 34, 0xd3},
    {air_to_air_order, 35, 0x91},
    {air_to_air_order, 36, 0x39},
    {air_to_air_order, 37, 0xaf},
    {air_to_air_order, 38, 0x93},
    {air_to_air_order, 39, 0x15},
    {air_to_air_order, 40, 0x5a},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x34},
    {air_to_air_order, 43, 0xfd},
    {air_to_air_order, 44, 0x6e},
    {air_to_air_order, 45, 0x39},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 34, 0x00},
    {air_to_air_order, 35, 0x57},
    {air_to_air_order, 36, 0x39},
    {air_to_air_order, 37, 0x11},
    {air_to_air_order, 38, 0x0a},
    {air_to_air_order, 39, 0x1f},
    {air_to_air_order, 40, 0x75},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x97},
    {air_to_air_order, 43, 0xec},
    {air_to_air_order, 44, 0xa7},
    {air_to_air_order, 45, 0x81},
    {air_to_air_order, 34, 0xc5},
    {air_to_air_order, 35, 0x13},
    {air_to_air_order, 36, 0xb6},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0x1c},
    {air_to_air_order, 39, 0xb5},
    {air_to_air_order, 40, 0xab},
    {air_to_air_order, 41, 0xbc},
    {air_to_air_order, 42, 0x11},
    {air_to_air_order, 43, 0x28},
    {air_to_air_order, 44, 0x7f},
    {air_to_air_order, 93, 0x69},
    {air_to_air_order, 34, 0x76},
    {air_to_air_order, 35, 0x1f},
    {air_to_air_order, 36, 0x85},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0x25},
    {air_to_air_order, 39, 0x69},
    {air_to_air_order, 40, 0xfb},
    {air_to_air_order, 41, 0x22},
    {air_to_air_order, 42, 0x36},
    {air_to_air_order, 43, 0x8b},
    {air_to_air_order, 44, 0xdb},
    {air_to_air_order, 45, 0xfb},
    {air_to_air_order, 34, 0x5e},
    {air_to_air_order, 35, 0x54},
    {air_to_air_order, 36, 0x39},
    {air_to_air_order, 37, 0x1b},
    {air_to_air_order, 38, 0xfc},
    {air_to_air_order, 39, 0x0f},
    {air_to_air_order, 40, 0x6c},
    {air_to_air_order, 41, 0x11},
    {air_to_air_order, 42, 0xf8},
    {air_to_air_order, 43, 0xd2},
    {air_to_air_order, 44, 0xef},
    {air_to_air_order, 45, 0x36},
    {air_to_air_order, 34, 0x47},
    {air_to_air_order, 35, 0xb1},
    {air_to_air_order, 36, 0xea},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0xc8},
    {air_to_air_order, 39, 0x0e},
    {air_to_air_order, 40, 0xcd},
    {air_to_air_order, 41, 0x27},
    {air_to_air_order, 42, 0xe5},
    {air_to_air_order, 43, 0xcc},
    {air_to_air_order, 44, 0x7d},
    {air_to_air_order, 45, 0x37},
    {air_to_air_order, 34, 0xa0},
    {air_to_air_order, 35, 0x6b},
    {air_to_air_order, 36, 0x27},
    {air_to_air_order, 37, 0x20},
    {air_to_air_order, 38, 0x0c},
    {air_to_air_order, 39, 0xfe},
    {air_to_air_order, 40, 0xcc},
    {air_to_air_order, 41, 0x6b},
    {air_to_air_order, 42, 0xbc},
    {air_to_air_order, 43, 0x8b},
    {air_to_air_order, 44, 0xf0},
    {air_to_air_order, 45, 0x00},
    {air_to_air_order, 6, 0x93},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 10, 0x4f},
    {air_to_air_order, 11, 0xe2},
    {air_to_air_order, 12, 0x01},
    {air_to_air_order, 34, 0x50},
    {air_to_air_order, 35, 0xb5},
    {air_to_air_order, 36, 0x79},
    {air_to_air_order, 37, 0x03},
    {air_to_air_order, 38, 0x48},
    {air_to_air_order, 39, 0x7d},
    {air_to_air_order, 40, 0x03},
    {air_to_air_order, 41, 0x01},
    {air_to_air_order, 42, 0x5d},
    {air_to_air_order, 43, 0x5b},
    {air_to_air_order, 44, 0x61},
    {air_to_air_order, 45, 0x17},
    {air_to_air_order, 34, 0x79},
    {air_to_air_order, 35, 0x29},
    {air_to_air_order, 36, 0xbd},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0xb8},
    {air_to_air_order, 39, 0xdf},
    {air_to_air_order, 40, 0xf3},
    {air_to_air_order, 41, 0x7e},
    {air_to_air_order, 42, 0x9c},
    {air_to_air_order, 43, 0x18},
    {air_to_air_order, 44, 0x4d},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 5, 0x02},
    {air_to_air_order, 34, 0x32},
    {air_to_air_order, 35, 0xd0},
    {air_to_air_order, 36, 0xbb},
    {air_to_air_order, 37, 0x40},
    {air_to_air_order, 38, 0x6b},
    {air_to_air_order, 39, 0x9a},
    {air_to_air_order, 40, 0xc6},
    {air_to_air_order, 41, 0x0f},
    {air_to_air_order, 42, 0xbb},
    {air_to_air_order, 43, 0x00},
    {air_to_air_order, 44, 0x63},
    {air_to_air_order, 45, 0x37},
    {air_to_air_order, 78, 0x01},
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 6, 0x1d},
    {air_to_air_order, 10, 0x41},
    {air_to_air_order, 11, 0xe2},
    {air_to_air_order, 12, 0x01},
    {air_to_air_order, 10, 0x01},
    {air_to_air_order, 11, 0xff},
    {air_to_air_order, 12, 0xff},
    {air_to_air_order, 13, 0xff},
    {air_to_air_order, 34, 0x33},
    {air_to_air_order, 35, 0x25},
    {air_to_air_order, 36, 0xb0},
    {air_to_air_order, 37, 0x29},
    {air_to_air_order, 38, 0xdd},
    {air_to_air_order, 39, 0x2f},
    {air_to_air_order, 40, 0x63},
    {air_to_air_order, 41, 0x49},
    {air_to_air_order, 42, 0xfa},
    {air_to_air_order, 43, 0x84},
    {air_to_air_order, 44, 0xfb},
    {air_to_air_order, 45, 0x45},
    {air_to_air_order, 5, 0x02},
    {air_to_air_order, 34, 0xda},
    {air_to_air_order, 35, 0x11},
    {air_to_air_order, 36, 0x36},
    {air_to_air_order, 37, 0x37},
    {air_to_air_order, 38, 0x14},
    {air_to_air_order, 39, 0x65},
    {air_to_air_order, 40, 0x00},
    {air_to_air_order, 41, 0x17},
    {air_to_air_order, 42, 0x8e},
    {air_to_air_order, 43, 0x47},
    {air_to_air_order, 44, 0xc8},
    {air_to_air_order, 45, 0x00},
    {air_to_air_order, 78, 0x01},
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 34, 0x90},
    {air_to_air_order, 35, 0x85},
    {air_to_air_order, 36, 0x25},
    {air_to_air_order, 37, 0x30},
    {air_to_air_order, 38, 0xc5},
    {air_to_air_order, 39, 0xf4},
    {air_to_air_order, 40, 0x16},
    {air_to_air_order, 41, 0x67},
    {air_to_air_order, 42, 0xba},
    {air_to_air_order, 43, 0x36},
    {air_to_air_order, 44, 0x60},
    {air_to_air_order, 45, 0x01},
    {air_to_air_order, 93, 0x7d},
    {air_to_air_order, 5, 0x03},
    {air_to_air_order, 10, 0x01},
    {air_to_air_order, 34, 0xfd},
    {air_to_air_order, 35, 0xc5},
    {air_to_air_order, 36, 0xce},
    {air_to_air_order, 37, 0x16},
    {air_to_air_order, 38, 0x95},
    {air_to_air_order, 39, 0x9f},
    {air_to_air_order, 40, 0xd7},
    {air_to_air_order, 41, 0x00},
    {air_to_air_order, 42, 0xfe},
    {air_to_air_order, 43, 0x4d},
    {air_to_air_order, 44, 0x8a},
    {air_to_air_order, 45, 0x30},
    {air_to_air_order, 34, 0x79},
    {air_to_air_order, 35, 0xd1},
    {air_to_air_order, 36, 0x7a},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0x6c},
    {air_to_air_order, 39, 0xc0},
    {air_to_air_order, 40, 0x2f},
    {air_to_air_order, 41, 0x2c},
    {air_to_air_order, 42, 0x4a},
    {air_to_air_order, 43, 0x14},
    {air_to_air_order, 44, 0x92},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 93, 0x58},
    {air_to_air_order, 7, 0x8f},
    {air_to_air_order, 78, 0x03},
    {air_to_air_order, 34, 0xad},
    {air_to_air_order, 35, 0x84},
    {air_to_air_order, 36, 0x94},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0x8a},
    {air_to_air_order, 39, 0xf9},
    {air_to_air_order, 40, 0x90},
    {air_to_air_order, 41, 0x15},
    {air_to_air_order, 42, 0x43},
    {air_to_air_order, 43, 0xbd},
    {air_to_air_order, 44, 0xa8},
    {air_to_air_order, 45, 0x27},
    {air_to_air_order, 7, 0xa7},
    {air_to_air_order, 34, 0x1c},
    {air_to_air_order, 35, 0xdc},
    {air_to_air_order, 36, 0x29},
    {air_to_air_order, 37, 0x66},
    {air_to_air_order, 38, 0x54},
    {air_to_air_order, 39, 0x4f},
    {air_to_air_order, 40, 0xe1},
    {air_to_air_order, 41, 0x01},
    {air_to_air_order, 42, 0x31},
    {air_to_air_order, 43, 0x90},
    {air_to_air_order, 44, 0x63},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 78, 0x04},
    {air_to_air_order, 34, 0xd9},
    {air_to_air_order, 35, 0x62},
    {air_to_air_order, 36, 0x14},
    {air_to_air_order, 37, 0x03},
    {air_to_air_order, 38, 0x5e},
    {air_to_air_order, 39, 0x9b},
    {air_to_air_order, 40, 0xa3},
    {air_to_air_order, 41, 0x03},
    {air_to_air_order, 42, 0x6d},
    {air_to_air_order, 43, 0xba},
    {air_to_air_order, 44, 0x9f},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 10, 0x4f},
    {air_to_air_order, 11, 0xe2},
    {air_to_air_order, 12, 0x01},
    {air_to_air_order, 34, 0x3d},
    {air_to_air_order, 35, 0x69},
    {air_to_air_order, 36, 0xfd},
    {air_to_air_order, 37, 0x09},
    {air_to_air_order, 38, 0x1c},
    {air_to_air_order, 39, 0xdb},
    {air_to_air_order, 40, 0xfc},
    {air_to_air_order, 41, 0x20},
    {air_to_air_order, 42, 0xb3},
    {air_to_air_order, 43, 0x24},
    {air_to_air_order, 44, 0x69},
    {air_to_air_order, 45, 0x26},
    {air_to_air_order, 34, 0xbf},
    {air_to_air_order, 35, 0x2b},
    {air_to_air_order, 36, 0xc9},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0x61},
    {air_to_air_order, 39, 0xcc},
    {air_to_air_order, 40, 0xcf},
    {air_to_air_order, 41, 0x03},
    {air_to_air_order, 42, 0xe2},
    {air_to_air_order, 43, 0x4c},
    {air_to_air_order, 44, 0xc3},
    {air_to_air_order, 45, 0x2e},
    {air_to_air_order, 34, 0x29},
    {air_to_air_order, 35, 0xc3},
    {air_to_air_order, 36, 0xad},
    {air_to_air_order, 37, 0x28},
    {air_to_air_order, 38, 0x7f},
    {air_to_air_order, 39, 0xc7},
    {air_to_air_order, 40, 0xc9},
    {air_to_air_order, 41, 0xc0},
    {air_to_air_order, 42, 0x29},
    {air_to_air_order, 43, 0x6b},
    {air_to_air_order, 44, 0x95},
    {air_to_air_order, 45, 0x35},
    {air_to_air_order, 93, 0xcf},
    {air_to_air_order, 34, 0x7d},
    {air_to_air_order, 35, 0xe8},
    {air_to_air_order, 36, 0x96},
    {air_to_air_order, 37, 0x57},
    {air_to_air_order, 38, 0x93},
    {air_to_air_order, 39, 0x04},
    {air_to_air_order, 40, 0x4b},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x10},
    {air_to_air_order, 43, 0xd6},
    {air_to_air_order, 44, 0xeb},
    {air_to_air_order, 45, 0x2f},
    {air_to_air_order, 93, 0x0d},
    {air_to_air_order, 34, 0xfe},
    {air_to_air_order, 35, 0x4a},
    {air_to_air_order, 36, 0xce},
    {air_to_air_order, 37, 0x03},
    {air_to_air_order, 38, 0xa3},
    {air_to_air_order, 39, 0x58},
    {air_to_air_order, 40, 0xde},
    {air_to_air_order, 41, 0x1b},
    {air_to_air_order, 42, 0x71},
    {air_to_air_order, 43, 0x6d},
    {air_to_air_order, 44, 0x4f},
    {air_to_air_order, 45, 0x66},
    {air_to_air_order, 34, 0x97},
    {air_to_air_order, 35, 0x7b},
    {air_to_air_order, 36, 0xa5},
    {air_to_air_order, 37, 0x16},
    {air_to_air_order, 38, 0xe0},
    {air_to_air_order, 39, 0xc1},
    {air_to_air_order, 40, 0xf4},
    {air_to_air_order, 41, 0x34},
    {air_to_air_order, 42, 0x69},
    {air_to_air_order, 43, 0x76},
    {air_to_air_order, 44, 0x46},
    {air_to_air_order, 45, 0x01},
    {air_to_air_order, 93, 0x19},
    {air_to_air_order, 5, 0x01},
    {air_to_air_order, 6, 0x01},
    {air_to_air_order, 7, 0x00},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 10, 0x0f},
    {air_to_air_order, 11, 0xa0},
    {air_to_air_order, 12, 0xca},
    {air_to_air_order, 13, 0x29},
    {air_to_air_order, 34, 0x03},
    {air_to_air_order, 35, 0x47},
    {air_to_air_order, 36, 0xce},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0x9c},
    {air_to_air_order, 39, 0x83},
    {air_to_air_order, 40, 0x03},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x94},
    {air_to_air_order, 43, 0xbb},
    {air_to_air_order, 44, 0x6f},
    {air_to_air_order, 45, 0xfb},
    {air_to_air_order, 34, 0x4b},
    {air_to_air_order, 35, 0xf9},
    {air_to_air_order, 36, 0x45},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0xb0},
    {air_to_air_order, 39, 0x97},
    {air_to_air_order, 40, 0x92},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x28},
    {air_to_air_order, 43, 0xdc},
    {air_to_air_order, 44, 0x0c},
    {air_to_air_order, 45, 0x2a},
    {air_to_air_order, 10, 0x2a},
    {air_to_air_order, 11, 0x5e},
    {air_to_air_order, 12, 0xbd},
    {air_to_air_order, 13, 0xf9},
    {air_to_air_order, 6, 0xf1},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 34, 0x5c},
    {air_to_air_order, 35, 0xfc},
    {air_to_air_order, 36, 0x8b},
    {air_to_air_order, 37, 0x0d},
    {air_to_air_order, 38, 0x16},
    {air_to_air_order, 39, 0x44},
    {air_to_air_order, 40, 0x63},
    {air_to_air_order, 41, 0x78},
    {air_to_air_order, 42, 0x29},
    {air_to_air_order, 43, 0x38},
    {air_to_air_order, 44, 0x43},
    {air_to_air_order, 45, 0xaa},
    {air_to_air_order, 93, 0x6b},
    {air_to_air_order, 34, 0x7e},
    {air_to_air_order, 35, 0xc4},
    {air_to_air_order, 36, 0xb9},
    {air_to_air_order, 37, 0x2d},
    {air_to_air_order, 38, 0x26},
    {air_to_air_order, 39, 0x69},
    {air_to_air_order, 40, 0xb3},
    {air_to_air_order, 41, 0x5f},
    {air_to_air_order, 42, 0x48},
    {air_to_air_order, 43, 0x95},
    {air_to_air_order, 44, 0x79},
    {air_to_air_order, 45, 0x2f},
    {air_to_air_order, 34, 0xd3},
    {air_to_air_order, 35, 0x2d},
    {air_to_air_order, 36, 0xbf},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0x1f},
    {air_to_air_order, 39, 0xb9},
    {air_to_air_order, 40, 0xdc},
    {air_to_air_order, 41, 0x13},
    {air_to_air_order, 42, 0x2c},
    {air_to_air_order, 43, 0x92},
    {air_to_air_order, 44, 0x3b},
    {air_to_air_order, 45, 0x0b},
    {air_to_air_order, 34, 0x1a},
    {air_to_air_order, 35, 0x07},
    {air_to_air_order, 36, 0x99},
    {air_to_air_order, 37, 0x9f},
    {air_to_air_order, 38, 0x97},
    {air_to_air_order, 39, 0x06},
    {air_to_air_order, 40, 0x76},
    {air_to_air_order, 41, 0x0d},
    {air_to_air_order, 42, 0x0b},
    {air_to_air_order, 43, 0x9e},
    {air_to_air_order, 44, 0x09},
    {air_to_air_order, 93, 0xca},
    {air_to_air_order, 34, 0x7b},
    {air_to_air_order, 35, 0x05},
    {air_to_air_order, 36, 0x45},
    {air_to_air_order, 37, 0x19},
    {air_to_air_order, 38, 0x52},
    {air_to_air_order, 39, 0x5e},
    {air_to_air_order, 40, 0x62},
    {air_to_air_order, 41, 0x94},
    {air_to_air_order, 42, 0x55},
    {air_to_air_order, 43, 0xbb},
    {air_to_air_order, 44, 0xdb},
    {air_to_air_order, 45, 0x21},
    {air_to_air_order, 93, 0x19},
    {air_to_air_order, 10, 0x41},
    {air_to_air_order, 11, 0xe2},
    {air_to_air_order, 12, 0x01},
    {air_to_air_order, 6, 0x6b},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 8, 0x00},
    {air_to_air_order, 9, 0x00},
    {air_to_air_order, 10, 0x0f},
    {air_to_air_order, 34, 0xe9},
    {air_to_air_order, 35, 0x96},
    {air_to_air_order, 36, 0xb4},
    {air_to_air_order, 37, 0x20},
    {air_to_air_order, 38, 0x7b},
    {air_to_air_order, 39, 0x68},
    {air_to_air_order, 40, 0xea},
    {air_to_air_order, 41, 0x04},
    {air_to_air_order, 42, 0x43},
    {air_to_air_order, 43, 0x91},
    {air_to_air_order, 44, 0x37},
    {air_to_air_order, 45, 0x05},
    {air_to_air_order, 34, 0xa0},
    {air_to_air_order, 35, 0x9a},
    {air_to_air_order, 36, 0x97},
    {air_to_air_order, 37, 0x0a},
    {air_to_air_order, 38, 0xce},
    {air_to_air_order, 39, 0xf4},
    {air_to_air_order, 40, 0x36},
    {air_to_air_order, 41, 0x03},
    {air_to_air_order, 42, 0x19},
    {air_to_air_order, 43, 0xd9},
    {air_to_air_order, 44, 0xf4},
    {air_to_air_order, 45, 0x00},
    {air_to_air_order, 34, 0x46},
    {air_to_air_order, 35, 0x07},
    {air_to_air_order, 36, 0x8b},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0x14},
    {air_to_air_order, 39, 0x29},
    {air_to_air_order, 40, 0x60},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0xdc},
    {air_to_air_order, 43, 0x8d},
    {air_to_air_order, 44, 0x27},
    {air_to_air_order, 45, 0x74},
    {air_to_air_order, 93, 0x2c},
    {air_to_air_order, 34, 0x06},
    {air_to_air_order, 35, 0x95},
    {air_to_air_order, 36, 0x22},
    {air_to_air_order, 37, 0x03},
    {air_to_air_order, 38, 0x03},
    {air_to_air_order, 39, 0xc4},
    {air_to_air_order, 40, 0xa7},
    {air_to_air_order, 41, 0x96},
    {air_to_air_order, 42, 0x69},
    {air_to_air_order, 43, 0xe1},
    {air_to_air_order, 44, 0xaa},
    {air_to_air_order, 45, 0x02},
    {air_to_air_order, 93, 0x2a},
    {air_to_air_order, 34, 0xb2},
    {air_to_air_order, 35, 0xa0},
    {air_to_air_order, 36, 0x92},
    {air_to_air_order, 37, 0x2a},
    {air_to_air_order, 38, 0x45},
    {air_to_air_order, 39, 0x0e},
    {air_to_air_order, 40, 0xb7},
    {air_to_air_order, 41, 0x0d},
    {air_to_air_order, 42, 0x7c},
    {air_to_air_order, 44, 0xd2},
    {air_to_air_order, 93, 0xbb},
    {air_to_air_order, 34, 0x22},
    {air_to_air_order, 35, 0xe0},
    {air_to_air_order, 36, 0x98},
    {air_to_air_order, 37, 0x28},
    {air_to_air_order, 38, 0xc9},
    {air_to_air_order, 39, 0x9a},
    {air_to_air_order, 40, 0x40},
    {air_to_air_order, 41, 0xa4},
    {air_to_air_order, 42, 0x3e},
    {air_to_air_order, 43, 0xe7},
    {air_to_air_order, 44, 0x16},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 5, 0x03},
    {air_to_air_order, 6, 0xe3},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
    {air_to_air_order, 93, 0xd9},
    {air_to_air_order, 34, 0xdc},
    {air_to_air_order, 35, 0xf8},
    {air_to_air_order, 36, 0xda},
    {air_to_air_order, 37, 0x04},
    {air_to_air_order, 38, 0xeb},
    {air_to_air_order, 39, 0x78},
    {air_to_air_order, 40, 0x56},
    {air_to_air_order, 41, 0x0c},
    {air_to_air_order, 42, 0x64},
    {air_to_air_order, 43, 0x9a},
    {air_to_air_order, 44, 0x29},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 34, 0x2f},
    {air_to_air_order, 35, 0x9f},
    {air_to_air_order, 36, 0x4d},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0xb1},
    {air_to_air_order, 39, 0x11},
    {air_to_air_order, 40, 0x25},
    {air_to_air_order, 41, 0x01},
    {air_to_air_order, 42, 0x77},
    {air_to_air_order, 43, 0xd3},
    {air_to_air_order, 44, 0x25},
    {air_to_air_order, 45, 0x1f},
    {air_to_air_order, 34, 0x2f},
    {air_to_air_order, 35, 0x97},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0xfe},
    {air_to_air_order, 39, 0xd4},
    {air_to_air_order, 40, 0x0e},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x96},
    {air_to_air_order, 43, 0xfc},
    {air_to_air_order, 44, 0x73},
    {air_to_air_order, 45, 0x0a},
    {air_to_air_order, 6, 0x9d},
    {air_to_air_order, 10, 0xe4},
    {air_to_air_order, 11, 0xd6},
    {air_to_air_order, 12, 0x8b},
    {air_to_air_order, 13, 0xa2},
    {air_to_air_order, 34, 0x91},
    {air_to_air_order, 35, 0xe4},
    {air_to_air_order, 36, 0x89},
    {air_to_air_order, 37, 0x02},
    {air_to_air_order, 38, 0x3e},
    {air_to_air_order, 39, 0xc0},
    {air_to_air_order, 40, 0x82},
    {air_to_air_order, 41, 0x69},
    {air_to_air_order, 42, 0x78},
    {air_to_air_order, 43, 0xb5},
    {air_to_air_order, 44, 0x20},
    {air_to_air_order, 45, 0x01},
    {air_to_air_order, 93, 0xfe},
    {air_to_air_order, 34, 0x4c},
    {air_to_air_order, 35, 0x1f},
    {air_to_air_order, 36, 0x17},
    {air_to_air_order, 37, 0x03},
    {air_to_air_order, 38, 0x3f},
    {air_to_air_order, 39, 0xa1},
    {air_to_air_order, 40, 0xa5},
    {air_to_air_order, 41, 0x01},
    {air_to_air_order, 42, 0x2a},
    {air_to_air_order, 43, 0x19},
    {air_to_air_order, 44, 0xad},
    {air_to_air_order, 45, 0x01},
    {air_to_air_order, 93, 0x3e},
    {air_to_air_order, 93, 0x2e},
    {air_to_air_order, 34, 0xf5},
    {air_to_air_order, 35, 0xa5},
    {air_to_air_order, 36, 0x71},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0x44},
    {air_to_air_order, 39, 0x54},
    {air_to_air_order, 40, 0x3b},
    {air_to_air_order, 41, 0x28},
    {air_to_air_order, 42, 0xcc},
    {air_to_air_order, 43, 0x6c},
    {air_to_air_order, 44, 0xa4},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 93, 0xc8},
    {air_to_air_order, 34, 0x3b},
    {air_to_air_order, 35, 0xc2},
    {air_to_air_order, 36, 0x87},
    {air_to_air_order, 37, 0x11},
    {air_to_air_order, 38, 0xb5},
    {air_to_air_order, 39, 0xd5},
    {air_to_air_order, 40, 0x0c},
    {air_to_air_order, 41, 0x14},
    {air_to_air_order, 42, 0xaa},
    {air_to_air_order, 43, 0x0a},
    {air_to_air_order, 44, 0x8d},
    {air_to_air_order, 45, 0x0f},
    {air_to_air_order, 34, 0x45},
    {air_to_air_order, 35, 0x97},
    {air_to_air_order, 36, 0xb1},
    {air_to_air_order, 37, 0x22},
    {air_to_air_order, 38, 0xfa},
    {air_to_air_order, 39, 0xc2},
    {air_to_air_order, 40, 0x44},
    {air_to_air_order, 41, 0x01},
    {air_to_air_order, 42, 0xe5},
    {air_to_air_order, 43, 0x98},
    {air_to_air_order, 44, 0x31},
    {air_to_air_order, 45, 0x01},
    {air_to_air_order, 10, 0x01},
    {air_to_air_order, 11, 0xff},
    {air_to_air_order, 12, 0xff},
    {air_to_air_order, 13, 0xff},
    {air_to_air_order, 34, 0xa1},
    {air_to_air_order, 35, 0x01},
    {air_to_air_order, 36, 0xb3},
    {air_to_air_order, 37, 0x16},
    {air_to_air_order, 38, 0x65},
    {air_to_air_order, 39, 0x99},
    {air_to_air_order, 40, 0x1a},
    {air_to_air_order, 41, 0x40},
    {air_to_air_order, 42, 0x74},
    {air_to_air_order, 43, 0x7e},
    {air_to_air_order, 44, 0x30},
    {air_to_air_order, 45, 0x3b},
    {air_to_air_order, 93, 0x4e},
    {air_to_air_order, 34, 0x25},
    {air_to_air_order, 35, 0xfb},
    {air_to_air_order, 36, 0xec},
    {air_to_air_order, 37, 0x01},
    {air_to_air_order, 38, 0xfb},
    {air_to_air_order, 39, 0x5a},
    {air_to_air_order, 40, 0x51},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0xbb},
    {air_to_air_order, 43, 0x6f},
    {air_to_air_order, 44, 0x7a},
    {air_to_air_order, 45, 0x03},
    {air_to_air_order, 10, 0x01},
    {air_to_air_order, 11, 0xff},
    {air_to_air_order, 12, 0xff},
    {air_to_air_order, 13, 0xff},
    {air_to_air_order, 34, 0xa5},
    {air_to_air_order, 35, 0xd7},
    {air_to_air_order, 36, 0x4e},
    {air_to_air_order, 37, 0x30},
    {air_to_air_order, 38, 0xf0},
    {air_to_air_order, 39, 0xc9},
    {air_to_air_order, 40, 0xb6},
    {air_to_air_order, 41, 0x02},
    {air_to_air_order, 42, 0x77},
    {air_to_air_order, 43, 0xbd},
    {air_to_air_order, 44, 0xfb},
    {air_to_air_order, 45, 0x00},
    {air_to_air_order, 93, 0x5d},
    {air_to_air_order, 34, 0x03},
    {air_to_air_order, 35, 0x4c},
    {air_to_air_order, 36, 0xc1},
    {air_to_air_order, 37, 0x3a},
    {air_to_air_order, 38, 0x89},
    {air_to_air_order, 39, 0x5e},
    {air_to_air_order, 40, 0xcd},
    {air_to_air_order, 41, 0x37},
    {air_to_air_order, 42, 0x6e},
    {air_to_air_order, 43, 0xb7},
    {air_to_air_order, 44, 0xd7},
    {air_to_air_order, 45, 0x19},
};
enum AirToAirCalled : uint8_t { air_to_air_calls_selected, air_to_air_calls_busy, air_to_air_calls_clear_busy, air_to_air_calls_aim_unit, air_to_air_calls_aim_point, air_to_air_calls_clear_target, air_to_air_calls_heading, air_to_air_calls_alloc, air_to_air_calls_free, air_to_air_calls_name, air_to_air_calls_construct, air_to_air_calls_destroy, air_to_air_calls_queue_head, air_to_air_calls_queue_front, air_to_air_calls_span, air_to_air_calls_rewrite, air_to_air_calls_begin_flight, air_to_air_calls_goal_point, air_to_air_calls_goal_target, air_to_air_calls_hold, air_to_air_calls_replace, air_to_air_calls_pick, air_to_air_calls_chosen };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AirToAirCall {
    AirToAirCalled called{};
    uint8_t argument_count{};
    AirToAirRef arguments[13]{};
    AirToAirRef result{};
};
inline constexpr AirToAirCall air_to_air_calls[] = {
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 150}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 147}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_heading, 2, {{air_to_air_unit, 104}, {-2, 0}}, {-1, 16384}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 128}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_heading, 2, {{air_to_air_unit, 104}, {-2, 0}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 128}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_pick, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 240}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {air_to_air_order, 34}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 500}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {air_to_air_order, 34}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 3}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 243}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 74496}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 243}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2550629378}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2550629378}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 182499842}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 182499842}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 178809345}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 178809345}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 888989184}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 888989184}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2041782530}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3981315842}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3981315842}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 553717506}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 553717506}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_begin_flight, 4, {{air_to_air_unit, 0}, {air_to_air_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1806710017}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1806710017}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3069320194}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3069320194}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1015877121}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1015877121}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 398342400}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 398342400}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2258838274}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2258838274}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 921983744}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 921983744}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4242213889}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4242213889}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 176}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2371506945}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2371506945}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {air_to_air_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1797010688}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1797010688}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2286558209}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2286558209}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 175534849}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 175534849}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2384279040}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2384279040}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 106}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2732183296}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2732183296}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3478553857}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3478553857}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2869182210}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2037617665}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2037617665}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 24347649}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 24347649}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 968741121}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 968741121}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 180}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1761671937}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1761671937}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3212537857}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 782921730}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 782921730}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1834930688}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1834930688}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 389479682}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 389479682}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2624974337}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2624974337}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_heading, 2, {{air_to_air_unit, 104}, {-2, 0}}, {-1, 3747958448}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 128}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1031276546}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2784818689}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2956471296}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2956471296}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3234577154}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3234577154}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_heading, 2, {{air_to_air_unit, 104}, {-2, 0}}, {-1, 3422591315}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 128}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1205285121}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1205285121}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2943581441}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2943581441}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_busy, 2, {{air_to_air_unit, 0}, {-1, 3}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2387620098}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2387620098}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {air_to_air_order, 34}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 1}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2571422721}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2571422721}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 882219264}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 882219264}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_begin_flight, 4, {{air_to_air_unit, 0}, {air_to_air_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1945369089}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1945369089}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3895830273}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3895830273}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3828992514}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3828992514}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2078984193}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_clear_busy, 2, {{air_to_air_unit, 0}, {-1, 2283613698}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_aim_unit, 3, {{air_to_air_unit, 0}, {air_to_air_target, 0}, {-1, 2}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1965706753}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1380279041}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 87974912}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 87974912}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3807597569}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3807597569}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3885713664}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3885713664}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3512194049}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3512194049}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 918967040}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2934327552}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2934327552}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 224}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1019789312}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1019789312}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1019789312}},
    {air_to_air_calls_clear_busy, 2, {{air_to_air_unit, 0}, {-1, 1019789312}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1019789312}},
    {air_to_air_calls_aim_unit, 3, {{air_to_air_unit, 0}, {air_to_air_target, 0}, {-1, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 164346114}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 164346114}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3273013761}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 904771585}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4251035905}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 517148674}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 186234626}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3625673218}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2939318274}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2939318274}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 384}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3957245697}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3957245697}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3233422593}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3233422593}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2970550017}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2970550017}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 54105601}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 54105601}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3386319872}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3386319872}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3450493697}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3450493697}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3721433088}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3721433088}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3750012418}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3750012418}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 498618880}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 498618880}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2214414336}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2214414336}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3280893952}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3280893952}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {air_to_air_order, 34}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 0}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 282959104}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 282959104}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2207939586}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2207939586}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2824350977}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2824350977}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 304092928}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 304092928}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_busy, 2, {{air_to_air_unit, 0}, {-1, 3}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1147859458}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1147859458}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2365715713}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2365715713}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2337239296}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2337239296}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2039831808}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3754228736}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3754228736}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 779853313}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 779853313}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 779853313}},
    {air_to_air_calls_clear_busy, 2, {{air_to_air_unit, 0}, {-1, 779853313}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 779853313}},
    {air_to_air_calls_aim_point, 3, {{air_to_air_unit, 0}, {air_to_air_order, 34}, {-1, 1}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4019431425}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4019431425}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1244974592}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1244974592}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3715224578}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3715224578}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2715298816}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2715298816}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 899070976}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 899070976}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2223586818}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2223586818}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1319740930}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2349182466}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2254978306}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2254978306}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1519605504}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1519605504}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1610374401}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1610374401}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1638964992}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1638964992}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3009377793}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3009377793}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2527073792}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2527073792}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2140710912}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2140710912}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2140710912}},
    {air_to_air_calls_clear_busy, 2, {{air_to_air_unit, 0}, {-1, 2140710912}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2140710912}},
    {air_to_air_calls_aim_point, 3, {{air_to_air_unit, 0}, {air_to_air_order, 34}, {-1, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 16626946}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 16626946}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 332111874}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1407126528}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1407126528}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 528383233}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 528383233}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4196502016}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4196502016}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3914063361}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4164004608}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4164004608}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 939921152}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 939921152}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3846917378}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3846917378}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4148146945}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4148146945}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1211365378}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1211365378}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3265777664}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3265777664}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3002391809}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3002391809}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 135842304}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 135842304}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1807257602}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1807257602}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {air_to_air_calls_rewrite, 1, {{air_to_air_unit, 0}}, {-1, 0}},
};
// End of reference cases xjstggvvkm.
// clang-format on

// clang-format off
/// Every position the recorded calls of vtol patrol were given, by call row and argument.
inline constexpr PointRow vtol_patrol_points[] = {
    {2u, 0, 16777216, 0, 33554432},
    {2u, 1, 285224837, 0, 33577603},
    {4u, 2, 11829024, 0, -100571071},
    {10u, 2, 50331648, 0, 67108864},
    {16u, 2, 50331648, 0, 67108864},
    {22u, 2, 50331648, 0, 67108864},
    {28u, 2, 50331648, 0, 67108864},
    {34u, 2, 50331648, 0, 67108864},
    {40u, 2, 50331648, 0, 67108864},
    {46u, 2, 50331648, 0, 67108864},
    {52u, 2, 50331648, 0, 67108864},
    {65u, 0, 16777216, 0, 33554432},
    {65u, 1, 48234495, 0, 33554432},
    {67u, 2, -130023424, 0, 33554432},
    {75u, 0, 16777216, 0, 33554432},
    {75u, 1, 48234495, 0, 33554432},
    {77u, 2, 16777216, 0, -113246208},
    {82u, 0, 16777216, 0, 33554432},
    {82u, 1, 285224837, 0, 33577603},
    {84u, 2, 13483883, 0, -100636610},
    {92u, 1, 50331648, 0, 67108864},
    {93u, 0, 16777216, 0, 33554432},
    {93u, 1, 50331648, 0, 67108864},
    {95u, 2, -46333952, 0, 33554432},
    {103u, 2, -77594624, 0, 33554432},
    {114u, 3, 50331648, 0, 67108864},
    {119u, 3, 50331648, 0, 67108864},
    {172u, 0, 16777216, 0, 33554432},
    {172u, 1, 1593469343, 0, 33610587},
    {174u, 2, -771568847, 0, 33554432},
    {179u, 0, 16777216, 0, 33554432},
    {179u, 1, 16833371, 0, 1610246559},
    {181u, 2, -771568847, 0, 33554432},
    {186u, 0, 16777216, 0, 33554432},
    {186u, 1, 1819538427, 0, 33614478},
    {188u, 2, -884603389, 0, 33554432},
    {193u, 0, 16777216, 0, 33554432},
    {193u, 1, 1782264463, 0, 33613854},
    {195u, 2, -865966408, 0, 33554432},
    {201u, 2, 50331648, 0, 67108864},
    {207u, 2, 50331648, 0, 67108864},
    {213u, 2, 50331648, 0, 67108864},
    {219u, 2, 50331648, 0, 67108864},
    {227u, 1, 829064611, 57193150, -1717364250},
    {228u, 0, 614260965, 121823439, 44121881},
    {228u, 1, 829064611, 57193150, -1717364250},
    {230u, 2, -1247652123, 121823439, -893069031},
    {240u, 3, 461491493, 122941731, 497988498},
    {245u, 3, 802935844, 1681140026, 20971256},
    {255u, 0, 42309417, 27882253, -889499541},
    {255u, 1, 42557757, 76151609, 204474259},
    {257u, 2, -353842116, 27882253, -1266688149},
    {283u, 3, 89928073, 1776907699, 40192116},
    {309u, 3, 53287259, 15097013, 62951294},
    {317u, 2, 16830877, 64444540, 522370605},
    {328u, 1, 148840799, 48152878, -1720115655},
    {329u, 0, 1272897176, 954440241, 648820017},
    {329u, 1, 148840799, 48152878, -1720115655},
    {331u, 2, 1292728760, 954440241, 586223073},
    {351u, 3, 337797625, 64226297, 35758064},
    {364u, 2, 492640235, 47970449, -53238801},
    {390u, 3, -516436511, 557548299, -160187718},
    {397u, 3, 48952408, 40690027, 1381009899},
    {408u, 3, 467118032, 88200831, 1915305664},
    {414u, 3, 22924438, 23639850, 14479528},
    {422u, 3, 1740505022, 1965164876, -42426217},
    {443u, 3, 588071273, 1934494130, 58640687},
    {451u, 3, 333715872, 310881435, 79730205},
    {465u, 0, 63980890, -439139018, -388923033},
    {465u, 1, 94499921, 881806033, -388925383},
    {467u, 2, -6803110, -439139018, -260311193},
    {518u, 3, 66380386, 1729056800, 1501614030},
    {523u, 2, 26781594, 53543460, 34830396},
    {546u, 3, 1616934575, 724188808, 30031931},
    {592u, 3, 302707120, 1936744791, 669681052},
    {600u, 3, 563051921, 42730786, 1003728718},
    {606u, 3, -1088765938, 540748688, 32793218},
    {651u, 3, 21026289, 30121894, 43057424},
    {666u, 0, 2122262166, 244465034, 25106593},
    {666u, 1, 844169178, 19594438, 2126710282},
    {668u, 2, -2040007530, 244465034, 87880353},
    {687u, 2, -508342269, -1742245599, -821881773},
    {699u, 3, 33747737, 55510828, 747260357},
    {727u, 3, 36273858, 131049607, 857424029},
};
// clang-format on

// clang-format off
/// Every position the recorded calls of air to air were given, by call row and argument.
inline constexpr PointRow air_to_air_points[] = {
    {4u, 2, 15969216, 0, -31973568},
    {11u, 2, 16777216, 0, -31981568},
    {17u, 0, 1048576, 0, 536870912},
    {17u, 1, 12582912, 0, 20971520},
    {19u, 2, -51380224, 0, 536870912},
    {25u, 0, 536870912, 0, 1048576},
    {25u, 1, 4194304, 0, 12582912},
    {27u, 2, 536870912, 0, -51380224},
    {60u, 2, 50331648, 0, 67108864},
    {67u, 2, 50331648, 0, 67108864},
    {74u, 2, -179830784, 0, 33554432},
    {81u, 2, -179830784, 0, 33554432},
    {96u, 3, 40152427, 390389146, 283455460},
    {132u, 2, -147820184, 17005896, 529987813},
    {139u, 3, -2059613214, 738200518, 25369297},
    {153u, 2, -1193696557, 66193148, 11713396},
    {172u, 2, 804991264, 1729557701, 9133922},
    {182u, 3, 592149987, 43207209, 17963938},
    {206u, 0, 333930240, 436371312, 979190805},
    {206u, 1, -12582912, 436371312, -12582912},
    {208u, 2, 284784640, 436371312, 997456405},
    {214u, 3, -479332297, 243221296, 902493034},
    {220u, 3, 202908775, 781976996, 50802544},
    {230u, 0, 2062231884, 1848061006, 1839448042},
    {230u, 1, 2062231884, 1848061006, -12582912},
    {232u, 2, 2092420684, 1848061006, 1882315242},
    {245u, 2, 42886051, 897267069, 481345273},
    {275u, 3, 561565986, 2044203188, 20543412},
    {287u, 3, 837599931, 15809721, 2022356075},
    {292u, 3, 1048529040, 407152162, -2110859796},
    {320u, 3, 654294378, 913452671, 1860966536},
    {342u, 3, 15627683, 13312189, -1864155947},
    {347u, 3, 29076569, 791918926, 802738524},
    {353u, 3, 22678592, 43898949, 18242314},
    {359u, 3, 504143736, 46124251, -786351276},
    {364u, 3, -758208435, 32112465, 1585354973},
    {369u, 3, 918803825, 864690248, 87850596},
    {435u, 2, 60493323, 378060919, 651763848},
    {483u, 3, 468794272, 452081679, 339093944},
    {498u, 1, 21281676, 40188552, 568529953},
    {534u, 3, -1322448098, 1284782435, 763123377},
    {540u, 3, 552944180, 37575165, 140635194},
    {585u, 1, -2114974331, 40111237, -57757704},
    {592u, 3, 51965639, 40852014, 480629980},
    {621u, 3, 1000032972, 39676530, 263486549},
};
// clang-format on

// ---- the two blocks agree on their buffers and their calls --------------------------------

template <typename Enumeration>
constexpr int id(Enumeration value) {
    return static_cast<int>(value);
}

enum Buffer : int {
    b_unit,
    b_definition,
    b_weapon,
    b_motion,
    b_order,
    b_target,
    b_target_definition,
    b_linked,
    b_other,
    b_first_block,
    b_second_block,
    b_goal,
    b_game,
};

enum Called : int {
    c_selected,
    c_busy,
    c_clear_busy,
    c_aim_unit,
    c_aim_point,
    c_clear_target,
    c_heading,
    c_alloc,
    c_free,
    c_name,
    c_construct,
    c_destroy,
    c_queue_head,
    c_queue_front,
    c_span,
    c_rewrite,
    c_begin_flight,
    c_goal_point,
    c_goal_target,
    c_hold,
    c_replace,
    c_pick,
    c_chosen,
};

static_assert(id(vtol_patrol_unit) == id(b_unit) && id(vtol_patrol_order) == id(b_order));
static_assert(id(vtol_patrol_target) == id(b_target) && id(vtol_patrol_linked) == id(b_linked));
static_assert(
    id(vtol_patrol_other) == id(b_other) && id(vtol_patrol_first_block) == id(b_first_block)
);
static_assert(
    id(vtol_patrol_second_block) == id(b_second_block) && id(vtol_patrol_goal) == id(b_goal)
);
static_assert(id(vtol_patrol_motion) == id(b_motion) && id(vtol_patrol_game) == id(b_game));
static_assert(id(air_to_air_unit) == id(b_unit) && id(air_to_air_order) == id(b_order));
static_assert(id(air_to_air_target) == id(b_target) && id(air_to_air_linked) == id(b_linked));
static_assert(
    id(air_to_air_other) == id(b_other) && id(air_to_air_first_block) == id(b_first_block)
);
static_assert(
    id(air_to_air_second_block) == id(b_second_block) && id(air_to_air_goal) == id(b_goal)
);
static_assert(id(air_to_air_motion) == id(b_motion) && id(air_to_air_game) == id(b_game));
static_assert(
    id(vtol_patrol_calls_selected) == id(c_selected) && id(vtol_patrol_calls_chosen) == id(c_chosen)
);
static_assert(
    id(vtol_patrol_calls_construct) == id(c_construct) && id(vtol_patrol_calls_alloc) == id(c_alloc)
);
static_assert(
    id(vtol_patrol_calls_goal_point) == id(c_goal_point) && id(vtol_patrol_calls_pick) == id(c_pick)
);
static_assert(
    id(air_to_air_calls_selected) == id(c_selected) && id(air_to_air_calls_chosen) == id(c_chosen)
);
static_assert(
    id(air_to_air_calls_construct) == id(c_construct) && id(air_to_air_calls_alloc) == id(c_alloc)
);
static_assert(
    id(air_to_air_calls_goal_point) == id(c_goal_point) && id(air_to_air_calls_pick) == id(c_pick)
);

// The offsets the cases name are the fields of the records the routines read.
static_assert(offsetof(KingdomsUnit, motion) == 0x08 && offsetof(KingdomsUnit, pos_x) == 0x68);
static_assert(offsetof(KingdomsUnit, pos_y) == 0x6c && offsetof(KingdomsUnit, pos_z) == 0x70);
static_assert(
    offsetof(KingdomsUnit, footprint_x) == 0x78 && offsetof(KingdomsUnit, heading) == 0x7e
);
static_assert(offsetof(KingdomsUnit, stage) == 0x12a && offsetof(KingdomsUnit, flags) == 0x130);
static_assert(offsetof(KingdomsUnit, activity) == 0x114 && offsetof(KingdomsUnit, def) == 0xb4);
static_assert(offsetof(KingdomsUnitDef, attack_run_length) == 0x234);
static_assert(offsetof(KingdomsUnitDef, cruise_alt) == 0x23a);
static_assert(offsetof(KingdomsUnitDef, trait_flags) == 0x260);
static_assert(offsetof(KingdomsWeapon, range) == 0x90 && offsetof(KingdomsWeapon, flags) == 0xc8);
static_assert(offsetof(KingdomsGame, screen_div_x) == 0x19e90);
static_assert(offsetof(KingdomsGame, screen_div_y) == 0x19e94);
static_assert(offsetof(KingdomsGame, gravity) == 0x19ecc);
static_assert(offsetof(KingdomsGame, altitude_limit) == 0x19f30);
static_assert(offsetof(KingdomsGame, sim_tick) == 0x19f44);

// ---- the world one case runs in --------------------------------------------------------------

constexpr uint32_t first_unit_token = 0x1000;
constexpr uint32_t unit_stride = 0x138;
constexpr uint32_t slot_order = 1;
constexpr uint32_t slot_linked = 2;
constexpr uint32_t slot_queued = 3;
constexpr uint32_t first_free_slot = 4;
constexpr uint32_t order_capacity = 8;
constexpr uint32_t goal_slots = 4;
constexpr int max_rows = 64;

uint32_t token_of(int index) {
    return first_unit_token + static_cast<uint32_t>(index) * unit_stride;
}

/// One reference of a recorded case, as the case states it: a buffer of the case and an offset
/// into it. Buffer -1 is a plain number, -2 the caller's stack, -3 the game's own data.
struct Val {
    int buffer{};
    int64_t offset{};
};

/// One call of a case to a routine outside the two.
struct Row {
    int routine{};
    int argument_count{};
    Val argument[13]{};
    Val result{};
    uint32_t index{};
};

struct World {
    KingdomsGame game{};
    KingdomsUnit units[3]{};
    KingdomsUnitDef defs[2]{};
    KingdomsWeapon weapon{};
    KingdomsOrder orders[order_capacity]{};
    orders::OrderStore store{};
    uint8_t order_in_use[order_capacity + 1]{};
    uint8_t goal_bytes[goal_slots * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[goal_slots]{};
    orders::GoalStore goals{};
    orders::ScriptKind script{};
    KingdomsPlayer player{};
    OrderQueueEnv env{};
    orders::AirPatrolGoal dummy_goal{};
    orders::AirPatrolHooks hooks{};
    uint32_t random_state = 1;
    int16_t pace = 0;
    int32_t held = 0;
    Row rows[max_rows]{};
    int row_count = 0;
    int cursor = 0;
    bool bad = false;
    const char* name = "";
    int deferred[max_rows]{};
    int deferred_count = 0;
};

World* g = nullptr;
const PointRow* g_points = nullptr;
std::size_t g_point_count = 0;

bool is_deferred(int routine) {
    return routine == c_alloc || routine == c_free || routine == c_construct ||
           routine == c_destroy || routine == c_queue_head || routine == c_queue_front ||
           routine == c_pick;
}

void fail(const char* what) {
    if (!g->bad)
        std::fprintf(stderr, "case \"%s\": %s\n", g->name, what);
    g->bad = true;
    OA_CHECK(false && "a case disagrees with the recorded calls");
}

void drain_deferred() {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
}

const Row* take(int routine) {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
    if (g->cursor >= g->row_count || g->rows[g->cursor].routine != routine) {
        fail("a call the program did not make, or made out of order");
        return nullptr;
    }
    return &g->rows[g->cursor++];
}

/// Where a goal slot of the store sits among the program's allocations: first or second.
Val val_of_goal_slot(const void* pointer) {
    const auto* at = static_cast<const uint8_t*>(pointer);
    const std::ptrdiff_t offset = at - g->goal_bytes;
    const int goal_index = static_cast<int>(offset / orders::goal_slot_bytes);
    const int order_count = static_cast<int>(g->store.cursor - slot_queued);
    // The orders and the goals of one call are taken in the order the call needs them. Each order the
    // call made before this goal counts, and so does each goal before it.
    const int ordinal = goal_index + (order_count > 0 ? order_count : 0);
    return {ordinal == 0 ? b_first_block : b_second_block, 0};
}

Val val_of(const void* pointer) {
    if (pointer == nullptr)
        return {-1, 0};
    if (pointer == &g->units[0])
        return {b_unit, 0};
    if (pointer == &g->units[1])
        return {b_target, 0};
    if (pointer == &g->units[2])
        return {b_other, 0};
    if (pointer == &g->orders[slot_order])
        return {b_order, 0};
    if (pointer == &g->dummy_goal)
        return {b_goal, 0};
    if (pointer >= g->goal_bytes && pointer < g->goal_bytes + sizeof g->goal_bytes)
        return val_of_goal_slot(pointer);
    return {-9, 0};
}

/// A plain number as the cases state it: the 32-bit word the program passed.
Val number(int32_t value) {
    return {-1, static_cast<int64_t>(static_cast<uint32_t>(value))};
}

Val number(uint32_t value) {
    return {-1, static_cast<int64_t>(value)};
}

bool same(const Val& expected, const Val& actual) {
    if (expected.buffer == -2 || expected.buffer == -3)
        return true;
    return expected.buffer == actual.buffer && expected.offset == actual.offset;
}

void check_argument(const Row& row, int index, const Val& actual) {
    if (index >= row.argument_count || !same(row.argument[index], actual))
        fail("an argument differs from the recorded call");
}

void check_point(const Row& row, int index, const CellPoint& point) {
    for (std::size_t at = 0; at < g_point_count; ++at) {
        if (g_points[at].call == row.index && g_points[at].argument == index) {
            if (g_points[at].x != point.x || g_points[at].y != point.y || g_points[at].z != point.z)
                fail("a position differs from the recorded call");
            return;
        }
    }
    fail("a recorded call has no position to compare with");
}

// ---- the calls the routines make to units not declared yet ------------------------------------

uint32_t selected_weapon(KingdomsUnit& unit) {
    const Row* row = take(c_selected);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    return static_cast<uint32_t>(row->result.offset);
}

const KingdomsWeapon* definition_weapon(const KingdomsUnitDef&, uint8_t) {
    return &g->weapon;
}

const KingdomsWeapon* carried_weapon(const KingdomsUnit&, uint8_t) {
    return &g->weapon;
}

/// What the order piece's sleep does to an order: sets bit 0 of the pieces word and stores the tick
/// plus the delay as the wake tick.
void sleep_order(KingdomsOrder& order, int32_t delay) {
    order.pieces |= 1u;
    order.wake_tick = g->game.sim_tick + static_cast<uint32_t>(delay);
}

int32_t within_span(KingdomsUnit& unit, int32_t mode, int32_t span) {
    const Row* row = take(c_span);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(mode));
    check_argument(*row, 2, number(span));
    return static_cast<int32_t>(row->result.offset);
}

void rewrite_squad(KingdomsUnit& unit) {
    const Row* row = take(c_rewrite);
    if (row != nullptr)
        check_argument(*row, 0, val_of(&unit));
}

void begin_flight(KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth) {
    const Row* row = take(c_begin_flight);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, number(third));
    check_argument(*row, 3, number(fourth));
}

void set_weapon_busy(KingdomsUnit& unit, int32_t which) {
    const Row* row = take(c_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_busy(KingdomsUnit& unit, uint32_t which) {
    const Row* row = take(c_clear_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_target(KingdomsUnit& unit, uint8_t slot) {
    const Row* row = take(c_clear_target);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(slot));
}

void aim_unit(KingdomsUnit& unit, KingdomsUnit& target, uint8_t slot) {
    const Row* row = take(c_aim_unit);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&target));
    check_argument(*row, 2, number(slot));
}

void aim_point(KingdomsUnit& unit, const CellPoint& point, uint8_t slot) {
    const Row* row = take(c_aim_point);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_point(*row, 1, point);
    check_argument(*row, 2, number(slot));
}

uint32_t heading_between(const CellPoint& from, const CellPoint& to) {
    const Row* row = take(c_heading);
    if (row == nullptr)
        return 0;
    check_point(*row, 0, from);
    check_point(*row, 1, to);
    return static_cast<uint32_t>(row->result.offset);
}

orders::AirPatrolGoal*
goal_at_point(orders::AirPatrolGoal& slot, KingdomsOrder& order, const CellPoint& point) {
    const Row* row = take(c_goal_point);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_point(*row, 2, point);
    return &g->dummy_goal;
}

orders::AirPatrolGoal*
goal_at_target(orders::AirPatrolGoal& slot, KingdomsOrder& order, KingdomsUnit& target) {
    const Row* row = take(c_goal_target);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, val_of(&target));
    return &g->dummy_goal;
}

void hold_goal(orders::AirPatrolGoal& goal, int32_t hold) {
    const Row* row = take(c_hold);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&goal));
    check_argument(*row, 1, number(hold));
}

void replace_bound(KingdomsOrder& order, orders::AirPatrolGoal& goal) {
    const Row* row = take(c_replace);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&order));
    check_argument(*row, 1, val_of(&goal));
}

int16_t motion_pace(const KingdomsUnit&) {
    return g->pace;
}

int32_t held_altitude(const KingdomsUnit&) {
    return g->held;
}

// ---- the calls the order queue makes ------------------------------------------------------------

KingdomsPlayer* on_player(void*, oa::kingdoms::oa_ref32) {
    return &g->player;
}

const orders::ScriptKind* on_script(void*, uint8_t) {
    return &g->script;
}

const KingdomsUnitDef* on_definition(void*, oa::kingdoms::oa_ref32 ref) {
    return ref < 2 ? &g->defs[ref] : nullptr;
}

/// The name asked for, as the program asked for it: the script of a seek, of the formation move, or of
/// the step-out, told apart by the order built straight after.
const char* name_for(const Row& construct) {
    const bool positioned = construct.argument[3].buffer != -1 || construct.argument[3].offset != 0;
    if (positioned)
        return "VTOL_SEEKATTACK";
    if (static_cast<uint32_t>(construct.argument[6].offset) == 0xfffffffcu)
        return "VTOL_Move_Formation";
    return "VTOL_StepOut";
}

uint8_t on_kind_name(void*, const char* name) {
    const Row* row = take(c_name);
    if (row == nullptr)
        return 0;
    for (int at = g->cursor; at < g->row_count; ++at) {
        if (g->rows[at].routine == c_construct) {
            if (std::strcmp(name, name_for(g->rows[at])) != 0)
                fail("a script was asked for by another name");
            return static_cast<uint8_t>(g->rows[at].argument[1].offset);
        }
    }
    fail("a script name was asked for and no order was built");
    return 0;
}

uint32_t on_weapon(void*, KingdomsUnit&) {
    return 0;
}

void install(World& world) {
    world.hooks.selected_weapon = selected_weapon;
    world.hooks.definition_weapon = definition_weapon;
    world.hooks.carried_weapon = carried_weapon;
    world.hooks.sleep_order = sleep_order;
    world.hooks.within_span = within_span;
    world.hooks.rewrite_squad = rewrite_squad;
    world.hooks.begin_flight = begin_flight;
    world.hooks.set_weapon_busy = set_weapon_busy;
    world.hooks.clear_weapon_busy = clear_weapon_busy;
    world.hooks.clear_weapon_target = clear_weapon_target;
    world.hooks.aim_unit = aim_unit;
    world.hooks.aim_point = aim_point;
    world.hooks.heading_between = heading_between;
    world.hooks.goal_at_point = goal_at_point;
    world.hooks.goal_at_target = goal_at_target;
    world.hooks.hold_goal = hold_goal;
    world.hooks.replace_bound = replace_bound;
    world.hooks.motion_pace = motion_pace;
    world.hooks.held_altitude = held_altitude;
}

/// A world with nothing from any case in it: three units, two definitions, a queue holding one order.
void reset(World& world) {
    world.game = KingdomsGame{};
    world.game.unit_array_begin = first_unit_token;
    world.game.unit_array_end = token_of(3);
    for (KingdomsUnit& unit : world.units)
        unit = KingdomsUnit{};
    for (KingdomsUnitDef& def : world.defs)
        def = KingdomsUnitDef{};
    world.weapon = KingdomsWeapon{};
    for (KingdomsOrder& order : world.orders)
        order = KingdomsOrder{};
    std::memset(world.goal_bytes, 0, sizeof world.goal_bytes);
    std::memset(world.order_in_use, 0, sizeof world.order_in_use);
    std::memset(world.goal_in_use, 0, sizeof world.goal_in_use);
    for (uint32_t slot = slot_order; slot < first_free_slot; ++slot)
        world.order_in_use[slot] = 1;
    world.store.orders = world.orders;
    world.store.in_use = world.order_in_use;
    world.store.capacity = order_capacity;
    world.store.cursor = slot_queued;
    world.goals.bytes = world.goal_bytes;
    world.goals.in_use = world.goal_in_use;
    world.goals.slot_count = goal_slots;
    world.goals.cursor = goal_slots - 1;
    world.script = orders::ScriptKind{};
    world.script.marks = 0x600;
    world.player = KingdomsPlayer{};
    world.player.occupied = 1;
    world.player.status = 1;
    world.dummy_goal = orders::AirPatrolGoal{};
    for (int index = 0; index < 3; ++index) {
        world.units[index].slot_index = static_cast<uint16_t>(index);
        world.units[index].seat = 1;
    }
    world.units[2].flags = OA_KINGDOMS_UNIT_ALIVE | 3u;
    world.units[1].def = 1;
    world.orders[slot_queued].kind = 1;
    world.units[0].node_list = slot_queued;
    world.env = OrderQueueEnv{};
    world.env.game = &world.game;
    world.env.units = world.units;
    world.env.unit_count = 3;
    world.env.unit_defs = world.defs;
    world.env.orders = &world.store;
    world.env.goals = &world.goals;
    world.env.hooks.context = &world;
    world.env.hooks.player_from_ref = on_player;
    world.env.hooks.script_at = on_script;
    world.env.hooks.unit_definition = on_definition;
    world.env.hooks.kind_for_name = on_kind_name;
    world.env.hooks.weapon_slot = on_weapon;
    world.random_state = 1;
    world.pace = 0;
    world.held = 0;
    world.row_count = 0;
    world.cursor = 0;
    world.deferred_count = 0;
    world.bad = false;
}

template <typename Ref>
Val val_from(const Ref& ref) {
    return {ref.buffer, ref.offset};
}

template <typename Call>
void load_rows(const Call* calls, uint32_t first, uint32_t count) {
    g->row_count = static_cast<int>(count);
    for (uint32_t at = 0; at < count; ++at) {
        const Call& call = calls[first + at];
        Row& row = g->rows[at];
        row.routine = static_cast<int>(call.called);
        row.argument_count = call.argument_count;
        for (int index = 0; index < call.argument_count; ++index)
            row.argument[index] = val_from(call.arguments[index]);
        row.result = val_from(call.result);
        row.index = first + at;
    }
}

template <typename Case>
void place_inputs(const Case& c) {
    World& w = *g;
    KingdomsUnit& unit = w.units[0];
    unit.motion = c.unit_motion.buffer == b_motion ? 0x77u : 0u;
    unit.pos_x = c.unit_x;
    unit.pos_y = c.unit_y;
    unit.pos_z = c.unit_z;
    unit.footprint_x = c.unit_foot;
    unit.heading = c.unit_heading;
    unit.stage = static_cast<int8_t>(c.unit_stage);
    unit.flags = c.unit_flags;
    unit.def = 0;
    w.held = c.unit_alt;
    w.defs[0].attack_run_length = c.definition_run;
    w.defs[0].cruise_alt = c.definition_cruise;
    w.defs[0].trait_flags = c.definition_traits;
    w.weapon.range = c.weapon_range;
    w.weapon.flags = c.weapon_flags;
    w.pace = c.motion_pace;
    KingdomsOrder& order = w.orders[slot_order];
    order.state = c.order_state;
    order.pieces = c.order_pieces;
    order.target = c.order_target.buffer == b_target ? token_of(1) : 0u;
    order.pos_x = c.order_x;
    order.pos_y = c.order_y;
    order.pos_z = c.order_z;
    order.mark_x = c.order_mark_x;
    order.mark_z = c.order_mark_z;
    order.count = c.order_count;
    order.extra = c.order_extra;
    order.limit = c.order_limit;
    order.marks = c.order_marks;
    order.next = c.order_next.buffer == b_linked ? slot_linked : 0u;
    KingdomsUnit& target = w.units[1];
    target.flags = c.target_flags;
    target.activity = c.target_activity;
    target.pos_x = c.target_x;
    target.pos_y = c.target_y;
    target.pos_z = c.target_z;
    w.defs[1].trait_flags = c.target_definition_traits;
    w.orders[slot_linked].marks = c.linked_marks;
    w.game.screen_div_x = c.game_screen_div_x;
    w.game.screen_div_y = c.game_screen_div_y;
    w.game.gravity = c.game_gravity;
    w.game.altitude_limit = c.game_altitude_limit;
    w.game.sim_tick = c.game_sim_tick;
    w.random_state = c.esi;
}

/// The orders a case's allocations, constructions and queueings left in the store and the unit's
/// queue, checked against the recorded calls that made them.
void check_made_orders() {
    World& w = *g;
    uint32_t made = 0;
    uint32_t goals = 0;
    uint32_t slot = first_free_slot;
    uint32_t constructed = 0;
    for (int at = 0; at < w.deferred_count; ++at) {
        const Row& row = w.rows[w.deferred[at]];
        if (row.routine == c_alloc) {
            if (row.argument[0].offset == 0x72) {
                ++made;
            } else if (row.argument[0].offset == 0x36) {
                ++goals;
            } else {
                fail("an allocation of another size");
            }
        } else if (row.routine == c_construct) {
            slot = first_free_slot + constructed++;
            if (slot > w.store.cursor) {
                fail("an order was built that the store does not hold");
                continue;
            }
            const KingdomsOrder& order = w.orders[slot];
            if (order.kind != static_cast<uint8_t>(row.argument[1].offset))
                fail("an order was built of another kind");
            // An order of no kind is released straight after, which unlinks it from the unit it was
            // built for.
            const bool released =
                at + 1 < w.deferred_count && w.rows[w.deferred[at + 1]].routine == c_destroy;
            const uint32_t subject =
                row.argument[2].buffer == b_target && !released ? token_of(1) : 0u;
            if (order.target != subject)
                fail("an order was built for another unit");
            if (released && w.units[1].callback_list != 0)
                fail("an order of no kind was left linked to its unit");
            if (order.count != static_cast<int32_t>(row.argument[4].offset) ||
                order.extra != static_cast<int32_t>(row.argument[5].offset) ||
                order.limit != static_cast<int32_t>(row.argument[6].offset))
                fail("an order was built with other numbers");
            if (row.argument[3].buffer != -1 || row.argument[3].offset != 0) {
                bool found = false;
                for (std::size_t point = 0; point < g_point_count; ++point) {
                    if (g_points[point].call == row.index && g_points[point].argument == 3) {
                        found = true;
                        if (order.pos_x != g_points[point].x || order.pos_y != g_points[point].y ||
                            order.pos_z != g_points[point].z)
                            fail("an order was built at another position");
                    }
                }
                if (!found)
                    fail("an order was built at a position the case does not state");
            } else if (order.pos_x != 0 || order.pos_y != 0 || order.pos_z != 0) {
                fail("an order was built at a position the case does not state");
            }
            if (order.span_a != 0 || order.span_b != 0 || order.span_c != 0 || order.span_d != 0 ||
                order.span_e != 0 || order.span_f != 0)
                fail("an order was built with spans");
        } else if (row.routine == c_pick) {
            if (row.result.buffer != -1 || row.result.offset != 0)
                fail("the nearby builder found a unit, which this test does not build");
        } else if (row.routine == c_queue_head) {
            if (w.units[0].node_list != slot || w.orders[slot].next != slot_queued ||
                w.order_in_use[slot] == 0)
                fail("an order was not queued at the head");
        } else if (row.routine == c_queue_front) {
            if (w.units[0].node_list != slot_queued || w.orders[slot_queued].next != slot ||
                w.order_in_use[slot] == 0)
                fail("an order was not queued at the end");
        } else if (row.routine == c_destroy) {
            if (w.orders[slot].kind != 0 || w.units[0].node_list != slot_queued ||
                w.orders[slot_queued].next != 0 || w.order_in_use[slot] != 0)
                fail("an order of no kind was queued or kept");
        }
    }
    const uint32_t expected_cursor = slot_queued + made;
    if (w.store.cursor != expected_cursor)
        fail("the store handed out another number of orders than the program built");
    uint32_t goals_held = 0;
    for (const uint8_t held : w.goal_in_use)
        goals_held += held != 0 ? 1u : 0u;
    if (goals_held != goals)
        fail("the goal store holds another number of goals than the program built");
}

template <typename Case, typename Change, typename Call, typename Entry>
void run_block(
    const Case* cases,
    std::size_t case_count,
    const Change* changes,
    const Call* calls,
    const PointRow* points,
    std::size_t point_count,
    Entry entry
) {
    g_points = points;
    g_point_count = point_count;
    for (std::size_t index = 0; index < case_count; ++index) {
        const Case& c = cases[index];
        World& w = *g;
        reset(w);
        w.name = c.name;
        place_inputs(c);
        load_rows(calls, c.first_call, c.call_count);
        KingdomsOrder& order = w.orders[slot_order];
        uint8_t expected[sizeof(KingdomsOrder)];
        std::memcpy(expected, &order, sizeof expected);
        for (uint32_t at = 0; at < c.change_count; ++at) {
            const Change& change = changes[c.first_change + at];
            if (change.buffer == b_order && change.offset < sizeof expected)
                expected[change.offset] = change.value;
            else
                fail("a change outside the order");
        }
        const int32_t result =
            entry(w.units[0], w.defs[0], order, c.events, w.random_state, w.env, w.hooks);
        drain_deferred();
        if (w.cursor < w.row_count)
            fail("the program made calls this routine did not");
        if (result != c.result)
            fail("the result differs");
        uint8_t actual[sizeof(KingdomsOrder)];
        std::memcpy(actual, &order, sizeof actual);
        if (std::memcmp(actual, expected, sizeof actual) != 0)
            fail("the order differs");
        const uint32_t state_after = c.random_state_written ? c.random_state_after : c.esi;
        if (w.random_state != state_after)
            fail("the generator state differs");
        for (int at = 0; at < w.row_count; ++at) {
            if (w.rows[at].routine == c_chosen)
                fail("the chosen order was asked for, which this test does not build");
        }
        check_made_orders();
    }
}

// ---- what the recorded cases cannot show: the program reads a field twice, and ends -------------------------------------------------

uint32_t quiet_selected(KingdomsUnit&) {
    return 0x105;
}

uint8_t quiet_kind(void*, const char*) {
    return 7;
}

int32_t quiet_outside(KingdomsUnit&, int32_t, int32_t) {
    return 1;
}

void quiet_busy(KingdomsUnit&, int32_t) {
}

void quiet_clear_busy(KingdomsUnit&, uint32_t) {
}

int32_t quiet_span(KingdomsUnit&, int32_t, int32_t) {
    return 0;
}

uint32_t quiet_heading(const CellPoint&, const CellPoint&) {
    return 0;
}

orders::AirPatrolGoal* quiet_goal(orders::AirPatrolGoal& slot, KingdomsOrder&, const CellPoint&) {
    return &slot;
}

/// A world a hand-built patrol runs in, every call answered at once.
void quiet_world() {
    reset(*g);
    g->hooks = orders::AirPatrolHooks{};
    g->hooks.selected_weapon = quiet_selected;
    g->hooks.definition_weapon = definition_weapon;
    g->hooks.set_weapon_busy = quiet_busy;
    g->hooks.clear_weapon_busy = quiet_clear_busy;
    g->hooks.within_span = quiet_span;
    g->hooks.heading_between = quiet_heading;
    g->hooks.goal_at_point = quiet_goal;
    g->env.hooks.kind_for_name = quiet_kind;
    g->hooks.hold_goal = [](orders::AirPatrolGoal&, int32_t) {};
    g->hooks.replace_bound = [](KingdomsOrder&, orders::AirPatrolGoal&) {};
    KingdomsUnit& unit = g->units[0];
    unit.flags = OA_KINGDOMS_UNIT_ARMED | OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER;
    unit.motion = 0x77;
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    g->weapon.flags = OA_KINGDOMS_WEAPON_DROPPED;
    g->orders[slot_order].state = 1;
    g->orders[slot_order].pos_x = 3 << 16;
    g->orders[slot_order].pos_z = 4 << 16;
}

int held_calls = 0;

/// The altitude the unit holds, as the unit answers the first time it is asked and not the second.
int32_t held_altitude_changing(const KingdomsUnit&) {
    return held_calls++ == 0 ? g->game.altitude_limit : g->game.altitude_limit + 1;
}

/// The altitude step reads the held altitude a second time before it turns the unit back. A unit
/// whose second reading differs waits: no goal is built and the order is left as it was.
void check_second_reading() {
    quiet_world();
    held_calls = 0;
    g->hooks.held_altitude = held_altitude_changing;
    g->hooks.carried_weapon = carried_weapon;
    g->weapon.flags = 0;
    g->weapon.range = 4;
    g->game.altitude_limit = 77;
    KingdomsOrder& order = g->orders[slot_order];
    order.state = 7;
    order.count = 2;
    const int32_t result = orders::sim_order_air_to_air(
        g->units[0], g->defs[0], order, 0, g->random_state, g->env, g->hooks
    );
    OA_CHECK(result == 2);
    OA_CHECK(held_calls == 2);
    OA_CHECK(g->goal_in_use[0] == 0 && g->goal_in_use[1] == 0);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(order.count == 3);
}

void run_quiet() {
    (void)orders::sim_order_vtol_patrol(
        g->units[0], g->defs[0], g->orders[slot_order], 0, g->random_state, g->env, g->hooks
    );
}

/// One state of the order store: which slots hold an order, the slot handed out last, and the slot
/// the next order takes.
struct OrderSlotCase {
    uint8_t in_use[order_capacity]{};
    uint32_t cursor{};
    uint32_t expected{};
};

/// The slot taken is the first free one after the one handed out last, wrapping past the end, and
/// never slot 0.
void check_order_slots() {
    static const OrderSlotCase cases[] = {
        {{1, 1, 1, 1, 0, 0, 0, 0}, 3, 4},
        {{1, 1, 1, 1, 0, 0, 0, 0}, 7, 4},
        {{1, 1, 1, 1, 0, 0, 0, 0}, 4, 5},
        {{1, 1, 1, 1, 1, 0, 1, 1}, 5, 5},
        {{1, 1, 1, 1, 1, 1, 1, 0}, 3, 7},
    };
    for (const OrderSlotCase& c : cases) {
        quiet_world();
        g->orders[slot_order].marks = 0;
        g->orders[slot_order].next = 0;
        std::memcpy(g->order_in_use, c.in_use, sizeof c.in_use);
        g->store.cursor = c.cursor;
        const int32_t result = orders::sim_order_vtol_patrol(
            g->units[0], g->defs[0], g->orders[slot_order], 0x2, g->random_state, g->env, g->hooks
        );
        OA_CHECK(result == 5);
        OA_CHECK(g->store.cursor == c.expected);
        OA_CHECK(g->order_in_use[c.expected] == 1);
        OA_CHECK(g->orders[c.expected].kind == 7);
    }
}

/// One state of the goal store.
struct GoalSlotCase {
    uint8_t in_use[goal_slots]{};
    uint32_t cursor{};
    uint32_t expected{};
};

/// The goal slot taken is the first free one after the one handed out last, wrapping past the end,
/// and the goal's bytes are clear.
void check_goal_slots() {
    static const GoalSlotCase cases[] = {
        {{0, 0, 0, 0}, 3, 0},
        {{0, 0, 0, 0}, 0, 1},
        {{1, 1, 0, 1}, 2, 2},
        {{1, 1, 1, 0}, 0, 3},
        {{0, 1, 1, 1}, 1, 0},
    };
    for (const GoalSlotCase& c : cases) {
        quiet_world();
        std::memset(g->goal_bytes, 0xaa, sizeof g->goal_bytes);
        std::memcpy(g->goal_in_use, c.in_use, sizeof c.in_use);
        g->goals.cursor = c.cursor;
        const int32_t result = orders::sim_order_vtol_patrol(
            g->units[0], g->defs[0], g->orders[slot_order], 0, g->random_state, g->env, g->hooks
        );
        OA_CHECK(result == 1);
        OA_CHECK(g->goals.cursor == c.expected);
        OA_CHECK(g->goal_in_use[c.expected] == 1);
        const uint8_t* goal = g->goal_bytes + c.expected * orders::goal_slot_bytes;
        for (std::size_t at = 0; at < sizeof(orders::AirPatrolGoal); ++at)
            OA_CHECK(goal[at] == 0);
        OA_CHECK(goal[sizeof(orders::AirPatrolGoal)] == 0xaa);
    }
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(0);
    }
    close(pipe_fds[1]);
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_full_orders() {
    quiet_world();
    for (uint8_t& held : g->order_in_use)
        held = 1;
    g->orders[slot_order].state = 3;
    g->orders[slot_order].marks = 0x200;
    run_quiet();
}

void call_full_goals() {
    quiet_world();
    g->goals.slot_count = 0;
    run_quiet();
}

void call_unset() {
    quiet_world();
    g->hooks.selected_weapon = nullptr;
    run_quiet();
}

void call_bad_token() {
    quiet_world();
    g->orders[slot_order].target = token_of(1) + 1;
    run_quiet();
}

void call_token_past_units() {
    quiet_world();
    g->orders[slot_order].target = token_of(3);
    run_quiet();
}

void call_token_below_units() {
    quiet_world();
    g->orders[slot_order].target = first_unit_token - 1;
    run_quiet();
}

/// A squad link the span step follows, with the span step's draw going the way that follows it.
void quiet_squad_link(uint32_t slot) {
    quiet_world();
    g->hooks.within_span = quiet_outside;
    g->random_state = 127775;
    g->orders[slot_order].state = 3;
    g->orders[slot_order].marks = 0x08000000;
    g->orders[slot_order].next = slot;
}

void call_link_past_store() {
    quiet_squad_link(order_capacity);
    g->order_in_use[order_capacity] = 1;
    run_quiet();
}

void call_link_free_slot() {
    quiet_squad_link(6);
    run_quiet();
}

void check_ends() {
    expect_program_end("not implemented: unit token\n", call_token_past_units);
    expect_program_end("not implemented: unit token\n", call_token_below_units);
    expect_program_end("not implemented: order link\n", call_link_past_store);
    expect_program_end("not implemented: order link\n", call_link_free_slot);
    expect_program_end("list full: order\n", call_full_orders);
    expect_program_end("list full: goal\n", call_full_goals);
    expect_program_end("not implemented: selected_weapon\n", call_unset);
    expect_program_end("not implemented: unit token\n", call_bad_token);
}
#endif

} // namespace

int main() {
    static World world;
    g = &world;
    install(world);
    run_block(
        vtol_patrol_cases,
        sizeof vtol_patrol_cases / sizeof vtol_patrol_cases[0],
        vtol_patrol_changes,
        vtol_patrol_calls,
        vtol_patrol_points,
        sizeof vtol_patrol_points / sizeof vtol_patrol_points[0],
        orders::sim_order_vtol_patrol
    );
    run_block(
        air_to_air_cases,
        sizeof air_to_air_cases / sizeof air_to_air_cases[0],
        air_to_air_changes,
        air_to_air_calls,
        air_to_air_points,
        sizeof air_to_air_points / sizeof air_to_air_points[0],
        orders::sim_order_air_to_air
    );
    check_second_reading();
    check_order_slots();
    check_goal_slots();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

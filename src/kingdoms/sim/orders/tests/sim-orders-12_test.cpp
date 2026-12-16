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
// Reference cases, generated: set wkxvrxhtjv, 31 cases. Do not edit by hand.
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
    VtolPatrolRef game_pointer{};
    uint32_t random_state{};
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
    {"patrol step 2 length at 53 bits", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 16385u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 285224837, 0, 33577603, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 16385u, 1, true, 275382695u, 0, 2, 0, 7},
    {"patrol step 4 hold gravity 589824 cruise 242 pace 1", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 0u, 242, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 2, false, 0, 2, 4, 7, 6},
    {"patrol step 4 zero gravity", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 4u, 151650304u, 7u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 0, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 2, false, 0, 6, 4, 13, 6},
    {"patrol step 1 at the approach distance", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 1u, 0u, {-1, 0}, 48234496, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 1, false, 0, 10, 0, 19, 5},
    {"patrol step 1 inside, heading zero", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 1u, 0u, {-1, 0}, 48234495, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 1, false, 0, 10, 2, 24, 10},
    {"patrol step 2 draw on a table step", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 130569u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 2u, 0u, {-1, 0}, 285224837, 0, 33577603, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 130569u, 1, true, 46989536u, 12, 2, 34, 7},
    {"patrol step 5 heading a quarter turn", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 3u, 100, 2048u, 1000, 32u, 1, 5u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 1, false, 0, 14, 2, 41, 11},
    {"patrol step 6 heading a quarter turn", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 16384u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 2, false, 0, 16, 3, 52, 8},
    {"patrol leash length equals the limit", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 610839777u, {vtol_patrol_motion, 0}, 1048576, 0, 2097152, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 11, 32, 0, 0, 5, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 5, false, 0, 19, 0, 60, 1},
    {"patrol hold bit cleared by a draw of 25", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 25u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 25u, 1, true, 420175u, 19, 1, 61, 2},
    {"patrol leaves, target withheld", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16781315u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 5, false, 0, 20, 0, 63, 5},
    {"patrol leaves, no standing fire order", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2u, 610839777u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 150994944u, 0u, 100, 2048u, 1000, 32u, 1, 0u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 610839777u, 5, false, 0, 20, 0, 68, 1},
    {"patrol step 4 high stage, no builder found", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 32u, 1, 4u, 0u, {vtol_patrol_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 1, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 127775u, 4, true, 44252162u, 20, 6, 69, 7},
    {"patrol outside the span, linked marks 00000001", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 1u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 127775u, 8, true, 30778u, 26, 0, 76, 3},
    {"patrol outside the span, linked marks 01000001", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 16777217u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 127775u, 8, true, 30778u, 26, 0, 79, 2},
    {"patrol outside the span, linked marks 05000000", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 0u, 127775u, {vtol_patrol_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 32u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 134217728u, {vtol_patrol_linked, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 83886080u, 256, 256, 589824, 32767, 1000u, {vtol_patrol_game, 0}, 127775u, 8, true, 30778u, 26, 0, 81, 3},
    {"recorded 1", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 793641088u, 2001802701u, {vtol_patrol_motion, 0}, -121988679, 120968243, 403075343, 2, 13339u, 1685972409, 255u, 151257088u, 2u, 285, 2049u, 1, 125u, -30, 7u, 527340867u, {vtol_patrol_target, 0}, -902919759, 269700545, 18912830, -11784, -31368, -624550523, 99, 0, 393523336u, {-1, 0}, 210u, 287918507, 17628008, 166207554, 16779809u, 2112u, 67118973u, 0, 256, 618596, 1685972409, 4294967040u, {vtol_patrol_game, 0}, 2001802701u, 7, false, 0, 26, 12, 84, 2},
    {"recorded 2", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1858601089u, 999020793u, {vtol_patrol_motion, 0}, 412396212, 39316567, 161994173, 15, 31780u, 121655812, 127u, 151257088u, 32768u, 0, 0u, 32767, 39u, 30, 7u, 2529522599u, {-1, 0}, 770879503, 146981986, 804737522, -23341, 11933, 2147483647, 100, 0, 2412919039u, {-1, 0}, 3u, 35677731, 1408824905, 237155705, 16780515u, 76u, 83890801u, 28746, 0, 1, 121655812, 4294967040u, {vtol_patrol_game, 0}, 999020793u, 7, true, 1515315705u, 38, 0, 86, 2},
    {"recorded 7", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3175612416u, 387718599u, {vtol_patrol_motion, 0}, 42309417, 27882253, -889499541, 1, 65467u, 463831075, 0u, 151257088u, 1u, 10785, 2049u, 3, 227u, 7, 2u, 1838308349u, {vtol_patrol_target, 0}, 741697025, 46733597, -889502827, 23487, 32425, 169669021, -803680206, 0, 4207963016u, {-1, 0}, 24u, 42557757, 76151609, 204474259, 16778115u, 216u, 16796468u, 0, 4096, 377030534, 0, 123456u, {vtol_patrol_game, 0}, 387718599u, 1, true, 2006667189u, 38, 16, 88, 7},
    {"recorded 12", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3918662656u, 544745855u, {vtol_patrol_motion, 0}, 55135694, 34065206, 474442489, 1, 24176u, 814120498, 1u, 151912448u, 1u, 335, 2048u, 3, 122u, 2, 3u, 4232395356u, {vtol_patrol_target, 0}, 46714024, 29804441, 14666485, -12093, -29125, 2147483647, 0, 50, 3868457427u, {-1, 0}, 249u, 812561569, 262526344, 555250748, 16780611u, 236u, 16792337u, 0, 0, 1, 0, 1574388053u, {vtol_patrol_game, 0}, 544745855u, 5, false, 0, 54, 12, 95, 1},
    {"recorded 53", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3275688064u, 752400243u, {vtol_patrol_motion, 0}, 685447840, 1341055188, 719451708, -1, 5721u, 2051924170, 128u, 151650304u, 65535u, 0, 67584u, 3, 36u, -30, 5u, 1854053586u, {-1, 0}, 39589972, 1965063776, 15663951, -8265, 624, 0, 101, 0, 3985636592u, {-1, 0}, 138u, 1414643925, 19878997, 17116781, 16779443u, 187u, 83895856u, 1773, 256, 7476, 0, 123456u, {vtol_patrol_game, 0}, 752400243u, 0, true, 1207170565u, 66, 0, 96, 6},
    {"recorded 64", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 51838992u, 1681515041u, {vtol_patrol_motion, 0}, 14901802, 1492274927, 192361048, 1, 16877u, 0, 255u, 151523328u, 65535u, 412, 65537u, 32767, 226u, 30, 4u, 336715699u, {vtol_patrol_target, 0}, 755022143, -24136664, 1106790401, -24055, 23346, 1, 101, 1596967244, 3538222313u, {-1, 0}, 163u, 71493953, 27481592, 50739630, 16779747u, 251u, 16786630u, 256, 7294, 7476, 0, 0u, {vtol_patrol_game, 0}, 1681515041u, 2, false, 0, 66, 14, 102, 6},
    {"recorded 96", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2493710596u, 125682941u, {vtol_patrol_motion, 0}, 50868008, 39995941, 31715894, 5, 48196u, 1075997411, 6u, 151261184u, 2u, 100, 2048u, 0, 47u, 0, 6u, 3988379446u, {vtol_patrol_target, 0}, 50869827, 37138317, 31718308, 18995, -13969, 0, 1, 0, 486509657u, {-1, 0}, 16u, 60038119, -1329696524, 762458268, 16777235u, 9u, 83899474u, 19578, 4096, 7476, 1075997411, 4294967040u, {vtol_patrol_game, 0}, 125682941u, 8, true, 1376764386u, 80, 11, 108, 3},
    {"recorded 142", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3167685776u, 822714279u, {vtol_patrol_motion, 0}, 588071273, 1934494130, 58640687, 1, 7470u, 620063717, 5u, 151257088u, 3u, 32496, 2049u, 24252, 245u, 2, 7u, 1740867591u, {-1, 0}, 588072691, 656847088, 1178302678, -31539, 15271, 2, 101, 0, 276334169u, {-1, 0}, 138u, 4970568, 684923511, 928682995, 16782242u, 44u, 31864u, 256, 32767, 65536, 620063717, 368814382u, {vtol_patrol_game, 0}, 822714279u, 5, false, 0, 91, 0, 111, 6},
    {"recorded 181", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 217645077u, 268696773u, {vtol_patrol_motion, 0}, 69044045, -212461918, 437705346, 0, 40677u, 799736004, 127u, 134217728u, 0u, 358, 2048u, 19693, 54u, 30, 5u, 3316852165u, {-1, 0}, 69046270, 1409354725, 413285960, -32138, -10824, 0, 100, 1533405264, 1193952345u, {-1, 0}, 75u, 30926611, 1799452310, 704727529, 16777891u, 108u, 16809290u, 19514, 0, 1179648, 1811025496, 0u, {vtol_patrol_game, 0}, 268696773u, 7, false, 0, 91, 1, 117, 7},
    {"recorded 207", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 146342212u, 1571146509u, {vtol_patrol_motion, 0}, 52741668, 722429806, 20000159, 0, 42560u, 0, 1u, 134217728u, 0u, 32767, 2049u, 1341, 62u, -1, 5u, 3448157677u, {vtol_patrol_target, 0}, 707547149, -1154426868, 19999885, -30823, 9216, 2, 0, -1594854864, 924453356u, {-1, 0}, 154u, 283245230, 55933161, 814312004, 16779682u, 163u, 67122074u, 4096, 16545, 65536, 0, 0u, {vtol_patrol_game, 0}, 1571146509u, 0, false, 0, 92, 1, 124, 1},
    {"recorded 223", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 145096833u, 1089671131u, {vtol_patrol_motion, 0}, 35393211, 5187391, 884615836, 5, 29171u, 1964552288, 255u, 151650304u, 0u, 532, 2048u, -1, 236u, -1, 4u, 2996648118u, {-1, 0}, 26781594, 53543460, 34830396, 16001, -7295, 1, 99, 2022105080, 2289144292u, {-1, 0}, 202u, 2105654154, 1508227668, 67081002, 16779235u, 81u, 83947396u, 0, 256, 682054, 1964552288, 1000u, {vtol_patrol_game, 0}, 1089671131u, 2, true, 362157101u, 93, 4, 125, 6},
    {"recorded 296", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 3111190673u, 615075865u, {vtol_patrol_motion, 0}, 333049153, -1420042765, 670100981, -1, 44766u, 0, 4u, 151257088u, 0u, 32767, 67585u, 2, 99u, -1, 4u, 3949146143u, {vtol_patrol_target, 0}, 302707120, 1936744791, 669681052, 26600, -7196, 0, -1, 0, 739617110u, {-1, 0}, 16u, 940710345, -415254396, 1676580547, 435u, 53u, 16838456u, 0, 256, 65536, 0, 4294967040u, {vtol_patrol_game, 0}, 615075865u, 5, false, 0, 97, 0, 131, 5},
    {"recorded 457", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 1215103360u, 1070903459u, {vtol_patrol_motion, 0}, 167912470, 864744961, 583272003, 45, 41625u, 0, 4u, 151912448u, 0u, 32767, 0u, 1695, 245u, -30, 5u, 2216153470u, {vtol_patrol_target, 0}, 167916531, 1509582330, 615183153, -26136, 32567, -1, 100, 0, 2474499014u, {vtol_patrol_linked, 0}, 99u, 44154058, 13846858, 59131609, 16777331u, 86u, 27810u, 0, 5721, 65536, 0, 0u, {vtol_patrol_game, 0}, 1070903459u, 0, false, 0, 97, 13, 136, 6},
    {"recorded 794", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2984050692u, 1052022475u, {vtol_patrol_motion, 0}, 52652919, 59480410, 918138620, (-32767 - 1), 43868u, 1259896983, 5u, 0u, 65535u, 0, 67585u, 5, 228u, 1, 6u, 809121277u, {vtol_patrol_target, 0}, -518494033, 844055583, 692072201, 684, -1659, 3, 101, 0, 963749919u, {-1, 0}, 161u, 637434550, 1750104331, 1280939912, 16780323u, 2138u, 83896807u, 4096, 256, 7476, 32767, 1000u, {vtol_patrol_game, 0}, 1052022475u, 7, false, 0, 110, 0, 142, 0},
    {"recorded 1029", {vtol_patrol_unit, 0}, {vtol_patrol_order, 0}, 2922775041u, 1910183993u, {vtol_patrol_motion, 0}, 448294753, 11143690, 669333199, 44, 51716u, 0, 5u, 150994944u, 5345u, 50, 67585u, 1759, 173u, 30, 4u, 4242248580u, {vtol_patrol_target, 0}, 1791453914, 101007896, 662511448, 9437, -24940, 1, 1, 0, 2518156476u, {-1, 0}, 99u, 62133871, 1785348152, 931406098, 16781011u, 2274u, 16839950u, 32767, 4096, 1179648, 0, 1000u, {vtol_patrol_game, 0}, 1910183993u, 4, true, 832173814u, 110, 19, 142, 7},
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
    {vtol_patrol_order, 93, 0x4f},
    {vtol_patrol_order, 10, 0x01},
    {vtol_patrol_order, 6, 0xff},
    {vtol_patrol_order, 7, 0x3f},
    {vtol_patrol_order, 10, 0xe9},
    {vtol_patrol_order, 11, 0x03},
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
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 8}}, {-1, 0}},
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
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_pick, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 240}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 74496}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1136558592}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 457191426}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4122373377}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_heading, 2, {{vtol_patrol_unit, 104}, {vtol_patrol_order, 34}}, {-1, 2564370774}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {-2, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 480}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1473186562}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 2538100480}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 843409153}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_target, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_target, 0}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 142027}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 3042760448}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_rewrite, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 840809217}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {vtol_patrol_unit, 104}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 562565633}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_destroy, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_free, 1, {{vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1005245954}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 1468533506}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 54}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_goal_point, 3, {{vtol_patrol_first_block, 0}, {vtol_patrol_order, 0}, {vtol_patrol_order, 34}}, {vtol_patrol_goal, 0}},
    {vtol_patrol_calls_hold, 2, {{vtol_patrol_goal, 0}, {-1, 4294966994}}, {-1, 0}},
    {vtol_patrol_calls_replace, 2, {{vtol_patrol_order, 0}, {vtol_patrol_goal, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 777472001}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 49}, {-1, 0}, {vtol_patrol_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_front, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 983706114}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 256}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
    {vtol_patrol_calls_selected, 1, {{vtol_patrol_unit, 0}}, {-1, 4003796226}},
    {vtol_patrol_calls_span, 3, {{vtol_patrol_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {vtol_patrol_calls_pick, 1, {{vtol_patrol_unit, 0}}, {-1, 0}},
    {vtol_patrol_calls_alloc, 1, {{-1, 114}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {vtol_patrol_calls_construct, 13, {{vtol_patrol_first_block, 0}, {-1, 511}, {-1, 0}, {-1, 0}, {-1, 928}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_patrol_first_block, 0}},
    {vtol_patrol_calls_queue_head, 2, {{vtol_patrol_unit, 0}, {vtol_patrol_first_block, 0}}, {-1, 0}},
};
// End of reference cases wkxvrxhtjv.
// clang-format on

// clang-format off
// Reference cases, generated: set jsxsnkpwvq, 29 cases. Do not edit by hand.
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
    AirToAirRef game_pointer{};
    uint32_t random_state{};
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
    {"air step 6 turn left on a table step", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 16480u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {air_to_air_game, 0}, 127775u, 1, true, 517285846u, 0, 2, 0, 7},
    {"air step 6 turn right on a table step", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 3u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 49247u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 6u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {air_to_air_game, 0}, 3u, 1, true, 847425747u, 2, 2, 7, 7},
    {"air step 7 clamp low x high z", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 1048576, 0, 536870912, 1, 4660u, 32767, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 7u, 4096u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 2, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 512, 589824, 32767, 1000u, {air_to_air_game, 0}, 610839777u, 2, false, 0, 4, 2, 14, 8},
    {"air step 4 high stage, target and no extra", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 127775u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 5u, 151388160u, 0u, 100, 2048u, 1000, 0u, 1, 4u, 0u, {air_to_air_target, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {air_to_air_game, 0}, 127775u, 4, true, 1009410666u, 6, 6, 22, 7},
    {"air step 3 hold from the range", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 16777216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 3u, 0u, {-1, 0}, 50331648, 0, 67108864, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {air_to_air_game, 0}, 610839777u, 1, false, 0, 12, 4, 29, 7},
    {"air step 5 length equals the limit", {air_to_air_unit, 0}, {air_to_air_order, 0}, 0u, 610839777u, {air_to_air_motion, 0}, 49545216, 0, 33554432, 1, 4660u, 0, 0u, 151650304u, 0u, 100, 2048u, 1000, 0u, 1, 5u, 0u, {-1, 0}, 16777216, 0, 33554432, 0, 0, 0, 0, 0, 0u, {-1, 0}, 0u, 83886080, 0, 100663296, 16777219u, 0u, 0u, 256, 256, 589824, 32767, 1000u, {air_to_air_game, 0}, 610839777u, 1, true, 1412299379u, 16, 3, 36, 7},
    {"recorded 1", {air_to_air_unit, 0}, {air_to_air_order, 0}, 30998548u, 398453753u, {air_to_air_motion, 0}, 1229981442, 117895166, 66956572, 5, 1156u, 614917629, 0u, 151257088u, 1u, 11731, 2049u, 2, 91u, 7, 7u, 1996989164u, {air_to_air_target, 0}, 412505751, 1050397986, 66955156, 25407, 18921, -1, 100, 5000, 1933361897u, {-1, 0}, 170u, -1355181613, 39458195, 963575092, 16778963u, 108u, 16788004u, 256, 0, 589824, 32767, 1000u, {air_to_air_game, 0}, 398453753u, 5, false, 0, 19, 12, 43, 2},
    {"recorded 19", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2139750400u, 2053297693u, {air_to_air_motion, 0}, 606912129, 2015683514, 19658961, 5, 52634u, 0, 4u, 151257088u, 0u, 182, 2049u, 1261, 213u, 7, 5u, 2623842748u, {air_to_air_target, 0}, 579711208, 1173032557, 37266328, -26317, 15445, -1, 99, 0, 3810161911u, {air_to_air_linked, 0}, 58u, 58307920, 17005896, 392256349, 16777235u, 182u, 83949190u, 0, 0, 422858, 0, 123456u, {air_to_air_game, 0}, 2053297693u, 2, true, 1859602608u, 31, 19, 45, 7},
    {"recorded 21", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4279435524u, 2035822377u, {air_to_air_motion, 0}, 48050416, 33749806, 764532255, 0, 44404u, 0, 5u, 151650304u, 2u, 1, 65536u, 1, 95u, 2, 4u, 2308491883u, {air_to_air_target, 0}, 21046772, 701389991, 744738658, -18059, -14290, 1, -1, 0, 3001694295u, {air_to_air_linked, 0}, 160u, 45951353, 2129911736, 55384220, 16778707u, 26u, 16821154u, 256, 256, 1179648, 0, 123456u, {air_to_air_game, 0}, 2035822377u, 1, false, 0, 50, 12, 52, 3},
    {"recorded 25", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2518286356u, 487238923u, {air_to_air_motion, 0}, -982598929, 37349555, 846283392, -1, 25450u, 1751663143, 255u, 151257088u, 0u, 0, 67584u, -456794988, 201u, 0, 7u, 879288742u, {air_to_air_target, 0}, -982602021, 908395312, 846283425, 19104, -27558, 0, 1, 0, 2718536266u, {-1, 0}, 32u, 1086050354, 264673899, 929235131, 16781123u, 108u, 16819605u, 256, 32697, 589824, 0, 4294967040u, {air_to_air_game, 0}, 487238923u, 2, false, 0, 62, 14, 55, 3},
    {"recorded 26", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3744989184u, 1226510295u, {air_to_air_motion, 0}, -1181499669, 66193148, 12914684, 32767, 31791u, 438947639, 5u, 151261184u, 357u, 100, 0u, -3, 157u, 1, 6u, 3212753397u, {-1, 0}, -1168947090, 443209831, 485222497, -29007, 27240, 2147483647, 0, 0, 2079476986u, {-1, 0}, 90u, 2008337146, -174480108, 415175449, 16778083u, 36u, 67154871u, 256, 32767, 1179648, 438947639, 0u, {air_to_air_game, 0}, 1226510295u, 1, true, 1303992234u, 76, 4, 58, 7},
    {"recorded 31", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2803564688u, 731803853u, {air_to_air_motion, 0}, 1057352037, 417821494, -1611624983, 0, 25077u, 32767, 0u, 151257088u, 65535u, 32767, 2048u, 3, 153u, -24015, 2u, 2569044811u, {air_to_air_target, 0}, 1054567539, 1037382084, 49648015, 8727, -24410, -1, 0, 0, 2831482222u, {air_to_air_linked, 0}, 35u, 699409715, 1231237085, 1174111482, 16780449u, 54u, 83925861u, 32767, 32767, 65536, 32767, 1039949309u, {air_to_air_game, 0}, 731803853u, 8, true, 788511002u, 80, 12, 65, 4},
    {"recorded 32", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3459844224u, 1679585107u, {air_to_air_motion, 0}, 55923524, 552423548, -82157688, (-32767 - 1), 58865u, 0, 5u, 151257088u, 0u, 100, 67584u, 929, 80u, -1, 7u, 655040908u, {air_to_air_target, 0}, 55920259, 190835098, 24438595, -32370, 5599, 0, 1, 70000, 1546782784u, {air_to_air_linked, 0}, 170u, 926290394, 385901844, 13125518, 16780978u, 1u, 67143906u, 256, 341, 2, 0, 123456u, {air_to_air_game, 0}, 1679585107u, 2, true, 114353534u, 92, 14, 69, 3},
    {"recorded 34", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1155532801u, 1742269815u, {air_to_air_motion, 0}, 1003488984, 836588223, 983656241, 32767, 38023u, 1942851126, 128u, 151257088u, 2u, 0, 65536u, 1956, 93u, -30, 5u, 912616320u, {air_to_air_target, 0}, 1003492698, 795399119, 983656080, -19863, -6132, 2, 101, 0, 4258231584u, {-1, 0}, 121u, 807765392, 1729557701, 23082682, 16780883u, 129u, 67153484u, 256, 0, 196608, 32767, 123456u, {air_to_air_game, 0}, 1742269815u, 1, true, 1962275927u, 106, 16, 72, 7},
    {"recorded 60", {air_to_air_unit, 0}, {air_to_air_order, 0}, 4174121988u, 1473627437u, {air_to_air_motion, 0}, 202908717, 1173877607, 50799130, 57, 22741u, 32767, 6u, 151257088u, 1u, 32767, 2049u, 1, 4u, -1, 255u, 1743721189u, {air_to_air_target, 0}, 202908775, 781976996, 50802544, -25028, 24596, 0, -1, 0, 597165588u, {-1, 0}, 50u, 358205322, 820263494, 30544569, 16780752u, 117u, 16819317u, 4096, 4096, 455, 32767, 123456u, {air_to_air_game, 0}, 1473627437u, 5, false, 0, 122, 0, 79, 6},
    {"recorded 68", {air_to_air_unit, 0}, {air_to_air_order, 0}, 440795904u, 577904297u, {air_to_air_motion, 0}, 2062231884, 1848061006, 1839448042, (-32767 - 1), 19520u, 1703948721, 255u, 151650304u, 1u, 30640, 2048u, 0, 196u, 2, 7u, 1885840169u, {air_to_air_target, 0}, 664868242, 2133235441, 1839446478, -11734, 8764, 3, -1, 1938141465, 809043762u, {air_to_air_linked, 0}, 2u, 1714019356, 31543124, 56856625, 16778915u, 220u, 15610u, 32767, 0, 1, 1703948721, 1000u, {air_to_air_game, 0}, 577904297u, 2, false, 0, 122, 14, 85, 8},
    {"recorded 82", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3943303168u, 488611651u, {air_to_air_motion, 0}, 12481706, 306360530, 471195473, -1, 13230u, 1934352155, 6u, 151257088u, 3u, 32767, 2048u, 5, 149u, 1, 3u, 1096244999u, {-1, 0}, 42886051, 897267069, 481345273, 27196, -20113, -1, -1, 70000, 3500460301u, {-1, 0}, 168u, 1021357681, 585945686, -1520302464, 16777521u, 88u, 83896770u, 4096, 256, 868930, 1934352155, 123456u, {air_to_air_game, 0}, 488611651u, 1, false, 0, 136, 7, 93, 7},
    {"recorded 83", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3944022016u, 42965099u, {air_to_air_motion, 0}, 1484635484, -911778139, 191691090, 62, 37145u, 32767, 0u, 151257088u, 2u, 341, 2048u, -1, 8u, -30078, 8u, 204225662u, {air_to_air_target, 0}, 1498822895, 126180925, 191692088, 29663, -28881, 2, 101, 0, 1694166334u, {-1, 0}, 49u, 167602493, 553442076, 644424883, 16777218u, 247u, 8804u, 32767, 3692, 65536, 32767, 123456u, {air_to_air_game, 0}, 42965099u, 7, false, 0, 143, 12, 100, 3},
    {"recorded 84", {air_to_air_unit, 0}, {air_to_air_order, 0}, 328663425u, 1930529747u, {air_to_air_motion, 0}, 1349083517, 83427403, 20484889, 2, 34230u, 1028015646, 38u, 151257088u, 0u, 0, 2049u, 0, 74u, -30, 0u, 579687232u, {air_to_air_target, 0}, 1349087328, 46631943, 40806537, -5626, -6221, -225227663, 0, 0, 3163203808u, {-1, 0}, 26u, 46738367, 63949921, 784551138, 16778529u, 83u, 83913779u, 12251, 32767, 455, 32767, 1000u, {air_to_air_game, 0}, 1930529747u, 1, true, 83035306u, 155, 12, 103, 4},
    {"recorded 86", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1901789188u, 741885277u, {air_to_air_motion, 0}, 612315620, 428201818, 1922666107, 32767, 24972u, 1102325908, 128u, 150994944u, 0u, 1, 67585u, 1, 0u, -9774, 8u, 1195759671u, {-1, 0}, 628971674, 59213329, 1929181672, -27981, -5639, 0, 1, 2067887130, 418144545u, {-1, 0}, 24u, 470995026, 33215413, 444340660, 16778003u, 191u, 48491u, 32767, 4096, 589824, 1102325908, 1000u, {air_to_air_game, 0}, 741885277u, 7, true, 575796057u, 167, 0, 107, 8},
    {"recorded 87", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3017867268u, 1813624787u, {air_to_air_motion, 0}, 965823504, 219371170, 27962642, (-32767 - 1), 15139u, 0, 0u, 151650304u, 3u, 100, 67585u, 0, 218u, 7, 1u, 3800091059u, {air_to_air_target, 0}, 1995468918, 45254798, 27966487, 13842, 15267, 2, 99, 0, 3353234843u, {-1, 0}, 250u, 682476329, -1060518017, 898984745, 16779315u, 156u, 67153357u, 0, 11879, 455, 0, 1000u, {air_to_air_game, 0}, 1813624787u, 0, false, 0, 167, 13, 115, 7},
    {"recorded 91", {air_to_air_unit, 0}, {air_to_air_order, 0}, 167772177u, 128270963u, {air_to_air_motion, 0}, 243538946, 19860883, 45260807, 2, 35006u, 32767, 255u, 151257088u, 32768u, 0, 2048u, 3, 139u, 1, 2u, 4273154833u, {air_to_air_target, 0}, 57539354, 1777015486, 66259365, 3827, -26204, -1, 0, 0, 1948245017u, {-1, 0}, 219u, 1469507709, 38470803, 803984912, 16778483u, 133u, 83923283u, 4096, 32646, 196608, 32767, 4086336583u, {air_to_air_game, 0}, 128270963u, 1, false, 0, 180, 12, 122, 7},
    {"recorded 138", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3032419589u, 996357521u, {air_to_air_motion, 0}, 44498676, -1685498134, 17296070, -1, 22586u, 32767, 4u, 0u, 38484u, 1, 2048u, 5454, 85u, -14077, 8u, 2240276476u, {air_to_air_target, 0}, 44501636, 23725237, 81142849, 15273, 19371, 3, 100, 0, 2005873921u, {-1, 0}, 115u, 25548267, 13895303, -1616086227, 16777891u, 218u, 83904776u, 32767, 256, 455, 32767, 2482405835u, {air_to_air_game, 0}, 996357521u, 7, false, 0, 192, 0, 129, 0},
    {"recorded 149", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1165426945u, 1182801943u, {air_to_air_motion, 0}, 506665380, 663815311, -785475784, (-32767 - 1), 26543u, 32767, 128u, 151257088u, 23500u, 13717, 65536u, 2, 205u, -30, 7u, 3119217484u, {air_to_air_target, 0}, 504143736, 46124251, -786351276, 17753, -23456, 2147483647, 101, 0, 803975992u, {-1, 0}, 17u, 1062390545, 447077669, 625609654, 16784627u, 231u, 16781933u, 0, 4096, 522262432, 32767, 1000u, {air_to_air_game, 0}, 1182801943u, 5, false, 0, 192, 0, 129, 5},
    {"recorded 153", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3270183044u, 324044223u, {air_to_air_motion, 0}, 1295813427, 30011146, 180067439, 2, 2467u, 338013655, 5u, 151650304u, 65535u, 32767, 65536u, 26, 144u, 7, 4u, 449692090u, {-1, 0}, 326856678, 15215867, -1906416733, 3413, -28413, 3, 99, 1870504568, 1710711939u, {-1, 0}, 90u, 50711962, 896653999, 735158182, 16777667u, 107u, 16802299u, 4096, 4096, 7476, 1537247002, 0u, {air_to_air_game, 0}, 324044223u, 8, true, 1128189546u, 192, 0, 134, 8},
    {"recorded 161", {air_to_air_unit, 0}, {air_to_air_order, 0}, 3433498640u, 1214930607u, {air_to_air_motion, 0}, 43565153, -1909482221, 36445272, 0, 47211u, 32767, 1u, 151257088u, 65535u, 286, 65536u, 5, 1u, 7, 128u, 1348478266u, {-1, 0}, 65854308, 475693729, 36446700, 11958, -3834, 2147483647, 1, 70000, 2945242539u, {-1, 0}, 24u, 267449134, 64851406, 979300107, 16778291u, 253u, 16827721u, 256, 4096, 2, 32767, 0u, {air_to_air_game, 0}, 1214930607u, 0, true, 1064196173u, 192, 0, 142, 7},
    {"recorded 271", {air_to_air_unit, 0}, {air_to_air_order, 0}, 1531707521u, 1091355317u, {air_to_air_motion, 0}, 19556117, 11090786, 538563143, (-32767 - 1), 8865u, 1878390232, 6u, 151912448u, 2u, 32767, 67584u, 5, 14u, 1, 2u, 1959207826u, {-1, 0}, 21281676, 40188552, 568529953, 15632, -9111, 0, -1, 0, 4283473252u, {-1, 0}, 32u, 156810467, -756913731, 448620845, 16779859u, 152u, 83896190u, 4096, 32767, 778419796, 0, 123456u, {air_to_air_game, 0}, 1091355317u, 1, true, 750983792u, 192, 0, 149, 7},
    {"recorded 300", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2652965008u, 1401254517u, {air_to_air_motion, 0}, 34285742, 1312462101, 5742507, 1, 44524u, 0, 4u, 151650304u, 0u, 1, 0u, 1, 11u, 7, 4u, 458713314u, {-1, 0}, 821294542, 1280482759, 53201958, 15173, 12980, 1263247633, -997292986, 0, 2642333142u, {-1, 0}, 129u, -1160907802, -543824904, 262485901, 16777393u, 149u, 32660u, 32767, 32767, 1, 0, 1000u, {air_to_air_game, 0}, 1401254517u, 4, true, 1578994217u, 192, 4, 156, 3},
    {"recorded 326", {air_to_air_unit, 0}, {air_to_air_order, 0}, 2236874772u, 1655075429u, {-1, 0}, 1112897456, 15824733, 13801098, 32767, 1106u, 430873853, 1u, 151261184u, 32768u, 1, 2049u, 3, 82u, 7, 0u, 1138297771u, {air_to_air_target, 0}, 981691727, 438792386, 20212580, 19037, 449, 1, 1, 0, 53085282u, {-1, 0}, 90u, 21864239, 19206577, 522572663, 16778402u, 216u, 16784517u, 4096, 27127, 589824, 430873853, 4294967040u, {air_to_air_game, 0}, 1655075429u, 7, false, 0, 196, 12, 159, 3},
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
    {air_to_air_order, 6, 0x6a},
    {air_to_air_order, 7, 0x07},
    {air_to_air_order, 78, 0x01},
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
    {air_to_air_order, 5, 0x03},
    {air_to_air_order, 6, 0xe3},
    {air_to_air_order, 10, 0xe9},
    {air_to_air_order, 11, 0x03},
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
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 336}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_head, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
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
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 243}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 182499842}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 182499842}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4242213889}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 4242213889}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 176}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1797010688}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 1797010688}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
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
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2784818689}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 256}, {air_to_air_target, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3234577154}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 3234577154}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_heading, 2, {{air_to_air_unit, 104}, {-2, 0}}, {-1, 3422591315}},
    {air_to_air_calls_alloc, 1, {{-1, 54}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_goal_point, 3, {{air_to_air_first_block, 0}, {air_to_air_order, 0}, {-2, 0}}, {air_to_air_goal, 0}},
    {air_to_air_calls_hold, 2, {{air_to_air_goal, 0}, {-1, 128}}, {-1, 0}},
    {air_to_air_calls_replace, 2, {{air_to_air_order, 0}, {air_to_air_goal, 0}}, {-1, 0}},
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
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_clear_busy, 2, {{air_to_air_unit, 0}, {-1, 2283613698}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2283613698}},
    {air_to_air_calls_aim_unit, 3, {{air_to_air_unit, 0}, {air_to_air_target, 0}, {-1, 2}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 517148674}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {air_to_air_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_queue_front, 2, {{air_to_air_unit, 0}, {air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2939318274}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2939318274}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 384}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_destroy, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_free, 1, {{air_to_air_first_block, 0}}, {-1, 0}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 54105601}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 54105601}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {air_to_air_calls_alloc, 1, {{-1, 114}}, {air_to_air_first_block, 0}},
    {air_to_air_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {air_to_air_calls_construct, 13, {{air_to_air_first_block, 0}, {-1, 49}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_to_air_first_block, 0}},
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
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2223586818}},
    {air_to_air_calls_selected, 1, {{air_to_air_unit, 0}}, {-1, 2223586818}},
    {air_to_air_calls_span, 3, {{air_to_air_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
};
// End of reference cases jsxsnkpwvq.
// clang-format on

// clang-format off
/// Every position the recorded calls of vtol patrol were given, by call row and argument.
inline constexpr PointRow vtol_patrol_points[] = {
    {2u, 0, 16777216, 0, 33554432},
    {2u, 1, 285224837, 0, 33577603},
    {4u, 2, 11829024, 0, -100571071},
    {10u, 2, 50331648, 0, 67108864},
    {16u, 2, 50331648, 0, 67108864},
    {29u, 0, 16777216, 0, 33554432},
    {29u, 1, 48234495, 0, 33554432},
    {31u, 2, 16777216, 0, -113246208},
    {36u, 0, 16777216, 0, 33554432},
    {36u, 1, 285224837, 0, 33577603},
    {38u, 2, 13483883, 0, -100636610},
    {46u, 1, 50331648, 0, 67108864},
    {47u, 0, 16777216, 0, 33554432},
    {47u, 1, 50331648, 0, 67108864},
    {49u, 2, -46333952, 0, 33554432},
    {57u, 2, -77594624, 0, 33554432},
    {66u, 3, 50331648, 0, 67108864},
    {90u, 0, 42309417, 27882253, -889499541},
    {90u, 1, 42557757, 76151609, 204474259},
    {92u, 2, -353842116, 27882253, -1266688149},
    {114u, 3, 588071273, 1934494130, 58640687},
    {128u, 2, 26781594, 53543460, 34830396},
    {134u, 3, 302707120, 1936744791, 669681052},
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
    {33u, 2, 50331648, 0, 67108864},
    {40u, 2, -179830784, 0, 33554432},
    {49u, 2, -147820184, 17005896, 529987813},
    {62u, 2, -1193696557, 66193148, 11713396},
    {76u, 2, 804991264, 1729557701, 9133922},
    {82u, 3, 202908775, 781976996, 50802544},
    {88u, 0, 2062231884, 1848061006, 1839448042},
    {88u, 1, 2062231884, 1848061006, -12582912},
    {90u, 2, 2092420684, 1848061006, 1882315242},
    {97u, 2, 42886051, 897267069, 481345273},
    {132u, 3, 504143736, 46124251, -786351276},
    {155u, 1, 21281676, 40188552, 568529953},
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

uint32_t selected_weapon(void*, KingdomsUnit& unit) {
    const Row* row = take(c_selected);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    return static_cast<uint32_t>(row->result.offset);
}

const KingdomsWeapon* definition_weapon(void*, const KingdomsUnitDef&, int32_t) {
    return &g->weapon;
}

const KingdomsWeapon* carried_weapon(void*, const KingdomsUnit&, int32_t) {
    return &g->weapon;
}

/// What the order piece's sleep does to an order: sets bit 0 of the pieces word and stores the tick
/// plus the delay as the wake tick.
void sleep_order(void*, KingdomsOrder& order, int32_t delay) {
    order.pieces |= 1u;
    order.wake_tick = g->game.sim_tick + static_cast<uint32_t>(delay);
}

int32_t within_span(void*, KingdomsUnit& unit, int32_t mode, int32_t span) {
    const Row* row = take(c_span);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(mode));
    check_argument(*row, 2, number(span));
    return static_cast<int32_t>(row->result.offset);
}

void rewrite_squad(void*, KingdomsUnit& unit) {
    const Row* row = take(c_rewrite);
    if (row != nullptr)
        check_argument(*row, 0, val_of(&unit));
}

void begin_flight(void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth) {
    const Row* row = take(c_begin_flight);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, number(third));
    check_argument(*row, 3, number(fourth));
}

void set_weapon_busy(void*, KingdomsUnit& unit, uint32_t which) {
    const Row* row = take(c_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_busy(void*, KingdomsUnit& unit, uint32_t which) {
    const Row* row = take(c_clear_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_target(void*, KingdomsUnit& unit, uint8_t slot) {
    const Row* row = take(c_clear_target);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(slot));
}

void aim_unit(void*, KingdomsUnit& unit, KingdomsUnit* target, uint32_t slot) {
    const Row* row = take(c_aim_unit);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(target));
    check_argument(*row, 2, number(slot));
}

void aim_point(void*, KingdomsUnit& unit, const CellPoint& point, uint32_t slot) {
    const Row* row = take(c_aim_point);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_point(*row, 1, point);
    check_argument(*row, 2, number(slot));
}

uint32_t heading_between(void*, const CellPoint& from, const CellPoint& to) {
    const Row* row = take(c_heading);
    if (row == nullptr)
        return 0;
    check_point(*row, 0, from);
    check_point(*row, 1, to);
    return static_cast<uint32_t>(row->result.offset);
}

orders::AirPatrolGoal*
goal_at_point(void*, orders::AirPatrolGoal& slot, KingdomsOrder& order, const CellPoint& point) {
    const Row* row = take(c_goal_point);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_point(*row, 2, point);
    return &g->dummy_goal;
}

orders::AirPatrolGoal*
goal_at_target(void*, orders::AirPatrolGoal& slot, KingdomsOrder& order, KingdomsUnit& target) {
    const Row* row = take(c_goal_target);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, val_of(&target));
    return &g->dummy_goal;
}

void hold_goal(void*, orders::AirPatrolGoal& goal, int32_t hold) {
    const Row* row = take(c_hold);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&goal));
    check_argument(*row, 1, number(hold));
}

void replace_bound(void*, KingdomsOrder& order, orders::AirPatrolGoal* goal) {
    const Row* row = take(c_replace);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&order));
    check_argument(*row, 1, val_of(goal));
}

int16_t motion_pace(void*, const KingdomsUnit&) {
    return g->pace;
}

int32_t held_altitude(void*, const KingdomsUnit&) {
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

uint32_t quiet_selected(void*, KingdomsUnit&) {
    return 0x105;
}

uint8_t quiet_kind(void*, const char*) {
    return 7;
}

int32_t quiet_outside(void*, KingdomsUnit&, int32_t, int32_t) {
    return 1;
}

void quiet_busy(void*, KingdomsUnit&, uint32_t) {
}

void quiet_clear_busy(void*, KingdomsUnit&, uint32_t) {
}

int32_t quiet_span(void*, KingdomsUnit&, int32_t, int32_t) {
    return 0;
}

uint32_t quiet_heading(void*, const CellPoint&, const CellPoint&) {
    return 0;
}

orders::AirPatrolGoal*
quiet_goal(void*, orders::AirPatrolGoal& slot, KingdomsOrder&, const CellPoint&) {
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
    g->hooks.hold_goal = [](void*, orders::AirPatrolGoal&, int32_t) {};
    g->hooks.replace_bound = [](void*, KingdomsOrder&, orders::AirPatrolGoal*) {};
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
int32_t held_altitude_changing(void*, const KingdomsUnit&) {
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

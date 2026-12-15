// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Coordinate steps, the track list, carry links and headings.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::CarryHooks;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::sim_drop_carried_if_clear;
using oa::kingdoms::sim::movement::sim_heading_between_points;
using oa::kingdoms::sim::movement::sim_heading_or_keep;
using oa::kingdoms::sim::movement::sim_link_carried_unit;
using oa::kingdoms::sim::movement::sim_push_track_slot;
using oa::kingdoms::sim::movement::sim_remove_track_slot;
using oa::kingdoms::sim::movement::util_max_axis_delta;
using oa::kingdoms::sim::movement::util_octant_from_signs;
using oa::kingdoms::sim::movement::util_step_coord_pair;
using oa::kingdoms::sim::movement::util_step_pair_closer;
using oa::kingdoms::sim::movement::util_step_toward;

constexpr uint32_t pool_begin = 0x1000;
constexpr uint32_t pool_stride = 0x138;
constexpr uint32_t owner_id = 0x38170010;
constexpr int32_t alive = 0x01000000;

// clang-format off
// Reference cases, generated: set rvqssqkhhk, 23 cases. Do not edit by hand.
struct StepTowardCase {
    int32_t current{};
    int32_t target{};
    int32_t step{};
    int32_t result{};
};
inline constexpr StepTowardCase step_toward_cases[] = {
    {0, 10, 3, 3},
    {10, 0, 11, 0},
    {5, 5, 3, 5},
    {-2, 2, -3, -5},
    {0, (-2147483647 - 1), 1, -1},
    {713183864, 16, -26, 713183890},
    {-15, 2147483646, 5, -10},
    {-20, 65536, 16, -4},
    {31, -439744871, 30, 1},
    {-140628916, -2090005656, 1410487749, -1551116665},
    {-28, 9, 47242, 9},
    {-12, -25, -5, -7},
    {3406, 11, 65537, 11},
    {19, 8, 16, 8},
    {-31, 14, 20110, 14},
    {-8, -10, -5, -3},
    {-1, 3, -14, -15},
    {0, -12, 64499, -12},
    {-10, -11, 9, -11},
    {-3, 2, 39, 2},
    {-30, 1744648591, -1708508076, -1708508106},
    {3, 66324, 10, 13},
    {-28, -28, -380670148, -28},
};
// End of reference cases rvqssqkhhk.
// clang-format on

// clang-format off
// Reference cases, generated: set whzqkhwnhy, 2 cases. Do not edit by hand.
struct StepCoordPairCase {
    uint32_t from_pair{};
    uint32_t toward{};
    uint32_t step{};
    uint32_t result{};
};
inline constexpr StepCoordPairCase step_coord_pair_cases[] = {
    {131073u, 131073u, 9u, 131073u},
    {4294770692u, 131327u, 3u, 7u},
};
// End of reference cases whzqkhwnhy.
// clang-format on

// clang-format off
// Reference cases, generated: set xnxhknyyhn, 10 cases. Do not edit by hand.
struct MaxAxisDeltaCase {
    uint32_t left{};
    uint32_t right{};
    int32_t result{};
};
inline constexpr MaxAxisDeltaCase max_axis_delta_cases[] = {
    {2147516415u, 2147450880u, 65535},
    {196613u, 327677u, 8},
    {4294901765u, 65536u, 5},
    {4294901763u, 4294836223u, 4},
    {327685u, 4294705150u, 10},
    {4294836223u, 65533u, 3},
    {262147u, 327681u, 2},
    {4294901763u, 4294639610u, 9},
    {393211u, 2u, 7},
    {4294967291u, 65542u, 11},
};
// End of reference cases xnxhknyyhn.
// clang-format on

// clang-format off
// Reference cases, generated: set ykjvnghpyw, 9 cases. Do not edit by hand.
enum StepPairCloserBuffer : int8_t { step_pair_closer_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepPairCloserRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StepPairCloserCase {
    StepPairCloserRef point_ref{};
    uint32_t first{};
    uint32_t second{};
    uint32_t point_value{};
    uint32_t result{};
    /// Index into step_pair_closer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StepPairCloserCase step_pair_closer_cases[] = {
    {{step_pair_closer_point, 0}, 65534u, 1u, 331420u, 1u, 0, 3},
    {{step_pair_closer_point, 0}, 262143u, 4294847699u, 2094071806u, 752025599u, 3, 3},
    {{step_pair_closer_point, 0}, 2147549181u, 4294836221u, 4294760417u, 4294770685u, 6, 2},
    {{step_pair_closer_point, 0}, 2147418110u, 2726625278u, 3202416638u, 3202416638u, 8, 0},
    {{step_pair_closer_point, 0}, 4294639620u, 4294639614u, 393217u, 4u, 8, 2},
    {{step_pair_closer_point, 0}, 4294836221u, 0u, 360446u, 0u, 10, 3},
    {{step_pair_closer_point, 0}, 262140u, 4294639612u, 3430305496u, 262140u, 13, 4},
    {{step_pair_closer_point, 0}, 3u, 6u, 0u, 3u, 17, 1},
    {{step_pair_closer_point, 0}, 0u, 6u, 3u, 3u, 18, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepPairCloserChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StepPairCloserChange step_pair_closer_changes[] = {
    {step_pair_closer_point, 0, 0x01},
    {step_pair_closer_point, 1, 0x00},
    {step_pair_closer_point, 2, 0x00},
    {step_pair_closer_point, 0, 0xff},
    {step_pair_closer_point, 2, 0xd2},
    {step_pair_closer_point, 3, 0x2c},
    {step_pair_closer_point, 0, 0xfd},
    {step_pair_closer_point, 1, 0xff},
    {step_pair_closer_point, 0, 0x04},
    {step_pair_closer_point, 2, 0x00},
    {step_pair_closer_point, 0, 0x00},
    {step_pair_closer_point, 1, 0x00},
    {step_pair_closer_point, 2, 0x00},
    {step_pair_closer_point, 0, 0xfc},
    {step_pair_closer_point, 1, 0xff},
    {step_pair_closer_point, 2, 0x03},
    {step_pair_closer_point, 3, 0x00},
    {step_pair_closer_point, 0, 0x03},
};
// End of reference cases ykjvnghpyw.
// clang-format on

// clang-format off
// Reference cases, generated: set qzmjmmpqgy, 9 cases. Do not edit by hand.
struct OctantFromSignsCase {
    uint32_t from_pair{};
    uint32_t toward{};
    int32_t result{};
};
inline constexpr OctantFromSignsCase octant_from_signs_cases[] = {
    {0u, 19660801u, 261},
    {2147445716u, 3787915259u, -40703},
    {196614u, 335963u, 5},
    {98302u, 131068u, 2},
    {4286123848u, 58990u, 3},
    {187120u, 4294770685u, -249},
    {3006398458u, 4294639610u, 19460},
    {196608u, 196864u, 6},
    {4294770688u, 262144u, 4},
};
// End of reference cases qzmjmmpqgy.
// clang-format on

// clang-format off
// Reference cases, generated: set wmjmtvmjzg, 3 cases. Do not edit by hand.
enum PushTrackSlotBuffer : int8_t { push_track_slot_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PushTrackSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PushTrackSlotCase {
    PushTrackSlotRef unit_ref{};
    uint32_t slot{};
    uint16_t unit_slot_index{};
    int8_t unit_track_count{};
    uint16_t unit_track_unit[7]{};
    /// Index into push_track_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PushTrackSlotCase push_track_slot_cases[] = {
    {{push_track_slot_unit, 0}, 2953183236u, 4u, 3, {1u, 2u, 3u, 0u, 0u, 0u, 0u}, 0, 0},
    {{push_track_slot_unit, 0}, 2682585094u, 11u, 0, {10u, 11u, 7u, 10u, 5u, 4u, 9u}, 0, 2},
    {{push_track_slot_unit, 0}, 1993736198u, 1u, 8, {1u, 4u, 1u, 1u, 7u, 7u, 7u}, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PushTrackSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PushTrackSlotChange push_track_slot_changes[] = {
    {push_track_slot_unit, 279, 0x01},
    {push_track_slot_unit, 280, 0x06},
    {push_track_slot_unit, 279, 0xff},
};
// End of reference cases wmjmtvmjzg.
// clang-format on

// clang-format off
// Reference cases, generated: set qxnhwqswpn, 5 cases. Do not edit by hand.
enum RemoveTrackSlotBuffer : int8_t { remove_track_slot_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoveTrackSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoveTrackSlotCase {
    RemoveTrackSlotRef unit_ref{};
    uint32_t slot{};
    uint16_t unit_slot_index{};
    int8_t unit_track_count{};
    uint16_t unit_track_unit[7]{};
    /// Index into remove_track_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RemoveTrackSlotCase remove_track_slot_cases[] = {
    {{remove_track_slot_unit, 0}, 3000893444u, 1u, 3, {4u, 5u, 6u, 0u, 0u, 0u, 0u}, 0, 2},
    {{remove_track_slot_unit, 0}, 2506031107u, 1u, 7, {1u, 2u, 3u, 4u, 5u, 6u, 7u}, 2, 2},
    {{remove_track_slot_unit, 0}, 3708878852u, 4u, 3, {1u, 2u, 3u, 0u, 0u, 0u, 0u}, 4, 0},
    {{remove_track_slot_unit, 0}, 3364093958u, 7u, 8, {1u, 2u, 0u, 5u, 7u, 1u, 10u}, 4, 1},
    {{remove_track_slot_unit, 0}, 3673620483u, 11u, 0, {3u, 7u, 0u, 10u, 3u, 8u, 1u}, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoveTrackSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemoveTrackSlotChange remove_track_slot_changes[] = {
    {remove_track_slot_unit, 279, 0x02},
    {remove_track_slot_unit, 280, 0x06},
    {remove_track_slot_unit, 279, 0x06},
    {remove_track_slot_unit, 284, 0x07},
    {remove_track_slot_unit, 279, 0xff},
    {remove_track_slot_unit, 279, 0xff},
};
// End of reference cases qxnhwqswpn.
// clang-format on

// clang-format off
// Reference cases, generated: set pqjjkxmnvg, 7 cases. Do not edit by hand.
enum HeadingBetweenPointsBuffer : int8_t { heading_between_points_from_point, heading_between_points_to_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeadingBetweenPointsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HeadingBetweenPointsCase {
    HeadingBetweenPointsRef from_ref{};
    HeadingBetweenPointsRef to_ref{};
    int32_t from_point_x{};
    int32_t from_point_y{};
    int32_t from_point_z{};
    int32_t to_point_x{};
    int32_t to_point_y{};
    int32_t to_point_z{};
    int32_t result{};
};
inline constexpr HeadingBetweenPointsCase heading_between_points_cases[] = {
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, -21, 0, 14, -22, 0, 20876, 32768},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, 0, 0, 0, 0, 0, 0, 0},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, 6210, 38, 112194615, -37, 26, 9, 1},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, 65536, 18, 49506, 8, 13, -69409238, 10},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, -22, -514744603, 53029, 33, 0, 30, -11},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, 542710196, 4, 29735, 542710202, 11, 99771706, -32768},
    {{heading_between_points_from_point, 0}, {heading_between_points_to_point, 0}, 0, 23, 14, -14, 0, -32805, 4},
};
// End of reference cases pqjjkxmnvg.
// clang-format on

// clang-format off
// Reference cases, generated: set szwhytwrnt, 5 cases. Do not edit by hand.
enum HeadingOrKeepBuffer : int8_t { heading_or_keep_from_point, heading_or_keep_to_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeadingOrKeepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HeadingOrKeepCase {
    HeadingOrKeepRef from_ref{};
    HeadingOrKeepRef to_ref{};
    int32_t heading{};
    int32_t from_point_x{};
    int32_t from_point_y{};
    int32_t from_point_z{};
    int32_t to_point_x{};
    int32_t to_point_y{};
    int32_t to_point_z{};
    int32_t result{};
};
inline constexpr HeadingOrKeepCase heading_or_keep_cases[] = {
    {{heading_or_keep_from_point, 0}, {heading_or_keep_to_point, 0}, 32767, -14, 33006363, 552852872, 1, -15, 35, 0},
    {{heading_or_keep_from_point, 0}, {heading_or_keep_to_point, 0}, 2107762578, 4855, 1, 361116916, 4855, 19054, 361116916, 59282},
    {{heading_or_keep_from_point, 0}, {heading_or_keep_to_point, 0}, 32768, 39, 25040, 6, 57033, -2145171842, -1067231427, -1},
    {{heading_or_keep_from_point, 0}, {heading_or_keep_to_point, 0}, 438679046, 58667, 703236403, -7, 115171, -780961994, -52001, -8625},
    {{heading_or_keep_from_point, 0}, {heading_or_keep_to_point, 0}, -2147483647, 807676199, 1566810825, 40236, 807676199, 1975587765, 61096, 32768},
};
// End of reference cases szwhytwrnt.
// clang-format on

// clang-format off
// Reference cases, generated: set ggttpgznvz, 2 cases. Do not edit by hand.
enum LinkCarriedUnitBuffer : int8_t { link_carried_unit_units, link_carried_unit_game, link_carried_unit_machine, link_carried_unit_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LinkCarriedUnitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LinkCarriedUnitCase {
    LinkCarriedUnitRef machine_ref{};
    uint32_t slot{};
    int32_t piece{};
    int32_t mode{};
    uint16_t units_u0_slot_index{};
    int16_t units_u0_cell_x{};
    int16_t units_u0_cell_z{};
    uint32_t units_u0_carrier{};
    uint32_t units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    int16_t units_u1_cell_x{};
    int16_t units_u1_cell_z{};
    uint32_t units_u1_carrier{};
    uint32_t units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    int16_t units_u2_cell_x{};
    int16_t units_u2_cell_z{};
    uint32_t units_u2_carrier{};
    uint32_t units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    int16_t units_u3_cell_x{};
    int16_t units_u3_cell_z{};
    uint32_t units_u3_carrier{};
    uint32_t units_u3_definition{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_slot_index{};
    int16_t units_u4_cell_x{};
    int16_t units_u4_cell_z{};
    uint32_t units_u4_carrier{};
    uint32_t units_u4_definition{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_slot_index{};
    int16_t units_u5_cell_x{};
    int16_t units_u5_cell_z{};
    uint32_t units_u5_carrier{};
    uint32_t units_u5_definition{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_slot_index{};
    int16_t units_u6_cell_x{};
    int16_t units_u6_cell_z{};
    uint32_t units_u6_carrier{};
    uint32_t units_u6_definition{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_slot_index{};
    int16_t units_u7_cell_x{};
    int16_t units_u7_cell_z{};
    uint32_t units_u7_carrier{};
    uint32_t units_u7_definition{};
    uint32_t units_u7_flags{};
    LinkCarriedUnitRef game_pool_begin{};
    LinkCarriedUnitRef game_pool_end{};
    LinkCarriedUnitRef machine_table{};
    uint32_t table_owner{};
    LinkCarriedUnitRef game_ref{};
    /// Index into link_carried_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LinkCarriedUnitCase link_carried_unit_cases[] = {
    {{link_carried_unit_machine, 0}, 2109145089u, 1658219774, 49116, 20201u, 1, -22646, 941031440u, 2984738134u, 16777216u, 29093u, (-32767 - 1), -2, 305419896u, 2614824338u, 16777216u, 56054u, (-32767 - 1), -8815, 0u, 1203739775u, 16777216u, 54879u, -3, -5, 941031440u, 2052370687u, 16777216u, 5184u, 1, -6, 0u, 2690609473u, 16777216u, 34370u, -256, 2, 941031440u, 3692053655u, 16777216u, 46447u, 21737, 2, 941031441u, 3399938127u, 16777216u, 10662u, 300, 3, 305419896u, 1363537677u, 16777216u, {link_carried_unit_units, 0}, {link_carried_unit_units, 312}, {link_carried_unit_table, 0}, 0u, {link_carried_unit_game, 0}, 0, 0},
    {{link_carried_unit_machine, 0}, 2967470087u, -24, 9, 23793u, 256, 2, 941031440u, 288904823u, 16777216u, 20565u, -13411, -32767, 0u, 1393153406u, 16777216u, 53470u, -3, -2, 0u, 139312160u, 16777216u, 50597u, 3, 1, 0u, 3833922580u, 16777216u, 54044u, 2082, 25991, 0u, 4088533284u, 16777216u, 44857u, -27119, -4, 941031441u, 1163226759u, 16777216u, 27876u, -598, -3, 941031440u, 3440651188u, 16777216u, 20007u, -25362, -6, 0u, 2686403071u, 4294967295u, {link_carried_unit_units, 0}, {link_carried_unit_units, 2184}, {link_carried_unit_table, 0}, 305419896u, {link_carried_unit_game, 0}, 0, 1},
};
enum LinkCarriedUnitCalled : uint8_t { link_carried_unit_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LinkCarriedUnitCall {
    LinkCarriedUnitCalled called{};
    uint8_t argument_count{};
    LinkCarriedUnitRef arguments[5]{};
    LinkCarriedUnitRef result{};
};
inline constexpr LinkCarriedUnitCall link_carried_unit_calls[] = {
    {link_carried_unit_calls_send, 5, {{link_carried_unit_units, 2184}, {-1, 305419896}, {-1, 4294967272}, {-1, 9}, {-1, 1}}, {-1, 23130}},
};
// End of reference cases ggttpgznvz.
// clang-format on

// clang-format off
// Reference cases, generated: set xqjhvwpwkp, 3 cases. Do not edit by hand.
enum DropCarriedIfClearBuffer : int8_t { drop_carried_if_clear_units, drop_carried_if_clear_game, drop_carried_if_clear_machine, drop_carried_if_clear_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropCarriedIfClearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DropCarriedIfClearCase {
    DropCarriedIfClearRef machine_ref{};
    uint32_t slot{};
    uint16_t units_u0_slot_index{};
    int16_t units_u0_cell_x{};
    int16_t units_u0_cell_z{};
    uint32_t units_u0_carrier{};
    uint32_t units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    int16_t units_u1_cell_x{};
    int16_t units_u1_cell_z{};
    uint32_t units_u1_carrier{};
    uint32_t units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    int16_t units_u2_cell_x{};
    int16_t units_u2_cell_z{};
    uint32_t units_u2_carrier{};
    uint32_t units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    int16_t units_u3_cell_x{};
    int16_t units_u3_cell_z{};
    uint32_t units_u3_carrier{};
    uint32_t units_u3_definition{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_slot_index{};
    int16_t units_u4_cell_x{};
    int16_t units_u4_cell_z{};
    uint32_t units_u4_carrier{};
    uint32_t units_u4_definition{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_slot_index{};
    int16_t units_u5_cell_x{};
    int16_t units_u5_cell_z{};
    uint32_t units_u5_carrier{};
    uint32_t units_u5_definition{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_slot_index{};
    int16_t units_u6_cell_x{};
    int16_t units_u6_cell_z{};
    uint32_t units_u6_carrier{};
    uint32_t units_u6_definition{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_slot_index{};
    int16_t units_u7_cell_x{};
    int16_t units_u7_cell_z{};
    uint32_t units_u7_carrier{};
    uint32_t units_u7_definition{};
    uint32_t units_u7_flags{};
    DropCarriedIfClearRef game_pool_begin{};
    DropCarriedIfClearRef game_pool_end{};
    DropCarriedIfClearRef machine_table{};
    uint32_t table_owner{};
    DropCarriedIfClearRef game_ref{};
    /// Index into drop_carried_if_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DropCarriedIfClearCase drop_carried_if_clear_cases[] = {
    {{drop_carried_if_clear_machine, 0}, 1619197953u, 47169u, 2, -15132, 0u, 2566439591u, 16777216u, 6248u, -14697, 5, 941031440u, 374364011u, 16777216u, 62273u, 256, -9661, 305419896u, 2929986691u, 16777216u, 14430u, -2, 2, 941031441u, 576897018u, 16777216u, 9558u, 2, 4770, 305419896u, 2870520662u, 16777216u, 23893u, 6, 32767, 305419896u, 500151835u, 16777216u, 15227u, 300, 17275, 305419896u, 1055675207u, 16777216u, 37837u, 0, -2, 305419896u, 1302271438u, 16777216u, {drop_carried_if_clear_units, 0}, {drop_carried_if_clear_units, 312}, {drop_carried_if_clear_table, 0}, 941031440u, {drop_carried_if_clear_game, 0}, 0, 2},
    {{drop_carried_if_clear_machine, 0}, 3428319239u, 10969u, 28967, 1, 305419896u, 864967817u, 16777216u, 62464u, -2, 32767, 941031441u, 4064192295u, 16777216u, 22125u, 256, -5, 941031441u, 3204418562u, 16777216u, 30324u, 6, -5, 941031441u, 3603091842u, 16777216u, 37096u, 32764, -5, 941031441u, 960317547u, 16777216u, 24378u, 5, 1, 941031441u, 275379657u, 16777216u, 15564u, 5, -9877, 941031441u, 1825707779u, 16777216u, 32919u, -6950, (-32767 - 1), 305419896u, 2377620338u, 4278190079u, {drop_carried_if_clear_units, 0}, {drop_carried_if_clear_units, 2185}, {drop_carried_if_clear_table, 0}, 305419896u, {drop_carried_if_clear_game, 0}, 2, 0},
    {{drop_carried_if_clear_machine, 0}, 3046965255u, 33121u, -3, -3, 305419896u, 3579052451u, 16777216u, 65528u, -12871, -2, 0u, 3554891332u, 16777216u, 42299u, 3, 1, 305419896u, 1561661469u, 16777216u, 26416u, 0, -32767, 941031440u, 1569395557u, 16777216u, 52960u, 23152, 0, 0u, 2355952363u, 16777216u, 32704u, -1, 3, 305419896u, 48507272u, 16777216u, 48988u, 6, 28810, 0u, 1581701798u, 16777216u, 29079u, 0, -4, 305419896u, 3965987865u, 4294967295u, {drop_carried_if_clear_units, 0}, {drop_carried_if_clear_units, 1872}, {drop_carried_if_clear_table, 0}, 305419896u, {drop_carried_if_clear_game, 0}, 2, 0},
};
enum DropCarriedIfClearCalled : uint8_t { drop_carried_if_clear_calls_send, drop_carried_if_clear_calls_test };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropCarriedIfClearCall {
    DropCarriedIfClearCalled called{};
    uint8_t argument_count{};
    DropCarriedIfClearRef arguments[5]{};
    DropCarriedIfClearRef result{};
};
inline constexpr DropCarriedIfClearCall drop_carried_if_clear_calls[] = {
    {drop_carried_if_clear_calls_test, 5, {{-1, 374364011}, {drop_carried_if_clear_game, 65128}, {-1, 378519}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {drop_carried_if_clear_calls_send, 5, {{drop_carried_if_clear_units, 312}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 23130}},
};
// End of reference cases xqjhvwpwkp.
// clang-format on

void expect_step(int32_t current, int32_t target, int32_t step, uint32_t eax) {
    const int32_t got = util_step_toward(current, target, step);
    OA_CHECK(static_cast<uint32_t>(got) == eax);
}

void check_steps() {
    expect_step(0, 10, 3, 3);
    expect_step(0, 10, 10, 10);
    expect_step(0, 10, 11, 10);
    expect_step(10, 0, 3, 7);
    expect_step(10, 0, 10, 0);
    expect_step(10, 0, 11, 0);
    expect_step(5, 5, 3, 5);
    expect_step(5, 5, 0, 5);
    expect_step(-5, 5, 3, 4294967294u);
    expect_step(5, -5, 3, 2);
    expect_step(-20, -5, 7, 4294967283u);
    expect_step(2147483647, 2147483647, 1, 2147483647u);
    expect_step(-2, 2, -3, 4294967291u);
    expect_step(1, 100, 0, 1);
    expect_step(100, 1, 0, 100);
    expect_step(-1, 0, 1, 0);
    expect_step(0, -1, 1, 4294967295u);
    const int32_t lowest = static_cast<int32_t>(-2147483647 - 1);
    expect_step(lowest, 0, 1, 2147483649u);
    expect_step(0, lowest, 1, 4294967295u);
}

void expect_pair(uint32_t from, uint32_t toward, uint32_t step, uint32_t eax) {
    OA_CHECK(util_step_coord_pair(from, toward, step) == eax);
}

void check_pairs() {
    expect_pair(0, 0x000a000a, 3, 196611u);
    expect_pair(0x000a000a, 0, 3, 458759u);
    expect_pair(0x00050005, 0x00050005, 3, 327685u);
    expect_pair(0x000a0000, 0x0000000a, 4, 393220u);
    expect_pair(0x00010001, 0x00080001, 3, 262145u);
    expect_pair(0x00010008, 0x00010001, 3, 65541u);
    expect_pair(0x0002fffc, 0xfffa0001, 3, 4294967295u);
    expect_pair(0, 0x00010001, 0, 0);
    expect_pair(6553700u, 0, 1000, 4236049532u);
    expect_pair(0, 0x00010001, 0x00050003, 196611u);
    expect_pair(0x80007fff, 0x7fff8000, 1, 2147581950u);
    expect_pair(0x00020001, 0x00020001, 9, 131073u);
    expect_pair(0x00050000, 0x00010000, 2, 196608u);
}

void expect_delta(uint32_t left, uint32_t right, int32_t eax) {
    OA_CHECK(util_max_axis_delta(left, right) == eax);
}

void check_deltas() {
    expect_delta(0, 0, 0);
    expect_delta(0x00040003, 0, 4);
    expect_delta(0, 0x00040003, 4);
    expect_delta(0x0005fffe, 0xffff0004, 6);
    expect_delta(0x80007fff, 0x7fff8000, 65535);
    expect_delta(1, 0, 1);
    expect_delta(0xffff0000, 0, 1);
    expect_delta(0xffffffff, 0x00010001, 2);
}

void expect_closer(uint32_t point, uint32_t first, uint32_t second, uint32_t eax) {
    uint32_t stored = point;
    OA_CHECK(util_step_pair_closer(stored, first, second) == eax);
    OA_CHECK(stored == eax);
}

void check_closer() {
    expect_closer(0, 0x0000000a, 0x000a0000, 10u);
    expect_closer(0, 0x000a0000, 0x0000000a, 655360u);
    expect_closer(0x00050005, 0, 0x000a000a, 327685u);
    expect_closer(0x00010001, 0x00010001, 0x00010008, 65537u);
    expect_closer(0, 0x0002fffc, 0xfffd0006, 196608u);
    expect_closer(0x00090009, 0, 0x00010000, 0u);
    expect_closer(0, 0, 0, 0u);
    expect_closer(3, 0, 6, 3u);
}

void expect_octant(uint32_t from, uint32_t to, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(util_octant_from_signs(from, to)) == eax);
}

void check_octants() {
    expect_octant(0, 0, 0);
    expect_octant(0, 1, 6);
    expect_octant(0, 0x00010001, 5);
    expect_octant(0, 0x00010000, 4);
    expect_octant(0, 0x0001ffff, 3);
    expect_octant(0, 0x0000ffff, 2);
    expect_octant(0, 0xffffffff, 4294967041u);
    expect_octant(0, 0xffff0000, 4294967040u);
    expect_octant(0, 0xffff0001, 4294967047u);
    expect_octant(0x00050005, 0x00050005, 0);
    expect_octant(0, 0xff380001, 4294967047u);
    expect_octant(0, 0xff00ffff, 4294967041u);
    expect_octant(0, 0xff000000, 4294967040u);
    expect_octant(0x000a000a, 0, 4294967041u);
    expect_octant(0x0004fffd, 0xfff70008, 4294967047u);
    expect_octant(0, 0x012c0001, 261u);
    expect_octant(0, 0x012c0000, 260u);
}

void check_layout() {
    OA_CHECK(sizeof(WorldPoint) == 12);
    OA_CHECK(offsetof(WorldPoint, x) == 0);
    OA_CHECK(offsetof(WorldPoint, y) == 4);
    OA_CHECK(offsetof(WorldPoint, z) == 8);
}

struct Tracks {
    uint16_t slot[7]{};
};

void fill(KingdomsUnit& unit, uint16_t self, int count, Tracks tracks) {
    unit = KingdomsUnit{};
    unit.slot_index = self;
    unit.track_count = static_cast<int8_t>(count);
    for (int index = 0; index < 7; ++index)
        unit.track_unit[index] = tracks.slot[index];
}

void expect_tracks(const KingdomsUnit& unit, int count, Tracks tracks) {
    OA_CHECK(static_cast<uint8_t>(unit.track_count) == static_cast<uint8_t>(count));
    for (int index = 0; index < 7; ++index)
        OA_CHECK(unit.track_unit[index] == tracks.slot[index]);
}

void check_track() {
    KingdomsUnit unit{};
    fill(unit, 4, 0, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 0, {});

    fill(unit, 2, 0, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 1, {{4}});

    fill(unit, 1, 3, {{9, 8, 7}});
    sim_push_track_slot(unit, 7);
    expect_tracks(unit, 4, {{9, 8, 7, 7}});

    fill(unit, 1, 7, {{1, 2, 3, 4, 5, 6, 7}});
    sim_push_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1, 2, 3, 4, 5, 6, 7}});

    fill(unit, 1, -1, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 8, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, -2, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, -128, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 6, {{1, 2, 3, 4, 5, 6}});
    sim_push_track_slot(unit, 9);
    expect_tracks(unit, 7, {{1, 2, 3, 4, 5, 6, 9}});

    fill(unit, 4, 3, {{1, 2, 3}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 3, {{1, 2, 3}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 5);
    expect_tracks(unit, 2, {{4, 6, 6}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 6);
    expect_tracks(unit, 2, {{4, 5, 6}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 2, {{4, 5, 6}});

    fill(unit, 1, 1, {{4}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 0, {{4}});

    fill(unit, 1, 1, {{4}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 0, {{4}});

    fill(unit, 1, 0, {});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 2, {{4, 4}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 1, {{4, 4}});

    fill(unit, 1, 7, {{1, 2, 3, 4, 5, 6, 7}});
    sim_remove_track_slot(unit, 3);
    expect_tracks(unit, 6, {{1, 2, 7, 4, 5, 6, 7}});

    fill(unit, 1, -1, {{1}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1}});

    fill(unit, 1, 8, {{1}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1}});
}

WorldPoint point(int32_t x, int32_t y, int32_t z) {
    return WorldPoint{x, y, z};
}

void expect_heading(WorldPoint from, WorldPoint to, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(sim_heading_between_points(from, to)) == eax);
}

void expect_keep(WorldPoint from, WorldPoint to, int32_t heading, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(sim_heading_or_keep(from, to, heading)) == eax);
}

void check_headings() {
    const int32_t lowest = static_cast<int32_t>(-2147483647 - 1);
    expect_heading(point(0, 0, 0), point(0, 0, 0), 0);
    expect_heading(point(0, 0, 0), point(1, 0, 0), 4294950912u);
    expect_heading(point(0, 0, 0), point(0, 9, 1), 32768u);
    expect_heading(point(10, 0, 10), point(0, 0, 0), 8192u);
    expect_heading(point(5, 3, 5), point(5, 8, 5), 0);
    expect_heading(point(-100, 0, 40), point(20, 0, -10), 4294955030u);
    expect_heading(point(1, 0, 0), point(0, 0, 0), 16384u);
    expect_heading(point(0, 0, 1), point(0, 0, 0), 0);
    expect_heading(point(100000, 0, -100000), point(0, 0, 0), 24576u);
    expect_heading(point(0, 0, 0), point(0, 0, 1), 32768u);
    expect_heading(point(0, 0, 0), point(0, 0, -1), 0);
    expect_heading(point(0, 0, 0), point(-1, 0, 0), 16384u);
    expect_heading(point(0, 0, 0), point(-1, 0, -1), 8192u);
    expect_heading(point(0, 0, 0), point(1, 0, -1), 4294959104u);
    expect_heading(point(0, 0, 0), point(-1, 0, 1), 24576u);
    expect_heading(point(0, 0, 0), point(0, 0, 2), 32768u);
    expect_heading(point(0, 0, 0), point(-1, 0, 100000), 32768u);
    expect_heading(point(0, 0, 0), point(1, 0, -100000), 0);
    expect_heading(point(0, 0, 0), point(lowest, 0, -1), 4294950912u);
    expect_heading(point(0, 0, 0), point(-2147483647, 0, 0), 16384u);
    expect_heading(point(0, 0, 0), point(0, 0, lowest), 32768u);
    expect_heading(point(0, 0, 0), point(lowest, 0, 1), 4294950912u);
    expect_heading(point(0, 0, 0), point(-2, 0, -1), 11548u);
    expect_heading(point(0, 0, 0), point(-100, 0, -1), 16280u);
    expect_heading(point(1, 2, 3), point(4, 5, 6), 4294942720u);
    // A half turn with a negative x difference is -32768, the whole word
    // 4294934528. The mirror (the x difference positive) is +32768.
    expect_heading(point(0, 0, 0), point(1, 0, lowest), 4294934528u);
    expect_heading(point(-22, 0, 14), point(-21, 0, 20876), 4294934528u);
    expect_heading(point(26, 0, 45906), point(30, 0, 145906), 4294934528u);
    expect_heading(point(-21, 0, 14), point(-22, 0, 20876), 32768u);
    // One step past that half turn is negative.
    expect_heading(point(0, 0, 0), point(5, 0, 100000), 4294934529u);

    expect_keep(point(3, 0, 4), point(3, 0, 4), 109517, 43981u);
    expect_keep(point(0, 0, 0), point(1, 0, 0), 4369, 4294950912u);
    expect_keep(point(0, 0, 1), point(0, 0, 0), 7, 0);
    expect_keep(point(4, 0, 9), point(4, 0, 9), 0x8000, 32768u);
    expect_keep(point(4, 0, 9), point(4, 0, 9), 0x18000, 32768u);
    expect_keep(point(1, 0, 2), point(3, 0, 4), 0, 4294942720u);
}

struct Send {
    int calls = 0;
    int order = 0;
    KingdomsUnit* child = nullptr;
    KingdomsUnit* parent = nullptr;
    int32_t piece = 0;
    int32_t mode = 0;
    int32_t flag = 0;
};

struct Move {
    int calls = 0;
    int order = 0;
    uint32_t definition = 0;
    uint16_t slot = 0;
    uint32_t cell = 0;
    int32_t select = -1;
    int32_t occupied = -1;
    int32_t result = 0;
};

struct CarryLog {
    int sequence = 0;
    Send send{};
    Move move{};
};

void record_send(
    const oa::kingdoms::sim::movement::CarryLinks& links,
    KingdomsUnit& child,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t flag
) {
    auto* log = static_cast<CarryLog*>(links.context);
    log->send.calls += 1;
    log->send.order = ++log->sequence;
    log->send.child = &child;
    log->send.parent = parent;
    log->send.piece = piece;
    log->send.mode = mode;
    log->send.flag = flag;
}

int32_t record_move(
    void* context,
    uint32_t definition,
    uint16_t slot,
    uint32_t cell,
    int32_t select,
    int32_t occupied
) {
    auto* log = static_cast<CarryLog*>(context);
    log->move.calls += 1;
    log->move.order = ++log->sequence;
    log->move.definition = definition;
    log->move.slot = slot;
    log->move.cell = cell;
    log->move.select = select;
    log->move.occupied = occupied;
    return log->move.result;
}

struct Pool {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 6> units{};
    KingdomsUnit owner{};
    CarryLog log{};

    Pool() {
        game->unit_array_begin = pool_begin;
        game->unit_array_end = pool_begin + 3 * pool_stride;
    }

    CarryHooks hooks(int32_t move_result) {
        log.move.result = move_result;
        CarryHooks bound{};
        bound.context = &log;
        bound.carry.context = &log;
        bound.send_carry_link = record_send;
        bound.test_move_cells = record_move;
        return bound;
    }

    void live(int slot, uint32_t carrier, int16_t cell_x, int16_t cell_z) {
        units[static_cast<std::size_t>(slot)].flags = static_cast<uint32_t>(alive);
        units[static_cast<std::size_t>(slot)].slot_index = static_cast<uint16_t>(slot);
        units[static_cast<std::size_t>(slot)].carrier = carrier;
        units[static_cast<std::size_t>(slot)].def = 0x11111111;
        units[static_cast<std::size_t>(slot)].cell[0] = cell_x;
        units[static_cast<std::size_t>(slot)].cell[1] = cell_z;
    }
};

void expect_send(
    const Send& send, KingdomsUnit* child, KingdomsUnit* parent, int32_t piece, int32_t mode
) {
    OA_CHECK(send.calls == 1);
    OA_CHECK(send.child == child);
    OA_CHECK(send.parent == parent);
    OA_CHECK(send.piece == piece);
    OA_CHECK(send.mode == mode);
    OA_CHECK(send.flag == 1);
}

void expect_move(const Move& move, uint16_t slot, uint32_t cell) {
    OA_CHECK(move.calls == 1);
    OA_CHECK(move.definition == 286331153u);
    OA_CHECK(move.slot == slot);
    OA_CHECK(move.cell == cell);
    OA_CHECK(move.select == 1);
    OA_CHECK(move.occupied == 0);
}

void check_carry() {
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 3, 1);
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 4, 2, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 4, 2);
    }
    {
        Pool pool;
        pool.live(2, 0x99, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 0, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(0, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 0, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.units[2].slot_index = 2;
        pool.units[2].flags = 0;
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(5, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 5, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(4, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 4, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.game->unit_array_end = pool_begin + 4 * pool_stride - 1;
        pool.live(4, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 4, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 7, 0, pool.hooks(0));
        expect_send(pool.log.send, &pool.units[2], nullptr, 7, 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 7, 0, pool.hooks(0));
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 0x105, 0x203, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 261, 515);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        expect_move(pool.log.move, 2, 131073u);
        expect_send(pool.log.send, &pool.units[2], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(0));
        expect_move(pool.log.move, 2, 131073u);
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0x99, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 0, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.units[2].flags = 0;
        pool.units[2].carrier = owner_id;
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
        expect_move(pool.log.move, 2, 131073u);
        expect_send(pool.log.send, &pool.units[2], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(1, owner_id, 3, -2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 1, pool.hooks(7));
        expect_move(pool.log.move, 1, 4294836227u);
        expect_send(pool.log.send, &pool.units[1], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(3, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 3, pool.hooks(256));
        expect_move(pool.log.move, 3, 131073u);
        expect_send(pool.log.send, &pool.units[3], nullptr, -1, 1);
    }
}

static_assert(std::is_trivially_copyable_v<KingdomsUnit>);

/// Checks that `after` is `before` with exactly the recorded byte changes applied.
template <typename Change>
void expect_recorded_bytes(
    const unsigned char* before,
    const unsigned char* after,
    std::size_t size,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    unsigned char expected[sizeof(KingdomsUnit)];
    std::memcpy(expected, before, size);
    for (uint32_t index = first; index < first + count; ++index)
        expected[changes[index].offset] = changes[index].value;
    OA_CHECK(std::memcmp(expected, after, size) == 0);
}

void check_recorded_leaves() {
    for (const auto& c : step_toward_cases)
        OA_CHECK(util_step_toward(c.current, c.target, c.step) == c.result);
    for (const auto& c : step_coord_pair_cases)
        OA_CHECK(util_step_coord_pair(c.from_pair, c.toward, c.step) == c.result);
    for (const auto& c : max_axis_delta_cases)
        OA_CHECK(util_max_axis_delta(c.left, c.right) == c.result);
    for (const auto& c : octant_from_signs_cases)
        OA_CHECK(util_octant_from_signs(c.from_pair, c.toward) == c.result);
    for (const auto& c : step_pair_closer_cases) {
        uint32_t stored = c.point_value;
        unsigned char before[sizeof stored];
        std::memcpy(before, &stored, sizeof stored);
        OA_CHECK(util_step_pair_closer(stored, c.first, c.second) == c.result);
        unsigned char after[sizeof stored];
        std::memcpy(after, &stored, sizeof stored);
        expect_recorded_bytes(
            before, after, sizeof stored, step_pair_closer_changes, c.first_change, c.change_count
        );
        OA_CHECK(stored == c.result);
    }
}

template <typename Case, typename Change>
void expect_recorded_track(
    void (*routine)(KingdomsUnit&, uint16_t) noexcept, const Case& c, const Change* changes
) {
    KingdomsUnit unit{};
    unit.slot_index = c.unit_slot_index;
    unit.track_count = c.unit_track_count;
    for (int index = 0; index < 7; ++index)
        unit.track_unit[index] = c.unit_track_unit[index];
    unsigned char before[sizeof unit];
    std::memcpy(before, &unit, sizeof unit);
    routine(unit, static_cast<uint16_t>(c.slot));
    unsigned char after[sizeof unit];
    std::memcpy(after, &unit, sizeof unit);
    expect_recorded_bytes(before, after, sizeof unit, changes, c.first_change, c.change_count);
}

void check_recorded_tracks() {
    for (const auto& c : push_track_slot_cases)
        expect_recorded_track(sim_push_track_slot, c, push_track_slot_changes);
    for (const auto& c : remove_track_slot_cases)
        expect_recorded_track(sim_remove_track_slot, c, remove_track_slot_changes);
}

void check_recorded_headings() {
    for (const auto& c : heading_between_points_cases) {
        const WorldPoint from = point(c.from_point_x, c.from_point_y, c.from_point_z);
        const WorldPoint to = point(c.to_point_x, c.to_point_y, c.to_point_z);
        OA_CHECK(sim_heading_between_points(from, to) == c.result);
    }
    for (const auto& c : heading_or_keep_cases) {
        const WorldPoint from = point(c.from_point_x, c.from_point_y, c.from_point_z);
        const WorldPoint to = point(c.to_point_x, c.to_point_y, c.to_point_z);
        OA_CHECK(sim_heading_or_keep(from, to, c.heading) == c.result);
    }
}

/// The pool the recorded carry cases use: eight units and a base address.
struct RecordedPool {
    static constexpr uint32_t base = 0x20000;
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 8> units{};
    KingdomsUnit owner{};
    CarryLog log{};

    void
    set(int index,
        uint16_t slot_index,
        int16_t cell_x,
        int16_t cell_z,
        uint32_t carrier,
        uint32_t definition,
        uint32_t flags) {
        KingdomsUnit& unit = units[static_cast<std::size_t>(index)];
        unit.slot_index = slot_index;
        unit.cell[0] = cell_x;
        unit.cell[1] = cell_z;
        unit.carrier = carrier;
        unit.def = definition;
        unit.flags = flags;
    }

    template <typename Case>
    void load(const Case& c) {
        set(0,
            c.units_u0_slot_index,
            c.units_u0_cell_x,
            c.units_u0_cell_z,
            c.units_u0_carrier,
            c.units_u0_definition,
            c.units_u0_flags);
        set(1,
            c.units_u1_slot_index,
            c.units_u1_cell_x,
            c.units_u1_cell_z,
            c.units_u1_carrier,
            c.units_u1_definition,
            c.units_u1_flags);
        set(2,
            c.units_u2_slot_index,
            c.units_u2_cell_x,
            c.units_u2_cell_z,
            c.units_u2_carrier,
            c.units_u2_definition,
            c.units_u2_flags);
        set(3,
            c.units_u3_slot_index,
            c.units_u3_cell_x,
            c.units_u3_cell_z,
            c.units_u3_carrier,
            c.units_u3_definition,
            c.units_u3_flags);
        set(4,
            c.units_u4_slot_index,
            c.units_u4_cell_x,
            c.units_u4_cell_z,
            c.units_u4_carrier,
            c.units_u4_definition,
            c.units_u4_flags);
        set(5,
            c.units_u5_slot_index,
            c.units_u5_cell_x,
            c.units_u5_cell_z,
            c.units_u5_carrier,
            c.units_u5_definition,
            c.units_u5_flags);
        set(6,
            c.units_u6_slot_index,
            c.units_u6_cell_x,
            c.units_u6_cell_z,
            c.units_u6_carrier,
            c.units_u6_definition,
            c.units_u6_flags);
        set(7,
            c.units_u7_slot_index,
            c.units_u7_cell_x,
            c.units_u7_cell_z,
            c.units_u7_carrier,
            c.units_u7_definition,
            c.units_u7_flags);
        game->unit_array_begin = base + static_cast<uint32_t>(c.game_pool_begin.offset);
        game->unit_array_end = base + static_cast<uint32_t>(c.game_pool_end.offset);
    }

    CarryHooks hooks(int32_t footprint_result) {
        log.move.result = footprint_result;
        CarryHooks bound{};
        bound.context = &log;
        bound.carry.context = &log;
        bound.send_carry_link = record_send;
        bound.test_move_cells = record_move;
        return bound;
    }

    void live_child(int index) {
        set(index, static_cast<uint16_t>(index), 1, 2, 0, 0x11111111, static_cast<uint32_t>(alive));
    }

    [[nodiscard]] int index_of(const KingdomsUnit* unit) const {
        return static_cast<int>(unit - units.data());
    }
};

template <typename Ref>
uint32_t ref_word(const Ref& ref) {
    return static_cast<uint32_t>(ref.offset);
}

template <typename Call>
void expect_recorded_send(const RecordedPool& pool, const Call& call, uint32_t parent_word) {
    const Send& send = pool.log.send;
    OA_CHECK(send.child != nullptr);
    if (send.child == nullptr)
        return;
    OA_CHECK(
        static_cast<uint32_t>(pool.index_of(send.child)) * 0x138u == ref_word(call.arguments[0])
    );
    OA_CHECK((send.parent != nullptr) == (parent_word != 0));
    OA_CHECK(send.parent == nullptr || send.parent == &pool.owner);
    OA_CHECK(static_cast<uint32_t>(send.piece) == ref_word(call.arguments[2]));
    OA_CHECK(static_cast<uint32_t>(send.mode) == ref_word(call.arguments[3]));
    OA_CHECK(static_cast<uint32_t>(send.flag) == ref_word(call.arguments[4]));
}

void check_recorded_links() {
    for (const auto& c : link_carried_unit_cases) {
        RecordedPool pool;
        pool.load(c);
        const auto before = pool.units;
        sim_link_carried_unit(
            *pool.game,
            pool.units,
            c.table_owner != 0 ? &pool.owner : nullptr,
            c.table_owner,
            static_cast<uint16_t>(c.slot),
            c.piece,
            c.mode,
            pool.hooks(0)
        );
        OA_CHECK(std::memcmp(before.data(), pool.units.data(), sizeof before) == 0);
        OA_CHECK(pool.log.move.calls == 0);
        OA_CHECK(static_cast<uint32_t>(pool.log.send.calls) == c.call_count);
        if (c.call_count == 1 && pool.log.send.calls == 1) {
            const auto& call = link_carried_unit_calls[c.first_call];
            OA_CHECK(call.called == link_carried_unit_calls_send);
            expect_recorded_send(pool, call, ref_word(call.arguments[1]));
            OA_CHECK(ref_word(call.arguments[1]) == c.table_owner);
        }
    }
}

void check_recorded_drops() {
    for (const auto& c : drop_carried_if_clear_cases) {
        RecordedPool pool;
        pool.load(c);
        const auto before = pool.units;
        uint32_t tests = 0;
        uint32_t sends = 0;
        int32_t footprint_result = 0;
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; ++index) {
            const auto& call = drop_carried_if_clear_calls[index];
            if (call.called == drop_carried_if_clear_calls_test) {
                ++tests;
                footprint_result = static_cast<int32_t>(ref_word(call.result));
            } else {
                ++sends;
            }
        }
        sim_drop_carried_if_clear(
            *pool.game,
            pool.units,
            c.table_owner,
            static_cast<uint16_t>(c.slot),
            pool.hooks(footprint_result)
        );
        OA_CHECK(std::memcmp(before.data(), pool.units.data(), sizeof before) == 0);
        OA_CHECK(static_cast<uint32_t>(pool.log.move.calls) == tests);
        OA_CHECK(static_cast<uint32_t>(pool.log.send.calls) == sends);
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; ++index) {
            const auto& call = drop_carried_if_clear_calls[index];
            if (call.called == drop_carried_if_clear_calls_test && pool.log.move.calls == 1) {
                const Move& move = pool.log.move;
                OA_CHECK(move.definition == ref_word(call.arguments[0]));
                // The register also holds the high half of another pointer. When the
                // whole word falls inside a case buffer the record is a buffer offset
                // and the slot half is not available; the other records state it.
                if (call.arguments[1].buffer == -1)
                    OA_CHECK(move.slot == (ref_word(call.arguments[1]) & 0xffffu));
                OA_CHECK(move.cell == ref_word(call.arguments[2]));
                OA_CHECK(static_cast<uint32_t>(move.select) == ref_word(call.arguments[3]));
                OA_CHECK(static_cast<uint32_t>(move.occupied) == ref_word(call.arguments[4]));
            } else if (
                call.called == drop_carried_if_clear_calls_send && pool.log.send.calls == 1
            ) {
                expect_recorded_send(pool, call, 0);
                OA_CHECK(pool.log.send.parent == nullptr);
                OA_CHECK(pool.log.move.order < pool.log.send.order);
            }
        }
    }
}

/// A pool whose start plus the slot's offset wraps to zero: nothing is linked.
void check_wrapped_pool() {
    RecordedPool pool;
    pool.live_child(2);
    pool.game->unit_array_begin = 0u - 2 * pool_stride;
    pool.game->unit_array_end = 0xffffffffu;
    sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 3, 1, pool.hooks(1));
    OA_CHECK(pool.log.send.calls == 0);
    sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
    OA_CHECK(pool.log.move.calls == 0);
    OA_CHECK(pool.log.send.calls == 0);

    // Wrapped to a small nonzero address, which is still below the start.
    pool.game->unit_array_begin = 5u - 2 * pool_stride;
    sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 3, 1, pool.hooks(1));
    OA_CHECK(pool.log.send.calls == 0);
    sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
    OA_CHECK(pool.log.move.calls == 0);
    OA_CHECK(pool.log.send.calls == 0);
}

#ifndef _WIN32
void call_unset_send() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 3, 1, CarryHooks{});
}

int32_t move_open(void*, uint32_t, uint16_t, uint32_t, int32_t, int32_t) {
    return 1;
}

void call_unset_move() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void call_unset_send_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    CarryHooks hooks{};
    hooks.test_move_cells = move_open;
    sim_drop_carried_if_clear(*game, units, 0, 2, hooks);
}

void call_short_pool() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 1> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 1, 1, CarryHooks{});
}

void call_hooks_not_reached() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    units[2].carrier = 0x99;
    sim_link_carried_unit(*game, units, nullptr, owner_id, 2, 3, 1, CarryHooks{});
    units[2].carrier = owner_id;
    CarryHooks footprint_only{};
    footprint_only.test_move_cells = [](void*, uint32_t, uint16_t, uint32_t, int32_t, int32_t) {
        return int32_t{0};
    };
    sim_drop_carried_if_clear(*game, units, owner_id, 2, footprint_only);
}

void call_pool_edge() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    units[1].flags = static_cast<uint32_t>(alive);
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 1, 1, CarryHooks{});
}

void call_pool_edge_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void call_short_pool_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 1> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    units[0].flags = static_cast<uint32_t>(alive);
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void expect_program_end(const char* expected, void (*call)()) {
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void expect_clean_end(void (*call)()) {
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        call();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child < 0)
        return;
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

void expect_missing_pool(const char* routine, void (*call)()) {
    char expected[96];
    std::snprintf(expected, sizeof expected, "%s: missing unit pool\n", routine);
    expect_program_end(expected, call);
}

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    expect_program_end(expected, call);
}
#endif

} // namespace

int main() {
    check_layout();
    check_steps();
    check_pairs();
    check_deltas();
    check_closer();
    check_octants();
    check_track();
    check_headings();
    check_carry();
    check_recorded_leaves();
    check_recorded_tracks();
    check_recorded_headings();
    check_recorded_links();
    check_recorded_drops();
    check_wrapped_pool();
#ifndef _WIN32
    expect_named_end("local_route", call_unset_send);
    expect_named_end("test_move_cells", call_unset_move);
    expect_named_end("local_route", call_unset_send_on_drop);
    expect_clean_end(call_hooks_not_reached);
    expect_missing_pool("sim_link_carried_unit", call_short_pool);
    expect_missing_pool("sim_drop_carried_if_clear", call_short_pool_on_drop);
    expect_missing_pool("sim_link_carried_unit", call_pool_edge);
    expect_missing_pool("sim_drop_carried_if_clear", call_pool_edge_on_drop);
#endif
    return oa::test::check_exit_status();
}

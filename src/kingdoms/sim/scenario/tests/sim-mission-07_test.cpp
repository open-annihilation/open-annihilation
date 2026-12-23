// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scenario scripts, rule packing, unit placement and per-seat totals.

#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/base/bytes.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/test/check.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include <string>
#include <cstdio>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::scenario;

// Reference cases, generated: set nrmjjgjwvw, 8 cases. Do not edit by hand.
enum SimMarkerPointBuffer : int8_t {
    sim_marker_point_schema,
    sim_marker_point_result_point,
    sim_marker_point_markers
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimMarkerPointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SimMarkerPointCase {
    SimMarkerPointRef arg_schema{};
    SimMarkerPointRef arg_result_point{};
    int32_t slot{};
    SimMarkerPointRef schema_markers{};
    int32_t schema_count{};
    int32_t markers_kind{};
    int32_t markers_id{};
    int16_t markers_x{};
    int16_t markers_z{};
    int32_t markers_kind_b{};
    int32_t markers_id_b{};
    int16_t markers_x_b{};
    int16_t markers_z_b{};
    int32_t markers_kind_c{};
    int32_t markers_id_c{};
    int16_t markers_x_c{};
    int16_t markers_z_c{};
    int32_t result{};
    /// Index into sim_marker_point_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SimMarkerPointCase sim_marker_point_cases[] = {
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     0,
     {sim_marker_point_markers, 0},
     0,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     0,
     -1,
     907,
     0,
     0,
     0},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     -4,
     {sim_marker_point_markers, 0},
     -1,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     -4,
     -1,
     907,
     0,
     0,
     0},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     70001,
     {sim_marker_point_markers, 0},
     3,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     70001,
     -1,
     907,
     1,
     0,
     12},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     -4,
     {sim_marker_point_markers, 0},
     3,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     -4,
     -1,
     907,
     1,
     12,
     12},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     -4,
     {sim_marker_point_markers, 0},
     2,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     -4,
     -1,
     907,
     0,
     24,
     0},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     4465,
     {sim_marker_point_markers, 0},
     3,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     -4,
     -1,
     907,
     0,
     24,
     0},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     0,
     {sim_marker_point_markers, 0},
     3,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     0,
     -1,
     907,
     1,
     24,
     12},
    {{sim_marker_point_schema, 0},
     {sim_marker_point_result_point, 0},
     70001,
     {sim_marker_point_markers, 0},
     3,
     2,
     -4,
     17,
     -7,
     1,
     70001,
     32767,
     (-32767 - 1),
     1,
     -4,
     -1,
     907,
     1,
     36,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimMarkerPointChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SimMarkerPointChange sim_marker_point_changes[] = {
    {sim_marker_point_result_point, 0, 0x00},  {sim_marker_point_result_point, 1, 0x00},
    {sim_marker_point_result_point, 2, 0xff},  {sim_marker_point_result_point, 3, 0x7f},
    {sim_marker_point_result_point, 4, 0x00},  {sim_marker_point_result_point, 5, 0x00},
    {sim_marker_point_result_point, 6, 0x00},  {sim_marker_point_result_point, 7, 0x00},
    {sim_marker_point_result_point, 8, 0x00},  {sim_marker_point_result_point, 9, 0x00},
    {sim_marker_point_result_point, 10, 0x00}, {sim_marker_point_result_point, 11, 0x80},
    {sim_marker_point_result_point, 0, 0x00},  {sim_marker_point_result_point, 1, 0x00},
    {sim_marker_point_result_point, 2, 0xff},  {sim_marker_point_result_point, 3, 0xff},
    {sim_marker_point_result_point, 4, 0x00},  {sim_marker_point_result_point, 5, 0x00},
    {sim_marker_point_result_point, 6, 0x00},  {sim_marker_point_result_point, 7, 0x00},
    {sim_marker_point_result_point, 8, 0x00},  {sim_marker_point_result_point, 9, 0x00},
    {sim_marker_point_result_point, 10, 0x8b}, {sim_marker_point_result_point, 11, 0x03},
    {sim_marker_point_result_point, 0, 0x00},  {sim_marker_point_result_point, 1, 0x00},
    {sim_marker_point_result_point, 2, 0xff},  {sim_marker_point_result_point, 3, 0xff},
    {sim_marker_point_result_point, 4, 0x00},  {sim_marker_point_result_point, 5, 0x00},
    {sim_marker_point_result_point, 6, 0x00},  {sim_marker_point_result_point, 7, 0x00},
    {sim_marker_point_result_point, 8, 0x00},  {sim_marker_point_result_point, 9, 0x00},
    {sim_marker_point_result_point, 10, 0x8b}, {sim_marker_point_result_point, 11, 0x03},
    {sim_marker_point_result_point, 0, 0x00},  {sim_marker_point_result_point, 1, 0x00},
    {sim_marker_point_result_point, 2, 0xff},  {sim_marker_point_result_point, 3, 0x7f},
    {sim_marker_point_result_point, 4, 0x00},  {sim_marker_point_result_point, 5, 0x00},
    {sim_marker_point_result_point, 6, 0x00},  {sim_marker_point_result_point, 7, 0x00},
    {sim_marker_point_result_point, 8, 0x00},  {sim_marker_point_result_point, 9, 0x00},
    {sim_marker_point_result_point, 10, 0x00}, {sim_marker_point_result_point, 11, 0x80},
};

// End of reference cases nrmjjgjwvw.
// Reference cases, generated: set svwkkwnvyp, 32 cases. Do not edit by hand.
enum SimPackConditionBuffer : int8_t {
    sim_pack_condition_seat,
    sim_pack_condition_areas,
    sim_pack_condition_condition,
    sim_pack_condition_clause
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimPackConditionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SimPackConditionCase {
    SimPackConditionRef arg_seat{};
    SimPackConditionRef arg_condition{};
    SimPackConditionRef arg_clause{};
    SimPackConditionRef seat_areas{};
    SimPackConditionRef seat_end{};
    uint32_t areas_a{};
    uint32_t areas_b{};
    int32_t clause_opcode{};
    uint32_t clause_first{};
    uint32_t clause_more{};
    uint32_t clause_end{};
    uint32_t clause_second{};
    uint32_t clause_third{};
    SimPackConditionRef result{};
    /// Index into sim_pack_condition_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_pack_condition_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SimPackConditionCase sim_pack_condition_cases[] = {
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     0,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     0,
     0,
     0,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     1,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     0,
     5,
     0,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     2,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     5,
     5,
     0,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     3,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     10,
     6,
     0,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     4,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     16,
     6,
     0,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     5,
     3616032u,
     0u,
     0u,
     6778692u,
     16754u,
     {sim_pack_condition_condition, 0},
     22,
     7,
     0,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     6,
     3616032u,
     0u,
     0u,
     6778692u,
     16754u,
     {sim_pack_condition_condition, 0},
     29,
     7,
     1,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     7,
     6649921u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     36,
     3,
     2,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     8,
     6649921u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     39,
     3,
     3,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     9,
     3616032u,
     0u,
     0u,
     6778692u,
     16754u,
     {sim_pack_condition_condition, 0},
     42,
     7,
     4,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     10,
     3616032u,
     0u,
     0u,
     6778692u,
     16754u,
     {sim_pack_condition_condition, 0},
     49,
     7,
     5,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     11,
     6649921u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     56,
     3,
     6,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     12,
     6649921u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     59,
     3,
     7,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     13,
     6649921u,
     0u,
     0u,
     16722u,
     16754u,
     {sim_pack_condition_condition, 0},
     62,
     4,
     8,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     14,
     6649921u,
     0u,
     0u,
     5792082u,
     16754u,
     {sim_pack_condition_condition, 0},
     66,
     7,
     9,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     15,
     3616032u,
     0u,
     0u,
     6778692u,
     16754u,
     {sim_pack_condition_condition, 0},
     73,
     8,
     10,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     16,
     3616032u,
     0u,
     0u,
     6778692u,
     28225u,
     {sim_pack_condition_condition, 0},
     81,
     7,
     11,
     1},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     17,
     31299u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     88,
     3,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     18,
     31299u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     91,
     3,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     19,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     94,
     1,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     20,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     95,
     1,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     21,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     96,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     22,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     101,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     23,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     106,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     24,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     111,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     25,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     116,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     26,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     121,
     5,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     27,
     3616032u,
     0u,
     0u,
     3290155u,
     16754u,
     {sim_pack_condition_condition, 0},
     126,
     1,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     1,
     876163636u,
     842479161u,
     14649u,
     0u,
     0u,
     {sim_pack_condition_condition, 0},
     127,
     2,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     3,
     3224621u,
     0u,
     0u,
     12857u,
     0u,
     {sim_pack_condition_condition, 0},
     129,
     6,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     4,
     12598u,
     0u,
     0u,
     14389u,
     0u,
     {sim_pack_condition_condition, 0},
     135,
     3,
     12,
     0},
    {{sim_pack_condition_seat, 0},
     {sim_pack_condition_condition, 0},
     {sim_pack_condition_clause, 0},
     {sim_pack_condition_areas, 0},
     {sim_pack_condition_areas, 544},
     28225u,
     24914u,
     13,
     7104846u,
     0u,
     0u,
     28225u,
     0u,
     {sim_pack_condition_condition, 0},
     138,
     1,
     12,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimPackConditionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SimPackConditionChange sim_pack_condition_changes[] = {
    {sim_pack_condition_condition, 0, 0x01},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 0, 0x02},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 0, 0x03},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 8, 0x2a},
    {sim_pack_condition_condition, 0, 0x04},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 8, 0x2a},
    {sim_pack_condition_condition, 0, 0x05},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 0, 0x06},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 0, 0x07},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 0, 0x08},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 0, 0x09},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 0, 0x0a},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 0, 0x0b},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 0, 0x0c},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 0, 0x0d},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 15, 0x01},
    {sim_pack_condition_condition, 0, 0x0e},  {sim_pack_condition_condition, 13, 0xcd},
    {sim_pack_condition_condition, 14, 0xab}, {sim_pack_condition_condition, 15, 0xff},
    {sim_pack_condition_condition, 16, 0xff}, {sim_pack_condition_condition, 17, 0xff},
    {sim_pack_condition_condition, 18, 0xff}, {sim_pack_condition_condition, 0, 0x0f},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 15, 0x01}, {sim_pack_condition_condition, 0, 0x10},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 13, 0xcd}, {sim_pack_condition_condition, 14, 0xab},
    {sim_pack_condition_condition, 0, 0x11},  {sim_pack_condition_condition, 4, 0x2a},
    {sim_pack_condition_condition, 12, 0x43}, {sim_pack_condition_condition, 0, 0x12},
    {sim_pack_condition_condition, 4, 0x2a},  {sim_pack_condition_condition, 12, 0x43},
    {sim_pack_condition_condition, 0, 0x13},  {sim_pack_condition_condition, 0, 0x14},
    {sim_pack_condition_condition, 0, 0x15},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 0, 0x16},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 0, 0x17},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 0, 0x18},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 0, 0x19},  {sim_pack_condition_condition, 4, 0xf9},
    {sim_pack_condition_condition, 5, 0xff},  {sim_pack_condition_condition, 6, 0xff},
    {sim_pack_condition_condition, 7, 0xff},  {sim_pack_condition_condition, 0, 0x1a},
    {sim_pack_condition_condition, 4, 0xf9},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 0, 0x1b},  {sim_pack_condition_condition, 0, 0x01},
    {sim_pack_condition_condition, 4, 0x03},  {sim_pack_condition_condition, 0, 0x03},
    {sim_pack_condition_condition, 4, 0xd7},  {sim_pack_condition_condition, 5, 0xff},
    {sim_pack_condition_condition, 6, 0xff},  {sim_pack_condition_condition, 7, 0xff},
    {sim_pack_condition_condition, 8, 0x5c},  {sim_pack_condition_condition, 0, 0x04},
    {sim_pack_condition_condition, 4, 0x3d},  {sim_pack_condition_condition, 8, 0x3a},
    {sim_pack_condition_condition, 0, 0x0d},
};

enum SimPackConditionCalled : uint8_t { sim_pack_condition_calls_unit_type };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimPackConditionCall {
    SimPackConditionCalled called{};
    uint8_t argument_count{};
    SimPackConditionRef arguments[1]{};
    SimPackConditionRef result{};
};

inline constexpr SimPackConditionCall sim_pack_condition_calls[] = {
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 68}}, {-1, 2271587277}},
    {sim_pack_condition_calls_unit_type, 1, {{sim_pack_condition_clause, 4}}, {-1, 0}},
};

// End of reference cases svwkkwnvyp.
// Reference cases, generated: set wsxvgvtywq, 2 cases. Do not edit by hand.
enum ActionInputsBuffer : int8_t {
    action_inputs_seat,
    action_inputs_areas,
    action_inputs_action,
    action_inputs_clause
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActionInputsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ActionInputsCase {
    ActionInputsRef arg_seat{};
    ActionInputsRef arg_action{};
    ActionInputsRef arg_clause{};
    ActionInputsRef seat_areas{};
    ActionInputsRef seat_end{};
    uint32_t areas_a{};
    uint32_t areas_b{};
    int32_t clause_opcode{};
    uint32_t clause_first{};
    uint32_t clause_second{};
    ActionInputsRef result{};
    /// Index into action_inputs_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ActionInputsCase action_inputs_cases[] = {
    {{action_inputs_seat, 0},
     {action_inputs_action, 0},
     {action_inputs_clause, 0},
     {action_inputs_areas, 0},
     {action_inputs_areas, 544},
     28225u,
     24914u,
     0,
     53u,
     3290931u,
     {action_inputs_action, 0},
     0,
     3},
    {{action_inputs_seat, 0},
     {action_inputs_action, 0},
     {action_inputs_clause, 0},
     {action_inputs_areas, 0},
     {action_inputs_areas, 544},
     28225u,
     24914u,
     1,
     55u,
     12589u,
     {action_inputs_action, 0},
     3,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ActionInputsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ActionInputsChange action_inputs_changes[] = {
    {action_inputs_action, 4, 0x05},
    {action_inputs_action, 8, 0x74},
    {action_inputs_action, 9, 0x01},
    {action_inputs_action, 0, 0x01},
    {action_inputs_action, 4, 0x07},
    {action_inputs_action, 8, 0xff},
    {action_inputs_action, 9, 0xff},
    {action_inputs_action, 10, 0xff},
    {action_inputs_action, 11, 0xff},
};

// End of reference cases wsxvgvtywq.
// Reference cases, generated: set khvqjjsyzr, 6 cases. Do not edit by hand.
enum SimPackRuleBuffer : int8_t {
    sim_pack_rule_seat,
    sim_pack_rule_areas,
    sim_pack_rule_out,
    sim_pack_rule_pair,
    sim_pack_rule_in_cond,
    sim_pack_rule_in_act,
    sim_pack_rule_conditions,
    sim_pack_rule_actions,
    sim_pack_rule_temp0,
    sim_pack_rule_temp1,
    sim_pack_rule_temp2,
    sim_pack_rule_temp3,
    sim_pack_rule_temp4,
    sim_pack_rule_temp5,
    sim_pack_rule_temp6,
    sim_pack_rule_temp7,
    sim_pack_rule_decoded,
    sim_pack_rule_zero
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimPackRuleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SimPackRuleCase {
    SimPackRuleRef arg_seat{};
    SimPackRuleRef arg_out{};
    SimPackRuleRef arg_pair{};
    SimPackRuleRef seat_areas{};
    SimPackRuleRef seat_end{};
    uint32_t areas_a{};
    uint32_t areas_b{};
    SimPackRuleRef pair_first{};
    SimPackRuleRef pair_first_end{};
    SimPackRuleRef pair_second{};
    SimPackRuleRef pair_second_end{};
    int32_t in_cond_code{};
    uint32_t in_cond_x{};
    uint32_t in_cond_y{};
    int32_t in_cond_code_b{};
    uint32_t in_cond_x_b{};
    uint32_t in_cond_y_b{};
    int32_t in_act_code{};
    uint32_t in_act_x{};
    uint32_t in_act_y{};
    int32_t in_act_code_b{};
    uint32_t in_act_x_b{};
    uint32_t in_act_y_b{};
    SimPackRuleRef result{};
    /// Index into sim_pack_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sim_pack_rule_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SimPackRuleCase sim_pack_rule_cases[] = {
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 0},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     0,
     27,
     0,
     4},
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 324},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 324},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     27,
     36,
     4,
     10},
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 648},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 648},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     63,
     45,
     14,
     16},
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 324},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     108,
     30,
     30,
     7},
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 324},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 0},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     138,
     33,
     37,
     7},
    {{sim_pack_rule_seat, 0},
     {sim_pack_rule_out, 0},
     {sim_pack_rule_pair, 0},
     {sim_pack_rule_areas, 0},
     {sim_pack_rule_areas, 544},
     28225u,
     24914u,
     {sim_pack_rule_in_cond, 0},
     {sim_pack_rule_in_cond, 2592},
     {sim_pack_rule_in_act, 0},
     {sim_pack_rule_in_act, 2592},
     3,
     3224621u,
     12857u,
     4,
     12598u,
     14389u,
     0,
     53u,
     3290931u,
     1,
     55u,
     12589u,
     {sim_pack_rule_out, 0},
     171,
     45,
     44,
     36},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimPackRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SimPackRuleChange sim_pack_rule_changes[] = {
    {sim_pack_rule_out, 0, 0x01},         {sim_pack_rule_out, 1, 0x38},
    {sim_pack_rule_out, 5, 0x00},         {sim_pack_rule_out, 6, 0x2d},
    {sim_pack_rule_out, 7, 0x00},         {sim_pack_rule_out, 8, 0x38},
    {sim_pack_rule_out, 9, 0x00},         {sim_pack_rule_out, 10, 0x2d},
    {sim_pack_rule_out, 11, 0x00},        {sim_pack_rule_out, 12, 0x38},
    {sim_pack_rule_out, 13, 0x00},        {sim_pack_rule_out, 14, 0x2d},
    {sim_pack_rule_out, 15, 0x00},        {sim_pack_rule_out, 16, 0x38},
    {sim_pack_rule_out, 17, 0x38},        {sim_pack_rule_out, 21, 0x00},
    {sim_pack_rule_out, 22, 0x2e},        {sim_pack_rule_out, 23, 0x00},
    {sim_pack_rule_out, 24, 0x38},        {sim_pack_rule_out, 25, 0x00},
    {sim_pack_rule_out, 26, 0x2e},        {sim_pack_rule_out, 27, 0x00},
    {sim_pack_rule_out, 28, 0x38},        {sim_pack_rule_out, 29, 0x00},
    {sim_pack_rule_out, 30, 0x2e},        {sim_pack_rule_out, 31, 0x00},
    {sim_pack_rule_out, 32, 0x38},        {sim_pack_rule_out, 0, 0x01},
    {sim_pack_rule_out, 1, 0x38},         {sim_pack_rule_out, 5, 0x00},
    {sim_pack_rule_out, 6, 0x2d},         {sim_pack_rule_out, 7, 0x00},
    {sim_pack_rule_out, 8, 0x38},         {sim_pack_rule_out, 9, 0x13},
    {sim_pack_rule_out, 10, 0x2d},        {sim_pack_rule_out, 11, 0x00},
    {sim_pack_rule_out, 12, 0x38},        {sim_pack_rule_out, 13, 0x13},
    {sim_pack_rule_out, 14, 0x2d},        {sim_pack_rule_out, 15, 0x00},
    {sim_pack_rule_out, 16, 0x38},        {sim_pack_rule_out, 17, 0x38},
    {sim_pack_rule_out, 21, 0x00},        {sim_pack_rule_out, 22, 0x2e},
    {sim_pack_rule_out, 23, 0x00},        {sim_pack_rule_out, 24, 0x38},
    {sim_pack_rule_out, 25, 0x57},        {sim_pack_rule_out, 26, 0x2e},
    {sim_pack_rule_out, 27, 0x00},        {sim_pack_rule_out, 28, 0x38},
    {sim_pack_rule_out, 29, 0x57},        {sim_pack_rule_out, 30, 0x2e},
    {sim_pack_rule_out, 31, 0x00},        {sim_pack_rule_out, 32, 0x38},
    {sim_pack_rule_conditions, 0, 0x03},  {sim_pack_rule_conditions, 4, 0xd7},
    {sim_pack_rule_conditions, 5, 0xff},  {sim_pack_rule_conditions, 6, 0xff},
    {sim_pack_rule_conditions, 7, 0xff},  {sim_pack_rule_conditions, 8, 0x5c},
    {sim_pack_rule_actions, 4, 0x05},     {sim_pack_rule_actions, 8, 0x74},
    {sim_pack_rule_actions, 9, 0x01},     {sim_pack_rule_out, 0, 0x01},
    {sim_pack_rule_out, 1, 0x38},         {sim_pack_rule_out, 5, 0x00},
    {sim_pack_rule_out, 6, 0x2d},         {sim_pack_rule_out, 7, 0x00},
    {sim_pack_rule_out, 8, 0x38},         {sim_pack_rule_out, 9, 0x26},
    {sim_pack_rule_out, 10, 0x2d},        {sim_pack_rule_out, 11, 0x00},
    {sim_pack_rule_out, 12, 0x38},        {sim_pack_rule_out, 13, 0x26},
    {sim_pack_rule_out, 14, 0x2d},        {sim_pack_rule_out, 15, 0x00},
    {sim_pack_rule_out, 16, 0x38},        {sim_pack_rule_out, 17, 0x38},
    {sim_pack_rule_out, 21, 0x00},        {sim_pack_rule_out, 22, 0x2e},
    {sim_pack_rule_out, 23, 0x00},        {sim_pack_rule_out, 24, 0x38},
    {sim_pack_rule_out, 25, 0xae},        {sim_pack_rule_out, 26, 0x2e},
    {sim_pack_rule_out, 27, 0x00},        {sim_pack_rule_out, 28, 0x38},
    {sim_pack_rule_out, 29, 0xae},        {sim_pack_rule_out, 30, 0x2e},
    {sim_pack_rule_out, 31, 0x00},        {sim_pack_rule_out, 32, 0x38},
    {sim_pack_rule_conditions, 0, 0x03},  {sim_pack_rule_conditions, 4, 0xd7},
    {sim_pack_rule_conditions, 5, 0xff},  {sim_pack_rule_conditions, 6, 0xff},
    {sim_pack_rule_conditions, 7, 0xff},  {sim_pack_rule_conditions, 8, 0x5c},
    {sim_pack_rule_conditions, 19, 0x04}, {sim_pack_rule_conditions, 23, 0x3d},
    {sim_pack_rule_conditions, 27, 0x3a}, {sim_pack_rule_actions, 4, 0x05},
    {sim_pack_rule_actions, 8, 0x74},     {sim_pack_rule_actions, 9, 0x01},
    {sim_pack_rule_actions, 87, 0x01},    {sim_pack_rule_actions, 91, 0x07},
    {sim_pack_rule_actions, 95, 0xff},    {sim_pack_rule_actions, 96, 0xff},
    {sim_pack_rule_actions, 97, 0xff},    {sim_pack_rule_actions, 98, 0xff},
    {sim_pack_rule_out, 0, 0x01},         {sim_pack_rule_out, 1, 0x38},
    {sim_pack_rule_out, 5, 0x00},         {sim_pack_rule_out, 6, 0x2d},
    {sim_pack_rule_out, 7, 0x00},         {sim_pack_rule_out, 8, 0x38},
    {sim_pack_rule_out, 9, 0x00},         {sim_pack_rule_out, 10, 0x2d},
    {sim_pack_rule_out, 11, 0x00},        {sim_pack_rule_out, 12, 0x38},
    {sim_pack_rule_out, 13, 0x00},        {sim_pack_rule_out, 14, 0x2d},
    {sim_pack_rule_out, 15, 0x00},        {sim_pack_rule_out, 16, 0x38},
    {sim_pack_rule_out, 17, 0x38},        {sim_pack_rule_out, 21, 0x00},
    {sim_pack_rule_out, 22, 0x2e},        {sim_pack_rule_out, 23, 0x00},
    {sim_pack_rule_out, 24, 0x38},        {sim_pack_rule_out, 25, 0x57},
    {sim_pack_rule_out, 26, 0x2e},        {sim_pack_rule_out, 27, 0x00},
    {sim_pack_rule_out, 28, 0x38},        {sim_pack_rule_out, 29, 0x57},
    {sim_pack_rule_out, 30, 0x2e},        {sim_pack_rule_out, 31, 0x00},
    {sim_pack_rule_out, 32, 0x38},        {sim_pack_rule_actions, 4, 0x05},
    {sim_pack_rule_actions, 8, 0x74},     {sim_pack_rule_actions, 9, 0x01},
    {sim_pack_rule_out, 0, 0x01},         {sim_pack_rule_out, 1, 0x38},
    {sim_pack_rule_out, 5, 0x00},         {sim_pack_rule_out, 6, 0x2d},
    {sim_pack_rule_out, 7, 0x00},         {sim_pack_rule_out, 8, 0x38},
    {sim_pack_rule_out, 9, 0x13},         {sim_pack_rule_out, 10, 0x2d},
    {sim_pack_rule_out, 11, 0x00},        {sim_pack_rule_out, 12, 0x38},
    {sim_pack_rule_out, 13, 0x13},        {sim_pack_rule_out, 14, 0x2d},
    {sim_pack_rule_out, 15, 0x00},        {sim_pack_rule_out, 16, 0x38},
    {sim_pack_rule_out, 17, 0x38},        {sim_pack_rule_out, 21, 0x00},
    {sim_pack_rule_out, 22, 0x2e},        {sim_pack_rule_out, 23, 0x00},
    {sim_pack_rule_out, 24, 0x38},        {sim_pack_rule_out, 25, 0x00},
    {sim_pack_rule_out, 26, 0x2e},        {sim_pack_rule_out, 27, 0x00},
    {sim_pack_rule_out, 28, 0x38},        {sim_pack_rule_out, 29, 0x00},
    {sim_pack_rule_out, 30, 0x2e},        {sim_pack_rule_out, 31, 0x00},
    {sim_pack_rule_out, 32, 0x38},        {sim_pack_rule_conditions, 0, 0x03},
    {sim_pack_rule_conditions, 4, 0xd7},  {sim_pack_rule_conditions, 5, 0xff},
    {sim_pack_rule_conditions, 6, 0xff},  {sim_pack_rule_conditions, 7, 0xff},
    {sim_pack_rule_conditions, 8, 0x5c},  {sim_pack_rule_out, 0, 0x01},
    {sim_pack_rule_out, 1, 0x38},         {sim_pack_rule_out, 5, 0x00},
    {sim_pack_rule_out, 6, 0x2d},         {sim_pack_rule_out, 7, 0x00},
    {sim_pack_rule_out, 8, 0x38},         {sim_pack_rule_out, 9, 0x98},
    {sim_pack_rule_out, 10, 0x2d},        {sim_pack_rule_out, 11, 0x00},
    {sim_pack_rule_out, 12, 0x38},        {sim_pack_rule_out, 13, 0x98},
    {sim_pack_rule_out, 14, 0x2d},        {sim_pack_rule_out, 15, 0x00},
    {sim_pack_rule_out, 16, 0x38},        {sim_pack_rule_out, 17, 0x38},
    {sim_pack_rule_out, 21, 0x00},        {sim_pack_rule_out, 22, 0x2e},
    {sim_pack_rule_out, 23, 0x00},        {sim_pack_rule_out, 24, 0x38},
    {sim_pack_rule_out, 25, 0xb8},        {sim_pack_rule_out, 26, 0x30},
    {sim_pack_rule_out, 27, 0x00},        {sim_pack_rule_out, 28, 0x38},
    {sim_pack_rule_out, 29, 0xb8},        {sim_pack_rule_out, 30, 0x30},
    {sim_pack_rule_out, 31, 0x00},        {sim_pack_rule_out, 32, 0x38},
    {sim_pack_rule_conditions, 0, 0x03},  {sim_pack_rule_conditions, 4, 0xd7},
    {sim_pack_rule_conditions, 5, 0xff},  {sim_pack_rule_conditions, 6, 0xff},
    {sim_pack_rule_conditions, 7, 0xff},  {sim_pack_rule_conditions, 8, 0x5c},
    {sim_pack_rule_conditions, 19, 0x04}, {sim_pack_rule_conditions, 23, 0x3d},
    {sim_pack_rule_conditions, 27, 0x3a}, {sim_pack_rule_actions, 4, 0x05},
    {sim_pack_rule_actions, 8, 0x74},     {sim_pack_rule_actions, 9, 0x01},
    {sim_pack_rule_actions, 87, 0x01},    {sim_pack_rule_actions, 91, 0x07},
    {sim_pack_rule_actions, 95, 0xff},    {sim_pack_rule_actions, 96, 0xff},
    {sim_pack_rule_actions, 97, 0xff},    {sim_pack_rule_actions, 98, 0xff},
};

enum SimPackRuleCalled : uint8_t {
    sim_pack_rule_calls_allocate,
    sim_pack_rule_calls_release,
    sim_pack_rule_calls_pack_condition,
    sim_pack_rule_calls_pack_action
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimPackRuleCall {
    SimPackRuleCalled called{};
    uint8_t argument_count{};
    SimPackRuleRef arguments[3]{};
    SimPackRuleRef result{};
};

inline constexpr SimPackRuleCall sim_pack_rule_calls[] = {
    {sim_pack_rule_calls_allocate, 1, {{-1, 0}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 0}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 0}},
     {sim_pack_rule_decoded, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_temp0, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 0}},
     {sim_pack_rule_decoded, 38}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_temp1, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp0, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 0}},
     {sim_pack_rule_decoded, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_temp0, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 324}},
     {sim_pack_rule_decoded, 19}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 38}}, {sim_pack_rule_temp1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp0, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 0}},
     {sim_pack_rule_decoded, 38}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_temp2, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 324}},
     {sim_pack_rule_decoded, 125}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 174}}, {sim_pack_rule_temp3, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp2, 0}}, {-1, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 38}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 174}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp3, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 0}},
     {sim_pack_rule_decoded, 38}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_temp0, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 0}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp0, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 0}},
     {sim_pack_rule_decoded, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_temp0, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 0}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp0, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 0}},
     {sim_pack_rule_decoded, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 19}}, {sim_pack_rule_temp0, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 324}},
     {sim_pack_rule_decoded, 19}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 38}}, {sim_pack_rule_temp1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp0, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 648}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 76}}, {sim_pack_rule_temp2, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 972}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 1296}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 152}}, {sim_pack_rule_temp3, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp2, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 1620}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 1944}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_condition,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_cond, 2268}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 0}},
     {sim_pack_rule_decoded, 38}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 87}}, {sim_pack_rule_temp4, 0}},
    {sim_pack_rule_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 324}},
     {sim_pack_rule_decoded, 125}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 174}}, {sim_pack_rule_temp5, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp4, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 648}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 348}}, {sim_pack_rule_temp6, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp5, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 972}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 1296}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 696}}, {sim_pack_rule_temp7, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp6, 0}}, {-1, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 1620}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 1944}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_pack_action,
     3,
     {{sim_pack_rule_seat, 0}, {-2, 0}, {sim_pack_rule_in_act, 2268}},
     {sim_pack_rule_zero, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 152}}, {sim_pack_rule_conditions, 0}},
    {sim_pack_rule_calls_allocate, 1, {{-1, 696}}, {sim_pack_rule_actions, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp7, 0}}, {-1, 0}},
    {sim_pack_rule_calls_release, 1, {{sim_pack_rule_temp3, 0}}, {-1, 0}},
};
// End of reference cases khvqjjsyzr.

/// Checks a lookup against every byte of the point, including misses.
void test_marker_points() {
    for (const auto& c : sim_marker_point_cases) {
        const ScenarioMarker markers[] = {
            {c.markers_kind, c.markers_id, c.markers_x, c.markers_z},
            {c.markers_kind_b, c.markers_id_b, c.markers_x_b, c.markers_z_b},
            {c.markers_kind_c, c.markers_id_c, c.markers_x_c, c.markers_z_c}
        };
        std::array<uint8_t, 12> expected{};
        expected.fill(0xa5);
        auto point = std::bit_cast<map::CellPoint>(expected);
        const auto count = c.schema_count > 0 ? static_cast<std::size_t>(c.schema_count) : 0U;
        OA_CHECK(sim_marker_point({markers, count}, point, c.slot) == c.result);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = sim_marker_point_changes[c.first_change + i];
            OA_CHECK(change.buffer == sim_marker_point_result_point);
            expected[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&point, expected.data(), expected.size()) == 0);
    }
}

/// Builds the seat's two named regions.
template <class Case>
void fill_rule_areas(map::AreaLoadRecord& seat, const Case& c) {
    seat.area_count = static_cast<int32_t>((c.seat_end.offset - c.seat_areas.offset) / 272);
    std::memcpy(seat.areas[0].name, &c.areas_a, 4);
    std::memcpy(seat.areas[1].name, &c.areas_b, 4);
}

/// Builds a typed clause with two short text slots.
map::AreaEntry rule_clause(int32_t opcode, uint32_t first, uint32_t second) {
    map::AreaEntry entry{};
    entry.head = opcode;
    std::memcpy(entry.parts[0], &first, 4);
    std::memcpy(entry.parts[1], &second, 4);
    return entry;
}

struct RuleTypeLookup {
    const SimPackConditionCase* sample{};
    uint32_t count{};
};

/// Checks which name the condition resolves and returns its unit word.
uint32_t resolve_rule_type(void* context, const char* name) {
    auto& lookup = *static_cast<RuleTypeLookup*>(context);
    const auto& c = *lookup.sample;
    OA_CHECK(lookup.count < c.call_count);
    if (lookup.count >= c.call_count) {
        return 0;
    }
    const auto& call = sim_pack_condition_calls[c.first_call + lookup.count++];
    OA_CHECK(call.called == sim_pack_condition_calls_unit_type);
    OA_CHECK(call.arguments[0].buffer == sim_pack_condition_clause);
    OA_CHECK(call.arguments[0].offset == 4 || call.arguments[0].offset == 68);
    const auto expected = call.arguments[0].offset == 4 ? c.clause_first : c.clause_second;
    OA_CHECK(std::memcmp(name, &expected, 4) == 0);
    return static_cast<uint32_t>(call.result.offset);
}

/// Checks every condition opcode, including a wrapped decimal and a missing type.
void test_condition_slots() {
    for (const auto& c : sim_pack_condition_cases) {
        map::AreaLoadRecord seat{};
        fill_rule_areas(seat, c);
        auto entry = rule_clause(c.clause_opcode, c.clause_first, c.clause_second);
        std::memcpy(entry.parts[0] + 4, &c.clause_more, 4);
        std::memcpy(entry.parts[0] + 8, &c.clause_end, 4);
        std::memcpy(entry.parts[2], &c.clause_third, 4);
        RuleTypeLookup lookup{&c};
        map::AreaHooks hooks{};
        hooks.context = &lookup;
        hooks.find_unit_type = resolve_rule_type;
        const auto condition = sim_pack_condition(seat, entry, hooks);
        OA_CHECK(lookup.count == c.call_count);
        std::array<uint8_t, 19> expected{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = sim_pack_condition_changes[c.first_change + i];
            OA_CHECK(change.buffer == sim_pack_condition_condition);
            expected[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&condition, expected.data(), expected.size()) == 0);
    }
}

/// Checks the actions supplied to the two-list cases.
void test_rule_action_inputs() {
    for (const auto& c : action_inputs_cases) {
        map::AreaLoadRecord seat{};
        fill_rule_areas(seat, c);
        const auto entry = rule_clause(c.clause_opcode, c.clause_first, c.clause_second);
        map::TypedField field{};
        map::decode_typed_fields(
            seat.areas, seat.area_count, field, std::bit_cast<map::TypedInput>(entry), {}
        );
        std::array<uint8_t, 87> expected{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = action_inputs_changes[c.first_change + i];
            OA_CHECK(change.buffer == action_inputs_action);
            expected[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&field, expected.data(), expected.size()) == 0);
    }
}

/// Checks the order and input positions of both lists against the stored output.
void check_rule_ranges(const SimPackRuleCase& c, const map::PackedPair& pair) {
    int32_t conditions = 0;
    int32_t actions = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = sim_pack_rule_calls[c.first_call + i];
        switch (call.called) {
        case sim_pack_rule_calls_pack_condition:
            OA_CHECK(actions == 0);
            OA_CHECK(call.arguments[2].buffer == sim_pack_rule_in_cond);
            OA_CHECK(call.arguments[2].offset == conditions * 324);
            ++conditions;
            break;
        case sim_pack_rule_calls_pack_action:
            OA_CHECK(call.arguments[2].buffer == sim_pack_rule_in_act);
            OA_CHECK(call.arguments[2].offset == actions * 324);
            ++actions;
            break;
        case sim_pack_rule_calls_allocate:
            if (call.result.buffer == sim_pack_rule_conditions) {
                OA_CHECK(pair.rule_end - pair.rule_begin == call.arguments[0].offset);
            } else if (call.result.buffer == sim_pack_rule_actions) {
                OA_CHECK(pair.field_end - pair.field_begin == call.arguments[0].offset);
            }
            break;
        case sim_pack_rule_calls_release:
            break;
        }
    }
    OA_CHECK(pair.rule_end - pair.rule_begin == conditions * 19);
    OA_CHECK(pair.field_end - pair.field_begin == actions * 87);
}

/// Checks the full pair, all list storage and both remaining spans.
void test_rule_packing() {
    test_marker_points();
    test_condition_slots();
    test_rule_action_inputs();
    for (const auto& c : sim_pack_rule_cases) {
        map::AreaLoadRecord seat{};
        fill_rule_areas(seat, c);
        map::KeptPair input{};
        input.first_count =
            static_cast<int32_t>((c.pair_first_end.offset - c.pair_first.offset) / 324);
        input.second_count =
            static_cast<int32_t>((c.pair_second_end.offset - c.pair_second.offset) / 324);
        input.first[0] = rule_clause(c.in_cond_code, c.in_cond_x, c.in_cond_y);
        input.first[1] = rule_clause(c.in_cond_code_b, c.in_cond_x_b, c.in_cond_y_b);
        input.second[0] = rule_clause(c.in_act_code, c.in_act_x, c.in_act_y);
        input.second[1] = rule_clause(c.in_act_code_b, c.in_act_x_b, c.in_act_y_b);
        std::array<map::PackedRule, 8> conditions{};
        std::array<map::TypedField, 8> actions{};
        // Logical starts of the case's condition, action and input buffers.
        RulePackingStore store{
            &seat, {}, conditions, actions, 0x38002d00u, 0x38002e00u, 0x38001600u
        };
        std::array<uint8_t, 33> expected{};
        expected.fill(0x55);
        auto pair = std::bit_cast<map::PackedPair>(expected);
        sim_pack_rule(&store, &pair, &input);
        std::array<uint8_t, 152> expected_conditions{};
        std::array<uint8_t, 696> expected_actions{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = sim_pack_rule_changes[c.first_change + i];
            switch (change.buffer) {
            case sim_pack_rule_out:
                expected[change.offset] = change.value;
                break;
            case sim_pack_rule_conditions:
                expected_conditions[change.offset] = change.value;
                break;
            case sim_pack_rule_actions:
                expected_actions[change.offset] = change.value;
                break;
            default:
                OA_CHECK(false);
                break;
            }
        }
        OA_CHECK(std::memcmp(&pair, expected.data(), expected.size()) == 0);
        OA_CHECK(
            std::memcmp(
                conditions.data(), expected_conditions.data(), expected_conditions.size()
            ) == 0
        );
        OA_CHECK(
            std::memcmp(actions.data(), expected_actions.data(), expected_actions.size()) == 0
        );
        OA_CHECK(store.conditions.size() == static_cast<std::size_t>(8 - input.first_count));
        OA_CHECK(store.actions.size() == static_cast<std::size_t>(8 - input.second_count));
        check_rule_ranges(c, pair);
    }
}

// Reference cases, generated: set vmntqywnnn, 16 cases. Do not edit by hand.
enum StartScenarioBuffer : int8_t {
    start_scenario_cart,
    start_scenario_game,
    start_scenario_info,
    start_scenario_schema,
    start_scenario_marker,
    start_scenario_types,
    start_scenario_list,
    start_scenario_row,
    start_scenario_unit,
    start_scenario_defs,
    start_scenario_settings,
    start_scenario_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartScenarioRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartScenarioCase {
    const char* name{};
    StartScenarioRef owner{};
    uint8_t cart_starting{};
    StartScenarioRef cart_list{};
    StartScenarioRef cart_begin{};
    StartScenarioRef cart_end{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_local{};
    int32_t game_occupied0{};
    uint32_t game_seat0{};
    int32_t game_occupied1{};
    uint32_t game_seat1{};
    int32_t game_occupied2{};
    uint32_t game_seat2{};
    int32_t game_occupied3{};
    uint32_t game_seat3{};
    int32_t game_occupied4{};
    uint32_t game_seat4{};
    int32_t game_occupied5{};
    uint32_t game_seat5{};
    int32_t game_occupied9{};
    uint32_t game_seat9{};
    int32_t game_occupied10{};
    uint32_t game_seat10{};
    int32_t game_pixels_x{};
    int32_t game_pixels_z{};
    StartScenarioRef game_defs{};
    StartScenarioRef game_mission{};
    StartScenarioRef game_info0{};
    StartScenarioRef game_info1{};
    StartScenarioRef game_info2{};
    StartScenarioRef game_info3{};
    StartScenarioRef game_info4{};
    StartScenarioRef game_info5{};
    StartScenarioRef game_info9{};
    StartScenarioRef game_info10{};
    uint8_t info_flags0{};
    uint8_t info_flags1{};
    uint8_t info_flags2{};
    uint8_t info_flags3{};
    uint8_t info_flags4{};
    uint8_t info_flags5{};
    uint8_t info_flags9{};
    uint8_t info_reserve_flags{};
    int32_t schema_kind{};
    StartScenarioRef schema_points{};
    int32_t schema_count{};
    int32_t marker_id{};
    int16_t marker_x{};
    int16_t marker_z{};
    uint16_t types_first{};
    uint16_t types_last{};
    StartScenarioRef list_begin{};
    StartScenarioRef list_end{};
    StartScenarioRef list_capacity{};
    int32_t row_health{};
    int32_t row_armor{};
    int32_t row_attack{};
    int32_t row_level{};
    int32_t row_seat{};
    int32_t row_x{};
    int32_t row_y{};
    int32_t row_z{};
    uint8_t row_title{};
    StartScenarioRef unit_def{};
    /// Bit pattern.
    uint32_t unit_armor{};
    /// Bit pattern.
    uint32_t unit_attack{};
    int16_t unit_health{};
    uint32_t defs_maximum{};
    uint32_t defs_step{};
    uint8_t settings_los{};
    uint8_t settings_map{};
    StartScenarioRef match_settings{};
    StartScenarioRef game_ref{};
    StartScenarioRef match_ref{};
    uint8_t enabled{};
    int32_t preferred{};
    uint32_t seed{};
    bool enabled_written{};
    uint8_t enabled_after{};
    bool preferred_written{};
    int32_t preferred_after{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into start_scenario_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_scenario_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartScenarioCase start_scenario_cases[] = {
    {"campaign",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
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
    {"disabled",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     0u,
     2,
     131u,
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
    {"names and scale",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     24,
     0,
     12},
    {"no name and clamped",
     {start_scenario_cart, 0},
     0u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     103,
     122,
     -4,
     4,
     65536,
     196608,
     393216,
     0u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     710,
     30u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     24,
     25,
     12,
     11},
    {"negative health and missing marker",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     3,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     -22,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     true,
     497035620u,
     49,
     24,
     23,
     12},
    {"placement failed",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     73,
     14,
     35,
     11},
    {"swapped seats",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     458753u,
     1,
     590083u,
     1,
     524802u,
     1,
     66308u,
     1,
     133635u,
     1,
     525571u,
     1,
     133377u,
     1,
     133633u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2,
     {start_scenario_marker, 0},
     1,
     3,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     0,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     true,
     1468134516u,
     87,
     29,
     46,
     19},
    {"open local",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     196609u,
     0,
     0u,
     1,
     459266u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1,
     67841u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     2,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     1,
     131u,
     false,
     0,
     false,
     0,
     true,
     178600378u,
     116,
     29,
     65,
     16},
    {"no players",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     145,
     12,
     81,
     4},
    {"high maximum",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     155,
     2147483647,
     (-2147483647 - 1),
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     30001,
     4294967295u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     157,
     25,
     85,
     12},
    {"special seat",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     131073u,
     0,
     0u,
     1,
     264963u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1,
     461314u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     0,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     0,
     131u,
     false,
     0,
     false,
     0,
     true,
     178600378u,
     182,
     26,
     97,
     15},
    {"full seat number",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     260,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     208,
     14,
     112,
     8},
    {"fractional health",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     100,
     -52,
     175,
     3,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     99,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     222,
     21,
     120,
     12},
    {"no local placement",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1,
     264450u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     243,
     24,
     132,
     11},
    {"negative initial health",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     262145u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3,
     {start_scenario_marker, 0},
     1,
     4,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     150,
     -30,
     132,
     2,
     4,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     -1,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     267,
     25,
     143,
     12},
    {"seat after the playing seats",
     {start_scenario_cart, 0},
     1u,
     {start_scenario_list, 0},
     {start_scenario_types, 0},
     {start_scenario_types, 100},
     713,
     -415,
     0u,
     1,
     458753u,
     1,
     590083u,
     1,
     524802u,
     1,
     66308u,
     1,
     133635u,
     1,
     525571u,
     1,
     133377u,
     1,
     591873u,
     1300,
     507,
     {start_scenario_defs, 0},
     {start_scenario_schema, 0},
     {start_scenario_info, 0},
     {start_scenario_info, 156},
     {start_scenario_info, 312},
     {start_scenario_info, 468},
     {start_scenario_info, 624},
     {start_scenario_info, 780},
     {start_scenario_info, 1404},
     {start_scenario_info, 1560},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2,
     {start_scenario_marker, 0},
     1,
     3,
     -55,
     450,
     3u,
     5u,
     {start_scenario_row, 0},
     {start_scenario_row, 320},
     {start_scenario_row, 320},
     174,
     -30,
     132,
     2,
     0,
     65536,
     196608,
     393216,
     82u,
     {start_scenario_defs, 676},
     0x3f400000u,
     0x3fd00000u,
     57,
     999u,
     17u,
     1u,
     2u,
     {start_scenario_settings, 0},
     {start_scenario_game, 0},
     {start_scenario_match, 0},
     1u,
     2,
     131u,
     false,
     0,
     false,
     0,
     true,
     1468134516u,
     292,
     29,
     155,
     19},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartScenarioChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartScenarioChange start_scenario_changes[] = {
    {start_scenario_cart, 261, 0x00},    {start_scenario_types, 32, 0x01},
    {start_scenario_types, 82, 0x01},    {start_scenario_list, 5, 0x00},
    {start_scenario_list, 6, 0x00},      {start_scenario_list, 7, 0x00},
    {start_scenario_list, 8, 0x00},      {start_scenario_list, 9, 0x00},
    {start_scenario_list, 10, 0x00},     {start_scenario_list, 11, 0x00},
    {start_scenario_list, 12, 0x00},     {start_scenario_list, 13, 0x00},
    {start_scenario_list, 14, 0x00},     {start_scenario_list, 15, 0x00},
    {start_scenario_unit, 232, 0xae},    {start_scenario_unit, 233, 0x47},
    {start_scenario_unit, 234, 0x09},    {start_scenario_unit, 235, 0x40},
    {start_scenario_unit, 236, 0x66},    {start_scenario_unit, 237, 0x66},
    {start_scenario_unit, 238, 0x66},    {start_scenario_unit, 239, 0xbe},
    {start_scenario_unit, 240, 0x2a},    {start_scenario_unit, 268, 0x63},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0x8f},
    {start_scenario_unit, 233, 0xc2},    {start_scenario_unit, 234, 0xfd},
    {start_scenario_unit, 236, 0x8f},    {start_scenario_unit, 237, 0xc2},
    {start_scenario_unit, 238, 0x45},    {start_scenario_unit, 240, 0xc5},
    {start_scenario_unit, 241, 0xff},    {start_scenario_unit, 242, 0xff},
    {start_scenario_unit, 243, 0xff},    {start_scenario_unit, 268, 0x1e},
    {start_scenario_unit, 269, 0x00},    {start_scenario_cart, 261, 0x00},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xae},
    {start_scenario_unit, 233, 0x47},    {start_scenario_unit, 234, 0x09},
    {start_scenario_unit, 235, 0x40},    {start_scenario_unit, 236, 0x66},
    {start_scenario_unit, 237, 0x66},    {start_scenario_unit, 238, 0x66},
    {start_scenario_unit, 239, 0xbe},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0x00},    {start_scenario_cart, 261, 0x00},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_cart, 261, 0x00},
    {start_scenario_game, 9456, 0x02},   {start_scenario_game, 9728, 0x01},
    {start_scenario_game, 10000, 0x00},  {start_scenario_game, 10816, 0x03},
    {start_scenario_game, 11904, 0x04},  {start_scenario_types, 32, 0x01},
    {start_scenario_types, 82, 0x01},    {start_scenario_list, 5, 0x00},
    {start_scenario_list, 6, 0x00},      {start_scenario_list, 7, 0x00},
    {start_scenario_list, 8, 0x00},      {start_scenario_list, 9, 0x00},
    {start_scenario_list, 10, 0x00},     {start_scenario_list, 11, 0x00},
    {start_scenario_list, 12, 0x00},     {start_scenario_list, 13, 0x00},
    {start_scenario_list, 14, 0x00},     {start_scenario_list, 15, 0x00},
    {start_scenario_unit, 232, 0xae},    {start_scenario_unit, 233, 0x47},
    {start_scenario_unit, 234, 0x09},    {start_scenario_unit, 235, 0x40},
    {start_scenario_unit, 236, 0x66},    {start_scenario_unit, 237, 0x66},
    {start_scenario_unit, 238, 0x66},    {start_scenario_unit, 239, 0xbe},
    {start_scenario_unit, 240, 0x2a},    {start_scenario_unit, 268, 0x63},
    {start_scenario_cart, 261, 0x00},    {start_scenario_game, 9456, 0x01},
    {start_scenario_game, 10000, 0x00},  {start_scenario_game, 11904, 0x02},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xae},
    {start_scenario_unit, 233, 0x47},    {start_scenario_unit, 234, 0x09},
    {start_scenario_unit, 235, 0x40},    {start_scenario_unit, 236, 0x66},
    {start_scenario_unit, 237, 0x66},    {start_scenario_unit, 238, 0x66},
    {start_scenario_unit, 239, 0xbe},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0x63},    {start_scenario_settings, 21, 0x00},
    {start_scenario_settings, 22, 0x00}, {start_scenario_cart, 261, 0x00},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_cart, 261, 0x00},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xb8},
    {start_scenario_unit, 233, 0x1e},    {start_scenario_unit, 234, 0x05},
    {start_scenario_unit, 235, 0xcc},    {start_scenario_unit, 236, 0x8f},
    {start_scenario_unit, 237, 0xc2},    {start_scenario_unit, 238, 0x75},
    {start_scenario_unit, 239, 0x4b},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0xa5},    {start_scenario_unit, 269, 0xb5},
    {start_scenario_cart, 261, 0x00},    {start_scenario_game, 9456, 0x00},
    {start_scenario_game, 10000, 0x01},  {start_scenario_types, 32, 0x01},
    {start_scenario_types, 82, 0x01},    {start_scenario_list, 5, 0x00},
    {start_scenario_list, 6, 0x00},      {start_scenario_list, 7, 0x00},
    {start_scenario_list, 8, 0x00},      {start_scenario_list, 9, 0x00},
    {start_scenario_list, 10, 0x00},     {start_scenario_list, 11, 0x00},
    {start_scenario_list, 12, 0x00},     {start_scenario_list, 13, 0x00},
    {start_scenario_list, 14, 0x00},     {start_scenario_list, 15, 0x00},
    {start_scenario_unit, 232, 0xae},    {start_scenario_unit, 233, 0x47},
    {start_scenario_unit, 234, 0x09},    {start_scenario_unit, 235, 0x40},
    {start_scenario_unit, 236, 0x66},    {start_scenario_unit, 237, 0x66},
    {start_scenario_unit, 238, 0x66},    {start_scenario_unit, 239, 0xbe},
    {start_scenario_unit, 240, 0x2a},    {start_scenario_unit, 268, 0x63},
    {start_scenario_cart, 261, 0x00},    {start_scenario_types, 32, 0x01},
    {start_scenario_types, 82, 0x01},    {start_scenario_list, 5, 0x00},
    {start_scenario_list, 6, 0x00},      {start_scenario_list, 7, 0x00},
    {start_scenario_list, 8, 0x00},      {start_scenario_list, 9, 0x00},
    {start_scenario_list, 10, 0x00},     {start_scenario_list, 11, 0x00},
    {start_scenario_list, 12, 0x00},     {start_scenario_list, 13, 0x00},
    {start_scenario_list, 14, 0x00},     {start_scenario_list, 15, 0x00},
    {start_scenario_cart, 261, 0x00},    {start_scenario_types, 32, 0x01},
    {start_scenario_types, 82, 0x01},    {start_scenario_list, 5, 0x00},
    {start_scenario_list, 6, 0x00},      {start_scenario_list, 7, 0x00},
    {start_scenario_list, 8, 0x00},      {start_scenario_list, 9, 0x00},
    {start_scenario_list, 10, 0x00},     {start_scenario_list, 11, 0x00},
    {start_scenario_list, 12, 0x00},     {start_scenario_list, 13, 0x00},
    {start_scenario_list, 14, 0x00},     {start_scenario_list, 15, 0x00},
    {start_scenario_unit, 234, 0x36},    {start_scenario_unit, 235, 0x40},
    {start_scenario_unit, 236, 0x14},    {start_scenario_unit, 237, 0xae},
    {start_scenario_unit, 238, 0xc7},    {start_scenario_unit, 239, 0xbe},
    {start_scenario_unit, 240, 0x3b},    {start_scenario_cart, 261, 0x00},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xae},
    {start_scenario_unit, 233, 0x47},    {start_scenario_unit, 234, 0x09},
    {start_scenario_unit, 235, 0x40},    {start_scenario_unit, 236, 0x66},
    {start_scenario_unit, 237, 0x66},    {start_scenario_unit, 238, 0x66},
    {start_scenario_unit, 239, 0xbe},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0x63},    {start_scenario_cart, 261, 0x00},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xae},
    {start_scenario_unit, 233, 0x47},    {start_scenario_unit, 234, 0x09},
    {start_scenario_unit, 235, 0x40},    {start_scenario_unit, 236, 0x66},
    {start_scenario_unit, 237, 0x66},    {start_scenario_unit, 238, 0x66},
    {start_scenario_unit, 239, 0xbe},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0x00},    {start_scenario_unit, 269, 0x00},
    {start_scenario_cart, 261, 0x00},    {start_scenario_game, 9456, 0x02},
    {start_scenario_game, 9728, 0x01},   {start_scenario_game, 10000, 0x00},
    {start_scenario_game, 10816, 0x03},  {start_scenario_game, 11904, 0x04},
    {start_scenario_types, 32, 0x01},    {start_scenario_types, 82, 0x01},
    {start_scenario_list, 5, 0x00},      {start_scenario_list, 6, 0x00},
    {start_scenario_list, 7, 0x00},      {start_scenario_list, 8, 0x00},
    {start_scenario_list, 9, 0x00},      {start_scenario_list, 10, 0x00},
    {start_scenario_list, 11, 0x00},     {start_scenario_list, 12, 0x00},
    {start_scenario_list, 13, 0x00},     {start_scenario_list, 14, 0x00},
    {start_scenario_list, 15, 0x00},     {start_scenario_unit, 232, 0xae},
    {start_scenario_unit, 233, 0x47},    {start_scenario_unit, 234, 0x09},
    {start_scenario_unit, 235, 0x40},    {start_scenario_unit, 236, 0x66},
    {start_scenario_unit, 237, 0x66},    {start_scenario_unit, 238, 0x66},
    {start_scenario_unit, 239, 0xbe},    {start_scenario_unit, 240, 0x2a},
    {start_scenario_unit, 268, 0x63},
};

enum StartScenarioCalled : uint8_t {
    start_scenario_calls_type,
    start_scenario_calls_snap,
    start_scenario_calls_place,
    start_scenario_calls_name,
    start_scenario_calls_release,
    start_scenario_calls_refill,
    start_scenario_calls_view,
    start_scenario_calls_area,
    start_scenario_calls_run,
    start_scenario_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartScenarioCall {
    StartScenarioCalled called{};
    uint8_t argument_count{};
    StartScenarioRef arguments[10]{};
    StartScenarioRef result{};
};

inline constexpr StartScenarioCall start_scenario_calls[] = {
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 101}, {-1, 394}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294967187}, {-1, 358}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294967187}, {-1, 358}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 9}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_refill, 0, {}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 356}, {-1, 4294967089}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 2}, {-1, 9}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 101}, {-1, 394}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 7}, {-1, 10}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 9}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294966885}, {-1, 657}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_row, 0}}, {-1, 1}},
    {start_scenario_calls_snap, 2, {{start_scenario_defs, 676}, {-2, 0}}, {-1, 0}},
    {start_scenario_calls_place,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 65536},
      {-1, 196608},
      {-1, 393216},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {start_scenario_unit, 0}},
    {start_scenario_calls_name,
     3,
     {{start_scenario_unit, 0}, {start_scenario_row, 32}, {-1, 1}},
     {-1, 0}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 0}}, {-1, 1}},
    {start_scenario_calls_type, 1, {{start_scenario_types, 50}}, {-1, 1}},
    {start_scenario_calls_release, 1, {{start_scenario_row, 0}}, {-1, 0}},
    {start_scenario_calls_release, 1, {{start_scenario_list, 0}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294967187}, {-1, 358}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {start_scenario_calls_view, 3, {{-1, 4294967187}, {-1, 358}, {-1, 0}}, {-1, 0}},
    {start_scenario_calls_area, 3, {{start_scenario_cart, 0}, {-1, 4}, {-1, 9}}, {-1, 0}},
    {start_scenario_calls_run, 1, {{start_scenario_cart, 0}}, {-1, 0}},
    {start_scenario_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
};
// End of reference cases vmntqywnnn.
const KingdomsUnitDef* snapped_def{};
map::CellPoint snapped_input{};
int32_t snap_height{};
int snap_count{};

struct StartTrace {
    ScenarioScript cart{};
    ScenarioType types[2]{};
    ScenarioUnit row{};
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef defs[2]{};
    KingdomsPlayerInfo info[11]{};
    KingdomsMatchSettings settings{};
    core::units::UnitEnv env{};
    visibility::SightQueue queue{};
    visibility::SightHooks sight{};
    visibility::SightBuffers buffers{};
    map::AreaLoadRecord areas[10]{};
    std::span<const StartScenarioCall> remaining{};
    std::vector<int32_t> file{};
    size_t word{};
    int32_t loaded{};
    char given_name[32]{};

    const StartScenarioCall& take(StartScenarioCalled kind) {
        // The placement list is a bounded store. Both releases become a count reset.
        while (!remaining.empty() && remaining.front().called == start_scenario_calls_release) {
            OA_CHECK(cart.unit_count == 0);
            remaining = remaining.subspan(1);
        }
        OA_CHECK(!remaining.empty());
        if (remaining.empty())
            return start_scenario_calls[0];
        const auto& call = remaining.front();
        OA_CHECK(call.called == kind);
        remaining = remaining.subspan(1);
        return call;
    }
};

StartTrace* active_start{};

} // namespace

namespace oa::kingdoms::sim::map {
void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def, int32_t& x, int32_t& y, int32_t& z, const CellHeightHooks& heights
) {
    ++snap_count;
    snapped_def = &def;
    snapped_input = {x, y, z};
    if (active_start != nullptr) {
        auto& t = *active_start;
        const auto& call = t.take(start_scenario_calls_snap);
        OA_CHECK(&heights == &t.cart.heights);
        OA_CHECK(&def == &t.defs[1] && call.arguments[0].offset == 676);
        OA_CHECK(x == t.row.position.x && y == t.row.position.y && z == t.row.position.z);
    }
    if (def.bmcode == 0)
        y = snap_height;
}
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::core::units {
KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t seat,
    uint32_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t selector,
    uint32_t merge,
    uint32_t slot,
    int32_t count_gate,
    int32_t pool
) {
    auto& t = *active_start;
    const auto& call = t.take(start_scenario_calls_place);
    OA_CHECK(&t.env == &env);
    const int64_t args[] = {type, x, y, z, selector, merge, slot, count_gate, pool};
    for (size_t i = 0; i < 9; ++i)
        OA_CHECK(args[i] == call.arguments[i + 1].offset);
    // The seat occupies the low byte of a stack word. The area call for the
    // same roster mark supplies it as a full number.
    bool found = false;
    for (const auto& later : t.remaining) {
        if (later.called == start_scenario_calls_area && later.arguments[1].offset == t.row.seat) {
            OA_CHECK(seat == later.arguments[2].offset);
            found = true;
            break;
        }
    }
    OA_CHECK(found);
    return call.result.buffer == start_scenario_unit ? &t.unit : nullptr;
}
} // namespace oa::kingdoms::sim::core::units

namespace oa::kingdoms::sim::visibility {
void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* first,
    KingdomsUnit* last,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    auto& t = *active_start;
    t.take(start_scenario_calls_refill);
    OA_CHECK(&game == &t.game && &settings == &t.settings);
    OA_CHECK(settings.mapping_on == 0 && settings.los_on == 0);
    OA_CHECK(first == &t.unit && last == &t.unit);
    OA_CHECK(&buffers == &t.buffers && &queue == &t.queue && &hooks == &t.sight);
}
} // namespace oa::kingdoms::sim::visibility

namespace {

ScenarioStartHooks start_hooks(StartTrace& trace) {
    ScenarioStartHooks hooks{};
    hooks.context = &trace;
    auto& script = hooks.script;
    script.units = &trace.env;
    script.sight_buffers = &trace.buffers;
    script.context = &trace;
    script.player_info = [](void* context,
                            const KingdomsPlayer& player) -> const KingdomsPlayerInfo* {
        auto& t = *static_cast<StartTrace*>(context);
        return &t.info[&player - t.game.players];
    };
    script.unit_def = [](void* context, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        auto& t = *static_cast<StartTrace*>(context);
        OA_CHECK(&unit == &t.unit);
        return &t.defs[1];
    };
    script.type_id = [](void* context, const char* name) {
        auto& t = *static_cast<StartTrace*>(context);
        const auto& call = t.take(start_scenario_calls_type);
        const auto& ref = call.arguments[0];
        const char* text = ref.buffer == start_scenario_row ? t.row.name
                           : ref.offset == 0                ? t.types[0].name
                                                            : t.types[1].name;
        OA_CHECK(std::strcmp(name, text) == 0);
        return static_cast<uint32_t>(call.result.offset);
    };
    hooks.give_name = [](void* context, KingdomsUnit& unit, const char* name, uint8_t announce) {
        auto& t = *static_cast<StartTrace*>(context);
        const auto& call = t.take(start_scenario_calls_name);
        OA_CHECK(&unit == &t.unit && announce == call.arguments[2].offset);
        std::snprintf(t.given_name, sizeof t.given_name, "%s", name);
        OA_CHECK(std::strcmp(t.given_name, t.row.instance) == 0);
    };
    script.set_view =
        [](void* context, int32_t x, int32_t y, int32_t z, map_script::ViewOrigin origin) {
            auto& t = *static_cast<StartTrace*>(context);
            const auto& call = t.take(start_scenario_calls_view);
            const bool open = (t.info[t.game.local_seat].flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
            OA_CHECK(
                origin ==
                (open ? map_script::ViewOrigin::half_window : map_script::ViewOrigin::start)
            );
            OA_CHECK(static_cast<uint32_t>(x) == call.arguments[0].offset);
            OA_CHECK(static_cast<uint32_t>(y) == call.arguments[1].offset);
            OA_CHECK(z == call.arguments[2].offset);
        };
    hooks.run_rules = [](void* context, ScenarioScript& cart) {
        auto& t = *static_cast<StartTrace*>(context);
        t.take(start_scenario_calls_run);
        OA_CHECK(&cart == &t.cart && cart.starting && cart.unit_count == 0);
        OA_CHECK(cart.area_count == t.loaded);
    };
    script.finish_starts = [](void* context, int32_t first, int32_t second) {
        auto& t = *static_cast<StartTrace*>(context);
        const auto& call = t.take(start_scenario_calls_finish);
        OA_CHECK(!t.cart.starting);
        OA_CHECK(first == call.arguments[0].offset && second == call.arguments[1].offset);
    };

    // A group with N empty rules identifies its index through the actual area reader.
    trace.file = {0x3f800000, 0, 0, 11};
    for (int32_t group = 0; group < 11; ++group) {
        trace.file.push_back(group);
        trace.file.insert(trace.file.end(), static_cast<size_t>(group * 2), 0);
    }
    trace.file.push_back(0);
    auto& areas = trace.cart.files;
    areas.context = &trace;
    areas.open_file = [](void* context, const char* path) -> void* {
        auto& t = *static_cast<StartTrace*>(context);
        OA_CHECK(std::strcmp(path, "river.crt") == 0);
        t.word = 0;
        return context;
    };
    areas.read_file = [](void* context, void*, void* out, int32_t size) {
        auto& t = *static_cast<StartTrace*>(context);
        OA_CHECK(size == 4 && t.word < t.file.size());
        if (size == 4 && t.word < t.file.size())
            std::memcpy(out, &t.file[t.word++], 4);
    };
    areas.tell_file = [](void* context, void*) {
        return static_cast<int32_t>(static_cast<StartTrace*>(context)->word * 4);
    };
    areas.seek_file = [](void* context, void*, int32_t offset) {
        OA_CHECK(offset == static_cast<int32_t>(static_cast<StartTrace*>(context)->word * 4));
    };
    areas.close_file = [](void* context, void*) {
        auto& t = *static_cast<StartTrace*>(context);
        t.take(start_scenario_calls_area);
        ++t.loaded;
    };
    areas.pack_rule = [](void*, map::PackedPair* pair, const map::KeptPair*) { *pair = {}; };
    return hooks;
}

template <typename T>
void check_start_record(
    const StartScenarioCase& c, StartScenarioBuffer buffer, const T& before, const T& after
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change :
         std::span{start_scenario_changes}.subspan(c.first_change, c.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < expected.size());
            if (change.offset < expected.size())
                expected[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(expected.data(), &after, expected.size()) == 0);
}

void test_scenario_start() {
    for (const auto& c : start_scenario_cases) {
        auto owner = std::make_unique<StartTrace>();
        auto& t = *owner;
        auto& cart = t.cart;
        std::memcpy(cart.path, "river.crt", 10);
        cart.types = t.types;
        cart.type_count = 2;
        cart.units = {&t.row, 1};
        cart.unit_count = 1;
        cart.units_ready = true;
        cart.starting = c.cart_starting != 0;
        cart.areas = t.areas;
        t.types[0].name[0] = 'A';
        t.types[1].name[0] = 'B';
        t.types[0].type_index = c.types_first;
        t.types[1].type_index = c.types_last;
        t.row.name[0] = 'C';
        t.row.instance[0] = static_cast<char>(c.row_title);
        t.row.health = c.row_health;
        t.row.armor = c.row_armor;
        t.row.attack = c.row_attack;
        t.row.level = c.row_level;
        t.row.seat = c.row_seat;
        t.row.position = {c.row_x, c.row_y, c.row_z};
        t.unit.health = c.unit_health;
        t.unit.armor_scale = std::bit_cast<float>(c.unit_armor);
        t.unit.attack_scale = std::bit_cast<float>(c.unit_attack);
        t.defs[1].max_damage = c.defs_maximum;
        t.defs[1].experience = c.defs_step;
        t.defs[1].bmcode = 1;
        t.settings.los_on = c.settings_los;
        t.settings.mapping_on = c.settings_map;
        auto& game = t.game;
        game.map_x = std::bit_cast<float>(c.game_width);
        game.map_y = std::bit_cast<float>(c.game_height);
        game.map_pixels_x = c.game_pixels_x;
        game.map_pixels_y = c.game_pixels_z;
        game.local_seat = c.game_local;
        const auto seat = [&](int slot, int32_t occupied, uint32_t word, uint8_t flags) {
            auto& player = game.players[slot];
            player.occupied = static_cast<uint32_t>(occupied);
            player.status = static_cast<uint8_t>(word);
            player.index = static_cast<uint8_t>(word >> 8);
            player.roster_flag = static_cast<uint8_t>(word >> 16);
            t.info[slot].flags_hi = flags;
            t.info[slot].side = static_cast<uint8_t>(slot + 1);
        };
        seat(0, c.game_occupied0, c.game_seat0, c.info_flags0);
        seat(1, c.game_occupied1, c.game_seat1, c.info_flags1);
        seat(2, c.game_occupied2, c.game_seat2, c.info_flags2);
        seat(3, c.game_occupied3, c.game_seat3, c.info_flags3);
        seat(4, c.game_occupied4, c.game_seat4, c.info_flags4);
        seat(5, c.game_occupied5, c.game_seat5, c.info_flags5);
        seat(9, c.game_occupied9, c.game_seat9, c.info_flags9);
        seat(10, c.game_occupied10, c.game_seat10, c.info_reserve_flags);
        core::units::MissionHeader mission{c.schema_kind};
        t.env.game = &game;
        t.env.mission = &mission;
        t.env.defs = t.defs;
        t.env.def_count = 2;
        t.env.settings = &t.settings;
        t.env.units = &t.unit;
        t.env.unit_count = 1;
        t.env.sight = &t.sight;
        t.env.sight_queue = &t.queue;
        const ScenarioMarker marker{1, c.marker_id, c.marker_x, c.marker_z};
        auto hooks = start_hooks(t);
        hooks.test_multiscript = c.enabled;
        hooks.preferred_start = c.preferred;
        hooks.markers = {&marker, 1};
        auto seed = c.seed;
        const auto game_before = game;
        const auto settings_before = t.settings;
        const auto unit_before = t.unit;
        const auto types_before = std::to_array(t.types);
        const auto calls = std::span{start_scenario_calls}.subspan(c.first_call, c.call_count);
        t.remaining = calls;
        active_start = &t;
        sim_start_scenario(cart, seed, hooks);
        active_start = nullptr;
        OA_CHECK(t.remaining.empty());
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        check_start_record(c, start_scenario_game, game_before, game);
        check_start_record(c, start_scenario_settings, settings_before, t.settings);
        check_start_record(c, start_scenario_unit, unit_before, t.unit);
        check_start_record(c, start_scenario_types, types_before, std::to_array(t.types));
        uint8_t starting = c.cart_starting;
        size_t count = 1;
        for (const auto& change :
             std::span{start_scenario_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == start_scenario_cart)
                starting = change.value;
            if (change.buffer == start_scenario_list) {
                OA_CHECK(change.value == 0);
                count = 0;
            }
        }
        OA_CHECK(cart.starting == (starting != 0));
        OA_CHECK(cart.unit_count == count);
        OA_CHECK(cart.units_ready == (count != 0));
        int32_t loaded = 0;
        for (const auto& call : calls) {
            if (call.called != start_scenario_calls_area)
                continue;
            OA_CHECK(loaded < cart.area_count);
            const auto& area = t.areas[loaded++];
            OA_CHECK(area.head.seat == call.arguments[2].offset);
            OA_CHECK(area.packed_count == call.arguments[1].offset + 1);
            OA_CHECK(area.notes[0].value == call.arguments[2].offset + 1);
        }
        OA_CHECK(cart.area_count == loaded);
    }
}

namespace script_lifetime {

// Reference cases, generated: set pxpsrsvjnp, 6 cases. Do not edit by hand.
enum CloseScriptBuffer : int8_t {
    close_script_holder,
    close_script_blob,
    close_script_cart,
    close_script_plain
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseScriptCase {
    CloseScriptRef active{};
    CloseScriptRef image{};
    /// Index into close_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseScriptCase close_script_cases[] = {
    {{close_script_holder, 0}, {close_script_blob, 0}, 0, 2},
    {{-1, 0}, {-1, 0}, 2, 0},
    {{-1, 0}, {close_script_blob, 0}, 2, 1},
    {{close_script_holder, 0}, {-1, 0}, 3, 1},
    {{close_script_cart, 0}, {-1, 0}, 4, 1},
    {{close_script_plain, 0}, {-1, 0}, 5, 1},
};

enum CloseScriptCalled : uint8_t {
    close_script_calls_destroy,
    close_script_calls_release,
    close_script_calls_drop_cart,
    close_script_calls_drop_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseScriptCall {
    CloseScriptCalled called{};
    uint8_t argument_count{};
    CloseScriptRef arguments[2]{};
    CloseScriptRef result{};
};

inline constexpr CloseScriptCall close_script_calls[] = {
    {close_script_calls_destroy, 2, {{close_script_holder, 0}, {-1, 1}}, {-1, 0}},
    {close_script_calls_release, 1, {{close_script_blob, 0}}, {-1, 0}},
    {close_script_calls_release, 1, {{close_script_blob, 0}}, {-1, 0}},
    {close_script_calls_destroy, 2, {{close_script_holder, 0}, {-1, 1}}, {-1, 0}},
    {close_script_calls_drop_cart, 2, {{close_script_cart, 0}, {-1, 1}}, {-1, 0}},
    {close_script_calls_drop_plain, 2, {{close_script_plain, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases pxpsrsvjnp.
// Reference cases, generated: set kpgtwtmhjh, 20 cases. Do not edit by hand.
enum OpenScriptBuffer : int8_t {
    open_script_game,
    open_script_schema,
    open_script_info,
    open_script_holder,
    open_script_blob
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenScriptCase {
    const char* name{};
    uint8_t disable{};
    uint32_t game_saved{};
    uint16_t game_count{};
    int32_t schema_kind{};
    int32_t schema_scenario{};
    uint8_t schema_crt{};
    uint8_t schema_cob{};
    uint8_t schema_seat0[4]{};
    int32_t schema_colour0{};
    uint8_t schema_seat1[4]{};
    int32_t schema_colour1{};
    uint8_t schema_seat4[4]{};
    int32_t schema_colour4{};
    uint8_t schema_seat9[4]{};
    int32_t schema_colour9{};
    uint8_t holder_loaded{};
    uint8_t blob_version{};
    OpenScriptRef match{};
    OpenScriptRef active{};
    OpenScriptRef image{};
    uint8_t test_mode{};
    uint16_t script_word{};
    uint32_t marks0{};
    uint32_t marks4{};
    uint16_t marks8{};
    bool test_mode_written{};
    uint8_t test_mode_after{};
    bool script_word_written{};
    uint16_t script_word_after{};
    bool marks0_written{};
    uint32_t marks0_after{};
    bool marks4_written{};
    uint32_t marks4_after{};
    bool marks8_written{};
    uint16_t marks8_after{};
    /// Index into open_script_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenScriptCase open_script_cases[] = {
    {"campaign",
     0u,
     7u,
     17u,
     1,
     1,
     67u,
     66u,
     {1u, 0u, 0u, 6u},
     8,
     {1u, 7u, 0u, 4u},
     2,
     {1u, 0u, 1u, 5u},
     -1,
     {4u, 2u, 2u, 3u},
     270,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     0,
     31,
     0,
     9},
    {"defaults",
     1u,
     7u,
     17u,
     1,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 9u},
     -1,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     31,
     4,
     9,
     3},
    {"one guest",
     0u,
     0u,
     17u,
     1,
     1,
     0u,
     0u,
     {0u, 0u, 0u, 5u},
     2,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {1u, 23u, 1u, 7u},
     -2,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     35,
     10,
     12,
     4},
    {"skirmish",
     0u,
     0u,
     17u,
     2,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     45,
     2,
     16,
     1},
    {"test skirmish",
     1u,
     7u,
     17u,
     2,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     2u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     47,
     3,
     17,
     3},
    {"test with no rules",
     1u,
     0u,
     17u,
     2,
     0,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     1u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     50,
     2,
     20,
     1},
    {"match",
     0u,
     0u,
     17u,
     3,
     -1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     52,
     2,
     21,
     3},
    {"absent",
     0u,
     0u,
     17u,
     3,
     1,
     0u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     54,
     0,
     24,
     4},
    {"no scenario",
     0u,
     0u,
     17u,
     3,
     0,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     54,
     0,
     28,
     4},
    {"empty",
     0u,
     0u,
     17u,
     3,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     54,
     0,
     32,
     5},
    {"negative",
     0u,
     0u,
     17u,
     3,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     54,
     0,
     37,
     5},
    {"bad image",
     0u,
     0u,
     17u,
     3,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     7u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     54,
     2,
     42,
     4},
    {"disabled",
     1u,
     0u,
     17u,
     3,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     1u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     56,
     2,
     46,
     1},
    {"no script",
     0u,
     0u,
     17u,
     0,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     58,
     2,
     47,
     2},
    {"test match",
     0u,
     0u,
     17u,
     3,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     1u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     60,
     2,
     49,
     3},
    {"replace",
     1u,
     0u,
     17u,
     1,
     1,
     67u,
     66u,
     {2u, 1u, 5u, 245u},
     0,
     {1u, 0u, 255u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {open_script_holder, 0},
     {open_script_blob, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     62,
     5,
     52,
     5},
    {"test fallback",
     0u,
     0u,
     17u,
     2,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     1u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     67,
     2,
     57,
     2},
    {"campaign side",
     1u,
     0u,
     17u,
     1,
     1,
     67u,
     66u,
     {1u, 0u, 0u, 255u},
     -4,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     1u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     69,
     3,
     59,
     3},
    {"defaults no save",
     1u,
     0u,
     17u,
     1,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 9u},
     -1,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     0u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     72,
     3,
     62,
     3},
    {"test skirmish no save",
     1u,
     0u,
     17u,
     2,
     1,
     67u,
     66u,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     {0u, 0u, 0u, 0u},
     0,
     0u,
     4u,
     {open_script_game, 0},
     {-1, 0},
     {-1, 0},
     2u,
     9215u,
     1093804305u,
     2020038213u,
     43162u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     75,
     2,
     65,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenScriptChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenScriptChange open_script_changes[] = {
    {open_script_game, 9393, 0x01},  {open_script_game, 9396, 0x01},
    {open_script_game, 9404, 0x01},  {open_script_game, 9407, 0x01},
    {open_script_game, 9665, 0x01},  {open_script_game, 9676, 0x01},
    {open_script_game, 9719, 0x07},  {open_script_game, 9937, 0x01},
    {open_script_game, 9948, 0x01},  {open_script_game, 10209, 0x01},
    {open_script_game, 10220, 0x01}, {open_script_game, 10480, 0x01},
    {open_script_game, 10481, 0x01}, {open_script_game, 10491, 0x01},
    {open_script_game, 10492, 0x01}, {open_script_game, 10753, 0x01},
    {open_script_game, 10764, 0x01}, {open_script_game, 11025, 0x01},
    {open_script_game, 11036, 0x01}, {open_script_game, 11297, 0x01},
    {open_script_game, 11308, 0x01}, {open_script_game, 11569, 0x01},
    {open_script_game, 11580, 0x01}, {open_script_game, 11841, 0x01},
    {open_script_game, 11852, 0x01}, {open_script_game, 11895, 0x02},
    {open_script_game, 12392, 0x04}, {open_script_info, 134, 0x08},
    {open_script_info, 290, 0x02},   {open_script_info, 758, 0x04},
    {open_script_info, 1538, 0x0e},  {open_script_game, 12392, 0x02},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_holder, 4, 0x01},   {open_script_game, 9401, 0x01},
    {open_script_game, 9412, 0x01},  {open_script_game, 11840, 0x01},
    {open_script_game, 11851, 0x01}, {open_script_game, 11895, 0x17},
    {open_script_game, 12392, 0x02}, {open_script_info, 134, 0x02},
    {open_script_info, 1538, 0x09},  {open_script_holder, 0, 0xcc},
    {open_script_holder, 1, 0x26},   {open_script_holder, 0, 0xcc},
    {open_script_holder, 1, 0x26},   {open_script_holder, 0, 0xa4},
    {open_script_holder, 1, 0x26},   {open_script_holder, 4, 0x01},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_holder, 0, 0xa4},   {open_script_holder, 1, 0x26},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_holder, 0, 0xa4},   {open_script_holder, 1, 0x26},
    {open_script_game, 12392, 0x02}, {open_script_info, 134, 0x00},
    {open_script_info, 290, 0x00},   {open_script_holder, 0, 0xcc},
    {open_script_holder, 1, 0x26},   {open_script_holder, 0, 0xcc},
    {open_script_holder, 1, 0x26},   {open_script_game, 12392, 0x02},
    {open_script_holder, 0, 0xcc},   {open_script_holder, 1, 0x26},
    {open_script_game, 12392, 0x02}, {open_script_holder, 0, 0xcc},
    {open_script_holder, 1, 0x26},   {open_script_holder, 0, 0xa4},
    {open_script_holder, 1, 0x26},
};

enum OpenScriptCalled : uint8_t {
    open_script_calls_destroy,
    open_script_calls_release,
    open_script_calls_allocate,
    open_script_calls_length,
    open_script_calls_decode,
    open_script_calls_construct,
    open_script_calls_prepare,
    open_script_calls_seat,
    open_script_calls_restore
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenScriptCall {
    OpenScriptCalled called{};
    uint8_t argument_count{};
    OpenScriptRef arguments[4]{};
    OpenScriptRef result{};
};

inline constexpr OpenScriptCall open_script_calls[] = {
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 44}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {open_script_blob, 0}},
    {open_script_calls_allocate, 1, {{-1, 12}}, {open_script_holder, 0}},
    {open_script_calls_prepare, 1, {{open_script_holder, 0}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {open_script_schema, 6}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 1}, {-1, 2}, {open_script_game, 4}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 4}, {-1, 2}, {open_script_game, 5}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 9}, {-1, 2}, {open_script_game, 3}, {-1, 0}}, {-1, 0}},
    {open_script_calls_restore, 2, {{open_script_holder, 0}, {-1, 7}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 1}, {-1, 2}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_length, 1, {{-1, 0}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 9}, {-1, 2}, {open_script_game, 7}, {-1, 0}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 1}},
    {open_script_calls_allocate, 1, {{-1, 304}}, {open_script_holder, 0}},
    {open_script_calls_construct,
     2,
     {{open_script_holder, 0}, {open_script_schema, 1028}},
     {open_script_holder, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 1}},
    {open_script_calls_allocate, 1, {{-1, 304}}, {open_script_holder, 0}},
    {open_script_calls_construct,
     2,
     {{open_script_holder, 0}, {open_script_schema, 1028}},
     {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 44}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {open_script_blob, 0}},
    {open_script_calls_allocate, 1, {{-1, 12}}, {open_script_holder, 0}},
    {open_script_calls_prepare, 1, {{open_script_holder, 0}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 44}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {open_script_blob, 0}},
    {open_script_calls_allocate, 1, {{-1, 12}}, {open_script_holder, 0}},
    {open_script_calls_prepare, 1, {{open_script_holder, 0}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 44}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {open_script_blob, 0}},
    {open_script_calls_allocate, 1, {{-1, 12}}, {open_script_holder, 0}},
    {open_script_calls_prepare, 1, {{open_script_holder, 0}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 4294967295}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 4294967295}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {open_script_blob, 0}},
    {open_script_calls_allocate, 1, {{-1, 12}}, {open_script_holder, 0}},
    {open_script_calls_prepare, 1, {{open_script_holder, 0}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 44}},
    {open_script_calls_decode, 1, {{open_script_schema, 772}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 772}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 44}},
    {open_script_calls_allocate, 1, {{-1, 304}}, {open_script_holder, 0}},
    {open_script_calls_construct,
     2,
     {{open_script_holder, 0}, {open_script_schema, 1028}},
     {open_script_holder, 0}},
    {open_script_calls_destroy, 2, {{open_script_holder, 0}, {-1, 1}}, {-1, 0}},
    {open_script_calls_release, 1, {{open_script_blob, 0}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {open_script_schema, 245}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 1}, {-1, 2}, {open_script_game, 0}, {-1, 0}}, {-1, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {open_script_schema, 255}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 1}, {-1, 2}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_allocate, 1, {{-1, 5}}, {open_script_holder, 0}},
    {open_script_calls_seat, 4, {{-1, 0}, {-1, 1}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_seat, 4, {{-1, 1}, {-1, 2}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {open_script_calls_length, 1, {{open_script_schema, 1028}}, {-1, 1}},
    {open_script_calls_allocate, 1, {{-1, 304}}, {open_script_holder, 0}},
    {open_script_calls_construct,
     2,
     {{open_script_holder, 0}, {open_script_schema, 1028}},
     {open_script_holder, 0}},
};
// End of reference cases kpgtwtmhjh.

using Image = oa::formats::cob::CobProgram;
using Owner = map_script::MapScript;
using Bank = oa::data::save_bank::Bank;

struct Closing {
    ActiveMapScript active{};
    Image image{};
    std::span<const CloseScriptCall> calls{};

    static void destroy(void* context, Owner& owner) {
        auto& self = *static_cast<Closing*>(context);
        OA_CHECK(&owner == &self.active.holder.script);
        OA_CHECK(self.active.kind == MapScriptKind::cob);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return;
        const auto& call = self.calls.front();
        OA_CHECK(call.called == close_script_calls_destroy);
        OA_CHECK(call.arguments[0].buffer == close_script_holder);
        OA_CHECK(call.arguments[1].offset == 1);
        self.calls = self.calls.subspan(1);
    }

    static void release(void* context, Image& image) {
        auto& self = *static_cast<Closing*>(context);
        OA_CHECK(&image == &self.image);
        OA_CHECK(self.active.kind == MapScriptKind::none);
        OA_CHECK(self.active.image == &image);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return;
        const auto& call = self.calls.front();
        OA_CHECK(call.called == close_script_calls_release);
        OA_CHECK(call.arguments[0].buffer == close_script_blob);
        self.calls = self.calls.subspan(1);
    }

    void check(const CloseScriptCase& row) {
        calls = std::span{close_script_calls}.subspan(row.first_call, row.call_count);
        ScenarioType entry{};
        if (row.active.buffer == close_script_cart) {
            active.kind = MapScriptKind::scenario;
            active.cart.types = {&entry, 1};
            active.cart.type_count = 1;
        }
        if (row.active.buffer == close_script_plain)
            active.kind = MapScriptKind::plain;
        if (row.active.buffer == close_script_holder)
            active.kind = MapScriptKind::cob;
        if (row.image.buffer == close_script_blob)
            active.image = &image;
        ScriptLifetimeHooks hooks{};
        hooks.context = this;
        hooks.destroy_owner = destroy;
        hooks.release_image = release;
        sim_close_map_script(active, hooks);
        OA_CHECK(active.kind == MapScriptKind::none);
        OA_CHECK(active.image == nullptr);
        if (row.active.buffer == close_script_cart || row.active.buffer == close_script_plain) {
            OA_CHECK(calls.size() == 1);
            if (calls.size() != 1)
                return;
            const auto& call = calls.front();
            OA_CHECK(call.arguments[0].buffer == row.active.buffer);
            OA_CHECK(call.arguments[1].offset == 1);
            if (call.called == close_script_calls_drop_cart)
                OA_CHECK(active.cart.type_count == 0);
            else
                OA_CHECK(call.called == close_script_calls_drop_plain);
            calls = calls.subspan(1);
        }
        OA_CHECK(calls.empty());
        sim_close_map_script(active, hooks);
    }
};

struct Opening {
    ActiveMapScript active{};
    KingdomsGame game{};
    ScriptSchema schema{};
    std::array<KingdomsPlayerInfo, 10> info{};
    Image image{};
    Bank bank{};
    std::array<uint8_t, 44> bytes{};
    std::span<const OpenScriptCall> calls{};
    bool decoded{};
    bool registered{};
    bool attached{};
    bool restored{};
    core::pool::GodSchedule gods{};

    const OpenScriptCall& next(OpenScriptCalled which) {
        OA_CHECK(!calls.empty());
        if (calls.empty()) {
            static constexpr OpenScriptCall missing{};
            return missing;
        }
        const auto& call = calls.front();
        OA_CHECK(call.called == which);
        calls = calls.subspan(1);
        return call;
    }

    void check_path(const char* path, OpenScriptRef argument) {
        if (argument.buffer == -1) {
            OA_CHECK(path == nullptr && argument.offset == 0);
            return;
        }
        OA_CHECK(argument.buffer == open_script_schema);
        OA_CHECK(argument.offset == 772 || argument.offset == 1028);
        const char* expected = argument.offset == 772 ? schema.cob : schema.crt;
        OA_CHECK(path && std::strcmp(path, expected) == 0);
    }

    // The holder is preallocated. Its selected kind distinguishes the three sizes.
    void check_holder(int32_t size) {
        const auto& allocation = next(open_script_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == size);
        OA_CHECK(allocation.result.buffer == open_script_holder);
    }

    static Opening& get(void* context) { return *static_cast<Opening*>(context); }

    static void destroy(void* context, Owner& owner) {
        auto& self = get(context);
        OA_CHECK(&owner == &self.active.holder.script);
        const auto& call = self.next(open_script_calls_destroy);
        OA_CHECK(call.arguments[0].buffer == open_script_holder);
        OA_CHECK(call.arguments[1].offset == 1);
    }

    static void release(void* context, Image& image) {
        auto& self = get(context);
        OA_CHECK(&image == &self.image);
        const auto& call = self.next(open_script_calls_release);
        OA_CHECK(call.arguments[0].buffer == open_script_blob);
    }

    static int32_t length(void* context, const char* path) {
        auto& self = get(context);
        const auto& call = self.next(open_script_calls_length);
        self.check_path(path, call.arguments[0]);
        return static_cast<int32_t>(call.result.offset);
    }

    static std::span<const uint8_t> read(void* context, const char* path) {
        auto& self = get(context);
        const auto& call = self.next(open_script_calls_decode);
        self.check_path(path, call.arguments[0]);
        self.decoded = call.result.buffer == open_script_blob;
        return self.bytes;
    }

    static Image& retain(void* context, Image&& image) {
        auto& self = get(context);
        OA_CHECK(self.decoded && !self.registered);
        self.registered = true;
        self.image = std::move(image);
        return self.image;
    }

    static void* open_cart(void* context, const char* path) {
        auto& self = get(context);
        self.check_holder(304);
        const auto& call = self.next(open_script_calls_construct);
        OA_CHECK(call.arguments[0].buffer == open_script_holder);
        self.check_path(path, call.arguments[1]);
        return nullptr;
    }

    static void title(void* context, Owner& owner, const char* name) {
        auto& self = get(context);
        self.check_holder(12);
        const auto& call = self.next(open_script_calls_prepare);
        OA_CHECK(call.arguments[0].buffer == open_script_holder);
        OA_CHECK(&owner == &self.active.holder.script);
        OA_CHECK(std::strcmp(name, "Map Script") == 0);
    }

    static void attach(void* context, Owner& owner, void* registry) {
        auto& self = get(context);
        OA_CHECK(&owner == &self.active.holder.script);
        OA_CHECK(registry == &self.image);
        OA_CHECK(self.registered && !self.attached);
        self.attached = true;
    }

    // A plain holder has no constructor call. Check its allocation before the
    // first seat is assigned, or at the end if there are no seats to assign.
    void check_plain_holder() {
        if (!calls.empty() && calls.front().called == open_script_calls_allocate) {
            OA_CHECK(active.kind == MapScriptKind::plain);
            check_holder(5);
        }
    }

    static void seat(void* context, uint8_t index, uint8_t mode, int8_t side, const char* name) {
        auto& self = get(context);
        self.check_plain_holder();
        const auto& call = self.next(open_script_calls_seat);
        OA_CHECK(call.arguments[0].offset == index);
        OA_CHECK(call.arguments[1].offset == mode);
        OA_CHECK(static_cast<int8_t>(call.arguments[2].offset) == side);
        OA_CHECK(name == nullptr && call.arguments[3].offset == 0);
    }

    static KingdomsPlayerInfo& resolve(void* context, const KingdomsPlayer& player) {
        return get(context).info.at(player.player_info - 1);
    }

    static Bank& restore(void* context, oa_ref32 reference) {
        auto& self = get(context);
        OA_CHECK(self.active.kind == MapScriptKind::cob);
        self.restored = true;
        const auto& call = self.next(open_script_calls_restore);
        OA_CHECK(call.arguments[0].buffer == open_script_holder);
        OA_CHECK(call.arguments[1].offset == reference);
        return self.bank;
    }

    static ScenarioSeat make_seat(const uint8_t* settings, int32_t colour) {
        return {
            settings[0], settings[1], settings[2], static_cast<int8_t>(settings[3]), colour, {}
        };
    }

    void check(const OpenScriptCase& row) {
        calls = std::span{open_script_calls}.subspan(row.first_call, row.call_count);
        if (row.active.buffer == open_script_holder)
            active.kind = MapScriptKind::cob;
        if (row.image.buffer == open_script_blob)
            active.image = &image;
        active.holder.loaded = 39;
        active.cart.loaded = 39;
        active.cart.files.context = this;
        active.cart.files.open_file = open_cart;
        schema.header.kind = row.schema_kind;
        schema.scenario = row.schema_scenario;
        schema.cob[0] = static_cast<char>(row.schema_cob);
        schema.crt[0] = static_cast<char>(row.schema_crt);
        schema.seats[0] = make_seat(row.schema_seat0, row.schema_colour0);
        schema.seats[1] = make_seat(row.schema_seat1, row.schema_colour1);
        schema.seats[4] = make_seat(row.schema_seat4, row.schema_colour4);
        schema.seats[9] = make_seat(row.schema_seat9, row.schema_colour9);
        oa::base::bytes::store_le32(gods.placed, row.marks0);
        oa::base::bytes::store_le32(gods.placed + 4, row.marks4);
        oa::base::bytes::store_le16(gods.placed + 8, row.marks8);
        gods.second = row.script_word;
        game.player_count = row.game_count;
        game.mission_script = row.game_saved;
        for (uint32_t i = 0; i < 10; ++i)
            game.players[i].player_info = i + 1;
        std::memset(info.data(), 0x7e, sizeof(info));
        bytes[0] = row.blob_version;
        for (int i : {24, 28, 32, 36, 40})
            bytes[i] = 44;

        auto expected_game = game;
        auto expected_info = info;
        uint8_t expected_loaded = row.holder_loaded;
        for (const auto& change :
             std::span{open_script_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == open_script_game) {
                reinterpret_cast<uint8_t*>(&expected_game)[change.offset] = change.value;
            } else if (change.buffer == open_script_holder) {
                // The dispatch table precedes the loaded byte in each holder.
                OA_CHECK(change.offset <= 4);
                if (change.offset == 4)
                    expected_loaded = change.value;
            } else {
                OA_CHECK(change.buffer == open_script_info);
                reinterpret_cast<uint8_t*>(&expected_info)[change.offset] = change.value;
            }
        }

        ScriptLifetimeHooks hooks{};
        hooks.context = this;
        hooks.owner.context = this;
        hooks.owner.init_script = title;
        hooks.owner.alloc_script_state = attach;
        hooks.file_length = length;
        hooks.file_bytes = read;
        hooks.register_image = retain;
        hooks.destroy_owner = destroy;
        hooks.release_image = release;
        hooks.init_seat = seat;
        hooks.player_info = resolve;
        hooks.saved_bank = restore;
        sim_open_map_script(active, game, gods, schema, row.disable, row.test_mode, hooks);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(info.data(), expected_info.data(), sizeof(info)) == 0);
        check_plain_holder();
        OA_CHECK(row.marks0_written && row.marks4_written && row.marks8_written);
        OA_CHECK(oa::base::bytes::load_le32(gods.placed) == row.marks0_after);
        OA_CHECK(oa::base::bytes::load_le32(gods.placed + 4) == row.marks4_after);
        OA_CHECK(oa::base::bytes::load_le16(gods.placed + 8) == row.marks8_after);
        OA_CHECK(
            gods.second == (row.script_word_written ? row.script_word_after : row.script_word)
        );
        OA_CHECK(registered == decoded);
        OA_CHECK(attached == decoded);
        OA_CHECK(active.image == (decoded ? &image : nullptr));
        OA_CHECK(active.kind != MapScriptKind::none);
        OA_CHECK((active.kind == MapScriptKind::cob) == decoded);
        // A saved COB delegates to the bank call checked in restore().
        if (!restored) {
            const uint8_t loaded =
                active.kind == MapScriptKind::scenario ? active.cart.loaded : active.holder.loaded;
            OA_CHECK(loaded == expected_loaded);
        }
        OA_CHECK(calls.empty());
    }
};

} // namespace script_lifetime

void test_script_lifetime() {
    for (const auto& row : script_lifetime::close_script_cases)
        script_lifetime::Closing{}.check(row);
    for (const auto& row : script_lifetime::open_script_cases)
        script_lifetime::Opening{}.check(row);
}

// Reference cases, generated: set sxhtshnqvx, 2 cases. Do not edit by hand.
enum CartDropBuffer : int8_t { cart_drop_cart, cart_drop_areas, cart_drop_types };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CartDropRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CartDropCase {
    CartDropRef cart_ref{};
    CartDropRef cart_first{};
    CartDropRef cart_last{};
    CartDropRef cart_cap{};
    CartDropRef cart_types{};
    CartDropRef cart_end{};
    CartDropRef cart_limit{};
    /// Index into cart_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cart_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CartDropCase cart_drop_cases[] = {
    {{cart_drop_cart, 0},
     {cart_drop_areas, 0},
     {cart_drop_areas, 0},
     {cart_drop_areas, 784},
     {cart_drop_types, 0},
     {cart_drop_types, 100},
     {cart_drop_types, 100},
     0,
     18,
     0,
     2},
    {{cart_drop_cart, 0},
     {cart_drop_areas, 0},
     {cart_drop_areas, 784},
     {cart_drop_areas, 784},
     {cart_drop_types, 0},
     {cart_drop_types, 100},
     {cart_drop_types, 100},
     18,
     19,
     2,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CartDropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CartDropChange cart_drop_changes[] = {
    {cart_drop_cart, 0, 0x10},   {cart_drop_cart, 1, 0xb5},   {cart_drop_cart, 2, 0xde},
    {cart_drop_cart, 273, 0x00}, {cart_drop_cart, 275, 0x00}, {cart_drop_cart, 277, 0x00},
    {cart_drop_cart, 279, 0x00}, {cart_drop_cart, 280, 0x00}, {cart_drop_cart, 281, 0x00},
    {cart_drop_cart, 283, 0x00}, {cart_drop_cart, 293, 0x00}, {cart_drop_cart, 295, 0x00},
    {cart_drop_cart, 296, 0x00}, {cart_drop_cart, 297, 0x00}, {cart_drop_cart, 299, 0x00},
    {cart_drop_cart, 300, 0x00}, {cart_drop_cart, 301, 0x00}, {cart_drop_cart, 303, 0x00},
    {cart_drop_cart, 0, 0x10},   {cart_drop_cart, 1, 0xb5},   {cart_drop_cart, 2, 0xde},
    {cart_drop_cart, 273, 0x00}, {cart_drop_cart, 275, 0x00}, {cart_drop_cart, 276, 0x00},
    {cart_drop_cart, 277, 0x00}, {cart_drop_cart, 279, 0x00}, {cart_drop_cart, 280, 0x00},
    {cart_drop_cart, 281, 0x00}, {cart_drop_cart, 283, 0x00}, {cart_drop_cart, 293, 0x00},
    {cart_drop_cart, 295, 0x00}, {cart_drop_cart, 296, 0x00}, {cart_drop_cart, 297, 0x00},
    {cart_drop_cart, 299, 0x00}, {cart_drop_cart, 300, 0x00}, {cart_drop_cart, 301, 0x00},
    {cart_drop_cart, 303, 0x00},
};

enum CartDropCalled : uint8_t { cart_drop_calls_drop, cart_drop_calls_members };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CartDropCall {
    CartDropCalled called{};
    uint8_t argument_count{};
    CartDropRef arguments[1]{};
    CartDropRef result{};
};

inline constexpr CartDropCall cart_drop_calls[] = {
    {cart_drop_calls_drop, 1, {{cart_drop_types, 0}}, {-1, 0}},
    {cart_drop_calls_drop, 1, {{cart_drop_areas, 0}}, {-1, 0}},
    {cart_drop_calls_drop, 1, {{cart_drop_types, 0}}, {-1, 0}},
    {cart_drop_calls_members, 1, {{cart_drop_areas, 0}}, {-1, 0}},
    {cart_drop_calls_members, 1, {{cart_drop_areas, 392}}, {-1, 0}},
    {cart_drop_calls_drop, 1, {{cart_drop_areas, 0}}, {-1, 0}},
};

// End of reference cases sxhtshnqvx.
// Reference cases, generated: set nvpzkyxtpj, 3 cases. Do not edit by hand.
enum CartInitBuffer : int8_t { cart_init_cart, cart_init_path };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CartInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CartInitCase {
    CartInitRef cart_ref{};
    CartInitRef path_ref{};
    uint8_t cart_loaded{};
    uint8_t cart_starting{};
    int32_t cart_tick{};
    uint32_t cart_area_begin{};
    uint32_t cart_area_end{};
    uint32_t cart_area_limit{};
    uint32_t cart_type_begin{};
    uint32_t cart_type_end{};
    uint32_t cart_type_limit{};
    uint32_t path_name{};
    CartInitRef result{};
    /// Index into cart_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cart_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CartInitCase cart_init_cases[] = {
    {{cart_init_cart, 0},
     {cart_init_path, 0},
     1u,
     2u,
     33,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     0u,
     {cart_init_cart, 0},
     0,
     20,
     0,
     1},
    {{cart_init_cart, 0},
     {cart_init_path, 0},
     1u,
     2u,
     33,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     7827310u,
     {cart_init_cart, 0},
     20,
     23,
     1,
     1},
    {{cart_init_cart, 0},
     {cart_init_path, 0},
     1u,
     2u,
     33,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     8888u,
     1162690894u,
     {cart_init_cart, 0},
     43,
     24,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CartInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CartInitChange cart_init_changes[] = {
    {cart_init_cart, 0, 0x10},   {cart_init_cart, 1, 0xfb},   {cart_init_cart, 2, 0xea},
    {cart_init_cart, 4, 0x00},   {cart_init_cart, 261, 0x00}, {cart_init_cart, 264, 0x00},
    {cart_init_cart, 268, 0x38}, {cart_init_cart, 272, 0x00}, {cart_init_cart, 273, 0x00},
    {cart_init_cart, 276, 0x00}, {cart_init_cart, 277, 0x00}, {cart_init_cart, 280, 0x00},
    {cart_init_cart, 281, 0x00}, {cart_init_cart, 288, 0x38}, {cart_init_cart, 292, 0x00},
    {cart_init_cart, 293, 0x00}, {cart_init_cart, 296, 0x00}, {cart_init_cart, 297, 0x00},
    {cart_init_cart, 300, 0x00}, {cart_init_cart, 301, 0x00}, {cart_init_cart, 0, 0x10},
    {cart_init_cart, 1, 0xfb},   {cart_init_cart, 2, 0xea},   {cart_init_cart, 4, 0x00},
    {cart_init_cart, 5, 0x6e},   {cart_init_cart, 6, 0x6f},   {cart_init_cart, 7, 0x77},
    {cart_init_cart, 261, 0x00}, {cart_init_cart, 264, 0x00}, {cart_init_cart, 268, 0x38},
    {cart_init_cart, 272, 0x00}, {cart_init_cart, 273, 0x00}, {cart_init_cart, 276, 0x00},
    {cart_init_cart, 277, 0x00}, {cart_init_cart, 280, 0x00}, {cart_init_cart, 281, 0x00},
    {cart_init_cart, 288, 0x38}, {cart_init_cart, 292, 0x00}, {cart_init_cart, 293, 0x00},
    {cart_init_cart, 296, 0x00}, {cart_init_cart, 297, 0x00}, {cart_init_cart, 300, 0x00},
    {cart_init_cart, 301, 0x00}, {cart_init_cart, 0, 0x10},   {cart_init_cart, 1, 0xfb},
    {cart_init_cart, 2, 0xea},   {cart_init_cart, 4, 0x00},   {cart_init_cart, 5, 0x4e},
    {cart_init_cart, 6, 0x41},   {cart_init_cart, 7, 0x4d},   {cart_init_cart, 8, 0x45},
    {cart_init_cart, 261, 0x00}, {cart_init_cart, 264, 0x00}, {cart_init_cart, 268, 0x38},
    {cart_init_cart, 272, 0x00}, {cart_init_cart, 273, 0x00}, {cart_init_cart, 276, 0x00},
    {cart_init_cart, 277, 0x00}, {cart_init_cart, 280, 0x00}, {cart_init_cart, 281, 0x00},
    {cart_init_cart, 288, 0x38}, {cart_init_cart, 292, 0x00}, {cart_init_cart, 293, 0x00},
    {cart_init_cart, 296, 0x00}, {cart_init_cart, 297, 0x00}, {cart_init_cart, 300, 0x00},
    {cart_init_cart, 301, 0x00},
};

enum CartInitCalled : uint8_t { cart_init_calls_read };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CartInitCall {
    CartInitCalled called{};
    uint8_t argument_count{};
    CartInitRef arguments[1]{};
    CartInitRef result{};
};

inline constexpr CartInitCall cart_init_calls[] = {
    {cart_init_calls_read, 1, {{cart_init_cart, 0}}, {-1, 0}},
    {cart_init_calls_read, 1, {{cart_init_cart, 0}}, {-1, 0}},
    {cart_init_calls_read, 1, {{cart_init_cart, 0}}, {-1, 0}},
};

// End of reference cases nvpzkyxtpj.
// Reference cases, generated: set jjmrhkszrm, 3 cases. Do not edit by hand.
enum CartReadBuffer : int8_t { cart_read_cart, cart_read_handle, cart_read_store };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CartReadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CartReadCase {
    CartReadRef cart_ref{};
    uint32_t cart_path{};
    /// Index into cart_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cart_read_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CartReadCase cart_read_cases[] = {
    {{cart_read_cart, 0}, 6517345u, 0, 0, 0, 1},
    {{cart_read_cart, 0}, 6517345u, 0, 0, 1, 3},
    {{cart_read_cart, 0}, 6517345u, 0, 2, 4, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CartReadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CartReadChange cart_read_changes[] = {
    {cart_read_cart, 285, 0x13},
    {cart_read_cart, 287, 0x38},
};

enum CartReadCalled : uint8_t {
    cart_read_calls_open,
    cart_read_calls_read,
    cart_read_calls_alloc,
    cart_read_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CartReadCall {
    CartReadCalled called{};
    uint8_t argument_count{};
    CartReadRef arguments[3]{};
    CartReadRef result{};
};

inline constexpr CartReadCall cart_read_calls[] = {
    {cart_read_calls_open, 1, {{cart_read_cart, 5}}, {-1, 0}},
    {cart_read_calls_open, 1, {{cart_read_cart, 5}}, {cart_read_handle, 0}},
    {cart_read_calls_read, 3, {{cart_read_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {cart_read_calls_close, 1, {{cart_read_handle, 0}}, {-1, 0}},
    {cart_read_calls_open, 1, {{cart_read_cart, 5}}, {cart_read_handle, 0}},
    {cart_read_calls_read, 3, {{cart_read_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {cart_read_calls_read, 3, {{cart_read_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {cart_read_calls_read, 3, {{cart_read_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {cart_read_calls_alloc, 1, {{-1, 16}}, {cart_read_store, 0}},
    {cart_read_calls_close, 1, {{cart_read_handle, 0}}, {-1, 0}},
};

// End of reference cases jjmrhkszrm.
// Reference cases, generated: set ymyqttswqp, 1 case. Do not edit by hand.
enum NewCountsBuffer : int8_t {
    new_counts_cart,
    new_counts_unit,
    new_counts_areas,
    new_counts_first,
    new_counts_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NewCountsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NewCountsCase {
    NewCountsRef cart_ref{};
    NewCountsRef unit_ref{};
    NewCountsRef cart_first{};
    NewCountsRef cart_last{};
    uint16_t unit_type{};
    uint8_t unit_credit{};
    uint8_t unit_seat{};
    /// Index into new_counts_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into new_counts_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NewCountsCase new_counts_cases[] = {
    {{new_counts_cart, 0},
     {new_counts_unit, 0},
     {new_counts_areas, 0},
     {new_counts_areas, 392},
     5324u,
     9u,
     0u,
     0,
     22,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NewCountsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NewCountsChange new_counts_changes[] = {
    {new_counts_areas, 93, 0x18},  {new_counts_areas, 95, 0x38},  {new_counts_areas, 96, 0x06},
    {new_counts_areas, 97, 0x18},  {new_counts_areas, 99, 0x38},  {new_counts_areas, 100, 0x06},
    {new_counts_areas, 101, 0x18}, {new_counts_areas, 103, 0x38}, {new_counts_areas, 365, 0x17},
    {new_counts_areas, 367, 0x38}, {new_counts_areas, 368, 0x06}, {new_counts_areas, 369, 0x17},
    {new_counts_areas, 371, 0x38}, {new_counts_areas, 372, 0x06}, {new_counts_areas, 373, 0x17},
    {new_counts_areas, 375, 0x38}, {new_counts_first, 0, 0xcc},   {new_counts_first, 1, 0x14},
    {new_counts_first, 2, 0x01},   {new_counts_second, 0, 0xcc},  {new_counts_second, 1, 0x14},
    {new_counts_second, 2, 0x01},
};

enum NewCountsCalled : uint8_t { new_counts_calls_reserve, new_counts_calls_drop };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NewCountsCall {
    NewCountsCalled called{};
    uint8_t argument_count{};
    NewCountsRef arguments[1]{};
    NewCountsRef result{};
};

inline constexpr NewCountsCall new_counts_calls[] = {
    {new_counts_calls_reserve, 1, {{-1, 6}}, {new_counts_first, 0}},
    {new_counts_calls_drop, 1, {{-1, 0}}, {-1, 0}},
    {new_counts_calls_reserve, 1, {{-1, 6}}, {new_counts_second, 0}},
    {new_counts_calls_drop, 1, {{-1, 0}}, {-1, 0}},
};

// End of reference cases ymyqttswqp.
// Reference cases, generated: set zmzzhwtpkk, 2 cases. Do not edit by hand.
enum ReadRowsBuffer : int8_t {
    read_rows_cart,
    read_rows_handle,
    read_rows_store,
    read_rows_definition,
    read_rows_rows,
    read_rows_expanded
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadRowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadRowsCase {
    ReadRowsRef cart_ref{};
    uint32_t cart_path{};
    int16_t definition_width{};
    int16_t definition_depth{};
    /// Index into read_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadRowsCase read_rows_cases[] = {
    {{read_rows_cart, 0}, 6517345u, -4, 6, 0, 21, 0, 17},
    {{read_rows_cart, 0}, 6517345u, 3, 5, 21, 49, 17, 28},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadRowsChange read_rows_changes[] = {
    {read_rows_cart, 285, 0x13},     {read_rows_cart, 287, 0x38},
    {read_rows_store, 5, 0x17},      {read_rows_store, 7, 0x38},
    {read_rows_store, 8, 0x40},      {read_rows_store, 9, 0x18},
    {read_rows_store, 11, 0x38},     {read_rows_store, 12, 0x40},
    {read_rows_store, 13, 0x18},     {read_rows_store, 15, 0x38},
    {read_rows_rows, 66, 0x80},      {read_rows_rows, 67, 0x3f},
    {read_rows_rows, 288, 0x26},     {read_rows_rows, 292, 0x5c},
    {read_rows_rows, 296, 0x71},     {read_rows_rows, 300, 0x04},
    {read_rows_rows, 304, 0x07},     {read_rows_rows, 310, 0x70},
    {read_rows_rows, 311, 0xff},     {read_rows_rows, 314, 0x01},
    {read_rows_rows, 318, 0x20},     {read_rows_cart, 285, 0x13},
    {read_rows_cart, 287, 0x38},     {read_rows_store, 5, 0x1a},
    {read_rows_store, 7, 0x38},      {read_rows_store, 8, 0x80},
    {read_rows_store, 9, 0x1c},      {read_rows_store, 11, 0x38},
    {read_rows_store, 12, 0x80},     {read_rows_store, 13, 0x1c},
    {read_rows_store, 15, 0x38},     {read_rows_rows, 0, 0x41},
    {read_rows_rows, 64, 0x41},      {read_rows_rows, 66, 0xc0},
    {read_rows_rows, 67, 0x7f},      {read_rows_rows, 288, 0x26},
    {read_rows_rows, 292, 0x5c},     {read_rows_rows, 296, 0x71},
    {read_rows_rows, 300, 0x04},     {read_rows_rows, 304, 0x07},
    {read_rows_rows, 310, 0xa8},     {read_rows_rows, 311, 0xff},
    {read_rows_rows, 314, 0x01},     {read_rows_rows, 318, 0x18},
    {read_rows_expanded, 0, 0x41},   {read_rows_expanded, 64, 0x41},
    {read_rows_expanded, 66, 0xc0},  {read_rows_expanded, 67, 0x7f},
    {read_rows_expanded, 288, 0x26}, {read_rows_expanded, 292, 0x5c},
    {read_rows_expanded, 296, 0x71}, {read_rows_expanded, 300, 0x04},
    {read_rows_expanded, 304, 0x07}, {read_rows_expanded, 310, 0xa8},
    {read_rows_expanded, 311, 0xff}, {read_rows_expanded, 314, 0x01},
    {read_rows_expanded, 318, 0x18}, {read_rows_expanded, 320, 0x41},
    {read_rows_expanded, 384, 0x41}, {read_rows_expanded, 386, 0xc0},
    {read_rows_expanded, 387, 0x7f}, {read_rows_expanded, 608, 0x26},
    {read_rows_expanded, 612, 0x5c}, {read_rows_expanded, 616, 0x71},
    {read_rows_expanded, 620, 0x04}, {read_rows_expanded, 624, 0x07},
    {read_rows_expanded, 630, 0xa8}, {read_rows_expanded, 631, 0xff},
    {read_rows_expanded, 634, 0x01}, {read_rows_expanded, 638, 0x18},
};

enum ReadRowsCalled : uint8_t {
    read_rows_calls_open,
    read_rows_calls_read,
    read_rows_calls_keep,
    read_rows_calls_alloc,
    read_rows_calls_lookup,
    read_rows_calls_snap,
    read_rows_calls_free,
    read_rows_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadRowsCall {
    ReadRowsCalled called{};
    uint8_t argument_count{};
    ReadRowsRef arguments[4]{};
    ReadRowsRef result{};
};

inline constexpr ReadRowsCall read_rows_calls[] = {
    {read_rows_calls_open, 1, {{read_rows_cart, 5}}, {read_rows_handle, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 256}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_keep, 4, {{read_rows_cart, 288}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_alloc, 1, {{-1, 16}}, {read_rows_store, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 568}}, {-1, 0}},
    {read_rows_calls_lookup, 1, {{-2, 0}}, {read_rows_definition, 0}},
    {read_rows_calls_snap, 2, {{read_rows_definition, 0}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_alloc, 1, {{-1, 320}}, {read_rows_rows, 0}},
    {read_rows_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {read_rows_calls_close, 1, {{read_rows_handle, 0}}, {-1, 0}},
    {read_rows_calls_open, 1, {{read_rows_cart, 5}}, {read_rows_handle, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 256}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_keep, 4, {{read_rows_cart, 288}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 256}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_keep, 4, {{read_rows_cart, 288}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {read_rows_calls_alloc, 1, {{-1, 16}}, {read_rows_store, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 568}}, {-1, 0}},
    {read_rows_calls_lookup, 1, {{-2, 0}}, {read_rows_definition, 0}},
    {read_rows_calls_snap, 2, {{read_rows_definition, 0}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_alloc, 1, {{-1, 320}}, {read_rows_rows, 0}},
    {read_rows_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {read_rows_calls_read, 3, {{read_rows_handle, 0}, {-2, 0}, {-1, 568}}, {-1, 0}},
    {read_rows_calls_lookup, 1, {{-2, 0}}, {read_rows_definition, 0}},
    {read_rows_calls_snap, 2, {{read_rows_definition, 0}, {-2, 0}}, {-1, 0}},
    {read_rows_calls_alloc, 1, {{-1, 640}}, {read_rows_expanded, 0}},
    {read_rows_calls_free, 1, {{read_rows_rows, 0}}, {-1, 0}},
    {read_rows_calls_close, 1, {{read_rows_handle, 0}}, {-1, 0}},
};

// End of reference cases zmzzhwtpkk.
// Reference cases, generated: set mzhzkxykpg, 6 cases. Do not edit by hand.
enum ScalesBuffer : int8_t { scales_cart, scales_unit, scales_def, scales_types };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScalesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScalesCase {
    ScalesRef cart_ref{};
    ScalesRef unit_ref{};
    ScalesRef cart_begin{};
    ScalesRef cart_end{};
    uint16_t unit_type{};
    ScalesRef unit_definition{};
    /// Bit pattern.
    uint32_t unit_attack{};
    /// Bit pattern.
    uint32_t unit_armor{};
    int32_t unit_experience{};
    int32_t def_step{};
    uint16_t types_id0{};
    int32_t types_armor0{};
    int32_t types_attack0{};
    int32_t types_level0{};
    uint16_t types_id1{};
    int32_t types_armor1{};
    int32_t types_attack1{};
    int32_t types_level1{};
    uint16_t types_id2{};
    int32_t types_armor2{};
    int32_t types_attack2{};
    int32_t types_level2{};
    /// Index into scales_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScalesCase scales_cases[] = {
    {{scales_cart, 0},
     {-1, 0},
     {scales_types, 0},
     {scales_types, 150},
     0u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     0,
     0},
    {{scales_cart, 0},
     {scales_unit, 0},
     {scales_types, 0},
     {scales_types, 0},
     1u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     0,
     4},
    {{scales_cart, 0},
     {scales_unit, 0},
     {scales_types, 0},
     {scales_types, 150},
     3u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     4,
     4},
    {{scales_cart, 0},
     {scales_unit, 0},
     {scales_types, 0},
     {scales_types, 150},
     4u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     8,
     9},
    {{scales_cart, 0},
     {scales_unit, 0},
     {scales_types, 0},
     {scales_types, 100},
     65535u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     17,
     12},
    {{scales_cart, 0},
     {scales_unit, 0},
     {scales_types, 0},
     {scales_types, 150},
     65535u,
     {scales_def, 0},
     0x40200000u,
     0xc0a00000u,
     -93,
     97,
     4u,
     -135,
     327,
     -4,
     65535u,
     2147483401,
     123456789,
     6,
     65535u,
     54,
     87,
     2,
     29,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScalesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScalesChange scales_changes[] = {
    {scales_unit, 234, 0x80}, {scales_unit, 235, 0x3f}, {scales_unit, 238, 0x80},
    {scales_unit, 239, 0x3f}, {scales_unit, 234, 0x80}, {scales_unit, 235, 0x3f},
    {scales_unit, 238, 0x80}, {scales_unit, 239, 0x3f}, {scales_unit, 232, 0xae},
    {scales_unit, 233, 0x47}, {scales_unit, 234, 0x51}, {scales_unit, 236, 0xcd},
    {scales_unit, 237, 0xcc}, {scales_unit, 238, 0xac}, {scales_unit, 239, 0xbf},
    {scales_unit, 240, 0xad}, {scales_unit, 241, 0xfe}, {scales_unit, 232, 0x3f},
    {scales_unit, 233, 0xb4}, {scales_unit, 234, 0x96}, {scales_unit, 235, 0x49},
    {scales_unit, 236, 0x09}, {scales_unit, 237, 0xd7}, {scales_unit, 238, 0xa3},
    {scales_unit, 239, 0x4b}, {scales_unit, 240, 0x76}, {scales_unit, 241, 0x02},
    {scales_unit, 242, 0x00}, {scales_unit, 243, 0x00}, {scales_unit, 232, 0x3f},
    {scales_unit, 233, 0xb4}, {scales_unit, 234, 0x96}, {scales_unit, 235, 0x49},
    {scales_unit, 236, 0x09}, {scales_unit, 237, 0xd7}, {scales_unit, 238, 0xa3},
    {scales_unit, 239, 0x4b}, {scales_unit, 240, 0x76}, {scales_unit, 241, 0x02},
    {scales_unit, 242, 0x00}, {scales_unit, 243, 0x00},
};

// End of reference cases mzhzkxykpg.
// Reference cases, generated: set zqnqswwvgw, 9 cases. Do not edit by hand.
enum UnitCountsBuffer : int8_t {
    unit_counts_cart,
    unit_counts_unit,
    unit_counts_areas,
    unit_counts_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitCountsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitCountsCase {
    UnitCountsRef cart_ref{};
    UnitCountsRef unit_ref{};
    UnitCountsRef cart_first{};
    UnitCountsRef cart_last{};
    uint16_t unit_type{};
    uint8_t unit_credit{};
    uint8_t unit_seat{};
    UnitCountsRef areas_start0{};
    UnitCountsRef areas_stop0{};
    UnitCountsRef areas_cap0{};
    UnitCountsRef areas_start1{};
    UnitCountsRef areas_stop1{};
    UnitCountsRef areas_cap1{};
    UnitCountsRef areas_start2{};
    UnitCountsRef areas_stop2{};
    UnitCountsRef areas_cap2{};
    UnitCountsRef areas_start3{};
    UnitCountsRef areas_stop3{};
    UnitCountsRef areas_cap3{};
    uint16_t list_id0{};
    uint16_t list_type0{};
    uint32_t list_count0{};
    uint16_t list_id1{};
    uint16_t list_type1{};
    uint32_t list_count1{};
    uint16_t list_id2{};
    uint16_t list_type2{};
    uint32_t list_count2{};
    uint16_t list_id3{};
    uint16_t list_type3{};
    uint32_t list_count3{};
    /// Index into unit_counts_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr UnitCountsCase unit_counts_cases[] = {
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 0},
     34567u,
     0u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     0,
     0},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 784},
     34567u,
     0u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     0,
     9},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 784},
     42u,
     0u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     9,
     12},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 392},
     34567u,
     9u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     21,
     4},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 784},
     34567u,
     10u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     25,
     5},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 392},
     34567u,
     0u,
     10u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     30,
     3},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 784},
     34567u,
     255u,
     10u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     33,
     0},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 392},
     1u,
     0u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     33,
     4},
    {{unit_counts_cart, 0},
     {unit_counts_unit, 0},
     {unit_counts_areas, 0},
     {unit_counts_areas, 784},
     0u,
     0u,
     9u,
     {unit_counts_list, 0},
     {unit_counts_list, 12},
     {unit_counts_list, 24},
     {unit_counts_list, 24},
     {unit_counts_list, 36},
     {unit_counts_list, 48},
     {unit_counts_list, 48},
     {unit_counts_list, 60},
     {unit_counts_list, 72},
     {unit_counts_list, 72},
     {unit_counts_list, 84},
     {unit_counts_list, 96},
     1u,
     34567u,
     65535u,
     2u,
     34567u,
     4294967295u,
     3u,
     34567u,
     65557u,
     4u,
     34567u,
     65568u,
     37,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitCountsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UnitCountsChange unit_counts_changes[] = {
    {unit_counts_list, 8, 0x00},    {unit_counts_list, 9, 0x00},    {unit_counts_list, 10, 0x01},
    {unit_counts_list, 32, 0x00},   {unit_counts_list, 33, 0x00},   {unit_counts_list, 34, 0x00},
    {unit_counts_list, 35, 0x00},   {unit_counts_list, 56, 0x16},   {unit_counts_list, 80, 0x21},
    {unit_counts_areas, 80, 0x12},  {unit_counts_areas, 384, 0x2a}, {unit_counts_areas, 472, 0x42},
    {unit_counts_areas, 776, 0x5a}, {unit_counts_list, 12, 0x2a},   {unit_counts_list, 14, 0x01},
    {unit_counts_list, 36, 0x2a},   {unit_counts_list, 38, 0x01},   {unit_counts_list, 60, 0x2a},
    {unit_counts_list, 62, 0x01},   {unit_counts_list, 84, 0x2a},   {unit_counts_list, 86, 0x01},
    {unit_counts_list, 32, 0x00},   {unit_counts_list, 33, 0x00},   {unit_counts_list, 34, 0x00},
    {unit_counts_list, 35, 0x00},   {unit_counts_list, 32, 0x00},   {unit_counts_list, 33, 0x00},
    {unit_counts_list, 34, 0x00},   {unit_counts_list, 35, 0x00},   {unit_counts_list, 80, 0x21},
    {unit_counts_list, 8, 0x00},    {unit_counts_list, 9, 0x00},    {unit_counts_list, 10, 0x01},
    {unit_counts_areas, 384, 0x2a}, {unit_counts_list, 2, 0x01},    {unit_counts_list, 36, 0x01},
    {unit_counts_list, 38, 0x01},   {unit_counts_areas, 80, 0x12},  {unit_counts_areas, 384, 0x2a},
    {unit_counts_areas, 472, 0x42}, {unit_counts_areas, 776, 0x5a}, {unit_counts_list, 14, 0x01},
    {unit_counts_list, 38, 0x01},   {unit_counts_list, 62, 0x01},   {unit_counts_list, 86, 0x01},
};
// End of reference cases zqnqswwvgw.

void test_percentages() {
    for (const auto& c : scales_cases) {
        ScenarioType types[] = {
            {{}, c.types_id0, 0, c.types_armor0, c.types_attack0, c.types_level0},
            {{}, c.types_id1, 0, c.types_armor1, c.types_attack1, c.types_level1},
            {{}, c.types_id2, 0, c.types_armor2, c.types_attack2, c.types_level2}
        };
        ScenarioScript cart{};
        cart.types = types;
        cart.type_count = static_cast<size_t>(c.cart_end.offset / 50);
        KingdomsUnit unit{};
        unit.type_index = c.unit_type;
        unit.attack_scale = std::bit_cast<float>(c.unit_attack);
        unit.armor_scale = std::bit_cast<float>(c.unit_armor);
        unit.experience = c.unit_experience;
        KingdomsUnitDef def{};
        def.experience = static_cast<uint32_t>(c.def_step);
        auto expected = std::bit_cast<std::array<uint8_t, sizeof unit>>(unit);
        for (const auto& change :
             std::span{scales_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == scales_unit);
            expected[change.offset] = change.value;
        }
        sim_apply_scenario_scales(cart, c.unit_ref.buffer == scales_unit ? &unit : nullptr, def);
        OA_CHECK(std::memcmp(expected.data(), &unit, expected.size()) == 0);
    }
}

void test_seat_totals() {
    for (const auto& c : unit_counts_cases) {
        ScenarioScript cart{};
        map::AreaLoadRecord areas[2]{};
        cart.areas = areas;
        cart.area_count = static_cast<int32_t>(c.cart_last.offset / 392);
        std::array<ScenarioCount, 16> list{};
        cart.counts = list;
        cart.counts_used = 16;
        const UnitCountsRef starts[] = {
            c.areas_start0, c.areas_start1, c.areas_start2, c.areas_start3
        };
        const UnitCountsRef stops[] = {c.areas_stop0, c.areas_stop1, c.areas_stop2, c.areas_stop3};
        const UnitCountsRef caps[] = {c.areas_cap0, c.areas_cap1, c.areas_cap2, c.areas_cap3};
        const uint16_t ids[] = {c.list_id0, c.list_id1, c.list_id2, c.list_id3};
        const uint16_t types[] = {c.list_type0, c.list_type1, c.list_type2, c.list_type3};
        const uint32_t totals[] = {c.list_count0, c.list_count1, c.list_count2, c.list_count3};
        for (size_t i = 0; i < 4; ++i) {
            auto& slots = areas[i / 2].head.slots;
            auto& words = i % 2 == 0 ? slots[0].first : slots[9].second;
            words = {
                static_cast<int32_t>(starts[i].offset),
                static_cast<int32_t>(stops[i].offset),
                static_cast<int32_t>(caps[i].offset)
            };
            list[4 * i].type_index = ids[i];
            list[4 * i + 1] = {types[i], totals[i]};
        }
        KingdomsUnit unit{};
        unit.type_index = c.unit_type;
        unit.credit_seat = c.unit_credit;
        unit.seat_byte = c.unit_seat;
        auto expected = std::bit_cast<std::array<uint8_t, 96>>(list);
        auto headers =
            std::bit_cast<std::array<uint8_t, 784>>(std::array{areas[0].head, areas[1].head});
        for (const auto& change :
             std::span{unit_counts_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == unit_counts_areas)
                headers[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == unit_counts_list);
                expected[change.offset] = change.value;
            }
        }
        sim_count_scenario_unit(cart, unit);
        OA_CHECK(std::memcmp(expected.data(), list.data(), expected.size()) == 0);
        OA_CHECK(std::memcmp(headers.data(), &areas[0].head, 392) == 0);
        OA_CHECK(std::memcmp(headers.data() + 392, &areas[1].head, 392) == 0);
    }
    for (const auto& c : new_counts_cases) {
        map::AreaLoadRecord area{};
        ScenarioScript cart{};
        cart.areas = &area;
        cart.area_count = static_cast<int32_t>(c.cart_last.offset / 392);
        std::array<ScenarioCount, 2> counts{};
        cart.counts = counts;
        cart.definition_count = 1;
        KingdomsUnit unit{};
        unit.type_index = c.unit_type;
        unit.credit_seat = c.unit_credit;
        unit.seat_byte = c.unit_seat;
        std::array<uint8_t, 12> expected{};
        for (const auto& change :
             std::span{new_counts_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == new_counts_first || change.buffer == new_counts_second)
                expected[change.offset + (change.buffer == new_counts_first ? 0 : 6)] =
                    change.value;
        }
        sim_count_scenario_unit(cart, unit);
        OA_CHECK(cart.counts_used == 2);
        OA_CHECK(std::memcmp(expected.data(), counts.data(), expected.size()) == 0);
        const auto first = area.head.slots[9].first;
        const auto second = area.head.slots[0].second;
        OA_CHECK(
            first.begin == 0 && first.end == new_counts_calls[c.first_call].arguments[0].offset &&
            first.cap == first.end
        );
        OA_CHECK(
            second.begin == first.end &&
            second.end - second.begin == new_counts_calls[c.first_call + 2].arguments[0].offset &&
            second.cap == second.end
        );
    }
}

struct FileTrace {
    std::vector<uint8_t> bytes{};
    std::vector<int32_t> sizes{};
    size_t cursor{};
    std::string opened{};
    int opens{};
    int closes{};
    int lookups{};
    KingdomsUnitDef def{};

    void append(uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<uint8_t>(value >> shift));
    }

    void bind(ScenarioScript& cart) {
        cart.files.context = this;
        cart.files.open_file = [](void* context, const char* path) -> void* {
            auto& t = *static_cast<FileTrace*>(context);
            t.opened = path;
            ++t.opens;
            return t.bytes.empty() ? nullptr : context;
        };
        cart.files.read_file = [](void* context, void* file, void* out, int32_t size) {
            auto& t = *static_cast<FileTrace*>(context);
            OA_CHECK(context == file && t.opens == 1 && t.closes == 0);
            t.sizes.push_back(size);
            const auto length = static_cast<size_t>(size);
            OA_CHECK(length <= t.bytes.size() - t.cursor);
            if (length <= t.bytes.size() - t.cursor) {
                std::memcpy(out, t.bytes.data() + t.cursor, length);
                t.cursor += length;
            }
        };
        cart.files.close_file = [](void* context, void* file) {
            auto& t = *static_cast<FileTrace*>(context);
            OA_CHECK(context == file && t.cursor == t.bytes.size());
            ++t.closes;
        };
        cart.find_definition = [](void* context, const char* name) -> const KingdomsUnitDef* {
            auto& t = *static_cast<FileTrace*>(context);
            OA_CHECK(std::strcmp(name, t.def.footprint_x < 0 ? "" : "A") == 0);
            OA_CHECK(t.lookups == snap_count && t.closes == 0);
            ++t.lookups;
            return &t.def;
        };
    }
};

void test_file_rows() {
    const uint32_t versions[] = {0, 0x40000000u, 0xffc00000u};
    size_t which = 0;
    for (const auto& c : cart_read_cases) {
        FileTrace t{};
        ScenarioScript cart{};
        t.bind(cart);
        std::memcpy(cart.path, &c.cart_path, 4);
        const auto version = versions[which++];
        if (version)
            t.append(version);
        if (version == 0xffc00000u) {
            t.append(version);
            t.append(version);
        }
        sim_read_scenario_file(cart);
        OA_CHECK(t.opens == 1 && t.opened == "arc");
        size_t reads = 0;
        int closes = 0;
        for (const auto& call : std::span{cart_read_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == cart_read_calls_read) {
                OA_CHECK(reads < t.sizes.size() && t.sizes[reads] == call.arguments[2].offset);
                ++reads;
            }
            if (call.called == cart_read_calls_close)
                ++closes;
        }
        OA_CHECK(t.sizes.size() == reads && t.closes == closes);
        bool allocated = false;
        for (const auto& change :
             std::span{cart_read_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(
                change.buffer == cart_read_cart && change.offset >= 284 && change.offset < 288
            );
            allocated |= change.value != 0;
        }
        OA_CHECK(cart.units_ready == allocated);
        OA_CHECK(cart.type_count == 0 && cart.unit_count == 0);
    }
    uint32_t count = 0;
    for (const auto& c : read_rows_cases) {
        ++count;
        const uint32_t version = count == 1 ? 0x3f800000u : 0x7fc00041u;
        FileTrace t{};
        t.def.footprint_x = c.definition_width;
        t.def.footprint_z = c.definition_depth;
        t.append(version);
        t.append(count);
        for (uint32_t i = 0; i < count; ++i) {
            t.append(version);
            t.bytes.resize(t.bytes.size() + 252);
            for (int k = 0; k < 4; ++k)
                t.append(version);
        }
        t.append(count);
        for (uint32_t i = 0; i < count; ++i) {
            t.append(version);
            t.bytes.resize(t.bytes.size() + 508);
            for (uint32_t v : {65529u, 0u, 32767u, 7u, 38u, 92u, 113u, 0u, 4u, 0u, 0u, 0u, 0u, 0u})
                t.append(v);
        }
        ScenarioScript cart{};
        t.bind(cart);
        ScenarioType types[2]{};
        ScenarioUnit units[2]{};
        cart.types = types;
        cart.units = units;
        cart.unit_count = 2;
        std::memcpy(cart.path, &c.cart_path, 4);
        snap_count = 0;
        snap_height = 65536;
        sim_read_scenario_file(cart);
        OA_CHECK(t.opens == 1 && t.opened == "arc" && t.closes == 1);
        size_t reads = 0;
        size_t kept = 0;
        int snapped = 0;
        for (const auto& call : std::span{read_rows_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == read_rows_calls_read) {
                OA_CHECK(reads < t.sizes.size() && t.sizes[reads] == call.arguments[2].offset);
                ++reads;
            } else if (call.called == read_rows_calls_keep)
                ++kept;
            else if (call.called == read_rows_calls_snap)
                ++snapped;
        }
        OA_CHECK(t.sizes.size() == reads && t.lookups == snapped && snap_count == snapped);
        OA_CHECK(snapped_def == &t.def && cart.units_ready);
        OA_CHECK(cart.type_count == kept && cart.unit_count == static_cast<size_t>(snapped));
        for (size_t i = 0; i < kept; ++i) {
            OA_CHECK(std::strcmp(types[i].name, count == 1 ? "" : "A") == 0);
            OA_CHECK(
                types[i].health == static_cast<int32_t>(version) &&
                types[i].attack == static_cast<int32_t>(version)
            );
            OA_CHECK(
                types[i].armor == static_cast<int32_t>(version) &&
                types[i].level == static_cast<int32_t>(version)
            );
        }
        std::array<uint8_t, 640> expected{};
        for (const auto& change :
             std::span{read_rows_changes}.subspan(c.first_change, c.change_count))
            if (change.buffer == (count == 1 ? read_rows_rows : read_rows_expanded))
                expected[change.offset] = change.value;
        const auto rows = std::bit_cast<std::array<ScenarioUnit, 2>>(expected);
        for (size_t i = 0; i < count; ++i) {
            OA_CHECK(std::strcmp(units[i].name, rows[i].name) == 0);
            OA_CHECK(std::strcmp(units[i].instance, rows[i].instance) == 0);
            OA_CHECK(
                units[i].health == rows[i].health && units[i].armor == rows[i].armor &&
                units[i].attack == rows[i].attack
            );
            OA_CHECK(units[i].level == rows[i].level && units[i].seat == rows[i].seat);
            OA_CHECK(std::memcmp(&units[i].position, &rows[i].position, 12) == 0);
        }
        OA_CHECK(snapped_input.y == 0);
        OA_CHECK(snapped_input.x == rows[0].position.x && snapped_input.z == rows[0].position.z);
    }
}

#ifndef _WIN32
/// Checks the diagnostic as well as termination on an exhausted match store.
template <class F>
void expect_scenario_stop(const char* message, F operation) {
    int fds[2]{};
    if (pipe(fds) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const auto child = fork();
    if (child == 0) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        close(fds[1]);
        // Leave the crash reporter out of expected failures.
        std::signal(SIGABRT, [](int) { _exit(93); });
        operation();
        _exit(0);
    }
    close(fds[1]);
    char error[256]{};
    const auto n = read(fds[0], error, sizeof(error) - 1);
    close(fds[0]);
    int status = 0;
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 93);
    OA_CHECK(n > 0 && std::strstr(error, message) != nullptr);
}

void test_scenario_limits() {
    expect_scenario_stop("name", [] {
        ScenarioScript cart{};
        std::array<char, 257> path{};
        path.fill('a');
        path.back() = 0;
        sim_open_scenario_script(cart, path.data());
    });
    for (bool existing : {false, true}) {
        expect_scenario_stop("type counts", [existing] {
            map::AreaLoadRecord area{};
            ScenarioScript cart{};
            cart.area_count = 1;
            cart.areas = &area;
            cart.definition_count = 2;
            ScenarioCount counts[2]{};
            cart.counts = {counts, 1};
            if (existing)
                area.head.slots[0].second = {0, 6, 6};
            KingdomsUnit unit{};
            unit.type_index = 1;
            sim_count_scenario_unit(cart, unit);
        });
    }
    for (bool condition : {false, true}) {
        expect_scenario_stop(condition ? "condition" : "action", [condition] {
            map::AreaLoadRecord area{};
            RulePackingStore store{};
            store.seat = &area;
            map::KeptPair input{};
            map::PackedPair output{};
            input.first_count = condition ? 1 : 0;
            input.second_count = condition ? 0 : 1;
            sim_pack_rule(&store, &output, &input);
        });
    }
    expect_scenario_stop("scenario seat", [] {
        auto trace = std::make_unique<StartTrace>();
        trace->game.local_seat = 11;
        core::units::MissionHeader mission{3};
        trace->env.mission = &mission;
        trace->env.game = &trace->game;
        auto hooks = start_hooks(*trace);
        hooks.script.player_info = [](void*, const KingdomsPlayer&) -> const KingdomsPlayerInfo* {
            return nullptr;
        };
        uint32_t seed = 1;
        sim_start_scenario(trace->cart, seed, hooks);
    });
}
#endif

void test_scenario_storage() {
#ifndef _WIN32
    test_scenario_limits();
#endif
    test_percentages();
    test_seat_totals();
    test_file_rows();
    for (const auto& c : cart_init_cases) {
        FileTrace t{};
        ScenarioScript cart{};
        t.bind(cart);
        cart.counts_used = 17;
        cart.loaded = c.cart_loaded;
        cart.starting = c.cart_starting != 0;
        cart.last_second = static_cast<uint32_t>(c.cart_tick);
        cart.type_count = c.cart_type_end;
        cart.area_count = static_cast<int32_t>(c.cart_area_end);
        char path[5]{};
        std::memcpy(path, &c.path_name, 4);
        auto& result = sim_open_scenario_script(cart, path);
        OA_CHECK(&result == &cart && c.result.buffer == cart_init_cart);
        OA_CHECK(t.opens == static_cast<int>(c.call_count) && t.opened == path);
        OA_CHECK(cart_init_calls[c.first_call].arguments[0].buffer == cart_init_cart);
        std::array<char, 256> expected{};
        for (const auto& change :
             std::span{cart_init_changes}.subspan(c.first_change, c.change_count))
            if (change.offset >= 5 && change.offset < 261)
                expected[change.offset - 5] = static_cast<char>(change.value);
        OA_CHECK(std::memcmp(expected.data(), cart.path, 256) == 0);
        OA_CHECK(cart.loaded == 0 && !cart.starting && cart.last_second == 0);
        OA_CHECK(cart.type_count == 0 && cart.area_count == 0 && cart.counts_used == 0);
    }
    for (const auto& c : cart_drop_cases) {
        ScenarioScript cart{};
        map::AreaLoadRecord areas[2]{};
        cart.areas = areas;
        cart.area_count = static_cast<int32_t>(c.cart_last.offset / 392);
        cart.type_count = static_cast<size_t>(c.cart_end.offset / 50);
        for (auto& area : areas) {
            area.area_count = 1;
            area.packed_count = 1;
            area.head.slots[9].second.end = 6;
        }
        cart.counts_used = 4;
        sim_close_scenario_script(cart);
        OA_CHECK(cart.area_count == 0 && cart.type_count == 0 && cart.counts_used == 0);
        for (const auto& call : std::span{cart_drop_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == cart_drop_calls_members) {
                const auto& row = areas[call.arguments[0].offset / 392];
                OA_CHECK(
                    row.area_count == 0 && row.packed_count == 0 &&
                    row.head.slots[9].second.end == 0
                );
            }
        }
        if (c.cart_last.offset == 0)
            OA_CHECK(areas[0].area_count == 1);
        for (const auto& change :
             std::span{cart_drop_changes}.subspan(c.first_change, c.change_count))
            if (change.offset >= 272)
                OA_CHECK(change.value == 0);
    }
}
} // namespace

namespace oa::kingdoms::sim::core::pool {
/// Scenario starts must never issue a kill command.
void sim_kill_units_on_playing_seats(units::UnitEnv&, const DeathHooks&) {
    OA_CHECK(false);
}
} // namespace oa::kingdoms::sim::core::pool

namespace oa::kingdoms::sim::orders {
/// Orders belong to mission commands and must never run during setup.
void sim_parse_order_text(
    const OrderTextHooks&,
    KingdomsUnit&,
    const KingdomsUnitDef&,
    std::span<const int16_t>,
    const char*,
    const PlacedUnits&,
    int32_t
) noexcept {
    OA_CHECK(false);
}

/// Rejects order selection during setup.
uint8_t sim_choose_order_script(
    const OrderChoiceHooks&,
    const KingdomsGame&,
    const OrderChoiceView&,
    uint8_t,
    uint32_t,
    KingdomsUnit&,
    KingdomsUnit*,
    const OrderPoint*,
    uint32_t
) noexcept {
    OA_CHECK(false);
    return 0;
}

/// Rejects issuing orders during setup.
void order_issue_built(
    uint8_t,
    int32_t,
    KingdomsUnit&,
    KingdomsUnit*,
    const int32_t*,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    const int32_t*,
    const int32_t*,
    OrderQueueEnv&
) noexcept {
    OA_CHECK(false);
}
} // namespace oa::kingdoms::sim::orders

int main() {
    test_rule_packing();
    test_scenario_start();
    test_script_lifetime();
    test_scenario_storage();
    return oa::test::check_exit_status();
}

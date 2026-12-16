// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission string selection, starting units and condition storage.
#include "oa/kingdoms/sim/scenario/mission_units.hpp"

#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::scenario;
using namespace oa::kingdoms::sim::scenario::mission_units;

// Reference cases, generated: set xnntmmrrps, 6 cases. Do not edit by hand.
enum MissionTextBuffer : int8_t { mission_text_schema };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionTextCase {
    MissionTextRef self{};
    int32_t slot{};
    uint32_t schema_first{};
    uint32_t schema_profile{};
    uint32_t schema_last{};
    MissionTextRef result{};
};

inline constexpr MissionTextCase mission_text_cases[] = {
    {{mission_text_schema, 0}, 0, 6513249u, 32769u, 255u, {mission_text_schema, 260}},
    {{mission_text_schema, 0}, 1, 6513249u, 32769u, 255u, {-1, 0}},
    {{mission_text_schema, 0}, 6, 6513249u, 32769u, 255u, {mission_text_schema, 1796}},
    {{mission_text_schema, 0}, 7, 6513249u, 32769u, 255u, {-1, 0}},
    {{mission_text_schema, 0}, 8, 6513249u, 32769u, 255u, {mission_text_schema, 2308}},
    {{mission_text_schema, 0}, 0, 768u, 0u, 0u, {-1, 0}},
};

// End of reference cases xnntmmrrps.
// Reference cases, generated: set knhjkstpyr, 5 cases. Do not edit by hand.
enum ReleaseListsBuffer : int8_t { release_lists_lists };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseListsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseListsCase {
    ReleaseListsRef self{};
    uint32_t lists_victory[16]{};
    int32_t lists_wins{};
    uint32_t lists_defeat[16]{};
    int32_t lists_losses{};
    /// Index into release_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseListsCase release_lists_cases[] = {
    {{release_lists_lists, 0},
     {11u, 0u, 14u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3,
     {29u, 25u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     2,
     0,
     5},
    {{release_lists_lists, 0},
     {11u, 0u, 14u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     {29u, 25u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     5,
     0},
    {{release_lists_lists, 0},
     {11u, 0u, 14u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1,
     {29u, 25u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1,
     5,
     1},
    {{release_lists_lists, 0},
     {11u, 0u, 14u, 41u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1,
     {29u, 25u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -2,
     6,
     1},
    {{release_lists_lists, 0},
     {101u,
      102u,
      103u,
      104u,
      105u,
      106u,
      107u,
      108u,
      109u,
      110u,
      111u,
      112u,
      113u,
      114u,
      115u,
      116u},
     16,
     {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u},
     16,
     7,
     32},
};

enum ReleaseListsCalled : uint8_t { release_lists_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseListsCall {
    ReleaseListsCalled called{};
    uint8_t argument_count{};
    ReleaseListsRef arguments[1]{};
    ReleaseListsRef result{};
};

inline constexpr ReleaseListsCall release_lists_calls[] = {
    {release_lists_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 14}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 29}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 25}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 29}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 101}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 102}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 103}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 104}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 105}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 106}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 107}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 108}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 109}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 110}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 111}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 112}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 113}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 114}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 115}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 116}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 31}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 32}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 33}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 34}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 35}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 36}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 37}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 38}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 39}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 40}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 41}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 43}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 44}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {release_lists_calls_release, 1, {{-1, 46}}, {-1, 0}},
};

// End of reference cases knhjkstpyr.
// Reference cases, generated: set vxxjtnvymm, 19 cases. Do not edit by hand.
enum MissionSpawnBuffer : int8_t {
    mission_spawn_game,
    mission_spawn_mission,
    mission_spawn_rows,
    mission_spawn_kind,
    mission_spawn_live,
    mission_spawn_one,
    mission_spawn_two,
    mission_spawn_scratch
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionSpawnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionSpawnCase {
    const char* name{};
    MissionSpawnRef game_mission{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint32_t game_last_occupied{};
    uint8_t game_last_status{};
    uint8_t game_last_index{};
    uint32_t game_spare_occupied{};
    uint8_t game_spare_status{};
    MissionSpawnRef mission_rows{};
    int32_t mission_count{};
    uint32_t rows_type{};
    uint32_t rows_orders{};
    int32_t rows_point[3]{};
    uint16_t rows_heading{};
    int16_t rows_health{};
    int16_t rows_mana{};
    uint16_t rows_kills{};
    uint8_t rows_seat{};
    uint8_t rows_flags{};
    uint32_t rows_second_type{};
    uint32_t rows_second_orders{};
    uint8_t rows_second_seat{};
    uint16_t kind_id{};
    uint32_t live_damage{};
    uint32_t live_build_count{};
    MissionSpawnRef one_def{};
    /// Bit pattern.
    uint32_t one_max{};
    uint32_t one_flags{};
    MissionSpawnRef two_def{};
    /// Bit pattern.
    uint32_t two_max{};
    uint32_t two_flags{};
    MissionSpawnRef match{};
    /// Index into mission_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MissionSpawnCase mission_spawn_cases[] = {
    {"empty",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     0,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     0,
     0,
     0,
     2},
    {"both orders",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     10u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     0,
     20,
     2,
     10},
    {"no first order",
     {mission_spawn_mission, 0},
     256u,
     2u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     0u,
     {1638400, -31, 3604480},
     51302u,
     -1,
     125,
     45267u,
     1u,
     127u,
     2u,
     4u,
     10u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     20,
     20,
     12,
     9},
    {"no second order",
     {mission_spawn_mission, 0},
     256u,
     1u,
     11u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     32767,
     -15,
     45267u,
     1u,
     128u,
     2u,
     0u,
     10u,
     2u,
     4294906420u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     40,
     21,
     21,
     9},
    {"unknown then valid",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     10u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     61,
     3,
     30,
     7},
    {"failed placement",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     10u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     64,
     10,
     37,
     9},
    {"seat zero",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     0u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     74,
     0,
     46,
     3},
    {"seat eleven",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     11u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     74,
     0,
     49,
     3},
    {"unoccupied",
     {mission_spawn_mission, 0},
     0u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     74,
     0,
     52,
     3},
    {"absent",
     {mission_spawn_mission, 0},
     256u,
     1u,
     10u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     74,
     0,
     55,
     3},
    {"ordinary index",
     {mission_spawn_mission, 0},
     256u,
     2u,
     8u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     0,
     31,
     45267u,
     1u,
     129u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x42da999au,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     74,
     15,
     58,
     6},
    {"inactive",
     {mission_spawn_mission, 0},
     256u,
     0u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     89,
     0,
     64,
     3},
    {"watching",
     {mission_spawn_mission, 0},
     256u,
     4u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     89,
     0,
     67,
     3},
    {"unit with no orders",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     0u,
     {1638400, -31, 3604480},
     51302u,
     37,
     99,
     45267u,
     1u,
     1u,
     2u,
     4u,
     0u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x4300999au,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     89,
     15,
     70,
     5},
    {"empty build list",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     0u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     104,
     16,
     75,
     6},
    {"one build option",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     1u,
     128u,
     2u,
     4u,
     0u,
     2u,
     321u,
     1u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     120,
     16,
     81,
     6},
    {"fractional mana",
     {mission_spawn_mission, 0},
     256u,
     3u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     1,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     101,
     13,
     45267u,
     1u,
     255u,
     2u,
     4u,
     0u,
     2u,
     65535u,
     2u,
     {mission_spawn_live, 0},
     0x42923333u,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     136,
     17,
     87,
     6},
    {"both orders reversed",
     {mission_spawn_mission, 0},
     256u,
     1u,
     9u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     37,
     67,
     45267u,
     10u,
     128u,
     2u,
     4u,
     1u,
     2u,
     321u,
     2u,
     {mission_spawn_live, 0},
     0x431b8ccdu,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     153,
     20,
     93,
     10},
    {"zero maximum",
     {mission_spawn_mission, 0},
     256u,
     1u,
     11u,
     1u,
     3u,
     0u,
     1u,
     1u,
     {mission_spawn_rows, 0},
     2,
     1u,
     3u,
     {1638400, -31, 3604480},
     51302u,
     32767,
     -15,
     45267u,
     1u,
     128u,
     2u,
     0u,
     10u,
     2u,
     4294906420u,
     2u,
     {mission_spawn_live, 0},
     0x00000000u,
     2435007847u,
     {mission_spawn_live, 0},
     0x41f40000u,
     275783684u,
     {mission_spawn_game, 0},
     173,
     18,
     103,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionSpawnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissionSpawnChange mission_spawn_changes[] = {
    {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00},
    {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38},
    {mission_spawn_rows, 54, 0x18}, {mission_spawn_rows, 58, 0x03}, {mission_spawn_rows, 62, 0x38},
    {mission_spawn_one, 126, 0x66}, {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xdf},
    {mission_spawn_one, 217, 0x6f}, {mission_spawn_one, 218, 0xd0}, {mission_spawn_one, 219, 0x42},
    {mission_spawn_one, 254, 0xd3}, {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x76},
    {mission_spawn_one, 305, 0x65}, {mission_spawn_two, 305, 0x00}, {mission_spawn_rows, 14, 0x18},
    {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03},
    {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38}, {mission_spawn_rows, 54, 0x18},
    {mission_spawn_rows, 58, 0x03}, {mission_spawn_rows, 62, 0x38}, {mission_spawn_one, 126, 0x66},
    {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xcd}, {mission_spawn_one, 217, 0x8c},
    {mission_spawn_one, 218, 0x1b}, {mission_spawn_one, 219, 0x43}, {mission_spawn_one, 254, 0xd3},
    {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x25}, {mission_spawn_one, 269, 0x5c},
    {mission_spawn_two, 305, 0x00}, {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00},
    {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00},
    {mission_spawn_rows, 22, 0x38}, {mission_spawn_rows, 54, 0x18}, {mission_spawn_rows, 58, 0x03},
    {mission_spawn_rows, 62, 0x38}, {mission_spawn_one, 126, 0x66}, {mission_spawn_one, 127, 0xc8},
    {mission_spawn_one, 216, 0xf6}, {mission_spawn_one, 217, 0xa8}, {mission_spawn_one, 218, 0xba},
    {mission_spawn_one, 219, 0xc1}, {mission_spawn_one, 254, 0xd3}, {mission_spawn_one, 255, 0xb0},
    {mission_spawn_one, 268, 0x42}, {mission_spawn_one, 269, 0xfd}, {mission_spawn_one, 305, 0x65},
    {mission_spawn_two, 305, 0x00}, {mission_spawn_rows, 54, 0x18}, {mission_spawn_rows, 58, 0x03},
    {mission_spawn_rows, 62, 0x38}, {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00},
    {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00},
    {mission_spawn_rows, 22, 0x38}, {mission_spawn_rows, 54, 0x18}, {mission_spawn_rows, 58, 0x03},
    {mission_spawn_rows, 62, 0x38}, {mission_spawn_two, 305, 0x00}, {mission_spawn_rows, 14, 0x18},
    {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03},
    {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38}, {mission_spawn_one, 126, 0x66},
    {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0x31}, {mission_spawn_one, 217, 0x88},
    {mission_spawn_one, 218, 0x07}, {mission_spawn_one, 219, 0x42}, {mission_spawn_one, 254, 0xd3},
    {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 305, 0x65}, {mission_spawn_rows, 14, 0x18},
    {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03},
    {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38}, {mission_spawn_one, 126, 0x66},
    {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xc5}, {mission_spawn_one, 217, 0xa0},
    {mission_spawn_one, 218, 0xfe}, {mission_spawn_one, 219, 0x42}, {mission_spawn_one, 254, 0xd3},
    {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x76}, {mission_spawn_rows, 14, 0x18},
    {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03},
    {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38}, {mission_spawn_one, 126, 0x66},
    {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xdf}, {mission_spawn_one, 217, 0x6f},
    {mission_spawn_one, 218, 0xd0}, {mission_spawn_one, 219, 0x42}, {mission_spawn_one, 254, 0xd3},
    {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x76}, {mission_spawn_one, 305, 0x65},
    {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00},
    {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38},
    {mission_spawn_one, 126, 0x66}, {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xdf},
    {mission_spawn_one, 217, 0x6f}, {mission_spawn_one, 218, 0xd0}, {mission_spawn_one, 219, 0x42},
    {mission_spawn_one, 254, 0xd3}, {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x76},
    {mission_spawn_one, 305, 0x65}, {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00},
    {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00},
    {mission_spawn_rows, 22, 0x38}, {mission_spawn_one, 126, 0x66}, {mission_spawn_one, 127, 0xc8},
    {mission_spawn_one, 216, 0x49}, {mission_spawn_one, 217, 0x0c}, {mission_spawn_one, 218, 0x18},
    {mission_spawn_one, 219, 0x41}, {mission_spawn_one, 254, 0xd3}, {mission_spawn_one, 255, 0xb0},
    {mission_spawn_one, 268, 0x8e}, {mission_spawn_one, 269, 0x02}, {mission_spawn_one, 305, 0x65},
    {mission_spawn_rows, 14, 0x18}, {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00},
    {mission_spawn_rows, 18, 0x03}, {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38},
    {mission_spawn_rows, 54, 0x18}, {mission_spawn_rows, 58, 0x03}, {mission_spawn_rows, 62, 0x38},
    {mission_spawn_one, 126, 0x66}, {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 216, 0xdf},
    {mission_spawn_one, 217, 0x6f}, {mission_spawn_one, 218, 0xd0}, {mission_spawn_one, 219, 0x42},
    {mission_spawn_one, 254, 0xd3}, {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x76},
    {mission_spawn_one, 305, 0x65}, {mission_spawn_two, 305, 0x00}, {mission_spawn_rows, 14, 0x18},
    {mission_spawn_rows, 16, 0x00}, {mission_spawn_rows, 17, 0x00}, {mission_spawn_rows, 18, 0x03},
    {mission_spawn_rows, 19, 0x00}, {mission_spawn_rows, 22, 0x38}, {mission_spawn_rows, 54, 0x18},
    {mission_spawn_rows, 58, 0x03}, {mission_spawn_rows, 62, 0x38}, {mission_spawn_one, 126, 0x66},
    {mission_spawn_one, 127, 0xc8}, {mission_spawn_one, 219, 0x80}, {mission_spawn_one, 254, 0xd3},
    {mission_spawn_one, 255, 0xb0}, {mission_spawn_one, 268, 0x42}, {mission_spawn_one, 269, 0xfd},
    {mission_spawn_one, 305, 0x65}, {mission_spawn_two, 305, 0x00},
};

enum MissionSpawnCalled : uint8_t {
    mission_spawn_calls_reserve,
    mission_spawn_calls_lookup,
    mission_spawn_calls_snap,
    mission_spawn_calls_place,
    mission_spawn_calls_orders,
    mission_spawn_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionSpawnCall {
    MissionSpawnCalled called{};
    uint8_t argument_count{};
    MissionSpawnRef arguments[10]{};
    MissionSpawnRef result{};
};

inline constexpr MissionSpawnCall mission_spawn_calls[] = {
    {mission_spawn_calls_reserve, 1, {{-1, 0}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_two, 0}, {-1, 4}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_two, 0}, {-1, 4}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {-1, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 4}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_two, 0}, {-1, 4}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 4}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_two, 0}, {-1, 4}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
    {mission_spawn_calls_reserve, 1, {{-1, 8}}, {mission_spawn_scratch, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 1}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 12}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_one, 0}},
    {mission_spawn_calls_lookup, 1, {{-1, 2}}, {mission_spawn_kind, 0}},
    {mission_spawn_calls_snap, 2, {{mission_spawn_kind, 0}, {mission_spawn_rows, 52}}, {-1, 0}},
    {mission_spawn_calls_place,
     10,
     {{-2, 0},
      {-1, 196610},
      {-1, 1572864},
      {-1, 196608},
      {-1, 3670016},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {mission_spawn_two, 0}},
    {mission_spawn_calls_orders, 3, {{mission_spawn_one, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {mission_spawn_calls_release, 1, {{mission_spawn_scratch, 0}}, {-1, 0}},
};
// End of reference cases vxxjtnvymm.

void test_paths() {
    for (const auto& c : mission_text_cases) {
        mission_state::Mission mission{};
        std::memcpy(mission.strings[0], &c.schema_first, 4);
        std::memcpy(mission.strings[6], &c.schema_profile, 4);
        std::memcpy(mission.strings[8], &c.schema_last, 4);
        const auto* result = sim_mission_string(mission, c.slot);
        const auto* base = reinterpret_cast<const char*>(&mission);
        OA_CHECK(
            result == (c.result.buffer == mission_text_schema ? base + c.result.offset : nullptr)
        );
    }
}

void test_conditions() {
    for (const auto& c : release_lists_cases) {
        mission_end::EndLists lists{};
        std::memcpy(lists.victory, c.lists_victory, sizeof c.lists_victory);
        std::memcpy(lists.defeat, c.lists_defeat, sizeof c.lists_defeat);
        lists.victory_count = c.lists_wins;
        lists.defeat_count = c.lists_losses;
        const auto before = lists;
        std::array<oa_ref32, 33> slots{71};
        mission_state::FreeBlocks free{slots, 1};
        sim_free_end_lists(lists, free);
        std::array<oa_ref32, 33> expected{71};
        size_t n = 1;
        for (const auto& call :
             std::span{release_lists_calls}.subspan(c.first_call, c.call_count)) {
            // Returning a null reference has no effect on the arena.
            if (call.arguments[0].offset)
                expected[n++] = static_cast<oa_ref32>(call.arguments[0].offset);
        }
        OA_CHECK(slots == expected);
        OA_CHECK(free.count == n);
        OA_CHECK(std::memcmp(&before, &lists, sizeof lists) == 0);
    }
}

// One seat per placement call, including calls that return no unit.
struct SeatTrace {
    std::string_view name;
    std::array<uint8_t, 2> seats{};
    size_t count{};

    constexpr SeatTrace(std::string_view label, std::initializer_list<uint8_t> values) {
        name = label;
        for (uint8_t value : values)
            seats[count++] = value;
    }
};

constexpr SeatTrace placement_seats[] = {
    {"empty", {}},
    {"both orders", {0, 9}},
    {"no first order", {0, 9}},
    {"no second order", {0, 9}},
    {"unknown then valid", {9}},
    {"failed placement", {0, 9}},
    {"seat zero", {}},
    {"seat eleven", {}},
    {"unoccupied", {}},
    {"absent", {}},
    {"ordinary index", {0}},
    {"inactive", {}},
    {"watching", {}},
    {"unit with no orders", {0}},
    {"empty build list", {0}},
    {"one build option", {0}},
    {"fractional mana", {0}},
    {"both orders reversed", {9, 0}},
    {"zero maximum", {0, 9}},
};
static_assert(std::size(placement_seats) == std::size(mission_spawn_cases));

struct Start {
    KingdomsGame game{};
    mission_state::Mission mission{};
    std::array<orders::MissionPlacement, 2> rows{};
    KingdomsUnit first{};
    KingdomsUnit second{};
    KingdomsUnitDef type{};
    KingdomsUnitDef defs[2]{};
    core::units::UnitEnv env{};
    map::CellHeightHooks heights{};
    orders::OrderChoiceHooks choice{};
    orders::OrderChoiceView view{};
    orders::OrderTextHooks orders{choice, game, view};
    const char* names[5]{nullptr, "oak", "ash", "guard ash", "move 10 20"};
    int16_t ids[3]{15, 24, 99};
    std::span<const int16_t> builds[2]{{}, ids};
    KingdomsUnit* scratch[3]{&second, &first, &first};
    KingdomsUnit* expected[3]{&second, &first, &first};
    map_script::MapScriptHooks hooks{};
    std::span<const uint8_t> seats{};
    std::span<const MissionSpawnCall> calls{};
    size_t current{};
    size_t next{};

    const MissionSpawnCall& take(MissionSpawnCalled which) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            std::abort();
        const auto& call = calls.front();
        OA_CHECK(call.called == which);
        calls = calls.subspan(1);
        return call;
    }

    static const KingdomsUnitDef* lookup(void* context, const char* name) {
        auto& t = *static_cast<Start*>(context);
        const auto& call = t.take(mission_spawn_calls_lookup);
        OA_CHECK(name == t.names[call.arguments[0].offset]);
        t.current = t.next++;
        t.expected[t.current] = nullptr;
        return call.result.buffer == mission_spawn_kind ? &t.type : nullptr;
    }

    void prepare(size_t index) {
        const auto& c = mission_spawn_cases[index];
        const auto& trace = placement_seats[index];
        OA_CHECK(trace.name == c.name);
        seats = std::span{trace.seats}.first(trace.count);
        calls = std::span{mission_spawn_calls}.subspan(c.first_call, c.call_count);
        game.players[0].occupied = c.game_occupied;
        game.players[0].status = c.game_status;
        game.players[0].index = c.game_index;
        game.players[9].occupied = c.game_last_occupied;
        game.players[9].status = c.game_last_status;
        game.players[9].index = c.game_last_index;
        game.players[10].occupied = c.game_spare_occupied;
        game.players[10].status = c.game_spare_status;
        mission.unit_count = static_cast<uint32_t>(c.mission_count);
        rows[0].unit_name = c.rows_type;
        rows[1].unit_name = c.rows_second_type;
        auto& a = rows[0];
        a.initial_mission = c.rows_orders;
        a.position = {c.rows_point[0], c.rows_point[1], c.rows_point[2]};
        a.angle = static_cast<int16_t>(c.rows_heading);
        a.health_percent = c.rows_health;
        a.mana_percent = c.rows_mana;
        a.kills = static_cast<int16_t>(c.rows_kills);
        a.player = c.rows_seat;
        a.flags = c.rows_flags;
        auto& b = rows[1];
        b.initial_mission = c.rows_second_orders;
        b.player = c.rows_second_seat;
        type.id = c.kind_id;
        defs[1].id = 1;
        defs[1].max_damage = c.live_damage;
        defs[1].build_list_a = c.live_build_count;
        if (c.live_build_count == 1)
            builds[1] = std::span{ids}.first(1);
        first.def = 1;
        first.mana_max = std::bit_cast<float>(c.one_max);
        first.flags = c.one_flags;
        second.def = 1;
        second.mana_max = std::bit_cast<float>(c.two_max);
        second.flags = c.two_flags;
        env.game = &game;
        env.defs = defs;
        env.def_count = 2;
        hooks.context = this;
        hooks.find_def = lookup;
        hooks.units = &env;
        hooks.heights = &heights;
        hooks.order_text = &orders;
        hooks.mission_scale = 7;
        if (c.live_build_count)
            hooks.build_lists = builds;
    }

    void run() {
        sim_spawn_mission_units(mission, rows, names, std::span{scratch}.first(2), hooks);
    }
};

Start* active{};

void test_start() {
    for (size_t i = 0; i < std::size(mission_spawn_cases); ++i) {
        const auto& c = mission_spawn_cases[i];
        auto match = std::make_unique<Start>();
        auto& t = *match;
        t.prepare(i);
        active = &t;
        auto rows = t.rows;
        auto first = t.first;
        auto second = t.second;
        for (const auto& change :
             std::span{mission_spawn_changes}.subspan(c.first_change, c.change_count)) {
            void* target = nullptr;
            switch (change.buffer) {
            case mission_spawn_rows:
                target = rows.data();
                break;
            case mission_spawn_one:
                target = &first;
                break;
            case mission_spawn_two:
                target = &second;
                break;
            default:
                OA_CHECK(false);
                std::abort();
            }
            static_cast<uint8_t*>(target)[change.offset] = change.value;
        }
        const auto& reserve = t.take(mission_spawn_calls_reserve);
        OA_CHECK(reserve.arguments[0].offset == 4 * c.mission_count);
        t.run();
        const auto& release = t.take(mission_spawn_calls_release);
        OA_CHECK(release.arguments[0].buffer == reserve.result.buffer);
        OA_CHECK(t.calls.empty());
        OA_CHECK(t.seats.empty());
        OA_CHECK(std::memcmp(&rows, &t.rows, sizeof rows) == 0);
        OA_CHECK(std::memcmp(&first, &t.first, sizeof first) == 0);
        OA_CHECK(std::memcmp(&second, &t.second, sizeof second) == 0);
        OA_CHECK(std::equal(std::begin(t.scratch), std::end(t.scratch), t.expected));
        active = nullptr;
    }
}

void test_unbound_orders() {
    auto match = std::make_unique<Start>();
    auto& t = *match;
    t.prepare(2);
    active = &t;
    t.take(mission_spawn_calls_reserve);
    t.hooks.order_text = nullptr;
    std::string_view stop;
    sim_spawn_mission_units(
        t.mission, t.rows, t.names, std::span{t.scratch}.first(2), t.hooks, &stop
    );
    OA_CHECK(stop == "sim_parse_order_text");
    OA_CHECK(std::equal(std::begin(t.scratch), std::end(t.scratch), t.expected));
    t.take(mission_spawn_calls_orders);
    t.take(mission_spawn_calls_release);
    OA_CHECK(t.calls.empty());
    OA_CHECK(t.seats.empty());
    active = nullptr;
}
#ifndef _WIN32
std::string_view expected_stop{};

template <typename F>
void expect_stop(std::string_view name, F operation) {
    const auto child = fork();
    if (!child) {
        expected_stop = name;
        operation();
        _exit(0);
    }
    int status{};
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 93);
}

void test_limits() {
    auto match = std::make_unique<Start>();
    auto& t = *match;
    // Only the last row has orders. Its text is the last name in the table.
    t.prepare(2);
    active = &t;
    t.take(mission_spawn_calls_reserve);
    expect_stop("mission unit list", [&] {
        sim_spawn_mission_units(t.mission, t.rows, t.names, std::span{t.scratch}.first(1), t.hooks);
    });
    expect_stop("mission unit list", [&] {
        sim_spawn_mission_units(t.mission, std::span{t.rows}.first(1), t.names, t.scratch, t.hooks);
    });
    expect_stop("mission unit strings", [&] {
        sim_spawn_mission_units(t.mission, t.rows, std::span{t.names}.first(4), t.scratch, t.hooks);
    });
    expect_stop("find unit definition", [&] {
        t.hooks.find_def = nullptr;
        t.run();
    });
    expect_stop("mission unit definition", [&] {
        t.env.def_count = 1;
        t.run();
    });
    expect_stop("mission build list", [&] {
        t.hooks.build_lists = std::span{t.builds}.first(1);
        t.run();
    });
    expect_stop("mission build list", [&] {
        t.builds[1] = std::span{t.ids}.first(1);
        t.run();
    });
    expect_stop("mission free blocks", [] {
        mission_end::EndLists lists{};
        lists.defeat_count = 1;
        lists.defeat[0] = 8;
        mission_state::FreeBlocks free{};
        sim_free_end_lists(lists, free);
    });
    active = nullptr;
}
#endif
} // namespace

namespace oa::kingdoms::sim::map {
void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def, int32_t& x, int32_t& y, int32_t& z, const CellHeightHooks& heights
) {
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_snap);
    OA_CHECK(&def == &t.type && &heights == &t.heights);
    OA_CHECK(call.arguments[0].buffer == mission_spawn_kind);
    OA_CHECK(call.arguments[1].buffer == mission_spawn_rows);
    OA_CHECK(call.arguments[1].offset == 12 + 40 * static_cast<int64_t>(t.current));
    const auto& data = t.rows[t.current];
    OA_CHECK(x == data.position.x && y == data.position.y && z == data.position.z);
    x = 0x180000;
    y = 0x30000;
    z = 0x380000;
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
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_place);
    OA_CHECK(&env == &t.env);
    OA_CHECK(!t.seats.empty());
    if (t.seats.empty())
        std::abort();
    OA_CHECK(seat == t.seats.front());
    t.seats = t.seats.subspan(1);
    OA_CHECK(type == static_cast<uint16_t>(call.arguments[1].offset));
    const int64_t args[]{x, y, z, selector, merge, slot, count_gate, pool};
    for (size_t i = 0; i < 8; ++i)
        OA_CHECK(args[i] == call.arguments[i + 2].offset);
    const auto& data = t.rows[t.current];
    OA_CHECK(data.position.x == x && data.position.y == y && data.position.z == z);
    if (call.result.buffer == -1)
        return nullptr;
    auto* unit = call.result.buffer == mission_spawn_one ? &t.first : &t.second;
    t.expected[t.current] = unit;
    return unit;
}
} // namespace oa::kingdoms::sim::core::units

namespace oa::kingdoms::sim::orders {
void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const int16_t> build_ids,
    const char* text,
    const PlacedUnits& placed,
    int32_t scale
) noexcept {
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_orders);
    OA_CHECK(&hooks == &t.orders && &def == &t.defs[1]);
    OA_CHECK(scale == 7);
    OA_CHECK(build_ids.size() == def.build_list_a);
    if (!build_ids.empty())
        OA_CHECK(build_ids.data() == t.ids);
    OA_CHECK(&unit == (call.arguments[0].buffer == mission_spawn_one ? &t.first : &t.second));
    OA_CHECK(text == t.names[call.arguments[1].offset]);
    OA_CHECK(call.arguments[2].buffer == -2);
    OA_CHECK(placed.count == static_cast<int32_t>(t.mission.unit_count));
    OA_CHECK(placed.rows.data() == t.rows.data() && placed.rows.size() == t.mission.unit_count);
    OA_CHECK(placed.names.data() == t.names && placed.names.size() == 5);
    OA_CHECK(placed.units.size() == t.mission.unit_count);
    OA_CHECK(std::equal(placed.units.begin(), placed.units.end(), t.expected));
}
} // namespace oa::kingdoms::sim::orders

namespace oa::kingdoms::sim::scenario {
/// Isolates the placement calls from the rest of the map script.
[[noreturn]] void not_implemented(std::string_view name) noexcept {
#ifndef _WIN32
    if (!expected_stop.empty())
        _exit(name == expected_stop ? 93 : 94);
#endif
    std::fprintf(stderr, "unexpected stop: %.*s\n", static_cast<int>(name.size()), name.data());
    std::abort();
}
} // namespace oa::kingdoms::sim::scenario

int main() {
    test_paths();
    test_conditions();
    test_start();
    test_unbound_orders();
#ifndef _WIN32
    test_limits();
#endif
    return oa::test::check_exit_status();
}

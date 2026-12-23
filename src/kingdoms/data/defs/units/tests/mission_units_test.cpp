// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/mission_units.hpp"

#include "oa/test/check.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
namespace units = oa::kingdoms::data::defs_units;

// Reference cases, generated: set gpnkgksrkr, 3 cases. Do not edit by hand.
enum DirtyAtLoadBuffer : int8_t { dirty_at_load_game, dirty_at_load_after };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirtyAtLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirtyAtLoadCase {
    int32_t game_count{};
    uint32_t game_dirty{};
    DirtyAtLoadRef match_state{};
    uint8_t current{};
    uint8_t previous{};
    uint8_t first{};
    bool current_written{};
    uint8_t current_after{};
    bool previous_written{};
    uint8_t previous_after{};
    bool first_written{};
    uint8_t first_after{};
    /// Index into dirty_at_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dirty_at_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DirtyAtLoadCase dirty_at_load_cases[] = {
    {1, 0u, {dirty_at_load_game, 0}, 1u, 0u, 0u, false, 0, true, 1u, false, 0, 0, 1, 0, 1},
    {0, 41u, {dirty_at_load_game, 0}, 1u, 1u, 0u, false, 0, false, 0, false, 0, 1, 0, 1, 1},
    {0, 0u, {dirty_at_load_game, 0}, 0u, 1u, 1u, false, 0, true, 0u, true, 0u, 1, 0, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DirtyAtLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DirtyAtLoadChange dirty_at_load_changes[] = {
    {dirty_at_load_game, 95680, 0x01},
};

enum DirtyAtLoadCalled : uint8_t { dirty_at_load_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirtyAtLoadCall {
    DirtyAtLoadCalled called{};
    uint8_t argument_count{};
    DirtyAtLoadRef arguments[1]{};
    DirtyAtLoadRef result{};
};

inline constexpr DirtyAtLoadCall dirty_at_load_calls[] = {
    {dirty_at_load_calls_load, 0, {}, {-1, 0}},
    {dirty_at_load_calls_load, 0, {}, {-1, 0}},
    {dirty_at_load_calls_load, 0, {}, {-1, 0}},
};

// End of reference cases gpnkgksrkr.
// Reference cases, generated: set wrryxjrysk, 10 cases. Do not edit by hand.
enum ReloadBuffer : int8_t { reload_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReloadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReloadCase {
    int32_t game_count{};
    uint32_t game_dirty{};
    ReloadRef match_state{};
    uint8_t current{};
    uint8_t previous{};
    uint8_t first{};
    bool current_written{};
    uint8_t current_after{};
    bool previous_written{};
    uint8_t previous_after{};
    bool first_written{};
    uint8_t first_after{};
    /// Index into reload_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReloadCase reload_cases[] = {
    {5, 0u, {reload_game, 0}, 1u, 0u, 1u, false, 0, true, 1u, true, 0u, 0, 0, 0, 0},
    {5, 0u, {reload_game, 0}, 1u, 0u, 0u, false, 0, true, 1u, false, 0, 0, 1, 0, 1},
    {0, 0u, {reload_game, 0}, 1u, 1u, 0u, false, 0, false, 0, false, 0, 1, 1, 1, 1},
    {5, 256u, {reload_game, 0}, 1u, 1u, 0u, false, 0, false, 0, false, 0, 2, 2, 2, 1},
    {1, 0u, {reload_game, 0}, 0u, 1u, 0u, false, 0, true, 0u, false, 0, 4, 0, 3, 1},
    {0, 0u, {reload_game, 0}, 0u, 0u, 0u, false, 0, false, 0, false, 0, 4, 1, 4, 1},
    {5, 0u, {reload_game, 0}, 0u, 0u, 0u, false, 0, false, 0, false, 0, 5, 0, 5, 0},
    {0, 13u, {reload_game, 0}, 1u, 0u, 1u, false, 0, true, 1u, true, 0u, 5, 2, 5, 1},
    {4, 1u, {reload_game, 0}, 0u, 0u, 2u, false, 0, false, 0, true, 0u, 7, 2, 6, 1},
    {3, 0u, {reload_game, 0}, 2u, 1u, 0u, false, 0, true, 2u, false, 0, 9, 1, 7, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReloadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReloadChange reload_changes[] = {
    {reload_game, 95672, 0x01},
    {reload_game, 95672, 0x01},
    {reload_game, 95672, 0x01},
    {reload_game, 95681, 0x00},
    {reload_game, 95672, 0x01},
    {reload_game, 95672, 0x01},
    {reload_game, 95680, 0x00},
    {reload_game, 95672, 0x01},
    {reload_game, 95680, 0x00},
    {reload_game, 95672, 0x01},
};

enum ReloadCalled : uint8_t { reload_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReloadCall {
    ReloadCalled called{};
    uint8_t argument_count{};
    ReloadRef arguments[1]{};
    ReloadRef result{};
};

inline constexpr ReloadCall reload_calls[] = {
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
    {reload_calls_load, 0, {}, {-1, 0}},
};

// End of reference cases wrryxjrysk.
// Reference cases, generated: set pstjnrzgvr, 16 cases. Do not edit by hand.
enum SelectUnitsBuffer : int8_t {
    select_units_game,
    select_units_defs,
    select_units_mission,
    select_units_rows
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectUnitsCase {
    int32_t game_count{};
    int32_t game_sides{};
    uint8_t game_leader_one{};
    uint8_t game_leader_two{};
    SelectUnitsRef game_defs{};
    SelectUnitsRef game_mission{};
    uint8_t defs_name0{};
    uint32_t defs_flags0{};
    uint8_t defs_name1{};
    uint32_t defs_flags1{};
    uint8_t defs_name2{};
    uint32_t defs_flags2{};
    uint8_t defs_name3{};
    uint32_t defs_flags3{};
    uint8_t defs_name4{};
    uint32_t defs_flags4{};
    uint8_t mission_path{};
    SelectUnitsRef rows_begin{};
    SelectUnitsRef rows_end{};
    SelectUnitsRef rows_first{};
    SelectUnitsRef rows_second{};
    SelectUnitsRef rows_first_text{};
    SelectUnitsRef rows_second_text{};
    uint8_t rows_first_name{};
    uint8_t rows_second_name{};
    SelectUnitsRef match_state{};
    /// Index into select_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectUnitsCase select_units_cases[] = {
    {5,
     2,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 20},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     0u,
     {select_units_game, 0},
     0,
     2,
     0,
     4},
    {5,
     2,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     0u,
     {select_units_rows, 16},
     {select_units_rows, 20},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     0u,
     {select_units_game, 0},
     2,
     0,
     4,
     1},
    {5,
     2,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     98u,
     {select_units_rows, 16},
     {select_units_rows, 20},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     0u,
     {select_units_game, 0},
     2,
     0,
     5,
     2},
    {5,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     0u,
     0u,
     {select_units_game, 0},
     2,
     3,
     7,
     4},
    {5,
     2,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     88u,
     78u,
     {select_units_game, 0},
     5,
     1,
     11,
     4},
    {5,
     1,
     99u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     65u,
     98u,
     {select_units_game, 0},
     6,
     2,
     15,
     4},
    {5,
     1,
     0u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     65u,
     66u,
     {select_units_game, 0},
     8,
     3,
     19,
     4},
    {1,
     1,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     0u,
     97u,
     0u,
     98u,
     0u,
     99u,
     0u,
     65u,
     0u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 20},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     110u,
     0u,
     {select_units_game, 0},
     11,
     1,
     23,
     4},
    {0,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 20},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     0u,
     {select_units_game, 0},
     12,
     0,
     27,
     4},
    {4,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     67u,
     65u,
     {select_units_game, 0},
     12,
     2,
     31,
     4},
    {5,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     65u,
     67305985u,
     65u,
     300953600u,
     97u,
     4294967295u,
     65u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     65u,
     65u,
     {select_units_game, 0},
     14,
     4,
     35,
     4},
    {5,
     1,
     0u,
     67u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     65u,
     67305985u,
     65u,
     300953600u,
     98u,
     4294967295u,
     0u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     0u,
     0u,
     {select_units_game, 0},
     18,
     3,
     39,
     4},
    {5,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     97u,
     67305985u,
     98u,
     300953600u,
     99u,
     4294967295u,
     68u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     99u,
     68u,
     {select_units_game, 0},
     21,
     1,
     43,
     4},
    {5,
     0,
     66u,
     99u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     0u,
     97u,
     0u,
     98u,
     0u,
     99u,
     0u,
     65u,
     0u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     110u,
     {select_units_game, 0},
     22,
     2,
     47,
     4},
    {4,
     2,
     100u,
     98u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4294967294u,
     65u,
     67305985u,
     98u,
     300953600u,
     100u,
     4294967295u,
     99u,
     8388608u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     97u,
     99u,
     {select_units_game, 0},
     24,
     1,
     51,
     4},
    {5,
     16,
     99u,
     98u,
     {select_units_defs, 0},
     {select_units_mission, 0},
     78u,
     4289331455u,
     97u,
     4289331455u,
     98u,
     4289331455u,
     99u,
     4289331455u,
     65u,
     4289331455u,
     97u,
     {select_units_rows, 16},
     {select_units_rows, 16},
     {select_units_rows, 24},
     {select_units_rows, 28},
     {select_units_rows, 32},
     {select_units_rows, 36},
     0u,
     0u,
     {select_units_game, 0},
     25,
     2,
     55,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectUnitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectUnitsChange select_units_changes[] = {
    {select_units_defs, 1286, 0x83}, {select_units_defs, 3314, 0x00},
    {select_units_defs, 1962, 0x70}, {select_units_defs, 2638, 0x7f},
    {select_units_defs, 3314, 0x00}, {select_units_defs, 3314, 0x00},
    {select_units_defs, 1286, 0x83}, {select_units_defs, 3314, 0x00},
    {select_units_defs, 1286, 0x83}, {select_units_defs, 2638, 0x7f},
    {select_units_defs, 3314, 0x00}, {select_units_defs, 610, 0x80},
    {select_units_defs, 1286, 0x83}, {select_units_defs, 1962, 0x70},
    {select_units_defs, 1286, 0x83}, {select_units_defs, 1962, 0x70},
    {select_units_defs, 2638, 0x7f}, {select_units_defs, 3314, 0x00},
    {select_units_defs, 1962, 0x70}, {select_units_defs, 2638, 0x7f},
    {select_units_defs, 3314, 0x00}, {select_units_defs, 1962, 0x70},
    {select_units_defs, 610, 0x80},  {select_units_defs, 1286, 0x80},
    {select_units_defs, 1286, 0x83}, {select_units_defs, 1286, 0x2a},
    {select_units_defs, 3314, 0x2a},
};

enum SelectUnitsCalled : uint8_t {
    select_units_calls_open,
    select_units_calls_discard,
    select_units_calls_store,
    select_units_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectUnitsCall {
    SelectUnitsCalled called{};
    uint8_t argument_count{};
    SelectUnitsRef arguments[3]{};
    SelectUnitsRef result{};
};

inline constexpr SelectUnitsCall select_units_calls[] = {
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {select_units_calls_open, 3, {{-2, 0}, {select_units_mission, 1540}, {-1, 0}}, {-1, 1}},
    {select_units_calls_discard, 0, {}, {-1, 0}},
    {select_units_calls_store, 0, {}, {-1, 0}},
    {select_units_calls_release, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases pstjnrzgvr.

void check_reload() {
    // The directory has no files, so a reload installs just the empty definition.
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    for (const auto& row : reload_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.reload_unit_defs = row.game_dirty;
        KingdomsGame expected = game;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = reload_changes[row.first_change + i];
            OA_CHECK(change.buffer == reload_game);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        units::UnitTable table{};
        std::array<KingdomsUnitDef, 2> definitions{};
        units::MissionUnits units{};
        units.initial_load = row.first;
        units.previous_balance = row.previous;
        units.filter.crusades_balance = row.current;
        units.filter.filter_by_side = 0;
        units.definitions = definitions;
        units.files = &files;
        units.loaded = &table;
        units::defs_reload_unit_fbi(game, units);
        OA_CHECK(std::memcmp(&expected, &game, sizeof game) == 0);
        OA_CHECK(units.initial_load == (row.first_written ? row.first_after : row.first));
        OA_CHECK(
            units.previous_balance == (row.previous_written ? row.previous_after : row.previous)
        );
        OA_CHECK(
            units.filter.crusades_balance == (row.current_written ? row.current_after : row.current)
        );
        OA_CHECK(units.filter.requested == row.call_count);
        OA_CHECK(table.units.size() == row.call_count);
        if (row.call_count) {
            OA_CHECK(reload_calls[row.first_call].called == reload_calls_load);
            OA_CHECK(std::strcmp(definitions[0].unitname, "None") == 0);
        }
        OA_CHECK(definitions[1].unitname[0] == '\0');
    }
}

using Table = std::array<KingdomsUnitDef, 5>;

struct Snapshots {
    std::vector<SelectUnitsCalled> calls{};
    Table before{};
    Table after{};
    size_t count{};
};

void discard(void* context, std::span<KingdomsUnitDef> active) {
    auto& snapshots = *static_cast<Snapshots*>(context);
    snapshots.calls.push_back(select_units_calls_discard);
    OA_CHECK(active.size() == snapshots.count);
    OA_CHECK(std::memcmp(active.data(), snapshots.before.data(), active.size_bytes()) == 0);
}

void store(void* context, std::span<const KingdomsUnitDef> active) {
    auto& snapshots = *static_cast<Snapshots*>(context);
    snapshots.calls.push_back(select_units_calls_store);
    OA_CHECK(active.size() == snapshots.count);
    OA_CHECK(std::memcmp(active.data(), snapshots.after.data(), active.size_bytes()) == 0);
}

std::weak_ptr<const std::vector<uint8_t>>
install_list(oa::AssetStore& files, const SelectUnitsCase& row) {
    std::string text = " ";
    for (const uint8_t name : {row.rows_first_name, row.rows_second_name}) {
        if (name != 0) {
            text += '[';
            text += static_cast<char>(name);
            text += "]{}\n";
        }
    }
    oa::MutatorLayerEntry entry{};
    entry.path = "a";
    entry.owner = "mission";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
    const std::weak_ptr<const std::vector<uint8_t>> contents = entry.contents;
    oa::MutatorLayerSpec layer{};
    layer.label = "available units";
    layer.entries.push_back(std::move(entry));
    OA_CHECK(files.mount_mutator_layer(std::move(layer)));
    return contents;
}

void check_selection() {
    for (const auto& row : select_units_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.side_count = row.game_sides;
        game.sides[0].commander[0] = static_cast<char>(row.game_leader_one);
        game.sides[1].commander[0] = static_cast<char>(row.game_leader_two);
        const KingdomsGame original = game;
        const uint8_t names[] = {
            row.defs_name0, row.defs_name1, row.defs_name2, row.defs_name3, row.defs_name4
        };
        const uint32_t flags[] = {
            row.defs_flags0, row.defs_flags1, row.defs_flags2, row.defs_flags3, row.defs_flags4
        };
        Table definitions{};
        for (size_t i = 0; i < definitions.size(); ++i) {
            definitions[i].unitname[0] = static_cast<char>(names[i]);
            definitions[i].trait_flags = flags[i];
        }

        Snapshots snapshots{};
        snapshots.count = static_cast<size_t>(row.game_count);
        snapshots.before = definitions;
        snapshots.after = definitions;
        auto bytes = std::as_writable_bytes(std::span(snapshots.after));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = select_units_changes[row.first_change + i];
            OA_CHECK(change.buffer == select_units_defs);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        oa::AssetStore files(std::filesystem::path("no-mission-files"));
        const auto contents = install_list(files, row);
        units::MissionUnits units{};
        units.definitions = definitions;
        units.files = &files;
        units.snapshots = {&snapshots, discard, store};
        const char path[] = {static_cast<char>(row.mission_path), '\0'};
        units::defs_select_mission_units(game, units, path[0] == '\0' ? nullptr : path);
        OA_CHECK(std::memcmp(&original, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&snapshots.after, &definitions, sizeof definitions) == 0);

        // Opening and releasing the document run in the file reader. Only the
        // image operations cross the match boundary.
        std::vector<SelectUnitsCalled> expected;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = select_units_calls[row.first_call + i];
            switch (call.called) {
            case select_units_calls_open:
                OA_CHECK(i == 0 && call.arguments[1].buffer == select_units_mission);
                OA_CHECK(call.arguments[2].offset == 0);
                OA_CHECK(files.read_if_present(path).has_value() == (call.result.offset != 0));
                break;
            case select_units_calls_release:
                OA_CHECK(i + 1 == row.call_count);
                break;
            default:
                expected.push_back(call.called);
            }
        }
        OA_CHECK(snapshots.calls == expected);
        OA_CHECK(files.unmount_mutator_layer());
        OA_CHECK(contents.expired());
    }
}

void check_during_reload() {
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    for (const auto& row : dirty_at_load_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.reload_unit_defs = row.game_dirty;
        KingdomsGame expected = game;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = dirty_at_load_changes[row.first_change + i];
            OA_CHECK(change.buffer == dirty_at_load_game);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        // The reload flag is visible while the catalogue is being scanned,
        // before the match clears it on return.
        struct Observed {
            const KingdomsGame& game;
            uint32_t dirty{};
            uint32_t scans{};
        } observed{game};

        units::UnitTable table{};
        std::array<KingdomsUnitDef, 1> definitions{};
        units::MissionUnits units{};
        units.files = &files;
        units.definitions = definitions;
        units.loaded = &table;
        units.initial_load = row.first;
        units.previous_balance = row.previous;
        units.filter.crusades_balance = row.current;
        units.filter.hooks.context = &observed;
        units.filter.hooks.mission_kind = [](void* context, oa_ref32) -> int32_t {
            auto& load = *static_cast<Observed*>(context);
            load.dirty = load.game.reload_unit_defs;
            ++load.scans;
            return 1;
        };
        units::defs_reload_unit_fbi(game, units);
        OA_CHECK(dirty_at_load_calls[row.first_call].called == dirty_at_load_calls_load);
        OA_CHECK(observed.scans == row.call_count);
        OA_CHECK(observed.dirty == expected.reload_unit_defs);
        OA_CHECK(
            units.previous_balance == (row.previous_written ? row.previous_after : row.previous)
        );
        OA_CHECK(units.initial_load == (row.first_written ? row.first_after : row.first));
    }
}

#ifndef _WIN32
template <typename Run>
void expect_stop(Run run) {
    const auto child = fork();
    if (child == 0) {
        std::signal(SIGABRT, [](int) { _exit(99); });
        run();
        _exit(0);
    }
    int status = 0;
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 99);
}

/// Runs a call that must end the program and checks what it says on the way out.
template <typename Run>
void expect_stop_saying(std::string_view message, Run run) {
    int ends[2]{};
    OA_CHECK(pipe(ends) == 0);
    expect_stop([&] {
        dup2(ends[1], STDERR_FILENO);
        run();
    });
    close(ends[1]);
    std::string said;
    char part[256];
    for (ssize_t count = 0; (count = read(ends[0], part, sizeof part)) > 0;)
        said.append(part, static_cast<size_t>(count));
    close(ends[0]);
    OA_CHECK(said.find(message) != std::string::npos);
}

void check_unreadable_list() {
    const auto folder = oa::test::make_scratch_directory("mission-units");
    oa::test::write_damaged_archive(folder / "damaged.hpi", "units.tdf", "[ARAKING]{}");
    {
        oa::AssetStore files(folder);
        files.mount(folder / "damaged.hpi");
        KingdomsGame game{};
        game.unit_def_count = 1;
        Table definitions{};
        const Table untouched = definitions;
        units::MissionUnits units{};
        units.definitions = definitions;
        units.files = &files;
        expect_stop_saying("mission unit list: cannot read definition file\n", [&] {
            units::defs_select_mission_units(game, units, "units.tdf");
        });
        units::defs_select_mission_units(game, units, "absent.tdf");
        OA_CHECK(std::memcmp(&untouched, &definitions, sizeof definitions) == 0);
    }
    std::filesystem::remove_all(folder);
}

void check_load_stops() {
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    install_list(files, select_units_cases[0]);
    KingdomsGame game{};
    units::UnitTable table{};
    units::MissionUnits units{};
    units.files = &files;
    units.filter.filter_by_side = 0;
    expect_stop([&] { units::defs_reload_unit_fbi(game, units); });
    units.loaded = &table;
    units.files = nullptr;
    expect_stop([&] { units::defs_reload_unit_fbi(game, units); });
    units.files = &files;
    expect_stop([&] { units::defs_reload_unit_fbi(game, units); });

    Table definitions{};
    units.definitions = definitions;
    game.unit_def_count = 2;
    expect_stop([&] { units::defs_select_mission_units(game, units, "a"); });
    Snapshots snapshots{};
    snapshots.count = 2;
    units.snapshots = {&snapshots, discard, nullptr};
    expect_stop([&] { units::defs_select_mission_units(game, units, "a"); });
    units.snapshots.store = store;
    game.side_count = 17;
    expect_stop([&] { units::defs_select_mission_units(game, units, "a"); });
    game.side_count = 0;
    game.unit_def_count = 6;
    expect_stop([&] { units::defs_select_mission_units(game, units, "a"); });
}
#endif

} // namespace

int main() {
    OA_CHECK(units::MissionUnits{}.initial_load == 1);
    check_reload();
    check_during_reload();
#ifndef _WIN32
    check_load_stops();
    check_unreadable_list();
#endif
    check_selection();
    const auto waiting = units::not_implemented_routines();
    OA_CHECK(waiting.size() == 2);
    if (waiting.size() == 2) {
        OA_CHECK(waiting[0] == "ui_saved_player_name");
        OA_CHECK(waiting[1] == "sim_mission_first_dword");
    }
    return oa::test::check_exit_status();
}

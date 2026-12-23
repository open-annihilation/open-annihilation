// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints, cell grades, shore steps, aim points and spray. Expected numbers
// are the program's results for the cases recorded beside this unit.

#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

// Reference cases, generated: set hyzgrmjtgw, 2 cases. Do not edit by hand.
struct ClearCellWindowCase {
    const char* name{};
    int32_t origin_x{};
    int32_t origin_z{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t win_last{};
    int32_t win_first{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool win_last_written{};
    int32_t win_last_after{};
    bool win_first_written{};
    int32_t win_first_after{};
};

inline constexpr ClearCellWindowCase clear_cell_window_cases[] = {
    {"origins differ", 4, 9, 111, 222, 77, 66, true, 9, true, 4, true, 0, true, 0},
    {"origins zero", 0, 0, 111, 222, 77, 66, true, 0, true, 0, true, 0, true, 0},
};
// End of reference cases hyzgrmjtgw.

// Reference cases, generated: set tykyhswxvr, 2 cases. Do not edit by hand.
struct StoreWindowGradeCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t grade{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_1_0{};
    int32_t cell_2_3{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_1_0_written{};
    int32_t cell_1_0_after{};
    bool cell_2_3_written{};
    int32_t cell_2_3_after{};
};

inline constexpr StoreWindowGradeCase store_window_grade_cases[] = {
    {"store four", 1, 0, 4, 0, 0, 0, 0, false, 0, false, 0, true, 5, false, 0},
    {"store zero", 2, 3, 0, 0, 0, 0, 0, false, 0, false, 0, false, 0, true, 1},
};
// End of reference cases tykyhswxvr.

// Reference cases, generated: set zpwzzshnhx, 2 cases. Do not edit by hand.
struct LoadWindowGradeCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_1_0{};
    int32_t cell_0_0{};
    int32_t result{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_1_0_written{};
    int32_t cell_1_0_after{};
    bool cell_0_0_written{};
    int32_t cell_0_0_after{};
};

inline constexpr LoadWindowGradeCase load_window_grade_cases[] = {
    {"stored eight", 1, 0, 0, 0, 8, 0, 8, false, 0, false, 0, false, 0, false, 0},
    {"empty slot", 0, 0, 0, 0, 8, 0, 0, false, 0, false, 0, false, 0, false, 0},
};
// End of reference cases zpwzzshnhx.

// Reference cases, generated: set kmmtpnmgwm, 26 cases. Do not edit by hand.
enum GradeCellBuffer : int8_t {
    grade_cell_grader,
    grade_cell_plot,
    grade_cell_game,
    grade_cell_features,
    grade_cell_units,
    grade_cell_motion,
    grade_cell_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradeCellRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GradeCellCase {
    const char* name{};
    GradeCellRef class_ref{};
    GradeCellRef plot_ref{};
    int32_t x{};
    int32_t z{};
    int16_t grader_span_x{};
    int16_t grader_span_z{};
    int16_t grader_max_water_depth{};
    int16_t grader_min_water_depth{};
    int16_t grader_bad_max_water_depth{};
    int16_t grader_bad_min_water_depth{};
    uint8_t grader_max_slope{};
    uint8_t grader_bad_slope{};
    uint8_t grader_max_water_slope{};
    uint8_t grader_bad_water_slope{};
    GradeCellRef grader_noted_unit{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    uint16_t plot_ground{};
    uint8_t plot_high{};
    uint8_t plot_low{};
    uint16_t plot_feature{};
    uint8_t plot_back_z{};
    uint8_t plot_back_x{};
    uint16_t plot_marks{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    GradeCellRef game_feature_defs{};
    GradeCellRef game_units_begin{};
    GradeCellRef game_units_end{};
    uint32_t features_flags{};
    GradeCellRef units_u1_motion{};
    GradeCellRef units_u1_def{};
    uint32_t units_u1_flags{};
    uint32_t motion_stamp{};
    uint32_t definition_capability{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_1_1{};
    GradeCellRef game_ptr{};
    int32_t result{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_1_1_written{};
    int32_t cell_1_1_after{};
};

inline constexpr GradeCellCase grade_cell_cases[] = {
    {"soft before hard",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     4u,
     6u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     55u,
     50u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"soft on a road",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     4u,
     6u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     55u,
     50u,
     65535u,
     0u,
     0u,
     32768u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     7,
     false,
     0,
     false,
     0,
     true,
     8},
    {"steep road",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     4u,
     6u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     60u,
     50u,
     65535u,
     0u,
     0u,
     32768u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"water slopes",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     0u,
     0u,
     4u,
     6u,
     {-1, 0},
     0u,
     0u,
     0u,
     5u,
     0u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     10u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"low equals sea",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     4u,
     6u,
     0u,
     0u,
     {-1, 0},
     0u,
     0u,
     0u,
     15u,
     10u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     10u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"depth low equals limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     10u,
     10u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"depth low under limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     9u,
     9u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"depth high equals limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     5,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     15u,
     15u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"depth high over limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     5,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     16u,
     16u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"band equals limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     5,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     15u,
     15u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"band under limit",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     5,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     14u,
     14u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     20u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     4,
     false,
     0,
     false,
     0,
     true,
     5},
    {"slope equals soft",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     4u,
     6u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     56u,
     50u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"slope equals hard",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     6u,
     4u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     56u,
     50u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     4,
     false,
     0,
     false,
     0,
     true,
     5},
    {"slope over hard",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     6u,
     4u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     57u,
     50u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"tick equals far",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     200u,
     100u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {grade_cell_motion, 0},
     {grade_cell_definition, 0},
     16777216u,
     100u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     2,
     false,
     0,
     false,
     0,
     true,
     3},
    {"tick under far",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     200u,
     100u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {grade_cell_motion, 0},
     {grade_cell_definition, 0},
     16777216u,
     99u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"tick equals near",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     200u,
     100u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {grade_cell_motion, 0},
     {grade_cell_definition, 0},
     16777216u,
     200u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"tick under near",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     200u,
     100u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {grade_cell_motion, 0},
     {grade_cell_definition, 0},
     16777216u,
     199u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     2,
     false,
     0,
     false,
     0,
     true,
     3},
    {"noted unit skips tick",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {grade_cell_units, 312},
     4294967295u,
     4294967295u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {grade_cell_motion, 0},
     {grade_cell_definition, 0},
     16777216u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"gate mark",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     8192u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     16777216u,
     0u,
     1073741824u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     3,
     false,
     0,
     false,
     0,
     true,
     4},
    {"blocking feature",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     40u,
     40u,
     0u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     32u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"decaying feature",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     40u,
     40u,
     0u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     131104u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     1,
     false,
     0,
     false,
     0,
     true,
     2},
    {"cached grade",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     200u,
     1u,
     0u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     8,
     {grade_cell_game, 0},
     7,
     false,
     0,
     false,
     0,
     false,
     0},
    {"direct index equals feature count",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     40u,
     40u,
     0u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     0,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
    {"feature does not block",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     0u,
     40u,
     40u,
     0u,
     0u,
     0u,
     0u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     6,
     false,
     0,
     false,
     0,
     true,
     7},
    {"gate with only bit zero marked",
     {grade_cell_grader, 0},
     {grade_cell_plot, 0},
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     1u,
     40u,
     40u,
     65535u,
     0u,
     0u,
     1u,
     8,
     8,
     0u,
     1,
     {grade_cell_features, 0},
     {grade_cell_units, 0},
     {grade_cell_units, 312},
     0u,
     {-1, 0},
     {grade_cell_definition, 0},
     16777216u,
     0u,
     1073741824u,
     0,
     0,
     0,
     {grade_cell_game, 0},
     0,
     false,
     0,
     false,
     0,
     true,
     1},
};
// End of reference cases kmmtpnmgwm.

// Reference cases, generated: set xqmshkjygn, 5 cases. Do not edit by hand.
enum GradeRectBuffer : int8_t { grade_rect_grader, grade_rect_plots, grade_rect_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradeRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GradeRectCase {
    const char* name{};
    GradeRectRef class_ref{};
    int32_t origin_x{};
    int32_t origin_z{};
    int32_t width{};
    int32_t height{};
    int16_t grader_span_x{};
    int16_t grader_span_z{};
    int16_t grader_max_water_depth{};
    int16_t grader_min_water_depth{};
    int16_t grader_bad_max_water_depth{};
    int16_t grader_bad_min_water_depth{};
    uint8_t grader_max_slope{};
    uint8_t grader_bad_slope{};
    uint8_t grader_max_water_slope{};
    uint8_t grader_bad_water_slope{};
    GradeRectRef grader_noted_unit{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    GradeRectRef game_plots{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_0_0{};
    int32_t cell_1_0{};
    int32_t cell_1_1{};
    int32_t cell_2_1{};
    GradeRectRef game_ptr{};
    int32_t result{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_0_0_written{};
    int32_t cell_0_0_after{};
    bool cell_1_0_written{};
    int32_t cell_1_0_after{};
    bool cell_1_1_written{};
    int32_t cell_1_1_after{};
    bool cell_2_1_written{};
    int32_t cell_2_1_after{};
};

inline constexpr GradeRectCase grade_rect_cases[] = {
    {"negative column",
     {grade_rect_grader, 0},
     -1,
     0,
     1,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     8,
     8,
     0u,
     {grade_rect_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_game, 0},
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"width reaches the edge",
     {grade_rect_grader, 0},
     0,
     0,
     8,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     8,
     8,
     0u,
     {grade_rect_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_game, 0},
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"height reaches the edge",
     {grade_rect_grader, 0},
     0,
     0,
     1,
     8,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     8,
     8,
     0u,
     {grade_rect_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_game, 0},
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"empty on the map",
     {grade_rect_grader, 0},
     0,
     0,
     0,
     0,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     8,
     8,
     0u,
     {grade_rect_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_game, 0},
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"road then open",
     {grade_rect_grader, 0},
     1,
     1,
     2,
     1,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     8,
     8,
     0u,
     {grade_rect_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_game, 0},
     6,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     8,
     true,
     7},
};
// End of reference cases xqmshkjygn.

// Reference cases, generated: set hvrzxprkqv, 9 cases. Do not edit by hand.
enum GradeRectWithEdgesBuffer : int8_t {
    grade_rect_with_edges_grader,
    grade_rect_with_edges_plots,
    grade_rect_with_edges_features,
    grade_rect_with_edges_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradeRectWithEdgesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GradeRectWithEdgesCase {
    const char* name{};
    GradeRectWithEdgesRef class_ref{};
    int32_t origin_x{};
    int32_t origin_z{};
    int16_t grader_span_x{};
    int16_t grader_span_z{};
    int16_t grader_max_water_depth{};
    int16_t grader_min_water_depth{};
    int16_t grader_bad_max_water_depth{};
    int16_t grader_bad_min_water_depth{};
    uint8_t grader_max_slope{};
    uint8_t grader_bad_slope{};
    uint8_t grader_max_water_slope{};
    uint8_t grader_bad_water_slope{};
    GradeRectWithEdgesRef grader_noted_unit{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    uint32_t features_flags{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    GradeRectWithEdgesRef game_feature_defs{};
    GradeRectWithEdgesRef game_plots{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_3_3{};
    int32_t cell_4_3{};
    int32_t cell_5_3{};
    int32_t cell_6_3{};
    int32_t cell_7_3{};
    int32_t cell_3_4{};
    int32_t cell_4_4{};
    int32_t cell_5_4{};
    int32_t cell_6_4{};
    int32_t cell_7_4{};
    int32_t cell_3_5{};
    int32_t cell_4_5{};
    int32_t cell_5_5{};
    int32_t cell_6_5{};
    int32_t cell_7_5{};
    int32_t cell_3_6{};
    int32_t cell_4_6{};
    int32_t cell_5_6{};
    int32_t cell_6_6{};
    int32_t cell_7_6{};
    int32_t cell_3_7{};
    int32_t cell_4_7{};
    int32_t cell_5_7{};
    int32_t cell_6_7{};
    int32_t cell_7_7{};
    int32_t cell_0_5{};
    GradeRectWithEdgesRef game_ptr{};
    int32_t result{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_3_3_written{};
    int32_t cell_3_3_after{};
    bool cell_4_3_written{};
    int32_t cell_4_3_after{};
    bool cell_5_3_written{};
    int32_t cell_5_3_after{};
    bool cell_6_3_written{};
    int32_t cell_6_3_after{};
    bool cell_7_3_written{};
    int32_t cell_7_3_after{};
    bool cell_3_4_written{};
    int32_t cell_3_4_after{};
    bool cell_4_4_written{};
    int32_t cell_4_4_after{};
    bool cell_5_4_written{};
    int32_t cell_5_4_after{};
    bool cell_6_4_written{};
    int32_t cell_6_4_after{};
    bool cell_7_4_written{};
    int32_t cell_7_4_after{};
    bool cell_3_5_written{};
    int32_t cell_3_5_after{};
    bool cell_4_5_written{};
    int32_t cell_4_5_after{};
    bool cell_5_5_written{};
    int32_t cell_5_5_after{};
    bool cell_6_5_written{};
    int32_t cell_6_5_after{};
    bool cell_7_5_written{};
    int32_t cell_7_5_after{};
    bool cell_3_6_written{};
    int32_t cell_3_6_after{};
    bool cell_4_6_written{};
    int32_t cell_4_6_after{};
    bool cell_5_6_written{};
    int32_t cell_5_6_after{};
    bool cell_6_6_written{};
    int32_t cell_6_6_after{};
    bool cell_7_6_written{};
    int32_t cell_7_6_after{};
    bool cell_3_7_written{};
    int32_t cell_3_7_after{};
    bool cell_4_7_written{};
    int32_t cell_4_7_after{};
    bool cell_5_7_written{};
    int32_t cell_5_7_after{};
    bool cell_6_7_written{};
    int32_t cell_6_7_after{};
    bool cell_7_7_written{};
    int32_t cell_7_7_after{};
    bool cell_0_5_written{};
    int32_t cell_0_5_after{};
};

inline constexpr GradeRectWithEdgesCase grade_rect_with_edges_cases[] = {
    {"inner grade four",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     6u,
     4u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     5,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"top misses the far cell",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"right starts one early",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"right is one short",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"bottom starts one early",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"bottom is one short",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     1,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"left is one short",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"left starts one early",
     {grade_rect_with_edges_grader, 0},
     5,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     true,
     1,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7,
     true,
     7,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0},
    {"edge off the map",
     {grade_rect_with_edges_grader, 0},
     0,
     5,
     1,
     1,
     10000,
     -10000,
     10000,
     -10000,
     255u,
     255u,
     255u,
     255u,
     {-1, 0},
     0u,
     0u,
     32u,
     10,
     10,
     0u,
     1,
     {grade_rect_with_edges_features, 0},
     {grade_rect_with_edges_plots, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {grade_rect_with_edges_game, 0},
     4,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     7},
};
// End of reference cases hvrzxprkqv.

// Reference cases, generated: set khhvjgwstx, 7 cases. Do not edit by hand.
enum WalkUntilShoreChangeBuffer : int8_t {
    walk_until_shore_change_cell,
    walk_until_shore_change_out,
    walk_until_shore_change_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WalkUntilShoreChangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WalkUntilShoreChangeCase {
    const char* name{};
    WalkUntilShoreChangeRef cell_ref{};
    int32_t heading{};
    WalkUntilShoreChangeRef out_ref{};
    int16_t cell_x{};
    int16_t cell_z{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    WalkUntilShoreChangeRef game_ptr{};
    int32_t result{};
    /// Index into walk_until_shore_change_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_until_shore_change_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WalkUntilShoreChangeCase walk_until_shore_change_cases[] = {
    {"bias stops one inland",
     {walk_until_shore_change_cell, 0},
     0,
     {walk_until_shore_change_out, 0},
     3,
     3,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     1,
     0,
     2,
     0,
     4},
    {"start is off the map",
     {walk_until_shore_change_cell, 0},
     0,
     {walk_until_shore_change_out, 0},
     -1,
     3,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     939528704,
     2,
     0,
     4,
     0},
    {"heading 3292 stops southwest",
     {walk_until_shore_change_cell, 0},
     3292,
     {walk_until_shore_change_out, 0},
     20,
     20,
     40,
     40,
     20u,
     {walk_until_shore_change_game, 0},
     1,
     2,
     2,
     4,
     3},
    {"open water leaves the map",
     {walk_until_shore_change_cell, 0},
     0,
     {walk_until_shore_change_out, 0},
     3,
     3,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     0,
     4,
     3,
     7,
     5},
    {"different row and column",
     {walk_until_shore_change_cell, 0},
     0,
     {walk_until_shore_change_out, 0},
     4,
     3,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     1,
     7,
     2,
     12,
     4},
    {"first row past the map",
     {walk_until_shore_change_cell, 0},
     0,
     {walk_until_shore_change_out, 0},
     1,
     8,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     939528704,
     9,
     0,
     16,
     0},
    {"step from cell centre",
     {walk_until_shore_change_cell, 0},
     2,
     {walk_until_shore_change_out, 0},
     4,
     4,
     8,
     8,
     20u,
     {walk_until_shore_change_game, 0},
     1,
     9,
     2,
     16,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WalkUntilShoreChangeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WalkUntilShoreChangeChange walk_until_shore_change_changes[] = {
    {walk_until_shore_change_out, 0, 0x03},
    {walk_until_shore_change_out, 2, 0x01},
    {walk_until_shore_change_out, 0, 0x13},
    {walk_until_shore_change_out, 2, 0x13},
    {walk_until_shore_change_out, 0, 0x03},
    {walk_until_shore_change_out, 2, 0xff},
    {walk_until_shore_change_out, 3, 0x0f},
    {walk_until_shore_change_out, 0, 0x04},
    {walk_until_shore_change_out, 2, 0x01},
    {walk_until_shore_change_out, 0, 0x04},
    {walk_until_shore_change_out, 2, 0x03},
};

enum WalkUntilShoreChangeCalled : uint8_t { walk_until_shore_change_calls_cell_height };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WalkUntilShoreChangeCall {
    WalkUntilShoreChangeCalled called{};
    uint8_t argument_count{};
    WalkUntilShoreChangeRef arguments[1]{};
    WalkUntilShoreChangeRef result{};
};

inline constexpr WalkUntilShoreChangeCall walk_until_shore_change_calls[] = {
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_cell, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 9}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 10}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_cell, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 30}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_cell, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_cell, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 9}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 10}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_cell, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 0}},
    {walk_until_shore_change_calls_cell_height, 1, {{walk_until_shore_change_out, 0}}, {-1, 30}},
};
// End of reference cases khhvjgwstx.

// Reference cases, generated: set yzwhzkykgq, 6 cases. Do not edit by hand.
enum SampleAboveSeaBuffer : int8_t { sample_above_sea_probe, sample_above_sea_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SampleAboveSeaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SampleAboveSeaCase {
    const char* name{};
    SampleAboveSeaRef probe_ref{};
    int32_t sample{};
    int32_t probe_px{};
    int32_t probe_py{};
    int32_t probe_pz{};
    int32_t probe_limit{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    SampleAboveSeaRef game_ptr{};
    int32_t result{};
    /// Index into sample_above_sea_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SampleAboveSeaCase sample_above_sea_cases[] = {
    {"at the limit and below the sea",
     {sample_above_sea_probe, 0},
     10,
     0,
     0,
     0,
     10,
     2,
     2,
     100u,
     {sample_above_sea_game, 0},
     0,
     0,
     1},
    {"at the limit and on the sea",
     {sample_above_sea_probe, 0},
     10,
     0,
     0,
     0,
     10,
     2,
     2,
     100u,
     {sample_above_sea_game, 0},
     1,
     1,
     1},
    {"above the limit",
     {sample_above_sea_probe, 0},
     11,
     0,
     0,
     0,
     10,
     2,
     2,
     100u,
     {sample_above_sea_game, 0},
     1,
     2,
     0},
    {"under the limit and on the sea",
     {sample_above_sea_probe, 0},
     9,
     0,
     0,
     0,
     10,
     2,
     2,
     100u,
     {sample_above_sea_game, 0},
     1,
     2,
     1},
    {"three different coordinates",
     {sample_above_sea_probe, 0},
     10,
     65536,
     1048576,
     262144,
     10,
     2,
     2,
     100u,
     {sample_above_sea_game, 0},
     1,
     3,
     1},
    {"empty map has no ground",
     {sample_above_sea_probe, 0},
     10,
     0,
     0,
     0,
     10,
     2,
     0,
     100u,
     {sample_above_sea_game, 0},
     0,
     4,
     1},
};

enum SampleAboveSeaCalled : uint8_t { sample_above_sea_calls_ground };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SampleAboveSeaCall {
    SampleAboveSeaCalled called{};
    uint8_t argument_count{};
    SampleAboveSeaRef arguments[1]{};
    SampleAboveSeaRef result{};
};

inline constexpr SampleAboveSeaCall sample_above_sea_calls[] = {
    {sample_above_sea_calls_ground, 1, {{sample_above_sea_probe, 4}}, {-1, 99}},
    {sample_above_sea_calls_ground, 1, {{sample_above_sea_probe, 4}}, {-1, 100}},
    {sample_above_sea_calls_ground, 1, {{sample_above_sea_probe, 4}}, {-1, 100}},
    {sample_above_sea_calls_ground, 1, {{sample_above_sea_probe, 4}}, {-1, 100}},
    {sample_above_sea_calls_ground, 1, {{sample_above_sea_probe, 4}}, {-1, 4294967295}},
};
// End of reference cases yzwhzkykgq.

// Reference cases, generated: set zzvhrttttv, 9 cases. Do not edit by hand.
enum StepWaterSprayBuffer : int8_t { step_water_spray_drop, step_water_spray_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepWaterSprayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepWaterSprayCase {
    const char* name{};
    StepWaterSprayRef drop_ref{};
    uint32_t drop_phase_value{};
    int32_t drop_x{};
    int32_t drop_y{};
    int32_t drop_z{};
    int32_t drop_dx{};
    int32_t drop_dy{};
    int32_t drop_dz{};
    int32_t drop_phase{};
    int32_t drop_phase_delay{};
    int32_t drop_countdown{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    StepWaterSprayRef game_ptr{};
    int32_t result{};
    /// Index into step_water_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_water_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepWaterSprayCase step_water_spray_cases[] = {
    {"height equals the sea",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     5,
     0,
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     0,
     0,
     1,
     0,
     1},
    {"countdown steps by one",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     1,
     1,
     1,
     1,
     1},
    {"phase reaches the last row",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     7,
     1,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     -15782143,
     2,
     6,
     2,
     1},
    {"phase passes the table",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     5,
     3,
     1,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     0,
     8,
     2,
     3,
     1},
    {"third phase value",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     2,
     4,
     1,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     -15176447,
     10,
     6,
     4,
     1},
    {"countdown reloads the delay",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     9,
     1,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     -14302719,
     16,
     6,
     5,
     1},
    {"vertical step",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     5,
     0,
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     1,
     22,
     2,
     6,
     1},
    {"wrap all coordinates",
     {step_water_spray_drop, 0},
     0u,
     (-2147483647 - 1),
     2147483647,
     -2147483647,
     (-2147483647 - 1),
     1,
     (-2147483647 - 1),
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     1,
     24,
     7,
     7,
     1},
    {"first phase value",
     {step_water_spray_drop, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     -1,
     4,
     1,
     2,
     2,
     100u,
     {step_water_spray_game, 0},
     -14033407,
     31,
     9,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepWaterSprayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepWaterSprayChange step_water_spray_changes[] = {
    {step_water_spray_drop, 20, 0x05}, {step_water_spray_drop, 48, 0x01},
    {step_water_spray_drop, 12, 0x2f}, {step_water_spray_drop, 13, 0x2f},
    {step_water_spray_drop, 14, 0x0f}, {step_water_spray_drop, 15, 0xff},
    {step_water_spray_drop, 40, 0x05}, {step_water_spray_drop, 48, 0x07},
    {step_water_spray_drop, 40, 0x06}, {step_water_spray_drop, 48, 0x03},
    {step_water_spray_drop, 12, 0x6d}, {step_water_spray_drop, 13, 0x6d},
    {step_water_spray_drop, 14, 0x18}, {step_water_spray_drop, 15, 0xff},
    {step_water_spray_drop, 40, 0x03}, {step_water_spray_drop, 48, 0x04},
    {step_water_spray_drop, 12, 0xc2}, {step_water_spray_drop, 13, 0xc2},
    {step_water_spray_drop, 14, 0x25}, {step_water_spray_drop, 15, 0xff},
    {step_water_spray_drop, 40, 0x01}, {step_water_spray_drop, 48, 0x09},
    {step_water_spray_drop, 20, 0x05}, {step_water_spray_drop, 48, 0x01},
    {step_water_spray_drop, 19, 0x00}, {step_water_spray_drop, 20, 0x00},
    {step_water_spray_drop, 21, 0x00}, {step_water_spray_drop, 22, 0x00},
    {step_water_spray_drop, 23, 0x80}, {step_water_spray_drop, 27, 0x00},
    {step_water_spray_drop, 48, 0x01}, {step_water_spray_drop, 12, 0xde},
    {step_water_spray_drop, 13, 0xde}, {step_water_spray_drop, 14, 0x29},
    {step_water_spray_drop, 15, 0xff}, {step_water_spray_drop, 40, 0x00},
    {step_water_spray_drop, 41, 0x00}, {step_water_spray_drop, 42, 0x00},
    {step_water_spray_drop, 43, 0x00}, {step_water_spray_drop, 48, 0x04},
};

enum StepWaterSprayCalled : uint8_t { step_water_spray_calls_ground };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepWaterSprayCall {
    StepWaterSprayCalled called{};
    uint8_t argument_count{};
    StepWaterSprayRef arguments[1]{};
    StepWaterSprayRef result{};
};

inline constexpr StepWaterSprayCall step_water_spray_calls[] = {
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 100}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
    {step_water_spray_calls_ground, 1, {{step_water_spray_drop, 16}}, {-1, 99}},
};
// End of reference cases zzvhrttttv.

// Reference cases, generated: set qnnksgqxnt, 4 cases. Do not edit by hand.
enum StepSprayListBuffer : int8_t {
    step_spray_list_ring,
    step_spray_list_nodes,
    step_spray_list_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepSprayListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepSprayListCase {
    const char* name{};
    StepSprayListRef list_ref{};
    StepSprayListRef ring_sentinel{};
    int32_t ring_count{};
    StepSprayListRef nodes_n0_next{};
    StepSprayListRef nodes_n0_prev{};
    uint32_t nodes_n0_phase_value{};
    int32_t nodes_n0_x{};
    int32_t nodes_n0_y{};
    int32_t nodes_n0_z{};
    int32_t nodes_n0_dx{};
    int32_t nodes_n0_dy{};
    int32_t nodes_n0_dz{};
    int32_t nodes_n0_phase{};
    int32_t nodes_n0_delay{};
    int32_t nodes_n0_countdown{};
    StepSprayListRef nodes_n1_next{};
    StepSprayListRef nodes_n1_prev{};
    uint32_t nodes_n1_phase_value{};
    int32_t nodes_n1_x{};
    int32_t nodes_n1_y{};
    int32_t nodes_n1_z{};
    int32_t nodes_n1_dx{};
    int32_t nodes_n1_dy{};
    int32_t nodes_n1_dz{};
    int32_t nodes_n1_phase{};
    int32_t nodes_n1_delay{};
    int32_t nodes_n1_countdown{};
    StepSprayListRef nodes_n2_next{};
    StepSprayListRef nodes_n2_prev{};
    uint32_t nodes_n2_phase_value{};
    int32_t nodes_n2_x{};
    int32_t nodes_n2_y{};
    int32_t nodes_n2_z{};
    int32_t nodes_n2_dx{};
    int32_t nodes_n2_dy{};
    int32_t nodes_n2_dz{};
    int32_t nodes_n2_phase{};
    int32_t nodes_n2_delay{};
    int32_t nodes_n2_countdown{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    StepSprayListRef game_ptr{};
    uint32_t free_head{};
    int32_t result{};
    bool free_head_written{};
    uint32_t free_head_after{};
    /// Index into step_spray_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_spray_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepSprayListCase step_spray_list_cases[] = {
    {"one droplet finishes",
     {step_spray_list_ring, 0},
     {step_spray_list_nodes, 0},
     257,
     {step_spray_list_nodes, 60},
     {step_spray_list_nodes, 120},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {step_spray_list_nodes, 120},
     {step_spray_list_nodes, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     {step_spray_list_nodes, 0},
     {step_spray_list_nodes, 60},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_spray_list_game, 0},
     0u,
     257,
     true,
     939528508u,
     0,
     7,
     0,
     2},
    {"both droplets finish",
     {step_spray_list_ring, 0},
     {step_spray_list_nodes, 0},
     2,
     {step_spray_list_nodes, 60},
     {step_spray_list_nodes, 120},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {step_spray_list_nodes, 120},
     {step_spray_list_nodes, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     {step_spray_list_nodes, 0},
     {step_spray_list_nodes, 60},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     2,
     2,
     100u,
     {step_spray_list_game, 0},
     0u,
     0,
     true,
     939528568u,
     7,
     8,
     2,
     2},
    {"count reaches zero",
     {step_spray_list_ring, 0},
     {step_spray_list_nodes, 0},
     1,
     {step_spray_list_nodes, 60},
     {step_spray_list_nodes, 60},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {step_spray_list_nodes, 0},
     {step_spray_list_nodes, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     2,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     2,
     2,
     100u,
     {step_spray_list_game, 0},
     0u,
     0,
     true,
     939528508u,
     15,
     5,
     4,
     1},
    {"ring stays occupied",
     {step_spray_list_ring, 0},
     {step_spray_list_nodes, 0},
     4,
     {step_spray_list_nodes, 0},
     {step_spray_list_nodes, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     2,
     2,
     100u,
     {step_spray_list_game, 0},
     0u,
     1,
     false,
     0,
     20,
     0,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepSprayListChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepSprayListChange step_spray_list_changes[] = {
    {step_spray_list_ring, 12, 0x00},   {step_spray_list_nodes, 0, 0x78},
    {step_spray_list_nodes, 60, 0x00},  {step_spray_list_nodes, 61, 0x00},
    {step_spray_list_nodes, 63, 0x00},  {step_spray_list_nodes, 124, 0x00},
    {step_spray_list_nodes, 176, 0x01}, {step_spray_list_ring, 12, 0x00},
    {step_spray_list_nodes, 0, 0x00},   {step_spray_list_nodes, 4, 0x00},
    {step_spray_list_nodes, 60, 0x00},  {step_spray_list_nodes, 61, 0x00},
    {step_spray_list_nodes, 63, 0x00},  {step_spray_list_nodes, 120, 0x3c},
    {step_spray_list_nodes, 124, 0x00}, {step_spray_list_ring, 12, 0x00},
    {step_spray_list_nodes, 0, 0x00},   {step_spray_list_nodes, 4, 0x00},
    {step_spray_list_nodes, 61, 0x00},  {step_spray_list_nodes, 63, 0x00},
};

enum StepSprayListCalled : uint8_t { step_spray_list_calls_ground };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepSprayListCall {
    StepSprayListCalled called{};
    uint8_t argument_count{};
    StepSprayListRef arguments[1]{};
    StepSprayListRef result{};
};

inline constexpr StepSprayListCall step_spray_list_calls[] = {
    {step_spray_list_calls_ground, 1, {{step_spray_list_nodes, 84}}, {-1, 100}},
    {step_spray_list_calls_ground, 1, {{step_spray_list_nodes, 144}}, {-1, 50}},
    {step_spray_list_calls_ground, 1, {{step_spray_list_nodes, 84}}, {-1, 100}},
    {step_spray_list_calls_ground, 1, {{step_spray_list_nodes, 144}}, {-1, 100}},
    {step_spray_list_calls_ground, 1, {{step_spray_list_nodes, 84}}, {-1, 100}},
};
// End of reference cases qnnksgqxnt.

// Reference cases, generated: set gqznsmvmmx, 11 cases. Do not edit by hand.
enum VisitUnitsInWorldRectBuffer : int8_t {
    visit_units_in_world_rect_visitor,
    visit_units_in_world_rect_call_word,
    visit_units_in_world_rect_units,
    visit_units_in_world_rect_grid,
    visit_units_in_world_rect_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisitUnitsInWorldRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VisitUnitsInWorldRectCase {
    const char* name{};
    int32_t x0{};
    int32_t z0{};
    int32_t x1{};
    int32_t z1{};
    VisitUnitsInWorldRectRef visitor_ref{};
    VisitUnitsInWorldRectRef visitor_call_word{};
    uint32_t call_word_fn{};
    int32_t units_u1_x{};
    int32_t units_u1_z{};
    VisitUnitsInWorldRectRef units_u1_chain{};
    VisitUnitsInWorldRectRef units_u1_next{};
    int32_t units_u2_x{};
    int32_t units_u2_z{};
    VisitUnitsInWorldRectRef units_u2_chain{};
    VisitUnitsInWorldRectRef units_u2_next{};
    VisitUnitsInWorldRectRef grid_head_0_0{};
    VisitUnitsInWorldRectRef grid_head_1_0{};
    VisitUnitsInWorldRectRef grid_head_0_1{};
    VisitUnitsInWorldRectRef grid_head_1_1{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    VisitUnitsInWorldRectRef game_units_begin{};
    VisitUnitsInWorldRectRef game_units_end{};
    VisitUnitsInWorldRectRef game_unit_grid{};
    int32_t game_unit_grid_x{};
    int32_t game_unit_grid_y{};
    VisitUnitsInWorldRectRef game_ptr{};
    /// Index into visit_units_in_world_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VisitUnitsInWorldRectCase visit_units_in_world_rect_cases[] = {
    {"unit on the near edge",
     100,
     100,
     100,
     100,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     100,
     100,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     0,
     1},
    {"unit just outside",
     101,
     100,
     200,
     100,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     100,
     100,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     1,
     0},
    {"rows before columns",
     0,
     0,
     8388608,
     8388608,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     8388608,
     0,
     {-1, 0},
     {-1, 0},
     0,
     8388608,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {visit_units_in_world_rect_units, 624},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     1,
     2},
    {"last column of a two-wide grid",
     8388608,
     0,
     268435456,
     0,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     8388608,
     0,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     3,
     1},
    {"negative edge clamps to the first bucket",
     -100,
     0,
     -50,
     0,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     -80,
     0,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     4,
     1},
    {"child on the chain",
     0,
     0,
     200,
     200,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     10,
     10,
     {visit_units_in_world_rect_units, 624},
     {-1, 0},
     20,
     20,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     5,
     2},
    {"child left of rectangle",
     5,
     0,
     200,
     200,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     10,
     10,
     {visit_units_in_world_rect_units, 624},
     {-1, 0},
     4,
     20,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     7,
     1},
    {"child right of rectangle",
     0,
     0,
     200,
     200,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     10,
     10,
     {visit_units_in_world_rect_units, 624},
     {-1, 0},
     201,
     20,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     8,
     1},
    {"first bucket starts at zero",
     0,
     0,
     100,
     100,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     0,
     0,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     9,
     1},
    {"start one bucket past the last",
     16777216,
     0,
     16777216,
     0,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     16777216,
     0,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     10,
     1},
    {"child on near x edge",
     0,
     0,
     200,
     200,
     {visit_units_in_world_rect_visitor, 0},
     {visit_units_in_world_rect_call_word, 0},
     10339088u,
     10,
     10,
     {visit_units_in_world_rect_units, 624},
     {-1, 0},
     0,
     20,
     {-1, 0},
     {-1, 0},
     {visit_units_in_world_rect_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {visit_units_in_world_rect_units, 0},
     {visit_units_in_world_rect_units, 624},
     {visit_units_in_world_rect_grid, 0},
     2,
     2,
     {visit_units_in_world_rect_game, 0},
     11,
     2},
};

enum VisitUnitsInWorldRectCalled : uint8_t { visit_units_in_world_rect_calls_visit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VisitUnitsInWorldRectCall {
    VisitUnitsInWorldRectCalled called{};
    uint8_t argument_count{};
    VisitUnitsInWorldRectRef arguments[2]{};
    VisitUnitsInWorldRectRef result{};
};

inline constexpr VisitUnitsInWorldRectCall visit_units_in_world_rect_calls[] = {
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 624}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 624}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 312}},
     {-1, 0}},
    {visit_units_in_world_rect_calls_visit,
     2,
     {{visit_units_in_world_rect_visitor, 0}, {visit_units_in_world_rect_units, 624}},
     {-1, 0}},
};
// End of reference cases gqznsmvmmx.

// Reference cases, generated: set qwnpxnjztt, 11 cases. Do not edit by hand.
enum ResolveAimPositionBuffer : int8_t {
    resolve_aim_position_aim,
    resolve_aim_position_out,
    resolve_aim_position_units,
    resolve_aim_position_definition,
    resolve_aim_position_grid,
    resolve_aim_position_elsewhere,
    resolve_aim_position_game,
    resolve_aim_position_piece_out
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResolveAimPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResolveAimPositionCase {
    const char* name{};
    ResolveAimPositionRef aim_ref{};
    ResolveAimPositionRef out_ref{};
    uint16_t aim_flags{};
    int16_t aim_rise{};
    int16_t aim_heading_bias{};
    int16_t aim_piece{};
    ResolveAimPositionRef aim_plain_unit{};
    ResolveAimPositionRef aim_carried_unit{};
    int32_t aim_x{};
    int32_t aim_y{};
    int32_t aim_z{};
    int32_t aim_magnitude{};
    uint16_t units_u1_heading{};
    ResolveAimPositionRef units_u1_grid{};
    ResolveAimPositionRef units_u1_def{};
    int16_t definition_cruise_alt{};
    uint32_t definition_trait_flags{};
    uint8_t grid_plain_aim{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    ResolveAimPositionRef game_altitude_limit{};
    int32_t piece_out_x{};
    int32_t piece_out_y{};
    int32_t piece_out_z{};
    ResolveAimPositionRef game_ptr{};
    int32_t result{};
    /// Index into resolve_aim_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resolve_aim_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ResolveAimPositionCase resolve_aim_position_cases[] = {
    {"carried heading and a negative rise",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     67u,
     -2,
     7,
     3,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     0,
     18,
     0,
     1},
    {"plain cruise signed",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     0u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {-1, 0},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     4194304u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     18,
     2,
     1,
     0},
    {"plain cruise from the cell byte",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     0u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {-1, 0},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     3,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     20,
     2,
     1,
     0},
    {"carried unit is missing",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     1u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {-1, 0},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     0,
     22,
     0,
     1,
     0},
    {"carried grid cell is off the map",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     1u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_elsewhere, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     0,
     22,
     0,
     1,
     0},
    {"keep the stored height",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     8u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {-1, 0},
     0,
     4096,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     22,
     1,
     1,
     0},
    {"force plain wins over carried",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     129u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     3,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     23,
     2,
     1,
     0},
    {"height above the limit",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     8u,
     0,
     0,
     1,
     {resolve_aim_position_units, 312},
     {-1, 0},
     0,
     33488897,
     0,
     65536,
     100u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     25,
     3,
     1,
     0},
    {"carried heading bias crosses a step",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     67u,
     0,
     256,
     3,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     0u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     28,
     14,
     1,
     1},
    {"ignore bias across a step",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     3u,
     0,
     256,
     3,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     0u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     1000,
     2000,
     3000,
     {resolve_aim_position_game, 0},
     1,
     42,
     14,
     2,
     1},
    {"heading and rise wrap",
     {resolve_aim_position_aim, 0},
     {resolve_aim_position_out, 0},
     67u,
     1,
     256,
     3,
     {resolve_aim_position_units, 312},
     {resolve_aim_position_units, 312},
     0,
     0,
     0,
     65536,
     0u,
     {resolve_aim_position_grid, 0},
     {resolve_aim_position_definition, 0},
     5,
     0u,
     7u,
     4,
     4,
     20u,
     {resolve_aim_position_elsewhere, 0},
     2147483630,
     2147483647,
     2147483647,
     {resolve_aim_position_game, 0},
     1,
     56,
     18,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResolveAimPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ResolveAimPositionChange resolve_aim_position_changes[] = {
    {resolve_aim_position_aim, 38, 0x10}, {resolve_aim_position_aim, 39, 0x07},
    {resolve_aim_position_aim, 42, 0xd0}, {resolve_aim_position_aim, 43, 0x07},
    {resolve_aim_position_aim, 44, 0xfe}, {resolve_aim_position_aim, 45, 0xff},
    {resolve_aim_position_aim, 46, 0xb0}, {resolve_aim_position_aim, 47, 0x0b},
    {resolve_aim_position_aim, 48, 0x01}, {resolve_aim_position_out, 0, 0x10},
    {resolve_aim_position_out, 1, 0x07},  {resolve_aim_position_out, 4, 0xd0},
    {resolve_aim_position_out, 5, 0x07},  {resolve_aim_position_out, 6, 0xfe},
    {resolve_aim_position_out, 7, 0xff},  {resolve_aim_position_out, 8, 0xb0},
    {resolve_aim_position_out, 9, 0x0b},  {resolve_aim_position_out, 10, 0x01},
    {resolve_aim_position_aim, 44, 0x19}, {resolve_aim_position_out, 6, 0x19},
    {resolve_aim_position_aim, 44, 0x0a}, {resolve_aim_position_out, 6, 0x0a},
    {resolve_aim_position_out, 5, 0x10},  {resolve_aim_position_aim, 44, 0x0a},
    {resolve_aim_position_out, 6, 0x0a},  {resolve_aim_position_aim, 42, 0x00},
    {resolve_aim_position_out, 6, 0xff},  {resolve_aim_position_out, 7, 0x01},
    {resolve_aim_position_aim, 38, 0x30}, {resolve_aim_position_aim, 39, 0x0a},
    {resolve_aim_position_aim, 42, 0xd0}, {resolve_aim_position_aim, 43, 0x07},
    {resolve_aim_position_aim, 46, 0xa8}, {resolve_aim_position_aim, 47, 0x0b},
    {resolve_aim_position_aim, 48, 0x01}, {resolve_aim_position_out, 0, 0x30},
    {resolve_aim_position_out, 1, 0x0a},  {resolve_aim_position_out, 4, 0xd0},
    {resolve_aim_position_out, 5, 0x07},  {resolve_aim_position_out, 8, 0xa8},
    {resolve_aim_position_out, 9, 0x0b},  {resolve_aim_position_out, 10, 0x01},
    {resolve_aim_position_aim, 38, 0xe8}, {resolve_aim_position_aim, 39, 0x03},
    {resolve_aim_position_aim, 42, 0xd0}, {resolve_aim_position_aim, 43, 0x07},
    {resolve_aim_position_aim, 46, 0xb8}, {resolve_aim_position_aim, 47, 0x0b},
    {resolve_aim_position_aim, 48, 0x01}, {resolve_aim_position_out, 0, 0xe8},
    {resolve_aim_position_out, 1, 0x03},  {resolve_aim_position_out, 4, 0xd0},
    {resolve_aim_position_out, 5, 0x07},  {resolve_aim_position_out, 8, 0xb8},
    {resolve_aim_position_out, 9, 0x0b},  {resolve_aim_position_out, 10, 0x01},
    {resolve_aim_position_aim, 38, 0x36}, {resolve_aim_position_aim, 39, 0x06},
    {resolve_aim_position_aim, 41, 0x80}, {resolve_aim_position_aim, 42, 0xff},
    {resolve_aim_position_aim, 43, 0xff}, {resolve_aim_position_aim, 45, 0x80},
    {resolve_aim_position_aim, 46, 0xef}, {resolve_aim_position_aim, 47, 0xff},
    {resolve_aim_position_aim, 49, 0x80}, {resolve_aim_position_out, 0, 0x36},
    {resolve_aim_position_out, 1, 0x06},  {resolve_aim_position_out, 3, 0x80},
    {resolve_aim_position_out, 4, 0xff},  {resolve_aim_position_out, 5, 0xff},
    {resolve_aim_position_out, 7, 0x80},  {resolve_aim_position_out, 8, 0xef},
    {resolve_aim_position_out, 9, 0xff},  {resolve_aim_position_out, 11, 0x80},
};

enum ResolveAimPositionCalled : uint8_t { resolve_aim_position_calls_piece };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ResolveAimPositionCall {
    ResolveAimPositionCalled called{};
    uint8_t argument_count{};
    ResolveAimPositionRef arguments[3]{};
    ResolveAimPositionRef result{};
};

inline constexpr ResolveAimPositionCall resolve_aim_position_calls[] = {
    {resolve_aim_position_calls_piece,
     3,
     {{-2, 0}, {resolve_aim_position_units, 312}, {-1, 3}},
     {resolve_aim_position_piece_out, 0}},
    {resolve_aim_position_calls_piece,
     3,
     {{-2, 0}, {resolve_aim_position_units, 312}, {-1, 3}},
     {resolve_aim_position_piece_out, 0}},
    {resolve_aim_position_calls_piece,
     3,
     {{-2, 0}, {resolve_aim_position_units, 312}, {-1, 3}},
     {resolve_aim_position_piece_out, 0}},
    {resolve_aim_position_calls_piece,
     3,
     {{-2, 0}, {resolve_aim_position_units, 312}, {-1, 3}},
     {resolve_aim_position_piece_out, 0}},
};
// End of reference cases qwnpxnjztt.

// Reference cases, generated: set xrrqkytgqr, 12 cases. Do not edit by hand.
enum FindPassableCellBuffer : int8_t { find_passable_cell_defn, find_passable_cell_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindPassableCellRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindPassableCellCase {
    const char* name{};
    FindPassableCellRef def_ref{};
    int32_t packed{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    FindPassableCellRef game_ptr{};
    int32_t result{};
    /// Index into find_passable_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindPassableCellCase find_passable_cell_cases[] = {
    {"second call is the first ring",
     {find_passable_cell_defn, 0},
     655370,
     40,
     40,
     0u,
     {find_passable_cell_game, 0},
     589833,
     0,
     2},
    {"horizontal step skips the near row",
     {find_passable_cell_defn, 0},
     655370,
     40,
     40,
     0u,
     {find_passable_cell_game, 0},
     720905,
     2,
     5},
    {"far column of the first row",
     {find_passable_cell_defn, 0},
     655370,
     40,
     40,
     0u,
     {find_passable_cell_game, 0},
     589835,
     7,
     4},
    {"clamp keeps the last column",
     {find_passable_cell_defn, 0},
     655370,
     12,
     20,
     0u,
     {find_passable_cell_game, 0},
     524299,
     11,
     13},
    {"clamp keeps the last row",
     {find_passable_cell_defn, 0},
     131075,
     8,
     4,
     0u,
     {find_passable_cell_game, 0},
     196608,
     24,
     24},
    {"ring 63",
     {find_passable_cell_defn, 0},
     16777216,
     1,
     513,
     0u,
     {find_passable_cell_game, 0},
     12648448,
     48,
     126},
    {"ring 64 is not searched",
     {find_passable_cell_defn, 0},
     16777216,
     1,
     513,
     0u,
     {find_passable_cell_game, 0},
     16777216,
     174,
     127},
    {"low side stays inside earlier rows",
     {find_passable_cell_defn, 0},
     2,
     5,
     5,
     0u,
     {find_passable_cell_game, 0},
     0,
     301,
     12},
    {"high side stays inside earlier rows",
     {find_passable_cell_defn, 0},
     262146,
     5,
     5,
     0u,
     {find_passable_cell_game, 0},
     262144,
     313,
     13},
    {"first column clamp",
     {find_passable_cell_defn, 0},
     131072,
     5,
     5,
     0u,
     {find_passable_cell_game, 0},
     65536,
     326,
     2},
    {"last column clamp",
     {find_passable_cell_defn, 0},
     131076,
     5,
     5,
     0u,
     {find_passable_cell_game, 0},
     196611,
     328,
     4},
    {"start is passable",
     {find_passable_cell_defn, 0},
     65537,
     3,
     3,
     0u,
     {find_passable_cell_game, 0},
     65537,
     332,
     1},
};

enum FindPassableCellCalled : uint8_t { find_passable_cell_calls_move };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindPassableCellCall {
    FindPassableCellCalled called{};
    uint8_t argument_count{};
    FindPassableCellRef arguments[5]{};
    FindPassableCellRef result{};
};

inline constexpr FindPassableCellCall find_passable_cell_calls[] = {
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655370}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589833}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655370}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589833}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589834}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589835}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 720905}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655370}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589833}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589834}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589835}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655370}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589833}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589834}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 589835}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 720905}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 720906}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 720907}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655369}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 655371}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 524296}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 524297}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 524298}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 524299}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131075}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65538}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65539}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65540}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196610}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196611}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196612}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131074}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131076}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 2}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 3}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 5}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65537}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131073}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196609}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65541}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131077}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196613}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65536}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196608}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16777216}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16711680}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16842752}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16646144}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16908288}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16580608}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16973824}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16515072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17039360}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16449536}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17104896}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16384000}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17170432}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16318464}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17235968}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16252928}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17301504}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16187392}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17367040}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16121856}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17432576}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16056320}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17498112}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15990784}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17563648}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15925248}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17629184}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15859712}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17694720}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15794176}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17760256}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15728640}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17825792}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15663104}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17891328}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15597568}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17956864}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15532032}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18022400}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15466496}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18087936}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15400960}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18153472}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15335424}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18219008}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15269888}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18284544}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15204352}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18350080}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15138816}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18415616}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15073280}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18481152}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15007744}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18546688}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14942208}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18612224}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14876672}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18677760}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14811136}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18743296}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14745600}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18808832}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14680064}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18874368}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14614528}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18939904}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14548992}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19005440}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14483456}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19070976}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14417920}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19136512}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14352384}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19202048}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14286848}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19267584}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14221312}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19333120}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14155776}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19398656}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14090240}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19464192}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14024704}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19529728}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13959168}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19595264}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13893632}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19660800}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13828096}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19726336}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13762560}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19791872}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13697024}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19857408}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13631488}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19922944}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13565952}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19988480}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13500416}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20054016}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13434880}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20119552}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13369344}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20185088}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13303808}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20250624}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13238272}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20316160}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13172736}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20381696}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13107200}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20447232}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13041664}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20512768}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12976128}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20578304}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12910592}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20643840}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12845056}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20709376}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12779520}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20774912}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12713984}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20840448}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12648448}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16777216}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16711680}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16842752}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16646144}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16908288}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16580608}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16973824}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16515072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17039360}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16449536}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17104896}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16384000}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17170432}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16318464}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17235968}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16252928}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17301504}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16187392}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17367040}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16121856}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17432576}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 16056320}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17498112}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15990784}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17563648}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15925248}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17629184}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15859712}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17694720}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15794176}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17760256}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15728640}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17825792}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15663104}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17891328}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15597568}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 17956864}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15532032}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18022400}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15466496}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18087936}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15400960}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18153472}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15335424}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18219008}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15269888}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18284544}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15204352}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18350080}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15138816}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18415616}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15073280}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18481152}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 15007744}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18546688}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14942208}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18612224}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14876672}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18677760}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14811136}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18743296}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14745600}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18808832}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14680064}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18874368}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14614528}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 18939904}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14548992}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19005440}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14483456}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19070976}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14417920}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19136512}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14352384}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19202048}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14286848}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19267584}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14221312}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19333120}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14155776}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19398656}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14090240}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19464192}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 14024704}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19529728}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13959168}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19595264}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13893632}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19660800}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13828096}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19726336}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13762560}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19791872}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13697024}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19857408}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13631488}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19922944}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13565952}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 19988480}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13500416}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20054016}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13434880}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20119552}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13369344}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20185088}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13303808}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20250624}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13238272}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20316160}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13172736}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20381696}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13107200}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20447232}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 13041664}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20512768}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12976128}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20578304}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12910592}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20643840}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12845056}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20709376}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12779520}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20774912}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12713984}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20840448}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 12648448}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 20905984}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 2}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65537}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65538}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65539}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 3}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131073}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131074}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131075}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131076}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 262146}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196609}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196610}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196611}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 262145}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 262147}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131073}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131074}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131075}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131076}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196608}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 262144}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131072}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65536}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 131076}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65539}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65540}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 196611}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {find_passable_cell_calls_move,
     5,
     {{find_passable_cell_defn, 0}, {-1, 0}, {-1, 65537}, {-1, 1}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases xrrqkytgqr.

// clang-format off
// Reference cases, generated: set pkmxxytxzp, 12 cases. Do not edit by hand.
enum RefreshPlotHeightsBuffer : int8_t { refresh_plot_heights_game, refresh_plot_heights_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshPlotHeightsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RefreshPlotHeightsCase {
    const char* name{};
    uint32_t origin{};
    uint32_t extent{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    RefreshPlotHeightsRef game_plots{};
    uint8_t plots_data[168]{};
    RefreshPlotHeightsRef match{};
    /// Index into refresh_plot_heights_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RefreshPlotHeightsCase refresh_plot_heights_cases[] = {
    {"full", 0u, 196612u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 0, 12},
    {"centre", 65537u, 65537u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 12, 2},
    {"clipped", 4294967295u, 131075u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 14, 4},
    {"wide", 2u, 2147450879u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 18, 4},
    {"empty", 0u, 196608u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"negative", 65538u, 131071u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"negative_depth", 65537u, 4294901762u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"edge", 131075u, 196612u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"above", 4294836224u, 65539u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"left", 131068u, 65539u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 0},
    {"right", 1u, 65538u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 22, 4},
    {"below", 65536u, 131073u, 4, 3, {refresh_plot_heights_plots, 0}, {0u, 0u, 0u, 0u, 170u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 95u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 23u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 17u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 201u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 44u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 93u, 44u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {refresh_plot_heights_game, 0}, 26, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshPlotHeightsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RefreshPlotHeightsChange refresh_plot_heights_changes[] = {
    {refresh_plot_heights_plots, 5, 0xff},
    {refresh_plot_heights_plots, 6, 0x14},
    {refresh_plot_heights_plots, 19, 0xff},
    {refresh_plot_heights_plots, 20, 0x02},
    {refresh_plot_heights_plots, 33, 0x11},
    {refresh_plot_heights_plots, 34, 0x00},
    {refresh_plot_heights_plots, 61, 0xff},
    {refresh_plot_heights_plots, 62, 0x17},
    {refresh_plot_heights_plots, 75, 0xff},
    {refresh_plot_heights_plots, 76, 0x11},
    {refresh_plot_heights_plots, 89, 0xaa},
    {refresh_plot_heights_plots, 90, 0x00},
    {refresh_plot_heights_plots, 75, 0xaa},
    {refresh_plot_heights_plots, 76, 0x00},
    {refresh_plot_heights_plots, 5, 0x11},
    {refresh_plot_heights_plots, 6, 0x00},
    {refresh_plot_heights_plots, 19, 0xc9},
    {refresh_plot_heights_plots, 20, 0x00},
    {refresh_plot_heights_plots, 33, 0xff},
    {refresh_plot_heights_plots, 34, 0x11},
    {refresh_plot_heights_plots, 89, 0x5d},
    {refresh_plot_heights_plots, 90, 0x02},
    {refresh_plot_heights_plots, 19, 0xaa},
    {refresh_plot_heights_plots, 20, 0x0b},
    {refresh_plot_heights_plots, 33, 0xff},
    {refresh_plot_heights_plots, 34, 0x14},
    {refresh_plot_heights_plots, 61, 0xc9},
    {refresh_plot_heights_plots, 62, 0x00},
};
// End of reference cases pkmxxytxzp.

// clang-format on

namespace {

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::AimPosition;
using oa::kingdoms::sim::map::CellGradeWindow;
using oa::kingdoms::sim::map::CellIndex;
using oa::kingdoms::sim::map::CellPoint;
using oa::kingdoms::sim::map::FootprintHooks;
using oa::kingdoms::sim::map::GridCell;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::MapWorld;
using oa::kingdoms::sim::map::MotionClock;
using oa::kingdoms::sim::map::SeaProbe;
using oa::kingdoms::sim::map::SprayList;
using oa::kingdoms::sim::map::SprayNode;
using oa::kingdoms::sim::map::UnitGridCell;
using oa::kingdoms::sim::map::WaterDroplet;
using oa::kingdoms::sim::map::feature_none;
using oa::kingdoms::sim::map::footprint_not_implemented;
using oa::kingdoms::sim::map::map_clear_cell_window;
using oa::kingdoms::sim::map::map_clear_footprint_ids;
using oa::kingdoms::sim::map::map_find_passable_cell;
using oa::kingdoms::sim::map::map_footprint_base_height;
using oa::kingdoms::sim::map::map_footprint_clear_of_units;
using oa::kingdoms::sim::map::map_grade_cell;
using oa::kingdoms::sim::map::map_grade_rect;
using oa::kingdoms::sim::map::map_grade_rect_with_edges;
using oa::kingdoms::sim::map::map_link_unit_plot;
using oa::kingdoms::sim::map::map_load_window_grade;
using oa::kingdoms::sim::map::map_refresh_footprint;
using oa::kingdoms::sim::map::map_resolve_aim_position;
using oa::kingdoms::sim::map::map_sample_above_sea;
using oa::kingdoms::sim::map::map_stamp_footprint;
using oa::kingdoms::sim::map::map_step_spray_list;
using oa::kingdoms::sim::map::map_step_water_spray;
using oa::kingdoms::sim::map::map_store_window_grade;
using oa::kingdoms::sim::map::map_test_move_cells;
using oa::kingdoms::sim::map::map_test_yard_cells;
using oa::kingdoms::sim::map::map_unlink_unit_plot;
using oa::kingdoms::sim::map::map_visit_units_in_rect;
using oa::kingdoms::sim::map::map_visit_units_in_world_rect;
using oa::kingdoms::sim::map::map_walk_until_shore_change;
using oa::kingdoms::sim::map::plot_mark_road;
using oa::kingdoms::sim::map::spray_link_none;

constexpr int32_t window_last = 288;

int32_t window_index(int32_t origin_z, int32_t origin_x, int32_t x, int32_t z) {
    return (z - origin_z) * 17 - origin_x + x;
}

template <typename Change>
void apply_bytes(
    uint8_t* bytes,
    size_t size,
    int8_t buffer,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[first + i].buffer != buffer) {
            continue;
        }
        const uint32_t offset = changes[first + i].offset;
        OA_CHECK(offset < size);
        bytes[offset] = changes[first + i].value;
    }
}

MovementClass make_class(
    int16_t span_x,
    int16_t span_z,
    int16_t max_water_depth,
    int16_t min_water_depth,
    int16_t bad_max_water_depth,
    int16_t bad_min_water_depth,
    uint8_t max_slope,
    uint8_t bad_slope,
    uint8_t max_water_slope,
    uint8_t bad_water_slope,
    uint32_t noted_unit,
    uint32_t near_tick,
    uint32_t far_tick
) {
    MovementClass grader{};
    grader.footprint_x = span_x;
    grader.footprint_z = span_z;
    grader.max_water_depth = max_water_depth;
    grader.min_water_depth = min_water_depth;
    grader.bad_max_water_depth = bad_max_water_depth;
    grader.bad_min_water_depth = bad_min_water_depth;
    grader.max_slope = max_slope;
    grader.bad_slope = bad_slope;
    grader.max_water_slope = max_water_slope;
    grader.bad_water_slope = bad_water_slope;
    grader.noted_unit = noted_unit;
    grader.near_tick = near_tick;
    grader.far_tick = far_tick;
    return grader;
}

MapPlot open_plot() {
    MapPlot plot{};
    plot.height = 40;
    plot.high_height = 40;
    plot.low_height = 40;
    plot.feature = feature_none;
    return plot;
}

void expect_slot(
    const CellGradeWindow& window,
    int32_t origin_z,
    int32_t origin_x,
    int32_t x,
    int32_t z,
    int32_t before,
    bool written,
    int32_t after
) {
    const int32_t index = window_index(origin_z, origin_x, x, z);
    OA_CHECK(index >= 0 && index <= window_last);
    OA_CHECK(window.cells[index] == (written ? after : before));
}

void check_windows() {
    for (const ClearCellWindowCase& c : clear_cell_window_cases) {
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        window.cells[0] = c.win_first;
        window.cells[window_last] = c.win_last;
        map_clear_cell_window(window, c.origin_x, c.origin_z);
        OA_CHECK(window.origin_x == c.win_ox_after);
        OA_CHECK(window.origin_z == c.win_oz_after);
        OA_CHECK(window.cells[0] == c.win_first_after);
        OA_CHECK(window.cells[window_last] == c.win_last_after);
    }
    for (const StoreWindowGradeCase& c : store_window_grade_cases) {
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        const int32_t one = window_index(c.win_oz, c.win_ox, 1, 0);
        const int32_t two = window_index(c.win_oz, c.win_ox, 2, 3);
        window.cells[one] = c.cell_1_0;
        window.cells[two] = c.cell_2_3;
        map_store_window_grade(window, c.x, c.z, c.grade);
        expect_slot(
            window, c.win_oz, c.win_ox, 1, 0, c.cell_1_0, c.cell_1_0_written, c.cell_1_0_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 2, 3, c.cell_2_3, c.cell_2_3_written, c.cell_2_3_after
        );
    }
    for (const LoadWindowGradeCase& c : load_window_grade_cases) {
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        window.cells[window_index(c.win_oz, c.win_ox, 1, 0)] = c.cell_1_0;
        window.cells[window_index(c.win_oz, c.win_ox, 0, 0)] = c.cell_0_0;
        OA_CHECK(map_load_window_grade(window, c.x, c.z) == c.result);
    }
}

void check_grade_cell() {
    for (const GradeCellCase& c : grade_cell_cases) {
        uint32_t noted = 0;
        if (c.grader_noted_unit.buffer == grade_cell_units) {
            // The unit pool includes the unused slot zero.
            noted = static_cast<uint32_t>(c.grader_noted_unit.offset / sizeof(KingdomsUnit));
        }
        const MovementClass grader = make_class(
            c.grader_span_x,
            c.grader_span_z,
            c.grader_max_water_depth,
            c.grader_min_water_depth,
            c.grader_bad_max_water_depth,
            c.grader_bad_min_water_depth,
            c.grader_max_slope,
            c.grader_bad_slope,
            c.grader_max_water_slope,
            c.grader_bad_water_slope,
            noted,
            c.grader_near_tick,
            c.grader_far_tick
        );
        MapPlot plot{};
        plot.ground_unit = c.plot_ground;
        plot.high_height = c.plot_high;
        plot.low_height = c.plot_low;
        plot.feature = c.plot_feature;
        plot.back_z = c.plot_back_z;
        plot.back_x = c.plot_back_x;
        plot.marks = c.plot_marks;
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        game.feature_def_count = c.game_feature_count;
        KingdomsFeature feature{};
        feature.flags = c.features_flags;
        KingdomsUnit units[2]{};
        units[1].flags = c.units_u1_flags;
        units[1].def = 0;
        MotionClock clock{};
        clock.stamp = c.motion_stamp;
        if (c.units_u1_motion.buffer == grade_cell_motion) {
            units[1].motion = 1;
        }
        KingdomsUnitDef def{};
        def.capability_flags = c.definition_capability;
        MapWorld world{};
        world.game = &game;
        world.units = units;
        world.units_end = units + 1;
        world.definitions = &def;
        world.definition_count = 1;
        world.features = &feature;
        if (units[1].motion != 0) {
            world.motions = &clock;
            world.motion_count = 1;
        }
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        const int32_t slot = window_index(c.win_oz, c.win_ox, 1, 1);
        OA_CHECK(slot >= 0 && slot <= window_last);
        window.cells[slot] = c.cell_1_1;
        const int32_t got = map_grade_cell(grader, plot, c.x, c.z, &window, world);
        OA_CHECK(got == c.result);
        expect_slot(
            window, c.win_oz, c.win_ox, 1, 1, c.cell_1_1, c.cell_1_1_written, c.cell_1_1_after
        );
    }
}

// clang-format off
// Reference cases, generated: set tqwnzjqnhx, 4 cases. Do not edit by hand.
enum GradeAnchorBuffer : int8_t { grade_anchor_grader, grade_anchor_plots, grade_anchor_game, grade_anchor_features };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradeAnchorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GradeAnchorCase {
    const char* name{};
    GradeAnchorRef class_ref{};
    GradeAnchorRef plot_ref{};
    int32_t x{};
    int32_t z{};
    int16_t grader_footprint_x{};
    int16_t grader_footprint_z{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    uint16_t plots_anchor{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    GradeAnchorRef game_feature_defs{};
    GradeAnchorRef game_plots{};
    GradeAnchorRef game_ptr{};
    int32_t kept{};
    int32_t result{};
    bool kept_written{};
    int32_t kept_after{};
};
inline constexpr GradeAnchorCase grade_anchor_cases[] = {
    {"anchor holds no feature", {grade_anchor_grader, 0}, {grade_anchor_plots, 14}, 1, 0, 1, 1, 100u, 10u, 65535u, 2, 1, 50u, 3, {grade_anchor_features, 0}, {grade_anchor_plots, 0}, {grade_anchor_game, 0}, 0, 6, true, 7},
    {"anchor is another continuation", {grade_anchor_grader, 0}, {grade_anchor_plots, 14}, 1, 0, 1, 1, 100u, 10u, 65534u, 2, 1, 50u, 3, {grade_anchor_features, 0}, {grade_anchor_plots, 0}, {grade_anchor_game, 0}, 0, 6, true, 7},
    {"anchor is a sentinel", {grade_anchor_grader, 0}, {grade_anchor_plots, 14}, 1, 0, 1, 1, 100u, 10u, 65530u, 2, 1, 50u, 3, {grade_anchor_features, 0}, {grade_anchor_plots, 0}, {grade_anchor_game, 0}, 0, 6, true, 7},
    {"anchor blocks", {grade_anchor_grader, 0}, {grade_anchor_plots, 14}, 1, 0, 1, 1, 100u, 10u, 0u, 2, 1, 50u, 3, {grade_anchor_features, 0}, {grade_anchor_plots, 0}, {grade_anchor_game, 0}, 0, 0, true, 1},
};
// End of reference cases tqwnzjqnhx.
// clang-format on

/// A continuation reads its anchor's feature, with and without the window.
void check_grade_anchor() {
    for (const GradeAnchorCase& c : grade_anchor_cases) {
        const MovementClass grader = make_class(
            c.grader_footprint_x,
            c.grader_footprint_z,
            30,
            -10000,
            10,
            -10000,
            10,
            5,
            12,
            8,
            0,
            c.grader_near_tick,
            c.grader_far_tick
        );
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        game.feature_def_count = c.game_feature_count;
        KingdomsFeature features[3]{};
        features[0].flags = 0x20;
        MapPlot plots[2]{};
        for (MapPlot& plot : plots) {
            plot.low_height = 60;
            plot.high_height = 60;
        }
        plots[0].feature = c.plots_anchor;
        plots[1].feature = 0xfffe;
        plots[1].back_x = 1;
        MapWorld world{};
        world.game = &game;
        world.plots = plots;
        world.features = features;
        CellGradeWindow window{};
        OA_CHECK(map_grade_cell(grader, plots[1], c.x, c.z, &window, world) == c.result);
        OA_CHECK(window.cells[1] == c.kept_after);
        OA_CHECK(map_grade_cell(grader, plots[1], c.x, c.z, nullptr, world) == c.result);
    }
}

void check_grade_rect() {
    for (const GradeRectCase& c : grade_rect_cases) {
        const MovementClass grader = make_class(
            c.grader_span_x,
            c.grader_span_z,
            c.grader_max_water_depth,
            c.grader_min_water_depth,
            c.grader_bad_max_water_depth,
            c.grader_bad_min_water_depth,
            c.grader_max_slope,
            c.grader_bad_slope,
            c.grader_max_water_slope,
            c.grader_bad_water_slope,
            0,
            c.grader_near_tick,
            c.grader_far_tick
        );
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        std::vector<MapPlot> plots(
            static_cast<size_t>(c.game_tiles_x) * static_cast<size_t>(c.game_tiles_y), open_plot()
        );
        if (std::strcmp(c.name, "road then open") == 0) {
            plots[static_cast<size_t>(c.game_tiles_x) + 1].marks = plot_mark_road;
        }
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        const int32_t got =
            map_grade_rect(grader, c.origin_x, c.origin_z, c.width, c.height, &window, world);
        OA_CHECK(got == c.result);
        expect_slot(
            window, c.win_oz, c.win_ox, 0, 0, c.cell_0_0, c.cell_0_0_written, c.cell_0_0_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 1, 0, c.cell_1_0, c.cell_1_0_written, c.cell_1_0_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 1, 1, c.cell_1_1, c.cell_1_1_written, c.cell_1_1_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 2, 1, c.cell_2_1, c.cell_2_1_written, c.cell_2_1_after
        );
    }
}

bool edge_blocked(const char* name, int32_t x, int32_t z) {
    struct Hit {
        const char* name;
        int32_t x;
        int32_t z;
    };

    const Hit hits[] = {
        {"top misses the far cell", 5, 4},
        {"right starts one early", 6, 4},
        {"right is one short", 6, 5},
        {"bottom starts one early", 5, 6},
        {"bottom is one short", 6, 6},
        {"left is one short", 4, 6},
        {"left starts one early", 4, 5},
    };
    for (const Hit& hit : hits) {
        if (std::strcmp(name, hit.name) == 0) {
            return x == hit.x && z == hit.z;
        }
    }
    return false;
}

void check_grade_edges() {
    for (const GradeRectWithEdgesCase& c : grade_rect_with_edges_cases) {
        const MovementClass grader = make_class(
            c.grader_span_x,
            c.grader_span_z,
            c.grader_max_water_depth,
            c.grader_min_water_depth,
            c.grader_bad_max_water_depth,
            c.grader_bad_min_water_depth,
            c.grader_max_slope,
            c.grader_bad_slope,
            c.grader_max_water_slope,
            c.grader_bad_water_slope,
            0,
            c.grader_near_tick,
            c.grader_far_tick
        );
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        game.feature_def_count = c.game_feature_count;
        KingdomsFeature feature{};
        feature.flags = c.features_flags;
        std::vector<MapPlot> plots(
            static_cast<size_t>(c.game_tiles_x) * static_cast<size_t>(c.game_tiles_y), open_plot()
        );
        for (int32_t z = 0; z < c.game_tiles_y; ++z) {
            for (int32_t x = 0; x < c.game_tiles_x; ++x) {
                MapPlot& plot = plots[static_cast<size_t>(z * c.game_tiles_x + x)];
                if (edge_blocked(c.name, x, z)) {
                    plot.feature = 0;
                }
                if (std::strcmp(c.name, "inner grade four") == 0 && x == 5 && z == 5) {
                    plot.high_height = 55;
                    plot.low_height = 50;
                }
            }
        }
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        world.features = &feature;
        CellGradeWindow window{};
        window.origin_x = c.win_ox;
        window.origin_z = c.win_oz;
        const int32_t got =
            map_grade_rect_with_edges(grader, c.origin_x, c.origin_z, &window, world);
        OA_CHECK(got == c.result);
        expect_slot(
            window, c.win_oz, c.win_ox, 3, 3, c.cell_3_3, c.cell_3_3_written, c.cell_3_3_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 4, 3, c.cell_4_3, c.cell_4_3_written, c.cell_4_3_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 5, 3, c.cell_5_3, c.cell_5_3_written, c.cell_5_3_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 6, 3, c.cell_6_3, c.cell_6_3_written, c.cell_6_3_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 7, 3, c.cell_7_3, c.cell_7_3_written, c.cell_7_3_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 3, 4, c.cell_3_4, c.cell_3_4_written, c.cell_3_4_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 4, 4, c.cell_4_4, c.cell_4_4_written, c.cell_4_4_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 5, 4, c.cell_5_4, c.cell_5_4_written, c.cell_5_4_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 6, 4, c.cell_6_4, c.cell_6_4_written, c.cell_6_4_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 7, 4, c.cell_7_4, c.cell_7_4_written, c.cell_7_4_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 3, 5, c.cell_3_5, c.cell_3_5_written, c.cell_3_5_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 4, 5, c.cell_4_5, c.cell_4_5_written, c.cell_4_5_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 5, 5, c.cell_5_5, c.cell_5_5_written, c.cell_5_5_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 6, 5, c.cell_6_5, c.cell_6_5_written, c.cell_6_5_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 7, 5, c.cell_7_5, c.cell_7_5_written, c.cell_7_5_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 3, 6, c.cell_3_6, c.cell_3_6_written, c.cell_3_6_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 4, 6, c.cell_4_6, c.cell_4_6_written, c.cell_4_6_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 5, 6, c.cell_5_6, c.cell_5_6_written, c.cell_5_6_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 6, 6, c.cell_6_6, c.cell_6_6_written, c.cell_6_6_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 7, 6, c.cell_7_6, c.cell_7_6_written, c.cell_7_6_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 3, 7, c.cell_3_7, c.cell_3_7_written, c.cell_3_7_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 4, 7, c.cell_4_7, c.cell_4_7_written, c.cell_4_7_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 5, 7, c.cell_5_7, c.cell_5_7_written, c.cell_5_7_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 6, 7, c.cell_6_7, c.cell_6_7_written, c.cell_6_7_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 7, 7, c.cell_7_7, c.cell_7_7_written, c.cell_7_7_after
        );
        expect_slot(
            window, c.win_oz, c.win_ox, 0, 5, c.cell_0_5, c.cell_0_5_written, c.cell_0_5_after
        );
    }
}

void paint_height(
    std::vector<MapPlot>& plots, int32_t tiles_x, int32_t x, int32_t z, uint8_t height
) {
    if (x < 0 || z < 0) {
        return;
    }
    const size_t index = static_cast<size_t>(z * tiles_x + x);
    if (index >= plots.size()) {
        return;
    }
    plots[index].height = height;
    plots[index].feature = feature_none;
}

void check_shore() {
    for (const WalkUntilShoreChangeCase& c : walk_until_shore_change_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        std::vector<MapPlot> plots(
            static_cast<size_t>(c.game_tiles_x) * static_cast<size_t>(c.game_tiles_y), open_plot()
        );
        for (MapPlot& plot : plots) {
            plot.height = 0;
            plot.high_height = 0;
            plot.low_height = 0;
        }
        if (std::strcmp(c.name, "bias stops one inland") == 0 ||
            std::strcmp(c.name, "different row and column") == 0) {
            paint_height(plots, c.game_tiles_x, c.cell_x, 3, 0);
            paint_height(plots, c.game_tiles_x, c.cell_x, 2, 9);
            paint_height(plots, c.game_tiles_x, c.cell_x, 1, 10);
        }
        if (std::strcmp(c.name, "step from cell centre") == 0) {
            paint_height(plots, c.game_tiles_x, 4, 3, 30);
        }
        if (std::strcmp(c.name, "heading 3292 stops southwest") == 0) {
            paint_height(plots, c.game_tiles_x, 20, 20, 0);
            paint_height(plots, c.game_tiles_x, 19, 19, 30);
            paint_height(plots, c.game_tiles_x, 20, 19, 30);
            paint_height(plots, c.game_tiles_x, 19, 20, 30);
            paint_height(plots, c.game_tiles_x, 21, 19, 30);
            paint_height(plots, c.game_tiles_x, 19, 21, 30);
        }
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        const CellIndex cell{c.cell_x, c.cell_z};
        CellIndex out_cell{};
        if (c.call_count) {
            const auto& first = walk_until_shore_change_calls[c.first_call];
            OA_CHECK(first.arguments[0].buffer == walk_until_shore_change_cell);
            OA_CHECK(map_cell_height_byte(game, plots, cell) == first.result.offset);
        }
        const int32_t got = map_walk_until_shore_change(cell, c.heading, out_cell, world);
        if (c.call_count == 0) {
            OA_CHECK((c.result & 0xff) == 0);
            OA_CHECK(got == 0);
            OA_CHECK(out_cell.x == 0 && out_cell.z == 0);
            continue;
        }
        OA_CHECK(got == c.result);
        uint8_t expect[4] = {};
        apply_bytes(
            expect,
            sizeof expect,
            walk_until_shore_change_out,
            walk_until_shore_change_changes,
            c.first_change,
            c.change_count
        );
        uint8_t actual[4] = {};
        std::memcpy(actual, &out_cell, sizeof actual);
        OA_CHECK(std::memcmp(actual, expect, sizeof expect) == 0);
    }
}

void flat_ground(std::vector<MapPlot>& plots, uint8_t height) {
    for (MapPlot& plot : plots) {
        plot.height = height;
        plot.high_height = height;
        plot.low_height = height;
        plot.feature = feature_none;
    }
}

void check_sample() {
    for (const SampleAboveSeaCase& c : sample_above_sea_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        std::vector<MapPlot> plots(
            static_cast<size_t>(c.game_tiles_x) * static_cast<size_t>(c.game_tiles_y), open_plot()
        );
        if (!plots.empty() && c.call_count > 0) {
            flat_ground(
                plots, static_cast<uint8_t>(sample_above_sea_calls[c.first_call].result.offset)
            );
        }
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        SeaProbe probe{};
        probe.point = {c.probe_px, c.probe_py, c.probe_pz};
        probe.limit = c.probe_limit;
        OA_CHECK(map_sample_above_sea(probe, c.sample, world) == c.result);
    }
}

void check_spray_step() {
    for (const StepWaterSprayCase& c : step_water_spray_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        std::vector<MapPlot> plots(4, open_plot());
        OA_CHECK(c.call_count == 1);
        flat_ground(
            plots, static_cast<uint8_t>(step_water_spray_calls[c.first_call].result.offset)
        );
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        WaterDroplet spray{};
        spray.phase_value = c.drop_phase_value;
        spray.x = c.drop_x;
        spray.y = c.drop_y;
        spray.z = c.drop_z;
        spray.dx = c.drop_dx;
        spray.dy = c.drop_dy;
        spray.dz = c.drop_dz;
        spray.phase = c.drop_phase;
        spray.phase_delay = c.drop_phase_delay;
        spray.countdown = c.drop_countdown;
        uint8_t expect[sizeof(WaterDroplet)] = {};
        std::memcpy(expect, &spray, sizeof spray);
        apply_bytes(
            expect,
            sizeof expect,
            step_water_spray_drop,
            step_water_spray_changes,
            c.first_change,
            c.change_count
        );
        const int32_t got = map_step_water_spray(spray, world);
        OA_CHECK(got == c.result);
        OA_CHECK(std::memcmp(&spray, expect, sizeof spray) == 0);
    }
}

uint32_t spray_index(const StepSprayListRef& ref) {
    if (ref.buffer < 0) {
        return spray_link_none;
    }
    return static_cast<uint32_t>(ref.offset / static_cast<int64_t>(sizeof(SprayNode)));
}

void fill_drop(
    WaterDroplet& drop,
    uint32_t phase_value,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t dx,
    int32_t dy,
    int32_t dz,
    int32_t phase,
    int32_t delay,
    int32_t countdown
) {
    drop = {};
    drop.phase_value = phase_value;
    drop.x = x;
    drop.y = y;
    drop.z = z;
    drop.dx = dx;
    drop.dy = dy;
    drop.dz = dz;
    drop.phase = phase;
    drop.phase_delay = delay;
    drop.countdown = countdown;
}

void overlay_drop(uint8_t* bytes, uint32_t node, const StepSprayListCase& c) {
    const uint32_t base = 8u + node * static_cast<uint32_t>(sizeof(SprayNode));
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const StepSprayListChange& change = step_spray_list_changes[c.first_change + i];
        if (change.buffer != step_spray_list_nodes) {
            continue;
        }
        if (change.offset < base || change.offset >= base + sizeof(WaterDroplet)) {
            continue;
        }
        bytes[change.offset - base] = change.value;
    }
}

void check_spray_list() {
    for (const StepSprayListCase& c : step_spray_list_cases) {
        int32_t sampled[3] = {-1, -1, -1};
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const StepSprayListCall& call = step_spray_list_calls[c.first_call + i];
            int node = -1;
            if (call.arguments[0].offset == 24) {
                node = 0;
            } else if (call.arguments[0].offset == 84) {
                node = 1;
            } else if (call.arguments[0].offset == 144) {
                node = 2;
            }
            OA_CHECK(node >= 0);
            sampled[node] = static_cast<int32_t>(call.result.offset);
        }
        SprayNode nodes[3]{};
        nodes[0].next = spray_index(c.nodes_n0_next);
        nodes[0].prev = spray_index(c.nodes_n0_prev);
        fill_drop(
            nodes[0].drop,
            c.nodes_n0_phase_value,
            c.nodes_n0_x,
            c.nodes_n0_y,
            c.nodes_n0_z,
            c.nodes_n0_dx,
            c.nodes_n0_dy,
            c.nodes_n0_dz,
            c.nodes_n0_phase,
            c.nodes_n0_delay,
            c.nodes_n0_countdown
        );
        nodes[1].next = spray_index(c.nodes_n1_next);
        nodes[1].prev = spray_index(c.nodes_n1_prev);
        fill_drop(
            nodes[1].drop,
            c.nodes_n1_phase_value,
            c.nodes_n1_x,
            c.nodes_n1_y,
            c.nodes_n1_z,
            c.nodes_n1_dx,
            c.nodes_n1_dy,
            c.nodes_n1_dz,
            c.nodes_n1_phase,
            c.nodes_n1_delay,
            c.nodes_n1_countdown
        );
        nodes[2].next = spray_index(c.nodes_n2_next);
        nodes[2].prev = spray_index(c.nodes_n2_prev);
        fill_drop(
            nodes[2].drop,
            c.nodes_n2_phase_value,
            c.nodes_n2_x,
            c.nodes_n2_y,
            c.nodes_n2_z,
            c.nodes_n2_dx,
            c.nodes_n2_dy,
            c.nodes_n2_dz,
            c.nodes_n2_phase,
            c.nodes_n2_delay,
            c.nodes_n2_countdown
        );
        const bool split = sampled[1] >= 0 && sampled[2] >= 0 && sampled[1] != sampled[2];
        if (split) {
            nodes[2].drop.x = static_cast<int32_t>(OA_KINGDOMS_CELL) * 2;
        }
        KingdomsGame game{};
        game.map_tiles_x = 4;
        game.map_tiles_y = 4;
        game.sea_level = c.game_sea;
        std::vector<MapPlot> plots(16, open_plot());
        flat_ground(plots, 0);
        if (sampled[1] >= 0) {
            plots[0].height = static_cast<uint8_t>(sampled[1]);
        }
        if (sampled[2] >= 0) {
            const int32_t cell = split ? 2 : 0;
            plots[static_cast<size_t>(cell)].height = static_cast<uint8_t>(sampled[2]);
        }
        MapWorld world{};
        world.game = &game;
        world.plots = plots.data();
        SprayList list{};
        list.sentinel = spray_index(c.ring_sentinel);
        list.count = c.ring_count;
        uint32_t free_head = spray_link_none;
        const int32_t got = map_step_spray_list(list, nodes, 3, free_head, world);
        OA_CHECK(got == c.result);
        if (std::strcmp(c.name, "one droplet finishes") == 0) {
            OA_CHECK(list.count == 0x100);
            OA_CHECK(free_head == 1u);
            OA_CHECK(nodes[0].next == 2u);
            OA_CHECK(nodes[0].prev == 2u);
            OA_CHECK(nodes[1].next == spray_link_none);
            OA_CHECK(nodes[1].prev == 0u);
            OA_CHECK(nodes[2].next == 0u);
            OA_CHECK(nodes[2].prev == 0u);
        } else if (std::strcmp(c.name, "both droplets finish") == 0) {
            OA_CHECK(list.count == 0);
            OA_CHECK(free_head == 2u);
            OA_CHECK(nodes[0].next == 0u);
            OA_CHECK(nodes[0].prev == 0u);
            OA_CHECK(nodes[1].next == spray_link_none);
            OA_CHECK(nodes[1].prev == 0u);
            OA_CHECK(nodes[2].next == 1u);
            OA_CHECK(nodes[2].prev == 0u);
        } else if (std::strcmp(c.name, "count reaches zero") == 0) {
            OA_CHECK(list.count == 0);
            OA_CHECK(free_head == 1u);
            OA_CHECK(nodes[0].next == 0u);
            OA_CHECK(nodes[0].prev == 0u);
            OA_CHECK(nodes[1].next == spray_link_none);
            OA_CHECK(nodes[1].prev == 0u);
        } else {
            OA_CHECK(list.count == 4);
            OA_CHECK(free_head == spray_link_none);
            OA_CHECK(nodes[0].next == 0u);
            OA_CHECK(nodes[0].prev == 0u);
        }
        for (uint32_t node = 0; node < 3; ++node) {
            uint8_t expect[sizeof(WaterDroplet)] = {};
            const WaterDroplet* source = node == 0   ? &nodes[0].drop
                                         : node == 1 ? &nodes[1].drop
                                                     : &nodes[2].drop;
            WaterDroplet initial{};
            if (node == 0) {
                fill_drop(
                    initial,
                    c.nodes_n0_phase_value,
                    c.nodes_n0_x,
                    c.nodes_n0_y,
                    c.nodes_n0_z,
                    c.nodes_n0_dx,
                    c.nodes_n0_dy,
                    c.nodes_n0_dz,
                    c.nodes_n0_phase,
                    c.nodes_n0_delay,
                    c.nodes_n0_countdown
                );
            } else if (node == 1) {
                fill_drop(
                    initial,
                    c.nodes_n1_phase_value,
                    c.nodes_n1_x,
                    c.nodes_n1_y,
                    c.nodes_n1_z,
                    c.nodes_n1_dx,
                    c.nodes_n1_dy,
                    c.nodes_n1_dz,
                    c.nodes_n1_phase,
                    c.nodes_n1_delay,
                    c.nodes_n1_countdown
                );
            } else {
                fill_drop(
                    initial,
                    c.nodes_n2_phase_value,
                    split ? static_cast<int32_t>(OA_KINGDOMS_CELL) * 2 : c.nodes_n2_x,
                    c.nodes_n2_y,
                    c.nodes_n2_z,
                    c.nodes_n2_dx,
                    c.nodes_n2_dy,
                    c.nodes_n2_dz,
                    c.nodes_n2_phase,
                    c.nodes_n2_delay,
                    c.nodes_n2_countdown
                );
            }
            std::memcpy(expect, &initial, sizeof initial);
            overlay_drop(expect, node, c);
            OA_CHECK(std::memcmp(source, expect, sizeof expect) == 0);
        }
        if (c.free_head_written) {
            const uint32_t node_one = step_spray_list_cases[0].free_head_after;
            const uint32_t index =
                (c.free_head_after - node_one) / static_cast<uint32_t>(sizeof(SprayNode)) + 1u;
            OA_CHECK(free_head == index);
        }
    }
}

struct Seen {
    const KingdomsUnit* begin{};
    std::vector<uint32_t> slots;
};

void on_visit(void* context, KingdomsUnit& unit) {
    auto* seen = static_cast<Seen*>(context);
    seen->slots.push_back(static_cast<uint32_t>(&unit - seen->begin));
}

// Reference cases, generated: set hhxstyhzjj, 9 cases. Do not edit by hand.
enum GridWalkBuffer : int8_t {
    grid_walk_visitor,
    grid_walk_call_word,
    grid_walk_units,
    grid_walk_grid,
    grid_walk_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GridWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GridWalkCase {
    const char* name{};
    uint32_t origin{};
    uint32_t extent{};
    GridWalkRef visitor_ref{};
    GridWalkRef visitor_call_word{};
    uint32_t call_word_fn{};
    uint32_t units_u1_cell{};
    uint32_t units_u1_span{};
    GridWalkRef units_u1_chain{};
    GridWalkRef units_u1_next{};
    uint32_t units_u2_cell{};
    uint32_t units_u2_span{};
    GridWalkRef units_u2_chain{};
    GridWalkRef units_u2_next{};
    uint32_t units_u3_cell{};
    uint32_t units_u3_span{};
    GridWalkRef units_u3_chain{};
    GridWalkRef units_u3_next{};
    uint32_t units_u153_cell{};
    uint32_t units_u153_span{};
    GridWalkRef units_u153_chain{};
    GridWalkRef units_u153_next{};
    GridWalkRef grid_head_0_0{};
    GridWalkRef grid_head_1_0{};
    GridWalkRef grid_head_0_1{};
    GridWalkRef grid_head_1_1{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    GridWalkRef game_units_begin{};
    GridWalkRef game_units_end{};
    GridWalkRef game_unit_grid{};
    int32_t game_unit_grid_x{};
    int32_t game_unit_grid_y{};
    GridWalkRef game_ptr{};
    /// Index into grid_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GridWalkCase grid_walk_cases[] = {
    {"carrier two passengers then peer",
     0u,
     65544u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     0,
     4},
    {"only a passenger",
     0u,
     65537u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     4,
     1},
    {"overlap at carrier end",
     4u,
     65537u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     5,
     2},
    {"second passenger and peer",
     6u,
     65537u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     7,
     2},
    {"only peer",
     7u,
     65537u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     9,
     1},
    {"right of peer",
     8u,
     65537u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     10,
     0},
    {"no passengers",
     0u,
     65544u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {-1, 0},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     10,
     2},
    {"passenger tail",
     0u,
     65544u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {-1, 0},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {grid_walk_units, 312},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     12,
     3},
    {"empty",
     0u,
     65544u,
     {grid_walk_visitor, 0},
     {grid_walk_call_word, 0},
     10339088u,
     2u,
     65538u,
     {grid_walk_units, 47736},
     {grid_walk_units, 624},
     6u,
     65538u,
     {-1, 0},
     {-1, 0},
     4u,
     65539u,
     {-1, 0},
     {-1, 0},
     0u,
     65541u,
     {-1, 0},
     {grid_walk_units, 936},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     4,
     0u,
     {grid_walk_units, 0},
     {grid_walk_units, 47736},
     {grid_walk_grid, 0},
     2,
     2,
     {grid_walk_game, 0},
     15,
     0},
};

enum GridWalkCalled : uint8_t { grid_walk_calls_visit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GridWalkCall {
    GridWalkCalled called{};
    uint8_t argument_count{};
    GridWalkRef arguments[2]{};
    GridWalkRef result{};
};

inline constexpr GridWalkCall grid_walk_calls[] = {
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 312}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 47736}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 936}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 624}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 47736}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 47736}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 936}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 936}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 624}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 624}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 312}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 624}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 312}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 47736}}, {-1, 0}},
    {grid_walk_calls_visit, 2, {{grid_walk_visitor, 0}, {grid_walk_units, 936}}, {-1, 0}},
};
// End of reference cases hhxstyhzjj.

/// In the recordings the unit buffer starts at slot zero. Grid members use
/// slots and a carrier's list uses byte references, including the next links.
template <class Ref>
uint32_t unit_slot(const Ref& ref) {
    return ref.buffer < 0 ? 0 : static_cast<uint32_t>(ref.offset / sizeof(KingdomsUnit));
}

template <class Ref>
uint32_t carried_ref(const KingdomsGame& game, const Ref& ref) {
    return ref.buffer < 0 ? 0 : game.unit_array_begin + static_cast<uint32_t>(ref.offset);
}

void check_grid_walk() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : grid_walk_cases) {
        game->unit_array_begin = 1;
        game->unit_grid_x = c.game_unit_grid_x;
        game->unit_grid_y = c.game_unit_grid_y;
        std::vector<KingdomsUnit> units(unit_slot(c.game_units_end) + 1);
        const auto load = [&](uint32_t slot,
                              uint32_t cell,
                              uint32_t span,
                              GridWalkRef child,
                              GridWalkRef next,
                              bool carried) {
            auto& unit = units.at(slot);
            unit.cell[0] = static_cast<int16_t>(cell);
            unit.cell[1] = static_cast<int16_t>(cell >> 16);
            unit.footprint_x = static_cast<int16_t>(span);
            unit.footprint_z = static_cast<int16_t>(span >> 16);
            unit.chain = carried_ref(*game, child);
            unit.chain_next = carried ? carried_ref(*game, next) : unit_slot(next);
        };
        load(1, c.units_u1_cell, c.units_u1_span, c.units_u1_chain, c.units_u1_next, false);
        load(2, c.units_u2_cell, c.units_u2_span, c.units_u2_chain, c.units_u2_next, false);
        load(3, c.units_u3_cell, c.units_u3_span, c.units_u3_chain, c.units_u3_next, true);
        load(
            153, c.units_u153_cell, c.units_u153_span, c.units_u153_chain, c.units_u153_next, true
        );
        GridCell grid[4]{};
        grid[0].head = unit_slot(c.grid_head_0_0);
        grid[1].head = unit_slot(c.grid_head_1_0);
        grid[2].head = unit_slot(c.grid_head_0_1);
        grid[3].head = unit_slot(c.grid_head_1_1);
        MapWorld world{};
        world.game = game.get();
        world.units = units.data();
        world.units_end = &units.back();
        world.unit_grid = grid;
        Seen seen{};
        seen.begin = units.data();
        map_visit_units_in_rect(c.origin, c.extent, world, on_visit, &seen);
        OA_CHECK(seen.slots.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < seen.slots.size(); ++i) {
            const auto& call = grid_walk_calls[c.first_call + i];
            OA_CHECK(call.called == grid_walk_calls_visit && call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == grid_walk_visitor);
            OA_CHECK(call.arguments[1].buffer == grid_walk_units);
            OA_CHECK(seen.slots[i] == unit_slot(call.arguments[1]));
        }
    }
}

void check_visit() {
    for (const VisitUnitsInWorldRectCase& c : visit_units_in_world_rect_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.unit_grid_x = c.game_unit_grid_x;
        game.unit_grid_y = c.game_unit_grid_y;
        KingdomsUnit units[3]{};
        units[1].pos_x = c.units_u1_x;
        units[1].pos_z = c.units_u1_z;
        game.unit_array_begin = 0x19000;
        units[1].chain = carried_ref(game, c.units_u1_chain);
        units[1].chain_next = unit_slot(c.units_u1_next);
        units[2].pos_x = c.units_u2_x;
        units[2].pos_z = c.units_u2_z;
        units[2].chain = carried_ref(game, c.units_u2_chain);
        units[2].chain_next = unit_slot(c.units_u2_next);
        GridCell grid[4]{};
        grid[0].head = unit_slot(c.grid_head_0_0);
        grid[1].head = unit_slot(c.grid_head_1_0);
        grid[2].head = unit_slot(c.grid_head_0_1);
        grid[3].head = unit_slot(c.grid_head_1_1);
        MapWorld world{};
        world.game = &game;
        world.units = units;
        world.units_end = units + 2;
        world.world_grid = grid;
        Seen seen{};
        seen.begin = units;
        map_visit_units_in_world_rect(c.x0, c.z0, c.x1, c.z1, world, on_visit, &seen);
        OA_CHECK(seen.slots.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const VisitUnitsInWorldRectCall& call =
                visit_units_in_world_rect_calls[c.first_call + i];
            const uint32_t slot = static_cast<uint32_t>(call.arguments[1].offset / 312);
            OA_CHECK(seen.slots[i] == slot);
        }
    }
    KingdomsGame game{};
    game.unit_grid_x = 4;
    game.unit_grid_y = 2;
    KingdomsUnit units[3]{};
    units[1].pos_x = 8388608;
    units[1].pos_z = 0;
    GridCell grid[8]{};
    grid[1].head = 1;
    MapWorld world{};
    world.game = &game;
    world.units = units;
    world.units_end = units + 2;
    world.world_grid = grid;
    Seen seen{};
    seen.begin = units;
    map_visit_units_in_world_rect(8388608, 0, 8388608, 0, world, on_visit, &seen);
    OA_CHECK(seen.slots.size() == 1u);
    OA_CHECK(seen.slots[0] == 1u);
}

struct AimState {
    const ResolveAimPositionCase* cse{};
    uint32_t calls{};
    GridCell* cell{};
    GridCell* off{};
};

void aim_piece(void* context, CellPoint& out, KingdomsUnit&, int16_t piece) {
    auto* state = static_cast<AimState*>(context);
    if (state->calls >= state->cse->call_count) {
        OA_CHECK(false);
        return;
    }
    const auto& call = resolve_aim_position_calls[state->cse->first_call + state->calls++];
    OA_CHECK(call.called == resolve_aim_position_calls_piece);
    OA_CHECK(call.arguments[2].offset == piece);
    out = {state->cse->piece_out_x, state->cse->piece_out_y, state->cse->piece_out_z};
}

GridCell* aim_grid(void* context, KingdomsUnit&) {
    auto* state = static_cast<AimState*>(context);
    if (state->cse->units_u1_grid.buffer == resolve_aim_position_elsewhere) {
        return state->off;
    }
    return state->cell;
}

uint32_t aim_slot(const ResolveAimPositionRef& ref) {
    if (ref.buffer != resolve_aim_position_units) {
        return 0;
    }
    return static_cast<uint32_t>(ref.offset / 312);
}

void check_aim() {
    for (const ResolveAimPositionCase& c : resolve_aim_position_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        KingdomsUnit units[2]{};
        units[1].heading = c.units_u1_heading;
        units[1].def = 0;
        KingdomsUnitDef def{};
        def.cruise_alt = c.definition_cruise_alt;
        def.trait_flags = c.definition_trait_flags;
        GridCell cell{};
        cell.area_high_height = c.grid_plain_aim;
        GridCell off{};
        AimState state{};
        state.cse = &c;
        state.cell = &cell;
        state.off = &off;
        FootprintHooks hooks{};
        hooks.context = &state;
        hooks.aim_piece_point = aim_piece;
        hooks.unit_grid_cell = aim_grid;
        MapWorld world{};
        world.game = &game;
        world.units = units;
        world.units_end = units + 1;
        world.definitions = &def;
        world.definition_count = 1;
        world.off_map_cell = &off;
        AimPosition aim{};
        aim.flags = c.aim_flags;
        aim.rise = c.aim_rise;
        aim.heading_bias = c.aim_heading_bias;
        aim.piece = c.aim_piece;
        aim.plain_unit = aim_slot(c.aim_plain_unit);
        aim.carried_unit = aim_slot(c.aim_carried_unit);
        aim.x = c.aim_x;
        aim.y = c.aim_y;
        aim.z = c.aim_z;
        aim.magnitude = c.aim_magnitude;
        uint8_t expect_aim[sizeof aim] = {};
        std::memcpy(expect_aim, &aim, sizeof aim);
        apply_bytes(
            expect_aim,
            sizeof expect_aim,
            resolve_aim_position_aim,
            resolve_aim_position_changes,
            c.first_change,
            c.change_count
        );
        CellPoint out{};
        uint8_t expect_out[sizeof out] = {};
        apply_bytes(
            expect_out,
            sizeof expect_out,
            resolve_aim_position_out,
            resolve_aim_position_changes,
            c.first_change,
            c.change_count
        );
        const int32_t got = map_resolve_aim_position(aim, out, world, hooks);
        OA_CHECK(state.calls == c.call_count);
        OA_CHECK(got == c.result);
        OA_CHECK(std::memcmp(&aim, expect_aim, sizeof aim) == 0);
        OA_CHECK(std::memcmp(&out, expect_out, sizeof out) == 0);
    }
}

struct PassState {
    const FindPassableCellCase* cse{};
    uint32_t calls{};
};

int32_t pass_move(
    void* context,
    const KingdomsUnitDef&,
    const uint8_t*,
    uint16_t allowed_slot,
    uint32_t packed_cell,
    int32_t mode,
    int32_t allow_moving,
    int32_t&,
    const MapWorld&
) {
    auto& state = *static_cast<PassState*>(context);
    const auto& c = *state.cse;
    OA_CHECK(state.calls < c.call_count);
    if (state.calls >= c.call_count) {
        return 1;
    }
    const auto& call = find_passable_cell_calls[c.first_call + state.calls++];
    OA_CHECK(allowed_slot == call.arguments[1].offset);
    OA_CHECK(packed_cell == call.arguments[2].offset);
    OA_CHECK(mode == call.arguments[3].offset);
    OA_CHECK(allow_moving == call.arguments[4].offset);
    return static_cast<int32_t>(call.result.offset);
}

void check_passable() {
    for (const FindPassableCellCase& c : find_passable_cell_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        KingdomsUnitDef def{};
        MapWorld world{};
        world.game = &game;
        PassState state{};
        state.cse = &c;
        FootprintHooks hooks{};
        hooks.context = &state;
        hooks.test_move_cells = pass_move;
        int32_t height = 0;
        const uint8_t yard = 0;
        const uint32_t got = map_find_passable_cell(
            def, &yard, static_cast<uint32_t>(c.packed), height, world, hooks
        );
        OA_CHECK(got == static_cast<uint32_t>(c.result));
        OA_CHECK(state.calls == c.call_count);
    }
}

void hook_note_motion(void*, oa::kingdoms::oa_ref32, uint32_t);
void hook_retarget(void*, KingdomsUnit&, uint32_t);
void hook_unlink_grid(void*, KingdomsUnit&);
void hook_stamp_class(void*, KingdomsUnit&);
void hook_refresh(void*, uint32_t, uint32_t);
void hook_grow(void*, uint32_t, uint32_t);
uint32_t* hook_grid_link(void*, KingdomsUnit&);
const uint8_t* hook_yard_bytes(void*, const KingdomsUnit&);

struct TestWorld {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::vector<MapPlot> plots;
    std::vector<KingdomsUnit> units;
    std::vector<KingdomsUnitDef> defs;
    std::vector<KingdomsFeature> features;
    std::vector<UnitGridCell> grid;
    std::vector<uint16_t> sight;
    std::vector<uint8_t> yard{0};
    std::vector<uint8_t> los;
    MapWorld world{};
    FootprintHooks hooks{};
    uint32_t link_word = 1;
    uint32_t retarget = 0;
    uint32_t noted_motion = 0;
    uint32_t noted_tick = 0;
    int class_stamps = 0;
    int grid_unlinks = 0;
    uint32_t grow_origin = 0;
    uint32_t grow_extent = 0;
    uint32_t refresh_origin = 0;
    uint32_t refresh_extent = 0;
    std::vector<uint16_t> visited;

    void resize_map(int32_t width, int32_t height) {
        game->map_tiles_x = width;
        game->map_tiles_y = height;
        plots.assign(static_cast<std::size_t>(width * height), MapPlot{});
        for (MapPlot& plot : plots)
            plot.feature = 0xffff;
    }

    MapPlot& at(int32_t x, int32_t z) {
        return plots[static_cast<std::size_t>(z * game->map_tiles_x + x)];
    }

    void bind() {
        world.game = game.get();
        world.plots = plots.empty() ? nullptr : plots.data();
        world.units = units.empty() ? nullptr : units.data();
        world.units_end =
            units.empty() ? nullptr : units.data() + static_cast<std::ptrdiff_t>(units.size()) - 1;
        world.definitions = defs.empty() ? nullptr : defs.data();
        world.definition_count = static_cast<int32_t>(defs.size());
        world.features = features.empty() ? nullptr : features.data();
        world.unit_grid = grid.empty() ? nullptr : grid.data();
        world.sight_words = sight.empty() ? nullptr : sight.data();
        hooks.context = this;
        hooks.cell_height = [](void* context, int16_t x, int16_t z) {
            return static_cast<TestWorld*>(context)->at(x, z).height;
        };
        hooks.note_motion_tick = hook_note_motion;
        hooks.retarget_grid_link = hook_retarget;
        hooks.unlink_grid_unit = hook_unlink_grid;
        hooks.stamp_class_grids = hook_stamp_class;
        hooks.refresh_window = hook_refresh;
        hooks.grow_footprint = hook_grow;
        hooks.grid_link = hook_grid_link;
        hooks.yard_bytes = hook_yard_bytes;
    }
};

void hook_note_motion(void* context, oa::kingdoms::oa_ref32 motion, uint32_t tick) {
    auto* test = static_cast<TestWorld*>(context);
    test->noted_motion = motion;
    test->noted_tick = tick;
}

void hook_retarget(void* context, KingdomsUnit&, uint32_t word) {
    static_cast<TestWorld*>(context)->retarget = word;
}

void hook_unlink_grid(void* context, KingdomsUnit&) {
    static_cast<TestWorld*>(context)->grid_unlinks += 1;
}

void hook_stamp_class(void* context, KingdomsUnit&) {
    static_cast<TestWorld*>(context)->class_stamps += 1;
}

void hook_refresh(void* context, uint32_t origin, uint32_t extent) {
    auto* test = static_cast<TestWorld*>(context);
    test->refresh_origin = origin;
    test->refresh_extent = extent;
}

void hook_grow(void* context, uint32_t origin, uint32_t extent) {
    auto* test = static_cast<TestWorld*>(context);
    test->grow_origin = origin;
    test->grow_extent = extent;
}

uint32_t* hook_grid_link(void* context, KingdomsUnit&) {
    return &static_cast<TestWorld*>(context)->link_word;
}

const uint8_t* hook_yard_bytes(void* context, const KingdomsUnit&) {
    return static_cast<TestWorld*>(context)->yard.data();
}

void remember_unit(void* context, KingdomsUnit& unit) {
    static_cast<TestWorld*>(context)->visited.push_back(unit.slot_index);
}

KingdomsUnitDef& mobile(TestWorld& test) {
    test.defs.resize(1);
    KingdomsUnitDef& def = test.defs[0];
    def.footprint_x = 1;
    def.footprint_z = 1;
    def.bmcode = 1;
    def.max_slope = 255;
    def.max_water_slope = 255;
    return def;
}

void check_stamp_and_clear() {
    TestWorld yield_seat;
    yield_seat.resize_map(6, 6);
    yield_seat.units.resize(3);
    yield_seat.defs.resize(1);
    yield_seat.defs[0].capability_flags = 0x40000000u;
    yield_seat.units[2].slot_index = 2;
    yield_seat.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    yield_seat.units[2].def = 0;
    yield_seat.units[2].cell[0] = 2;
    yield_seat.units[2].cell[1] = 2;
    yield_seat.units[2].footprint_x = 1;
    yield_seat.units[2].footprint_z = 1;
    yield_seat.units[1].slot_index = 1;
    yield_seat.units[1].flags = 0x01000000u;
    yield_seat.units[1].seat = 0;
    yield_seat.game->players[0].occupied = 1;
    yield_seat.game->players[0].status = 3;
    yield_seat.at(2, 2).ground_unit = 1;
    yield_seat.yard[0] = 0x04;
    yield_seat.bind();
    map_stamp_footprint(yield_seat.units[2], yield_seat.world, yield_seat.hooks);
    OA_CHECK(yield_seat.at(2, 2).ground_unit == 2);
    OA_CHECK(yield_seat.units[2].flags == 0x03400000u);
    OA_CHECK(yield_seat.units[1].flags == 0x01800000u);
    OA_CHECK(yield_seat.at(2, 2).marks == 0x2000);

    TestWorld kept;
    kept.resize_map(6, 6);
    kept.units.resize(3);
    kept.defs.resize(1);
    kept.units[2] = yield_seat.units[2];
    kept.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    kept.units[1].slot_index = 1;
    kept.units[1].flags = 0x01000000u;
    kept.units[1].seat = 0;
    kept.game->players[0].occupied = 1;
    kept.game->players[0].status = 2;
    kept.at(2, 2).ground_unit = 1;
    kept.yard[0] = 0x04;
    kept.bind();
    map_stamp_footprint(kept.units[2], kept.world, kept.hooks);
    OA_CHECK(kept.at(2, 2).ground_unit == 1);
    OA_CHECK(kept.units[2].flags == 0x03800000u);
    OA_CHECK(kept.units[1].flags == 0x01400000u);
    kept.game->players[0].status = 4;
    kept.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    kept.units[1].flags = 0x01000000u;
    map_stamp_footprint(kept.units[2], kept.world, kept.hooks);
    OA_CHECK(kept.at(2, 2).ground_unit == 1);

    TestWorld low_bit;
    low_bit.resize_map(6, 6);
    low_bit.units.resize(1);
    low_bit.defs.resize(1);
    low_bit.units[0].slot_index = 3;
    low_bit.units[0].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    low_bit.units[0].script_bits = 4;
    low_bit.units[0].cell[0] = 2;
    low_bit.units[0].cell[1] = 2;
    low_bit.units[0].footprint_x = 1;
    low_bit.units[0].footprint_z = 1;
    low_bit.yard[0] = 0x02;
    low_bit.bind();
    map_stamp_footprint(low_bit.units[0], low_bit.world, low_bit.hooks);
    OA_CHECK(low_bit.at(2, 2).ground_unit == 3);

    TestWorld cleared;
    cleared.resize_map(8, 8);
    cleared.units.resize(1);
    cleared.defs.resize(1);
    cleared.units[0].slot_index = 0;
    cleared.units[0].flags = 0x02000000u | 0x00800000u;
    cleared.units[0].cell[0] = 2;
    cleared.units[0].cell[1] = 3;
    cleared.units[0].footprint_x = 4;
    cleared.units[0].footprint_z = 5;
    cleared.yard.assign(20, 0x01);
    cleared.link_word = 1;
    cleared.game->altitude_limit = 99;
    cleared.at(2, 3).ground_unit = 0;
    cleared.at(2, 3).marks = 0xb000;
    cleared.bind();
    map_clear_footprint_ids(cleared.units[0], cleared.world, cleared.hooks);
    OA_CHECK(cleared.at(2, 3).marks == 0x8000);
    OA_CHECK(cleared.grow_origin == 0x00020001u);
    OA_CHECK(cleared.grow_extent == 0x00070006u);
    OA_CHECK(cleared.class_stamps == 1);
    OA_CHECK(cleared.units[0].flags == 0x02000000u);
}

void check_link_unlink() {
    TestWorld linked;
    linked.resize_map(8, 8);
    linked.units.resize(1);
    linked.defs.resize(1);
    linked.units[0].motion = 7;
    linked.units[0].pos_x = 1 << 23;
    linked.units[0].pos_z = 2 << 23;
    linked.units[0].cell[0] = 2;
    linked.units[0].cell[1] = 2;
    linked.units[0].footprint_x = 1;
    linked.units[0].footprint_z = 1;
    linked.units[0].flags = 1u;
    linked.units[0].slot_index = 1;
    linked.game->unit_grid_x = 4;
    linked.game->sim_tick = 42;
    linked.game->altitude_limit = 77;
    linked.bind();
    map_link_unit_plot(linked.units[0], linked.world, linked.hooks);
    OA_CHECK(linked.noted_motion == 7u);
    OA_CHECK(linked.noted_tick == 42u);
    OA_CHECK(linked.retarget == 90u);
    OA_CHECK(linked.at(2, 2).ground_unit == 1);

    linked.units[0].cell[0] = -1;
    map_link_unit_plot(linked.units[0], linked.world, linked.hooks);
    OA_CHECK(linked.retarget == 77u);

    TestWorld flyer;
    flyer.resize_map(4, 4);
    flyer.units.resize(1);
    flyer.defs.resize(1);
    flyer.defs[0].trait_flags = 0x00000800u;
    flyer.units[0].def = 0;
    flyer.units[0].flags = 0x01000000u;
    flyer.units[0].saved_cell_x = 0xd8f1;
    flyer.units[0].saved_cell_z = 0xd8f1;
    flyer.units[0].track_count = 3;
    flyer.units[0].cell[0] = 1;
    flyer.units[0].cell[1] = 1;
    flyer.units[0].footprint_x = 1;
    flyer.units[0].footprint_z = 1;
    flyer.units[0].carrier = 0;
    flyer.link_word = 12;
    flyer.game->altitude_limit = 99;
    flyer.bind();
    map_unlink_unit_plot(flyer.units[0], flyer.world, flyer.hooks);
    OA_CHECK(flyer.units[0].track_count == 0);
    OA_CHECK(flyer.grid_unlinks == 1);
    OA_CHECK(flyer.link_word == 0u);
    OA_CHECK(flyer.class_stamps == 1);

    // A saved footprint may differ from the unit's current cell.
    flyer.units[0].slot_index = 1;
    flyer.units[0].saved_cell_x = 2;
    flyer.units[0].saved_cell_z = 1;
    flyer.plots[6].air_unit = 1;
    flyer.plots[5].air_unit = 2;
    map_unlink_unit_plot(flyer.units[0], flyer.world, flyer.hooks);
    OA_CHECK(flyer.plots[6].air_unit == 0);
    OA_CHECK(flyer.plots[5].air_unit == 2);

    TestWorld carried;
    carried.resize_map(4, 4);
    carried.units.resize(1);
    carried.defs.resize(1);
    carried.units[0].def = 0;
    carried.units[0].flags = 0x01000000u;
    carried.units[0].carrier = 4;
    carried.units[0].cell[0] = 1;
    carried.units[0].cell[1] = 1;
    carried.units[0].footprint_x = 1;
    carried.units[0].footprint_z = 1;
    carried.link_word = 12;
    carried.game->altitude_limit = 99;
    carried.bind();
    map_unlink_unit_plot(carried.units[0], carried.world, carried.hooks);
    OA_CHECK(carried.grid_unlinks == 0);
    OA_CHECK(carried.link_word == 0u);
    OA_CHECK(carried.units[0].track_count == 0);
}

// Reference cases, generated: set qgrkqzphsj, 10 cases. Do not edit by hand.
enum YardSearchBuffer : int8_t {
    yard_search_seat,
    yard_search_def,
    yard_search_spell,
    yard_search_yard,
    yard_search_origin,
    yard_search_out,
    yard_search_game,
    yard_search_plots,
    yard_search_features
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct YardSearchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct YardSearchCase {
    const char* name{};
    YardSearchRef self{};
    YardSearchRef definition{};
    YardSearchRef point{};
    int32_t radius{};
    YardSearchRef out_arg{};
    int16_t seat_land_x{};
    int16_t seat_land_z{};
    int16_t seat_land_px{};
    int16_t seat_land_pz{};
    int32_t seat_land_margin{};
    int16_t seat_water_x{};
    int16_t seat_water_z{};
    int16_t seat_water_px{};
    int16_t seat_water_pz{};
    int32_t seat_water_margin{};
    int16_t def_width{};
    int16_t def_depth{};
    int16_t def_min_depth{};
    uint8_t def_mobile{};
    YardSearchRef def_weapon{};
    uint32_t def_traits{};
    uint16_t def_menu{};
    YardSearchRef def_yard{};
    int32_t spell_reach{};
    int32_t origin_x{};
    int32_t origin_z{};
    uint32_t out_cell{};
    int32_t game_width{};
    int32_t game_depth{};
    YardSearchRef game_plots{};
    YardSearchRef game_features{};
    int32_t game_count{};
    uint32_t features_sacred{};
    YardSearchRef world{};
    uint32_t seed{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into yard_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr YardSearchCase yard_search_cases[] = {
    {"flat",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     40,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     33554565,
     32508928,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     7u,
     1u,
     true,
     452154665u,
     0,
     4},
    {"water",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     50,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     0,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     16777349,
     15731712,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     44u,
     1u,
     true,
     387848012u,
     4,
     4},
    {"small radius",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     1,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     29360261,
     29363200,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     81u,
     1u,
     true,
     438153446u,
     8,
     4},
    {"large radius",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     640,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     0,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     24117381,
     22023168,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     118u,
     1u,
     true,
     259234706u,
     12,
     4},
    {"outside",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     20,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     -314572667,
     -314569728,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     155u,
     0u,
     true,
     464340920u,
     16,
     0},
    {"sacred",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     51,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     0,
     1u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     25165957,
     25168896,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     1065353216u,
     {yard_search_game, 0},
     192u,
     0u,
     true,
     90267929u,
     16,
     0},
    {"building",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     105,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     0u,
     {yard_search_spell, 0},
     0u,
     0u,
     {yard_search_yard, 0},
     0,
     30408837,
     28314624,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     229u,
     1u,
     true,
     66314747u,
     16,
     4},
    {"short reach",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     44,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     0u,
     {yard_search_spell, 0},
     65536u,
     0u,
     {yard_search_yard, 0},
     999,
     33554565,
     32508928,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     266u,
     1u,
     true,
     1487871058u,
     20,
     4},
    {"long reach",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     44,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     0u,
     {yard_search_spell, 0},
     65536u,
     0u,
     {yard_search_yard, 0},
     1000,
     33554565,
     32508928,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     303u,
     1u,
     true,
     2085185088u,
     24,
     4},
    {"factory",
     {yard_search_seat, 0},
     {yard_search_def, 0},
     {yard_search_origin, 0},
     44,
     {yard_search_out, 0},
     8,
     11,
     1,
     -2,
     2,
     13,
     9,
     3,
     2,
     1,
     3,
     4,
     -1,
     0u,
     {yard_search_spell, 0},
     65536u,
     1u,
     {yard_search_yard, 0},
     999,
     33554565,
     32508928,
     4294901759u,
     64,
     64,
     {yard_search_plots, 0},
     {yard_search_features, 0},
     1,
     0u,
     {yard_search_game, 0},
     340u,
     1u,
     true,
     2020878435u,
     28,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct YardSearchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr YardSearchChange yard_search_changes[] = {
    {yard_search_out, 0, 0x19}, {yard_search_out, 1, 0x00}, {yard_search_out, 2, 0x14},
    {yard_search_out, 3, 0x00}, {yard_search_out, 0, 0x17}, {yard_search_out, 1, 0x00},
    {yard_search_out, 2, 0x0b}, {yard_search_out, 3, 0x00}, {yard_search_out, 0, 0x1b},
    {yard_search_out, 1, 0x00}, {yard_search_out, 2, 0x15}, {yard_search_out, 3, 0x00},
    {yard_search_out, 0, 0x09}, {yard_search_out, 1, 0x00}, {yard_search_out, 2, 0x04},
    {yard_search_out, 3, 0x00}, {yard_search_out, 0, 0x19}, {yard_search_out, 1, 0x00},
    {yard_search_out, 2, 0x16}, {yard_search_out, 3, 0x00}, {yard_search_out, 0, 0x1a},
    {yard_search_out, 1, 0x00}, {yard_search_out, 2, 0x17}, {yard_search_out, 3, 0x00},
    {yard_search_out, 0, 0x19}, {yard_search_out, 1, 0x00}, {yard_search_out, 2, 0x17},
    {yard_search_out, 3, 0x00}, {yard_search_out, 0, 0x1a}, {yard_search_out, 1, 0x00},
    {yard_search_out, 2, 0x14}, {yard_search_out, 3, 0x00},
};
// End of reference cases qgrkqzphsj.

void check_build_search() {
    using oa::kingdoms::sim::map::SeatSearch;
    auto game = std::make_unique<KingdomsGame>();
    auto seat = std::make_unique<SeatSearch>();
    for (const auto& c : yard_search_cases) {
        game->map_tiles_x = c.game_width;
        game->map_tiles_y = c.game_depth;
        game->feature_def_count = c.game_count;
        std::vector<MapPlot> plots(static_cast<size_t>(c.game_width) * c.game_depth);
        KingdomsFeature feature{};
        feature.sacred_site = std::bit_cast<float>(c.features_sacred);
        uint32_t seed = c.seed;
        MapWorld world{};
        world.game = game.get();
        world.plots = plots.data();
        world.features = &feature;
        world.random_state = &seed;
        seat->land_grid = {
            c.seat_land_x, c.seat_land_z, c.seat_land_px, c.seat_land_pz, c.seat_land_margin
        };
        seat->water_grid = {
            c.seat_water_x, c.seat_water_z, c.seat_water_px, c.seat_water_pz, c.seat_water_margin
        };
        KingdomsUnitDef def{};
        def.footprint_x = c.def_width;
        def.footprint_z = c.def_depth;
        def.min_water_depth = c.def_min_depth;
        def.bmcode = c.def_mobile;
        def.trait_flags = c.def_traits;
        def.build_list_a = c.def_menu;
        def.yard = 1;
        def.weapon_1 = 1;
        oa::kingdoms::KingdomsWeapon spell{};
        spell.range = c.spell_reach;
        uint8_t yard[64]{};
        const CellPoint origin{c.origin_x, 0, c.origin_z};
        uint32_t cell = c.out_cell;
        const bool accepted =
            map_find_build_cell(*seat, def, yard, &spell, origin, c.radius, &cell, world, {});
        uint32_t expected = c.out_cell;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = yard_search_changes[c.first_change + i];
            OA_CHECK(change.buffer == yard_search_out && change.offset < sizeof(expected));
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        const auto result = static_cast<uint8_t>(accepted);
        if (result != c.result || cell != expected || seed != c.seed_after)
            std::fprintf(stderr, "%s: result %d cell %u seed %u\n", c.name, accepted, cell, seed);
        OA_CHECK(result == c.result);
        OA_CHECK(cell == expected);
        OA_CHECK(seed == c.seed_after);
    }
}

void check_move_and_yard() {
    TestWorld move;
    move.resize_map(8, 8);
    KingdomsUnitDef& def = mobile(move);
    move.units.resize(5);
    move.units[4].slot_index = 4;
    move.units[4].flags = 0x01000000u;
    move.at(2, 2).ground_unit = 4;
    move.at(2, 2).low_height = 10;
    move.at(2, 2).high_height = 10;
    move.game->sea_level = 10;
    def.bmcode = 0;
    def.max_slope = 255;
    def.waterline = 0;
    move.yard[0] = 0x04;
    move.bind();
    int32_t height = 9;
    OA_CHECK(
        map_test_move_cells(
            def, move.yard.data(), 4, 0x00020002u, 1, 0, height, move.world, move.hooks
        ) == 0
    );
    move.at(2, 2).ground_unit = 0;
    OA_CHECK(
        map_test_move_cells(
            def, move.yard.data(), 4, 0x00020002u, 1, 0, height, move.world, move.hooks
        ) == 1
    );
    OA_CHECK(height == 10);

    def.bmcode = 1;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0xffff0000u, 2, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0xffff0000u, 1, 0, height, move.world, move.hooks) == 0
    );
    move.features.resize(1);
    move.game->feature_def_count = 1;
    move.features[0].flags = 0x20;
    move.at(2, 2).feature = 0;
    move.bind();
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 0, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );
    move.at(2, 2).feature = 0xffff;
    move.at(2, 2).low_height = 5;
    move.at(2, 2).high_height = 1;
    move.game->sea_level = 0;
    def.max_slope = 0;
    def.max_water_slope = 0;
    def.min_water_depth = -1;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 4, 0x00020002u, 1, 0, height, move.world, move.hooks) == 1
    );
    move.at(2, 2).ground_unit = 4;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 4, 0x00020002u, 1, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 3, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );

    move.game->sea_level = 10;
    move.at(2, 2).low_height = 10;
    move.at(2, 2).high_height = 10;
    move.at(2, 2).ground_unit = 0;
    def.max_water_depth = -1;
    def.max_slope = 255;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );

    TestWorld yard;
    yard.resize_map(16, 16);
    yard.defs.resize(1);
    KingdomsUnitDef& built = yard.defs[0];
    built.footprint_x = 2;
    built.footprint_z = 2;
    built.max_slope = 255;
    built.waterline = 3;
    yard.game->sea_level = 10;
    yard.game->periodic_seat = 5;
    yard.sight.assign(64, 0);
    yard.sight[36] = 32;
    KingdomsPlayer seat{};
    seat.los_pitch = 8;
    seat.los_rows = 8;
    yard.yard.assign(4, 0);
    yard.bind();
    int32_t accepted = 1;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 1
    );
    OA_CHECK(accepted == 7);
    yard.sight[36] = 0;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );

    yard.sight[36] = 32;
    yard.yard[0] = 0x01;
    yard.at(8, 8).marks = 0x1000;
    yard.los.assign(64, 0);
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 1
    );
    yard.los[36] = 1;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    // An asymmetric cell (column 4, row 2 on an 8-wide grid) reads the
    // sight word and sight byte at row * pitch + column, index 20.
    yard.at(8, 4).marks = 0x1000;
    yard.sight.assign(64, 0);
    yard.sight[20] = 32;
    yard.los.assign(64, 0);
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00040008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 1
    );
    yard.los[20] = 1;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00040008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00000001u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(accepted == 0);

    built.footprint_z = 0;
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010001u, yard.world) == 7);
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010000u, yard.world) == 0);
    built.footprint_x = 1;
    built.footprint_z = 1;
    yard.yard[0] = 0x08;
    yard.at(1, 1).low_height = 5;
    yard.at(1, 1).high_height = 9;
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010001u, yard.world) == 5);

    yard.units.resize(2);
    yard.units[0].cell[0] = 1;
    yard.units[0].cell[1] = 1;
    yard.units[0].footprint_x = 1;
    yard.units[0].footprint_z = 1;
    yard.units[0].slot_index = 0;
    yard.units[1].slot_index = 1;
    yard.units[1].flags = 0x01000000u;
    yard.at(1, 1).ground_unit = 1;
    yard.yard[0] = 0x04;
    yard.bind();
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 0);
    yard.yard[0] = 0x02;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 1);
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 1, yard.world, yard.hooks) == 0);
    yard.yard[0] = 0x01;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 1, yard.world, yard.hooks) == 1);
    yard.units[0].cell[0] = 0;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 0);
}

void check_sacred() {
    TestWorld test;
    test.resize_map(16, 8);
    test.defs.resize(1);
    test.defs[0].footprint_x = 1;
    test.defs[0].footprint_z = 1;
    test.defs[0].max_slope = 255;
    test.defs[0].waterline = 0;
    test.game->sea_level = 10;
    test.yard[0] = 0x80;
    test.bind();
    int32_t height = 1;
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 0
    );

    test.features.resize(1);
    test.game->feature_def_count = 1;
    test.features[0].sacred_site = 1.0f;
    test.features[0].footprint_x = 1;
    test.features[0].footprint_z = 1;
    test.at(2, 2).feature = 0;
    test.bind();
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 1
    );

    test.features[0].footprint_x = 2;
    test.features[0].footprint_z = 3;
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 0
    );
    test.defs[0].footprint_x = 6;
    test.yard.assign(6, 0x80);
    for (int32_t x = 0; x < 6; ++x)
        test.at(2 + x, 2).feature = 0;
    test.bind();
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 1
    );
}

// clang-format off
// Reference cases, generated: set grrvqtmkqk, 35 cases. Do not edit by hand.
enum YardPlaceBuffer : int8_t { yard_place_game, yard_place_terrain, yard_place_units, yard_place_features, yard_place_kind, yard_place_yard };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct YardPlaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct YardPlaceCase {
    const char* name{};
    YardPlaceRef definition{};
    uint32_t origin{};
    uint32_t ignore{};
    uint32_t seat{};
    int32_t moving{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    YardPlaceRef game_plots{};
    int32_t game_count{};
    YardPlaceRef game_features{};
    YardPlaceRef game_first{};
    YardPlaceRef game_last{};
    uint16_t terrain_ground0{};
    uint16_t terrain_air0{};
    uint8_t terrain_high0{};
    uint8_t terrain_low0{};
    uint16_t terrain_feature0{};
    uint8_t terrain_backz0{};
    uint8_t terrain_backx0{};
    uint16_t terrain_marks0{};
    uint16_t terrain_ground1{};
    uint16_t terrain_air1{};
    uint8_t terrain_high1{};
    uint8_t terrain_low1{};
    uint16_t terrain_feature1{};
    uint8_t terrain_backz1{};
    uint8_t terrain_backx1{};
    uint16_t terrain_marks1{};
    uint16_t units_slot1{};
    uint32_t units_motion1{};
    uint32_t units_flags1{};
    uint16_t units_slot2{};
    uint32_t units_motion2{};
    uint32_t units_flags2{};
    uint16_t units_slot3{};
    uint32_t units_motion3{};
    uint32_t units_flags3{};
    int16_t features_wide0{};
    int16_t features_tall0{};
    /// Bit pattern.
    uint32_t features_sacred0{};
    uint32_t features_bits0{};
    int16_t features_wide1{};
    int16_t features_tall1{};
    /// Bit pattern.
    uint32_t features_sacred1{};
    uint32_t features_bits1{};
    int16_t kind_columns{};
    int16_t kind_rows{};
    YardPlaceRef kind_mask{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint8_t kind_slope{};
    uint8_t kind_wet_slope{};
    uint8_t kind_line{};
    uint8_t kind_mobile{};
    uint32_t kind_traits{};
    uint32_t yard_cells{};
    YardPlaceRef game_ptr{};
    int32_t accepted{};
    int32_t result{};
    bool accepted_written{};
    int32_t accepted_after{};
};
inline constexpr YardPlaceCase yard_place_cases[] = {
    {"level ground", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 1, true, 20},
    {"allowed slot", {yard_place_kind, 0}, 65537u, 1u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 1, true, 17},
    {"another slot", {yard_place_kind, 0}, 65537u, 2u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 0, true, 0},
    {"closed cell", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 1028u, {yard_place_game, 0}, 999, 0, true, 0},
    {"occupant on a cell the yard leaves open", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 1, true, 20},
    {"moving occupant may move", {yard_place_kind, 0}, 65537u, 0u, 0u, 1, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 1, true, 17},
    {"moving occupant may not move", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 0, true, 0},
    {"still occupant asked to move", {yard_place_kind, 0}, 65537u, 0u, 0u, 1, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 0, true, 0},
    {"dead occupant", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 3u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 1, true, 17},
    {"slot past the units", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 4u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {yard_place_game, 0}, 999, 1, true, 17},
    {"claimed plot", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 4096u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 257u, {yard_place_game, 0}, 999, 0, true, 0},
    {"gate mark only", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 8192u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 257u, {yard_place_game, 0}, 999, 1, true, 17},
    {"blocking feature", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 8224u, {yard_place_game, 0}, 999, 0, true, 0},
    {"feature that does not block", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 8224u, {yard_place_game, 0}, 999, 1, true, 17},
    {"feature past the table", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 2u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 8224u, {yard_place_game, 0}, 999, 0, true, 0},
    {"special feature word", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65532u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 8224u, {yard_place_game, 0}, 999, 0, true, 0},
    {"continuation of a blocking feature", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65534u, 0u, 1u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 8192u, {yard_place_game, 0}, 999, 0, true, 0},
    {"indestructible feature", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 256u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 16448u, {yard_place_game, 0}, 999, 0, true, 0},
    {"destructible feature", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 16448u, {yard_place_game, 0}, 999, 1, true, 17},
    {"sacred site covered", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65534u, 0u, 1u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 32896u, {yard_place_game, 0}, 999, 1, true, 17},
    {"half of a sacred site", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 32896u, {yard_place_game, 0}, 999, 0, true, 0},
    {"sacred yard on plain ground", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 32896u, {yard_place_game, 0}, 999, 0, true, 0},
    {"one sacred cell of a larger site", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 128u, {yard_place_game, 0}, 999, 0, true, 0},
    {"last site decides the area", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x40000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 32896u, {yard_place_game, 0}, 999, 1, true, 17},
    {"slope at the limit", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 24u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 1, true, 20},
    {"slope past the limit", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 25u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"depth at the limit", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 18u, 17u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 1, true, 17},
    {"depth past the limit", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 18u, 16u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"waterline of a floating yard", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 10u, 5u, 65535u, 0u, 0u, 0u, 0u, 0u, 17u, 5u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 4112u, {yard_place_game, 0}, 999, 1, true, 17},
    {"submerged cell above the waterline", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 10u, 5u, 65535u, 0u, 0u, 0u, 0u, 0u, 18u, 5u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 4112u, {yard_place_game, 0}, 999, 0, true, 0},
    {"too shallow", {yard_place_kind, 0}, 65537u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 3, 0, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"west border", {yard_place_kind, 0}, 65536u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 30, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"north border", {yard_place_kind, 0}, 1u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 30, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"east border", {yard_place_kind, 0}, 65540u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 30, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
    {"south border", {yard_place_kind, 0}, 262145u, 0u, 0u, 0, 6, 5, 20u, {yard_place_terrain, 0}, 2, {yard_place_features, 0}, {yard_place_units, 0}, {yard_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {yard_place_yard, 0}, 30, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {yard_place_game, 0}, 999, 0, true, 0},
};
// End of reference cases grrvqtmkqk.
// clang-format on

// clang-format off
// Reference cases, generated: set rtsjrntjrs, 28 cases. Do not edit by hand.
enum MovePlaceBuffer : int8_t { move_place_game, move_place_terrain, move_place_units, move_place_features, move_place_kind, move_place_yard };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MovePlaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MovePlaceCase {
    const char* name{};
    MovePlaceRef definition{};
    uint32_t ignore{};
    uint32_t origin{};
    int32_t mode{};
    int32_t moving{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    MovePlaceRef game_plots{};
    int32_t game_count{};
    MovePlaceRef game_features{};
    MovePlaceRef game_first{};
    MovePlaceRef game_last{};
    uint16_t terrain_ground0{};
    uint16_t terrain_air0{};
    uint8_t terrain_high0{};
    uint8_t terrain_low0{};
    uint16_t terrain_feature0{};
    uint8_t terrain_backz0{};
    uint8_t terrain_backx0{};
    uint16_t terrain_marks0{};
    uint16_t terrain_ground1{};
    uint16_t terrain_air1{};
    uint8_t terrain_high1{};
    uint8_t terrain_low1{};
    uint16_t terrain_feature1{};
    uint8_t terrain_backz1{};
    uint8_t terrain_backx1{};
    uint16_t terrain_marks1{};
    uint16_t units_slot1{};
    uint32_t units_motion1{};
    uint32_t units_flags1{};
    uint16_t units_slot2{};
    uint32_t units_motion2{};
    uint32_t units_flags2{};
    uint16_t units_slot3{};
    uint32_t units_motion3{};
    uint32_t units_flags3{};
    int16_t features_wide0{};
    int16_t features_tall0{};
    /// Bit pattern.
    uint32_t features_sacred0{};
    uint32_t features_bits0{};
    int16_t features_wide1{};
    int16_t features_tall1{};
    /// Bit pattern.
    uint32_t features_sacred1{};
    uint32_t features_bits1{};
    int16_t kind_columns{};
    int16_t kind_rows{};
    MovePlaceRef kind_mask{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint8_t kind_slope{};
    uint8_t kind_wet_slope{};
    uint8_t kind_line{};
    uint8_t kind_mobile{};
    uint32_t kind_traits{};
    uint32_t yard_cells{};
    MovePlaceRef game_ptr{};
    int32_t accepted{};
    int32_t result{};
    bool accepted_written{};
    int32_t accepted_after{};
};
inline constexpr MovePlaceCase move_place_cases[] = {
    {"mobile on open ground", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"mode 0 skips the cells", {move_place_kind, 0}, 0u, 65537u, 0, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"mode 2 on the map", {move_place_kind, 0}, 0u, 65537u, 2, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"mode 2 off the map", {move_place_kind, 0}, 0u, 131071u, 2, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"mode 1 off the map", {move_place_kind, 0}, 0u, 131071u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 30, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"first column and row", {move_place_kind, 0}, 0u, 0u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 30, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"east border", {move_place_kind, 0}, 0u, 65540u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 30, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"south border", {move_place_kind, 0}, 0u, 262145u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 30, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"blocking feature", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"allowed slot", {move_place_kind, 0}, 1u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"another slot", {move_place_kind, 0}, 2u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"moving occupant may move", {move_place_kind, 0}, 0u, 65537u, 1, 1, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"moving occupant may not move", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"still occupant asked to move", {move_place_kind, 0}, 0u, 65537u, 1, 1, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"dead occupant", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 3u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"dry slope at the limit", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 24u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"dry slope past the limit", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 25u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"wet slope at the limit", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 19u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"wet slope past the limit", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 22u, 19u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"wet slope larger than the dry one", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 24u, 19u, 65535u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 1u, 5u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
    {"depth past the limit", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 17u, 16u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"too shallow", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, 0, 4u, 2u, 3u, 1u, 0u, 2056u, {move_place_game, 0}, 999, 0, false, 0},
    {"building accepted", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {move_place_game, 0}, 999, 1, true, 20},
    {"building ignores the allowed slot", {move_place_kind, 0}, 1u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {move_place_game, 0}, 999, 0, true, 0},
    {"building over a unit that may move", {move_place_kind, 0}, 0u, 65537u, 1, 1, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 514u, {move_place_game, 0}, 999, 1, true, 17},
    {"building refused", {move_place_kind, 0}, 0u, 65537u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 25u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {move_place_game, 0}, 999, 0, true, 0},
    {"building at the first column", {move_place_kind, 0}, 0u, 65536u, 1, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 30, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {move_place_game, 0}, 999, 0, true, 0},
    {"building off the map in mode 2", {move_place_kind, 0}, 0u, 131071u, 2, 0, 6, 5, 20u, {move_place_terrain, 0}, 2, {move_place_features, 0}, {move_place_units, 0}, {move_place_units, 936}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, {move_place_yard, 0}, 3, -10, 4u, 2u, 3u, 0u, 0u, 2056u, {move_place_game, 0}, 999, 1, false, 0},
};
// End of reference cases rtsjrntjrs.
// clang-format on

/// Lays out the map, units, features and definition of a recorded placement.
template <class Case>
void place(TestWorld& test, const Case& c) {
    test.resize_map(c.game_width, c.game_depth);
    test.game->sea_level = c.game_sea;
    test.game->feature_def_count = c.game_count;
    test.at(1, 1) = MapPlot{
        .ground_unit = c.terrain_ground0,
        .air_unit = c.terrain_air0,
        .high_height = c.terrain_high0,
        .low_height = c.terrain_low0,
        .feature = c.terrain_feature0,
        .back_z = c.terrain_backz0,
        .back_x = c.terrain_backx0,
        .marks = c.terrain_marks0
    };
    test.at(2, 1) = MapPlot{
        .ground_unit = c.terrain_ground1,
        .air_unit = c.terrain_air1,
        .high_height = c.terrain_high1,
        .low_height = c.terrain_low1,
        .feature = c.terrain_feature1,
        .back_z = c.terrain_backz1,
        .back_x = c.terrain_backx1,
        .marks = c.terrain_marks1
    };
    test.units.resize(4);
    const auto unit = [&](std::size_t index, uint16_t slot, uint32_t motion, uint32_t flags) {
        test.units[index].slot_index = slot;
        test.units[index].motion = motion;
        test.units[index].flags = flags;
    };
    unit(1, c.units_slot1, c.units_motion1, c.units_flags1);
    unit(2, c.units_slot2, c.units_motion2, c.units_flags2);
    unit(3, c.units_slot3, c.units_motion3, c.units_flags3);
    test.features.resize(2);
    test.features[0].footprint_x = c.features_wide0;
    test.features[0].footprint_z = c.features_tall0;
    test.features[0].sacred_site = std::bit_cast<float>(c.features_sacred0);
    test.features[0].flags = c.features_bits0;
    test.features[1].footprint_x = c.features_wide1;
    test.features[1].footprint_z = c.features_tall1;
    test.features[1].sacred_site = std::bit_cast<float>(c.features_sacred1);
    test.features[1].flags = c.features_bits1;
    test.defs.resize(1);
    KingdomsUnitDef& def = test.defs[0];
    def.footprint_x = c.kind_columns;
    def.footprint_z = c.kind_rows;
    def.max_water_depth = c.kind_deep;
    def.min_water_depth = c.kind_shallow;
    def.max_slope = c.kind_slope;
    def.max_water_slope = c.kind_wet_slope;
    def.waterline = c.kind_line;
    def.bmcode = c.kind_mobile;
    def.trait_flags = c.kind_traits;
    test.yard = {static_cast<uint8_t>(c.yard_cells), static_cast<uint8_t>(c.yard_cells >> 8)};
    test.bind();
}

template <class Case>
void expect_place(const Case& c, int32_t result, int32_t height) {
    const int32_t expected = c.accepted_written ? c.accepted_after : c.accepted;
    if (result != c.result || height != expected)
        std::fprintf(stderr, "%s: result %d height %d\n", c.name, result, height);
    OA_CHECK(result == c.result);
    OA_CHECK(height == expected);
}

void check_recorded_places() {
    for (const YardPlaceCase& c : yard_place_cases) {
        TestWorld test;
        place(test, c);
        int32_t height = c.accepted;
        const int32_t result = map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            c.origin,
            static_cast<uint16_t>(c.ignore),
            nullptr,
            nullptr,
            false,
            c.moving,
            height,
            test.world,
            test.hooks
        );
        expect_place(c, result, height);
    }
    for (const MovePlaceCase& c : move_place_cases) {
        TestWorld test;
        place(test, c);
        int32_t height = c.accepted;
        const int32_t result = map_test_move_cells(
            test.defs[0],
            test.yard.data(),
            static_cast<uint16_t>(c.ignore),
            c.origin,
            c.mode,
            c.moving,
            height,
            test.world,
            test.hooks
        );
        expect_place(c, result, height);
    }
}

void check_footprint_visit() {
    TestWorld buckets;
    buckets.resize_map(16, 4);
    buckets.game->unit_grid_x = 4;
    buckets.game->unit_grid_y = 1;
    buckets.grid.resize(4);
    buckets.units.resize(2);
    buckets.units[1].slot_index = 7;
    buckets.units[1].cell[0] = 8;
    buckets.units[1].cell[1] = 0;
    buckets.units[1].footprint_x = 1;
    buckets.units[1].footprint_z = 1;
    buckets.grid[2].head = 1;
    buckets.bind();
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.size() == 1u);
    OA_CHECK(buckets.visited[0] == 7);

    buckets.visited.clear();
    buckets.grid[2].head = 0;
    buckets.grid[0].head = 1;
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.size() == 1u);

    buckets.visited.clear();
    buckets.grid[0].head = 0;
    buckets.grid[3].head = 1;
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.empty());

    TestWorld chain;
    chain.resize_map(16, 4);
    chain.game->unit_grid_x = 4;
    chain.game->unit_grid_y = 1;
    chain.grid.resize(4);
    chain.game->unit_array_begin = 1;
    chain.units.resize(3);
    chain.units[1].slot_index = 4;
    chain.units[1].cell[0] = 0;
    chain.units[1].cell[1] = 0;
    chain.units[1].footprint_x = 1;
    chain.units[1].footprint_z = 1;
    chain.units[1].chain = 1 + 2 * sizeof(KingdomsUnit);
    chain.units[2].slot_index = 5;
    chain.units[2].cell[0] = 6;
    chain.units[2].cell[1] = 0;
    chain.units[2].footprint_x = 2;
    chain.units[2].footprint_z = 1;
    chain.grid[0].head = 1;
    chain.bind();
    map_visit_units_in_rect(0x00000006u, 0x00010001u, chain.world, remember_unit, &chain);
    OA_CHECK(chain.visited.size() == 1u);
    OA_CHECK(chain.visited[0] == 5);
    chain.visited.clear();
    map_visit_units_in_rect(0x00000008u, 0x00010001u, chain.world, remember_unit, &chain);
    OA_CHECK(chain.visited.empty());
}

void check_plot_heights() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : refresh_plot_heights_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        std::vector<MapPlot> plots(static_cast<size_t>(c.game_tiles_x * c.game_tiles_y));
        auto expected = std::to_array(c.plots_data);
        OA_CHECK(plots.size() * sizeof(MapPlot) == expected.size());
        std::memcpy(static_cast<void*>(plots.data()), c.plots_data, sizeof c.plots_data);
        for (const auto& change :
             std::span{refresh_plot_heights_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == refresh_plot_heights_plots);
            expected.at(change.offset) = change.value;
        }
        map_refresh_plot_heights(c.origin, c.extent, MapWorld{game.get(), plots.data()});
        OA_CHECK(std::memcmp(plots.data(), expected.data(), expected.size()) == 0);
    }
}

void check_refresh() {
    TestWorld test;
    test.resize_map(8, 8);
    test.game->unit_grid_x = 2;
    test.game->unit_grid_y = 2;
    test.grid.resize(4);
    test.units.resize(1);
    test.units[0].cell[0] = 4;
    test.units[0].cell[1] = 5;
    test.units[0].footprint_x = 2;
    test.units[0].footprint_z = 3;
    test.units[0].flags = 0;
    test.bind();
    map_refresh_footprint(test.units[0], test.world, test.hooks);
    OA_CHECK(test.units[0].flags == 0x00800000u);
    OA_CHECK(test.refresh_origin == 0x00050004u);
    OA_CHECK(test.refresh_extent == 0x00030002u);
}

#ifndef _WIN32
template <typename Call>
void expect_abort(Call call, const char* text) {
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
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t size = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(size > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_window() {
    CellGradeWindow window{};
    map_clear_cell_window(window, 0, 0);
    static_cast<void>(map_load_window_grade(window, 0, 17));
}

void abort_phase() {
    KingdomsGame game{};
    game.map_tiles_x = 2;
    game.map_tiles_y = 2;
    game.sea_level = 10;
    MapPlot plots[4]{};
    MapWorld world{};
    world.game = &game;
    world.plots = plots;
    WaterDroplet spray{};
    spray.countdown = 1;
    spray.phase = -2;
    spray.phase_delay = 4;
    static_cast<void>(map_step_water_spray(spray, world));
}

void check_missing_tables() {
    KingdomsGame game{};
    KingdomsUnit units[3]{};
    KingdomsUnitDef def{};
    MapWorld world{};
    world.game = &game;
    world.definitions = &def;
    world.definition_count = 1;
    FootprintHooks hooks{};
    AimPosition aim{};
    aim.flags = 1;
    aim.carried_unit = 1;
    CellPoint out{};
    const auto resolve = [&] { map_resolve_aim_position(aim, out, world, hooks); };
    world.units = units + 1;
    world.units_end = units;
    expect_abort(resolve, "not implemented: aim_unit\n");
    world.units = units;
    world.units_end = units + 1;
    expect_abort(resolve, "not implemented: unit_grid_cell\n");
    hooks.unit_grid_cell = [](void*, KingdomsUnit&) -> GridCell* { return nullptr; };
    expect_abort(resolve, "not implemented: unit_grid_cell\n");

    game.unit_grid_x = 1;
    game.unit_grid_y = 1;
    GridCell grid{};
    grid.head = 2;
    world.world_grid = &grid;
    expect_abort(
        [&] {
            map_visit_units_in_world_rect(0, 0, 0, 0, world, [](void*, KingdomsUnit&) {}, nullptr);
        },
        "not implemented: unit_grid\n"
    );

    MapPlot plots[2]{};
    MovementClass grader{};
    CellGradeWindow window{};
    const auto grade = [&] { map_grade_cell(grader, plots[1], 0, 0, &window, world); };
    game.feature_def_count = 1;
    expect_abort(grade, "not implemented: feature_defs\n");
    KingdomsFeature features[2]{};
    world.features = features;
    plots[0].feature = 1;
    plots[1].feature = 0xfffe;
    plots[1].back_x = 1;
    expect_abort(grade, "not implemented: feature_defs\n");

    plots[1].feature = 0xffff;
    plots[1].ground_unit = 1;
    units[1].flags = 0x01000000;
    units[1].motion = 1;
    world.motion_count = 1;
    expect_abort(grade, "not implemented: motion\n");
    MotionClock clocks[2]{};
    world.motions = clocks;
    units[1].motion = 2;
    expect_abort(grade, "not implemented: motion\n");

    SprayList list{};
    SprayNode nodes[2]{};
    list.sentinel = 1;
    uint32_t free_head = 0xffffffffu;
    expect_abort(
        [&] { map_step_spray_list(list, nodes, 1, free_head, world); }, "not implemented: spray\n"
    );
    game.map_tiles_x = 1;
    game.map_tiles_y = -1;
    SeaProbe probe{};
    expect_abort(
        [&] { static_cast<void>(map_sample_above_sea(probe, 0, world)); },
        "not implemented: plots\n"
    );
}

/// The records a placement needs, in the order it asks for them.
void check_placement_stops() {
    TestWorld test;
    test.resize_map(16, 16);
    test.defs.resize(1);
    KingdomsUnitDef& def = test.defs[0];
    def.footprint_x = 1;
    def.footprint_z = 1;
    def.max_slope = 255;
    test.yard.assign(1, 0x20);
    test.sight.assign(64, 0);
    test.bind();
    KingdomsPlayer seat{};
    seat.los_pitch = 8;
    seat.los_rows = 8;
    const uint8_t* yard = nullptr;
    const KingdomsPlayer* viewer = &seat;
    bool uses_bytes = false;
    uint32_t cell = 0x00080008u;
    int32_t height = 9;
    const auto yard_test = [&] {
        return map_test_yard_cells(
            def, yard, cell, 0, viewer, nullptr, uses_bytes, 0, height, test.world, test.hooks
        );
    };
    const auto stop = [&] { static_cast<void>(yard_test()); };
    const auto base = [&] {
        static_cast<void>(map_footprint_base_height(def, yard, cell, test.world));
    };
    const auto move = [&] {
        static_cast<void>(
            map_test_move_cells(def, yard, 0, cell, 1, 0, height, test.world, test.hooks)
        );
    };
    // Unseen ground is refused before the yard is read.
    OA_CHECK(yard_test() == 0 && height == 0);
    test.world.sight_words = nullptr;
    expect_abort(stop, "not implemented: sight_words\n");
    test.sight.assign(64, 1);
    test.bind();
    expect_abort(stop, "not implemented: yard\n");
    uses_bytes = true;
    expect_abort(stop, "not implemented: los_bytes\n");
    viewer = nullptr;
    test.world.plots = nullptr;
    expect_abort(stop, "not implemented: yard\n");
    expect_abort(base, "not implemented: yard\n");
    expect_abort(move, "not implemented: yard\n");
    yard = test.yard.data();
    expect_abort(stop, "not implemented: plots\n");
    expect_abort(base, "not implemented: plots\n");
    def.bmcode = 1;
    expect_abort(move, "not implemented: plots\n");
    // Off the map nothing is read.
    cell = 0;
    yard = nullptr;
    OA_CHECK(yard_test() == 0);
    OA_CHECK(map_footprint_base_height(def, yard, cell, test.world) == 0);
    cell = 0x00080008u;
    yard = test.yard.data();
    test.bind();
    test.game->feature_def_count = 1;
    test.at(8, 8).feature = 0;
    expect_abort(stop, "not implemented: feature_defs\n");
    expect_abort(move, "not implemented: feature_defs\n");
    test.at(8, 8).feature = 0xfffe;
    test.at(8, 8).back_z = 9;
    expect_abort(stop, "not implemented: feature_anchor\n");
    expect_abort(move, "not implemented: feature_anchor\n");
    test.world.game = nullptr;
    expect_abort(stop, "not implemented: match\n");
    expect_abort(base, "not implemented: match\n");
    expect_abort(move, "not implemented: match\n");
}

#endif

void check_limits() {
    OA_CHECK(footprint_not_implemented().empty());
#ifndef _WIN32
    check_placement_stops();
    check_missing_tables();
    expect_abort(abort_window, "not implemented: cell_window\n");
    expect_abort(abort_phase, "not implemented: spray phase -1\n");
#endif
}

} // namespace

int main() {
    check_windows();
    check_grade_cell();
    check_grade_anchor();
    check_grade_rect();
    check_grade_edges();
    check_shore();
    check_sample();
    check_spray_step();
    check_spray_list();
    check_grid_walk();
    check_visit();
    check_aim();
    check_passable();
    check_stamp_and_clear();
    check_link_unlink();
    check_build_search();
    check_move_and_yard();
    check_sacred();
    check_recorded_places();
    check_footprint_visit();
    check_plot_heights();
    check_refresh();
    check_limits();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints, cell grades, shore steps, aim points and spray. Expected numbers
// are those of the reference cases.

#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/map/tests/cases/footprint_test.txt"
};
} // namespace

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

inline const auto& clear_cell_window_cases =
    reference_file.cases<ClearCellWindowCase, 2>("clear_cell_window");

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

inline const auto& store_window_grade_cases =
    reference_file.cases<StoreWindowGradeCase, 2>("store_window_grade");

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

inline const auto& load_window_grade_cases =
    reference_file.cases<LoadWindowGradeCase, 2>("load_window_grade");

enum GradeCellBuffer : int8_t {
    grade_cell_grader,
    grade_cell_plot,
    grade_cell_game,
    grade_cell_features,
    grade_cell_units,
    grade_cell_motion,
    grade_cell_definition
};

struct GradeCellCase {
    const char* name{};
    oa::test::Ref class_ref{};
    oa::test::Ref plot_ref{};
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
    oa::test::Ref grader_noted_unit{};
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
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_units_begin{};
    oa::test::Ref game_units_end{};
    uint32_t features_flags{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_def{};
    uint32_t units_u1_flags{};
    uint32_t motion_stamp{};
    uint32_t definition_capability{};
    int32_t win_oz{};
    int32_t win_ox{};
    int32_t cell_1_1{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    bool win_oz_written{};
    int32_t win_oz_after{};
    bool win_ox_written{};
    int32_t win_ox_after{};
    bool cell_1_1_written{};
    int32_t cell_1_1_after{};
};

inline const auto& grade_cell_cases = reference_file.cases<GradeCellCase, 26>("grade_cell");

struct GradeRectWithEdgesCase {
    const char* name{};
    oa::test::Ref class_ref{};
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
    oa::test::Ref grader_noted_unit{};
    uint32_t grader_near_tick{};
    uint32_t grader_far_tick{};
    uint32_t features_flags{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    int32_t game_feature_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_plots{};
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
    oa::test::Ref game_ptr{};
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

inline const auto& grade_rect_with_edges_cases =
    reference_file.cases<GradeRectWithEdgesCase, 9>("grade_rect_with_edges");

enum WalkUntilShoreChangeBuffer : int8_t {
    walk_until_shore_change_cell,
    walk_until_shore_change_out,
    walk_until_shore_change_game
};

struct WalkUntilShoreChangeCase {
    const char* name{};
    oa::test::Ref cell_ref{};
    int32_t heading{};
    oa::test::Ref out_ref{};
    int16_t cell_x{};
    int16_t cell_z{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    /// Index into walk_until_shore_change_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_until_shore_change_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkUntilShoreChangeCalled : uint8_t { walk_until_shore_change_calls_cell_height };

inline const auto& walk_until_shore_change_cases =
    reference_file.cases<WalkUntilShoreChangeCase, 7>("walk_until_shore_change");
inline const auto& walk_until_shore_change_changes =
    reference_file.changes<11>("walk_until_shore_change");
inline const auto& walk_until_shore_change_calls =
    reference_file.calls<WalkUntilShoreChangeCalled, 1, 19>("walk_until_shore_change");

enum StepWaterSprayBuffer : int8_t { step_water_spray_drop, step_water_spray_game };

struct StepWaterSprayCase {
    const char* name{};
    oa::test::Ref drop_ref{};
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
    oa::test::Ref game_ptr{};
    int32_t result{};
    /// Index into step_water_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_water_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepWaterSprayCalled : uint8_t { step_water_spray_calls_ground };

inline const auto& step_water_spray_cases =
    reference_file.cases<StepWaterSprayCase, 9>("step_water_spray");
inline const auto& step_water_spray_changes = reference_file.changes<40>("step_water_spray");
inline const auto& step_water_spray_calls =
    reference_file.calls<StepWaterSprayCalled, 1, 9>("step_water_spray");

enum StepSprayListBuffer : int8_t {
    step_spray_list_ring,
    step_spray_list_nodes,
    step_spray_list_game
};

struct StepSprayListCase {
    const char* name{};
    oa::test::Ref list_ref{};
    oa::test::Ref ring_sentinel{};
    int32_t ring_count{};
    oa::test::Ref nodes_n0_next{};
    oa::test::Ref nodes_n0_prev{};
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
    oa::test::Ref nodes_n1_next{};
    oa::test::Ref nodes_n1_prev{};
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
    oa::test::Ref nodes_n2_next{};
    oa::test::Ref nodes_n2_prev{};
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
    oa::test::Ref game_ptr{};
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

enum StepSprayListCalled : uint8_t { step_spray_list_calls_ground };

using StepSprayListCall = oa::test::Call<StepSprayListCalled, 1>;

inline const auto& step_spray_list_cases =
    reference_file.cases<StepSprayListCase, 4>("step_spray_list");
inline const auto& step_spray_list_changes = reference_file.changes<20>("step_spray_list");
inline const auto& step_spray_list_calls =
    reference_file.calls<StepSprayListCalled, 1, 5>("step_spray_list");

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

struct ResolveAimPositionCase {
    const char* name{};
    oa::test::Ref aim_ref{};
    oa::test::Ref out_ref{};
    uint16_t aim_flags{};
    int16_t aim_rise{};
    int16_t aim_heading_bias{};
    int16_t aim_piece{};
    oa::test::Ref aim_plain_unit{};
    oa::test::Ref aim_carried_unit{};
    int32_t aim_x{};
    int32_t aim_y{};
    int32_t aim_z{};
    int32_t aim_magnitude{};
    uint16_t units_u1_heading{};
    oa::test::Ref units_u1_grid{};
    oa::test::Ref units_u1_def{};
    int16_t definition_cruise_alt{};
    uint32_t definition_trait_flags{};
    uint8_t grid_plain_aim{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    oa::test::Ref game_altitude_limit{};
    int32_t piece_out_x{};
    int32_t piece_out_y{};
    int32_t piece_out_z{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    /// Index into resolve_aim_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resolve_aim_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResolveAimPositionCalled : uint8_t { resolve_aim_position_calls_piece };

inline const auto& resolve_aim_position_cases =
    reference_file.cases<ResolveAimPositionCase, 11>("resolve_aim_position");
inline const auto& resolve_aim_position_changes =
    reference_file.changes<74>("resolve_aim_position");
inline const auto& resolve_aim_position_calls =
    reference_file.calls<ResolveAimPositionCalled, 3, 4>("resolve_aim_position");

enum FindPassableCellBuffer : int8_t { find_passable_cell_defn, find_passable_cell_game };

struct FindPassableCellCase {
    const char* name{};
    oa::test::Ref def_ref{};
    int32_t packed{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    oa::test::Ref game_ptr{};
    int32_t result{};
    /// Index into find_passable_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FindPassableCellCalled : uint8_t { find_passable_cell_calls_move };

inline const auto& find_passable_cell_cases =
    reference_file.cases<FindPassableCellCase, 12>("find_passable_cell");
inline const auto& find_passable_cell_calls =
    reference_file.calls<FindPassableCellCalled, 5, 333>("find_passable_cell");

// clang-format off
enum RefreshPlotHeightsBuffer : int8_t { refresh_plot_heights_game, refresh_plot_heights_plots };

struct RefreshPlotHeightsCase {
    const char* name{};
    uint32_t origin{};
    uint32_t extent{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    oa::test::Ref game_plots{};
    uint8_t plots_data[168]{};
    oa::test::Ref match{};
    /// Index into refresh_plot_heights_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& refresh_plot_heights_cases = reference_file.cases<RefreshPlotHeightsCase, 12>("refresh_plot_heights");
inline const auto& refresh_plot_heights_changes = reference_file.changes<28>("refresh_plot_heights");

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
using oa::kingdoms::sim::map::SprayList;
using oa::kingdoms::sim::map::SprayNode;
using oa::kingdoms::sim::map::UnitGridCell;
using oa::kingdoms::sim::map::WaterDroplet;
using oa::kingdoms::sim::map::feature_none;
using oa::kingdoms::sim::map::map_clear_cell_window;
using oa::kingdoms::sim::map::map_clear_footprint_ids;
using oa::kingdoms::sim::map::map_find_passable_cell;
using oa::kingdoms::sim::map::map_footprint_base_height;
using oa::kingdoms::sim::map::map_footprint_clear_of_units;
using oa::kingdoms::sim::map::map_grade_cell;
using oa::kingdoms::sim::map::map_grade_rect_with_edges;
using oa::kingdoms::sim::map::map_link_unit_plot;
using oa::kingdoms::sim::map::map_load_window_grade;
using oa::kingdoms::sim::map::map_refresh_footprint;
using oa::kingdoms::sim::map::map_resolve_aim_position;
using oa::kingdoms::sim::map::map_stamp_footprint;
using oa::kingdoms::sim::map::map_step_spray_list;
using oa::kingdoms::sim::map::map_step_water_spray;
using oa::kingdoms::sim::map::map_store_window_grade;
using oa::kingdoms::sim::map::map_test_move_cells;
using oa::kingdoms::sim::map::map_test_yard_cells;
using oa::kingdoms::sim::map::map_unlink_unit_plot;
using oa::kingdoms::sim::map::map_visit_units_in_rect;
using oa::kingdoms::sim::map::map_walk_until_shore_change;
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
enum GradeAnchorBuffer : int8_t { grade_anchor_grader, grade_anchor_plots, grade_anchor_game, grade_anchor_features };

struct GradeAnchorCase {
    const char* name{};
    oa::test::Ref class_ref{};
    oa::test::Ref plot_ref{};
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
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_ptr{};
    int32_t kept{};
    int32_t result{};
    bool kept_written{};
    int32_t kept_after{};
};

inline const auto& grade_anchor_cases = reference_file.cases<GradeAnchorCase, 4>("grade_anchor");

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

uint32_t spray_index(const oa::test::Ref& ref) {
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
        const oa::test::Change& change = step_spray_list_changes[c.first_change + i];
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

enum GridWalkBuffer : int8_t {
    grid_walk_visitor,
    grid_walk_call_word,
    grid_walk_units,
    grid_walk_grid,
    grid_walk_game
};

struct GridWalkCase {
    const char* name{};
    uint32_t origin{};
    uint32_t extent{};
    oa::test::Ref visitor_ref{};
    oa::test::Ref visitor_call_word{};
    uint32_t call_word_fn{};
    uint32_t units_u1_cell{};
    uint32_t units_u1_span{};
    oa::test::Ref units_u1_chain{};
    oa::test::Ref units_u1_next{};
    uint32_t units_u2_cell{};
    uint32_t units_u2_span{};
    oa::test::Ref units_u2_chain{};
    oa::test::Ref units_u2_next{};
    uint32_t units_u3_cell{};
    uint32_t units_u3_span{};
    oa::test::Ref units_u3_chain{};
    oa::test::Ref units_u3_next{};
    uint32_t units_u153_cell{};
    uint32_t units_u153_span{};
    oa::test::Ref units_u153_chain{};
    oa::test::Ref units_u153_next{};
    oa::test::Ref grid_head_0_0{};
    oa::test::Ref grid_head_1_0{};
    oa::test::Ref grid_head_0_1{};
    oa::test::Ref grid_head_1_1{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint8_t game_sea{};
    oa::test::Ref game_units_begin{};
    oa::test::Ref game_units_end{};
    oa::test::Ref game_unit_grid{};
    int32_t game_unit_grid_x{};
    int32_t game_unit_grid_y{};
    oa::test::Ref game_ptr{};
    /// Index into grid_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GridWalkCalled : uint8_t { grid_walk_calls_visit };

inline const auto& grid_walk_cases = reference_file.cases<GridWalkCase, 9>("grid_walk");
inline const auto& grid_walk_calls = reference_file.calls<GridWalkCalled, 2, 15>("grid_walk");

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
                              oa::test::Ref child,
                              oa::test::Ref next,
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

uint32_t aim_slot(const oa::test::Ref& ref) {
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

struct YardSearchCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref definition{};
    oa::test::Ref point{};
    int32_t radius{};
    oa::test::Ref out_arg{};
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
    oa::test::Ref def_weapon{};
    uint32_t def_traits{};
    uint16_t def_menu{};
    oa::test::Ref def_yard{};
    int32_t spell_reach{};
    int32_t origin_x{};
    int32_t origin_z{};
    uint32_t out_cell{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_features{};
    int32_t game_count{};
    uint32_t features_sacred{};
    oa::test::Ref world{};
    uint32_t seed{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into yard_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& yard_search_cases = reference_file.cases<YardSearchCase, 10>("yard_search");
inline const auto& yard_search_changes = reference_file.changes<32>("yard_search");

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
enum YardPlaceBuffer : int8_t { yard_place_game, yard_place_terrain, yard_place_units, yard_place_features, yard_place_kind, yard_place_yard };

struct YardPlaceCase {
    const char* name{};
    oa::test::Ref definition{};
    uint32_t origin{};
    uint32_t ignore{};
    uint32_t seat{};
    int32_t moving{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    oa::test::Ref game_plots{};
    int32_t game_count{};
    oa::test::Ref game_features{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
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
    oa::test::Ref kind_mask{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint8_t kind_slope{};
    uint8_t kind_wet_slope{};
    uint8_t kind_line{};
    uint8_t kind_mobile{};
    uint32_t kind_traits{};
    uint32_t yard_cells{};
    oa::test::Ref game_ptr{};
    int32_t accepted{};
    int32_t result{};
    bool accepted_written{};
    int32_t accepted_after{};
};

inline const auto& yard_place_cases = reference_file.cases<YardPlaceCase, 35>("yard_place");

// clang-format on

// clang-format off
enum MovePlaceBuffer : int8_t { move_place_game, move_place_terrain, move_place_units, move_place_features, move_place_kind, move_place_yard };

struct MovePlaceCase {
    const char* name{};
    oa::test::Ref definition{};
    uint32_t ignore{};
    uint32_t origin{};
    int32_t mode{};
    int32_t moving{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    oa::test::Ref game_plots{};
    int32_t game_count{};
    oa::test::Ref game_features{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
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
    oa::test::Ref kind_mask{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint8_t kind_slope{};
    uint8_t kind_wet_slope{};
    uint8_t kind_line{};
    uint8_t kind_mobile{};
    uint32_t kind_traits{};
    uint32_t yard_cells{};
    oa::test::Ref game_ptr{};
    int32_t accepted{};
    int32_t result{};
    bool accepted_written{};
    int32_t accepted_after{};
};

inline const auto& move_place_cases = reference_file.cases<MovePlaceCase, 28>("move_place");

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
    oa::test::expect_not_implemented("aim_unit", resolve);
    world.units = units;
    world.units_end = units + 1;
    oa::test::expect_not_implemented("unit_grid_cell", resolve);
    hooks.unit_grid_cell = [](void*, KingdomsUnit&) -> GridCell* { return nullptr; };
    oa::test::expect_not_implemented("unit_grid_cell", resolve);

    game.unit_grid_x = 1;
    game.unit_grid_y = 1;
    GridCell grid{};
    grid.head = 2;
    const auto visit = [&] {
        const CellPoint centre{};
        sim_visit_area(centre, 1, world, [](void*, KingdomsUnit&) {}, nullptr);
    };
    oa::test::expect_not_implemented("unit_grid", visit);
    world.world_grid = &grid;
    oa::test::expect_not_implemented("unit_grid", visit);

    MapPlot plots[2]{};
    MovementClass grader{};
    CellGradeWindow window{};
    const auto grade = [&] { map_grade_cell(grader, plots[1], 0, 0, &window, world); };
    game.feature_def_count = 1;
    oa::test::expect_not_implemented("feature_defs", grade);
    KingdomsFeature features[2]{};
    world.features = features;
    plots[0].feature = 1;
    plots[1].feature = 0xfffe;
    plots[1].back_x = 1;
    oa::test::expect_not_implemented("feature_defs", grade);

    plots[1].feature = 0xffff;
    plots[1].ground_unit = 1;
    units[1].flags = 0x01000000;
    units[1].motion = 1;
    world.motion_count = 1;
    oa::test::expect_not_implemented("motion", grade);
    MotionClock clocks[2]{};
    world.motions = clocks;
    units[1].motion = 2;
    oa::test::expect_not_implemented("motion", grade);

    SprayList list{};
    SprayNode nodes[2]{};
    list.sentinel = 1;
    uint32_t free_head = 0xffffffffu;
    oa::test::expect_not_implemented("spray", [&] {
        map_step_spray_list(list, nodes, 1, free_head, world);
    });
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
    oa::test::expect_not_implemented("sight_words", stop);
    test.sight.assign(64, 1);
    test.bind();
    oa::test::expect_not_implemented("yard", stop);
    uses_bytes = true;
    oa::test::expect_not_implemented("los_bytes", stop);
    viewer = nullptr;
    test.world.plots = nullptr;
    oa::test::expect_not_implemented("yard", stop);
    oa::test::expect_not_implemented("yard", base);
    oa::test::expect_not_implemented("yard", move);
    yard = test.yard.data();
    oa::test::expect_not_implemented("plots", stop);
    oa::test::expect_not_implemented("plots", base);
    def.bmcode = 1;
    oa::test::expect_not_implemented("plots", move);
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
    oa::test::expect_not_implemented("feature_defs", stop);
    oa::test::expect_not_implemented("feature_defs", move);
    test.at(8, 8).feature = 0xfffe;
    test.at(8, 8).back_z = 9;
    oa::test::expect_not_implemented("feature_anchor", stop);
    oa::test::expect_not_implemented("feature_anchor", move);
    test.world.game = nullptr;
    oa::test::expect_not_implemented("match", stop);
    oa::test::expect_not_implemented("match", base);
    oa::test::expect_not_implemented("match", move);
}

void check_limits() {
    check_placement_stops();
    check_missing_tables();
    oa::test::expect_not_implemented("cell_window", abort_window);
    oa::test::expect_not_implemented("spray phase -1", abort_phase);
}

} // namespace

int main() {
    check_windows();
    check_grade_cell();
    check_grade_anchor();
    check_grade_edges();
    check_shore();
    check_spray_step();
    check_spray_list();
    check_grid_walk();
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

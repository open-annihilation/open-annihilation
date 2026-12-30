// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity bits, the drag rectangle, the selection tests, the cursor and the build or move issued
// from a drag. Every expected value is a reference case.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::orders::ActivityNotice;
using oa::kingdoms::sim::orders::CommandRect;
using oa::kingdoms::sim::orders::CursorObject;
using oa::kingdoms::sim::orders::IssueOrderHooks;
using oa::kingdoms::sim::orders::IssueTables;
using oa::kingdoms::sim::orders::OrderGesture;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::GoalStore;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::OrderChoiceHooks;
using oa::kingdoms::sim::orders::OrderChoiceView;
using oa::kingdoms::sim::orders::OrderQueueEnv;
using oa::kingdoms::sim::orders::OrderSoundHooks;
using oa::kingdoms::sim::orders::OrderStore;
using oa::kingdoms::sim::orders::ScriptKind;
using oa::kingdoms::sim::orders::PlotMark;
using oa::kingdoms::sim::orders::ScriptMachineMarks;
using oa::kingdoms::sim::orders::UnitList;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/issue_orders_test.txt"};

enum ActivityBuffer : int8_t { activity_game, activity_units };

struct ActivityCase {
    const char* name{};
    oa::test::Ref object{};
    uint32_t mask{};
    uint32_t value{};
    uint32_t game_s1_first{};
    uint32_t game_s1_network{};
    uint8_t game_s1_status{};
    uint16_t units_u0_slot{};
    uint32_t units_u0_script{};
    oa::test::Ref units_u0_seat{};
    uint8_t units_u0_activity{};
    /// Index into activity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into activity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ActivityCalled : uint8_t { activity_calls_start, activity_calls_walk, activity_calls_send };

inline const auto& activity_cases = reference_file.cases<ActivityCase, 7>("activity");
inline const auto& activity_changes = reference_file.changes<6>("activity");
inline const auto& activity_calls = reference_file.calls<ActivityCalled, 4, 11>("activity");

// clang-format on

// clang-format off
enum RectangleBuffer : int8_t { rectangle_game, rectangle_out };

struct RectangleCase {
    const char* name{};
    oa::test::Ref left{};
    oa::test::Ref right{};
    oa::test::Ref top{};
    oa::test::Ref bottom{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    uint32_t game_drag_x0{};
    uint32_t game_drag_y0{};
    uint32_t game_drag_z0{};
    uint32_t game_drag_x1{};
    uint32_t game_drag_y1{};
    uint32_t game_drag_z1{};
    oa::test::Ref match{};
    /// Index into rectangle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& rectangle_cases = reference_file.cases<RectangleCase, 1>("rectangle");
inline const auto& rectangle_changes = reference_file.changes<4>("rectangle");

// clang-format on

// clang-format off
enum WeaponBuffer : int8_t { weapon_game, weapon_units, weapon_defs };

struct WeaponCase {
    const char* name{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_def{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_def{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d3_cap{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& weapon_cases = reference_file.cases<WeaponCase, 4>("weapon");

// clang-format on

// clang-format off
enum ReclaimBuffer : int8_t { reclaim_game, reclaim_units, reclaim_defs };

struct ReclaimCase {
    const char* name{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_def{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_def{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d3_cap{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& reclaim_cases = reference_file.cases<ReclaimCase, 2>("reclaim");

// clang-format on

// clang-format off
enum TransportBuffer : int8_t { transport_game, transport_units, transport_defs };

struct TransportCase {
    const char* name{};
    uint32_t skip{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_def{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_def{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d3_cap{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& transport_cases = reference_file.cases<TransportCase, 4>("transport");

// clang-format on

// clang-format off
enum AppendBuffer : int8_t { append_game, append_units, append_vec, append_alloc0, append_alloc1, append_alloc2, append_alloc3, append_alloc4, append_alloc5, append_alloc6, append_alloc7 };

struct AppendCase {
    const char* name{};
    oa::test::Ref list{};
    int32_t left{};
    int32_t right{};
    int32_t top{};
    int32_t bottom{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint32_t units_u0_flags{};
    uint32_t units_u0_pos_x{};
    uint32_t units_u0_pos_y{};
    uint32_t units_u0_pos_z{};
    oa::test::Ref units_u0_seat{};
    uint32_t units_u1_flags{};
    uint32_t units_u1_pos_x{};
    uint32_t units_u1_pos_y{};
    uint32_t units_u1_pos_z{};
    oa::test::Ref units_u1_seat{};
    uint32_t units_u2_flags{};
    uint32_t units_u2_pos_x{};
    uint32_t units_u2_pos_y{};
    uint32_t units_u2_pos_z{};
    oa::test::Ref units_u2_seat{};
    uint32_t units_u3_flags{};
    uint32_t units_u3_pos_x{};
    uint32_t units_u3_pos_y{};
    uint32_t units_u3_pos_z{};
    oa::test::Ref units_u3_seat{};
    oa::test::Ref match{};
    /// Index into append_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AppendCalled : uint8_t { append_calls_alloc, append_calls_free };

inline const auto& append_cases = reference_file.cases<AppendCase, 2>("append");
inline const auto& append_calls = reference_file.calls<AppendCalled, 1, 6>("append");

// clang-format on

// clang-format off
enum CollectBuffer : int8_t { collect_game, collect_units, collect_vec, collect_alloc0, collect_alloc1, collect_alloc2, collect_alloc3, collect_alloc4, collect_alloc5, collect_alloc6, collect_alloc7 };

struct CollectCase {
    const char* name{};
    oa::test::Ref list{};
    int32_t left{};
    int32_t right{};
    int32_t top{};
    int32_t bottom{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    oa::test::Ref game_s0_begin{};
    oa::test::Ref game_s0_end{};
    uint8_t game_s0_allied[3]{};
    uint8_t game_s0_index{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint8_t game_s1_allied[3]{};
    uint8_t game_s1_index{};
    oa::test::Ref game_s2_begin{};
    oa::test::Ref game_s2_end{};
    uint8_t game_s2_allied[3]{};
    uint8_t game_s2_index{};
    uint32_t units_u0_flags{};
    uint32_t units_u0_pos_x{};
    uint32_t units_u0_pos_y{};
    uint32_t units_u0_pos_z{};
    oa::test::Ref units_u0_seat{};
    uint32_t units_u1_flags{};
    uint32_t units_u1_pos_x{};
    uint32_t units_u1_pos_y{};
    uint32_t units_u1_pos_z{};
    oa::test::Ref units_u1_seat{};
    uint32_t units_u2_flags{};
    uint32_t units_u2_pos_x{};
    uint32_t units_u2_pos_y{};
    uint32_t units_u2_pos_z{};
    oa::test::Ref units_u2_seat{};
    uint32_t units_u3_flags{};
    uint32_t units_u3_pos_x{};
    uint32_t units_u3_pos_y{};
    uint32_t units_u3_pos_z{};
    oa::test::Ref units_u3_seat{};
    oa::test::Ref match{};
    /// Index into collect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CollectCalled : uint8_t { collect_calls_alloc, collect_calls_free, collect_calls_sight };

inline const auto& collect_cases = reference_file.cases<CollectCase, 3>("collect");
inline const auto& collect_calls = reference_file.calls<CollectCalled, 2, 12>("collect");

// clang-format on

// clang-format off
enum MarksBuffer : int8_t { marks_game, marks_units, marks_defs, marks_machines, marks_cursor_buffer };

struct MarksCase {
    const char* name{};
    oa::test::Ref cursor{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_machine{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_machine{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_machine{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_def{};
    oa::test::Ref units_u3_machine{};
    uint32_t defs_d0_build{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d1_build{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d2_build{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d3_build{};
    uint32_t defs_d3_cap{};
    uint32_t machines_m0_first{};
    uint32_t machines_m0_second{};
    uint32_t machines_m1_first{};
    uint32_t machines_m1_second{};
    uint32_t machines_m2_first{};
    uint32_t machines_m2_second{};
    uint32_t machines_m3_first{};
    uint32_t machines_m3_second{};
    oa::test::Ref cursor_buffer_target{};
    oa::test::Ref match{};
    /// Index into marks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into marks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarksCalled : uint8_t { marks_calls_battle, marks_calls_hover, marks_calls_mark };

inline const auto& marks_cases = reference_file.cases<MarksCase, 8>("marks");
inline const auto& marks_changes = reference_file.changes<120>("marks");
inline const auto& marks_calls = reference_file.calls<MarksCalled, 5, 31>("marks");

// clang-format on

// clang-format off
enum UnderCursorBuffer : int8_t { under_cursor_game, under_cursor_units, under_cursor_defs, under_cursor_hot, under_cursor_plots, under_cursor_cursor_obj };

struct UnderCursorCase {
    const char* name{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_hot_ids{};
    int32_t game_hot_index{};
    oa::test::Ref game_plots{};
    int32_t game_plot_count{};
    int32_t game_mouse_x{};
    int32_t game_mouse_y{};
    int32_t game_rect_left{};
    int32_t game_rect_top{};
    int32_t game_rect_right{};
    int32_t game_rect_bottom{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_carrier{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_carrier{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_carrier{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    oa::test::Ref units_u3_def{};
    oa::test::Ref units_u3_carrier{};
    int32_t defs_d0_ext_x{};
    int32_t defs_d0_ext_y{};
    int32_t defs_d0_ext_z{};
    int32_t defs_d1_ext_x{};
    int32_t defs_d1_ext_y{};
    int32_t defs_d1_ext_z{};
    int32_t defs_d2_ext_x{};
    int32_t defs_d2_ext_y{};
    int32_t defs_d2_ext_z{};
    int32_t defs_d3_ext_x{};
    int32_t defs_d3_ext_y{};
    int32_t defs_d3_ext_z{};
    uint16_t hot_h0{};
    uint16_t hot_h1{};
    uint16_t hot_h2{};
    uint16_t hot_h3{};
    uint16_t hot_h4{};
    uint16_t hot_h5{};
    uint16_t hot_h6{};
    uint16_t hot_h7{};
    uint16_t plots_p0_id{};
    int32_t plots_p0_x{};
    int32_t plots_p0_z{};
    uint16_t plots_p1_id{};
    int32_t plots_p1_x{};
    int32_t plots_p1_z{};
    uint16_t plots_p2_id{};
    int32_t plots_p2_x{};
    int32_t plots_p2_z{};
    uint16_t plots_p3_id{};
    int32_t plots_p3_x{};
    int32_t plots_p3_z{};
    uint16_t plots_p4_id{};
    int32_t plots_p4_x{};
    int32_t plots_p4_z{};
    uint16_t plots_p5_id{};
    int32_t plots_p5_x{};
    int32_t plots_p5_z{};
    uint8_t cursor_obj_mode{};
    oa::test::Ref match{};
    uint16_t result{};
    /// Index into under_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnderCursorCalled : uint8_t { under_cursor_calls_cursor, under_cursor_calls_inside, under_cursor_calls_hits };

inline const auto& under_cursor_cases = reference_file.cases<UnderCursorCase, 21>("under_cursor");
inline const auto& under_cursor_calls = reference_file.calls<UnderCursorCalled, 3, 48>("under_cursor");

// clang-format on

// clang-format off
enum AtPointBuffer : int8_t { at_point_game, at_point_units, at_point_defs, at_point_hot, at_point_plots, at_point_cursor_obj, at_point_point, at_point_vec, at_point_alloc0, at_point_alloc1, at_point_alloc2, at_point_alloc3, at_point_alloc4, at_point_alloc5, at_point_alloc6, at_point_alloc7 };

struct AtPointCase {
    const char* name{};
    oa::test::Ref where{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    oa::test::Ref game_hot_ids{};
    int32_t game_hot_index{};
    oa::test::Ref game_plots{};
    int32_t game_plot_count{};
    int32_t game_mouse_x{};
    int32_t game_mouse_y{};
    int32_t game_rect_left{};
    int32_t game_rect_top{};
    int32_t game_rect_right{};
    int32_t game_rect_bottom{};
    uint32_t game_flags{};
    uint8_t game_mode{};
    uint16_t game_hover{};
    uint32_t game_drag_x0{};
    uint32_t game_drag_z0{};
    uint32_t game_drag_y0{};
    uint32_t game_drag_x1{};
    uint32_t game_drag_z1{};
    uint32_t game_drag_y1{};
    oa::test::Ref game_s0_begin{};
    oa::test::Ref game_s0_end{};
    uint8_t game_s0_allied[3]{};
    uint8_t game_s0_index{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint8_t game_s1_allied[3]{};
    uint8_t game_s1_index{};
    oa::test::Ref game_s2_begin{};
    oa::test::Ref game_s2_end{};
    uint8_t game_s2_allied[3]{};
    uint8_t game_s2_index{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    uint32_t units_u0_pos_x{};
    uint32_t units_u0_pos_y{};
    uint32_t units_u0_pos_z{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_carrier{};
    oa::test::Ref units_u0_seat{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    uint32_t units_u1_pos_x{};
    uint32_t units_u1_pos_y{};
    uint32_t units_u1_pos_z{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_carrier{};
    oa::test::Ref units_u1_seat{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    uint32_t units_u2_pos_x{};
    uint32_t units_u2_pos_y{};
    uint32_t units_u2_pos_z{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_carrier{};
    oa::test::Ref units_u2_seat{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    uint32_t units_u3_pos_x{};
    uint32_t units_u3_pos_y{};
    uint32_t units_u3_pos_z{};
    oa::test::Ref units_u3_def{};
    oa::test::Ref units_u3_carrier{};
    oa::test::Ref units_u3_seat{};
    uint32_t defs_d0_cap{};
    int32_t defs_d0_ext_x{};
    int32_t defs_d0_ext_y{};
    int32_t defs_d0_ext_z{};
    uint32_t defs_d1_cap{};
    int32_t defs_d1_ext_x{};
    int32_t defs_d1_ext_y{};
    int32_t defs_d1_ext_z{};
    uint32_t defs_d2_cap{};
    int32_t defs_d2_ext_x{};
    int32_t defs_d2_ext_y{};
    int32_t defs_d2_ext_z{};
    uint32_t defs_d3_cap{};
    int32_t defs_d3_ext_x{};
    int32_t defs_d3_ext_y{};
    int32_t defs_d3_ext_z{};
    uint16_t hot_h0{};
    uint16_t hot_h1{};
    uint16_t hot_h2{};
    uint16_t hot_h3{};
    uint16_t hot_h4{};
    uint16_t hot_h5{};
    uint16_t hot_h6{};
    uint16_t hot_h7{};
    uint8_t cursor_obj_mode{};
    int32_t point_x{};
    int32_t point_y{};
    oa::test::Ref match{};
    /// Index into at_point_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into at_point_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AtPointCalled : uint8_t { at_point_calls_cursor, at_point_calls_inside, at_point_calls_hits, at_point_calls_alloc, at_point_calls_free, at_point_calls_sight, at_point_calls_footprint, at_point_calls_show, at_point_calls_held, at_point_calls_allowed8, at_point_calls_result8 };

inline const auto& at_point_cases = reference_file.cases<AtPointCase, 12>("at_point");
inline const auto& at_point_changes = reference_file.changes<18>("at_point");
inline const auto& at_point_calls = reference_file.calls<AtPointCalled, 3, 73>("at_point");

// clang-format on

enum IssueBuffer : int8_t {
    issue_game,
    issue_units,
    issue_defs,
    issue_gesture,
    issue_target,
    issue_scripts,
    issue_nodes,
    issue_vec,
    issue_alloc0,
    issue_alloc1,
    issue_alloc2,
    issue_alloc3,
    issue_alloc4,
    issue_alloc5,
    issue_alloc6,
    issue_alloc7
};

struct IssueCase {
    const char* name{};
    oa::test::Ref gesture_ptr{};
    uint32_t command{};
    uint32_t script_id{};
    oa::test::Ref where{};
    uint32_t p5{};
    uint32_t p6{};
    uint32_t p7{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    uint32_t game_point_x{};
    uint32_t game_point_z{};
    uint32_t game_point_y{};
    uint32_t game_drag_x0{};
    uint32_t game_drag_z0{};
    uint32_t game_drag_y0{};
    uint32_t game_drag_x1{};
    uint32_t game_drag_z1{};
    uint32_t game_drag_y1{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint8_t game_s1_allied[3]{};
    uint8_t game_s1_index{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    uint32_t units_u0_pos_x{};
    uint32_t units_u0_pos_y{};
    uint32_t units_u0_pos_z{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_node_list{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    uint32_t units_u1_pos_x{};
    uint32_t units_u1_pos_y{};
    uint32_t units_u1_pos_z{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_node_list{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    uint32_t units_u2_pos_x{};
    uint32_t units_u2_pos_y{};
    uint32_t units_u2_pos_z{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_seat{};
    oa::test::Ref units_u2_node_list{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    uint32_t units_u3_pos_x{};
    uint32_t units_u3_pos_y{};
    uint32_t units_u3_pos_z{};
    oa::test::Ref units_u3_def{};
    oa::test::Ref units_u3_seat{};
    oa::test::Ref units_u3_node_list{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d0_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d3_trait{};
    uint32_t gesture_flags{};
    uint32_t target_x{};
    uint32_t target_y{};
    uint32_t target_z{};
    uint8_t scripts_k0_code{};
    uint32_t scripts_k0_marks{};
    uint8_t scripts_k1_code{};
    uint32_t scripts_k1_marks{};
    uint8_t scripts_k2_code{};
    uint32_t scripts_k2_marks{};
    uint8_t scripts_k3_code{};
    uint32_t scripts_k3_marks{};
    uint8_t scripts_k4_code{};
    uint32_t scripts_k4_marks{};
    uint8_t scripts_k5_code{};
    uint32_t scripts_k5_marks{};
    uint8_t scripts_k6_code{};
    uint32_t scripts_k6_marks{};
    uint8_t scripts_k7_code{};
    uint32_t scripts_k7_marks{};
    uint8_t scripts_k8_code{};
    uint32_t scripts_k8_marks{};
    uint8_t scripts_k9_code{};
    uint32_t scripts_k9_marks{};
    uint8_t scripts_k10_code{};
    uint32_t scripts_k10_marks{};
    uint8_t scripts_k11_code{};
    uint32_t scripts_k11_marks{};
    uint8_t scripts_k12_code{};
    uint32_t scripts_k12_marks{};
    uint8_t scripts_k13_code{};
    uint32_t scripts_k13_marks{};
    uint8_t scripts_k14_code{};
    uint32_t scripts_k14_marks{};
    uint8_t scripts_k15_code{};
    uint32_t scripts_k15_marks{};
    uint8_t scripts_k16_code{};
    uint32_t scripts_k16_marks{};
    uint8_t scripts_k17_code{};
    uint32_t scripts_k17_marks{};
    uint8_t scripts_k18_code{};
    uint32_t scripts_k18_marks{};
    uint8_t scripts_k19_code{};
    uint32_t scripts_k19_marks{};
    uint8_t scripts_k20_code{};
    uint32_t scripts_k20_marks{};
    uint8_t scripts_k21_code{};
    uint32_t scripts_k21_marks{};
    uint8_t scripts_k22_code{};
    uint32_t scripts_k22_marks{};
    uint8_t scripts_k23_code{};
    uint32_t scripts_k23_marks{};
    uint8_t nodes_n0_kind{};
    int32_t nodes_n0_extra{};
    oa::test::Ref nodes_n0_next{};
    uint8_t nodes_n1_kind{};
    int32_t nodes_n1_extra{};
    oa::test::Ref nodes_n1_next{};
    uint8_t nodes_n2_kind{};
    int32_t nodes_n2_extra{};
    oa::test::Ref nodes_n2_next{};
    uint8_t nodes_n3_kind{};
    int32_t nodes_n3_extra{};
    oa::test::Ref nodes_n3_next{};
    uint8_t nodes_n4_kind{};
    int32_t nodes_n4_extra{};
    oa::test::Ref nodes_n4_next{};
    uint8_t nodes_n5_kind{};
    int32_t nodes_n5_extra{};
    oa::test::Ref nodes_n5_next{};
    /// Index into issue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IssueCalled : uint8_t {
    issue_calls_alloc,
    issue_calls_free,
    issue_calls_sight,
    issue_calls_code,
    issue_calls_hover,
    issue_calls_rand,
    issue_calls_name,
    issue_calls_choose,
    issue_calls_apply,
    issue_calls_issue,
    issue_calls_area,
    issue_calls_allowed8,
    issue_calls_random
};

inline const auto& issue_cases = reference_file.cases<IssueCase, 86>("issue");
inline const auto& issue_calls = reference_file.calls<IssueCalled, 11, 1172>("issue");

enum ArmedBuffer : int8_t {
    armed_game,
    armed_units,
    armed_defs,
    armed_gesture,
    armed_target,
    armed_scripts,
    armed_nodes,
    armed_vec,
    armed_alloc0,
    armed_alloc1,
    armed_alloc2,
    armed_alloc3,
    armed_alloc4,
    armed_alloc5,
    armed_alloc6,
    armed_alloc7
};

struct ArmedCase {
    const char* name{};
    oa::test::Ref gesture_ptr{};
    uint8_t game_local_seat{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    uint32_t game_point_x{};
    uint32_t game_point_z{};
    uint32_t game_point_y{};
    uint32_t game_drag_x0{};
    uint32_t game_drag_z0{};
    uint32_t game_drag_y0{};
    uint32_t game_drag_x1{};
    uint32_t game_drag_z1{};
    uint32_t game_drag_y1{};
    oa::test::Ref game_s1_begin{};
    oa::test::Ref game_s1_end{};
    uint8_t game_s1_allied[3]{};
    uint8_t game_s1_index{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    uint32_t units_u0_pos_x{};
    uint32_t units_u0_pos_y{};
    uint32_t units_u0_pos_z{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_seat{};
    oa::test::Ref units_u0_node_list{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    uint32_t units_u1_pos_x{};
    uint32_t units_u1_pos_y{};
    uint32_t units_u1_pos_z{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    oa::test::Ref units_u1_node_list{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    uint32_t units_u2_pos_x{};
    uint32_t units_u2_pos_y{};
    uint32_t units_u2_pos_z{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_seat{};
    oa::test::Ref units_u2_node_list{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    uint32_t units_u3_pos_x{};
    uint32_t units_u3_pos_y{};
    uint32_t units_u3_pos_z{};
    oa::test::Ref units_u3_def{};
    oa::test::Ref units_u3_seat{};
    oa::test::Ref units_u3_node_list{};
    uint32_t defs_d0_cap{};
    uint32_t defs_d0_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d3_trait{};
    uint32_t gesture_flags{};
    uint32_t target_x{};
    uint32_t target_y{};
    uint32_t target_z{};
    uint8_t scripts_k0_code{};
    uint32_t scripts_k0_marks{};
    uint8_t scripts_k1_code{};
    uint32_t scripts_k1_marks{};
    uint8_t scripts_k2_code{};
    uint32_t scripts_k2_marks{};
    uint8_t scripts_k3_code{};
    uint32_t scripts_k3_marks{};
    uint8_t scripts_k4_code{};
    uint32_t scripts_k4_marks{};
    uint8_t scripts_k5_code{};
    uint32_t scripts_k5_marks{};
    uint8_t scripts_k6_code{};
    uint32_t scripts_k6_marks{};
    uint8_t scripts_k7_code{};
    uint32_t scripts_k7_marks{};
    uint8_t scripts_k8_code{};
    uint32_t scripts_k8_marks{};
    uint8_t scripts_k9_code{};
    uint32_t scripts_k9_marks{};
    uint8_t scripts_k10_code{};
    uint32_t scripts_k10_marks{};
    uint8_t scripts_k11_code{};
    uint32_t scripts_k11_marks{};
    uint8_t scripts_k12_code{};
    uint32_t scripts_k12_marks{};
    uint8_t scripts_k13_code{};
    uint32_t scripts_k13_marks{};
    uint8_t scripts_k14_code{};
    uint32_t scripts_k14_marks{};
    uint8_t scripts_k15_code{};
    uint32_t scripts_k15_marks{};
    uint8_t scripts_k16_code{};
    uint32_t scripts_k16_marks{};
    uint8_t scripts_k17_code{};
    uint32_t scripts_k17_marks{};
    uint8_t scripts_k18_code{};
    uint32_t scripts_k18_marks{};
    uint8_t scripts_k19_code{};
    uint32_t scripts_k19_marks{};
    uint8_t scripts_k20_code{};
    uint32_t scripts_k20_marks{};
    uint8_t scripts_k21_code{};
    uint32_t scripts_k21_marks{};
    uint8_t scripts_k22_code{};
    uint32_t scripts_k22_marks{};
    uint8_t scripts_k23_code{};
    uint32_t scripts_k23_marks{};
    uint8_t nodes_n0_kind{};
    int32_t nodes_n0_extra{};
    oa::test::Ref nodes_n0_next{};
    uint8_t nodes_n1_kind{};
    int32_t nodes_n1_extra{};
    oa::test::Ref nodes_n1_next{};
    uint8_t nodes_n2_kind{};
    int32_t nodes_n2_extra{};
    oa::test::Ref nodes_n2_next{};
    uint8_t nodes_n3_kind{};
    int32_t nodes_n3_extra{};
    oa::test::Ref nodes_n3_next{};
    uint8_t nodes_n4_kind{};
    int32_t nodes_n4_extra{};
    oa::test::Ref nodes_n4_next{};
    uint8_t nodes_n5_kind{};
    int32_t nodes_n5_extra{};
    oa::test::Ref nodes_n5_next{};
    /// Index into armed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ArmedCalled : uint8_t {
    armed_calls_alloc,
    armed_calls_free,
    armed_calls_sight,
    armed_calls_code,
    armed_calls_hover,
    armed_calls_rand,
    armed_calls_name,
    armed_calls_choose,
    armed_calls_apply,
    armed_calls_issue,
    armed_calls_area,
    armed_calls_allowed8,
    armed_calls_random
};

inline const auto& armed_cases = reference_file.cases<ArmedCase, 5>("armed");
inline const auto& armed_calls = reference_file.calls<ArmedCalled, 10, 121>("armed");

struct Listed {
    int count{};
    std::array<int8_t, 4> units{};
};

/// The cue each recorded call-in starts, in order. The program's name strings are in its own
/// data and are not recorded; the count of calls is.
const std::array<std::vector<const char*>, 7> activity_starts = {{
    {"Activate"},
    {"Deactivate"},
    {"StopBuilding"},
    {},
    {},
    {"Activate"},
    {"Activate"},
}};
/// The unit the program's stub put in the cursor on each call of the mark routine, or -1.
constexpr std::array<int8_t, 29> marks_moves = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                                                -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                                                -1, -1, -1, -1, -1, -1, -1, 2,  -1};

struct IssuePoint {
    bool present{};
    std::array<int32_t, 3> words{};
};

struct IssueExtras {
    std::vector<uint8_t> names{};
    std::vector<uint8_t> ids{};
    uint32_t state{};
    uint32_t seed{};
    uint32_t state_after{};
    uint32_t seed_after{};
    std::vector<IssuePoint> points{};
    std::vector<std::array<int32_t, 6>> spans{};
    int sounds{};
};

/// What the program's stubs answered, and the words it passed that a block does not hold.
const std::array<IssueExtras, 86> issue_extras = {{
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{false, {0, 0, 0}}, {false, {0, 0, 0}}, {false, {0, 0, 0}}, {false, {0, 0, 0}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {{true, {660020, 720896, 791092}}}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 1740489964u, {}, {}, 0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {922164, 720896, 397876}},
      {true, {266804, 720896, 1053236}},
      {true, {922164, 720896, 1053236}}},
     {},
     0},
    {{8, 0, 0, 8, 0, 0, 8, 0, 0, 8, 0, 0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 8, 0, 0, 8, 0, 0, 8, 0, 0, 8, 0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 8, 0, 0, 8, 0, 0, 8, 0, 0, 8},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{9, 9, 9, 9},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{0, 0, 0, 0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{9, 9, 9, 9},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {463412, 720896, 397876}},
      {true, {463412, 720896, 1053236}},
      {true, {1118772, 720896, 1053236}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {463412, 720896, 397876}},
      {true, {463412, 720896, 1053236}},
      {true, {1118772, 720896, 1053236}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     0},
    {{0},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{5, 5, 5},
     {},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {332340, 720896, 463412}},
      {true, {987700, 720896, 463412}},
      {true, {332340, 720896, 1118772}},
      {true, {987700, 720896, 1118772}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     420660460u,
     12345u,
     65535u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 7},
     {7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     3105015020u,
     12345u,
     536936447u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     1494402284u,
     12345u,
     1073807359u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     4178756844u,
     12345u,
     1610678271u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     912835820u,
     12345u,
     2147418111u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     2277360876u,
     12345u,
     536870911u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {},
     0},
    {{7, 0, 0, 7, 0, 0, 7, 0, 0, 7, 0, 0},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 7, 0, 7, 0, 7, 0, 7}, {7, 7, 7, 7}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0, 7, 0, 0, 7, 0, 0, 7, 0, 0, 7, 0},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 7, 0, 0, 7, 0, 0, 7, 0, 0, 7},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {},
     0},
    {{0, 0, 7, 0, 0, 7, 0, 0, 7, 0, 0, 7},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}},
      {true, {655360, 720896, 786432}}},
     {},
     1},
    {{0, 0, 7, 0, 0, 7, 0, 0, 0, 0, 7},
     {7, 7, 7, 7},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {655360, 720896, 786432}}, {true, {655360, 720896, 786432}}},
     {},
     0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {20}, 12345u, 1740489964u, 12345u, 2147483647u, {{true, {1970740, 119, 2626100}}}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28},
     12345u,
     1740489964u,
     1963079340u,
     2147483647u,
     {{true, {1970740, 119, 2626100}},
      {true, {1970740, 119, 2626100}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}}},
     {},
     0},
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28},
     777u,
     1740489964u,
     1746564202u,
     2147483647u,
     {{true, {1970740, 119, 2626100}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 1963079340u, 2147483647u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37},
     99u,
     1740489964u,
     1636641171u,
     2147483647u,
     {{true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1970740, 119, 2626100}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {1315380, 119, 1970740}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
    {{0},
     {20, 21, 22, 23},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {1315380, 119, 1970740}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {1315380, 119, 1970740}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
    {{0},
     {20, 21, 22, 23},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {{true, {1315380, 119, 1970740}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {20},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {{655360, 0, 1310720, 3276800, 0, 3932160}},
     0},
    {{0},
     {20},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {{655360, 0, 1310720, 3276800, 0, 3932160}},
     0},
    {{0},
     {20},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {{655360, 0, 1310720, 3276800, 0, 3932160}},
     0},
    {{0},
     {20},
     12345u,
     1740489964u,
     12345u,
     2147483647u,
     {},
     {{655360, 0, 1310720, 3276800, 0, 3932160}},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {20}, 12345u, 1740489964u, 12345u, 2147483647u, {{true, {1970740, 119, 2626100}}}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28},
     4242u,
     1740489964u,
     1235562359u,
     2147483647u,
     {{true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
    {{0}, {}, 12345u, 1740489964u, 12345u, 2147483647u, {}, {}, 0},
}};
/// What the program's stubs answered, and the words it passed that a block does not hold.
const std::array<IssueExtras, 5> armed_extras = {{
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37},
     31337u,
     1740489964u,
     511232746u,
     2147483647u,
     {{true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {1970740, 119, 2626100}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}},
      {true, {2626100, 119, 3281460}}},
     {},
     0},
    {{0}, {}, 31337u, 1740489964u, 31337u, 1740489964u, {}, {}, 0},
    {{0}, {}, 31337u, 1740489964u, 31337u, 1740489964u, {}, {}, 0},
    {{0}, {}, 31337u, 1740489964u, 31337u, 1740489964u, {}, {}, 0},
    {{0},
     {20, 21, 22, 23, 24, 25, 26, 27, 28},
     31337u,
     1740489964u,
     239379362u,
     2147483647u,
     {{true, {1643060, 119, 1643060}},
      {true, {1970740, 119, 2626100}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}},
      {true, {2626100, 119, 3281460}},
      {true, {1643060, 119, 1643060}}},
     {},
     0},
}};
/// The units the recorded list holds after each case, as indexes into the four units.
// Listed shape: count and indexes.
const std::array<Listed, 2> append_listed = {{
    {4, {0, 1, 2, 3}},
    {0, {}},
}};
/// The units the recorded list holds after each case, as indexes into the four units.
// Listed shape: count and indexes.
const std::array<Listed, 3> collect_listed = {{
    {3, {1, 2, 3}},
    {0, {}},
    {1, {1}},
}};

constexpr uint32_t k_base = 0x1000u;
constexpr uint32_t k_stride = 0x138u;
constexpr int64_t k_seats_at = 0x2404;
constexpr int64_t k_seat_size = 0x110;
constexpr uint32_t k_seat_token = 0x100u;
constexpr int k_unit_count = 4;
constexpr int k_def_count = 4;
constexpr int64_t k_machine_size = 0x200;

static_assert(sizeof(KingdomsUnit) == k_stride, "unit stride");

/// Buffers of a recorded case, by the name this test gives them.
enum Common : int8_t {
    c_game,
    c_units,
    c_defs,
    c_machines,
    c_hot,
    c_plots,
    c_cursor_obj,
    c_cursor_buf,
    c_out,
    c_point,
    c_gesture,
    c_target,
    c_scripts,
    c_nodes,
    c_count
};

constexpr int8_t k_number = -1;
constexpr int8_t k_stack = -2;
constexpr int8_t k_image = -3;
constexpr int8_t k_unset = -9;

/// Which enumerator of a routine's block names each common buffer.
struct BufferIds {
    std::array<int8_t, c_count> of{};

    constexpr BufferIds() { of.fill(k_unset); }
};

[[nodiscard]] constexpr BufferIds
ids_of(std::initializer_list<std::pair<Common, int8_t>> pairs) noexcept {
    BufferIds ids;
    for (const auto& pair : pairs)
        ids.of[static_cast<std::size_t>(pair.first)] = pair.second;
    return ids;
}

[[nodiscard]] int8_t common_of(const BufferIds& ids, int8_t routine_value) noexcept {
    if (routine_value < 0)
        return routine_value;
    for (int8_t i = 0; i < c_count; ++i)
        if (ids.of[static_cast<std::size_t>(i)] == routine_value)
            return i;
    return k_unset;
}

/// A reference or a plain number, as a block states it.
struct Arg {
    int8_t buffer{k_number};
    int64_t offset{};
};

[[nodiscard]] bool same_arg(const Arg& left, const Arg& right) noexcept {
    if (left.buffer == k_stack || left.buffer == k_image || right.buffer == k_stack ||
        right.buffer == k_image) {
        return left.buffer == right.buffer;
    }
    if (left.buffer == k_number && right.buffer == k_number) {
        // A recorded argument is a 32-bit word; the engine's may be signed.
        return static_cast<uint32_t>(left.offset) == static_cast<uint32_t>(right.offset);
    }
    return left.buffer == right.buffer && left.offset == right.offset;
}

template <class Ref>
[[nodiscard]] Arg arg_of(const BufferIds& ids, const Ref& ref) noexcept {
    return {common_of(ids, ref.buffer), ref.offset};
}

constexpr int k_log = 64;
constexpr int k_args = 6;

struct Logged {
    const char* name{};
    std::array<Arg, k_args> args{};
    int count{};
};

struct Expected {
    const char* name{};
    std::array<Arg, k_args> args{};
    int count{};
    Arg result{};
    bool used{};
};

struct Image {
    std::array<std::vector<uint8_t>, c_count> bytes{};
};

struct Diff {
    int8_t buffer{};
    int64_t offset{};
    uint8_t value{};

    [[nodiscard]] bool operator<(const Diff& other) const noexcept {
        if (buffer != other.buffer)
            return buffer < other.buffer;
        return offset < other.offset;
    }

    [[nodiscard]] bool operator==(const Diff& other) const noexcept {
        return buffer == other.buffer && offset == other.offset && value == other.value;
    }
};

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, k_unit_count> units{};
    std::array<KingdomsUnitDef, k_def_count> defs{};
    std::array<ScriptMachineMarks, k_unit_count> machines{};
    std::array<PlotMark, 6> plots{};
    std::array<uint16_t, 8> hot{};
    CommandRect rect{};
    CursorObject cursor{};
    KingdomsUnit* cursor_unit{};
    KingdomsUnit* cursor_moves{};
    std::array<int32_t, 4> out{};
    std::array<int32_t, 2> point{};
    oa::kingdoms::sim::orders::OrderCommandWorld cmd_world{};
    oa::kingdoms::sim::orders::OrderCommandHooks cmd_hooks{};
    oa::kingdoms::sim::orders::VtolBuildHooks foot_hooks{};
    OrderGesture gesture{};
    std::array<int32_t, 3> target{};
    std::array<ScriptKind, 256> scripts{};
    std::array<KingdomsOrder, 64> orders{};
    OrderStore queue_store{};
    std::array<uint8_t, 64> order_in_use{};
    GoalStore goals{};
    OrderQueueEnv queue_env{};
    OrderChoiceHooks choice_hooks{};
    OrderChoiceView choice_view{};
    OrderSoundHooks sound_hooks{};
    KingdomsWeapon weapon{};
    std::array<uint32_t, 64> no_types{};
    std::vector<uint8_t> names{};
    std::size_t name_at{};
    std::vector<uint8_t> choice_ids{};
    std::size_t id_at{};
    int sounds{};
    std::vector<uint32_t> sound_at{};
    std::array<KingdomsUnit*, 16> store_units{};
    std::array<KingdomsUnit*, 16> local_units{};
    uint32_t random_state{};
    uint32_t crt_seed{};
    std::array<KingdomsUnit*, 16> store{};
    IssueTables tables{};
    IssueOrderHooks hooks{};
    BufferIds ids{};

    std::array<Logged, k_log> log{};
    int logged{};
    std::array<Expected, k_log> expected{};
    int expected_n{};
    int unexpected{};
    ActivityNotice notice{};
    int notices{};
    const char* started[8]{};
    int started_n{};
};

Fixture* F = nullptr;

[[nodiscard]] Arg where(const void* pointer) noexcept {
    const auto* byte = static_cast<const char*>(pointer);
    const auto inside = [&](const void* base, std::size_t size) {
        const auto* start = static_cast<const char*>(base);
        return byte >= start && byte < start + size;
    };
    if (pointer == nullptr)
        return {k_number, 0};
    if (inside(F->game.get(), sizeof(KingdomsGame)))
        return {c_game, byte - reinterpret_cast<const char*>(F->game.get())};
    if (inside(F->units.data(), sizeof(F->units)))
        return {c_units, byte - reinterpret_cast<const char*>(F->units.data())};
    if (inside(&F->cursor, sizeof(F->cursor)))
        return {c_cursor_obj, byte - reinterpret_cast<const char*>(&F->cursor)};
    if (inside(F->target.data(), sizeof(F->target)))
        return {c_target, byte - reinterpret_cast<const char*>(F->target.data())};
    if (inside(&F->gesture, sizeof(F->gesture)))
        return {c_gesture, byte - reinterpret_cast<const char*>(&F->gesture)};
    if (inside(F->point.data(), sizeof(F->point)))
        return {c_point, byte - reinterpret_cast<const char*>(F->point.data())};
    if (inside(&F->cursor_unit, sizeof(F->cursor_unit)))
        return {c_cursor_buf, byte - reinterpret_cast<const char*>(&F->cursor_unit)};
    return {k_unset, 0};
}

void note(const char* name, std::initializer_list<Arg> args) {
    if (F->logged >= k_log)
        return;
    Logged& entry = F->log[static_cast<std::size_t>(F->logged++)];
    entry.name = name;
    entry.count = 0;
    for (const Arg& arg : args)
        entry.args[static_cast<std::size_t>(entry.count++)] = arg;
}

[[nodiscard]] Arg number(int64_t value) noexcept {
    return {k_number, value};
}

/// The result the program's stub gave for its next call of this name.
[[nodiscard]] Arg take(const char* name) {
    for (int i = 0; i < F->expected_n; ++i) {
        Expected& row = F->expected[static_cast<std::size_t>(i)];
        if (!row.used && std::strcmp(row.name, name) == 0) {
            row.used = true;
            return row.result;
        }
    }
    ++F->unexpected;
    return number(0);
}

[[nodiscard]] KingdomsUnit* unit_of(const Arg& arg) {
    if (arg.buffer == k_number)
        return nullptr;
    return &F->units[static_cast<std::size_t>(arg.offset / k_stride)];
}

[[nodiscard]] uint32_t token_of(const Arg& arg) noexcept {
    if (arg.buffer == k_number)
        return static_cast<uint32_t>(arg.offset);
    return k_base + static_cast<uint32_t>(arg.offset);
}

[[nodiscard]] bool ignored_call(const char* name) noexcept {
    static const char* const ignored[] = {
        "alloc", "free", "code", "rand", "choose", "apply", "issue", "area", "random"
    };
    for (const char* one : ignored)
        if (std::strcmp(name, one) == 0)
            return true;
    return false;
}

template <class Call>
void expect_calls(
    const BufferIds& ids, const Call* rows, uint32_t first, uint32_t count, const char* const* names
) {
    F->expected_n = 0;
    for (uint32_t i = first; i < first + count; ++i) {
        const Call& row = rows[i];
        const char* name = names[row.called];
        if (std::strcmp(name, "allowed8") == 0)
            continue;
        if (ignored_call(name))
            continue;
        Expected& entry = F->expected[static_cast<std::size_t>(F->expected_n++)];
        entry = {};
        entry.name = name;
        entry.count = row.argument_count;
        for (int k = 0; k < row.argument_count && k < k_args; ++k)
            entry.args[static_cast<std::size_t>(k)] = arg_of(ids, row.arguments[k]);
        entry.result = arg_of(ids, row.result);
        // The program passes these routines a whole register whose upper bytes are not the argument.
        if (std::strcmp(name, "result8") == 0 && entry.count > 0)
            entry.args[0] = number(entry.args[0].offset & 0xff);
    }
}

void print_arg(const Arg& arg) {
    std::printf("(%d,%lld)", arg.buffer, static_cast<long long>(arg.offset));
}

[[nodiscard]] bool calls_match(const char* label, const char* name) {
    bool ok = F->unexpected == 0 && F->logged == F->expected_n;
    for (int i = 0; ok && i < F->logged; ++i) {
        const Logged& got = F->log[static_cast<std::size_t>(i)];
        const Expected& want = F->expected[static_cast<std::size_t>(i)];
        ok = std::strcmp(got.name, want.name) == 0 && got.count == want.count;
        for (int k = 0; ok && k < got.count; ++k)
            ok = same_arg(
                got.args[static_cast<std::size_t>(k)], want.args[static_cast<std::size_t>(k)]
            );
    }
    if (!ok) {
        std::printf(
            "calls differ in %s, case %s: made %d, recorded %d\n",
            label,
            name,
            F->logged,
            F->expected_n
        );
        for (int i = 0; i < F->logged || i < F->expected_n; ++i) {
            if (i < F->logged) {
                const Logged& got = F->log[static_cast<std::size_t>(i)];
                std::printf("  made %s", got.name);
                for (int k = 0; k < got.count; ++k)
                    print_arg(got.args[static_cast<std::size_t>(k)]);
                std::printf("\n");
            }
            if (i < F->expected_n) {
                const Expected& want = F->expected[static_cast<std::size_t>(i)];
                std::printf("  want %s", want.name);
                for (int k = 0; k < want.count; ++k)
                    print_arg(want.args[static_cast<std::size_t>(k)]);
                std::printf("\n");
            }
        }
    }
    return ok;
}

[[nodiscard]] Image capture(const Fixture& fx) {
    Image image;
    const auto* game = reinterpret_cast<const uint8_t*>(fx.game.get());
    image.bytes[c_game].assign(game, game + sizeof(KingdomsGame));
    const auto* units = reinterpret_cast<const uint8_t*>(fx.units.data());
    image.bytes[c_units].assign(units, units + sizeof(fx.units));
    auto& machines = image.bytes[c_machines];
    machines.assign(static_cast<std::size_t>(k_unit_count * k_machine_size), 0);
    for (std::size_t i = 0; i < fx.machines.size(); ++i) {
        const auto radius = fx.machines[i].ring_radius;
        const auto sequence = fx.machines[i].ring.sequence;
        std::memcpy(&machines[i * k_machine_size + 0x188], &radius, 4);
        std::memcpy(&machines[i * k_machine_size + 0x194], &sequence, 4);
    }
    const auto* out = reinterpret_cast<const uint8_t*>(fx.out.data());
    image.bytes[c_out].assign(out, out + sizeof(fx.out));
    return image;
}

[[nodiscard]] std::vector<Diff> differences(const Image& before, const Image& after) {
    std::vector<Diff> out;
    for (int8_t b : {c_game, c_units, c_machines, c_out}) {
        const auto& was = before.bytes[static_cast<std::size_t>(b)];
        const auto& now = after.bytes[static_cast<std::size_t>(b)];
        for (std::size_t i = 0; i < was.size() && i < now.size(); ++i)
            if (was[i] != now[i])
                out.push_back({b, static_cast<int64_t>(i), now[i]});
    }
    std::sort(out.begin(), out.end());
    return out;
}

template <class Change>
[[nodiscard]] bool changes_match(
    const char* label,
    const char* name,
    const BufferIds& ids,
    const Change* rows,
    uint32_t first,
    uint32_t count,
    const Image& before,
    const Image& after,
    bool footprint = false,
    bool queue = false
) {
    std::vector<Diff> want;
    for (uint32_t i = first; i < first + count; ++i) {
        const int8_t buffer = common_of(ids, rows[i].buffer);
        if (buffer == c_game || buffer == c_units || buffer == c_machines || buffer == c_out)
            want.push_back({buffer, static_cast<int64_t>(rows[i].offset), rows[i].value});
    }
    std::sort(want.begin(), want.end());
    std::vector<Diff> got = differences(before, after);
    if (footprint) {
        // The build footprint writes the drag rectangle and the placement bit; the program's stub wrote nothing.
        got.erase(
            std::remove_if(
                got.begin(),
                got.end(),
                [](const Diff& d) {
                    return d.buffer == c_game && ((d.offset >= 0x175fc && d.offset < 0x17614) ||
                                                  (d.offset >= 0x17633 && d.offset < 0x17637));
                }
            ),
            got.end()
        );
    }
    if (queue) {
        // The order queue links each new order into the unit lists the program's stub left alone.
        got.erase(
            std::remove_if(
                got.begin(),
                got.end(),
                [](const Diff& d) {
                    const int64_t at = d.offset % k_stride;
                    return d.buffer == c_units &&
                           ((at >= 0x60 && at < 0x68) || (at >= 0xc4 && at < 0xc8));
                }
            ),
            got.end()
        );
    }
    const bool ok = got == want;
    if (!ok) {
        std::printf(
            "changed bytes differ in %s, case %s: made %zu, recorded %zu\n",
            label,
            name,
            got.size(),
            want.size()
        );
        for (const Diff& d : got)
            std::printf(
                "  made   (%d,%lld)=%02x\n", d.buffer, static_cast<long long>(d.offset), d.value
            );
        for (const Diff& d : want)
            std::printf(
                "  wanted (%d,%lld)=%02x\n", d.buffer, static_cast<long long>(d.offset), d.value
            );
    }
    return ok;
}

/// The program's stubs wrote nothing; the engine's own queue links each new order into the unit lists.
[[nodiscard]] bool
nothing_else_changed(const char* label, const char* name, const Image& before, const Image& after) {
    std::vector<Diff> got = differences(before, after);
    got.erase(
        std::remove_if(
            got.begin(),
            got.end(),
            [](const Diff& d) {
                const int64_t at = d.offset % k_stride;
                return d.buffer == c_units &&
                       ((at >= 0x60 && at < 0x68) || (at >= 0xc4 && at < 0xc8));
            }
        ),
        got.end()
    );
    if (!got.empty()) {
        std::printf("unexpected changes in %s, case %s: %zu bytes\n", label, name, got.size());
        for (const Diff& d : got)
            std::printf(
                "  made   (%d,%lld)=%02x\n", d.buffer, static_cast<long long>(d.offset), d.value
            );
    }
    return got.empty();
}

template <class Case>
void load_case(Fixture& fx, const BufferIds& ids, const Case& c) {
    fx.ids = ids;
    KingdomsGame& game = *fx.game;
    const auto tok = [&](const auto& ref) { return token_of(arg_of(ids, ref)); };
    game.unit_array_begin = k_base;
    game.unit_array_end = k_base + (k_unit_count - 1) * k_stride;
    if constexpr (requires { c.game_local_seat; }) {
        game.local_seat = c.game_local_seat;
    }
    if constexpr (requires { c.game_view_x; }) {
        game.view_x = c.game_view_x;
    }
    if constexpr (requires { c.game_view_y; }) {
        game.view_y = c.game_view_y;
    }
    if constexpr (requires { c.game_hot_index; }) {
        game.hot_index = c.game_hot_index;
    }
    if constexpr (requires { c.game_plot_count; }) {
        game.plot_count = c.game_plot_count;
    }
    if constexpr (requires { c.game_mouse_x; }) {
        game.mouse_x = c.game_mouse_x;
    }
    if constexpr (requires { c.game_mouse_y; }) {
        game.mouse_y = c.game_mouse_y;
    }
    if constexpr (requires { c.game_drag_x0; }) {
        game.drag_x0 = static_cast<int32_t>(c.game_drag_x0);
    }
    if constexpr (requires { c.game_drag_y0; }) {
        game.drag_y0 = static_cast<int32_t>(c.game_drag_y0);
    }
    if constexpr (requires { c.game_drag_z0; }) {
        game.drag_z0 = static_cast<int32_t>(c.game_drag_z0);
    }
    if constexpr (requires { c.game_drag_x1; }) {
        game.drag_x1 = static_cast<int32_t>(c.game_drag_x1);
    }
    if constexpr (requires { c.game_drag_y1; }) {
        game.drag_y1 = static_cast<int32_t>(c.game_drag_y1);
    }
    if constexpr (requires { c.game_drag_z1; }) {
        game.drag_z1 = static_cast<int32_t>(c.game_drag_z1);
    }
    if constexpr (requires { c.game_point_x; }) {
        game.point_x = static_cast<int32_t>(c.game_point_x);
    }
    if constexpr (requires { c.game_point_y; }) {
        game.point_y = static_cast<int32_t>(c.game_point_y);
    }
    if constexpr (requires { c.game_point_z; }) {
        game.point_z = static_cast<int32_t>(c.game_point_z);
    }
    if constexpr (requires { c.game_hover; }) {
        game.hover_unit = c.game_hover;
    }
    if constexpr (requires { c.game_mode; }) {
        game.order_mode = c.game_mode;
    }
    if constexpr (requires { c.game_flags; }) {
        game.command_flags = c.game_flags;
    }
    if constexpr (requires { c.game_rect_left; }) {
        fx.rect.left = c.game_rect_left;
    }
    if constexpr (requires { c.game_rect_top; }) {
        fx.rect.top = c.game_rect_top;
    }
    if constexpr (requires { c.game_rect_right; }) {
        fx.rect.right = c.game_rect_right;
    }
    if constexpr (requires { c.game_rect_bottom; }) {
        fx.rect.bottom = c.game_rect_bottom;
    }
    if constexpr (requires { c.game_begin; }) {
        game.unit_array_begin = tok(c.game_begin);
    }
    if constexpr (requires { c.game_end; }) {
        game.unit_array_end = tok(c.game_end);
    }
    if constexpr (requires { c.game_hot_ids; }) {
        game.hot_ids = c.game_hot_ids.buffer < 0 ? 0u : 1u;
    }
    if constexpr (requires { c.game_s0_begin; }) {
        game.players[0].units_begin = tok(c.game_s0_begin);
    }
    if constexpr (requires { c.game_s0_end; }) {
        game.players[0].units_end = tok(c.game_s0_end);
    }
    if constexpr (requires { c.game_s0_index; }) {
        game.players[0].index = c.game_s0_index;
    }
    if constexpr (requires { c.game_s0_allied; }) {
        for (int k = 0; k < 3; ++k)
            game.players[0].allied[k] = c.game_s0_allied[k];
    }
    if constexpr (requires { c.game_s1_first; }) {
        game.players[1].occupied = c.game_s1_first;
    }
    if constexpr (requires { c.game_s1_network; }) {
        game.players[1].directplay_id = c.game_s1_network;
    }
    if constexpr (requires { c.game_s1_begin; }) {
        game.players[1].units_begin = tok(c.game_s1_begin);
    }
    if constexpr (requires { c.game_s1_end; }) {
        game.players[1].units_end = tok(c.game_s1_end);
    }
    if constexpr (requires { c.game_s1_status; }) {
        game.players[1].status = c.game_s1_status;
    }
    if constexpr (requires { c.game_s1_index; }) {
        game.players[1].index = c.game_s1_index;
    }
    if constexpr (requires { c.game_s1_allied; }) {
        for (int k = 0; k < 3; ++k)
            game.players[1].allied[k] = c.game_s1_allied[k];
    }
    if constexpr (requires { c.game_s2_begin; }) {
        game.players[2].units_begin = tok(c.game_s2_begin);
    }
    if constexpr (requires { c.game_s2_end; }) {
        game.players[2].units_end = tok(c.game_s2_end);
    }
    if constexpr (requires { c.game_s2_index; }) {
        game.players[2].index = c.game_s2_index;
    }
    if constexpr (requires { c.game_s2_allied; }) {
        for (int k = 0; k < 3; ++k)
            game.players[2].allied[k] = c.game_s2_allied[k];
    }
    fx.units[0].slot_index = 0;
    if constexpr (requires { c.units_u0_flags; }) {
        fx.units[0].flags = c.units_u0_flags;
    }
    if constexpr (requires { c.units_u0_slot; }) {
        fx.units[0].slot_index = c.units_u0_slot;
    }
    if constexpr (requires { c.units_u0_activity; }) {
        fx.units[0].activity = c.units_u0_activity;
    }
    if constexpr (requires { c.units_u0_script; }) {
        fx.units[0].script = c.units_u0_script;
    }
    if constexpr (requires { c.units_u0_pos_x; }) {
        fx.units[0].pos_x = static_cast<int32_t>(c.units_u0_pos_x);
    }
    if constexpr (requires { c.units_u0_pos_y; }) {
        fx.units[0].pos_y = static_cast<int32_t>(c.units_u0_pos_y);
    }
    if constexpr (requires { c.units_u0_pos_z; }) {
        fx.units[0].pos_z = static_cast<int32_t>(c.units_u0_pos_z);
    }
    if constexpr (requires { c.units_u0_carrier; }) {
        fx.units[0].carrier = tok(c.units_u0_carrier);
    }
    if constexpr (requires { c.units_u0_def; }) {
        fx.units[0].def = static_cast<oa_ref32>(arg_of(ids, c.units_u0_def).offset / 0x400);
    }
    if constexpr (requires { c.units_u0_machine; }) {
        fx.units[0].script_machine =
            static_cast<oa_ref32>(arg_of(ids, c.units_u0_machine).offset / k_machine_size);
    }
    if constexpr (requires { c.units_u0_seat; }) {
        fx.units[0].seat =
            k_seat_token +
            static_cast<oa_ref32>((arg_of(ids, c.units_u0_seat).offset - k_seats_at) / k_seat_size);
    }
    if constexpr (requires { c.units_u0_node_list; }) {
        fx.units[0].node_list =
            static_cast<oa_ref32>(arg_of(ids, c.units_u0_node_list).offset / 0x80);
    }
    fx.units[1].slot_index = 1;
    if constexpr (requires { c.units_u1_flags; }) {
        fx.units[1].flags = c.units_u1_flags;
    }
    if constexpr (requires { c.units_u1_slot; }) {
        fx.units[1].slot_index = c.units_u1_slot;
    }
    if constexpr (requires { c.units_u1_pos_x; }) {
        fx.units[1].pos_x = static_cast<int32_t>(c.units_u1_pos_x);
    }
    if constexpr (requires { c.units_u1_pos_y; }) {
        fx.units[1].pos_y = static_cast<int32_t>(c.units_u1_pos_y);
    }
    if constexpr (requires { c.units_u1_pos_z; }) {
        fx.units[1].pos_z = static_cast<int32_t>(c.units_u1_pos_z);
    }
    if constexpr (requires { c.units_u1_carrier; }) {
        fx.units[1].carrier = tok(c.units_u1_carrier);
    }
    if constexpr (requires { c.units_u1_def; }) {
        fx.units[1].def = static_cast<oa_ref32>(arg_of(ids, c.units_u1_def).offset / 0x400);
    }
    if constexpr (requires { c.units_u1_machine; }) {
        fx.units[1].script_machine =
            static_cast<oa_ref32>(arg_of(ids, c.units_u1_machine).offset / k_machine_size);
    }
    if constexpr (requires { c.units_u1_seat; }) {
        fx.units[1].seat =
            k_seat_token +
            static_cast<oa_ref32>((arg_of(ids, c.units_u1_seat).offset - k_seats_at) / k_seat_size);
    }
    if constexpr (requires { c.units_u1_node_list; }) {
        fx.units[1].node_list =
            static_cast<oa_ref32>(arg_of(ids, c.units_u1_node_list).offset / 0x80);
    }
    fx.units[2].slot_index = 2;
    if constexpr (requires { c.units_u2_flags; }) {
        fx.units[2].flags = c.units_u2_flags;
    }
    if constexpr (requires { c.units_u2_slot; }) {
        fx.units[2].slot_index = c.units_u2_slot;
    }
    if constexpr (requires { c.units_u2_pos_x; }) {
        fx.units[2].pos_x = static_cast<int32_t>(c.units_u2_pos_x);
    }
    if constexpr (requires { c.units_u2_pos_y; }) {
        fx.units[2].pos_y = static_cast<int32_t>(c.units_u2_pos_y);
    }
    if constexpr (requires { c.units_u2_pos_z; }) {
        fx.units[2].pos_z = static_cast<int32_t>(c.units_u2_pos_z);
    }
    if constexpr (requires { c.units_u2_carrier; }) {
        fx.units[2].carrier = tok(c.units_u2_carrier);
    }
    if constexpr (requires { c.units_u2_def; }) {
        fx.units[2].def = static_cast<oa_ref32>(arg_of(ids, c.units_u2_def).offset / 0x400);
    }
    if constexpr (requires { c.units_u2_machine; }) {
        fx.units[2].script_machine =
            static_cast<oa_ref32>(arg_of(ids, c.units_u2_machine).offset / k_machine_size);
    }
    if constexpr (requires { c.units_u2_seat; }) {
        fx.units[2].seat =
            k_seat_token +
            static_cast<oa_ref32>((arg_of(ids, c.units_u2_seat).offset - k_seats_at) / k_seat_size);
    }
    if constexpr (requires { c.units_u2_node_list; }) {
        fx.units[2].node_list =
            static_cast<oa_ref32>(arg_of(ids, c.units_u2_node_list).offset / 0x80);
    }
    fx.units[3].slot_index = 3;
    if constexpr (requires { c.units_u3_flags; }) {
        fx.units[3].flags = c.units_u3_flags;
    }
    if constexpr (requires { c.units_u3_slot; }) {
        fx.units[3].slot_index = c.units_u3_slot;
    }
    if constexpr (requires { c.units_u3_pos_x; }) {
        fx.units[3].pos_x = static_cast<int32_t>(c.units_u3_pos_x);
    }
    if constexpr (requires { c.units_u3_pos_y; }) {
        fx.units[3].pos_y = static_cast<int32_t>(c.units_u3_pos_y);
    }
    if constexpr (requires { c.units_u3_pos_z; }) {
        fx.units[3].pos_z = static_cast<int32_t>(c.units_u3_pos_z);
    }
    if constexpr (requires { c.units_u3_carrier; }) {
        fx.units[3].carrier = tok(c.units_u3_carrier);
    }
    if constexpr (requires { c.units_u3_def; }) {
        fx.units[3].def = static_cast<oa_ref32>(arg_of(ids, c.units_u3_def).offset / 0x400);
    }
    if constexpr (requires { c.units_u3_machine; }) {
        fx.units[3].script_machine =
            static_cast<oa_ref32>(arg_of(ids, c.units_u3_machine).offset / k_machine_size);
    }
    if constexpr (requires { c.units_u3_seat; }) {
        fx.units[3].seat =
            k_seat_token +
            static_cast<oa_ref32>((arg_of(ids, c.units_u3_seat).offset - k_seats_at) / k_seat_size);
    }
    if constexpr (requires { c.units_u3_node_list; }) {
        fx.units[3].node_list =
            static_cast<oa_ref32>(arg_of(ids, c.units_u3_node_list).offset / 0x80);
    }
    if constexpr (requires { c.defs_d0_cap; }) {
        fx.defs[0].capability_flags = c.defs_d0_cap;
    }
    if constexpr (requires { c.defs_d0_trait; }) {
        fx.defs[0].trait_flags = c.defs_d0_trait;
    }
    if constexpr (requires { c.defs_d0_build; }) {
        fx.defs[0].build_list_b = c.defs_d0_build;
    }
    if constexpr (requires { c.defs_d0_ext_x; }) {
        fx.defs[0].extent_width_x = c.defs_d0_ext_x;
    }
    if constexpr (requires { c.defs_d0_ext_y; }) {
        fx.defs[0].extent_width_y = c.defs_d0_ext_y;
    }
    if constexpr (requires { c.defs_d0_ext_z; }) {
        fx.defs[0].extent_width_z = c.defs_d0_ext_z;
    }
    if constexpr (requires { c.defs_d1_cap; }) {
        fx.defs[1].capability_flags = c.defs_d1_cap;
    }
    if constexpr (requires { c.defs_d1_trait; }) {
        fx.defs[1].trait_flags = c.defs_d1_trait;
    }
    if constexpr (requires { c.defs_d1_build; }) {
        fx.defs[1].build_list_b = c.defs_d1_build;
    }
    if constexpr (requires { c.defs_d1_ext_x; }) {
        fx.defs[1].extent_width_x = c.defs_d1_ext_x;
    }
    if constexpr (requires { c.defs_d1_ext_y; }) {
        fx.defs[1].extent_width_y = c.defs_d1_ext_y;
    }
    if constexpr (requires { c.defs_d1_ext_z; }) {
        fx.defs[1].extent_width_z = c.defs_d1_ext_z;
    }
    if constexpr (requires { c.defs_d2_cap; }) {
        fx.defs[2].capability_flags = c.defs_d2_cap;
    }
    if constexpr (requires { c.defs_d2_trait; }) {
        fx.defs[2].trait_flags = c.defs_d2_trait;
    }
    if constexpr (requires { c.defs_d2_build; }) {
        fx.defs[2].build_list_b = c.defs_d2_build;
    }
    if constexpr (requires { c.defs_d2_ext_x; }) {
        fx.defs[2].extent_width_x = c.defs_d2_ext_x;
    }
    if constexpr (requires { c.defs_d2_ext_y; }) {
        fx.defs[2].extent_width_y = c.defs_d2_ext_y;
    }
    if constexpr (requires { c.defs_d2_ext_z; }) {
        fx.defs[2].extent_width_z = c.defs_d2_ext_z;
    }
    if constexpr (requires { c.defs_d3_cap; }) {
        fx.defs[3].capability_flags = c.defs_d3_cap;
    }
    if constexpr (requires { c.defs_d3_trait; }) {
        fx.defs[3].trait_flags = c.defs_d3_trait;
    }
    if constexpr (requires { c.defs_d3_build; }) {
        fx.defs[3].build_list_b = c.defs_d3_build;
    }
    if constexpr (requires { c.defs_d3_ext_x; }) {
        fx.defs[3].extent_width_x = c.defs_d3_ext_x;
    }
    if constexpr (requires { c.defs_d3_ext_y; }) {
        fx.defs[3].extent_width_y = c.defs_d3_ext_y;
    }
    if constexpr (requires { c.defs_d3_ext_z; }) {
        fx.defs[3].extent_width_z = c.defs_d3_ext_z;
    }
    if constexpr (requires { c.machines_m0_first; }) {
        fx.machines[0].ring_radius = static_cast<int32_t>(c.machines_m0_first);
    }
    if constexpr (requires { c.machines_m0_second; }) {
        fx.machines[0].ring.sequence = c.machines_m0_second;
    }
    if constexpr (requires { c.machines_m1_first; }) {
        fx.machines[1].ring_radius = static_cast<int32_t>(c.machines_m1_first);
    }
    if constexpr (requires { c.machines_m1_second; }) {
        fx.machines[1].ring.sequence = c.machines_m1_second;
    }
    if constexpr (requires { c.machines_m2_first; }) {
        fx.machines[2].ring_radius = static_cast<int32_t>(c.machines_m2_first);
    }
    if constexpr (requires { c.machines_m2_second; }) {
        fx.machines[2].ring.sequence = c.machines_m2_second;
    }
    if constexpr (requires { c.machines_m3_first; }) {
        fx.machines[3].ring_radius = static_cast<int32_t>(c.machines_m3_first);
    }
    if constexpr (requires { c.machines_m3_second; }) {
        fx.machines[3].ring.sequence = c.machines_m3_second;
    }
    if constexpr (requires { c.hot_h0; }) {
        fx.hot[0] = c.hot_h0;
    }
    if constexpr (requires { c.hot_h1; }) {
        fx.hot[1] = c.hot_h1;
    }
    if constexpr (requires { c.hot_h2; }) {
        fx.hot[2] = c.hot_h2;
    }
    if constexpr (requires { c.hot_h3; }) {
        fx.hot[3] = c.hot_h3;
    }
    if constexpr (requires { c.hot_h4; }) {
        fx.hot[4] = c.hot_h4;
    }
    if constexpr (requires { c.hot_h5; }) {
        fx.hot[5] = c.hot_h5;
    }
    if constexpr (requires { c.hot_h6; }) {
        fx.hot[6] = c.hot_h6;
    }
    if constexpr (requires { c.hot_h7; }) {
        fx.hot[7] = c.hot_h7;
    }
    if constexpr (requires { c.plots_p0_id; }) {
        fx.plots[0].id = c.plots_p0_id;
    }
    if constexpr (requires { c.plots_p0_x; }) {
        fx.plots[0].x = c.plots_p0_x;
    }
    if constexpr (requires { c.plots_p0_z; }) {
        fx.plots[0].z = c.plots_p0_z;
    }
    if constexpr (requires { c.plots_p1_id; }) {
        fx.plots[1].id = c.plots_p1_id;
    }
    if constexpr (requires { c.plots_p1_x; }) {
        fx.plots[1].x = c.plots_p1_x;
    }
    if constexpr (requires { c.plots_p1_z; }) {
        fx.plots[1].z = c.plots_p1_z;
    }
    if constexpr (requires { c.plots_p2_id; }) {
        fx.plots[2].id = c.plots_p2_id;
    }
    if constexpr (requires { c.plots_p2_x; }) {
        fx.plots[2].x = c.plots_p2_x;
    }
    if constexpr (requires { c.plots_p2_z; }) {
        fx.plots[2].z = c.plots_p2_z;
    }
    if constexpr (requires { c.plots_p3_id; }) {
        fx.plots[3].id = c.plots_p3_id;
    }
    if constexpr (requires { c.plots_p3_x; }) {
        fx.plots[3].x = c.plots_p3_x;
    }
    if constexpr (requires { c.plots_p3_z; }) {
        fx.plots[3].z = c.plots_p3_z;
    }
    if constexpr (requires { c.plots_p4_id; }) {
        fx.plots[4].id = c.plots_p4_id;
    }
    if constexpr (requires { c.plots_p4_x; }) {
        fx.plots[4].x = c.plots_p4_x;
    }
    if constexpr (requires { c.plots_p4_z; }) {
        fx.plots[4].z = c.plots_p4_z;
    }
    if constexpr (requires { c.plots_p5_id; }) {
        fx.plots[5].id = c.plots_p5_id;
    }
    if constexpr (requires { c.plots_p5_x; }) {
        fx.plots[5].x = c.plots_p5_x;
    }
    if constexpr (requires { c.plots_p5_z; }) {
        fx.plots[5].z = c.plots_p5_z;
    }
    if constexpr (requires { c.cursor_obj_mode; }) {
        fx.cursor.expanded = c.cursor_obj_mode;
    }
    if constexpr (requires { c.scripts_k0_code; }) {
        fx.scripts[0].code = c.scripts_k0_code;
    }
    if constexpr (requires { c.scripts_k0_marks; }) {
        fx.scripts[0].marks = c.scripts_k0_marks;
    }
    if constexpr (requires { c.scripts_k1_code; }) {
        fx.scripts[1].code = c.scripts_k1_code;
    }
    if constexpr (requires { c.scripts_k1_marks; }) {
        fx.scripts[1].marks = c.scripts_k1_marks;
    }
    if constexpr (requires { c.scripts_k2_code; }) {
        fx.scripts[2].code = c.scripts_k2_code;
    }
    if constexpr (requires { c.scripts_k2_marks; }) {
        fx.scripts[2].marks = c.scripts_k2_marks;
    }
    if constexpr (requires { c.scripts_k3_code; }) {
        fx.scripts[3].code = c.scripts_k3_code;
    }
    if constexpr (requires { c.scripts_k3_marks; }) {
        fx.scripts[3].marks = c.scripts_k3_marks;
    }
    if constexpr (requires { c.scripts_k4_code; }) {
        fx.scripts[4].code = c.scripts_k4_code;
    }
    if constexpr (requires { c.scripts_k4_marks; }) {
        fx.scripts[4].marks = c.scripts_k4_marks;
    }
    if constexpr (requires { c.scripts_k5_code; }) {
        fx.scripts[5].code = c.scripts_k5_code;
    }
    if constexpr (requires { c.scripts_k5_marks; }) {
        fx.scripts[5].marks = c.scripts_k5_marks;
    }
    if constexpr (requires { c.scripts_k6_code; }) {
        fx.scripts[6].code = c.scripts_k6_code;
    }
    if constexpr (requires { c.scripts_k6_marks; }) {
        fx.scripts[6].marks = c.scripts_k6_marks;
    }
    if constexpr (requires { c.scripts_k7_code; }) {
        fx.scripts[7].code = c.scripts_k7_code;
    }
    if constexpr (requires { c.scripts_k7_marks; }) {
        fx.scripts[7].marks = c.scripts_k7_marks;
    }
    if constexpr (requires { c.scripts_k8_code; }) {
        fx.scripts[8].code = c.scripts_k8_code;
    }
    if constexpr (requires { c.scripts_k8_marks; }) {
        fx.scripts[8].marks = c.scripts_k8_marks;
    }
    if constexpr (requires { c.scripts_k9_code; }) {
        fx.scripts[9].code = c.scripts_k9_code;
    }
    if constexpr (requires { c.scripts_k9_marks; }) {
        fx.scripts[9].marks = c.scripts_k9_marks;
    }
    if constexpr (requires { c.scripts_k10_code; }) {
        fx.scripts[10].code = c.scripts_k10_code;
    }
    if constexpr (requires { c.scripts_k10_marks; }) {
        fx.scripts[10].marks = c.scripts_k10_marks;
    }
    if constexpr (requires { c.scripts_k11_code; }) {
        fx.scripts[11].code = c.scripts_k11_code;
    }
    if constexpr (requires { c.scripts_k11_marks; }) {
        fx.scripts[11].marks = c.scripts_k11_marks;
    }
    if constexpr (requires { c.scripts_k12_code; }) {
        fx.scripts[12].code = c.scripts_k12_code;
    }
    if constexpr (requires { c.scripts_k12_marks; }) {
        fx.scripts[12].marks = c.scripts_k12_marks;
    }
    if constexpr (requires { c.scripts_k13_code; }) {
        fx.scripts[13].code = c.scripts_k13_code;
    }
    if constexpr (requires { c.scripts_k13_marks; }) {
        fx.scripts[13].marks = c.scripts_k13_marks;
    }
    if constexpr (requires { c.scripts_k14_code; }) {
        fx.scripts[14].code = c.scripts_k14_code;
    }
    if constexpr (requires { c.scripts_k14_marks; }) {
        fx.scripts[14].marks = c.scripts_k14_marks;
    }
    if constexpr (requires { c.scripts_k15_code; }) {
        fx.scripts[15].code = c.scripts_k15_code;
    }
    if constexpr (requires { c.scripts_k15_marks; }) {
        fx.scripts[15].marks = c.scripts_k15_marks;
    }
    if constexpr (requires { c.scripts_k16_code; }) {
        fx.scripts[16].code = c.scripts_k16_code;
    }
    if constexpr (requires { c.scripts_k16_marks; }) {
        fx.scripts[16].marks = c.scripts_k16_marks;
    }
    if constexpr (requires { c.scripts_k17_code; }) {
        fx.scripts[17].code = c.scripts_k17_code;
    }
    if constexpr (requires { c.scripts_k17_marks; }) {
        fx.scripts[17].marks = c.scripts_k17_marks;
    }
    if constexpr (requires { c.scripts_k18_code; }) {
        fx.scripts[18].code = c.scripts_k18_code;
    }
    if constexpr (requires { c.scripts_k18_marks; }) {
        fx.scripts[18].marks = c.scripts_k18_marks;
    }
    if constexpr (requires { c.scripts_k19_code; }) {
        fx.scripts[19].code = c.scripts_k19_code;
    }
    if constexpr (requires { c.scripts_k19_marks; }) {
        fx.scripts[19].marks = c.scripts_k19_marks;
    }
    if constexpr (requires { c.scripts_k20_code; }) {
        fx.scripts[20].code = c.scripts_k20_code;
    }
    if constexpr (requires { c.scripts_k20_marks; }) {
        fx.scripts[20].marks = c.scripts_k20_marks;
    }
    if constexpr (requires { c.scripts_k21_code; }) {
        fx.scripts[21].code = c.scripts_k21_code;
    }
    if constexpr (requires { c.scripts_k21_marks; }) {
        fx.scripts[21].marks = c.scripts_k21_marks;
    }
    if constexpr (requires { c.scripts_k22_code; }) {
        fx.scripts[22].code = c.scripts_k22_code;
    }
    if constexpr (requires { c.scripts_k22_marks; }) {
        fx.scripts[22].marks = c.scripts_k22_marks;
    }
    if constexpr (requires { c.scripts_k23_code; }) {
        fx.scripts[23].code = c.scripts_k23_code;
    }
    if constexpr (requires { c.scripts_k23_marks; }) {
        fx.scripts[23].marks = c.scripts_k23_marks;
    }
    if constexpr (requires { c.nodes_n0_kind; }) {
        fx.orders[0].kind = c.nodes_n0_kind;
    }
    if constexpr (requires { c.nodes_n0_extra; }) {
        fx.orders[0].extra = c.nodes_n0_extra;
    }
    if constexpr (requires { c.nodes_n0_next; }) {
        fx.orders[0].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n0_next).offset / 0x80);
    }
    if constexpr (requires { c.nodes_n1_kind; }) {
        fx.orders[1].kind = c.nodes_n1_kind;
    }
    if constexpr (requires { c.nodes_n1_extra; }) {
        fx.orders[1].extra = c.nodes_n1_extra;
    }
    if constexpr (requires { c.nodes_n1_next; }) {
        fx.orders[1].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n1_next).offset / 0x80);
    }
    if constexpr (requires { c.nodes_n2_kind; }) {
        fx.orders[2].kind = c.nodes_n2_kind;
    }
    if constexpr (requires { c.nodes_n2_extra; }) {
        fx.orders[2].extra = c.nodes_n2_extra;
    }
    if constexpr (requires { c.nodes_n2_next; }) {
        fx.orders[2].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n2_next).offset / 0x80);
    }
    if constexpr (requires { c.nodes_n3_kind; }) {
        fx.orders[3].kind = c.nodes_n3_kind;
    }
    if constexpr (requires { c.nodes_n3_extra; }) {
        fx.orders[3].extra = c.nodes_n3_extra;
    }
    if constexpr (requires { c.nodes_n3_next; }) {
        fx.orders[3].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n3_next).offset / 0x80);
    }
    if constexpr (requires { c.nodes_n4_kind; }) {
        fx.orders[4].kind = c.nodes_n4_kind;
    }
    if constexpr (requires { c.nodes_n4_extra; }) {
        fx.orders[4].extra = c.nodes_n4_extra;
    }
    if constexpr (requires { c.nodes_n4_next; }) {
        fx.orders[4].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n4_next).offset / 0x80);
    }
    if constexpr (requires { c.nodes_n5_kind; }) {
        fx.orders[5].kind = c.nodes_n5_kind;
    }
    if constexpr (requires { c.nodes_n5_extra; }) {
        fx.orders[5].extra = c.nodes_n5_extra;
    }
    if constexpr (requires { c.nodes_n5_next; }) {
        fx.orders[5].next = static_cast<uint32_t>(arg_of(ids, c.nodes_n5_next).offset / 0x80);
    }
    if constexpr (requires { c.gesture_flags; }) {
        fx.gesture.flags = c.gesture_flags;
    }
    if constexpr (requires { c.target_x; }) {
        fx.target[0] = static_cast<int32_t>(c.target_x);
    }
    if constexpr (requires { c.target_y; }) {
        fx.target[1] = static_cast<int32_t>(c.target_y);
    }
    if constexpr (requires { c.target_z; }) {
        fx.target[2] = static_cast<int32_t>(c.target_z);
    }
    if constexpr (requires { c.point_x; }) {
        fx.point[0] = c.point_x;
    }
    if constexpr (requires { c.point_y; }) {
        fx.point[1] = c.point_y;
    }
    if constexpr (requires { c.cursor_buffer_target; }) {
        fx.cursor_unit =
            c.cursor_buffer_target.buffer < 0
                ? nullptr
                : &fx.units[static_cast<std::size_t>(c.cursor_buffer_target.offset / k_stride)];
    }
}

// ---------------------------------------------------------------------------------------- fakes

void on_start(void*, oa_ref32 script, const char* name, int32_t zero, int32_t one) {
    note("start", {number(script), {k_image, 0}, number(zero), number(one)});
    if (F->started_n < 8)
        F->started[F->started_n++] = name;
}

void on_walk(void*, KingdomsUnit& unit, int32_t code) {
    note("walk", {where(&unit), number(code)});
}

void on_send(void*, uint32_t destination, const ActivityNotice& notice) {
    note("send", {number(destination), {k_stack, 0}, number(sizeof(ActivityNotice))});
    F->notice = notice;
    ++F->notices;
}

KingdomsPlayer* on_player(void*, oa_ref32 ref) {
    if (ref < k_seat_token || ref >= k_seat_token + 11)
        return nullptr;
    return &F->game->players[ref - k_seat_token];
}

KingdomsUnit* on_hover(void*, KingdomsGame&) {
    note("hover", {});
    return unit_of(take("hover"));
}

int32_t on_sight(void*, const KingdomsPlayer* player, KingdomsUnit* unit) {
    note("sight", {where(player), where(unit)});
    return static_cast<int32_t>(take("sight").offset);
}

uint32_t on_battle(void*) {
    note("battle", {});
    return static_cast<uint32_t>(take("battle").offset);
}

void on_mark(
    void*, KingdomsUnit* unit, uint32_t mask, KingdomsUnit** cursor, int32_t a, int32_t b
) {
    note("mark", {where(unit), number(mask), where(cursor), number(a), number(b)});
    if (F->cursor_moves != nullptr)
        F->cursor_unit = F->cursor_moves;
}

const CursorObject* on_cursor_object(void*) {
    note("cursor", {});
    return &F->cursor;
}

int32_t on_inside(void*, const CursorObject& object, int32_t x, int32_t y) {
    note("inside", {where(&object), number(x), number(y)});
    return static_cast<int32_t>(take("inside").offset);
}

int32_t on_hits(void*, KingdomsUnit* unit, const int32_t* mouse) {
    note("hits", {where(unit), where(mouse)});
    return static_cast<int32_t>(take("hits").offset);
}

int32_t on_held(void*, KingdomsGame&) {
    note("held", {});
    return static_cast<int32_t>(take("held").offset);
}

int32_t on_result(void*, uint32_t command, int32_t flag) {
    note("result8", {number(command), number(flag)});
    return static_cast<int32_t>(take("result8").offset);
}

void on_show(void*, int32_t value) {
    note("show", {number(value)});
}

uint32_t on_yard(void*, const KingdomsUnitDef&, uint32_t, int32_t, KingdomsPlayer&, int32_t) {
    note("footprint", {});
    return 0;
}

uint8_t on_height(void*, const KingdomsUnitDef&, uint32_t) {
    return 0;
}

void on_script_id(void*, uint8_t* out_id, const char* name) {
    (void)name;
    note("name", {{k_stack, 0}, {k_image, 0}});
    *out_id = F->name_at < F->names.size() ? F->names[F->name_at]
              : F->names.empty()           ? 0
                                           : F->names.back();
    ++F->name_at;
}

uint32_t choice_feature(void*, const oa::kingdoms::sim::map::MapPlot*) {
    return 0;
}

uint8_t choice_index(void*, const char*) {
    const uint8_t id = F->id_at < F->choice_ids.size() ? F->choice_ids[F->id_at] : 0;
    ++F->id_at;
    return id;
}

const KingdomsUnitDef* choice_definition(void*, const KingdomsUnit& unit) {
    return &F->defs[unit.def];
}

KingdomsPlayer* choice_seat(void*, const KingdomsUnit& unit) {
    return on_player(nullptr, unit.seat);
}

const KingdomsWeapon* choice_weapon(void*, oa_ref32) {
    return &F->weapon;
}

const uint32_t* choice_excluded(void*, const KingdomsUnitDef&) {
    return F->no_types.data();
}

uint32_t choice_slot(void*, const KingdomsUnit&) {
    return 0;
}

int32_t choice_engages(void*, const KingdomsWeapon&, const KingdomsUnit&) {
    return 1;
}

uint32_t choice_behavior(void*, oa_ref32) {
    return 0;
}

int32_t choice_no(void*, const KingdomsUnit&, const KingdomsUnit&) {
    return 0;
}

int32_t choice_load(void*, const KingdomsUnit& orderer, const KingdomsUnit&) {
    return (F->defs[orderer.def].capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0 ? 1 : 0;
}

int32_t choice_builders(void*, int32_t) {
    return 1;
}

KingdomsPlayer* queue_player(void*, oa_ref32 seat) {
    return on_player(nullptr, seat);
}

const ScriptKind* queue_script(void*, uint8_t kind) {
    return &F->scripts[kind];
}

uint8_t queue_kind(void*, const char*) {
    return 0xfe;
}

void queue_drop(void*, KingdomsUnit&, int32_t) {
}

void on_sound(void*, int32_t, const char*, int32_t, int32_t) {
    ++F->sounds;
    F->sound_at.push_back(F->queue_store.cursor);
}

void bind(Fixture& fx) {
    F = &fx;
    fx.tables.units = fx.units.data();
    fx.tables.unit_count = k_unit_count;
    fx.tables.definitions = fx.defs.data();
    fx.tables.definition_count = k_def_count;
    fx.tables.plots = fx.plots.data();
    fx.tables.plot_capacity = static_cast<uint32_t>(fx.plots.size());
    fx.tables.hot_ids = fx.hot.data();
    fx.tables.hot_capacity = static_cast<uint32_t>(fx.hot.size());
    fx.tables.machines = fx.machines.data();
    fx.tables.machine_count = k_unit_count;
    fx.tables.command_rect = &fx.rect;
    fx.hooks.start_script = on_start;
    fx.hooks.walk_callbacks = on_walk;
    fx.hooks.send_notice = on_send;
    fx.hooks.player_from_ref = on_player;
    fx.hooks.hover_unit = on_hover;
    fx.hooks.unit_in_sight = on_sight;
    fx.hooks.battle_slot = on_battle;
    fx.hooks.mark_order = on_mark;
    fx.hooks.cursor_object = on_cursor_object;
    fx.hooks.inside_command_rect = on_inside;
    fx.hooks.cursor_hits_unit = on_hits;
    fx.hooks.drag_held = on_held;
    fx.hooks.command_result = on_result;
    fx.hooks.show_command = on_show;
    fx.foot_hooks.yard_test = on_yard;
    fx.foot_hooks.footprint_height = on_height;
    fx.cmd_world.tables = fx.tables;
    fx.hooks.envs.command_world = &fx.cmd_world;
    fx.hooks.envs.command_hooks = &fx.cmd_hooks;
    fx.hooks.envs.footprint_hooks = &fx.foot_hooks;
    fx.game->order_def = 0;
    fx.hooks.script_id = on_script_id;
    fx.choice_hooks.script_index = choice_index;
    fx.choice_hooks.feature_can_resurrect = choice_feature;
    fx.choice_hooks.feature_can_animate = choice_feature;
    fx.choice_hooks.feature_can_reclaim = choice_feature;
    fx.choice_hooks.definition_of = choice_definition;
    fx.choice_hooks.seat_of = choice_seat;
    fx.choice_hooks.weapon_of = choice_weapon;
    fx.choice_hooks.excluded_types = choice_excluded;
    fx.choice_hooks.selected_slot = choice_slot;
    fx.choice_hooks.weapon_engages = choice_engages;
    fx.choice_hooks.behavior_hold = choice_behavior;
    fx.choice_hooks.behavior_stone = choice_behavior;
    fx.choice_hooks.behavior_freeze = choice_behavior;
    fx.choice_hooks.can_help_build = choice_no;
    fx.choice_hooks.can_repair = choice_no;
    fx.choice_hooks.can_load = choice_load;
    fx.choice_hooks.local_builders = choice_builders;
    fx.sound_hooks.play_named_sound = on_sound;
    fx.hooks.envs.choice_hooks = &fx.choice_hooks;
    fx.hooks.envs.choice_view = &fx.choice_view;
    fx.hooks.envs.sound_hooks = &fx.sound_hooks;
    fx.hooks.envs.sound_override = 5;
    fx.hooks.envs.sound_voice = 1;
    fx.hooks.envs.queue = &fx.queue_env;
    fx.tables.nodes = fx.orders.data();
    fx.tables.node_count = static_cast<uint32_t>(fx.orders.size());
    fx.tables.scripts = std::span<const ScriptKind>(fx.scripts);
    fx.queue_store = {
        fx.orders.data(), fx.order_in_use.data(), static_cast<uint32_t>(fx.orders.size()), 5
    };
    for (std::size_t k = 1; k <= 5; ++k)
        fx.order_in_use[k] = 1;
    fx.queue_env.game = fx.game.get();
    fx.queue_env.units = fx.units.data();
    fx.queue_env.unit_count = k_unit_count;
    fx.queue_env.unit_defs = fx.defs.data();
    fx.queue_env.orders = &fx.queue_store;
    fx.queue_env.goals = &fx.goals;
    fx.queue_env.hooks.player_from_ref = queue_player;
    fx.queue_env.hooks.script_at = queue_script;
    fx.queue_env.hooks.kind_for_name = queue_kind;
    fx.queue_env.hooks.drop_marked_orders = queue_drop;
}

template <class Case>
[[nodiscard]] uint32_t unit_index(const BufferIds& ids, const Case& c) {
    return static_cast<uint32_t>(arg_of(ids, c.object).offset / k_stride);
}

[[nodiscard]] bool
list_matches(const char* label, const char* name, const UnitList& list, const Listed& want) {
    bool ok = list.count == want.count;
    for (int i = 0; ok && i < want.count; ++i)
        ok = list.units[i] ==
             &F->units[static_cast<std::size_t>(want.units[static_cast<std::size_t>(i)])];
    if (!ok) {
        std::printf(
            "list differs in %s, case %s: made %d, recorded %d\n",
            label,
            name,
            list.count,
            want.count
        );
        for (int i = 0; i < list.count; ++i)
            std::printf(
                "  made unit %lld\n", static_cast<long long>(list.units[i] - F->units.data())
            );
        for (int i = 0; i < want.count; ++i)
            std::printf("  wanted unit %d\n", want.units[static_cast<std::size_t>(i)]);
    }
    return ok;
}

void run_activity() {
    constexpr BufferIds ids = ids_of({{c_units, activity_units}, {c_game, activity_game}});
    const char* const names[] = {"start", "walk", "send"};
    for (uint32_t index = 0; index < std::size(activity_cases); ++index) {
        const ActivityCase& c = activity_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        expect_calls(ids, activity_calls, c.first_call, c.call_count, names);
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::net_send_unit_activity(
            fx.units[unit_index(ids, c)], c.mask, c.value, fx.hooks
        );
        OA_CHECK(calls_match("activity", c.name));
        OA_CHECK(changes_match(
            "activity",
            c.name,
            ids,
            activity_changes,
            c.first_change,
            c.change_count,
            before,
            capture(fx)
        ));
        const std::size_t wanted = activity_starts[index].size();
        OA_CHECK(static_cast<std::size_t>(fx.started_n) == wanted);
        for (std::size_t k = 0; k < wanted && k < 8; ++k)
            OA_CHECK(std::strcmp(fx.started[k], activity_starts[index][k]) == 0);
        if (fx.notices != 0) {
            OA_CHECK(fx.notice.kind == 0x11);
            OA_CHECK(fx.notice.slot == c.units_u0_slot);
            OA_CHECK(fx.notice.activity == fx.units[0].activity);
        }
    }
}

void run_rectangle() {
    constexpr BufferIds ids = ids_of({{c_game, rectangle_game}, {c_out, rectangle_out}});
    for (const RectangleCase& c : rectangle_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::order_drag_rectangle(
            *fx.game, fx.out[0], fx.out[1], fx.out[2], fx.out[3]
        );
        OA_CHECK(changes_match(
            "rectangle",
            c.name,
            ids,
            rectangle_changes,
            c.first_change,
            c.change_count,
            before,
            capture(fx)
        ));
    }
}

void run_weapon() {
    constexpr BufferIds ids =
        ids_of({{c_game, weapon_game}, {c_units, weapon_units}, {c_defs, weapon_defs}});
    for (const WeaponCase& c : weapon_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        const int32_t got = oa::kingdoms::sim::orders::selection_has_weapon(*fx.game, fx.tables);
        OA_CHECK(got == c.result);
        if (got != c.result)
            std::printf("weapon: case %s made %d, recorded %d\n", c.name, got, c.result);
    }
}

void run_reclaim() {
    constexpr BufferIds ids =
        ids_of({{c_game, reclaim_game}, {c_units, reclaim_units}, {c_defs, reclaim_defs}});
    for (const ReclaimCase& c : reclaim_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        const int32_t got =
            oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(*fx.game, fx.tables);
        OA_CHECK(got == c.result);
        if (got != c.result)
            std::printf("reclaim: case %s made %d, recorded %d\n", c.name, got, c.result);
    }
}

void run_transport() {
    constexpr BufferIds ids =
        ids_of({{c_game, transport_game}, {c_units, transport_units}, {c_defs, transport_defs}});
    for (const TransportCase& c : transport_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        const int32_t got = oa::kingdoms::sim::orders::selection_is_single_transport(
            *fx.game, fx.tables, static_cast<int32_t>(c.skip)
        );
        OA_CHECK(got == c.result);
        if (got != c.result)
            std::printf("transport: case %s made %d, recorded %d\n", c.name, got, c.result);
    }
}

void run_append() {
    constexpr BufferIds ids = ids_of({{c_game, append_game}, {c_units, append_units}});
    const char* const append_names[] = {"alloc", "free"};
    for (uint32_t index = 0; index < std::size(append_cases); ++index) {
        const AppendCase& c = append_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        expect_calls(ids, append_calls, c.first_call, c.call_count, append_names);
        UnitList list{fx.store.data(), 0, static_cast<int32_t>(fx.store.size())};
        oa::kingdoms::sim::orders::append_units_in_drag(
            *fx.game, fx.tables, list, c.left, c.right, c.top, c.bottom
        );
        OA_CHECK(calls_match("append", c.name));
        OA_CHECK(list_matches("append", c.name, list, append_listed[index]));
    }
}

void run_collect() {
    constexpr BufferIds ids = ids_of({{c_game, collect_game}, {c_units, collect_units}});
    const char* const names[] = {"alloc", "free", "sight"};
    for (uint32_t index = 0; index < std::size(collect_cases); ++index) {
        const CollectCase& c = collect_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        expect_calls(ids, collect_calls, c.first_call, c.call_count, names);
        UnitList list{fx.store.data(), 0, static_cast<int32_t>(fx.store.size())};
        oa::kingdoms::sim::orders::sim_collect_units(
            *fx.game, fx.tables, fx.hooks, list, c.left, c.right, c.top, c.bottom
        );
        OA_CHECK(calls_match("collect", c.name));
        OA_CHECK(list_matches("collect", c.name, list, collect_listed[index]));
    }
}

void run_marks() {
    constexpr BufferIds ids = ids_of(
        {{c_game, marks_game},
         {c_units, marks_units},
         {c_defs, marks_defs},
         {c_machines, marks_machines},
         {c_cursor_buf, marks_cursor_buffer}}
    );
    const char* const names[] = {"battle", "hover", "mark"};
    for (uint32_t index = 0; index < std::size(marks_cases); ++index) {
        const MarksCase& c = marks_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        if (marks_moves[index] >= 0)
            fx.cursor_moves = &fx.units[static_cast<std::size_t>(marks_moves[index])];
        expect_calls(ids, marks_calls, c.first_call, c.call_count, names);
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::refresh_selected_order_marks(
            *fx.game, fx.tables, &fx.cursor_unit, fx.hooks
        );
        OA_CHECK(calls_match("marks", c.name));
        OA_CHECK(changes_match(
            "marks", c.name, ids, marks_changes, c.first_change, c.change_count, before, capture(fx)
        ));
    }
}

void run_under_cursor() {
    constexpr BufferIds ids = ids_of(
        {{c_game, under_cursor_game},
         {c_units, under_cursor_units},
         {c_defs, under_cursor_defs},
         {c_hot, under_cursor_hot},
         {c_plots, under_cursor_plots},
         {c_cursor_obj, under_cursor_cursor_obj}}
    );
    const char* const names[] = {"cursor", "inside", "hits"};
    for (const UnderCursorCase& c : under_cursor_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        expect_calls(ids, under_cursor_calls, c.first_call, c.call_count, names);
        const uint16_t got =
            oa::kingdoms::sim::orders::unit_under_cursor(*fx.game, fx.tables, fx.hooks);
        OA_CHECK(calls_match("under_cursor", c.name));
        OA_CHECK(got == c.result);
        if (got != c.result)
            std::printf("under_cursor: case %s made %u, recorded %u\n", c.name, got, c.result);
    }
}

void run_at_point() {
    constexpr BufferIds ids = ids_of(
        {{c_game, at_point_game},
         {c_units, at_point_units},
         {c_defs, at_point_defs},
         {c_hot, at_point_hot},
         {c_plots, at_point_plots},
         {c_cursor_obj, at_point_cursor_obj},
         {c_point, at_point_point}}
    );
    const char* const names[] = {
        "cursor",
        "inside",
        "hits",
        "alloc",
        "free",
        "sight",
        "footprint",
        "show",
        "held",
        "allowed8",
        "result8"
    };
    for (const AtPointCase& c : at_point_cases) {
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        expect_calls(ids, at_point_calls, c.first_call, c.call_count, names);
        UnitList collected{fx.store.data(), 0, static_cast<int32_t>(fx.store.size())};
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::issue_command_at_point(
            *fx.game, fx.tables, fx.point.data(), collected, fx.hooks
        );
        OA_CHECK(calls_match("at_point", c.name));
        OA_CHECK(changes_match(
            "at_point",
            c.name,
            ids,
            at_point_changes,
            c.first_change,
            c.change_count,
            before,
            capture(fx),
            true
        ));
    }
}

/// The program's script choice, order queue and sound are the engine's own routines here; its
/// stubs answered from lists, which this makes the engine's calls answer from too.
void prepare_issue(Fixture& fx, const IssueExtras& extras) {
    fx.names.assign(extras.names.begin(), extras.names.end());
    fx.choice_ids.assign(extras.ids.begin(), extras.ids.end());
    fx.random_state = extras.state;
    fx.crt_seed = extras.seed;
    for (std::size_t i = 0; i < fx.units.size(); ++i) {
        KingdomsUnit& unit = fx.units[i];
        if ((fx.defs[unit.def].capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0)
            unit.flags |= OA_KINGDOMS_UNIT_ARMED;
        unit.motion = 1;
        unit.weapons[0].weapon = 1;
    }
    fx.game->sea_level = 0;
}

template <class Row>
[[nodiscard]] bool created_orders_match(
    Fixture& fx,
    const char* label,
    const char* name,
    uint32_t first_row,
    uint32_t row_count,
    const Row* rows,
    const IssueExtras& extras,
    uint32_t before,
    int area_row,
    int issue_row,
    int apply_row
) {
    bool ok = true;
    std::vector<uint32_t> sounds_after;
    uint32_t made_before_apply = 0;
    uint32_t created = fx.queue_store.cursor - before;
    uint32_t seen = 0;
    std::size_t point_at = 0;
    std::size_t span_at = 0;
    for (uint32_t i = first_row; i < first_row + row_count; ++i) {
        const auto& row = rows[i];
        const bool area = row.called == area_row;
        if (row.called == apply_row)
            sounds_after.push_back(made_before_apply);
        if (!area && row.called != issue_row)
            continue;
        ++made_before_apply;
        if (seen >= created) {
            ok = false;
            break;
        }
        const KingdomsOrder& order = fx.orders[before + 1 + seen];
        ++seen;
        ok = ok && order.kind == static_cast<uint8_t>(row.arguments[0].offset);
        if (area) {
            const auto& span = extras.spans[span_at++];
            ok = ok && order.span_a == span[0] && order.span_b == span[1] &&
                 order.span_c == span[2] && order.span_d == span[3] && order.span_e == span[4] &&
                 order.span_f == span[5];
            ok = ok && (order.marks & 0x800000u) != 0;
        } else {
            const auto& point = extras.points[point_at++];
            if (point.present) {
                ok = ok && order.pos_x == point.words[0] && order.pos_y == point.words[1] &&
                     order.pos_z == point.words[2];
            } else {
                ok = ok && order.pos_x == 0 && order.pos_y == 0 && order.pos_z == 0;
            }
            if constexpr (std::extent_v<decltype(Row::arguments)> > 7) {
                ok = ok && order.count == static_cast<int32_t>(row.arguments[6].offset);
                ok = ok && order.extra == static_cast<int32_t>(row.arguments[7].offset);
            }
        }
    }
    ok = ok && seen == created;
    // The sound plays between the same two orders the program's call sat between.
    ok = ok && sounds_after.size() == fx.sound_at.size();
    for (std::size_t k = 0; ok && k < sounds_after.size(); ++k)
        ok = fx.sound_at[k] - before == sounds_after[k];
    if (!ok)
        std::printf(
            "orders differ in %s, case %s: made %u, recorded %u (script ids used %zu of %zu)\n",
            label,
            name,
            created,
            seen,
            fx.id_at,
            fx.choice_ids.size()
        );
    return ok;
}

/// Compares both the array and registered label paths with the same issued orders.
void run_issue(bool use_queue_scripts) {
    constexpr BufferIds ids = ids_of(
        {{c_game, issue_game},
         {c_units, issue_units},
         {c_defs, issue_defs},
         {c_gesture, issue_gesture},
         {c_target, issue_target},
         {c_scripts, issue_scripts},
         {c_nodes, issue_nodes}}
    );
    const char* const names[] = {
        "alloc",
        "free",
        "sight",
        "code",
        "hover",
        "rand",
        "name",
        "choose",
        "apply",
        "issue",
        "area",
        "allowed8",
        "random"
    };
    for (uint32_t index = 0; index < std::size(issue_cases); ++index) {
        const IssueCase& c = issue_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        prepare_issue(fx, issue_extras[index]);
        if (use_queue_scripts)
            fx.tables.scripts = {};
        expect_calls(ids, issue_calls, c.first_call, c.call_count, names);
        UnitList collected{fx.store_units.data(), 0, static_cast<int32_t>(fx.store_units.size())};
        UnitList local{fx.local_units.data(), 0, static_cast<int32_t>(fx.local_units.size())};
        const uint32_t before_orders = fx.queue_store.cursor;
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::sim_issue_build_or_move(
            *fx.game,
            fx.tables,
            fx.gesture,
            c.command,
            c.script_id,
            c.where.buffer < 0 ? nullptr : fx.target.data(),
            static_cast<int32_t>(c.p5),
            static_cast<int32_t>(c.p6),
            static_cast<int32_t>(c.p7),
            collected,
            local,
            fx.random_state,
            fx.crt_seed,
            fx.hooks
        );
        OA_CHECK(calls_match("issue", c.name));
        OA_CHECK(created_orders_match(
            fx,
            "issue",
            c.name,
            c.first_call,
            c.call_count,
            issue_calls,
            issue_extras[index],
            before_orders,
            issue_calls_area,
            issue_calls_issue,
            issue_calls_apply
        ));
        OA_CHECK(nothing_else_changed("issue", c.name, before, capture(fx)));
        OA_CHECK(fx.sounds == issue_extras[index].sounds);
        OA_CHECK(fx.random_state == issue_extras[index].state_after);
        OA_CHECK(fx.crt_seed == issue_extras[index].seed_after);
    }
}

void run_armed() {
    constexpr BufferIds ids = ids_of(
        {{c_game, armed_game},
         {c_units, armed_units},
         {c_defs, armed_defs},
         {c_gesture, armed_gesture},
         {c_target, armed_target},
         {c_scripts, armed_scripts},
         {c_nodes, armed_nodes}}
    );
    const char* const names[] = {
        "alloc",
        "free",
        "sight",
        "code",
        "hover",
        "rand",
        "name",
        "choose",
        "apply",
        "issue",
        "area",
        "allowed8",
        "random"
    };
    for (uint32_t index = 0; index < std::size(armed_cases); ++index) {
        const ArmedCase& c = armed_cases[index];
        Fixture fx;
        bind(fx);
        load_case(fx, ids, c);
        prepare_issue(fx, armed_extras[index]);
        expect_calls(ids, armed_calls, c.first_call, c.call_count, names);
        UnitList collected{fx.store_units.data(), 0, static_cast<int32_t>(fx.store_units.size())};
        UnitList local{fx.local_units.data(), 0, static_cast<int32_t>(fx.local_units.size())};
        const uint32_t before_orders = fx.queue_store.cursor;
        const Image before = capture(fx);
        oa::kingdoms::sim::orders::issue_move_when_command_armed(
            *fx.game,
            fx.tables,
            fx.gesture,
            collected,
            local,
            fx.random_state,
            fx.crt_seed,
            fx.hooks
        );
        OA_CHECK(calls_match("armed", c.name));
        OA_CHECK(created_orders_match(
            fx,
            "armed",
            c.name,
            c.first_call,
            c.call_count,
            armed_calls,
            armed_extras[index],
            before_orders,
            armed_calls_area,
            armed_calls_issue,
            armed_calls_apply
        ));
        OA_CHECK(nothing_else_changed("armed", c.name, before, capture(fx)));
        OA_CHECK(fx.sounds == armed_extras[index].sounds);
        OA_CHECK(fx.random_state == armed_extras[index].state_after);
        OA_CHECK(fx.crt_seed == armed_extras[index].seed_after);
    }
}

} // namespace

int main() {
    run_activity();
    run_rectangle();
    run_weapon();
    run_reclaim();
    run_transport();
    run_append();
    run_collect();
    run_marks();
    run_under_cursor();
    run_at_point();
    run_issue(false);
    run_issue(true);
    run_armed();
    return oa::test::check_exit_status();
}

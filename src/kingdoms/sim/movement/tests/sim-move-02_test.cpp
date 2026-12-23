// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search. The cases are the program's.

#include "oa/kingdoms/sim/movement/path_search.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace data = oa::kingdoms::data;
namespace map = oa::kingdoms::sim::map;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::movement::ClassGrid;
using oa::kingdoms::sim::movement::GridReleaseHooks;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::PathWaypoint;
using oa::kingdoms::sim::movement::SearchCaller;
using oa::kingdoms::sim::movement::SearchStores;
using oa::kingdoms::sim::movement::SeatChoice;
using oa::kingdoms::sim::movement::SeatWalk;
using oa::kingdoms::sim::movement::TerrainClassHooks;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::path_advance_seat_searches;
using oa::kingdoms::sim::movement::path_budget_from_tick_age;
using oa::kingdoms::sim::movement::path_expand_neighbor;
using oa::kingdoms::sim::movement::path_free_search_grid;
using oa::kingdoms::sim::movement::path_mark_cell;
using oa::kingdoms::sim::movement::path_pop_and_expand;
using oa::kingdoms::sim::movement::path_prepare_search;
using oa::kingdoms::sim::movement::path_release_search;
using oa::kingdoms::sim::movement::path_release_search_if_match;
using oa::kingdoms::sim::movement::path_search_seats;
using oa::kingdoms::sim::movement::path_trace_waypoints;

// Reference cases, generated: set hxqvvwyjsz, 4 cases. Do not edit by hand.
enum PathMarkCellBuffer : int8_t {
    path_mark_cell_search,
    path_mark_cell_cells,
    path_mark_cell_marks
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathMarkCellRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathMarkCellCase {
    const char* name{};
    PathMarkCellRef search_ref{};
    uint32_t x{};
    uint32_t y{};
    PathMarkCellRef search_cells_ptr{};
    int32_t search_width{};
    int32_t search_height{};
    PathMarkCellRef search_marks_ptr{};
    uint8_t cells_mark0{};
    uint8_t cells_mark17{};
    uint32_t marks_word0{};
    /// Index into path_mark_cell_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathMarkCellCase path_mark_cell_cases[] = {
    {"on grid",
     {path_mark_cell_search, 0},
     1u,
     2u,
     {path_mark_cell_cells, 0},
     8,
     8,
     {path_mark_cell_marks, 0},
     0u,
     1u,
     0u,
     0,
     2},
    {"x outside",
     {path_mark_cell_search, 0},
     8u,
     0u,
     {path_mark_cell_cells, 0},
     8,
     8,
     {path_mark_cell_marks, 0},
     9u,
     0u,
     0u,
     2,
     0},
    {"y outside",
     {path_mark_cell_search, 0},
     0u,
     8u,
     {path_mark_cell_cells, 0},
     8,
     8,
     {path_mark_cell_marks, 0},
     9u,
     0u,
     0u,
     2,
     0},
    {"bit already set",
     {path_mark_cell_search, 0},
     0u,
     0u,
     {path_mark_cell_cells, 0},
     8,
     8,
     {path_mark_cell_marks, 0},
     1u,
     0u,
     1u,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathMarkCellChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathMarkCellChange path_mark_cell_changes[] = {
    {path_mark_cell_cells, 68, 0x05},
    {path_mark_cell_marks, 0, 0x04},
    {path_mark_cell_cells, 0, 0x05},
};
// End of reference cases hxqvvwyjsz.

// Reference cases, generated: set tsnthtnvxj, 10 cases. Do not edit by hand.
enum PathBudgetFromTickAgeBuffer : int8_t {
    path_budget_from_tick_age_search,
    path_budget_from_tick_age_unit,
    path_budget_from_tick_age_seat,
    path_budget_from_tick_age_definition,
    path_budget_from_tick_age_motion,
    path_budget_from_tick_age_game,
    path_budget_from_tick_age_out
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathBudgetFromTickAgeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathBudgetFromTickAgeCase {
    const char* name{};
    PathBudgetFromTickAgeRef search_ref{};
    PathBudgetFromTickAgeRef out_ref{};
    PathBudgetFromTickAgeRef search_unit_ptr{};
    uint8_t search_seat_cursor{};
    int32_t search_stamp0{};
    int32_t search_retry{};
    PathBudgetFromTickAgeRef unit_motion_ptr{};
    PathBudgetFromTickAgeRef unit_def_ptr{};
    PathBudgetFromTickAgeRef unit_seat_ptr{};
    uint8_t seat_index{};
    int16_t definition_min_water{};
    uint32_t definition_traits{};
    uint32_t game_tick{};
    int32_t out_value{};
    PathBudgetFromTickAgeRef game_ptr{};
    int32_t limit{};
    int32_t active0{};
    PathBudgetFromTickAgeRef result{};
    bool limit_written{};
    int32_t limit_after{};
    bool active0_written{};
    int32_t active0_after{};
    /// Index into path_budget_from_tick_age_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathBudgetFromTickAgeCase path_budget_from_tick_age_cases[] = {
    {"age 6 under the limit",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     94,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     100u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     0,
     2},
    {"age 6 over the limit",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     94,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     100u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     13,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     2,
     3},
    {"age 7",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     100,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     107u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     5,
     2},
    {"age 300",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     100,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     400u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     7,
     1},
    {"age 301",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     100,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     401u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     8,
     1},
    {"floater age 6",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     94,
     0,
     {path_budget_from_tick_age_motion, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     1,
     524288u,
     100u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     9,
     1},
    {"stamp zero",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     0,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     50u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     10,
     3},
    {"retry two",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     94,
     2,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     100u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     13,
     1},
    {"age zero",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     10,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     10u,
     0,
     {path_budget_from_tick_age_game, 0},
     10,
     0,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     14,
     2},
    {"young count gap wraps",
     {path_budget_from_tick_age_search, 0},
     {path_budget_from_tick_age_out, 0},
     {path_budget_from_tick_age_unit, 0},
     0u,
     94,
     0,
     {-1, 0},
     {path_budget_from_tick_age_definition, 0},
     {path_budget_from_tick_age_seat, 0},
     0u,
     0,
     0u,
     100u,
     0,
     {path_budget_from_tick_age_game, 0},
     -2147483647,
     2147483647,
     {path_budget_from_tick_age_out, 0},
     false,
     0,
     false,
     0,
     16,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathBudgetFromTickAgeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathBudgetFromTickAgeChange path_budget_from_tick_age_changes[] = {
    {path_budget_from_tick_age_out, 1, 0x80},      {path_budget_from_tick_age_out, 2, 0x01},
    {path_budget_from_tick_age_out, 0, 0xcc},      {path_budget_from_tick_age_out, 1, 0xcc},
    {path_budget_from_tick_age_out, 2, 0x01},      {path_budget_from_tick_age_out, 1, 0x80},
    {path_budget_from_tick_age_out, 2, 0x01},      {path_budget_from_tick_age_out, 2, 0x94},
    {path_budget_from_tick_age_out, 2, 0x94},      {path_budget_from_tick_age_out, 2, 0x03},
    {path_budget_from_tick_age_search, 361, 0x32}, {path_budget_from_tick_age_out, 1, 0x80},
    {path_budget_from_tick_age_out, 2, 0x01},      {path_budget_from_tick_age_out, 2, 0x1f},
    {path_budget_from_tick_age_out, 1, 0x80},      {path_budget_from_tick_age_out, 2, 0x01},
    {path_budget_from_tick_age_out, 0, 0xcc},      {path_budget_from_tick_age_out, 1, 0x4c},
    {path_budget_from_tick_age_out, 2, 0x01},
};
// End of reference cases tsnthtnvxj.

// Reference cases, generated: set zvxkpswxgt, 2 cases. Do not edit by hand.
enum PathFreeSearchGridBuffer : int8_t {
    path_free_search_grid_search,
    path_free_search_grid_nodes,
    path_free_search_grid_heap,
    path_free_search_grid_cells,
    path_free_search_grid_marks
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathFreeSearchGridRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathFreeSearchGridCase {
    const char* name{};
    PathFreeSearchGridRef search_ref{};
    PathFreeSearchGridRef search_nodes_ptr{};
    PathFreeSearchGridRef search_heap_ptr{};
    PathFreeSearchGridRef search_cells_ptr{};
    PathFreeSearchGridRef search_marks_ptr{};
    /// Index into path_free_search_grid_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathFreeSearchGridCase path_free_search_grid_cases[] = {
    {"four blocks",
     {path_free_search_grid_search, 0},
     {path_free_search_grid_nodes, 0},
     {path_free_search_grid_heap, 0},
     {path_free_search_grid_cells, 0},
     {path_free_search_grid_marks, 0},
     0,
     4},
    {"nothing stored", {path_free_search_grid_search, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 4},
};

enum PathFreeSearchGridCalled : uint8_t {
    path_free_search_grid_calls_mask_free,
    path_free_search_grid_calls_block_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathFreeSearchGridCall {
    PathFreeSearchGridCalled called{};
    uint8_t argument_count{};
    PathFreeSearchGridRef arguments[1]{};
    PathFreeSearchGridRef result{};
};

inline constexpr PathFreeSearchGridCall path_free_search_grid_calls[] = {
    {path_free_search_grid_calls_mask_free, 1, {{path_free_search_grid_marks, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{path_free_search_grid_cells, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{path_free_search_grid_nodes, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{path_free_search_grid_heap, 0}}, {-1, 0}},
    {path_free_search_grid_calls_mask_free, 1, {{-1, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{-1, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{-1, 0}}, {-1, 0}},
    {path_free_search_grid_calls_block_free, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases zvxkpswxgt.

// Reference cases, generated: set rvrhwggxyq, 3 cases. Do not edit by hand.
enum PathReleaseSearchBuffer : int8_t {
    path_release_search_search,
    path_release_search_unit,
    path_release_search_foot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathReleaseSearchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathReleaseSearchCase {
    const char* name{};
    PathReleaseSearchRef search_ref{};
    PathReleaseSearchRef search_unit_ptr{};
    uint32_t search_goal_word{};
    uint32_t search_navigator_word{};
    PathReleaseSearchRef search_foot_ptr{};
    /// Index into path_release_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_release_search_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathReleaseSearchCase path_release_search_cases[] = {
    {"unit and footprint",
     {path_release_search_search, 0},
     {path_release_search_unit, 0},
     7u,
     9u,
     {path_release_search_foot, 0},
     0,
     4,
     0,
     1},
    {"no footprint",
     {path_release_search_search, 0},
     {path_release_search_unit, 0},
     7u,
     9u,
     {-1, 0},
     4,
     2,
     1,
     1},
    {"already clear", {path_release_search_search, 0}, {-1, 0}, 3u, 0u, {-1, 0}, 6, 0, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathReleaseSearchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathReleaseSearchChange path_release_search_changes[] = {
    {path_release_search_search, 89, 0x00},
    {path_release_search_search, 91, 0x00},
    {path_release_search_search, 109, 0x00},
    {path_release_search_search, 111, 0x00},
    {path_release_search_search, 89, 0x00},
    {path_release_search_search, 91, 0x00},
};

enum PathReleaseSearchCalled : uint8_t { path_release_search_calls_restamp };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathReleaseSearchCall {
    PathReleaseSearchCalled called{};
    uint8_t argument_count{};
    PathReleaseSearchRef arguments[2]{};
    PathReleaseSearchRef result{};
};

inline constexpr PathReleaseSearchCall path_release_search_calls[] = {
    {path_release_search_calls_restamp,
     2,
     {{path_release_search_foot, 0}, {path_release_search_unit, 0}},
     {-1, 0}},
    {path_release_search_calls_restamp, 2, {{-1, 0}, {path_release_search_unit, 0}}, {-1, 0}},
    {path_release_search_calls_restamp, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rvrhwggxyq.

// Reference cases, generated: set yjsjxmqxvj, 5 cases. Do not edit by hand.
enum PathReleaseSearchIfMatchBuffer : int8_t {
    path_release_search_if_match_search,
    path_release_search_if_match_unit,
    path_release_search_if_match_foot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathReleaseSearchIfMatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathReleaseSearchIfMatchCase {
    const char* name{};
    PathReleaseSearchIfMatchRef search_ref{};
    uint32_t goal{};
    PathReleaseSearchIfMatchRef search_unit_ptr{};
    uint32_t search_goal_word{};
    uint32_t search_navigator_word{};
    PathReleaseSearchIfMatchRef search_foot_ptr{};
    int32_t search_release_count{};
    /// Index into path_release_search_if_match_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_release_search_if_match_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathReleaseSearchIfMatchCase path_release_search_if_match_cases[] = {
    {"different goal",
     {path_release_search_if_match_search, 0},
     2u,
     {path_release_search_if_match_unit, 0},
     5u,
     8u,
     {path_release_search_if_match_foot, 0},
     1,
     0,
     0,
     0,
     0},
    {"match with footprint",
     {path_release_search_if_match_search, 0},
     5u,
     {path_release_search_if_match_unit, 0},
     5u,
     8u,
     {path_release_search_if_match_foot, 0},
     1,
     0,
     7,
     0,
     1},
    {"match without footprint",
     {path_release_search_if_match_search, 0},
     5u,
     {path_release_search_if_match_unit, 0},
     5u,
     8u,
     {-1, 0},
     4,
     7,
     5,
     1,
     0},
    {"match without a unit",
     {path_release_search_if_match_search, 0},
     5u,
     {-1, 0},
     5u,
     8u,
     {path_release_search_if_match_foot, 0},
     2,
     12,
     4,
     1,
     0},
    {"release count wraps",
     {path_release_search_if_match_search, 0},
     5u,
     {path_release_search_if_match_unit, 0},
     5u,
     8u,
     {path_release_search_if_match_foot, 0},
     2147483647,
     16,
     10,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathReleaseSearchIfMatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathReleaseSearchIfMatchChange path_release_search_if_match_changes[] = {
    {path_release_search_if_match_search, 89, 0x00},
    {path_release_search_if_match_search, 91, 0x00},
    {path_release_search_if_match_search, 100, 0x00},
    {path_release_search_if_match_search, 104, 0x00},
    {path_release_search_if_match_search, 109, 0x00},
    {path_release_search_if_match_search, 111, 0x00},
    {path_release_search_if_match_search, 425, 0x02},
    {path_release_search_if_match_search, 89, 0x00},
    {path_release_search_if_match_search, 91, 0x00},
    {path_release_search_if_match_search, 100, 0x00},
    {path_release_search_if_match_search, 104, 0x00},
    {path_release_search_if_match_search, 425, 0x05},
    {path_release_search_if_match_search, 100, 0x00},
    {path_release_search_if_match_search, 104, 0x00},
    {path_release_search_if_match_search, 109, 0x00},
    {path_release_search_if_match_search, 111, 0x00},
    {path_release_search_if_match_search, 89, 0x00},
    {path_release_search_if_match_search, 91, 0x00},
    {path_release_search_if_match_search, 100, 0x00},
    {path_release_search_if_match_search, 104, 0x00},
    {path_release_search_if_match_search, 109, 0x00},
    {path_release_search_if_match_search, 111, 0x00},
    {path_release_search_if_match_search, 425, 0x00},
    {path_release_search_if_match_search, 426, 0x00},
    {path_release_search_if_match_search, 427, 0x00},
    {path_release_search_if_match_search, 428, 0x80},
};

enum PathReleaseSearchIfMatchCalled : uint8_t { path_release_search_if_match_calls_restamp };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathReleaseSearchIfMatchCall {
    PathReleaseSearchIfMatchCalled called{};
    uint8_t argument_count{};
    PathReleaseSearchIfMatchRef arguments[2]{};
    PathReleaseSearchIfMatchRef result{};
};

inline constexpr PathReleaseSearchIfMatchCall path_release_search_if_match_calls[] = {
    {path_release_search_if_match_calls_restamp,
     2,
     {{path_release_search_if_match_foot, 0}, {path_release_search_if_match_unit, 0}},
     {-1, 0}},
    {path_release_search_if_match_calls_restamp,
     2,
     {{path_release_search_if_match_foot, 0}, {path_release_search_if_match_unit, 0}},
     {-1, 0}},
};
// End of reference cases yjsjxmqxvj.

// Reference cases, generated: set gnjwmxgkgt, 30 cases. Do not edit by hand.
enum PathExpandNeighborBuffer : int8_t {
    path_expand_neighbor_search,
    path_expand_neighbor_parent,
    path_expand_neighbor_cellarg,
    path_expand_neighbor_nodes,
    path_expand_neighbor_heap,
    path_expand_neighbor_cells,
    path_expand_neighbor_marks
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathExpandNeighborRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathExpandNeighborCase {
    const char* name{};
    PathExpandNeighborRef search_ref{};
    PathExpandNeighborRef parent_ref{};
    PathExpandNeighborRef cell_ref{};
    int32_t step{};
    PathExpandNeighborRef search_nodes_ptr{};
    PathExpandNeighborRef search_heap_ptr{};
    int32_t search_free_head{};
    int32_t search_node_high{};
    int32_t search_node_cap{};
    int32_t search_heap_count{};
    int32_t search_root_pending{};
    PathExpandNeighborRef search_cells_ptr{};
    int32_t search_width{};
    int32_t search_height{};
    PathExpandNeighborRef search_marks_ptr{};
    int32_t search_result_cost{};
    int32_t search_weight{};
    int32_t search_turn[8]{};
    int32_t search_move[8]{};
    int32_t search_extra{};
    int32_t search_depth_limit{};
    int32_t search_cost4{};
    int32_t search_cost_other{};
    int32_t search_cost7{};
    int32_t search_cost5{};
    int16_t parent_px{};
    int16_t parent_py{};
    int32_t parent_pcost{};
    int16_t parent_pdepth{};
    uint8_t cellarg_dir{};
    int16_t cellarg_node{};
    int32_t nodes_n0_slot{};
    int32_t nodes_n0_key{};
    int32_t nodes_n1_slot{};
    int32_t nodes_n1_cost{};
    int32_t nodes_n1_key{};
    int16_t nodes_n1_step{};
    int32_t nodes_n4_cost{};
    int32_t nodes_n2_slot{};
    int32_t nodes_n2_key{};
    int32_t nodes_n3_slot{};
    int32_t nodes_n3_key{};
    int32_t nodes_n4_slot{};
    int32_t nodes_n4_key{};
    int32_t nodes_n5_slot{};
    int32_t nodes_n5_key{};
    PathExpandNeighborRef heap_slots[6]{};
    uint8_t cells_c_mark{};
    uint8_t cells_c_dir{};
    int16_t cells_c_node{};
    /// Index into path_expand_neighbor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_expand_neighbor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathExpandNeighborCase path_expand_neighbor_cases[] = {
    {"octant 0",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     0,
     11,
     0,
     2},
    {"octant 1",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     1,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     11,
     12,
     2,
     2},
    {"octant 2",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     2,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     23,
     12,
     4,
     2},
    {"octant 3",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     3,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     35,
     12,
     6,
     2},
    {"octant 4",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     4,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     47,
     12,
     8,
     2},
    {"octant 5",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     5,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     59,
     12,
     10,
     2},
    {"octant 6",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     6,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     71,
     12,
     12,
     2},
    {"octant 7",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     7,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     83,
     12,
     14,
     2},
    {"off the grid",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     4,
     4,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     48,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     3u,
     9,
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
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     95,
     0,
     16,
     0},
    {"mark low bits 2",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
     0u,
     6,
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
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     2u,
     0u,
     6,
     95,
     0,
     16,
     0},
    {"mark low bits 3",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
     0u,
     5,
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
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     3u,
     0u,
     5,
     95,
     0,
     16,
     0},
    {"open and not cheaper",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     4,
     5,
     0,
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     1,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     4,
     95,
     0,
     16,
     0},
    {"class below 4 blocks",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     95,
     2,
     16,
     1},
    {"class 5 still opens",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     80,
     4,
     4,
     0,
     2,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     97,
     11,
     17,
     2},
    {"parent cost",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     1,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     4,
     7,
     1,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     108,
     11,
     19,
     2},
    {"extra while shallow",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     1,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     9,
     4,
     0,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     119,
     11,
     21,
     2},
    {"bubble swaps",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     2,
     4,
     2,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
     0u,
     0,
     0,
     100,
     1,
     100,
     50,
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
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     130,
     10,
     23,
     0},
    {"bubble stays",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     2,
     4,
     2,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
     0u,
     0,
     0,
     20,
     1,
     20,
     40,
     3,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     140,
     3,
     23,
     0},
    {"cheaper node displaces pending root",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     2,
     4,
     2,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     4,
     4,
     0,
     5,
     0u,
     0,
     0,
     100,
     1,
     100,
     50,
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
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     143,
     19,
     23,
     0},
    {"at the result cost",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     0,
     4,
     0,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     10,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     0,
     0,
     0,
     80,
     4,
     4,
     0,
     2,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     162,
     11,
     23,
     2},
    {"reuse first of two free slots",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     4,
     5,
     6,
     3,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     2,
     113,
     -1,
     0,
     -3,
     0,
     1234,
     0,
     90,
     1,
     99,
     1,
     44,
     0,
     0,
     {{path_expand_neighbor_nodes, 40},
      {path_expand_neighbor_nodes, 60},
      {path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     173,
     18,
     25,
     2},
    {"new slot ties parent",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     3,
     6,
     3,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     2,
     89,
     1,
     0,
     78,
     0,
     0,
     0,
     36,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 40},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     191,
     13,
     27,
     2},
    {"pending replacement descends through tied children",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     4,
     6,
     4,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     3,
     40,
     1,
     0,
     -45,
     0,
     0,
     2,
     -45,
     0,
     -51,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 60},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 40},
      {path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     204,
     19,
     29,
     2},
    {"replace pending root without growth",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     1,
     1,
     1,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     0,
     -99,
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
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     223,
     12,
     31,
     2},
    {"grow before opening second slot",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     1,
     1,
     1,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     0,
     90,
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
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     235,
     15,
     33,
     6},
    {"grow from a single root",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     1,
     1,
     1,
     0,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     0,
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
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     0u,
     0u,
     0,
     250,
     14,
     39,
     6},
    {"displaced root leaves an interior hole",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     6,
     6,
     6,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     5,
     100,
     3,
     120,
     56,
     0,
     0,
     0,
     2,
     1,
     30,
     2,
     35,
     4,
     40,
     {{path_expand_neighbor_nodes, 40},
      {path_expand_neighbor_nodes, 60},
      {path_expand_neighbor_nodes, 80},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 0}},
     1u,
     5u,
     1,
     264,
     21,
     45,
     0},
    {"tie keeps pending root",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     2,
     6,
     2,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     0,
     8,
     1,
     37,
     15,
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
     {{path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     285,
     3,
     45,
     0},
    {"root cheaper with wrapping key",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     -1,
     2,
     6,
     2,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     1,
     77,
     0,
     39,
     -2147483647,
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
     {{path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 0},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     288,
     6,
     45,
     0},
    {"displaced root links to free chain",
     {path_expand_neighbor_search, 0},
     {path_expand_neighbor_parent, 0},
     {path_expand_neighbor_cellarg, 0},
     0,
     {path_expand_neighbor_nodes, 0},
     {path_expand_neighbor_heap, 0},
     0,
     3,
     6,
     2,
     1,
     {path_expand_neighbor_cells, 0},
     16,
     16,
     {path_expand_neighbor_marks, 0},
     0,
     0,
     {20, 21, 22, 23, 24, 25, 26, 27},
     {10, 11, 12, 13, 14, 15, 16, 17},
     0,
     0,
     48,
     0,
     0,
     0,
     4,
     4,
     0,
     3,
     0u,
     0,
     -1,
     300,
     1,
     150,
     98,
     0,
     0,
     0,
     21,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_expand_neighbor_nodes, 40},
      {path_expand_neighbor_nodes, 20},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100},
      {path_expand_neighbor_nodes, 100}},
     1u,
     0u,
     1,
     294,
     12,
     45,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathExpandNeighborChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathExpandNeighborChange path_expand_neighbor_changes[] = {
    {path_expand_neighbor_search, 12, 0x01}, {path_expand_neighbor_search, 20, 0x01},
    {path_expand_neighbor_nodes, 4, 0x04},   {path_expand_neighbor_nodes, 6, 0x03},
    {path_expand_neighbor_nodes, 8, 0x4e},   {path_expand_neighbor_nodes, 12, 0x4e},
    {path_expand_neighbor_nodes, 16, 0x30},  {path_expand_neighbor_nodes, 18, 0x04},
    {path_expand_neighbor_heap, 0, 0x00},    {path_expand_neighbor_cells, 208, 0x01},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x03},
    {path_expand_neighbor_nodes, 6, 0x03},   {path_expand_neighbor_nodes, 8, 0x50},
    {path_expand_neighbor_nodes, 12, 0x50},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 204, 0x01}, {path_expand_neighbor_cells, 205, 0x01},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x03},
    {path_expand_neighbor_nodes, 6, 0x04},   {path_expand_neighbor_nodes, 8, 0x52},
    {path_expand_neighbor_nodes, 12, 0x52},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 268, 0x01}, {path_expand_neighbor_cells, 269, 0x02},
    {path_expand_neighbor_marks, 1, 0x01},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x03},
    {path_expand_neighbor_nodes, 6, 0x05},   {path_expand_neighbor_nodes, 8, 0x54},
    {path_expand_neighbor_nodes, 12, 0x54},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 332, 0x01}, {path_expand_neighbor_cells, 333, 0x03},
    {path_expand_neighbor_marks, 1, 0x04},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x04},
    {path_expand_neighbor_nodes, 6, 0x05},   {path_expand_neighbor_nodes, 8, 0x56},
    {path_expand_neighbor_nodes, 12, 0x56},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 336, 0x01}, {path_expand_neighbor_cells, 337, 0x04},
    {path_expand_neighbor_marks, 1, 0x04},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x05},
    {path_expand_neighbor_nodes, 6, 0x05},   {path_expand_neighbor_nodes, 8, 0x58},
    {path_expand_neighbor_nodes, 12, 0x58},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 340, 0x01}, {path_expand_neighbor_cells, 341, 0x05},
    {path_expand_neighbor_marks, 1, 0x04},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x05},
    {path_expand_neighbor_nodes, 6, 0x04},   {path_expand_neighbor_nodes, 8, 0x5a},
    {path_expand_neighbor_nodes, 12, 0x5a},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 276, 0x01}, {path_expand_neighbor_cells, 277, 0x06},
    {path_expand_neighbor_marks, 1, 0x01},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x05},
    {path_expand_neighbor_nodes, 6, 0x03},   {path_expand_neighbor_nodes, 8, 0x5c},
    {path_expand_neighbor_nodes, 12, 0x5c},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 212, 0x01}, {path_expand_neighbor_cells, 213, 0x07},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_cells, 208, 0x03},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x04},
    {path_expand_neighbor_nodes, 6, 0x03},   {path_expand_neighbor_nodes, 8, 0x50},
    {path_expand_neighbor_nodes, 12, 0x50},  {path_expand_neighbor_nodes, 16, 0x50},
    {path_expand_neighbor_nodes, 18, 0x03},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 208, 0x41}, {path_expand_neighbor_marks, 0, 0x40},
    {path_expand_neighbor_search, 12, 0x01}, {path_expand_neighbor_search, 20, 0x01},
    {path_expand_neighbor_nodes, 4, 0x03},   {path_expand_neighbor_nodes, 6, 0x03},
    {path_expand_neighbor_nodes, 8, 0x07},   {path_expand_neighbor_nodes, 12, 0x07},
    {path_expand_neighbor_nodes, 18, 0x01},  {path_expand_neighbor_heap, 0, 0x00},
    {path_expand_neighbor_cells, 204, 0x01}, {path_expand_neighbor_cells, 205, 0x01},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x01},
    {path_expand_neighbor_search, 20, 0x01}, {path_expand_neighbor_nodes, 4, 0x03},
    {path_expand_neighbor_nodes, 6, 0x03},   {path_expand_neighbor_nodes, 8, 0x09},
    {path_expand_neighbor_nodes, 12, 0x09},  {path_expand_neighbor_nodes, 18, 0x01},
    {path_expand_neighbor_heap, 0, 0x00},    {path_expand_neighbor_cells, 204, 0x01},
    {path_expand_neighbor_cells, 205, 0x01}, {path_expand_neighbor_marks, 0, 0x40},
    {path_expand_neighbor_nodes, 0, 0x01},   {path_expand_neighbor_nodes, 20, 0x00},
    {path_expand_neighbor_nodes, 28, 0x00},  {path_expand_neighbor_nodes, 32, 0xce},
    {path_expand_neighbor_nodes, 33, 0xff},  {path_expand_neighbor_nodes, 34, 0xff},
    {path_expand_neighbor_nodes, 35, 0xff},  {path_expand_neighbor_nodes, 38, 0x01},
    {path_expand_neighbor_heap, 0, 0x14},    {path_expand_neighbor_heap, 4, 0x00},
    {path_expand_neighbor_nodes, 28, 0x03},  {path_expand_neighbor_nodes, 32, 0x17},
    {path_expand_neighbor_nodes, 38, 0x01},  {path_expand_neighbor_search, 8, 0x00},
    {path_expand_neighbor_search, 9, 0x00},  {path_expand_neighbor_search, 10, 0x00},
    {path_expand_neighbor_search, 11, 0x00}, {path_expand_neighbor_search, 20, 0x01},
    {path_expand_neighbor_search, 24, 0x00}, {path_expand_neighbor_nodes, 0, 0xff},
    {path_expand_neighbor_nodes, 1, 0xff},   {path_expand_neighbor_nodes, 2, 0xff},
    {path_expand_neighbor_nodes, 3, 0xff},   {path_expand_neighbor_nodes, 20, 0x00},
    {path_expand_neighbor_nodes, 28, 0x00},  {path_expand_neighbor_nodes, 32, 0xce},
    {path_expand_neighbor_nodes, 33, 0xff},  {path_expand_neighbor_nodes, 34, 0xff},
    {path_expand_neighbor_nodes, 35, 0xff},  {path_expand_neighbor_nodes, 38, 0x06},
    {path_expand_neighbor_heap, 0, 0x14},    {path_expand_neighbor_heap, 4, 0x00},
    {path_expand_neighbor_search, 12, 0x01}, {path_expand_neighbor_search, 20, 0x01},
    {path_expand_neighbor_nodes, 4, 0x04},   {path_expand_neighbor_nodes, 6, 0x03},
    {path_expand_neighbor_nodes, 8, 0x50},   {path_expand_neighbor_nodes, 12, 0x50},
    {path_expand_neighbor_nodes, 16, 0x50},  {path_expand_neighbor_nodes, 18, 0x03},
    {path_expand_neighbor_heap, 0, 0x00},    {path_expand_neighbor_cells, 208, 0x45},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 8, 0x01},
    {path_expand_neighbor_search, 20, 0x04}, {path_expand_neighbor_nodes, 40, 0x01},
    {path_expand_neighbor_nodes, 60, 0x03},  {path_expand_neighbor_nodes, 80, 0x00},
    {path_expand_neighbor_nodes, 84, 0x04},  {path_expand_neighbor_nodes, 86, 0x03},
    {path_expand_neighbor_nodes, 88, 0x4e},  {path_expand_neighbor_nodes, 89, 0x00},
    {path_expand_neighbor_nodes, 92, 0x4e},  {path_expand_neighbor_nodes, 96, 0x30},
    {path_expand_neighbor_nodes, 98, 0x04},  {path_expand_neighbor_heap, 0, 0x50},
    {path_expand_neighbor_heap, 4, 0x28},    {path_expand_neighbor_heap, 12, 0x3c},
    {path_expand_neighbor_cells, 208, 0x01}, {path_expand_neighbor_cells, 210, 0x04},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x04},
    {path_expand_neighbor_search, 20, 0x04}, {path_expand_neighbor_nodes, 60, 0x03},
    {path_expand_neighbor_nodes, 64, 0x04},  {path_expand_neighbor_nodes, 66, 0x03},
    {path_expand_neighbor_nodes, 68, 0x4e},  {path_expand_neighbor_nodes, 72, 0x4e},
    {path_expand_neighbor_nodes, 76, 0x30},  {path_expand_neighbor_nodes, 78, 0x04},
    {path_expand_neighbor_heap, 12, 0x3c},   {path_expand_neighbor_cells, 208, 0x01},
    {path_expand_neighbor_cells, 210, 0x03}, {path_expand_neighbor_marks, 0, 0x40},
    {path_expand_neighbor_search, 24, 0x00}, {path_expand_neighbor_nodes, 0, 0x01},
    {path_expand_neighbor_nodes, 20, 0x00},  {path_expand_neighbor_nodes, 60, 0x03},
    {path_expand_neighbor_nodes, 64, 0x04},  {path_expand_neighbor_nodes, 66, 0x03},
    {path_expand_neighbor_nodes, 68, 0x4e},  {path_expand_neighbor_nodes, 72, 0x4e},
    {path_expand_neighbor_nodes, 73, 0x00},  {path_expand_neighbor_nodes, 74, 0x00},
    {path_expand_neighbor_nodes, 75, 0x00},  {path_expand_neighbor_nodes, 76, 0x30},
    {path_expand_neighbor_nodes, 78, 0x04},  {path_expand_neighbor_heap, 0, 0x14},
    {path_expand_neighbor_heap, 4, 0x00},    {path_expand_neighbor_heap, 12, 0x3c},
    {path_expand_neighbor_cells, 208, 0x01}, {path_expand_neighbor_cells, 210, 0x03},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 24, 0x00},
    {path_expand_neighbor_nodes, 4, 0x04},   {path_expand_neighbor_nodes, 6, 0x03},
    {path_expand_neighbor_nodes, 8, 0x4e},   {path_expand_neighbor_nodes, 12, 0x4e},
    {path_expand_neighbor_nodes, 13, 0x00},  {path_expand_neighbor_nodes, 14, 0x00},
    {path_expand_neighbor_nodes, 15, 0x00},  {path_expand_neighbor_nodes, 16, 0x30},
    {path_expand_neighbor_nodes, 18, 0x04},  {path_expand_neighbor_cells, 208, 0x01},
    {path_expand_neighbor_marks, 0, 0x40},   {path_expand_neighbor_search, 12, 0x02},
    {path_expand_neighbor_search, 16, 0x11}, {path_expand_neighbor_search, 20, 0x02},
    {path_expand_neighbor_nodes, 0, 0x01},   {path_expand_neighbor_nodes, 24, 0x04},
    {path_expand_neighbor_nodes, 26, 0x03},  {path_expand_neighbor_nodes, 28, 0x4e},
    {path_expand_neighbor_nodes, 32, 0x4e},  {path_expand_neighbor_nodes, 36, 0x30},
    {path_expand_neighbor_nodes, 38, 0x04},  {path_expand_neighbor_heap, 0, 0x14},
    {path_expand_neighbor_heap, 4, 0x00},    {path_expand_neighbor_cells, 208, 0x01},
    {path_expand_neighbor_cells, 210, 0x01}, {path_expand_neighbor_marks, 0, 0x40},
    {path_expand_neighbor_search, 12, 0x02}, {path_expand_neighbor_search, 16, 0x11},
    {path_expand_neighbor_search, 20, 0x02}, {path_expand_neighbor_nodes, 20, 0x01},
    {path_expand_neighbor_nodes, 24, 0x04},  {path_expand_neighbor_nodes, 26, 0x03},
    {path_expand_neighbor_nodes, 28, 0x30},  {path_expand_neighbor_nodes, 32, 0x30},
    {path_expand_neighbor_nodes, 36, 0x30},  {path_expand_neighbor_nodes, 38, 0x01},
    {path_expand_neighbor_heap, 4, 0x14},    {path_expand_neighbor_cells, 208, 0x01},
    {path_expand_neighbor_cells, 210, 0x01}, {path_expand_neighbor_marks, 0, 0x40},
    {path_expand_neighbor_search, 8, 0x02},  {path_expand_neighbor_search, 9, 0x00},
    {path_expand_neighbor_search, 10, 0x00}, {path_expand_neighbor_search, 11, 0x00},
    {path_expand_neighbor_search, 20, 0x05}, {path_expand_neighbor_search, 24, 0x00},
    {path_expand_neighbor_nodes, 0, 0x03},   {path_expand_neighbor_nodes, 20, 0x00},
    {path_expand_neighbor_nodes, 28, 0x1e},  {path_expand_neighbor_nodes, 32, 0xde},
    {path_expand_neighbor_nodes, 33, 0xff},  {path_expand_neighbor_nodes, 34, 0xff},
    {path_expand_neighbor_nodes, 35, 0xff},  {path_expand_neighbor_nodes, 38, 0x04},
    {path_expand_neighbor_nodes, 40, 0xff},  {path_expand_neighbor_nodes, 41, 0xff},
    {path_expand_neighbor_nodes, 42, 0xff},  {path_expand_neighbor_nodes, 43, 0xff},
    {path_expand_neighbor_heap, 0, 0x14},    {path_expand_neighbor_heap, 12, 0x00},
    {path_expand_neighbor_cells, 209, 0x00}, {path_expand_neighbor_nodes, 28, 0x1e},
    {path_expand_neighbor_nodes, 32, 0x08},  {path_expand_neighbor_nodes, 38, 0x04},
    {path_expand_neighbor_nodes, 28, 0x1e},  {path_expand_neighbor_nodes, 32, 0xf8},
    {path_expand_neighbor_nodes, 33, 0xff},  {path_expand_neighbor_nodes, 34, 0xff},
    {path_expand_neighbor_nodes, 35, 0x7f},  {path_expand_neighbor_nodes, 38, 0x04},
    {path_expand_neighbor_search, 8, 0x02},  {path_expand_neighbor_search, 20, 0x01},
    {path_expand_neighbor_search, 24, 0x00}, {path_expand_neighbor_nodes, 20, 0x00},
    {path_expand_neighbor_nodes, 28, 0x1e},  {path_expand_neighbor_nodes, 32, 0xea},
    {path_expand_neighbor_nodes, 33, 0xff},  {path_expand_neighbor_nodes, 34, 0xff},
    {path_expand_neighbor_nodes, 35, 0xff},  {path_expand_neighbor_nodes, 38, 0x04},
    {path_expand_neighbor_heap, 0, 0x14},    {path_expand_neighbor_heap, 4, 0x28},
};

enum PathExpandNeighborCalled : uint8_t {
    path_expand_neighbor_calls_terrain,
    path_expand_neighbor_calls_held,
    path_expand_neighbor_calls_reserve,
    path_expand_neighbor_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathExpandNeighborCall {
    PathExpandNeighborCalled called{};
    uint8_t argument_count{};
    PathExpandNeighborRef arguments[4]{};
    PathExpandNeighborRef result{};
};

inline constexpr PathExpandNeighborCall path_expand_neighbor_calls[] = {
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}, {-1, 1}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 4}, {-1, 2}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 4}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 5}, {-1, 3}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 5}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 5}, {-1, 4}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 5}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 5}, {-1, 5}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 5}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 4}, {-1, 6}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 4}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 3}, {-1, 7}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 5}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 1}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 5}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}, {-1, 1}},
     {-1, 6}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}},
     {-1, 3}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}, {-1, 1}},
     {-1, 6}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 3}, {-1, 3}},
     {-1, 3}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 5}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_reserve, 1, {{-1, 340}}, {path_expand_neighbor_nodes, 0}},
    {path_expand_neighbor_calls_release, 1, {{path_expand_neighbor_nodes, 0}}, {-1, 0}},
    {path_expand_neighbor_calls_reserve, 1, {{-1, 68}}, {path_expand_neighbor_heap, 0}},
    {path_expand_neighbor_calls_release, 1, {{path_expand_neighbor_heap, 0}}, {-1, 0}},
    {path_expand_neighbor_calls_terrain,
     4,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}, {-1, 0}},
     {-1, 4}},
    {path_expand_neighbor_calls_held,
     3,
     {{path_expand_neighbor_search, 0}, {-1, 4}, {-1, 3}},
     {-1, 10}},
    {path_expand_neighbor_calls_reserve, 1, {{-1, 340}}, {path_expand_neighbor_nodes, 0}},
    {path_expand_neighbor_calls_release, 1, {{path_expand_neighbor_nodes, 0}}, {-1, 0}},
    {path_expand_neighbor_calls_reserve, 1, {{-1, 68}}, {path_expand_neighbor_heap, 0}},
    {path_expand_neighbor_calls_release, 1, {{path_expand_neighbor_heap, 0}}, {-1, 0}},
};
// End of reference cases gnjwmxgkgt.

// Reference cases, generated: set jnxvggtjht, 10 cases. Do not edit by hand.
enum PathPopAndExpandBuffer : int8_t {
    path_pop_and_expand_search,
    path_pop_and_expand_nodes,
    path_pop_and_expand_heap,
    path_pop_and_expand_cells,
    path_pop_and_expand_marks
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathPopAndExpandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathPopAndExpandCase {
    const char* name{};
    PathPopAndExpandRef search_ref{};
    PathPopAndExpandRef search_nodes_ptr{};
    PathPopAndExpandRef search_heap_ptr{};
    int32_t search_free_head{};
    int32_t search_node_high{};
    int32_t search_node_cap{};
    int32_t search_heap_count{};
    int32_t search_root_pending{};
    PathPopAndExpandRef search_cells_ptr{};
    int32_t search_width{};
    int32_t search_height{};
    int32_t search_span{};
    int32_t search_weight{};
    int32_t search_expand_count{};
    int32_t search_expand_total{};
    PathPopAndExpandRef search_marks_ptr{};
    int32_t nodes_n0_slot{};
    int16_t nodes_n0_x{};
    int16_t nodes_n0_y{};
    int32_t nodes_n1_slot{};
    int16_t nodes_n1_x{};
    int16_t nodes_n1_y{};
    int32_t nodes_n0_key{};
    int32_t nodes_n1_key{};
    int32_t nodes_n2_slot{};
    int32_t nodes_n2_key{};
    int32_t nodes_n3_slot{};
    int32_t nodes_n3_key{};
    int32_t nodes_n4_slot{};
    int32_t nodes_n4_key{};
    int32_t nodes_n5_slot{};
    int32_t nodes_n5_key{};
    PathPopAndExpandRef heap_slots[6]{};
    uint8_t cells_goal_mark{};
    uint8_t cells_other_mark{};
    int32_t result{};
    /// Index into path_pop_and_expand_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_pop_and_expand_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathPopAndExpandCase path_pop_and_expand_cases[] = {
    {"goal mark",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     0,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     0,
     3,
     3,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     1,
     0,
     5,
     0,
     0},
    {"negative span",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     0,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     -1,
     0,
     0,
     0,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     1u,
     0u,
     0,
     5,
     4,
     0,
     0},
    {"weight past 100",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     0,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     3276799,
     100,
     100,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     1,
     9,
     8,
     0,
     0},
    {"unlink the last node",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     1,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     0,
     0,
     0,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     1,
     17,
     13,
     0,
     0},
    {"unlink a node that is not last",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     2,
     6,
     2,
     1,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     0,
     0,
     0,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
     1,
     2,
     2,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 20},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     0u,
     4u,
     1,
     30,
     15,
     0,
     0},
    {"both expansion counts wrap",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     0,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     0,
     2147483647,
     2147483647,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     1,
     45,
     11,
     0,
     0},
    {"growth below cap",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     1,
     6,
     1,
     0,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     120000,
     100,
     100,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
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
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     1,
     56,
     7,
     0,
     0},
    {"pending pop sifts tail past tied children",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     6,
     6,
     6,
     1,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     -1,
     0,
     3,
     3,
     {path_pop_and_expand_marks, 0},
     2,
     1,
     1,
     3,
     2,
     2,
     -20,
     8,
     1,
     -20,
     0,
     -78,
     4,
     4,
     5,
     9,
     {{path_pop_and_expand_nodes, 60},
      {path_pop_and_expand_nodes, 40},
      {path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 20},
      {path_pop_and_expand_nodes, 80},
      {path_pop_and_expand_nodes, 100}},
     4u,
     0u,
     0,
     63,
     18,
     0,
     0},
    {"pending pop preserves prior free chain",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     4,
     5,
     6,
     4,
     1,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     0,
     0,
     3,
     3,
     {path_pop_and_expand_marks, 0},
     1,
     1,
     1,
     2,
     2,
     2,
     5,
     -3,
     3,
     8,
     0,
     -12,
     -1,
     17,
     0,
     0,
     {{path_pop_and_expand_nodes, 60},
      {path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 20},
      {path_pop_and_expand_nodes, 40},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     0u,
     4u,
     1,
     81,
     11,
     0,
     0},
    {"pop then reuse old root and free slot",
     {path_pop_and_expand_search, 0},
     {path_pop_and_expand_nodes, 0},
     {path_pop_and_expand_heap, 0},
     -1,
     2,
     6,
     2,
     1,
     {path_pop_and_expand_cells, 0},
     8,
     8,
     1,
     0,
     3,
     3,
     {path_pop_and_expand_marks, 0},
     0,
     1,
     1,
     1,
     2,
     2,
     1,
     2,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {{path_pop_and_expand_nodes, 0},
      {path_pop_and_expand_nodes, 20},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100},
      {path_pop_and_expand_nodes, 100}},
     0u,
     1u,
     0,
     92,
     30,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathPopAndExpandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathPopAndExpandChange path_pop_and_expand_changes[] = {
    {path_pop_and_expand_search, 24, 0x01},  {path_pop_and_expand_search, 52, 0x01},
    {path_pop_and_expand_search, 54, 0x01},  {path_pop_and_expand_search, 401, 0x04},
    {path_pop_and_expand_search, 405, 0x04}, {path_pop_and_expand_search, 24, 0x01},
    {path_pop_and_expand_search, 401, 0x01}, {path_pop_and_expand_search, 405, 0x01},
    {path_pop_and_expand_cells, 36, 0x02},   {path_pop_and_expand_search, 24, 0x01},
    {path_pop_and_expand_search, 52, 0x01},  {path_pop_and_expand_search, 54, 0x01},
    {path_pop_and_expand_search, 84, 0x00},  {path_pop_and_expand_search, 85, 0x00},
    {path_pop_and_expand_search, 86, 0x32},  {path_pop_and_expand_search, 401, 0x65},
    {path_pop_and_expand_search, 405, 0x65}, {path_pop_and_expand_search, 8, 0x00},
    {path_pop_and_expand_search, 9, 0x00},   {path_pop_and_expand_search, 10, 0x00},
    {path_pop_and_expand_search, 11, 0x00},  {path_pop_and_expand_search, 20, 0x00},
    {path_pop_and_expand_search, 52, 0x01},  {path_pop_and_expand_search, 54, 0x01},
    {path_pop_and_expand_search, 401, 0x01}, {path_pop_and_expand_search, 405, 0x01},
    {path_pop_and_expand_nodes, 0, 0xff},    {path_pop_and_expand_nodes, 1, 0xff},
    {path_pop_and_expand_nodes, 2, 0xff},    {path_pop_and_expand_nodes, 3, 0xff},
    {path_pop_and_expand_search, 8, 0x00},   {path_pop_and_expand_search, 9, 0x00},
    {path_pop_and_expand_search, 10, 0x00},  {path_pop_and_expand_search, 11, 0x00},
    {path_pop_and_expand_search, 20, 0x01},  {path_pop_and_expand_search, 52, 0x02},
    {path_pop_and_expand_search, 54, 0x02},  {path_pop_and_expand_search, 401, 0x01},
    {path_pop_and_expand_search, 405, 0x01}, {path_pop_and_expand_nodes, 0, 0xff},
    {path_pop_and_expand_nodes, 1, 0xff},    {path_pop_and_expand_nodes, 2, 0xff},
    {path_pop_and_expand_nodes, 3, 0xff},    {path_pop_and_expand_nodes, 20, 0x00},
    {path_pop_and_expand_heap, 0, 0x14},     {path_pop_and_expand_search, 24, 0x01},
    {path_pop_and_expand_search, 52, 0x01},  {path_pop_and_expand_search, 54, 0x01},
    {path_pop_and_expand_search, 401, 0x00}, {path_pop_and_expand_search, 402, 0x00},
    {path_pop_and_expand_search, 403, 0x00}, {path_pop_and_expand_search, 404, 0x80},
    {path_pop_and_expand_search, 405, 0x00}, {path_pop_and_expand_search, 406, 0x00},
    {path_pop_and_expand_search, 407, 0x00}, {path_pop_and_expand_search, 408, 0x80},
    {path_pop_and_expand_search, 24, 0x01},  {path_pop_and_expand_search, 52, 0x01},
    {path_pop_and_expand_search, 54, 0x01},  {path_pop_and_expand_search, 84, 0x4f},
    {path_pop_and_expand_search, 85, 0xd7},  {path_pop_and_expand_search, 401, 0x65},
    {path_pop_and_expand_search, 405, 0x65}, {path_pop_and_expand_search, 8, 0x03},
    {path_pop_and_expand_search, 9, 0x00},   {path_pop_and_expand_search, 10, 0x00},
    {path_pop_and_expand_search, 11, 0x00},  {path_pop_and_expand_search, 20, 0x05},
    {path_pop_and_expand_search, 401, 0x04}, {path_pop_and_expand_search, 405, 0x04},
    {path_pop_and_expand_nodes, 40, 0x00},   {path_pop_and_expand_nodes, 60, 0xff},
    {path_pop_and_expand_nodes, 61, 0xff},   {path_pop_and_expand_nodes, 62, 0xff},
    {path_pop_and_expand_nodes, 63, 0xff},   {path_pop_and_expand_nodes, 80, 0x01},
    {path_pop_and_expand_nodes, 100, 0x04},  {path_pop_and_expand_heap, 0, 0x28},
    {path_pop_and_expand_heap, 4, 0x50},     {path_pop_and_expand_heap, 16, 0x64},
    {path_pop_and_expand_cells, 0, 0x02},    {path_pop_and_expand_search, 8, 0x03},
    {path_pop_and_expand_search, 20, 0x03},  {path_pop_and_expand_search, 52, 0x02},
    {path_pop_and_expand_search, 54, 0x02},  {path_pop_and_expand_search, 401, 0x04},
    {path_pop_and_expand_search, 405, 0x04}, {path_pop_and_expand_nodes, 20, 0x00},
    {path_pop_and_expand_nodes, 40, 0x02},   {path_pop_and_expand_nodes, 60, 0x04},
    {path_pop_and_expand_heap, 0, 0x14},     {path_pop_and_expand_heap, 8, 0x28},
    {path_pop_and_expand_search, 12, 0x03},  {path_pop_and_expand_search, 20, 0x03},
    {path_pop_and_expand_search, 24, 0x00},  {path_pop_and_expand_search, 401, 0x04},
    {path_pop_and_expand_search, 405, 0x04}, {path_pop_and_expand_nodes, 0, 0x01},
    {path_pop_and_expand_nodes, 4, 0x02},    {path_pop_and_expand_nodes, 12, 0x00},
    {path_pop_and_expand_nodes, 18, 0x01},   {path_pop_and_expand_nodes, 20, 0x00},
    {path_pop_and_expand_nodes, 24, 0x03},   {path_pop_and_expand_nodes, 26, 0x01},
    {path_pop_and_expand_nodes, 32, 0x00},   {path_pop_and_expand_nodes, 38, 0x01},
    {path_pop_and_expand_nodes, 40, 0x02},   {path_pop_and_expand_nodes, 44, 0x01},
    {path_pop_and_expand_nodes, 46, 0x01},   {path_pop_and_expand_nodes, 58, 0x01},
    {path_pop_and_expand_heap, 0, 0x14},     {path_pop_and_expand_heap, 4, 0x00},
    {path_pop_and_expand_heap, 8, 0x28},     {path_pop_and_expand_cells, 36, 0x01},
    {path_pop_and_expand_cells, 37, 0x01},   {path_pop_and_expand_cells, 38, 0x02},
    {path_pop_and_expand_cells, 40, 0x01},   {path_pop_and_expand_cells, 44, 0x01},
    {path_pop_and_expand_cells, 45, 0x07},   {path_pop_and_expand_cells, 46, 0x01},
    {path_pop_and_expand_cells, 72, 0x02},   {path_pop_and_expand_marks, 0, 0x02},
};

enum PathPopAndExpandCalled : uint8_t {
    path_pop_and_expand_calls_terrain,
    path_pop_and_expand_calls_held
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathPopAndExpandCall {
    PathPopAndExpandCalled called{};
    uint8_t argument_count{};
    PathPopAndExpandRef arguments[4]{};
    PathPopAndExpandRef result{};
};

inline constexpr PathPopAndExpandCall path_pop_and_expand_calls[] = {
    {path_pop_and_expand_calls_terrain,
     4,
     {{path_pop_and_expand_search, 0}, {-1, 3}, {-1, 1}, {-1, 7}},
     {-1, 4}},
    {path_pop_and_expand_calls_held,
     3,
     {{path_pop_and_expand_search, 0}, {-1, 3}, {-1, 1}},
     {-1, 10}},
    {path_pop_and_expand_calls_terrain,
     4,
     {{path_pop_and_expand_search, 0}, {-1, 2}, {-1, 1}, {-1, 0}},
     {-1, 4}},
    {path_pop_and_expand_calls_held,
     3,
     {{path_pop_and_expand_search, 0}, {-1, 2}, {-1, 1}},
     {-1, 10}},
    {path_pop_and_expand_calls_terrain,
     4,
     {{path_pop_and_expand_search, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 4}},
    {path_pop_and_expand_calls_held,
     3,
     {{path_pop_and_expand_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 10}},
};
// End of reference cases jnxvggtjht.

// Reference cases, generated: set smhtppqhxh, 4 cases. Do not edit by hand.
enum PathTraceWaypointsBuffer : int8_t {
    path_trace_waypoints_search,
    path_trace_waypoints_cells,
    path_trace_waypoints_unit,
    path_trace_waypoints_nav,
    path_trace_waypoints_klass,
    path_trace_waypoints_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathTraceWaypointsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathTraceWaypointsCase {
    const char* name{};
    PathTraceWaypointsRef search_ref{};
    uint32_t mode{};
    PathTraceWaypointsRef search_cells_ptr{};
    int32_t search_width{};
    int32_t search_height{};
    int16_t search_start_x{};
    int16_t search_start_y{};
    int16_t search_found_x{};
    int16_t search_found_y{};
    int32_t search_result{};
    int32_t search_near{};
    int32_t search_beyond{};
    PathTraceWaypointsRef search_unit_ptr{};
    PathTraceWaypointsRef search_goal_ptr{};
    PathTraceWaypointsRef search_class_ptr{};
    uint8_t cells_d209{};
    uint8_t cells_d301{};
    uint8_t cells_d305{};
    uint8_t cells_d309{};
    uint8_t cells_d393{};
    uint8_t cells_d397{};
    uint8_t cells_d405{};
    uint8_t cells_d493{};
    uint8_t cells_d497{};
    uint8_t cells_d501{};
    uint8_t cells_d593{};
    uint8_t cells_d689{};
    uint8_t cells_d785{};
    uint8_t cells_d2005{};
    uint8_t cells_d2097{};
    uint8_t cells_d2101{};
    uint8_t cells_d2193{};
    uint8_t cells_d2197{};
    uint8_t cells_d2289{};
    uint8_t cells_d2293{};
    uint8_t cells_d2385{};
    uint8_t cells_d2389{};
    uint8_t cells_d2481{};
    uint8_t cells_d2485{};
    uint8_t cells_d2577{};
    uint8_t cells_d2581{};
    uint8_t cells_d2673{};
    uint8_t cells_d2677{};
    uint8_t cells_d2769{};
    uint8_t cells_d2773{};
    uint8_t cells_d2865{};
    uint8_t cells_d2869{};
    uint8_t cells_d2961{};
    uint8_t cells_d2965{};
    uint8_t cells_d3057{};
    uint8_t cells_d3061{};
    uint8_t cells_d3153{};
    uint8_t cells_d3157{};
    uint8_t cells_d3249{};
    uint8_t cells_d3253{};
    uint8_t cells_d3345{};
    uint8_t cells_d3349{};
    uint8_t cells_d3441{};
    uint8_t cells_d3445{};
    uint8_t cells_d3537{};
    uint8_t cells_d3541{};
    uint8_t cells_d3633{};
    uint8_t cells_d3637{};
    uint8_t cells_d3729{};
    uint8_t cells_d3733{};
    uint8_t cells_d3825{};
    uint8_t cells_d3829{};
    uint8_t cells_d3921{};
    uint8_t cells_d3925{};
    uint8_t cells_d4017{};
    uint8_t cells_d4021{};
    uint8_t cells_d4113{};
    uint8_t cells_d4117{};
    uint8_t cells_d4209{};
    uint8_t cells_d4213{};
    uint8_t cells_d4305{};
    uint8_t cells_d4309{};
    uint8_t cells_d4401{};
    uint8_t cells_d4405{};
    uint8_t cells_d4497{};
    uint8_t cells_d4501{};
    uint8_t cells_d4593{};
    uint8_t cells_d4597{};
    uint8_t cells_d4689{};
    uint8_t cells_d4693{};
    uint8_t cells_d4785{};
    uint8_t cells_d4789{};
    uint8_t cells_d4881{};
    uint8_t cells_d4885{};
    uint8_t cells_d4977{};
    uint8_t cells_d4981{};
    uint8_t cells_d5073{};
    uint8_t cells_d5077{};
    uint8_t cells_d5169{};
    uint8_t cells_d5173{};
    uint8_t cells_d5265{};
    uint8_t cells_d5269{};
    uint8_t cells_d5361{};
    uint8_t cells_d5365{};
    uint8_t cells_d5457{};
    uint8_t cells_d5461{};
    uint8_t cells_d5553{};
    uint8_t cells_d5557{};
    uint8_t cells_d5649{};
    uint8_t cells_d5653{};
    uint8_t cells_d5745{};
    uint8_t cells_d5749{};
    uint8_t cells_d5841{};
    uint8_t cells_mark{};
    uint8_t cells_d409{};
    uint8_t cells_d413{};
    uint8_t cells_d417{};
    uint8_t cells_d421{};
    uint8_t cells_d425{};
    uint8_t cells_d429{};
    uint8_t cells_d433{};
    uint8_t cells_d437{};
    uint8_t cells_d441{};
    uint8_t cells_d445{};
    uint8_t cells_d449{};
    uint8_t cells_d453{};
    uint8_t cells_d457{};
    uint8_t cells_d461{};
    uint8_t cells_d465{};
    uint8_t cells_open_mark{};
    uint32_t unit_route{};
    PathTraceWaypointsRef unit_definition_ptr{};
    int16_t klass_fx{};
    int16_t klass_fz{};
    uint8_t definition_speed{};
    /// Index into path_trace_waypoints_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathTraceWaypointsCase path_trace_waypoints_cases[] = {
    {"straight path at the near limit",
     {path_trace_waypoints_search, 0},
     0u,
     {path_trace_waypoints_cells, 0},
     24,
     64,
     4,
     4,
     20,
     4,
     0,
     0,
     0,
     {path_trace_waypoints_unit, 0},
     {path_trace_waypoints_nav, 0},
     {path_trace_waypoints_klass, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     6u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     64u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     6u,
     1u,
     0u,
     {path_trace_waypoints_definition, 0},
     1,
     2,
     3u,
     0,
     8},
    {"corner walk with a northward step",
     {path_trace_waypoints_search, 0},
     0u,
     {path_trace_waypoints_cells, 0},
     24,
     64,
     5,
     3,
     4,
     8,
     1,
     0,
     0,
     {path_trace_waypoints_unit, 0},
     {path_trace_waypoints_nav, 0},
     {path_trace_waypoints_klass, 0},
     2u,
     3u,
     0u,
     0u,
     3u,
     0u,
     0u,
     5u,
     0u,
     0u,
     5u,
     4u,
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     1,
     2,
     0u,
     8,
     15},
    {"longer than 64",
     {path_trace_waypoints_search, 0},
     0u,
     {path_trace_waypoints_cells, 0},
     24,
     64,
     20,
     20,
     20,
     60,
     0,
     0,
     0,
     {path_trace_waypoints_unit, 0},
     {path_trace_waypoints_nav, 0},
     {path_trace_waypoints_klass, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     6u,
     2u,
     4u,
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     3u,
     {-1, 0},
     1,
     2,
     0u,
     23,
     255},
    {"two ends",
     {path_trace_waypoints_search, 0},
     1u,
     {path_trace_waypoints_cells, 0},
     24,
     64,
     4,
     5,
     2,
     3,
     0,
     1,
     0,
     {path_trace_waypoints_unit, 0},
     {path_trace_waypoints_nav, 0},
     {path_trace_waypoints_klass, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     1,
     2,
     0u,
     278,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathTraceWaypointsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathTraceWaypointsChange path_trace_waypoints_changes[] = {
    {path_trace_waypoints_unit, 308, 0x02}, {path_trace_waypoints_nav, 12, 0x48},
    {path_trace_waypoints_nav, 14, 0x50},   {path_trace_waypoints_nav, 16, 0x48},
    {path_trace_waypoints_nav, 17, 0x01},   {path_trace_waypoints_nav, 18, 0x50},
    {path_trace_waypoints_nav, 268, 0x02},  {path_trace_waypoints_nav, 276, 0x09},
    {path_trace_waypoints_unit, 308, 0x0c}, {path_trace_waypoints_nav, 12, 0x58},
    {path_trace_waypoints_nav, 14, 0x40},   {path_trace_waypoints_nav, 16, 0x58},
    {path_trace_waypoints_nav, 18, 0x30},   {path_trace_waypoints_nav, 20, 0x48},
    {path_trace_waypoints_nav, 22, 0x30},   {path_trace_waypoints_nav, 24, 0x28},
    {path_trace_waypoints_nav, 26, 0x50},   {path_trace_waypoints_nav, 28, 0x48},
    {path_trace_waypoints_nav, 30, 0x70},   {path_trace_waypoints_nav, 32, 0x48},
    {path_trace_waypoints_nav, 34, 0x90},   {path_trace_waypoints_nav, 268, 0x06},
    {path_trace_waypoints_nav, 276, 0x09},  {path_trace_waypoints_unit, 308, 0x08},
    {path_trace_waypoints_nav, 12, 0x48},   {path_trace_waypoints_nav, 13, 0x01},
    {path_trace_waypoints_nav, 14, 0x50},   {path_trace_waypoints_nav, 15, 0x01},
    {path_trace_waypoints_nav, 16, 0x58},   {path_trace_waypoints_nav, 17, 0x01},
    {path_trace_waypoints_nav, 18, 0x50},   {path_trace_waypoints_nav, 19, 0x01},
    {path_trace_waypoints_nav, 20, 0x58},   {path_trace_waypoints_nav, 21, 0x01},
    {path_trace_waypoints_nav, 22, 0x60},   {path_trace_waypoints_nav, 23, 0x01},
    {path_trace_waypoints_nav, 24, 0x48},   {path_trace_waypoints_nav, 25, 0x01},
    {path_trace_waypoints_nav, 26, 0x60},   {path_trace_waypoints_nav, 27, 0x01},
    {path_trace_waypoints_nav, 28, 0x48},   {path_trace_waypoints_nav, 29, 0x01},
    {path_trace_waypoints_nav, 30, 0x70},   {path_trace_waypoints_nav, 31, 0x01},
    {path_trace_waypoints_nav, 32, 0x58},   {path_trace_waypoints_nav, 33, 0x01},
    {path_trace_waypoints_nav, 34, 0x70},   {path_trace_waypoints_nav, 35, 0x01},
    {path_trace_waypoints_nav, 36, 0x58},   {path_trace_waypoints_nav, 37, 0x01},
    {path_trace_waypoints_nav, 38, 0x80},   {path_trace_waypoints_nav, 39, 0x01},
    {path_trace_waypoints_nav, 40, 0x48},   {path_trace_waypoints_nav, 41, 0x01},
    {path_trace_waypoints_nav, 42, 0x80},   {path_trace_waypoints_nav, 43, 0x01},
    {path_trace_waypoints_nav, 44, 0x48},   {path_trace_waypoints_nav, 45, 0x01},
    {path_trace_waypoints_nav, 46, 0x90},   {path_trace_waypoints_nav, 47, 0x01},
    {path_trace_waypoints_nav, 48, 0x58},   {path_trace_waypoints_nav, 49, 0x01},
    {path_trace_waypoints_nav, 50, 0x90},   {path_trace_waypoints_nav, 51, 0x01},
    {path_trace_waypoints_nav, 52, 0x58},   {path_trace_waypoints_nav, 53, 0x01},
    {path_trace_waypoints_nav, 54, 0xa0},   {path_trace_waypoints_nav, 55, 0x01},
    {path_trace_waypoints_nav, 56, 0x48},   {path_trace_waypoints_nav, 57, 0x01},
    {path_trace_waypoints_nav, 58, 0xa0},   {path_trace_waypoints_nav, 59, 0x01},
    {path_trace_waypoints_nav, 60, 0x48},   {path_trace_waypoints_nav, 61, 0x01},
    {path_trace_waypoints_nav, 62, 0xb0},   {path_trace_waypoints_nav, 63, 0x01},
    {path_trace_waypoints_nav, 64, 0x58},   {path_trace_waypoints_nav, 65, 0x01},
    {path_trace_waypoints_nav, 66, 0xb0},   {path_trace_waypoints_nav, 67, 0x01},
    {path_trace_waypoints_nav, 68, 0x58},   {path_trace_waypoints_nav, 69, 0x01},
    {path_trace_waypoints_nav, 70, 0xc0},   {path_trace_waypoints_nav, 71, 0x01},
    {path_trace_waypoints_nav, 72, 0x48},   {path_trace_waypoints_nav, 73, 0x01},
    {path_trace_waypoints_nav, 74, 0xc0},   {path_trace_waypoints_nav, 75, 0x01},
    {path_trace_waypoints_nav, 76, 0x48},   {path_trace_waypoints_nav, 77, 0x01},
    {path_trace_waypoints_nav, 78, 0xd0},   {path_trace_waypoints_nav, 79, 0x01},
    {path_trace_waypoints_nav, 80, 0x58},   {path_trace_waypoints_nav, 81, 0x01},
    {path_trace_waypoints_nav, 82, 0xd0},   {path_trace_waypoints_nav, 83, 0x01},
    {path_trace_waypoints_nav, 84, 0x58},   {path_trace_waypoints_nav, 85, 0x01},
    {path_trace_waypoints_nav, 86, 0xe0},   {path_trace_waypoints_nav, 87, 0x01},
    {path_trace_waypoints_nav, 88, 0x48},   {path_trace_waypoints_nav, 89, 0x01},
    {path_trace_waypoints_nav, 90, 0xe0},   {path_trace_waypoints_nav, 91, 0x01},
    {path_trace_waypoints_nav, 92, 0x48},   {path_trace_waypoints_nav, 93, 0x01},
    {path_trace_waypoints_nav, 94, 0xf0},   {path_trace_waypoints_nav, 95, 0x01},
    {path_trace_waypoints_nav, 96, 0x58},   {path_trace_waypoints_nav, 97, 0x01},
    {path_trace_waypoints_nav, 98, 0xf0},   {path_trace_waypoints_nav, 99, 0x01},
    {path_trace_waypoints_nav, 100, 0x58},  {path_trace_waypoints_nav, 101, 0x01},
    {path_trace_waypoints_nav, 103, 0x02},  {path_trace_waypoints_nav, 104, 0x48},
    {path_trace_waypoints_nav, 105, 0x01},  {path_trace_waypoints_nav, 107, 0x02},
    {path_trace_waypoints_nav, 108, 0x48},  {path_trace_waypoints_nav, 109, 0x01},
    {path_trace_waypoints_nav, 110, 0x10},  {path_trace_waypoints_nav, 111, 0x02},
    {path_trace_waypoints_nav, 112, 0x58},  {path_trace_waypoints_nav, 113, 0x01},
    {path_trace_waypoints_nav, 114, 0x10},  {path_trace_waypoints_nav, 115, 0x02},
    {path_trace_waypoints_nav, 116, 0x58},  {path_trace_waypoints_nav, 117, 0x01},
    {path_trace_waypoints_nav, 118, 0x20},  {path_trace_waypoints_nav, 119, 0x02},
    {path_trace_waypoints_nav, 120, 0x48},  {path_trace_waypoints_nav, 121, 0x01},
    {path_trace_waypoints_nav, 122, 0x20},  {path_trace_waypoints_nav, 123, 0x02},
    {path_trace_waypoints_nav, 124, 0x48},  {path_trace_waypoints_nav, 125, 0x01},
    {path_trace_waypoints_nav, 126, 0x30},  {path_trace_waypoints_nav, 127, 0x02},
    {path_trace_waypoints_nav, 128, 0x58},  {path_trace_waypoints_nav, 129, 0x01},
    {path_trace_waypoints_nav, 130, 0x30},  {path_trace_waypoints_nav, 131, 0x02},
    {path_trace_waypoints_nav, 132, 0x58},  {path_trace_waypoints_nav, 133, 0x01},
    {path_trace_waypoints_nav, 134, 0x40},  {path_trace_waypoints_nav, 135, 0x02},
    {path_trace_waypoints_nav, 136, 0x48},  {path_trace_waypoints_nav, 137, 0x01},
    {path_trace_waypoints_nav, 138, 0x40},  {path_trace_waypoints_nav, 139, 0x02},
    {path_trace_waypoints_nav, 140, 0x48},  {path_trace_waypoints_nav, 141, 0x01},
    {path_trace_waypoints_nav, 142, 0x50},  {path_trace_waypoints_nav, 143, 0x02},
    {path_trace_waypoints_nav, 144, 0x58},  {path_trace_waypoints_nav, 145, 0x01},
    {path_trace_waypoints_nav, 146, 0x50},  {path_trace_waypoints_nav, 147, 0x02},
    {path_trace_waypoints_nav, 148, 0x58},  {path_trace_waypoints_nav, 149, 0x01},
    {path_trace_waypoints_nav, 150, 0x60},  {path_trace_waypoints_nav, 151, 0x02},
    {path_trace_waypoints_nav, 152, 0x48},  {path_trace_waypoints_nav, 153, 0x01},
    {path_trace_waypoints_nav, 154, 0x60},  {path_trace_waypoints_nav, 155, 0x02},
    {path_trace_waypoints_nav, 156, 0x48},  {path_trace_waypoints_nav, 157, 0x01},
    {path_trace_waypoints_nav, 158, 0x70},  {path_trace_waypoints_nav, 159, 0x02},
    {path_trace_waypoints_nav, 160, 0x58},  {path_trace_waypoints_nav, 161, 0x01},
    {path_trace_waypoints_nav, 162, 0x70},  {path_trace_waypoints_nav, 163, 0x02},
    {path_trace_waypoints_nav, 164, 0x58},  {path_trace_waypoints_nav, 165, 0x01},
    {path_trace_waypoints_nav, 166, 0x80},  {path_trace_waypoints_nav, 167, 0x02},
    {path_trace_waypoints_nav, 168, 0x48},  {path_trace_waypoints_nav, 169, 0x01},
    {path_trace_waypoints_nav, 170, 0x80},  {path_trace_waypoints_nav, 171, 0x02},
    {path_trace_waypoints_nav, 172, 0x48},  {path_trace_waypoints_nav, 173, 0x01},
    {path_trace_waypoints_nav, 174, 0x90},  {path_trace_waypoints_nav, 175, 0x02},
    {path_trace_waypoints_nav, 176, 0x58},  {path_trace_waypoints_nav, 177, 0x01},
    {path_trace_waypoints_nav, 178, 0x90},  {path_trace_waypoints_nav, 179, 0x02},
    {path_trace_waypoints_nav, 180, 0x58},  {path_trace_waypoints_nav, 181, 0x01},
    {path_trace_waypoints_nav, 182, 0xa0},  {path_trace_waypoints_nav, 183, 0x02},
    {path_trace_waypoints_nav, 184, 0x48},  {path_trace_waypoints_nav, 185, 0x01},
    {path_trace_waypoints_nav, 186, 0xa0},  {path_trace_waypoints_nav, 187, 0x02},
    {path_trace_waypoints_nav, 188, 0x48},  {path_trace_waypoints_nav, 189, 0x01},
    {path_trace_waypoints_nav, 190, 0xb0},  {path_trace_waypoints_nav, 191, 0x02},
    {path_trace_waypoints_nav, 192, 0x58},  {path_trace_waypoints_nav, 193, 0x01},
    {path_trace_waypoints_nav, 194, 0xb0},  {path_trace_waypoints_nav, 195, 0x02},
    {path_trace_waypoints_nav, 196, 0x58},  {path_trace_waypoints_nav, 197, 0x01},
    {path_trace_waypoints_nav, 198, 0xc0},  {path_trace_waypoints_nav, 199, 0x02},
    {path_trace_waypoints_nav, 200, 0x48},  {path_trace_waypoints_nav, 201, 0x01},
    {path_trace_waypoints_nav, 202, 0xc0},  {path_trace_waypoints_nav, 203, 0x02},
    {path_trace_waypoints_nav, 204, 0x48},  {path_trace_waypoints_nav, 205, 0x01},
    {path_trace_waypoints_nav, 206, 0xd0},  {path_trace_waypoints_nav, 207, 0x02},
    {path_trace_waypoints_nav, 208, 0x58},  {path_trace_waypoints_nav, 209, 0x01},
    {path_trace_waypoints_nav, 210, 0xd0},  {path_trace_waypoints_nav, 211, 0x02},
    {path_trace_waypoints_nav, 212, 0x58},  {path_trace_waypoints_nav, 213, 0x01},
    {path_trace_waypoints_nav, 214, 0xe0},  {path_trace_waypoints_nav, 215, 0x02},
    {path_trace_waypoints_nav, 216, 0x48},  {path_trace_waypoints_nav, 217, 0x01},
    {path_trace_waypoints_nav, 218, 0xe0},  {path_trace_waypoints_nav, 219, 0x02},
    {path_trace_waypoints_nav, 220, 0x48},  {path_trace_waypoints_nav, 221, 0x01},
    {path_trace_waypoints_nav, 222, 0xf0},  {path_trace_waypoints_nav, 223, 0x02},
    {path_trace_waypoints_nav, 224, 0x58},  {path_trace_waypoints_nav, 225, 0x01},
    {path_trace_waypoints_nav, 226, 0xf0},  {path_trace_waypoints_nav, 227, 0x02},
    {path_trace_waypoints_nav, 228, 0x58},  {path_trace_waypoints_nav, 229, 0x01},
    {path_trace_waypoints_nav, 231, 0x03},  {path_trace_waypoints_nav, 232, 0x48},
    {path_trace_waypoints_nav, 233, 0x01},  {path_trace_waypoints_nav, 235, 0x03},
    {path_trace_waypoints_nav, 236, 0x48},  {path_trace_waypoints_nav, 237, 0x01},
    {path_trace_waypoints_nav, 238, 0x10},  {path_trace_waypoints_nav, 239, 0x03},
    {path_trace_waypoints_nav, 240, 0x58},  {path_trace_waypoints_nav, 241, 0x01},
    {path_trace_waypoints_nav, 242, 0x10},  {path_trace_waypoints_nav, 243, 0x03},
    {path_trace_waypoints_nav, 244, 0x58},  {path_trace_waypoints_nav, 245, 0x01},
    {path_trace_waypoints_nav, 246, 0x20},  {path_trace_waypoints_nav, 247, 0x03},
    {path_trace_waypoints_nav, 248, 0x48},  {path_trace_waypoints_nav, 249, 0x01},
    {path_trace_waypoints_nav, 250, 0x20},  {path_trace_waypoints_nav, 251, 0x03},
    {path_trace_waypoints_nav, 252, 0x48},  {path_trace_waypoints_nav, 253, 0x01},
    {path_trace_waypoints_nav, 254, 0x30},  {path_trace_waypoints_nav, 255, 0x03},
    {path_trace_waypoints_nav, 256, 0x58},  {path_trace_waypoints_nav, 257, 0x01},
    {path_trace_waypoints_nav, 258, 0x30},  {path_trace_waypoints_nav, 259, 0x03},
    {path_trace_waypoints_nav, 260, 0x58},  {path_trace_waypoints_nav, 261, 0x01},
    {path_trace_waypoints_nav, 262, 0x40},  {path_trace_waypoints_nav, 263, 0x03},
    {path_trace_waypoints_nav, 264, 0x48},  {path_trace_waypoints_nav, 265, 0x01},
    {path_trace_waypoints_nav, 266, 0x40},  {path_trace_waypoints_nav, 267, 0x03},
    {path_trace_waypoints_nav, 268, 0x40},  {path_trace_waypoints_nav, 276, 0x09},
    {path_trace_waypoints_unit, 308, 0x01}, {path_trace_waypoints_nav, 12, 0x48},
    {path_trace_waypoints_nav, 14, 0x60},   {path_trace_waypoints_nav, 16, 0x28},
    {path_trace_waypoints_nav, 18, 0x40},   {path_trace_waypoints_nav, 268, 0x02},
    {path_trace_waypoints_nav, 276, 0x09},
};
// End of reference cases smhtppqhxh.

// Reference cases, generated: set jrkhqmyzmq, 8 cases. Do not edit by hand.
enum PathPrepareSearchBuffer : int8_t {
    path_prepare_search_search,
    path_prepare_search_nav,
    path_prepare_search_object,
    path_prepare_search_unit,
    path_prepare_search_motion,
    path_prepare_search_definition,
    path_prepare_search_seat,
    path_prepare_search_game,
    path_prepare_search_cells,
    path_prepare_search_marks,
    path_prepare_search_probe_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathPrepareSearchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathPrepareSearchCase {
    const char* name{};
    PathPrepareSearchRef search_ref{};
    PathPrepareSearchRef nav_ref{};
    PathPrepareSearchRef search_cells_ptr{};
    int32_t search_width{};
    int32_t search_height{};
    int32_t search_cell_count{};
    PathPrepareSearchRef search_marks_ptr{};
    PathPrepareSearchRef search_unit_ptr{};
    uint8_t search_seat_cursor{};
    int32_t search_stamp0{};
    int32_t search_move0{};
    PathPrepareSearchRef nav_word{};
    uint32_t object_blocked{};
    uint32_t object_probe{};
    PathPrepareSearchRef unit_motion_ptr{};
    int16_t unit_cell_x{};
    int16_t unit_cell_y{};
    int16_t unit_foot_x{};
    PathPrepareSearchRef unit_def_ptr{};
    PathPrepareSearchRef unit_seat_ptr{};
    uint32_t unit_route{};
    uint16_t motion_flags{};
    int32_t definition_water{};
    int32_t definition_road{};
    uint16_t definition_turn{};
    int16_t definition_min_water{};
    uint32_t definition_traits{};
    uint8_t seat_index{};
    uint32_t game_tick{};
    uint8_t cells_mark0{};
    uint8_t cells_mark8{};
    uint8_t cells_mark7{};
    uint32_t marks_word0{};
    uint32_t marks_word1{};
    int16_t probe_list_point[4]{};
    PathPrepareSearchRef game_ptr{};
    int32_t limit{};
    int32_t active0{};
    bool limit_written{};
    int32_t limit_after{};
    bool active0_written{};
    int32_t active0_after{};
    /// Index into path_prepare_search_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_prepare_search_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathPrepareSearchCase path_prepare_search_cases[] = {
    {"road",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     2048u,
     0,
     81920,
     100u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     0,
     23,
     0,
     5},
    {"water",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     4096u,
     32768,
     0,
     500u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     23,
     23,
     5,
     5},
    {"turn 200",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     0u,
     0,
     0,
     200u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     46,
     23,
     10,
     5},
    {"turn 201",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     0u,
     0,
     0,
     201u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     69,
     23,
     15,
     5},
    {"turn 999",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     0u,
     0,
     0,
     999u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     92,
     16,
     20,
     5},
    {"turn 1000",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     27,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     0u,
     0,
     0,
     1000u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     108,
     16,
     25,
     5},
    {"floater with two probes",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     16,
     16,
     256,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     1u,
     0,
     0,
     500u,
     1,
     524288u,
     0u,
     100u,
     17u,
     34u,
     15u,
     1u,
     1u,
     {6, 6, 2, 3},
     {path_prepare_search_game, 0},
     10,
     0,
     false,
     0,
     false,
     0,
     124,
     30,
     30,
     5},
    {"wrapped count at the minimum weight",
     {path_prepare_search_search, 0},
     {path_prepare_search_nav, 0},
     {path_prepare_search_cells, 0},
     8,
     8,
     64,
     {path_prepare_search_marks, 0},
     {path_prepare_search_unit, 0},
     0u,
     100,
     0,
     {path_prepare_search_object, 0},
     15997968u,
     14433040u,
     {path_prepare_search_motion, 0},
     1,
     1,
     4,
     {path_prepare_search_definition, 0},
     {path_prepare_search_seat, 0},
     15u,
     0u,
     0,
     0,
     200u,
     0,
     0u,
     0u,
     100u,
     17u,
     34u,
     0u,
     1u,
     0u,
     {0, 0, 0, 0},
     {path_prepare_search_game, 0},
     -2147483644,
     2147483647,
     false,
     0,
     false,
     0,
     154,
     22,
     35,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathPrepareSearchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathPrepareSearchChange path_prepare_search_changes[] = {
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 85, 0x80},  {path_prepare_search_search, 86, 0x01},
    {path_prepare_search_search, 105, 0x13}, {path_prepare_search_search, 107, 0x38},
    {path_prepare_search_search, 116, 0x50}, {path_prepare_search_search, 120, 0x78},
    {path_prepare_search_search, 124, 0xa0}, {path_prepare_search_search, 128, 0xc8},
    {path_prepare_search_search, 132, 0xa0}, {path_prepare_search_search, 136, 0x78},
    {path_prepare_search_search, 140, 0x50}, {path_prepare_search_search, 176, 0x2a},
    {path_prepare_search_search, 180, 0x88}, {path_prepare_search_search, 184, 0x07},
    {path_prepare_search_search, 188, 0x3c}, {path_prepare_search_search, 192, 0x1e},
    {path_prepare_search_search, 196, 0x08}, {path_prepare_search_search, 200, 0x64},
    {path_prepare_search_unit, 308, 0x00},   {path_prepare_search_cells, 0, 0x00},
    {path_prepare_search_marks, 0, 0x00},    {path_prepare_search_search, 48, 0x01},
    {path_prepare_search_search, 50, 0x01},  {path_prepare_search_search, 85, 0x80},
    {path_prepare_search_search, 86, 0x01},  {path_prepare_search_search, 105, 0x13},
    {path_prepare_search_search, 107, 0x38}, {path_prepare_search_search, 116, 0x4b},
    {path_prepare_search_search, 120, 0x70}, {path_prepare_search_search, 124, 0x96},
    {path_prepare_search_search, 128, 0xbb}, {path_prepare_search_search, 132, 0x96},
    {path_prepare_search_search, 136, 0x70}, {path_prepare_search_search, 140, 0x4b},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0x80},
    {path_prepare_search_search, 184, 0x06}, {path_prepare_search_search, 188, 0x30},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_marks, 0, 0x00},
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 85, 0x80},  {path_prepare_search_search, 86, 0x01},
    {path_prepare_search_search, 105, 0x13}, {path_prepare_search_search, 107, 0x38},
    {path_prepare_search_search, 116, 0x50}, {path_prepare_search_search, 120, 0x78},
    {path_prepare_search_search, 124, 0xa0}, {path_prepare_search_search, 128, 0xc8},
    {path_prepare_search_search, 132, 0xa0}, {path_prepare_search_search, 136, 0x78},
    {path_prepare_search_search, 140, 0x50}, {path_prepare_search_search, 176, 0x2a},
    {path_prepare_search_search, 180, 0x88}, {path_prepare_search_search, 184, 0x07},
    {path_prepare_search_search, 188, 0x30}, {path_prepare_search_search, 192, 0x18},
    {path_prepare_search_search, 196, 0x08}, {path_prepare_search_search, 200, 0x50},
    {path_prepare_search_unit, 308, 0x00},   {path_prepare_search_cells, 0, 0x00},
    {path_prepare_search_marks, 0, 0x00},    {path_prepare_search_search, 48, 0x01},
    {path_prepare_search_search, 50, 0x01},  {path_prepare_search_search, 85, 0x80},
    {path_prepare_search_search, 86, 0x01},  {path_prepare_search_search, 105, 0x13},
    {path_prepare_search_search, 107, 0x38}, {path_prepare_search_search, 116, 0x4f},
    {path_prepare_search_search, 120, 0x77}, {path_prepare_search_search, 124, 0x9f},
    {path_prepare_search_search, 128, 0xc7}, {path_prepare_search_search, 132, 0x9f},
    {path_prepare_search_search, 136, 0x77}, {path_prepare_search_search, 140, 0x4f},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0x87},
    {path_prepare_search_search, 184, 0x06}, {path_prepare_search_search, 188, 0x30},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_marks, 0, 0x00},
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 85, 0x80},  {path_prepare_search_search, 86, 0x01},
    {path_prepare_search_search, 105, 0x13}, {path_prepare_search_search, 107, 0x38},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0x10},
    {path_prepare_search_search, 184, 0x04}, {path_prepare_search_search, 188, 0x30},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_marks, 0, 0x00},
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 85, 0x80},  {path_prepare_search_search, 86, 0x01},
    {path_prepare_search_search, 105, 0x13}, {path_prepare_search_search, 107, 0x38},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0x10},
    {path_prepare_search_search, 184, 0x04}, {path_prepare_search_search, 188, 0x30},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_marks, 0, 0x00},
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 56, 0x02},  {path_prepare_search_search, 60, 0x03},
    {path_prepare_search_search, 86, 0x03},  {path_prepare_search_search, 105, 0x13},
    {path_prepare_search_search, 107, 0x38}, {path_prepare_search_search, 116, 0x32},
    {path_prepare_search_search, 120, 0x4b}, {path_prepare_search_search, 124, 0x64},
    {path_prepare_search_search, 128, 0x7d}, {path_prepare_search_search, 132, 0x64},
    {path_prepare_search_search, 136, 0x4b}, {path_prepare_search_search, 140, 0x32},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0xc7},
    {path_prepare_search_search, 181, 0x01}, {path_prepare_search_search, 184, 0x0a},
    {path_prepare_search_search, 188, 0x40}, {path_prepare_search_search, 189, 0x01},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_cells, 28, 0x00},
    {path_prepare_search_cells, 200, 0x04},  {path_prepare_search_cells, 408, 0x04},
    {path_prepare_search_marks, 0, 0x40},    {path_prepare_search_marks, 1, 0x10},
    {path_prepare_search_search, 48, 0x01},  {path_prepare_search_search, 50, 0x01},
    {path_prepare_search_search, 86, 0x01},  {path_prepare_search_search, 105, 0x13},
    {path_prepare_search_search, 107, 0x38}, {path_prepare_search_search, 116, 0x50},
    {path_prepare_search_search, 120, 0x78}, {path_prepare_search_search, 124, 0xa0},
    {path_prepare_search_search, 128, 0xc8}, {path_prepare_search_search, 132, 0xa0},
    {path_prepare_search_search, 136, 0x78}, {path_prepare_search_search, 140, 0x50},
    {path_prepare_search_search, 176, 0x2a}, {path_prepare_search_search, 180, 0x88},
    {path_prepare_search_search, 184, 0x07}, {path_prepare_search_search, 188, 0x30},
    {path_prepare_search_search, 192, 0x18}, {path_prepare_search_search, 196, 0x08},
    {path_prepare_search_search, 200, 0x50}, {path_prepare_search_unit, 308, 0x00},
    {path_prepare_search_cells, 0, 0x00},    {path_prepare_search_marks, 0, 0x00},
};

enum PathPrepareSearchCalled : uint8_t {
    path_prepare_search_calls_prime,
    path_prepare_search_calls_note,
    path_prepare_search_calls_blocked,
    path_prepare_search_calls_cost,
    path_prepare_search_calls_list_free,
    path_prepare_search_calls_restamp
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathPrepareSearchCall {
    PathPrepareSearchCalled called{};
    uint8_t argument_count{};
    PathPrepareSearchRef arguments[3]{};
    PathPrepareSearchRef result{};
};

inline constexpr PathPrepareSearchCall path_prepare_search_calls[] = {
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{path_prepare_search_probe_list, 0}}, {-1, 0}},
    {path_prepare_search_calls_prime,
     3,
     {{-1, 0}, {path_prepare_search_unit, 0}, {-1, 0}},
     {-1, 0}},
    {path_prepare_search_calls_note, 2, {{path_prepare_search_nav, 0}, {-2, 0}}, {-1, 0}},
    {path_prepare_search_calls_blocked,
     3,
     {{path_prepare_search_nav, 0}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {path_prepare_search_calls_cost,
     3,
     {{path_prepare_search_search, 0}, {-1, 1}, {-1, 1}},
     {-1, 42}},
    {path_prepare_search_calls_list_free, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases jrkhqmyzmq.

// Reference cases, generated: set zrqpqwkyyx, 9 cases. Do not edit by hand.
enum PathAdvanceSeatSearchesBuffer : int8_t {
    path_advance_seat_searches_search,
    path_advance_seat_searches_game,
    path_advance_seat_searches_unit,
    path_advance_seat_searches_holder,
    path_advance_seat_searches_modulus_owner
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathAdvanceSeatSearchesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathAdvanceSeatSearchesCase {
    const char* name{};
    PathAdvanceSeatSearchesRef search_ref{};
    int32_t divisor{};
    PathAdvanceSeatSearchesRef search_unit_ptr{};
    int32_t search_goal{};
    uint8_t search_seat_cursor{};
    PathAdvanceSeatSearchesRef search_cursor0{};
    int32_t search_numerator{};
    uint32_t game_tick{};
    uint16_t game_players{};
    int32_t game_p0_occupied{};
    PathAdvanceSeatSearchesRef game_p0_begin{};
    PathAdvanceSeatSearchesRef game_p0_end{};
    uint8_t game_p0_live{};
    uint8_t game_p0_status{};
    uint8_t game_p0_index{};
    int32_t game_p1_occupied{};
    uint8_t game_p1_live{};
    uint8_t game_p1_status{};
    uint8_t game_p1_index{};
    uint32_t unit_flags{};
    PathAdvanceSeatSearchesRef holder_owner{};
    int32_t modulus_owner_modulus{};
    PathAdvanceSeatSearchesRef game_ptr{};
    int32_t active0{};
    int32_t active1{};
    PathAdvanceSeatSearchesRef holder_ptr{};
    bool active0_written{};
    int32_t active0_after{};
    bool active1_written{};
    int32_t active1_after{};
    /// Index into path_advance_seat_searches_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathAdvanceSeatSearchesCase path_advance_seat_searches_cases[] = {
    {"divisor is not positive",
     {path_advance_seat_searches_search, 0},
     0,
     {-1, 0},
     0,
     9u,
     {-1, 0},
     20,
     100u,
     1u,
     1,
     {-1, 0},
     {-1, 0},
     0u,
     1u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     1,
     {path_advance_seat_searches_game, 0},
     1,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     0,
     0},
    {"no players",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     0u,
     {-1, 0},
     20,
     100u,
     0u,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     1,
     {path_advance_seat_searches_game, 0},
     0,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     0,
     0},
    {"no occupied seat",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     0u,
     {-1, 0},
     20,
     100u,
     1u,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     1,
     {path_advance_seat_searches_game, 0},
     0,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     0,
     2},
    {"modulus zero exhausts",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     9u,
     {-1, 0},
     20,
     100u,
     1u,
     1,
     {-1, 0},
     {-1, 0},
     0u,
     1u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     0,
     {path_advance_seat_searches_game, 0},
     1,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     2,
     2},
    {"share of zero rotates",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     9u,
     {-1, 0},
     20,
     100u,
     2u,
     0,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     1,
     0u,
     1u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     0,
     {path_advance_seat_searches_game, 0},
     0,
     1,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     4,
     2},
    {"one visit then the seat is exhausted",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     9u,
     {path_advance_seat_searches_unit, 0},
     20,
     100u,
     1u,
     1,
     {path_advance_seat_searches_unit, 0},
     {path_advance_seat_searches_unit, 0},
     0u,
     1u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     1,
     {path_advance_seat_searches_game, 0},
     1,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     6,
     3},
    {"a dead unit is released",
     {path_advance_seat_searches_search, 0},
     1,
     {path_advance_seat_searches_unit, 0},
     5,
     9u,
     {-1, 0},
     20,
     100u,
     1u,
     1,
     {-1, 0},
     {-1, 0},
     0u,
     1u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     0,
     {path_advance_seat_searches_game, 0},
     1,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     9,
     7},
    {"a held unit is released",
     {path_advance_seat_searches_search, 0},
     1,
     {path_advance_seat_searches_unit, 0},
     5,
     9u,
     {-1, 0},
     20,
     100u,
     1u,
     1,
     {-1, 0},
     {-1, 0},
     0u,
     1u,
     0u,
     0,
     0u,
     0u,
     0u,
     16781312u,
     {path_advance_seat_searches_modulus_owner, 0},
     0,
     {path_advance_seat_searches_game, 0},
     1,
     0,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     16,
     7},
    {"a live seat shares with a placing seat",
     {path_advance_seat_searches_search, 0},
     1,
     {-1, 0},
     0,
     9u,
     {path_advance_seat_searches_unit, 0},
     6,
     100u,
     2u,
     1,
     {path_advance_seat_searches_unit, 0},
     {path_advance_seat_searches_unit, 0},
     0u,
     2u,
     0u,
     1,
     1u,
     3u,
     1u,
     0u,
     {path_advance_seat_searches_modulus_owner, 0},
     1,
     {path_advance_seat_searches_game, 0},
     1,
     1,
     {path_advance_seat_searches_holder, 0},
     false,
     0,
     false,
     0,
     23,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathAdvanceSeatSearchesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathAdvanceSeatSearchesChange path_advance_seat_searches_changes[] = {
    {path_advance_seat_searches_search, 413, 0x01}, {path_advance_seat_searches_search, 421, 0x01},
    {path_advance_seat_searches_search, 276, 0x00}, {path_advance_seat_searches_search, 413, 0x01},
    {path_advance_seat_searches_search, 276, 0x01}, {path_advance_seat_searches_search, 413, 0x01},
    {path_advance_seat_searches_search, 276, 0x00}, {path_advance_seat_searches_search, 361, 0x64},
    {path_advance_seat_searches_search, 413, 0x01}, {path_advance_seat_searches_search, 89, 0x00},
    {path_advance_seat_searches_search, 90, 0x00},  {path_advance_seat_searches_search, 91, 0x00},
    {path_advance_seat_searches_search, 100, 0x00}, {path_advance_seat_searches_search, 276, 0x00},
    {path_advance_seat_searches_search, 413, 0x01}, {path_advance_seat_searches_search, 425, 0x01},
    {path_advance_seat_searches_search, 89, 0x00},  {path_advance_seat_searches_search, 90, 0x00},
    {path_advance_seat_searches_search, 91, 0x00},  {path_advance_seat_searches_search, 100, 0x00},
    {path_advance_seat_searches_search, 276, 0x00}, {path_advance_seat_searches_search, 413, 0x01},
    {path_advance_seat_searches_search, 425, 0x01}, {path_advance_seat_searches_search, 72, 0x07},
    {path_advance_seat_searches_search, 276, 0x00}, {path_advance_seat_searches_search, 317, 0xfa},
    {path_advance_seat_searches_search, 318, 0xff}, {path_advance_seat_searches_search, 319, 0xff},
    {path_advance_seat_searches_search, 320, 0xff}, {path_advance_seat_searches_search, 321, 0x05},
    {path_advance_seat_searches_search, 357, 0xff}, {path_advance_seat_searches_search, 358, 0xff},
    {path_advance_seat_searches_search, 359, 0xff}, {path_advance_seat_searches_search, 360, 0xff},
    {path_advance_seat_searches_search, 361, 0x64}, {path_advance_seat_searches_search, 413, 0x01},
};
// End of reference cases zrqpqwkyyx.

void paint_trace_directions(
    std::vector<map::SearchCell>& cells, const PathTraceWaypointsCase& item
) {
    cells[209 / 4].direction = item.cells_d209;
    cells[301 / 4].direction = item.cells_d301;
    cells[305 / 4].direction = item.cells_d305;
    cells[309 / 4].direction = item.cells_d309;
    cells[393 / 4].direction = item.cells_d393;
    cells[397 / 4].direction = item.cells_d397;
    cells[405 / 4].direction = item.cells_d405;
    cells[409 / 4].direction = item.cells_d409;
    cells[413 / 4].direction = item.cells_d413;
    cells[417 / 4].direction = item.cells_d417;
    cells[421 / 4].direction = item.cells_d421;
    cells[425 / 4].direction = item.cells_d425;
    cells[429 / 4].direction = item.cells_d429;
    cells[433 / 4].direction = item.cells_d433;
    cells[437 / 4].direction = item.cells_d437;
    cells[441 / 4].direction = item.cells_d441;
    cells[445 / 4].direction = item.cells_d445;
    cells[449 / 4].direction = item.cells_d449;
    cells[453 / 4].direction = item.cells_d453;
    cells[457 / 4].direction = item.cells_d457;
    cells[461 / 4].direction = item.cells_d461;
    cells[465 / 4].direction = item.cells_d465;
    cells[493 / 4].direction = item.cells_d493;
    cells[497 / 4].direction = item.cells_d497;
    cells[501 / 4].direction = item.cells_d501;
    cells[593 / 4].direction = item.cells_d593;
    cells[689 / 4].direction = item.cells_d689;
    cells[785 / 4].direction = item.cells_d785;
    cells[2005 / 4].direction = item.cells_d2005;
    cells[2097 / 4].direction = item.cells_d2097;
    cells[2101 / 4].direction = item.cells_d2101;
    cells[2193 / 4].direction = item.cells_d2193;
    cells[2197 / 4].direction = item.cells_d2197;
    cells[2289 / 4].direction = item.cells_d2289;
    cells[2293 / 4].direction = item.cells_d2293;
    cells[2385 / 4].direction = item.cells_d2385;
    cells[2389 / 4].direction = item.cells_d2389;
    cells[2481 / 4].direction = item.cells_d2481;
    cells[2485 / 4].direction = item.cells_d2485;
    cells[2577 / 4].direction = item.cells_d2577;
    cells[2581 / 4].direction = item.cells_d2581;
    cells[2673 / 4].direction = item.cells_d2673;
    cells[2677 / 4].direction = item.cells_d2677;
    cells[2769 / 4].direction = item.cells_d2769;
    cells[2773 / 4].direction = item.cells_d2773;
    cells[2865 / 4].direction = item.cells_d2865;
    cells[2869 / 4].direction = item.cells_d2869;
    cells[2961 / 4].direction = item.cells_d2961;
    cells[2965 / 4].direction = item.cells_d2965;
    cells[3057 / 4].direction = item.cells_d3057;
    cells[3061 / 4].direction = item.cells_d3061;
    cells[3153 / 4].direction = item.cells_d3153;
    cells[3157 / 4].direction = item.cells_d3157;
    cells[3249 / 4].direction = item.cells_d3249;
    cells[3253 / 4].direction = item.cells_d3253;
    cells[3345 / 4].direction = item.cells_d3345;
    cells[3349 / 4].direction = item.cells_d3349;
    cells[3441 / 4].direction = item.cells_d3441;
    cells[3445 / 4].direction = item.cells_d3445;
    cells[3537 / 4].direction = item.cells_d3537;
    cells[3541 / 4].direction = item.cells_d3541;
    cells[3633 / 4].direction = item.cells_d3633;
    cells[3637 / 4].direction = item.cells_d3637;
    cells[3729 / 4].direction = item.cells_d3729;
    cells[3733 / 4].direction = item.cells_d3733;
    cells[3825 / 4].direction = item.cells_d3825;
    cells[3829 / 4].direction = item.cells_d3829;
    cells[3921 / 4].direction = item.cells_d3921;
    cells[3925 / 4].direction = item.cells_d3925;
    cells[4017 / 4].direction = item.cells_d4017;
    cells[4021 / 4].direction = item.cells_d4021;
    cells[4113 / 4].direction = item.cells_d4113;
    cells[4117 / 4].direction = item.cells_d4117;
    cells[4209 / 4].direction = item.cells_d4209;
    cells[4213 / 4].direction = item.cells_d4213;
    cells[4305 / 4].direction = item.cells_d4305;
    cells[4309 / 4].direction = item.cells_d4309;
    cells[4401 / 4].direction = item.cells_d4401;
    cells[4405 / 4].direction = item.cells_d4405;
    cells[4497 / 4].direction = item.cells_d4497;
    cells[4501 / 4].direction = item.cells_d4501;
    cells[4593 / 4].direction = item.cells_d4593;
    cells[4597 / 4].direction = item.cells_d4597;
    cells[4689 / 4].direction = item.cells_d4689;
    cells[4693 / 4].direction = item.cells_d4693;
    cells[4785 / 4].direction = item.cells_d4785;
    cells[4789 / 4].direction = item.cells_d4789;
    cells[4881 / 4].direction = item.cells_d4881;
    cells[4885 / 4].direction = item.cells_d4885;
    cells[4977 / 4].direction = item.cells_d4977;
    cells[4981 / 4].direction = item.cells_d4981;
    cells[5073 / 4].direction = item.cells_d5073;
    cells[5077 / 4].direction = item.cells_d5077;
    cells[5169 / 4].direction = item.cells_d5169;
    cells[5173 / 4].direction = item.cells_d5173;
    cells[5265 / 4].direction = item.cells_d5265;
    cells[5269 / 4].direction = item.cells_d5269;
    cells[5361 / 4].direction = item.cells_d5361;
    cells[5365 / 4].direction = item.cells_d5365;
    cells[5457 / 4].direction = item.cells_d5457;
    cells[5461 / 4].direction = item.cells_d5461;
    cells[5553 / 4].direction = item.cells_d5553;
    cells[5557 / 4].direction = item.cells_d5557;
    cells[5649 / 4].direction = item.cells_d5649;
    cells[5653 / 4].direction = item.cells_d5653;
    cells[5745 / 4].direction = item.cells_d5745;
    cells[5749 / 4].direction = item.cells_d5749;
    cells[5841 / 4].direction = item.cells_d5841;
}

struct ByteSkip {
    uint32_t begin{};
    uint32_t end{};
};

[[nodiscard]] bool skipped(uint32_t offset, const ByteSkip* skips, int count) {
    for (int index = 0; index < count; ++index) {
        if (offset >= skips[index].begin && offset < skips[index].end) {
            return true;
        }
    }
    return false;
}

template <typename T>
[[nodiscard]] std::vector<unsigned char> snap_of(const T& value) {
    std::vector<unsigned char> bytes(sizeof value);
    std::memcpy(bytes.data(), &value, sizeof value);
    return bytes;
}

[[nodiscard]] std::vector<unsigned char> snap_bytes(const void* data, std::size_t size) {
    std::vector<unsigned char> bytes(size);
    if (size != 0) {
        std::memcpy(bytes.data(), data, size);
    }
    return bytes;
}

template <typename Change>
void expect_recorded(
    const char* name,
    int8_t id,
    const void* live,
    std::size_t size,
    const std::vector<unsigned char>& before,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    const ByteSkip* skips,
    int skip_count
) {
    std::vector<unsigned char> expected = before;
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != id) {
            continue;
        }
        if (change.offset >= size || skipped(change.offset, skips, skip_count)) {
            OA_CHECK(change.offset < size);
            continue;
        }
        expected[change.offset] = change.value;
    }
    const auto* bytes = static_cast<const unsigned char*>(live);
    for (std::size_t index = 0; index < size; ++index) {
        if (skipped(static_cast<uint32_t>(index), skips, skip_count)) {
            continue;
        }
        if (bytes[index] != expected[index]) {
            std::fprintf(
                stderr,
                "%s buffer %d offset %zu got %u want %u\n",
                name,
                static_cast<int>(id),
                index,
                bytes[index],
                expected[index]
            );
            OA_CHECK(bytes[index] == expected[index]);
            return;
        }
    }
}

/// Convert a resolved unit to its match slot, reserving zero for no unit.
[[nodiscard]] oa_ref32 slot_of(const UnitWindow& units, const KingdomsUnit* unit) {
    if (unit == nullptr || units.begin == nullptr || unit < units.begin || unit > units.end) {
        return 0;
    }
    return static_cast<oa_ref32>(unit - units.begin);
}

struct NodePack {
    std::vector<map::SearchNode> nodes{};
    std::vector<int32_t> heap{};

    void reset(std::size_t node_count, std::size_t heap_count) {
        nodes.assign(node_count, {});
        heap.assign(heap_count, 0);
    }

    [[nodiscard]] SearchStores
    stores(std::span<map::SearchCell> cells, std::span<uint32_t> touched) {
        return {cells, touched, nodes, heap};
    }
};

/// Checks the full argument list in sequence before answering the cell probe.
template <class Call, auto Terrain, auto Held>
struct ExpandAnswers {
    const Call* calls{};
    uint32_t cursor{};
    uint32_t end{};
    map::PathSearch* search{};
    int8_t owner{};

    int32_t take(void* object, int32_t x, int32_t y, int32_t direction, bool terrain) {
        if (cursor >= end) {
            OA_CHECK(cursor < end);
            return 0;
        }
        const auto& call = calls[cursor++];
        OA_CHECK(call.called == (terrain ? Terrain : Held));
        OA_CHECK(call.argument_count == (terrain ? 4 : 3));
        OA_CHECK(object == search);
        OA_CHECK(call.arguments[0].buffer == owner && call.arguments[0].offset == 0);
        OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == x);
        OA_CHECK(call.arguments[2].buffer == -1 && call.arguments[2].offset == y);
        if (terrain) {
            OA_CHECK(call.arguments[3].buffer == -1 && call.arguments[3].offset == direction);
        }
        OA_CHECK(call.result.buffer == -1);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t
    probe(void* context, map::PathSearch& object, int32_t x, int32_t y, int32_t direction) {
        return static_cast<ExpandAnswers*>(context)->take(&object, x, y, direction, true);
    }

    static uint32_t cost(void* context, void* object, uint32_t x, uint32_t y) {
        return static_cast<uint32_t>(static_cast<ExpandAnswers*>(context)->take(
            object, static_cast<int32_t>(x), static_cast<int32_t>(y), 0, false
        ));
    }
};

struct CallCount {
    int32_t terrain{};
};

int32_t count_terrain(void* context, map::PathSearch&, int32_t, int32_t, int32_t) {
    static_cast<CallCount*>(context)->terrain += 1;
    return 4;
}

uint32_t held_distance(void*, void*, uint32_t, uint32_t) {
    return 42u;
}

struct Freed {
    int calls{};
    uint32_t touched{};
    uint32_t cells{};
    uint32_t nodes{};
    uint32_t heap{};
};

void on_release(void* context, uint32_t touched, uint32_t cells, uint32_t nodes, uint32_t heap) {
    Freed& freed = *static_cast<Freed*>(context);
    freed.calls += 1;
    freed.touched = touched;
    freed.cells = cells;
    freed.nodes = nodes;
    freed.heap = heap;
}

void check_mark() {
    for (const PathMarkCellCase& item : path_mark_cell_cases) {
        map::PathSearch search{};
        search.width = item.search_width;
        search.height = item.search_height;
        std::vector<map::SearchCell> cells(64);
        std::vector<uint32_t> marks(4);
        cells[0].mark = item.cells_mark0;
        cells[17].mark = item.cells_mark17;
        marks[0] = item.marks_word0;
        const auto search_before = snap_of(search);
        const auto cells_before = snap_bytes(cells.data(), cells.size() * sizeof(map::SearchCell));
        const auto marks_before = snap_bytes(marks.data(), marks.size() * sizeof(uint32_t));
        path_mark_cell(search, cells, marks, item.x, item.y);
        expect_recorded(
            item.name,
            path_mark_cell_search,
            &search,
            sizeof search,
            search_before,
            path_mark_cell_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_mark_cell_cells,
            cells.data(),
            cells_before.size(),
            cells_before,
            path_mark_cell_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_mark_cell_marks,
            marks.data(),
            marks_before.size(),
            marks_before,
            path_mark_cell_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
    }
}

void check_budget() {
    for (const PathBudgetFromTickAgeCase& item : path_budget_from_tick_age_cases) {
        map::PathSearch search{};
        search.seat_cursor = item.search_seat_cursor;
        search.seat_stamp[0] = item.search_stamp0;
        search.retry = item.search_retry;
        KingdomsUnit unit{};
        Motion motion{};
        const Motion* motion_arg = nullptr;
        if (item.unit_motion_ptr.buffer >= 0) {
            unit.motion = 1;
            motion_arg = &motion;
        }
        KingdomsUnitDef definition{};
        definition.min_water_depth = item.definition_min_water;
        definition.trait_flags = item.definition_traits;
        KingdomsPlayer seat{};
        seat.index = item.seat_index;
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = item.game_tick;
        int32_t active[1] = {item.active0};
        int32_t out = item.out_value;
        const auto search_before = snap_of(search);
        const auto out_before = snap_of(out);
        path_budget_from_tick_age(
            search, unit, definition, motion_arg, seat, &out, *game, active, item.limit
        );
        expect_recorded(
            item.name,
            path_budget_from_tick_age_search,
            &search,
            sizeof search,
            search_before,
            path_budget_from_tick_age_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_budget_from_tick_age_out,
            &out,
            sizeof out,
            out_before,
            path_budget_from_tick_age_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
    }
}

void check_free() {
    for (const PathFreeSearchGridCase& item : path_free_search_grid_cases) {
        map::PathSearch search{};
        const uint32_t touched = item.search_marks_ptr.buffer < 0 ? 0u : 1u;
        const uint32_t cells = item.search_cells_ptr.buffer < 0 ? 0u : 2u;
        const uint32_t nodes = item.search_nodes_ptr.buffer < 0 ? 0u : 3u;
        const uint32_t heap = item.search_heap_ptr.buffer < 0 ? 0u : 4u;
        search.touched_slot = touched;
        search.cells_slot = cells;
        search.node_slot = nodes;
        search.heap_slot = heap;
        Freed freed{};
        GridReleaseHooks hooks{};
        hooks.context = &freed;
        hooks.release_blocks = on_release;
        const auto before = snap_of(search);
        path_free_search_grid(search, hooks);
        OA_CHECK(std::memcmp(&search, before.data(), sizeof search) == 0);
        OA_CHECK(freed.calls == 1);
        OA_CHECK(freed.touched == touched);
        OA_CHECK(freed.cells == cells);
        OA_CHECK(freed.nodes == nodes);
        OA_CHECK(freed.heap == heap);
        OA_CHECK(item.call_count == 4);
    }
}

void check_release() {
    for (const PathReleaseSearchCase& item : path_release_search_cases) {
        map::PathSearch search{};
        KingdomsUnit units[4]{};
        const UnitWindow window{units, units + 3};
        const ByteSkip pointers[] = {{0x58, 0x5c}, {0x6c, 0x70}};
        KingdomsUnit* unit_arg = nullptr;
        if (item.search_unit_ptr.buffer >= 0) {
            unit_arg = &units[3];
            search.unit_slot = slot_of(window, unit_arg);
        }
        search.goal_slot = item.search_goal_word;
        search.navigator = item.search_navigator_word;
        data::defs_movement::MovementClass klass{};
        ClassGrid grid{};
        data::defs_movement::MovementClass* klass_arg = nullptr;
        if (item.search_foot_ptr.buffer >= 0) {
            search.footprint = 1;
            klass.noted_unit = 7;
            klass_arg = &klass;
        }
        const auto before = snap_of(search);
        path_release_search(
            search, unit_arg, nullptr, klass_arg, klass_arg == nullptr ? nullptr : &grid
        );
        expect_recorded(
            item.name,
            path_release_search_search,
            &search,
            sizeof search,
            before,
            path_release_search_changes,
            item.first_change,
            item.change_count,
            pointers,
            2
        );
        OA_CHECK(search.unit_slot == 0);
        OA_CHECK(search.footprint == 0);
        if (klass_arg != nullptr) {
            OA_CHECK(klass.noted_unit == 0);
        }
    }
}

void check_release_match() {
    for (const PathReleaseSearchIfMatchCase& item : path_release_search_if_match_cases) {
        map::PathSearch search{};
        KingdomsUnit units[4]{};
        const UnitWindow window{units, units + 3};
        const ByteSkip pointers[] = {{0x58, 0x5c}, {0x6c, 0x70}};
        KingdomsUnit* unit_arg = nullptr;
        if (item.search_unit_ptr.buffer >= 0) {
            unit_arg = &units[3];
            search.unit_slot = slot_of(window, unit_arg);
        }
        search.goal_slot = item.search_goal_word;
        search.navigator = item.search_navigator_word;
        search.release_count = item.search_release_count;
        data::defs_movement::MovementClass klass{};
        ClassGrid grid{};
        data::defs_movement::MovementClass* klass_arg = nullptr;
        if (item.search_foot_ptr.buffer >= 0) {
            search.footprint = 1;
            klass.noted_unit = 7;
            klass_arg = &klass;
        }
        const auto before = snap_of(search);
        path_release_search_if_match(
            search, unit_arg, nullptr, item.goal, klass_arg, klass_arg == nullptr ? nullptr : &grid
        );
        expect_recorded(
            item.name,
            path_release_search_if_match_search,
            &search,
            sizeof search,
            before,
            path_release_search_if_match_changes,
            item.first_change,
            item.change_count,
            pointers,
            2
        );
        if (item.search_release_count == 0x7fffffff) {
            OA_CHECK(static_cast<uint32_t>(search.release_count) == 0x80000000u);
        }
        if (item.goal != item.search_goal_word) {
            OA_CHECK(search.unit_slot == slot_of(window, unit_arg));
            OA_CHECK(search.footprint == 1u);
        } else {
            OA_CHECK(search.unit_slot == 0);
            OA_CHECK(search.goal_slot == 0);
            OA_CHECK(search.navigator == 0);
            OA_CHECK(search.footprint == 0);
        }
        if (klass_arg != nullptr && item.call_count != 0) {
            OA_CHECK(klass.noted_unit == 0);
        }
        if (klass_arg == nullptr || item.call_count == 0) {
            OA_CHECK(klass_arg == nullptr || klass.noted_unit == 7);
        }
    }
}

/// Uses the node buffer as the origin for all heap entries, including
/// inactive slots. Every entry a case changes starts in that same buffer.
[[nodiscard]] std::vector<uint32_t> heap_offsets(const std::vector<int32_t>& heap) {
    std::vector<uint32_t> offsets;
    for (const auto slot : heap) {
        OA_CHECK(slot >= 0 && slot < 17);
        offsets.push_back(static_cast<uint32_t>(slot) * 20u);
    }
    return offsets;
}

/// Holds the complete before and after records for an expansion.
struct SearchReplay {
    map::PathSearch search{};
    NodePack pack{};
    std::vector<map::SearchCell> cells{};
    std::vector<uint32_t> marks = std::vector<uint32_t>(4);

    template <class Case>
    SearchReplay(const Case& item, std::size_t cell_count) : cells(cell_count) {
        search.node_slot = static_cast<uint32_t>(item.search_nodes_ptr.buffer);
        search.heap_slot = static_cast<uint32_t>(item.search_heap_ptr.buffer);
        search.cells_slot = static_cast<uint32_t>(item.search_cells_ptr.buffer);
        search.touched_slot = static_cast<uint32_t>(item.search_marks_ptr.buffer);
        search.free_head = item.search_free_head;
        search.node_high_water = item.search_node_high;
        search.node_capacity = item.search_node_cap;
        search.heap_count = item.search_heap_count;
        search.root_pending = item.search_root_pending;
        search.width = item.search_width;
        search.height = item.search_height;
        search.distance_weight = item.search_weight;
        pack.reset(17, 17);
        const int32_t positions[] = {
            item.nodes_n0_slot,
            item.nodes_n1_slot,
            item.nodes_n2_slot,
            item.nodes_n3_slot,
            item.nodes_n4_slot,
            item.nodes_n5_slot
        };
        const int32_t keys[] = {
            item.nodes_n0_key,
            item.nodes_n1_key,
            item.nodes_n2_key,
            item.nodes_n3_key,
            item.nodes_n4_key,
            item.nodes_n5_key
        };
        for (std::size_t i = 0; i < 6; ++i) {
            pack.nodes[i].heap_slot = positions[i];
            pack.nodes[i].key = keys[i];
            OA_CHECK(item.heap_slots[i].buffer == item.search_nodes_ptr.buffer);
            OA_CHECK(item.heap_slots[i].offset % 20 == 0);
            pack.heap[i] = static_cast<int32_t>(item.heap_slots[i].offset / 20);
        }
    }

    template <class Case, class Change>
    void check(const SearchReplay& before, const Case& item, const Change* changes) const {
        auto compare =
            [&](int8_t buffer, const void* live, const void* previous, std::size_t bytes) {
                expect_recorded(
                    item.name,
                    buffer,
                    live,
                    bytes,
                    snap_bytes(previous, bytes),
                    changes,
                    item.first_change,
                    item.change_count,
                    nullptr,
                    0
                );
            };
        compare(item.search_ref.buffer, &search, &before.search, sizeof search);
        compare(
            item.search_cells_ptr.buffer,
            cells.data(),
            before.cells.data(),
            cells.size() * sizeof(map::SearchCell)
        );
        compare(
            item.search_marks_ptr.buffer,
            marks.data(),
            before.marks.data(),
            marks.size() * sizeof(uint32_t)
        );
        compare(
            item.search_nodes_ptr.buffer,
            pack.nodes.data(),
            before.pack.nodes.data(),
            pack.nodes.size() * sizeof(map::SearchNode)
        );
        const auto offsets = heap_offsets(pack.heap);
        const auto old_offsets = heap_offsets(before.pack.heap);
        compare(
            item.search_heap_ptr.buffer,
            offsets.data(),
            old_offsets.data(),
            offsets.size() * sizeof(uint32_t)
        );
    }
};

using NeighborAnswers = ExpandAnswers<
    PathExpandNeighborCall,
    path_expand_neighbor_calls_terrain,
    path_expand_neighbor_calls_held>;

/// Growth keeps the owner's two spans in place. Check both reserve and
/// release pairs against the capacity and identities of those spans.
void check_grow(NeighborAnswers& answers, const SearchReplay& live) {
    OA_CHECK(live.search.node_capacity == 17);
    OA_CHECK(live.search.heap_count == 2);
    auto check_store = [&](int8_t buffer, int64_t stride) {
        if (answers.end - answers.cursor < 2) {
            OA_CHECK(answers.end - answers.cursor >= 2);
            return;
        }
        const auto& reserve = answers.calls[answers.cursor++];
        OA_CHECK(reserve.called == path_expand_neighbor_calls_reserve);
        OA_CHECK(reserve.argument_count == 1 && reserve.arguments[0].buffer == -1);
        OA_CHECK(reserve.arguments[0].offset == live.search.node_capacity * stride);
        OA_CHECK(reserve.result.buffer == buffer && reserve.result.offset == 0);
        const auto& release = answers.calls[answers.cursor++];
        OA_CHECK(release.called == path_expand_neighbor_calls_release);
        OA_CHECK(release.argument_count == 1);
        OA_CHECK(release.arguments[0].buffer == buffer && release.arguments[0].offset == 0);
        OA_CHECK(release.result.buffer == -1 && release.result.offset == 0);
    };
    check_store(path_expand_neighbor_nodes, 20);
    check_store(path_expand_neighbor_heap, 4);
}

void check_expand() {
    for (const PathExpandNeighborCase& item : path_expand_neighbor_cases) {
        SearchReplay live(item, 256);
        auto& search = live.search;
        search.cell_search_result = item.search_result_cost;
        for (int index = 0; index < 8; ++index) {
            search.turn_cost[index] = item.search_turn[index];
            search.move_cost[index] = item.search_move[index];
        }
        search.extra_cost = item.search_extra;
        search.depth_limit = item.search_depth_limit;
        search.cost_class_4 = item.search_cost4;
        search.cost_class_other = item.search_cost_other;
        search.cost_class_7 = item.search_cost7;
        search.cost_class_5 = item.search_cost5;
        live.cells[3 * 16 + 4] = {item.cells_c_mark, item.cells_c_dir, item.cells_c_node};
        live.pack.nodes[1].cost_so_far = item.nodes_n1_cost;
        live.pack.nodes[1].step_cost = item.nodes_n1_step;
        live.pack.nodes[4].cost_so_far = item.nodes_n4_cost;
        map::SearchNode parent{};
        parent.x = item.parent_px;
        parent.y = item.parent_py;
        parent.cost_so_far = item.parent_pcost;
        parent.depth = item.parent_pdepth;
        map::SearchCell cellarg{};
        cellarg.direction = item.cellarg_dir;
        cellarg.node_index = item.cellarg_node;
        NeighborAnswers answers{
            path_expand_neighbor_calls,
            item.first_call,
            item.first_call + item.call_count,
            &search,
            item.search_ref.buffer
        };
        TerrainClassHooks terrain{&answers, NeighborAnswers::probe};
        map::HeldCallHooks held{&answers, NeighborAnswers::cost};
        SearchStores stores = live.pack.stores(live.cells, live.marks);
        const auto before = live;
        const auto cell_before = snap_of(cellarg);
        const auto parent_before = snap_of(parent);
        path_expand_neighbor(search, stores, parent, cellarg, item.step, terrain, &search, held);
        if (search.node_capacity != before.search.node_capacity) {
            check_grow(answers, live);
        }
        OA_CHECK(answers.cursor == answers.end);
        live.check(before, item, path_expand_neighbor_changes);
        OA_CHECK(snap_of(parent) == parent_before);
        expect_recorded(
            item.name,
            path_expand_neighbor_cellarg,
            &cellarg,
            sizeof cellarg,
            cell_before,
            path_expand_neighbor_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
    }
}

void check_pop() {
    using PopAnswers = ExpandAnswers<
        PathPopAndExpandCall,
        path_pop_and_expand_calls_terrain,
        path_pop_and_expand_calls_held>;
    for (const PathPopAndExpandCase& item : path_pop_and_expand_cases) {
        SearchReplay live(item, 64);
        auto& search = live.search;
        search.neighbor_span = item.search_span;
        search.expand_count = item.search_expand_count;
        search.expand_total = item.search_expand_total;
        live.pack.nodes[0].x = item.nodes_n0_x;
        live.pack.nodes[0].y = item.nodes_n0_y;
        live.pack.nodes[1].x = item.nodes_n1_x;
        live.pack.nodes[1].y = item.nodes_n1_y;
        live.cells[1 * 8 + 1].mark = item.cells_goal_mark;
        live.cells[2 * 8 + 2].mark = item.cells_other_mark;
        PopAnswers answers{
            path_pop_and_expand_calls,
            item.first_call,
            item.first_call + item.call_count,
            &search,
            item.search_ref.buffer
        };
        TerrainClassHooks terrain{&answers, PopAnswers::probe};
        map::HeldCallHooks held{&answers, PopAnswers::cost};
        SearchStores stores = live.pack.stores(live.cells, live.marks);
        const auto before = live;
        const int32_t result = path_pop_and_expand(search, stores, terrain, &search, held);
        OA_CHECK(result == item.result);
        OA_CHECK(answers.cursor == answers.end);
        live.check(before, item, path_pop_and_expand_changes);
    }
}

void check_trace() {
    for (const PathTraceWaypointsCase& item : path_trace_waypoints_cases) {
        map::PathSearch search{};
        search.width = item.search_width;
        search.height = item.search_height;
        search.start_x = item.search_start_x;
        search.start_y = item.search_start_y;
        search.found_x = item.search_found_x;
        search.found_y = item.search_found_y;
        search.cell_search_result = item.search_result;
        search.class5_near_start = item.search_near;
        search.class5_beyond_start = item.search_beyond;
        std::vector<map::SearchCell> cells(
            static_cast<std::size_t>(item.search_width) *
            static_cast<std::size_t>(item.search_height)
        );
        paint_trace_directions(cells, item);
        cells[4 * 24 + 20].mark = item.cells_mark;
        cells[4 * 24 + 18].mark = item.cells_open_mark;
        KingdomsUnitDef definition{};
        definition.speed_byte = item.definition_speed;
        KingdomsUnit unit{};
        unit.flag_tail = item.unit_route;
        data::defs_movement::MovementClass klass{};
        klass.footprint_x = item.klass_fx;
        klass.footprint_z = item.klass_fz;
        KingdomsPlayer seat{};
        Navigator nav{};
        int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
        SeatChoice choice{};
        choice.seat = &seat;
        choice.definition = item.unit_definition_ptr.buffer >= 0 ? &definition : nullptr;
        choice.footprint_class = &klass;
        SearchCaller caller{};
        caller.navigator = &nav;
        caller.counts = counts;
        caller.units = UnitWindow{&unit, &unit};
        const auto search_before = snap_of(search);
        const auto cells_before = snap_bytes(cells.data(), cells.size() * sizeof(map::SearchCell));
        const auto unit_before = snap_of(unit);
        const auto nav_before = snap_of(nav);
        path_trace_waypoints(search, cells, &unit, choice, item.mode, caller);
        expect_recorded(
            item.name,
            path_trace_waypoints_search,
            &search,
            sizeof search,
            search_before,
            path_trace_waypoints_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_trace_waypoints_cells,
            cells.data(),
            cells_before.size(),
            cells_before,
            path_trace_waypoints_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_trace_waypoints_unit,
            &unit,
            sizeof unit,
            unit_before,
            path_trace_waypoints_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_trace_waypoints_nav,
            &nav,
            sizeof nav,
            nav_before,
            path_trace_waypoints_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
    }
}

// Reference cases, generated: set spvmjxnshv, 2 cases. Do not edit by hand.
enum PathTraceWaypointsDepthBuffer : int8_t {
    path_trace_waypoints_depth_search,
    path_trace_waypoints_depth_cells,
    path_trace_waypoints_depth_unit,
    path_trace_waypoints_depth_nav,
    path_trace_waypoints_depth_footprint,
    path_trace_waypoints_depth_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathTraceWaypointsDepthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathTraceWaypointsDepthCase {
    const char* name{};
    PathTraceWaypointsDepthRef self{};
    uint32_t mode{};
    PathTraceWaypointsDepthRef search_cells{};
    int32_t search_width{};
    int32_t search_height{};
    int16_t search_start_x{};
    int16_t search_start_y{};
    int16_t search_found_x{};
    int16_t search_found_y{};
    PathTraceWaypointsDepthRef search_unit{};
    PathTraceWaypointsDepthRef search_nav{};
    PathTraceWaypointsDepthRef search_footprint{};
    uint32_t cells_words[11]{};
    PathTraceWaypointsDepthRef unit_definition{};
    int16_t footprint_x{};
    int16_t footprint_y{};
    uint8_t definition_speed{};
    /// Index into path_trace_waypoints_depth_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathTraceWaypointsDepthCase path_trace_waypoints_depth_cases[] = {
    {"marked cell as far down as the limit",
     {path_trace_waypoints_depth_search, 0},
     0u,
     {path_trace_waypoints_depth_cells, 0},
     1,
     11,
     0,
     0,
     0,
     10,
     {path_trace_waypoints_depth_unit, 0},
     {path_trace_waypoints_depth_nav, 0},
     {path_trace_waypoints_depth_footprint, 0},
     {0u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1088u},
     {path_trace_waypoints_depth_definition, 0},
     1,
     2,
     5u,
     0,
     7},
    {"marked cell one nearer than the limit",
     {path_trace_waypoints_depth_search, 0},
     0u,
     {path_trace_waypoints_depth_cells, 0},
     1,
     11,
     0,
     0,
     0,
     10,
     {path_trace_waypoints_depth_unit, 0},
     {path_trace_waypoints_depth_nav, 0},
     {path_trace_waypoints_depth_footprint, 0},
     {0u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1024u, 1088u, 1024u},
     {path_trace_waypoints_depth_definition, 0},
     1,
     2,
     5u,
     7,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathTraceWaypointsDepthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathTraceWaypointsDepthChange path_trace_waypoints_depth_changes[] = {
    {path_trace_waypoints_depth_unit, 308, 0x02},
    {path_trace_waypoints_depth_nav, 12, 0x08},
    {path_trace_waypoints_depth_nav, 14, 0x10},
    {path_trace_waypoints_depth_nav, 16, 0x08},
    {path_trace_waypoints_depth_nav, 18, 0xb0},
    {path_trace_waypoints_depth_nav, 268, 0x02},
    {path_trace_waypoints_depth_nav, 276, 0x09},
    {path_trace_waypoints_depth_unit, 308, 0x01},
    {path_trace_waypoints_depth_nav, 12, 0x08},
    {path_trace_waypoints_depth_nav, 14, 0x10},
    {path_trace_waypoints_depth_nav, 16, 0x08},
    {path_trace_waypoints_depth_nav, 18, 0xb0},
    {path_trace_waypoints_depth_nav, 268, 0x02},
    {path_trace_waypoints_depth_nav, 276, 0x09},
};
// End of reference cases spvmjxnshv.

/// Walks a column whose marked cell lies at, then just inside, the near limit.
void check_trace_depth() {
    for (const PathTraceWaypointsDepthCase& item : path_trace_waypoints_depth_cases) {
        map::PathSearch search{};
        search.width = item.search_width;
        search.height = item.search_height;
        search.start_x = item.search_start_x;
        search.start_y = item.search_start_y;
        search.found_x = item.search_found_x;
        search.found_y = item.search_found_y;
        std::vector<map::SearchCell> cells;
        for (const uint32_t word : item.cells_words) {
            map::SearchCell cell{};
            cell.mark = static_cast<uint8_t>(word);
            cell.direction = static_cast<uint8_t>(word >> 8);
            cells.push_back(cell);
        }
        KingdomsUnitDef definition{};
        definition.speed_byte = item.definition_speed;
        KingdomsUnit unit{};
        data::defs_movement::MovementClass footprint{};
        footprint.footprint_x = item.footprint_x;
        footprint.footprint_z = item.footprint_y;
        KingdomsPlayer seat{};
        Navigator nav{};
        int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
        SeatChoice choice{};
        choice.seat = &seat;
        choice.definition = &definition;
        choice.footprint_class = &footprint;
        SearchCaller caller{};
        caller.navigator = &nav;
        caller.counts = counts;
        caller.units = UnitWindow{&unit, &unit};
        const auto check = [&](int8_t id, const auto& live, const auto& before) {
            expect_recorded(
                item.name,
                id,
                &live,
                sizeof live,
                before,
                path_trace_waypoints_depth_changes,
                item.first_change,
                item.change_count,
                nullptr,
                0
            );
        };
        const auto search_before = snap_of(search);
        const auto unit_before = snap_of(unit);
        const auto nav_before = snap_of(nav);
        path_trace_waypoints(search, cells, &unit, choice, item.mode, caller);
        check(path_trace_waypoints_depth_search, search, search_before);
        check(path_trace_waypoints_depth_unit, unit, unit_before);
        check(path_trace_waypoints_depth_nav, nav, nav_before);
    }
}

void check_prepare() {
    const ByteSkip navigator_word{0x68, 0x6c};
    for (const PathPrepareSearchCase& item : path_prepare_search_cases) {
        map::PathSearch search{};
        search.width = item.search_width;
        search.height = item.search_height;
        search.cell_count = item.search_cell_count;
        search.seat_cursor = item.search_seat_cursor;
        search.seat_stamp[0] = item.search_stamp0;
        search.move_cost[0] = item.search_move0;
        std::vector<map::SearchCell> cells(static_cast<std::size_t>(item.search_cell_count));
        std::vector<uint32_t> marks(4);
        cells[0].mark = item.cells_mark0;
        cells[7].mark = item.cells_mark7;
        cells[8].mark = item.cells_mark8;
        marks[0] = item.marks_word0;
        marks[1] = item.marks_word1;
        KingdomsUnit unit{};
        unit.motion = 1;
        unit.cell[0] = item.unit_cell_x;
        unit.cell[1] = item.unit_cell_y;
        unit.footprint_x = item.unit_foot_x;
        unit.flag_tail = item.unit_route;
        Motion motion{};
        motion.flags = item.motion_flags;
        KingdomsUnitDef definition{};
        definition.water_multiplier = item.definition_water;
        definition.road_multiplier = item.definition_road;
        definition.turn_rate = item.definition_turn;
        definition.min_water_depth = item.definition_min_water;
        definition.trait_flags = item.definition_traits;
        KingdomsPlayer seat{};
        seat.index = item.seat_index;
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = item.game_tick;
        int32_t active[OA_KINGDOMS_PLAYER_COUNT] = {};
        active[0] = item.active0;
        int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
        SeatChoice choice{};
        choice.navigator = 7;
        choice.motion = &motion;
        choice.definition = &definition;
        choice.seat = &seat;
        SearchCaller caller{};
        caller.counts = counts;
        caller.units = UnitWindow{&unit, &unit};
        caller.held_hooks.held_call = held_distance;
        caller.game = game.get();
        caller.active_counts = active;
        caller.path_count_limit = item.limit;
        const PathWaypoint probes[] = {
            {item.probe_list_point[0], item.probe_list_point[1]},
            {item.probe_list_point[2], item.probe_list_point[3]}
        };
        if (item.probe_list_point[0] != 0) {
            caller.probes = probes;
        }
        const auto search_before = snap_of(search);
        const auto unit_before = snap_of(unit);
        const auto cells_before = snap_bytes(cells.data(), cells.size() * sizeof(map::SearchCell));
        const auto marks_before = snap_bytes(marks.data(), marks.size() * sizeof(uint32_t));
        path_prepare_search(search, cells, marks, unit, choice, caller);
        expect_recorded(
            item.name,
            path_prepare_search_search,
            &search,
            sizeof search,
            search_before,
            path_prepare_search_changes,
            item.first_change,
            item.change_count,
            &navigator_word,
            1
        );
        expect_recorded(
            item.name,
            path_prepare_search_unit,
            &unit,
            sizeof unit,
            unit_before,
            path_prepare_search_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_prepare_search_cells,
            cells.data(),
            cells_before.size(),
            cells_before,
            path_prepare_search_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        expect_recorded(
            item.name,
            path_prepare_search_marks,
            marks.data(),
            marks_before.size(),
            marks_before,
            path_prepare_search_changes,
            item.first_change,
            item.change_count,
            nullptr,
            0
        );
        OA_CHECK(search.navigator == 7u);
        OA_CHECK(search.cell_search_phase == 0);
    }
}

void check_advance() {
    const ByteSkip unit_word{0x58, 0x5c};
    for (const PathAdvanceSeatSearchesCase& item : path_advance_seat_searches_cases) {
        map::PathSearch search{};
        search.seat_cursor = item.search_seat_cursor;
        search.goal_slot = static_cast<uint32_t>(item.search_goal);
        search.share_numerator = item.search_numerator;
        KingdomsUnit units[4]{};
        KingdomsUnit& unit = units[3];
        const UnitWindow window{units, units + 3};
        const auto slot = slot_of(window, &unit);
        search.unit_cursor[0] = item.search_cursor0.buffer >= 0 ? slot : 0;
        const bool held_unit = item.search_unit_ptr.buffer >= 0;
        search.unit_slot = held_unit ? slot : 0;
        unit.flags = item.unit_flags;
        SeatChoice choice{};
        std::vector<SeatWalk> walks(static_cast<std::size_t>(path_search_seats));
        for (SeatWalk& walk : walks) {
            walk.first_slot = slot;
            walk.last_slot = slot;
            walk.choices = std::span<const SeatChoice>(&choice, 1);
        }
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = item.game_tick;
        game->player_count = item.game_players;
        game->players[0].occupied = static_cast<uint32_t>(item.game_p0_occupied);
        game->players[0].units_live = item.game_p0_live;
        game->players[0].status = item.game_p0_status;
        game->players[0].index = item.game_p0_index;
        game->players[1].occupied = static_cast<uint32_t>(item.game_p1_occupied);
        game->players[1].units_live = item.game_p1_live;
        game->players[1].status = item.game_p1_status;
        game->players[1].index = item.game_p1_index;
        int32_t active[OA_KINGDOMS_PLAYER_COUNT] = {};
        active[0] = item.active0;
        active[1] = item.active1;
        int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
        std::vector<map::SearchCell> cells(8);
        std::vector<uint32_t> marks(1);
        NodePack pack{};
        pack.reset(2, 2);
        CallCount counted{};
        TerrainClassHooks terrain{};
        terrain.context = &counted;
        terrain.terrain_class = count_terrain;
        SearchCaller caller{};
        caller.counts = counts;
        caller.units = window;
        caller.game = game.get();
        caller.active_counts = active;
        caller.visit_modulus = item.modulus_owner_modulus;
        caller.walks = walks;
        SearchStores stores = pack.stores(cells, marks);
        const auto before = snap_of(search);
        path_advance_seat_searches(search, stores, item.divisor, caller, terrain);
        const ByteSkip* skips = held_unit ? &unit_word : nullptr;
        const int skip_count = held_unit ? 1 : 0;
        expect_recorded(
            item.name,
            path_advance_seat_searches_search,
            &search,
            sizeof search,
            before,
            path_advance_seat_searches_changes,
            item.first_change,
            item.change_count,
            skips,
            skip_count
        );
        if (held_unit) {
            OA_CHECK(search.unit_slot == 0);
        }
        OA_CHECK(counted.terrain == 0);
    }
}

void check_phase_and_limit() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 100;
    game->player_count = 1;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    KingdomsUnit units[2]{};
    KingdomsUnit& unit = units[1];
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.motion = 1;
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    unit.footprint_x = 4;
    Motion motion{};
    KingdomsUnitDef definition{};
    definition.turn_rate = 200;
    KingdomsPlayer seat{};
    SeatChoice choice{};
    choice.motion = &motion;
    choice.definition = &definition;
    choice.seat = &seat;
    choice.navigator = 7;
    std::vector<SeatWalk> walks(static_cast<std::size_t>(path_search_seats));
    for (SeatWalk& walk : walks) {
        walk.first_slot = 1;
        walk.last_slot = 1;
        walk.choices = std::span<const SeatChoice>(&choice, 1);
    }
    int32_t active[OA_KINGDOMS_PLAYER_COUNT] = {};
    active[0] = 1;
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
    std::vector<map::SearchCell> cells(64);
    std::vector<uint32_t> marks(4);
    NodePack pack{};
    pack.reset(4, 4);
    SearchCaller caller{};
    caller.counts = counts;
    caller.units = UnitWindow{units, &unit};
    caller.held_hooks.held_call = held_distance;
    caller.game = game.get();
    caller.active_counts = active;
    caller.path_count_limit = 10;
    caller.visit_modulus = 0;
    caller.walks = walks;
    map::PathSearch search{};
    search.width = 8;
    search.height = 8;
    search.cell_count = 64;
    search.seat_cursor = 0;
    search.seat_stamp[0] = 100;
    search.unit_slot = 1;
    search.share_numerator = 500;
    search.cell_search_phase = 3;
    SearchStores stores = pack.stores(cells, marks);
    TerrainClassHooks terrain{};
    path_advance_seat_searches(search, stores, 1, caller, terrain);
    OA_CHECK(search.stage == 1);
    OA_CHECK(search.cell_search_phase == 0);
    OA_CHECK(search.start_distance == 42);
    OA_CHECK(search.work_spent == 500);
    OA_CHECK(search.expand_count == 0);

    map::PathSearch limited{};
    limited.width = 8;
    limited.height = 8;
    limited.cell_count = 64;
    limited.seat_cursor = 0;
    limited.seat_stamp[0] = 100;
    limited.unit_slot = 1;
    limited.share_numerator = 1;
    limited.stage = 2;
    limited.heap_count = 1;
    limited.root_pending = 0;
    limited.expand_count = 0;
    limited.expand_limit = 0;
    limited.retry = 0;
    limited.neighbor_span = -1;
    pack.nodes[0].x = 1;
    pack.nodes[0].y = 1;
    pack.nodes[0].heap_slot = 0;
    pack.heap[0] = 0;
    cells[8 * 1 + 1].mark = 0;
    stores = pack.stores(cells, marks);
    path_advance_seat_searches(limited, stores, 1, caller, terrain);
    OA_CHECK(limited.expand_count == 0);
    OA_CHECK(limited.retry == 1);
}

void check_give_up() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 100;
    game->player_count = 1;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    KingdomsUnit units[2]{};
    KingdomsUnit& unit = units[1];
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    KingdomsPlayer seat{};
    Navigator nav{};
    SeatChoice choice{};
    choice.seat = &seat;
    std::vector<SeatWalk> walks(static_cast<std::size_t>(path_search_seats));
    for (SeatWalk& walk : walks) {
        walk.first_slot = 1;
        walk.last_slot = 1;
        walk.choices = std::span<const SeatChoice>(&choice, 1);
    }
    int32_t active[OA_KINGDOMS_PLAYER_COUNT] = {};
    active[0] = 1;
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
    std::vector<map::SearchCell> cells(4);
    std::vector<uint32_t> marks(1);
    NodePack pack{};
    pack.reset(2, 2);
    CallCount counted{};
    TerrainClassHooks terrain{};
    terrain.context = &counted;
    terrain.terrain_class = count_terrain;
    SearchCaller caller{};
    caller.navigator = &nav;
    caller.counts = counts;
    caller.units = UnitWindow{units, &unit};
    caller.game = game.get();
    caller.active_counts = active;
    caller.visit_modulus = 0;
    caller.walks = walks;
    map::PathSearch search{};
    search.seat_cursor = 0;
    search.unit_slot = 1;
    search.share_numerator = 20;
    search.stage = 2;
    search.retry = 3;
    search.heap_count = 0;
    search.root_pending = 0;
    search.expand_limit = 100;
    SearchStores stores = pack.stores(cells, marks);
    path_advance_seat_searches(search, stores, 1, caller, terrain);
    OA_CHECK(search.unit_slot == 0);
    OA_CHECK(search.retry == 3);
    OA_CHECK(nav.flags == 8);
    OA_CHECK(search.expand_count == 0);
    OA_CHECK(counted.terrain == 0);
    OA_CHECK(search.pass_count == 1);
}

struct GoalNotes {
    int32_t calls{};
    uint32_t bits{};
};

void count_goal(void* context, oa::kingdoms::oa_ref32, uint32_t bits) {
    GoalNotes& notes = *static_cast<GoalNotes*>(context);
    notes.calls += 1;
    notes.bits = bits;
}

int32_t pin_kind(void* context, map::PathSearch&, int32_t, int32_t, int32_t) {
    return *static_cast<const int32_t*>(context);
}

uint32_t pin_cost(void* context, void*, uint32_t, uint32_t) {
    return *static_cast<const uint32_t*>(context);
}

struct OpenGrid {
    map::PathSearch search{};
    std::vector<map::SearchCell> cells{256};
    std::vector<uint32_t> marks{4};
    NodePack pack{};
    int32_t kind{4};
    uint32_t held_cost{1};
    map::SearchNode parent{};

    OpenGrid() {
        pack.reset(8, 8);
        search.width = 16;
        search.height = 16;
        search.free_head = -1;
        search.node_capacity = 8;
        parent.x = 4;
        parent.y = 4;
    }

    void open(int32_t step) {
        map::SearchCell cellarg{};
        TerrainClassHooks terrain{};
        terrain.context = &kind;
        terrain.terrain_class = pin_kind;
        map::HeldCallHooks held{};
        held.context = &held_cost;
        held.held_call = pin_cost;
        SearchStores stores = pack.stores(cells, marks);
        path_expand_neighbor(search, stores, parent, cellarg, step, terrain, nullptr, held);
    }
};

struct Prepared {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    Motion motion{};
    Navigator nav{};
    GoalNotes notes{};
    int32_t active[OA_KINGDOMS_PLAYER_COUNT]{};
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT]{};
    SeatChoice choice{};
    SearchCaller caller{};
    map::PathSearch search{};
    std::vector<map::SearchCell> cells{64};
    std::vector<uint32_t> marks{4};

    Prepared() {
        game->sim_tick = 100;
        game->player_count = 1;
        unit.motion = 1;
        unit.cell[0] = 1;
        unit.cell[1] = 1;
        definition.turn_rate = 200;
        choice.motion = &motion;
        choice.definition = &definition;
        choice.seat = &seat;
        choice.navigator = 7;
        caller.navigator = &nav;
        caller.counts = counts;
        caller.units = UnitWindow{&unit, &unit};
        caller.game = game.get();
        caller.active_counts = active;
        caller.path_count_limit = 10;
        caller.held_hooks.held_call = held_distance;
        caller.navigator_hooks.context = &notes;
        caller.navigator_hooks.mark_goal = count_goal;
        search.width = 8;
        search.height = 8;
        search.cell_count = 64;
        search.seat_stamp[0] = 100;
    }

    void run() { path_prepare_search(search, cells, marks, unit, choice, caller); }
};

struct AdvanceRig {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    KingdomsUnit units[5]{};
    Motion motion{};
    SeatChoice choice{};
    std::vector<SeatWalk> walks{static_cast<std::size_t>(path_search_seats)};
    int32_t active[OA_KINGDOMS_PLAYER_COUNT]{};
    std::vector<map::SearchCell> cells{4};
    std::vector<uint32_t> marks{1};
    NodePack pack{};
    SearchCaller caller{};
    map::PathSearch search{};

    AdvanceRig() {
        game->player_count = 1;
        game->sim_tick = 10;
        game->players[0].occupied = 1;
        game->players[0].status = 1;
        game->players[0].index = 0;
        pack.reset(2, 2);
        choice.motion = &motion;
        for (SeatWalk& walk : walks) {
            walk.first_slot = 1;
            walk.last_slot = 1;
            walk.choices = std::span<const SeatChoice>(&choice, 1);
        }
        active[0] = 1;
        caller.game = game.get();
        caller.active_counts = active;
        caller.units = UnitWindow{units, units + 4};
        caller.walks = walks;
        caller.visit_modulus = 1;
        search.share_numerator = 40;
    }

    void go() {
        SearchStores stores = pack.stores(cells, marks);
        path_advance_seat_searches(search, stores, 1, caller, TerrainClassHooks{});
    }
};

// Reference cases, generated: set tgnxpqmmgp, 3 cases. Do not edit by hand.
enum SeatClaimBuffer : int8_t {
    seat_claim_search,
    seat_claim_game,
    seat_claim_unit,
    seat_claim_holder,
    seat_claim_modulus_owner,
    seat_claim_motion,
    seat_claim_path
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatClaimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatClaimCase {
    const char* name{};
    SeatClaimRef search_ref{};
    int32_t divisor{};
    SeatClaimRef search_unit_ptr{};
    SeatClaimRef search_goal{};
    uint8_t search_seat_cursor{};
    SeatClaimRef search_cursor0{};
    int32_t search_numerator{};
    uint32_t search_stamp0{};
    int32_t search_pass_count{};
    int32_t search_work_spent{};
    int32_t search_worked{};
    uint32_t game_tick{};
    uint16_t game_players{};
    int32_t game_p0_occupied{};
    SeatClaimRef game_p0_begin{};
    SeatClaimRef game_p0_end{};
    uint8_t game_p0_live{};
    uint8_t game_p0_status{};
    uint8_t game_p0_index{};
    int32_t game_p1_occupied{};
    uint8_t game_p1_live{};
    uint8_t game_p1_status{};
    uint8_t game_p1_index{};
    uint32_t unit_flags{};
    uint32_t unit_second_flags{};
    SeatClaimRef unit_second_motion{};
    SeatClaimRef holder_owner{};
    int32_t modulus_owner_modulus{};
    SeatClaimRef motion_path{};
    uint32_t motion_move_class{};
    uint32_t path_stamp{};
    uint8_t path_flags{};
    SeatClaimRef game_ptr{};
    int32_t active0{};
    int32_t active1{};
    SeatClaimRef holder_ptr{};
    bool active0_written{};
    int32_t active0_after{};
    bool active1_written{};
    int32_t active1_after{};
    /// Index into seat_claim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SeatClaimCase seat_claim_cases[] = {
    {"due",
     {seat_claim_search, 0},
     1,
     {-1, 0},
     {-1, 0},
     9u,
     {seat_claim_unit, 0},
     5,
     0u,
     0,
     0,
     0,
     100u,
     1u,
     1,
     {seat_claim_unit, 0},
     {seat_claim_unit, 46488},
     1u,
     3u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     16777216u,
     {seat_claim_motion, 0},
     {seat_claim_modulus_owner, 0},
     150,
     {seat_claim_path, 0},
     1u,
     85u,
     2u,
     {seat_claim_game, 0},
     1,
     0,
     {seat_claim_holder, 0},
     false,
     0,
     false,
     0,
     0,
     22},
    {"waiting",
     {seat_claim_search, 0},
     1,
     {-1, 0},
     {-1, 0},
     9u,
     {seat_claim_unit, 0},
     5,
     0u,
     0,
     0,
     0,
     100u,
     1u,
     1,
     {seat_claim_unit, 0},
     {seat_claim_unit, 46488},
     1u,
     3u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     16777216u,
     {seat_claim_motion, 0},
     {seat_claim_modulus_owner, 0},
     150,
     {seat_claim_path, 0},
     1u,
     86u,
     2u,
     {seat_claim_game, 0},
     1,
     0,
     {seat_claim_holder, 0},
     false,
     0,
     false,
     0,
     22,
     13},
    {"uncounted",
     {seat_claim_search, 0},
     1,
     {-1, 0},
     {-1, 0},
     9u,
     {seat_claim_unit, 0},
     5,
     0u,
     0,
     0,
     0,
     100u,
     1u,
     1,
     {seat_claim_unit, 0},
     {seat_claim_unit, 46488},
     1u,
     3u,
     0u,
     0,
     0u,
     0u,
     0u,
     0u,
     16777216u,
     {seat_claim_motion, 0},
     {seat_claim_modulus_owner, 0},
     150,
     {seat_claim_path, 0},
     1u,
     85u,
     1u,
     {seat_claim_game, 0},
     1,
     0,
     {seat_claim_holder, 0},
     false,
     0,
     false,
     0,
     35,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatClaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatClaimChange seat_claim_changes[] = {
    {seat_claim_search, 72, 0x07},  {seat_claim_search, 88, 0x38},  {seat_claim_search, 89, 0xb4},
    {seat_claim_search, 90, 0x01},  {seat_claim_search, 91, 0x38},  {seat_claim_search, 101, 0x6d},
    {seat_claim_search, 102, 0x02}, {seat_claim_search, 103, 0x38}, {seat_claim_search, 276, 0x00},
    {seat_claim_search, 277, 0x38}, {seat_claim_search, 278, 0xb4}, {seat_claim_search, 317, 0xfe},
    {seat_claim_search, 318, 0xff}, {seat_claim_search, 319, 0xff}, {seat_claim_search, 320, 0xff},
    {seat_claim_search, 357, 0xfe}, {seat_claim_search, 358, 0xff}, {seat_claim_search, 359, 0xff},
    {seat_claim_search, 360, 0xff}, {seat_claim_search, 413, 0x01}, {seat_claim_search, 417, 0x01},
    {seat_claim_path, 272, 0x64},   {seat_claim_search, 72, 0x07},  {seat_claim_search, 276, 0x00},
    {seat_claim_search, 277, 0x38}, {seat_claim_search, 278, 0xb4}, {seat_claim_search, 317, 0xfe},
    {seat_claim_search, 318, 0xff}, {seat_claim_search, 319, 0xff}, {seat_claim_search, 320, 0xff},
    {seat_claim_search, 357, 0xfe}, {seat_claim_search, 358, 0xff}, {seat_claim_search, 359, 0xff},
    {seat_claim_search, 360, 0xff}, {seat_claim_search, 413, 0x01}, {seat_claim_search, 72, 0x07},
    {seat_claim_search, 276, 0x00}, {seat_claim_search, 277, 0x38}, {seat_claim_search, 278, 0xb4},
    {seat_claim_search, 317, 0xfe}, {seat_claim_search, 318, 0xff}, {seat_claim_search, 319, 0xff},
    {seat_claim_search, 320, 0xff}, {seat_claim_search, 357, 0xfe}, {seat_claim_search, 358, 0xff},
    {seat_claim_search, 359, 0xff}, {seat_claim_search, 360, 0xff}, {seat_claim_search, 413, 0x01},
};
// End of reference cases tgnxpqmmgp.

/// A single visit can claim the second unit but cannot yet begin its route.
void check_live_path_claims() {
    for (const auto& row : seat_claim_cases) {
        AdvanceRig rig{};
        auto& player = rig.game->players[0];
        player.status = row.game_p0_status;
        player.units_live = row.game_p0_live;
        rig.game->sim_tick = row.game_tick;
        rig.search.share_numerator = row.search_numerator;
        rig.search.seat_cursor = row.search_seat_cursor;
        rig.search.unit_cursor[0] = 1;
        rig.caller.visit_modulus = row.modulus_owner_modulus;
        std::vector<KingdomsUnit> units(static_cast<size_t>(row.modulus_owner_modulus) + 1);
        rig.caller.units = {units.data(), &units.back()};
        rig.walks[0] = SeatWalk{1, static_cast<oa_ref32>(row.modulus_owner_modulus), {}};
        units[2].flags = row.unit_second_flags;
        units[2].motion = 1;
        rig.motion.movement_class = row.motion_move_class;
        Navigator path{};
        path.flags = row.path_flags;
        path.stamp = row.path_stamp;
        rig.choice.path = &path;
        rig.choice.goal = 1;
        rig.caller.context = &rig;
        rig.caller.resolve = [](void* context, KingdomsUnit& unit) {
            auto& test = *static_cast<AdvanceRig*>(context);
            OA_CHECK(&unit == test.caller.units.begin + 2);
            return test.choice;
        };
        auto expected = rig.search;
        auto expected_path = path;
        const std::span<std::byte> search_bytes = std::as_writable_bytes(std::span{&expected, 1});
        const std::span<std::byte> path_bytes =
            std::as_writable_bytes(std::span{&expected_path, 1});
        for (const auto& change :
             std::span{seat_claim_changes}.subspan(row.first_change, row.change_count)) {
            auto bytes = change.buffer == seat_claim_search ? search_bytes : path_bytes;
            OA_CHECK(change.buffer == seat_claim_search || change.buffer == seat_claim_path);
            OA_CHECK(change.offset < bytes.size());
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        // The cursor advanced one unit. The only local path occupies slot one.
        expected.unit_cursor[0] = 2;
        expected.unit_slot = expected.unit_slot ? 2u : 0u;
        expected.goal_slot = expected.goal_slot ? 1u : 0u;
        rig.go();
        OA_CHECK(std::memcmp(&expected, &rig.search, sizeof expected) == 0);
        OA_CHECK(std::memcmp(&expected_path, &path, sizeof path) == 0);
    }
}

void check_budget_edges() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 50;
    KingdomsUnit unit{};
    unit.motion = 1;
    Motion motion{};
    KingdomsUnitDef definition{};
    definition.min_water_depth = 3;
    KingdomsPlayer seat{};
    map::PathSearch search{};
    int32_t active[OA_KINGDOMS_PLAYER_COUNT]{};
    int32_t out = 0;
    path_budget_from_tick_age(search, unit, definition, &motion, seat, &out, *game, active, 10);
    OA_CHECK(out == 98304);
    definition.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    definition.min_water_depth = 0;
    search.seat_stamp[0] = 0;
    out = 0;
    path_budget_from_tick_age(search, unit, definition, &motion, seat, &out, *game, active, 10);
    OA_CHECK(out == 98304);
    definition.trait_flags = 0;
    search.seat_stamp[0] = 100;
    game->sim_tick = 400;
    out = 0;
    path_budget_from_tick_age(search, unit, definition, &motion, seat, &out, *game, active, 10);
    OA_CHECK(out == 9699328);
    game->sim_tick = 401;
    out = 0;
    path_budget_from_tick_age(search, unit, definition, &motion, seat, &out, *game, active, 10);
    OA_CHECK(out == 9699328);
}

void check_open_edges() {
    OpenGrid keyed{};
    keyed.search.move_cost[0] = 10;
    keyed.search.distance_weight = 0x10000;
    keyed.open(0);
    OA_CHECK(keyed.pack.nodes[0].cost_so_far == 10);
    OA_CHECK(keyed.pack.nodes[0].key == 11);
    OA_CHECK(keyed.pack.heap[0] == 0);

    OpenGrid steep{};
    steep.kind = 7;
    steep.search.cost_class_7 = 99;
    steep.search.cost_class_other = 11;
    steep.open(0);
    OA_CHECK(steep.pack.nodes[0].step_cost == 99);

    OpenGrid straight{};
    straight.search.extra_cost = 50;
    straight.search.depth_limit = 5;
    straight.open(0);
    OA_CHECK(straight.pack.nodes[0].cost_so_far == 0);

    OpenGrid limited{};
    limited.search.extra_cost = 50;
    limited.search.depth_limit = 3;
    limited.parent.depth = 3;
    limited.open(1);
    OA_CHECK(limited.pack.nodes[0].cost_so_far == 0);

    OpenGrid second{};
    second.search.heap_count = 1;
    second.search.node_high_water = 1;
    second.pack.heap[0] = 0;
    second.pack.nodes[0].heap_slot = 0;
    second.search.move_cost[0] = 10;
    second.open(0);
    OA_CHECK(second.pack.nodes[1].heap_slot == 1);
    OA_CHECK(second.pack.heap[1] == 1);

    OpenGrid rooted{};
    rooted.search.node_high_water = 1;
    rooted.search.root_pending = 1;
    rooted.search.heap_count = 1;
    rooted.pack.heap[0] = 0;
    rooted.pack.nodes[0].heap_slot = 0;
    rooted.open(0);
    OA_CHECK(rooted.search.root_pending == 0);
    OA_CHECK(rooted.pack.nodes[0].heap_slot == 0);

    OpenGrid cheaper{};
    cheaper.search.heap_count = 1;
    cheaper.search.node_high_water = 1;
    cheaper.cells[3 * 16 + 3].mark = 1;
    cheaper.cells[3 * 16 + 3].node_index = 0;
    cheaper.pack.nodes[0].cost_so_far = 100;
    cheaper.open(1);
    OA_CHECK(cheaper.pack.nodes[0].depth == 1);

    OpenGrid closed{};
    closed.cells[3 * 16 + 4].mark = 2;
    closed.cells[3 * 16 + 4].direction = 5;
    closed.cells[3 * 16 + 4].node_index = 0;
    closed.pack.nodes[0].cost_so_far = 100;
    closed.open(0);
    OA_CHECK(closed.pack.nodes[0].cost_so_far == 100);
    OA_CHECK(closed.cells[3 * 16 + 4].direction == 5);
    OA_CHECK(closed.cells[3 * 16 + 4].node_index == 0);
}

void check_pop_weight() {
    OpenGrid grid{};
    grid.search.expand_count = 99;
    grid.search.distance_weight = 5;
    grid.search.heap_count = 1;
    grid.pack.heap[0] = 0;
    grid.pack.nodes[0].x = 1;
    grid.pack.nodes[0].y = 1;
    grid.pack.nodes[0].heap_slot = 0;
    grid.cells[1 * 16 + 1].mark = 4;
    SearchStores stores = grid.pack.stores(grid.cells, grid.marks);
    const int32_t found = path_pop_and_expand(
        grid.search, stores, TerrainClassHooks{}, nullptr, map::HeldCallHooks{}
    );
    OA_CHECK(found == 1);
    OA_CHECK(grid.search.expand_count == 100);
    OA_CHECK(grid.search.distance_weight == 5);
}

void check_route_bits() {
    map::PathSearch search{};
    search.width = 4;
    search.height = 4;
    search.start_x = 1;
    search.start_y = 0;
    search.found_x = 1;
    search.found_y = 1;
    std::vector<map::SearchCell> cells(16);
    cells[1 * 4 + 1].mark = 0x40;
    cells[1 * 4 + 1].direction = 4;
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    definition.speed_byte = 10;
    data::defs_movement::MovementClass klass{};
    KingdomsPlayer seat{};
    Navigator nav{};
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT]{};
    SeatChoice choice{};
    choice.seat = &seat;
    choice.definition = &definition;
    choice.footprint_class = &klass;
    SearchCaller caller{};
    caller.navigator = &nav;
    caller.counts = counts;
    caller.units = UnitWindow{&unit, &unit};
    path_trace_waypoints(search, cells, &unit, choice, 0, caller);
    OA_CHECK(unit.flag_tail == 1u);

    unit.flag_tail = 1;
    cells[1 * 4 + 1].mark = 0x40;
    cells[1 * 4 + 1].direction = 4;
    path_trace_waypoints(search, cells, &unit, choice, 0, caller);
    OA_CHECK(unit.flag_tail == 3u);
}

void check_prepare_edges() {
    Prepared aged{};
    aged.game->sim_tick = 400;
    aged.search.turn_cost[0] = 9;
    aged.run();
    OA_CHECK(aged.search.distance_weight == 0x140000);
    OA_CHECK(aged.search.turn_cost[0] == 0);

    Prepared marked{};
    marked.cells.assign(300, {});
    marked.marks.assign(4, 0);
    marked.search.cell_count = 257;
    marked.marks[1] = 1u;
    marked.cells[256].mark = 9;
    marked.cells[257].mark = 7;
    marked.run();
    OA_CHECK(marked.cells[256].mark == 0);
    OA_CHECK(marked.cells[257].mark == 7);

    Prepared blocked{};
    blocked.caller.start_blocked = 1;
    blocked.run();
    OA_CHECK(blocked.notes.calls == 1);
    OA_CHECK(blocked.notes.bits == 0x1000u);

    Prepared outside{};
    outside.unit.cell[0] = 100;
    outside.run();
    OA_CHECK(outside.notes.calls == 1);
    OA_CHECK(outside.notes.bits == 0x2000u);
}

void check_release_without_footprint() {
    map::PathSearch search{};
    search.goal_slot = 4;
    search.unit_slot = 1;
    KingdomsUnit unit{};
    data::defs_movement::MovementClass klass{};
    klass.noted_unit = 7;
    ClassGrid grid{};
    path_release_search_if_match(search, &unit, nullptr, 4, &klass, &grid);
    OA_CHECK(klass.noted_unit == 7);
}

void check_seat_edges() {
    AdvanceRig visited{};
    SeatChoice choices[2]{};
    visited.walks[0] = SeatWalk{3, 4, choices};
    visited.motion.movement_class = 1;
    for (int i = 0; i < 2; ++i) {
        auto& unit = visited.units[i + 3];
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.motion = 1;
        choices[i].motion = &visited.motion;
        choices[i].goal = static_cast<oa_ref32>(10 + i);
    }
    visited.search.stage = 5;
    visited.search.unit_cursor[0] = 3;
    visited.search.share_numerator = 7;
    visited.go();
    OA_CHECK(visited.search.stage == 0);
    OA_CHECK(visited.search.unit_slot == slot_of(visited.caller.units, &visited.units[4]));
    OA_CHECK(visited.search.unit_cursor[0] == 4u);
    OA_CHECK(visited.search.goal_slot == 11u);
    OA_CHECK(visited.search.seat_stamp[0] == 0);
    OA_CHECK(visited.search.worked_count == 1);

    visited.search.unit_slot = 0;
    visited.go();
    OA_CHECK(visited.search.unit_slot == slot_of(visited.caller.units, &visited.units[3]));
    OA_CHECK(visited.search.unit_cursor[0] == 3u);
    OA_CHECK(visited.search.goal_slot == 10u);
    OA_CHECK(visited.search.seat_stamp[0] == 10);
    OA_CHECK(visited.search.worked_count == 2);

    AdvanceRig last_share{};
    last_share.search.share_numerator = 1;
    last_share.search.seat_cursor = 9;
    last_share.caller.visit_modulus = 0;
    last_share.go();
    OA_CHECK(last_share.search.seat_cursor == 0);
    OA_CHECK(last_share.search.work_budget == 0);
    OA_CHECK(last_share.search.seat_share[0] == 0);

    AdvanceRig idle{};
    idle.active[0] = 0;
    idle.go();
    OA_CHECK(idle.search.empty_count == 1);
    OA_CHECK(idle.search.work_budget == 0);
}

// Reference cases, generated: set rkmnjgpgqm, 2 cases. Do not edit by hand.
enum SeedBuffer : int8_t {
    seed_search,
    seed_cells,
    seed_touched,
    seed_unit,
    seed_definition,
    seed_game,
    seed_nodes,
    seed_heap,
    seed_navigator,
    seed_goal
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeedCase {
    const char* name{};
    SeedRef search_ref{};
    SeedRef search_cells{};
    int32_t search_width{};
    int32_t search_height{};
    int32_t search_cell_count{};
    SeedRef search_touched{};
    int16_t search_start_x{};
    int16_t search_start_y{};
    int32_t search_goal_x{};
    int32_t search_goal_y{};
    int32_t search_work_spent{};
    int32_t search_near{};
    int32_t search_beyond{};
    SeedRef search_unit{};
    int32_t search_phase{};
    int32_t search_best{};
    int32_t search_cur_x{};
    int32_t search_cur_y{};
    int32_t search_class4{};
    int32_t search_other{};
    int32_t search_class7{};
    int32_t search_probes{};
    int32_t search_probe_budget{};
    int32_t search_follow_x{};
    int32_t search_follow_y{};
    int32_t search_wall_x{};
    int32_t search_wall_y{};
    int32_t search_saved_x{};
    int32_t search_saved_y{};
    int32_t search_wall_dir{};
    int32_t search_wall_back{};
    int32_t search_wall_moved{};
    int32_t search_work_budget{};
    SeedRef search_nodes{};
    SeedRef search_heap{};
    int32_t search_free_head{};
    int32_t search_high_water{};
    int32_t search_capacity{};
    int32_t search_heap_count{};
    int32_t search_root_pending{};
    int32_t search_weight{};
    int32_t search_stage{};
    SeedRef search_goal_slot{};
    SeedRef search_navigator{};
    uint32_t search_footprint{};
    int32_t search_start_distance{};
    int32_t search_expand_limit{};
    int32_t search_expand_count{};
    int32_t search_seed_count{};
    int32_t search_retry{};
    uint8_t cells_goal_0{};
    uint8_t cells_goal_1{};
    uint8_t cells_goal_2{};
    uint8_t cells_goal_3{};
    uint16_t unit_heading{};
    SeedRef unit_definition{};
    uint8_t definition_speed{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    SeedRef game_ref{};
    /// Index into seed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeedCase seed_cases[] = {
    {"start is the goal",
     {seed_search, 0},
     {seed_cells, 0},
     64,
     64,
     4096,
     {seed_touched, 0},
     31,
     34,
     0,
     0,
     0,
     0,
     0,
     {seed_unit, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     1000,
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
     {seed_nodes, 0},
     {seed_heap, 0},
     5,
     7,
     16,
     3,
     0,
     65536,
     2,
     {seed_goal, 0},
     {seed_navigator, 0},
     119u,
     60,
     85,
     9,
     4,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {seed_definition, 0},
     2u,
     10,
     10,
     {seed_game, 0},
     0,
     10,
     0,
     4},
    {"distance not below the start",
     {seed_search, 0},
     {seed_cells, 0},
     64,
     64,
     4096,
     {seed_touched, 0},
     31,
     34,
     0,
     0,
     0,
     0,
     0,
     {seed_unit, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     1000,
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
     {seed_nodes, 0},
     {seed_heap, 0},
     5,
     7,
     16,
     3,
     0,
     65536,
     2,
     {seed_goal, 0},
     {seed_navigator, 0},
     119u,
     60,
     85,
     9,
     4,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {seed_definition, 0},
     2u,
     10,
     10,
     {seed_game, 0},
     10,
     5,
     4,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeedChange seed_changes[] = {
    {seed_search, 52, 0x1f},
    {seed_search, 54, 0x22},
    {seed_search, 64, 0xff},
    {seed_search, 65, 0xff},
    {seed_search, 66, 0xff},
    {seed_search, 67, 0xff},
    {seed_search, 72, 0x1e},
    {seed_search, 89, 0x00},
    {seed_search, 91, 0x00},
    {seed_search, 108, 0x00},
    {seed_search, 64, 0x3c},
    {seed_search, 89, 0x00},
    {seed_search, 91, 0x00},
    {seed_search, 108, 0x00},
    {seed_search, 204, 0x3c},
};

enum SeedCalled : uint8_t {
    seed_calls_pass,
    seed_calls_held,
    seed_calls_mark,
    seed_calls_walk,
    seed_calls_release,
    seed_calls_empty_path,
    seed_calls_block,
    seed_calls_free_block
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeedCall {
    SeedCalled called{};
    uint8_t argument_count{};
    SeedRef arguments[4]{};
    SeedRef result{};
};

inline constexpr SeedCall seed_calls[] = {
    {seed_calls_held, 3, {{seed_search, 0}, {-1, 31}, {-1, 34}}, {-1, 0}},
    {seed_calls_mark, 2, {{seed_navigator, 0}, {-1, 4096}}, {-1, 0}},
    {seed_calls_walk, 2, {{seed_search, 0}, {-1, 1}}, {-1, 0}},
    {seed_calls_release, 1, {{seed_search, 0}}, {-1, 0}},
    {seed_calls_held, 3, {{seed_search, 0}, {-1, 31}, {-1, 34}}, {-1, 60}},
    {seed_calls_pass, 4, {{seed_search, 0}, {-1, 31}, {-1, 34}, {-1, 0}}, {-1, 2}},
    {seed_calls_mark, 2, {{seed_navigator, 0}, {-1, 8192}}, {-1, 0}},
    {seed_calls_empty_path, 3, {{seed_goal, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {seed_calls_release, 1, {{seed_search, 0}}, {-1, 0}},
};
// End of reference cases rkmnjgpgqm.

/// Follow the map seed's recorded success and no-improvement paths through the
/// seat service. Each must return its result to the path selected for this unit.
void check_seat_seed(const SeedCase& sample) {
    const auto* sequence = seed_calls + sample.first_call;
    const bool reached = sequence[2].called == seed_calls_walk;
    AdvanceRig rig{};
    Navigator path{};
    path.unit = 1;
    path.goal = 7;
    path.flags = 3;
    KingdomsUnitDef definition{};
    data::defs_movement::MovementClass footprint{};
    ClassGrid grid{};
    rig.choice.footprint_class = &footprint;
    rig.choice.class_grid = &grid;
    rig.choice.path = &path;
    rig.choice.definition = &definition;
    rig.choice.seat = &rig.game->players[0];
    rig.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    rig.units[1].motion = 1;
    rig.search.stage = 1;
    rig.search.unit_slot = 1;
    rig.search.start_x = sample.search_start_x;
    rig.search.start_y = sample.search_start_y;
    rig.search.start_distance = sample.search_start_distance;
    rig.search.footprint = sample.search_footprint;
    rig.search.share_numerator = 30;
    rig.caller.visit_modulus = 0;
    rig.caller.counts = rig.active;
    rig.caller.context = &rig;
    rig.caller.resolve = [](void* context, KingdomsUnit& unit) {
        auto& pool = *static_cast<AdvanceRig*>(context);
        OA_CHECK(&unit == &pool.units[1]);
        return pool.choice;
    };

    struct Calls {
        Navigator* selected;
        const SeedCall* sequence;
        int distance_calls{};
        int probes{};
        int accepts{};
        uint32_t mark{};
    } calls{&path, sequence};

    rig.caller.held_hooks.context = &calls;
    rig.caller.held_hooks.held_call = [](void* context, void* held, uint32_t x, uint32_t z) {
        auto& trace = *static_cast<Calls*>(context);
        OA_CHECK(held == trace.selected);
        const auto& call = trace.sequence[0];
        OA_CHECK(call.called == seed_calls_held);
        OA_CHECK(x == call.arguments[1].offset && z == call.arguments[2].offset);
        ++trace.distance_calls;
        return static_cast<uint32_t>(call.result.offset);
    };
    rig.caller.navigator_hooks.context = &calls;
    rig.caller.navigator_hooks.mark_goal = [](void* context, oa_ref32 goal, uint32_t bits) {
        OA_CHECK(goal == 7);
        static_cast<Calls*>(context)->mark = bits;
    };
    rig.caller.path_hooks.context = &calls;
    rig.caller.path_hooks.goal_accepts =
        [](void* context, oa_ref32 goal, const KingdomsUnit* unit) {
            OA_CHECK(goal == 7 && unit != nullptr);
            ++static_cast<Calls*>(context)->accepts;
            return 1;
        };
    TerrainClassHooks terrain{};
    terrain.context = &calls;
    terrain.terrain_class =
        [](void* context, map::PathSearch&, int32_t x, int32_t z, int32_t direction) {
            auto& trace = *static_cast<Calls*>(context);
            const auto& call = trace.sequence[1];
            OA_CHECK(call.called == seed_calls_pass);
            OA_CHECK(x == call.arguments[1].offset && z == call.arguments[2].offset);
            OA_CHECK(direction == call.arguments[3].offset);
            ++trace.probes;
            return static_cast<int32_t>(call.result.offset);
        };
    SearchStores stores = rig.pack.stores(rig.cells, rig.marks);
    path_advance_seat_searches(rig.search, stores, 1, rig.caller, terrain);
    OA_CHECK(calls.distance_calls == 1);
    OA_CHECK(calls.probes == (reached ? 0 : 1));
    OA_CHECK(calls.accepts == (reached ? 0 : 1));
    const auto& mark = sequence[reached ? 1 : 2];
    OA_CHECK(mark.called == seed_calls_mark);
    OA_CHECK(calls.mark == mark.arguments[1].offset);
    const auto bytes = std::as_bytes(std::span(&rig.search, 1));
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto change = seed_changes[sample.first_change + i];
        OA_CHECK(change.buffer == seed_search);
        OA_CHECK(bytes[change.offset] == std::byte{change.value});
    }
    OA_CHECK(rig.search.unit_slot == 0 && rig.search.footprint == 0);
    OA_CHECK(rig.active[0] == 0);
    OA_CHECK(path.point_count == (reached ? 2 : 0));
    OA_CHECK(path.flags == (reached ? 9 : 8));
}

void check_retry_samples() {
    Prepared rig{};
    const PathWaypoint samples[]{{5, 2}, {2, 3}};
    rig.caller.probes = samples;
    rig.caller.prepare =
        [](void*, KingdomsUnit&, const SeatChoice&, bool last, SearchCaller& caller) {
            if (!last)
                caller.probes = caller.probes.first(1);
        };
    rig.search.retry = 2;
    rig.run();
    OA_CHECK(rig.search.goal_x == 5 && rig.search.goal_y == 2);
    rig.search.retry = 3;
    rig.run();
    OA_CHECK(rig.search.goal_x == 2 && rig.search.goal_y == 3);
}

void check_second_expand() {
    AdvanceRig rig{};
    rig.units[1].flags = 0x01000001u;
    rig.units[1].motion = 1;
    rig.search.unit_slot = 1;
    rig.search.stage = 2;
    rig.search.share_numerator = 15;
    rig.search.width = 16;
    rig.search.height = 16;
    rig.search.heap_count = 1;
    rig.search.node_capacity = 8;
    rig.search.free_head = -1;
    rig.search.node_high_water = 1;
    rig.search.expand_limit = 100;
    rig.search.neighbor_span = 0;
    rig.cells.assign(256, {});
    rig.marks.assign(4, 0);
    rig.pack.reset(8, 8);
    rig.pack.heap[0] = 0;
    rig.pack.nodes[0].x = 4;
    rig.pack.nodes[0].y = 4;
    rig.pack.nodes[0].heap_slot = 0;
    int32_t kind = 4;
    uint32_t cost = 10;
    TerrainClassHooks terrain{};
    terrain.context = &kind;
    terrain.terrain_class = pin_kind;
    rig.caller.held_hooks.context = &cost;
    rig.caller.held_hooks.held_call = pin_cost;
    SearchStores stores = rig.pack.stores(rig.cells, rig.marks);
    path_advance_seat_searches(rig.search, stores, 1, rig.caller, terrain);
    OA_CHECK(rig.search.expand_count == 2);
    OA_CHECK(rig.search.neighbor_span == 2);
    OA_CHECK(rig.search.work_spent == 20);
    OA_CHECK(rig.search.work_budget == -5);
    OA_CHECK(rig.search.seat_share[0] == -5);
}

void check_goal_work() {
    AdvanceRig rig{};
    rig.units[1].flags = 0x01000001u;
    rig.units[1].motion = 1;
    rig.search.unit_slot = 1;
    rig.search.stage = 2;
    rig.search.share_numerator = 60;
    rig.search.width = 2;
    rig.search.height = 2;
    rig.search.heap_count = 1;
    rig.search.expand_limit = 100;
    rig.cells[0].mark = 4;
    Navigator nav{};
    KingdomsPlayer player{};
    data::defs_movement::MovementClass footprint{};
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT]{};
    rig.choice.seat = &player;
    rig.choice.footprint_class = &footprint;
    ClassGrid grid{};
    rig.choice.class_grid = &grid;
    rig.caller.navigator = &nav;
    rig.caller.counts = counts;
    rig.go();
    OA_CHECK(rig.search.work_spent == 60);
    OA_CHECK(rig.search.work_budget == 0);
    OA_CHECK(rig.search.unit_slot == 0);
}

void check_pins() {
    OA_CHECK(path_free_search_grid_calls[0].argument_count == 1);
    OA_CHECK(path_release_search_calls[0].argument_count == 2);
    OA_CHECK(path_release_search_if_match_calls[0].argument_count == 2);
    OA_CHECK(path_prepare_search_calls[0].argument_count == 3);
    check_budget_edges();
    check_open_edges();
    check_pop_weight();
    check_route_bits();
    check_prepare_edges();
    check_release_without_footprint();
    check_seat_edges();
    check_retry_samples();
    for (const auto& sample : seed_cases)
        check_seat_seed(sample);
    check_second_expand();
    check_goal_work();
}

#ifndef _WIN32
map::PathSearch* death_search = nullptr;
KingdomsUnit* death_unit = nullptr;
KingdomsUnitDef* death_definition = nullptr;
KingdomsPlayer* death_seat = nullptr;
KingdomsGame* death_game = nullptr;
int32_t* death_counts = nullptr;
std::size_t death_count_slots = 0;
SeatChoice* death_choice = nullptr;
SearchCaller* death_caller = nullptr;
std::vector<map::SearchCell>* death_cells = nullptr;
std::vector<uint32_t>* death_marks = nullptr;

void call_mark_past() {
    std::span<map::SearchCell> cells{};
    std::span<uint32_t> marks{};
    path_mark_cell(*death_search, cells, marks, 0, 0);
}

void call_budget_null() {
    path_budget_from_tick_age(
        *death_search,
        *death_unit,
        *death_definition,
        nullptr,
        *death_seat,
        nullptr,
        *death_game,
        std::span<const int32_t>(death_counts, death_count_slots),
        10
    );
}

void call_active_past() {
    int32_t out = 0;
    path_budget_from_tick_age(
        *death_search,
        *death_unit,
        *death_definition,
        nullptr,
        *death_seat,
        &out,
        *death_game,
        std::span<const int32_t>(death_counts, death_count_slots),
        10
    );
}

void call_unset_terrain() {
    NodePack pack{};
    pack.reset(2, 2);
    SearchStores stores = pack.stores(*death_cells, *death_marks);
    map::SearchNode parent{};
    parent.x = 1;
    parent.y = 1;
    map::SearchCell cellarg{};
    TerrainClassHooks terrain{};
    map::HeldCallHooks held{};
    path_expand_neighbor(*death_search, stores, parent, cellarg, 0, terrain, nullptr, held);
}

void call_unset_release() {
    path_free_search_grid(*death_search, GridReleaseHooks{});
}

void call_unset_mark() {
    path_prepare_search(
        *death_search, *death_cells, *death_marks, *death_unit, *death_choice, *death_caller
    );
}

void call_missing_definition() {
    SeatChoice choice{};
    SearchCaller caller{};
    path_prepare_search(*death_search, *death_cells, *death_marks, *death_unit, choice, caller);
}

void call_active_nine() {
    AdvanceRig rig{};
    rig.caller.active_counts = std::span<const int32_t>(rig.active, 9);
    rig.go();
}

void call_seat_past() {
    AdvanceRig rig{};
    rig.search.seat_cursor = 10;
    rig.search.unit_slot = 1;
    rig.go();
}

void call_choice_short() {
    AdvanceRig rig{};
    rig.units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
    for (SeatWalk& walk : rig.walks) {
        walk.last_slot = 2;
    }
    rig.search.unit_slot = 2;
    rig.go();
}

void call_zero_first_slot() {
    AdvanceRig rig{};
    rig.walks[0].first_slot = 0;
    rig.search.unit_slot = 1;
    rig.go();
}

void call_held_outside_seat() {
    AdvanceRig rig{};
    rig.search.unit_slot = 2;
    rig.go();
}

void call_bad_cursor() {
    AdvanceRig rig{};
    rig.search.unit_cursor[0] = 2;
    rig.go();
}

void call_cursor_null() {
    AdvanceRig rig{};
    rig.caller.units = {};
    rig.search.unit_slot = 1;
    rig.go();
}

void call_step_eight() {
    OpenGrid grid{};
    grid.open(8);
}

void call_bad_trace_direction() {
    map::PathSearch search{};
    search.width = 2;
    search.found_x = 1;
    std::vector<map::SearchCell> cells(2);
    cells[1].direction = 8;
    path_trace_waypoints(search, cells, nullptr, SeatChoice{}, 0, SearchCaller{});
}

void call_route_without_unit() {
    map::PathSearch search{};
    search.class5_near_start = 1;
    std::vector<map::SearchCell> cells(1);
    SeatChoice choice{};
    SearchCaller caller{};
    path_trace_waypoints(search, cells, nullptr, choice, 1, caller);
}

void call_short_marks() {
    Prepared prepared;
    prepared.search.cell_count = 264;
    prepared.marks.resize(1);
    prepared.run();
}

void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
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
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_ends() {
    map::PathSearch search{};
    search.width = 4;
    search.height = 4;
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 1;
    int32_t one_count[1] = {0};
    death_search = &search;
    death_unit = &unit;
    death_definition = &definition;
    death_seat = &seat;
    death_game = game.get();
    death_counts = one_count;
    death_count_slots = 1;
    expect_program_end("not implemented: path grid\n", call_mark_past);
    expect_program_end("path_budget_from_tick_age: missing budget\n", call_budget_null);
    seat.index = 3;
    expect_program_end("path_budget_from_tick_age: missing active paths\n", call_active_past);

    std::vector<map::SearchCell> cells(16);
    std::vector<uint32_t> marks(1);
    death_cells = &cells;
    death_marks = &marks;
    expect_program_end("not implemented: terrain_class\n", call_unset_terrain);
    expect_program_end("not implemented: path_free_search_grid\n", call_unset_release);

    search.cell_count = 0;
    search.seat_cursor = 0;
    search.seat_stamp[0] = 1;
    seat.index = 0;
    int32_t active[OA_KINGDOMS_PLAYER_COUNT] = {};
    int32_t counts[OA_KINGDOMS_PLAYER_COUNT] = {};
    Motion motion{};
    Navigator nav{};
    SeatChoice choice{};
    choice.motion = &motion;
    choice.definition = &definition;
    choice.seat = &seat;
    SearchCaller caller{};
    caller.navigator = &nav;
    caller.counts = counts;
    caller.game = game.get();
    caller.active_counts = active;
    caller.path_count_limit = 10;
    caller.start_blocked = 1;
    death_choice = &choice;
    death_caller = &caller;
    caller.navigator = nullptr;
    expect_program_end("path_prepare_search: missing navigator\n", call_unset_mark);
    caller.navigator = &nav;
    expect_program_end("path_prepare_search: missing mark_goal\n", call_unset_mark);
    expect_program_end("path_prepare_search: missing definition\n", call_missing_definition);
    expect_program_end("not implemented: path marks\n", call_short_marks);
    expect_program_end("path_advance_seat_searches: missing active paths\n", call_active_nine);
    expect_program_end("path_advance_seat_searches: missing seat walks\n", call_seat_past);
    expect_program_end("path_advance_seat_searches: missing seat choices\n", call_choice_short);
    expect_program_end("path_advance_seat_searches: missing unit window\n", call_cursor_null);
    expect_program_end("path_advance_seat_searches: missing unit window\n", call_zero_first_slot);
    expect_program_end("path_advance_seat_searches: missing unit cursor\n", call_held_outside_seat);
    expect_program_end("path_advance_seat_searches: missing unit cursor\n", call_bad_cursor);
    expect_program_end("path_trace_waypoints: missing direction\n", call_bad_trace_direction);
    expect_program_end("path_expand_neighbor: missing direction\n", call_step_eight);
    expect_program_end("path_trace_waypoints: missing path unit\n", call_route_without_unit);
}
#endif

// Reference cases, generated: set mwwprmjkym, 2 cases. Do not edit by hand.
struct ClearPathsCase {
    int32_t count0{};
    int32_t count1{};
    int32_t count2{};
    int32_t count3{};
    int32_t count4{};
    int32_t count5{};
    int32_t count6{};
    int32_t count7{};
    int32_t count8{};
    int32_t count9{};
    bool count0_written{};
    int32_t count0_after{};
    bool count1_written{};
    int32_t count1_after{};
    bool count2_written{};
    int32_t count2_after{};
    bool count3_written{};
    int32_t count3_after{};
    bool count4_written{};
    int32_t count4_after{};
    bool count5_written{};
    int32_t count5_after{};
    bool count6_written{};
    int32_t count6_after{};
    bool count7_written{};
    int32_t count7_after{};
    bool count8_written{};
    int32_t count8_after{};
    bool count9_written{};
    int32_t count9_after{};
};

inline constexpr ClearPathsCase clear_paths_cases[] = {
    {1, 2,    3, 4,    5, 6,    7, 8,    9, 10,   true, 0,    true, 0,    true,
     0, true, 0, true, 0, true, 0, true, 0, true, 0,    true, 0,    true, 0},
    {0, 0,     0, 0,     0, 0,     0, 0,     0, 0,     false, 0,     false, 0,     false,
     0, false, 0, false, 0, false, 0, false, 0, false, 0,     false, 0,     false, 0},
};
// End of reference cases mwwprmjkym.

// Reference cases, generated: set hshztwnyyw, 4 cases. Do not edit by hand.
enum SearchStartBuffer : int8_t {
    search_start_game,
    search_start_search,
    search_start_cells,
    search_start_touched
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SearchStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SearchStartCase {
    uint32_t game_prior{};
    int32_t game_x{};
    int32_t game_y{};
    uint8_t cells_first{};
    uint8_t cells_middle{};
    SearchStartRef world{};
    int32_t count0{};
    int32_t count1{};
    int32_t count2{};
    int32_t count3{};
    int32_t count4{};
    int32_t count5{};
    int32_t count6{};
    int32_t count7{};
    int32_t count8{};
    int32_t count9{};
    bool count0_written{};
    int32_t count0_after{};
    bool count1_written{};
    int32_t count1_after{};
    bool count2_written{};
    int32_t count2_after{};
    bool count3_written{};
    int32_t count3_after{};
    bool count4_written{};
    int32_t count4_after{};
    bool count5_written{};
    int32_t count5_after{};
    bool count6_written{};
    int32_t count6_after{};
    bool count7_written{};
    int32_t count7_after{};
    bool count8_written{};
    int32_t count8_after{};
    bool count9_written{};
    int32_t count9_after{};
    /// Index into search_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into search_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SearchStartCase search_start_cases[] = {
    {4220953503u, 1,          1,           166u,       56u,        {search_start_game, 0},
     692004227,   277850830,  -1366576259, -396743940, -355911834, 2057675608,
     1003876275,  1520791253, -824263269,  262102850,  true,       0,
     true,        0,          true,        0,          true,       0,
     true,        0,          true,        0,          true,       0,
     true,        0,          true,        0,          true,       0,
     0,           33,         0,           4},
    {3043175442u, 16,         16,          189u,       74u,        {search_start_game, 0},
     1112027638,  -356971601, 111290828,   -404782174, 1316569263, 1740615209,
     -1291917292, 1298930485, -1655937070, 1751166521, true,       0,
     true,        0,          true,        0,          true,       0,
     true,        0,          true,        0,          true,       0,
     true,        0,          true,        0,          true,       0,
     33,          34,         4,           4},
    {3542345253u, 19,
     17,          109u,
     188u,        {search_start_game, 0},
     -1424622586, 765655188,
     -1832776865, -1502857474,
     -885836190,  579191898,
     453285484,   1305619577,
     780430377,   110975690,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     true,        0,
     67,          40,
     8,           4},
    {715585080u, 32,          32,         53u,        131u,        {search_start_game, 0},
     -41009704,  -336708937,  1435613195, 797837942,  -1133686794, -2115120494,
     1781652676, -1075835581, 2141491388, 1020677973, true,        0,
     true,       0,           true,       0,          true,        0,
     true,       0,           true,       0,          true,        0,
     true,       0,           true,       0,          true,        0,
     107,        4,           12,         1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SearchStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SearchStartChange search_start_changes[] = {
    {search_start_game, 106096, 0x00}, {search_start_game, 106097, 0xb0},
    {search_start_game, 106098, 0x01}, {search_start_game, 106099, 0x38},
    {search_start_search, 8, 0xff},    {search_start_search, 9, 0xff},
    {search_start_search, 10, 0xff},   {search_start_search, 11, 0xff},
    {search_start_search, 29, 0xb3},   {search_start_search, 30, 0x01},
    {search_start_search, 31, 0x38},   {search_start_search, 32, 0x01},
    {search_start_search, 36, 0x01},   {search_start_search, 40, 0x08},
    {search_start_search, 45, 0xc4},   {search_start_search, 46, 0x01},
    {search_start_search, 47, 0x38},   {search_start_search, 144, 0x10},
    {search_start_search, 148, 0x17},  {search_start_search, 152, 0x10},
    {search_start_search, 156, 0x17},  {search_start_search, 160, 0x10},
    {search_start_search, 164, 0x17},  {search_start_search, 168, 0x10},
    {search_start_search, 172, 0x17},  {search_start_search, 545, 0xe0},
    {search_start_search, 546, 0x2e},  {search_start_search, 549, 0xe0},
    {search_start_search, 550, 0x2e},  {search_start_touched, 0, 0x00},
    {search_start_touched, 1, 0x00},   {search_start_touched, 2, 0x00},
    {search_start_touched, 3, 0x00},   {search_start_game, 106096, 0x00},
    {search_start_game, 106097, 0xb0}, {search_start_game, 106098, 0x01},
    {search_start_game, 106099, 0x38}, {search_start_search, 8, 0xff},
    {search_start_search, 9, 0xff},    {search_start_search, 10, 0xff},
    {search_start_search, 11, 0xff},   {search_start_search, 29, 0xb3},
    {search_start_search, 30, 0x01},   {search_start_search, 31, 0x38},
    {search_start_search, 32, 0x10},   {search_start_search, 36, 0x10},
    {search_start_search, 41, 0x01},   {search_start_search, 45, 0xc4},
    {search_start_search, 46, 0x01},   {search_start_search, 47, 0x38},
    {search_start_search, 144, 0x10},  {search_start_search, 148, 0x17},
    {search_start_search, 152, 0x10},  {search_start_search, 156, 0x17},
    {search_start_search, 160, 0x10},  {search_start_search, 164, 0x17},
    {search_start_search, 168, 0x10},  {search_start_search, 172, 0x17},
    {search_start_search, 545, 0xe0},  {search_start_search, 546, 0x2e},
    {search_start_search, 549, 0xe0},  {search_start_search, 550, 0x2e},
    {search_start_cells, 0, 0x00},     {search_start_touched, 0, 0x00},
    {search_start_touched, 1, 0x00},   {search_start_touched, 2, 0x00},
    {search_start_touched, 3, 0x00},   {search_start_game, 106096, 0x00},
    {search_start_game, 106097, 0xb0}, {search_start_game, 106098, 0x01},
    {search_start_game, 106099, 0x38}, {search_start_search, 8, 0xff},
    {search_start_search, 9, 0xff},    {search_start_search, 10, 0xff},
    {search_start_search, 11, 0xff},   {search_start_search, 29, 0xb3},
    {search_start_search, 30, 0x01},   {search_start_search, 31, 0x38},
    {search_start_search, 32, 0x13},   {search_start_search, 36, 0x11},
    {search_start_search, 40, 0x48},   {search_start_search, 41, 0x01},
    {search_start_search, 45, 0xc4},   {search_start_search, 46, 0x01},
    {search_start_search, 47, 0x38},   {search_start_search, 144, 0x10},
    {search_start_search, 148, 0x17},  {search_start_search, 152, 0x10},
    {search_start_search, 156, 0x17},  {search_start_search, 160, 0x10},
    {search_start_search, 164, 0x17},  {search_start_search, 168, 0x10},
    {search_start_search, 172, 0x17},  {search_start_search, 545, 0xe0},
    {search_start_search, 546, 0x2e},  {search_start_search, 549, 0xe0},
    {search_start_search, 550, 0x2e},  {search_start_cells, 0, 0x00},
    {search_start_cells, 1024, 0x00},  {search_start_touched, 0, 0x00},
    {search_start_touched, 1, 0x00},   {search_start_touched, 2, 0x00},
    {search_start_touched, 3, 0x00},   {search_start_touched, 4, 0x00},
    {search_start_touched, 5, 0x00},   {search_start_touched, 6, 0x00},
    {search_start_touched, 7, 0x00},   {search_start_game, 106096, 0x00},
    {search_start_game, 106097, 0x00}, {search_start_game, 106098, 0x00},
    {search_start_game, 106099, 0x00},
};

enum SearchStartCalled : uint8_t {
    search_start_calls_reserve,
    search_start_calls_release,
    search_start_calls_marks
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SearchStartCall {
    SearchStartCalled called{};
    uint8_t argument_count{};
    SearchStartRef arguments[2]{};
    SearchStartRef result{};
};

inline constexpr SearchStartCall search_start_calls[] = {
    {search_start_calls_reserve, 1, {{-1, 555}}, {search_start_search, 0}},
    {search_start_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {search_start_calls_reserve, 1, {{-1, 32}}, {search_start_cells, 0}},
    {search_start_calls_marks, 2, {{-3, 0}, {-1, 4}}, {search_start_touched, 0}},
    {search_start_calls_reserve, 1, {{-1, 555}}, {search_start_search, 0}},
    {search_start_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {search_start_calls_reserve, 1, {{-1, 1024}}, {search_start_cells, 0}},
    {search_start_calls_marks, 2, {{-3, 0}, {-1, 4}}, {search_start_touched, 0}},
    {search_start_calls_reserve, 1, {{-1, 555}}, {search_start_search, 0}},
    {search_start_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {search_start_calls_reserve, 1, {{-1, 1312}}, {search_start_cells, 0}},
    {search_start_calls_marks, 2, {{-3, 0}, {-1, 8}}, {search_start_touched, 0}},
    {search_start_calls_reserve, 1, {{-1, 555}}, {-1, 0}},
};
// End of reference cases hshztwnyyw.

using Counts = std::array<int32_t, 10>;

template <class Case>
Counts initial_counts(const Case& c) {
    return {
        c.count0,
        c.count1,
        c.count2,
        c.count3,
        c.count4,
        c.count5,
        c.count6,
        c.count7,
        c.count8,
        c.count9
    };
}

template <class Case>
Counts final_counts(const Case& c) {
    return {
        c.count0_written ? c.count0_after : c.count0,
        c.count1_written ? c.count1_after : c.count1,
        c.count2_written ? c.count2_after : c.count2,
        c.count3_written ? c.count3_after : c.count3,
        c.count4_written ? c.count4_after : c.count4,
        c.count5_written ? c.count5_after : c.count5,
        c.count6_written ? c.count6_after : c.count6,
        c.count7_written ? c.count7_after : c.count7,
        c.count8_written ? c.count8_after : c.count8,
        c.count9_written ? c.count9_after : c.count9
    };
}

void check_search_start() {
    using oa::kingdoms::sim::movement::sim_alloc_ai_search;
    using oa::kingdoms::sim::movement::sim_zero_search_block;
    for (const auto& c : clear_paths_cases) {
        auto counts = initial_counts(c);
        sim_zero_search_block(counts);
        OA_CHECK(counts == final_counts(c));
    }
    for (const auto& c : search_start_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->map_tiles_x = c.game_x;
        game->map_tiles_y = c.game_y;
        game->ai_search = c.game_prior;
        map::PathSearch search{};
        std::array<map::SearchCell, 1024> cells{};
        cells[0].mark = c.cells_first;
        cells[256].mark = c.cells_middle;
        std::array<uint32_t, 4> touched{};
        touched.fill(0x33333333u);
        auto counts = initial_counts(c);
        auto expected_game = std::make_unique<KingdomsGame>(*game);
        auto expected_search = search;
        auto expected_cells = cells;
        auto expected_touched = touched;
        const std::array<std::span<std::byte>, 4> expected{
            std::as_writable_bytes(std::span{expected_game.get(), 1}),
            std::as_writable_bytes(std::span{&expected_search, 1}),
            std::as_writable_bytes(std::span{expected_cells}),
            std::as_writable_bytes(std::span{expected_touched})
        };
        for (const auto& change :
             std::span{search_start_changes}.subspan(c.first_change, c.change_count)) {
            expected[static_cast<std::size_t>(change.buffer)][change.offset] =
                std::byte{change.value};
        }
        OA_CHECK(c.world.buffer == search_start_game && c.world.offset == 0);
        const auto calls = std::span{search_start_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(calls[0].called == search_start_calls_reserve);
        OA_CHECK(calls[0].arguments[0].offset == static_cast<int64_t>(sizeof search));
        const bool available = calls[0].result.buffer == search_start_search;
        sim_alloc_ai_search(*game, available ? &search : nullptr, {cells, touched, {}, {}}, counts);
        OA_CHECK(counts == final_counts(c));
        OA_CHECK(calls.size() == (available ? 4u : 1u));
        if (available) {
            OA_CHECK(calls[1].called == search_start_calls_release);
            OA_CHECK(calls[1].arguments[0].offset == 0);
            OA_CHECK(calls[2].called == search_start_calls_reserve);
            OA_CHECK(calls[2].result.buffer == search_start_cells);
            OA_CHECK(calls[2].arguments[0].offset == static_cast<int64_t>(search.cell_count) * 4);
            OA_CHECK(calls[3].called == search_start_calls_marks);
            OA_CHECK(calls[3].result.buffer == search_start_touched);
            OA_CHECK(calls[3].arguments[0].buffer == -3);
            OA_CHECK(calls[3].arguments[1].offset == ((search.cell_count + 255) / 256) * 4);
        }
        // Each match owns a single search, cell grid and touched mask, each in slot one.
        expected_game->ai_search = expected_game->ai_search ? 1u : 0u;
        expected_search.cells_slot = expected_search.cells_slot ? 1u : 0u;
        expected_search.touched_slot = expected_search.touched_slot ? 1u : 0u;
        OA_CHECK(std::memcmp(game.get(), expected_game.get(), sizeof *game) == 0);
        OA_CHECK(std::memcmp(&search, &expected_search, sizeof search) == 0);
        OA_CHECK(std::memcmp(cells.data(), expected_cells.data(), sizeof cells) == 0);
        OA_CHECK(touched == expected_touched);
    }
}

} // namespace

int main() {
    check_search_start();
    check_mark();
    check_budget();
    check_free();
    check_release();
    check_release_match();
    check_expand();
    check_pop();
    check_trace();
    check_trace_depth();
    check_prepare();
    check_advance();
    check_live_path_claims();
    check_phase_and_limit();
    check_give_up();
    check_pins();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}

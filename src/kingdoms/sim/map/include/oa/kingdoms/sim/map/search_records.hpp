// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The path search's records: one grid cell, one open-list node and the search.
// Every map and movement routine that reads a path search uses these.
#pragma once

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::map {

/// Seats a search keeps a unit cursor, a share and a stamp for.
inline constexpr int32_t search_seat_count = 10;

/// Path search work every tick, shared by all seats, in the original game.
inline constexpr int32_t path_search_budget = 12000;

#pragma pack(push, 1)

/// One cell of a search grid.
///
/// `mark` holds the cell's state bits: bit 2 marks a goal cell, and the cell
/// search and the open list set the others. `direction` is the octant the
/// cell was entered by. `node_index` is the open-list node opened on the cell.
struct SearchCell {
    uint8_t mark{};
    uint8_t direction{};
    int16_t node_index{};
};

OA_ASSERT_SIZE(SearchCell, 4);
OA_ASSERT_OFFSET(SearchCell, mark, 0);
OA_ASSERT_OFFSET(SearchCell, direction, 1);
OA_ASSERT_OFFSET(SearchCell, node_index, 2);

/// One open-list node.
///
/// `heap_slot` is the node's place in the heap; a free node holds the index
/// of the next free node there. `x` and `y` are its cell. `key` is what the
/// heap orders by, compared as signed. A seeded node has a cost so far of 0
/// and a depth of 100, and its step cost is not written.
struct SearchNode {
    int32_t heap_slot{};
    int16_t x{};
    int16_t y{};
    int32_t cost_so_far{};
    int32_t key{};
    int16_t step_cost{};
    int16_t depth{};
};

OA_ASSERT_SIZE(SearchNode, 0x14);
OA_ASSERT_OFFSET(SearchNode, heap_slot, 0);
OA_ASSERT_OFFSET(SearchNode, x, 4);
OA_ASSERT_OFFSET(SearchNode, y, 6);
OA_ASSERT_OFFSET(SearchNode, cost_so_far, 8);
OA_ASSERT_OFFSET(SearchNode, key, 0xc);
OA_ASSERT_OFFSET(SearchNode, step_cost, 0x10);
OA_ASSERT_OFFSET(SearchNode, depth, 0x12);

/// One seat's path search: the open list, the grid, the cell search that runs
/// before the open list, and the work shared across the seats.
///
/// A slot is a four-byte word that stands for an object the owner keeps
/// beside the search: 0 when nothing is assigned. A host pointer does not fit
/// in four bytes, so the cells, touched words, nodes and heap are spans the
/// owner passes, and the unit, goal, navigator and footprint are its tokens.
///
/// `stage` is 0 while the search is prepared, 1 while it is seeded and 2
/// while the open list is worked. `cell_search_phase` is the cell search's
/// own phase, 0 to 3. `cell_search_result` is what the cell search returned:
/// -2 out of work, -1 goal stored, 0 goal reached later, or the best distance.
/// `start_distance` is the distance measured at the start cell. A step costs
/// `move_cost` of its octant (0x10 straight, 0x17 diagonal) and `turn_cost` of
/// the turn it makes. `work_spent` is the work done in this pass and
/// `work_budget` what the pass may do.
struct PathSearch {
    uint32_t node_slot{};
    uint32_t heap_slot{};
    int32_t free_head{};
    int32_t node_high_water{};
    int32_t node_capacity{};
    int32_t heap_count{};
    /// Nonzero: the root was left in place and the next pop or push replaces it.
    int32_t root_pending{};
    uint32_t cells_slot{};
    int32_t width{};
    int32_t height{};
    /// Cells the grid holds: the map area rounded up to a multiple of 8.
    int32_t cell_count{};
    uint32_t touched_slot{};
    int16_t start_x{};
    int16_t start_y{};
    int16_t found_x{};
    int16_t found_y{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t cell_search_result{};
    int32_t neighbor_span{};
    int32_t work_spent{};
    /// Set when a terrain class 5 cell was entered near the start.
    int32_t class5_near_start{};
    /// Set when a terrain class 5 cell was entered anywhere else.
    int32_t class5_beyond_start{};
    /// Weight of the distance in a node's key, in 16.16.
    int32_t distance_weight{};
    uint32_t unit_slot{};
    int32_t stage{};
    int32_t cell_search_phase{};
    uint32_t goal_slot{};
    uint32_t navigator{};
    uint32_t footprint{};
    int32_t turn_cost[8]{};
    int32_t move_cost[8]{};
    int32_t start_distance{};
    int32_t extra_cost{};
    int32_t depth_limit{};
    int32_t cost_class_4{};
    int32_t cost_class_other{};
    int32_t cost_class_7{};
    int32_t cost_class_5{};
    int32_t best_distance{};
    int32_t cur_x{};
    int32_t cur_y{};
    int32_t class4_steps{};
    int32_t other_steps{};
    int32_t class7_steps{};
    int32_t probe_count{};
    int32_t probe_budget{};
    int32_t expand_limit{};
    int32_t follow_x{};
    int32_t follow_y{};
    int32_t wall_x{};
    int32_t wall_y{};
    int32_t saved_x{};
    int32_t saved_y{};
    int32_t wall_dir{};
    int32_t wall_back{};
    int32_t wall_moved{};
    uint8_t seat_cursor{};
    uint32_t unit_cursor[search_seat_count]{};
    int32_t seat_share[search_seat_count]{};
    int32_t work_budget{};
    int32_t seat_stamp[search_seat_count]{};
    int32_t expand_count{};
    int32_t expand_total{};
    int32_t seed_count{};
    int32_t pass_count{};
    int32_t worked_count{};
    int32_t empty_count{};
    int32_t release_count{};
    int32_t retry{};
    int32_t retry_total{};
    int32_t before_band_a{};
    int32_t before_band_b{};
    int32_t band[16]{};
    int32_t tail_pace[8]{};
    uint8_t gap_before_limit[4]{};
    int32_t limit_a{};
    int32_t share_numerator{};
    uint8_t end_a{};
    uint8_t end_b{};
};

OA_ASSERT_SIZE(PathSearch, 0x22b);
OA_ASSERT_OFFSET(PathSearch, node_slot, 0x0);
OA_ASSERT_OFFSET(PathSearch, heap_slot, 0x4);
OA_ASSERT_OFFSET(PathSearch, free_head, 0x8);
OA_ASSERT_OFFSET(PathSearch, node_high_water, 0xc);
OA_ASSERT_OFFSET(PathSearch, node_capacity, 0x10);
OA_ASSERT_OFFSET(PathSearch, heap_count, 0x14);
OA_ASSERT_OFFSET(PathSearch, root_pending, 0x18);
OA_ASSERT_OFFSET(PathSearch, cells_slot, 0x1c);
OA_ASSERT_OFFSET(PathSearch, width, 0x20);
OA_ASSERT_OFFSET(PathSearch, height, 0x24);
OA_ASSERT_OFFSET(PathSearch, cell_count, 0x28);
OA_ASSERT_OFFSET(PathSearch, touched_slot, 0x2c);
OA_ASSERT_OFFSET(PathSearch, start_x, 0x30);
OA_ASSERT_OFFSET(PathSearch, start_y, 0x32);
OA_ASSERT_OFFSET(PathSearch, found_x, 0x34);
OA_ASSERT_OFFSET(PathSearch, found_y, 0x36);
OA_ASSERT_OFFSET(PathSearch, goal_x, 0x38);
OA_ASSERT_OFFSET(PathSearch, goal_y, 0x3c);
OA_ASSERT_OFFSET(PathSearch, cell_search_result, 0x40);
OA_ASSERT_OFFSET(PathSearch, neighbor_span, 0x44);
OA_ASSERT_OFFSET(PathSearch, work_spent, 0x48);
OA_ASSERT_OFFSET(PathSearch, class5_near_start, 0x4c);
OA_ASSERT_OFFSET(PathSearch, class5_beyond_start, 0x50);
OA_ASSERT_OFFSET(PathSearch, distance_weight, 0x54);
OA_ASSERT_OFFSET(PathSearch, unit_slot, 0x58);
OA_ASSERT_OFFSET(PathSearch, stage, 0x5c);
OA_ASSERT_OFFSET(PathSearch, cell_search_phase, 0x60);
OA_ASSERT_OFFSET(PathSearch, goal_slot, 0x64);
OA_ASSERT_OFFSET(PathSearch, navigator, 0x68);
OA_ASSERT_OFFSET(PathSearch, footprint, 0x6c);
OA_ASSERT_OFFSET(PathSearch, turn_cost, 0x70);
OA_ASSERT_OFFSET(PathSearch, move_cost, 0x90);
OA_ASSERT_OFFSET(PathSearch, start_distance, 0xb0);
OA_ASSERT_OFFSET(PathSearch, extra_cost, 0xb4);
OA_ASSERT_OFFSET(PathSearch, depth_limit, 0xb8);
OA_ASSERT_OFFSET(PathSearch, cost_class_4, 0xbc);
OA_ASSERT_OFFSET(PathSearch, cost_class_other, 0xc0);
OA_ASSERT_OFFSET(PathSearch, cost_class_7, 0xc4);
OA_ASSERT_OFFSET(PathSearch, cost_class_5, 0xc8);
OA_ASSERT_OFFSET(PathSearch, best_distance, 0xcc);
OA_ASSERT_OFFSET(PathSearch, cur_x, 0xd0);
OA_ASSERT_OFFSET(PathSearch, cur_y, 0xd4);
OA_ASSERT_OFFSET(PathSearch, class4_steps, 0xd8);
OA_ASSERT_OFFSET(PathSearch, other_steps, 0xdc);
OA_ASSERT_OFFSET(PathSearch, class7_steps, 0xe0);
OA_ASSERT_OFFSET(PathSearch, probe_count, 0xe4);
OA_ASSERT_OFFSET(PathSearch, probe_budget, 0xe8);
OA_ASSERT_OFFSET(PathSearch, expand_limit, 0xec);
OA_ASSERT_OFFSET(PathSearch, follow_x, 0xf0);
OA_ASSERT_OFFSET(PathSearch, follow_y, 0xf4);
OA_ASSERT_OFFSET(PathSearch, wall_x, 0xf8);
OA_ASSERT_OFFSET(PathSearch, wall_y, 0xfc);
OA_ASSERT_OFFSET(PathSearch, saved_x, 0x100);
OA_ASSERT_OFFSET(PathSearch, saved_y, 0x104);
OA_ASSERT_OFFSET(PathSearch, wall_dir, 0x108);
OA_ASSERT_OFFSET(PathSearch, wall_back, 0x10c);
OA_ASSERT_OFFSET(PathSearch, wall_moved, 0x110);
OA_ASSERT_OFFSET(PathSearch, seat_cursor, 0x114);
OA_ASSERT_OFFSET(PathSearch, unit_cursor, 0x115);
OA_ASSERT_OFFSET(PathSearch, seat_share, 0x13d);
OA_ASSERT_OFFSET(PathSearch, work_budget, 0x165);
OA_ASSERT_OFFSET(PathSearch, seat_stamp, 0x169);
OA_ASSERT_OFFSET(PathSearch, expand_count, 0x191);
OA_ASSERT_OFFSET(PathSearch, expand_total, 0x195);
OA_ASSERT_OFFSET(PathSearch, seed_count, 0x199);
OA_ASSERT_OFFSET(PathSearch, pass_count, 0x19d);
OA_ASSERT_OFFSET(PathSearch, worked_count, 0x1a1);
OA_ASSERT_OFFSET(PathSearch, empty_count, 0x1a5);
OA_ASSERT_OFFSET(PathSearch, release_count, 0x1a9);
OA_ASSERT_OFFSET(PathSearch, retry, 0x1ad);
OA_ASSERT_OFFSET(PathSearch, retry_total, 0x1b1);
OA_ASSERT_OFFSET(PathSearch, before_band_a, 0x1b5);
OA_ASSERT_OFFSET(PathSearch, before_band_b, 0x1b9);
OA_ASSERT_OFFSET(PathSearch, band, 0x1bd);
OA_ASSERT_OFFSET(PathSearch, tail_pace, 0x1fd);
OA_ASSERT_OFFSET(PathSearch, gap_before_limit, 0x21d);
OA_ASSERT_OFFSET(PathSearch, limit_a, 0x221);
OA_ASSERT_OFFSET(PathSearch, share_numerator, 0x225);
OA_ASSERT_OFFSET(PathSearch, end_a, 0x229);
OA_ASSERT_OFFSET(PathSearch, end_b, 0x22a);

#pragma pack(pop)

} // namespace oa::kingdoms::sim::map

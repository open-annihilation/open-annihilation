// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search: the open heap, the marked grid, and the budget
// shared across that seat's searches.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"

#include <array>
#include <cstdint>

namespace oa::kingdoms::sim::movement {

/// Seats walked while a search budget is shared. Seat 10 is not walked.
inline constexpr int32_t path_search_seats = 10;

/// Hold bit of KingdomsUnit::flags. An alive unit with this bit set is released.
///
/// The unit record does not name this bit. The unit owner should.
inline constexpr uint32_t unit_path_hold = 0x1000u;

#pragma pack(push, 1)

/// One open-list node, the same twenty bytes as `PathNode`.
///
/// The heap header stores the cell, the cost so far and the step as three
/// words. This search reads the cell as two coordinates, the next word as the
/// cost so far, and the word after the key as the step and the depth. The
/// heap header should name those words. The index is the node's place in the
/// heap. The key is what the sift compares.
struct SearchNode {
    int32_t heap_index{};
    int16_t x{};
    int16_t y{};
    int32_t g{};
    int32_t key{};
    int16_t step_cost{};
    int16_t depth{};
};

OA_ASSERT_SIZE(SearchNode, 0x14);
OA_ASSERT_OFFSET(SearchNode, heap_index, 0);
OA_ASSERT_OFFSET(SearchNode, x, 4);
OA_ASSERT_OFFSET(SearchNode, y, 6);
OA_ASSERT_OFFSET(SearchNode, g, 8);
OA_ASSERT_OFFSET(SearchNode, key, 0xc);
OA_ASSERT_OFFSET(SearchNode, step_cost, 0x10);
OA_ASSERT_OFFSET(SearchNode, depth, 0x12);
static_assert(sizeof(SearchNode) == sizeof(PathNode));
static_assert(offsetof(SearchNode, heap_index) == offsetof(PathNode, heap_slot));
static_assert(offsetof(SearchNode, x) == offsetof(PathNode, payload_a));
static_assert(offsetof(SearchNode, g) == offsetof(PathNode, payload_b));
static_assert(offsetof(SearchNode, key) == offsetof(PathNode, key));
static_assert(offsetof(SearchNode, step_cost) == offsetof(PathNode, payload_c));

/// The view a neighbor expansion reads. It is the node from its x word on.
struct PathParent {
    int16_t x{};
    int16_t y{};
    int32_t g{};
    int32_t key{};
    int16_t step_cost{};
    int16_t depth{};
};

OA_ASSERT_SIZE(PathParent, 0x10);
OA_ASSERT_OFFSET(PathParent, x, 0);
OA_ASSERT_OFFSET(PathParent, g, 4);
OA_ASSERT_OFFSET(PathParent, depth, 0xe);

/// One grid cell. The first byte is the mark. The direction and the node follow.
struct PathCell {
    uint8_t mark{};
    uint8_t direction{};
    int16_t node_index{};
};

OA_ASSERT_SIZE(PathCell, 4);
OA_ASSERT_OFFSET(PathCell, mark, 0);
OA_ASSERT_OFFSET(PathCell, direction, 1);
OA_ASSERT_OFFSET(PathCell, node_index, 2);

/// One path search. 0x229 bytes. Pointers live beside it: a host pointer does
/// not fit in the four-byte slots, so those slots are tokens and the bytes
/// they stand for are on PathSearchMemory.
struct PathSearch {
    uint32_t node_slot{};
    uint32_t heap_slot{};
    int32_t free_head{};
    int32_t high_water{};
    int32_t capacity{};
    int32_t heap_count{};
    /// Nonzero: the root was left in place and the next pop must drop it.
    int32_t root_pending{};
    uint32_t grid_slot{};
    int32_t width{};
    int32_t height{};
    /// Cells the mark clear walks. The last group stops at this count.
    int32_t cell_count{};
    uint32_t mask_slot{};
    int16_t start_x{};
    int16_t start_y{};
    uint32_t found_cell{};
    int32_t nearest_x{};
    int32_t nearest_y{};
    int32_t cost_limit{};
    int32_t neighbor_span{};
    int32_t step_spent{};
    int32_t straight_flag{};
    int32_t around_flag{};
    int32_t budget{};
    uint32_t unit_slot{};
    int32_t phase{};
    int32_t cleared{};
    uint32_t goal_slot{};
    uint32_t navigator{};
    uint32_t footprint{};
    int32_t step_cost[8]{};
    int32_t direction_cost[8]{};
    int32_t stored_cell_cost{};
    int32_t extra_cost{};
    int32_t depth_limit{};
    int32_t cost_class_4{};
    int32_t cost_class_other{};
    int32_t cost_class_7{};
    int32_t cost_class_5{};
    uint8_t gap_after_costs[0x20]{};
    int32_t expand_limit{};
    uint8_t gap_after_limit[0x24]{};
    uint8_t seat_cursor{};
    uint32_t cursor_slot[path_search_seats]{};
    int32_t seat_share[path_search_seats]{};
    int32_t budget_left{};
    int32_t seat_stamp[path_search_seats]{};
    int32_t expand_count{};
    int32_t expand_total{};
    uint8_t gap_after_expand[4]{};
    int32_t pass_count{};
    int32_t worked_count{};
    int32_t empty_count{};
    int32_t release_count{};
    int32_t retry{};
    int32_t retry_total{};
    uint8_t gap_tail[0x70]{};
    int32_t share_numerator{};
};

OA_ASSERT_SIZE(PathSearch, 0x229);
OA_ASSERT_OFFSET(PathSearch, node_slot, 0x00);
OA_ASSERT_OFFSET(PathSearch, heap_slot, 0x04);
OA_ASSERT_OFFSET(PathSearch, free_head, 0x08);
OA_ASSERT_OFFSET(PathSearch, high_water, 0x0c);
OA_ASSERT_OFFSET(PathSearch, capacity, 0x10);
OA_ASSERT_OFFSET(PathSearch, heap_count, 0x14);
OA_ASSERT_OFFSET(PathSearch, root_pending, 0x18);
OA_ASSERT_OFFSET(PathSearch, grid_slot, 0x1c);
OA_ASSERT_OFFSET(PathSearch, width, 0x20);
OA_ASSERT_OFFSET(PathSearch, height, 0x24);
OA_ASSERT_OFFSET(PathSearch, cell_count, 0x28);
OA_ASSERT_OFFSET(PathSearch, mask_slot, 0x2c);
OA_ASSERT_OFFSET(PathSearch, start_x, 0x30);
OA_ASSERT_OFFSET(PathSearch, start_y, 0x32);
OA_ASSERT_OFFSET(PathSearch, found_cell, 0x34);
OA_ASSERT_OFFSET(PathSearch, nearest_x, 0x38);
OA_ASSERT_OFFSET(PathSearch, nearest_y, 0x3c);
OA_ASSERT_OFFSET(PathSearch, cost_limit, 0x40);
OA_ASSERT_OFFSET(PathSearch, neighbor_span, 0x44);
OA_ASSERT_OFFSET(PathSearch, step_spent, 0x48);
OA_ASSERT_OFFSET(PathSearch, straight_flag, 0x4c);
OA_ASSERT_OFFSET(PathSearch, around_flag, 0x50);
OA_ASSERT_OFFSET(PathSearch, budget, 0x54);
OA_ASSERT_OFFSET(PathSearch, unit_slot, 0x58);
OA_ASSERT_OFFSET(PathSearch, phase, 0x5c);
OA_ASSERT_OFFSET(PathSearch, cleared, 0x60);
OA_ASSERT_OFFSET(PathSearch, goal_slot, 0x64);
OA_ASSERT_OFFSET(PathSearch, navigator, 0x68);
OA_ASSERT_OFFSET(PathSearch, footprint, 0x6c);
OA_ASSERT_OFFSET(PathSearch, step_cost, 0x70);
OA_ASSERT_OFFSET(PathSearch, direction_cost, 0x90);
OA_ASSERT_OFFSET(PathSearch, stored_cell_cost, 0xb0);
OA_ASSERT_OFFSET(PathSearch, extra_cost, 0xb4);
OA_ASSERT_OFFSET(PathSearch, depth_limit, 0xb8);
OA_ASSERT_OFFSET(PathSearch, cost_class_4, 0xbc);
OA_ASSERT_OFFSET(PathSearch, cost_class_other, 0xc0);
OA_ASSERT_OFFSET(PathSearch, cost_class_7, 0xc4);
OA_ASSERT_OFFSET(PathSearch, cost_class_5, 0xc8);
OA_ASSERT_OFFSET(PathSearch, expand_limit, 0xec);
OA_ASSERT_OFFSET(PathSearch, seat_cursor, 0x114);
OA_ASSERT_OFFSET(PathSearch, cursor_slot, 0x115);
OA_ASSERT_OFFSET(PathSearch, seat_share, 0x13d);
OA_ASSERT_OFFSET(PathSearch, budget_left, 0x165);
OA_ASSERT_OFFSET(PathSearch, seat_stamp, 0x169);
OA_ASSERT_OFFSET(PathSearch, expand_count, 0x191);
OA_ASSERT_OFFSET(PathSearch, expand_total, 0x195);
OA_ASSERT_OFFSET(PathSearch, pass_count, 0x19d);
OA_ASSERT_OFFSET(PathSearch, worked_count, 0x1a1);
OA_ASSERT_OFFSET(PathSearch, empty_count, 0x1a5);
OA_ASSERT_OFFSET(PathSearch, release_count, 0x1a9);
OA_ASSERT_OFFSET(PathSearch, retry, 0x1ad);
OA_ASSERT_OFFSET(PathSearch, retry_total, 0x1b1);
OA_ASSERT_OFFSET(PathSearch, share_numerator, 0x225);

#pragma pack(pop)

/// A goal a search can hold. The goal record owns the fields. The navigator
/// word is read through `navigator_of_goal`, which is the word stored on the goal.
struct PathSearchGoal {};

/// One corner before the footprint shift. The store receives these pairs.
struct PathSearchPoint {
    int16_t x{};
    int16_t y{};
};

/// Host bytes for one search. The four blocks are what the grid free releases,
/// in the order mask, grid, nodes, heap. The pointers are not cleared.
///
/// `goal` is compared by pointer and passed to the navigator hook. `unit_cursor`
/// is the seat walk. A cursor equal to the seat's end wraps to the begin.
struct PathSearchMemory {
    SearchNode* nodes{};
    int32_t node_capacity{};
    SearchNode** heap{};
    int32_t heap_capacity{};
    PathCell* cells{};
    int32_t cell_capacity{};
    uint32_t* marks{};
    int32_t mark_capacity{};
    void* node_block{};
    void* heap_block{};
    void* grid_block{};
    void* mask_block{};
    KingdomsUnit* unit{};
    std::array<KingdomsUnit*, path_search_seats> unit_cursor{};
    PathSearchGoal* goal{};
};

/// Match values a search reads. The caller passes them in.
///
/// `active_counts` has one entry per seat index. A search that indexes past
/// the slots it was given names `active paths` and ends. `visit_modulus` is
/// how many units one seat may look at during one pass.
struct PathSearchWorld {
    KingdomsGame* game{};
    const int32_t* active_counts{};
    int32_t active_slots{};
    int32_t path_count_limit{};
    int32_t visit_modulus{};
};

/// Points a probe writes. `begin` and `end` bound int16 pairs. The search
/// frees `begin` after the probe, including when the list is empty.
struct PathProbeList {
    uint8_t tag{};
    int16_t* begin{};
    int16_t* end{};
};

/// The two footprint words added while a waypoint is turned into a world pair.
struct FootprintShift {
    int16_t along_x{};
    int16_t along_y{};
};

/// Calls a search makes into the rest of the match.
///
/// Each function must be set before a path that calls it. An unset one ends
/// the program and names the call. Nothing here skips the call.
struct PathSearchHooks {
    void* context{};

    /// The unit's definition. Whole pointer. Must be set when a budget or a
    /// trace reads the definition. The definition table binds this.
    const KingdomsUnitDef* (*definition)(void* context, const KingdomsUnit& unit){};

    /// The seat that owns the unit. Whole pointer. Must be set for a budget.
    /// The seat table binds this. `unit.seat` is a reference, not this pointer.
    const KingdomsPlayer* (*seat_of)(void* context, const KingdomsUnit& unit){};

    /// Move-mark word. The whole sixteen bits. No null check before the read.
    ///
    /// Bit 0x800 is the road mark and wins over bit 0x1000, the water mark.
    /// The motion record binds this. The word sits past the named hold word.
    uint16_t (*motion_marks)(void* context, uint32_t motion){};

    /// Word at motion + 4. The whole register. Zero means the unit is not followed.
    ///
    /// The motion record binds this.
    uint32_t (*motion_follower)(void* context, uint32_t motion){};

    /// Goal the motion is following. Whole pointer. Null is stored and ignored.
    ///
    /// Called on the motion, with no further argument. The motion's goal query
    /// binds this.
    PathSearchGoal* (*query_goal)(void* context, uint32_t motion){};

    /// Navigator word stored on the goal. The whole register.
    ///
    /// Phase 0 passes this to the prepare. The goal record binds this. It is
    /// the word kept with the goal, not a field of this module's goal token.
    uint32_t (*navigator_of_goal)(void* context, const PathSearchGoal& goal){};

    /// Inclusive unit window of the seat. Re-read on every visit.
    ///
    /// The seat's unit range binds this. The range words are references.
    UnitWindow (*unit_window)(void* context, const KingdomsPlayer& seat){};

    /// Terrain class of one cell. The whole register, compared as unsigned.
    ///
    /// Called on the search. `direction` is the octant, or zero on the give-up
    /// picture. The class routine binds this. It is not declared.
    int32_t (*terrain_class)(
        void* context, PathSearch& search, int32_t x, int32_t y, int32_t direction
    ){};

    /// Cost of one cell. The whole register, compared as signed with the limit.
    ///
    /// Called on the navigator. The navigator's cost routine binds this.
    int32_t (*cell_cost)(void* context, uint32_t navigator, int32_t x, int32_t y){};

    /// Nonzero when the navigator refuses the cell. The whole register.
    ///
    /// Called on the navigator. Zero means the cell is open. The navigator's
    /// blocked routine binds this.
    int32_t (*cell_blocked)(void* context, uint32_t navigator, int32_t x, int32_t y){};

    /// Fills `list` with int16 pairs. The tag byte is already stored.
    ///
    /// Called on the navigator. The return is unused. The navigator's probe
    /// binds this. The search frees `list->begin`.
    void (*probe_points)(void* context, uint32_t navigator, PathProbeList* list){};

    /// Prepares the footprint for this unit. `retry_is_three` is 1 when the
    /// search's retry is 3, and 0 otherwise.
    ///
    /// Called on the footprint. The footprint window binds this. It is not
    /// declared.
    void (*prime_footprint)(
        void* context, uint32_t footprint, KingdomsUnit* unit, int32_t retry_is_three
    ){};

    /// Restamps a stale unit on the footprint. Called on the footprint.
    ///
    /// Either pointer may be null, and the call is still made. The restamp
    /// binds this. It is not declared.
    void (*restamp)(void* context, uint32_t footprint, KingdomsUnit* unit){};

    /// ORs `code` into the navigator's child. The whole register is the code.
    ///
    /// Called on the navigator. The return is unused. `sim_or_child_flag`
    /// binds this. It is not declared.
    void (*note_search)(void* context, uint32_t navigator, int32_t code){};

    /// Sifts the heap index down. Called on the search. The index is the hole.
    ///
    /// The downward sift binds this. It is not declared.
    void (*sift_down)(void* context, PathSearch& search, PathSearchMemory& memory, int32_t index){};

    /// Grows the node store. The request is all-ones when the heap is full.
    ///
    /// Called on the search. The growth binds this. It is not declared. A node
    /// that still does not fit after the call names `path nodes` and ends the
    /// program.
    void (*grow_nodes)(
        void* context, PathSearch& search, PathSearchMemory& memory, int32_t request
    ){};

    /// Seeds the first open node. Called on the search, with no further argument.
    ///
    /// The seed binds this. It is not declared.
    void (*seed_search)(void* context, PathSearch& search, PathSearchMemory& memory){};

    /// The two footprint words added to a waypoint. The footprint record binds this.
    FootprintShift (*footprint_shift)(void* context, uint32_t footprint){};

    /// Stores `count` corners, or clears the stored path when `count` is zero.
    ///
    /// The waypoint store binds this. An unset hook ends the program and names
    /// `path_store_waypoints`. `points` may be null when `count` is zero.
    void (*store_waypoints)(void* context, const PathSearchPoint* points, int32_t count){};
};

/// Marks one cell and sets its block bit.
///
/// A cell whose x is not below the width, or whose y is not below the height,
/// is left alone. Both compares are unsigned, so a negative coordinate wrapped
/// into a large unsigned value is outside. The mark bit stored is the value 4.
/// Eight cells share one block bit, and one mark word covers 256 cells.
///
/// @param[in,out] search width, height, and the grid and mask tokens
/// @param[in,out] memory cells and mark words
/// @param x column, unsigned
/// @param y row, unsigned
/// @quirk A cell past the storage the owner gave names the list and ends the
///        program. The mark is not written.
void path_mark_cell(PathSearch& search, PathSearchMemory& memory, uint32_t x, uint32_t y);

/// Opens one neighbor of `parent`, or cheapens the node already on that cell.
///
/// The octant is the cell's direction plus `step`, kept to three bits. The
/// step is added to the parent as a signed byte from the direction tables.
/// A coordinate that is not below the width or the height, unsigned, returns
/// with the cell unchanged. A mark whose low two bits are 2 or 3 returns the
/// same way. A new cell sets its block bit before the terrain class is read.
///
/// @param[in,out] search costs, budget, heap counters
/// @param[in,out] memory nodes, heap, cells, marks
/// @param parent the node from its x word on. Not the live node when the pop
///        passed a copy
/// @param[in,out] cell the cell whose direction selects the octant. The pop
///        passes the parent's cell. The neighbor is the cell at the stepped
///        coordinate. A step off the grid writes the octant into this cell's
///        node index and returns.
/// @param step direction delta. The pop passes this already masked to 0..7
/// @param hooks terrain class, cell cost, sift down, node growth
/// @quirk A class below 4, read as unsigned, whose cell has neither bit of
///        value 0x18 set, marks the cell with 3 and opens no node.
/// @quirk A negative class is not below 4.
/// @quirk A neighbor already closed, and a node that is not made cheaper,
///        store the octant in that neighbor's node index.
void path_expand_neighbor(
    PathSearch& search,
    PathSearchMemory& memory,
    const PathParent& parent,
    PathCell& cell,
    int32_t step,
    const PathSearchHooks& hooks
);

/// Drops the open root and expands its neighbors.
///
/// The expand count and the expand total each gain one first. Past 100 expands
/// the budget grows, and it is capped when the sum passes the cap. A pending
/// root is unlinked before the next root is copied. The copy is what the
/// neighbors expand from, so a sift during the expansion does not move the
/// parent the neighbors see.
///
/// @param[in,out] search heap, budget, found cell, neighbor span
/// @param[in,out] memory nodes, heap, cells
/// @param hooks neighbor expansion and the downward sift
/// @return 1 when the root's cell carries mark value 4. Otherwise 0.
/// @quirk The neighbor steps run from the negated span through the span read
///        again at the end of each step. A negative span expands nothing.
[[nodiscard]] int32_t
path_pop_and_expand(PathSearch& search, PathSearchMemory& memory, const PathSearchHooks& hooks);

/// Walks the marked grid back to the start and stores the corners.
///
/// A zero `mode` walks. A nonzero `mode` stores the found cell and the start,
/// two points, and sets one route bit when a straight or around flag is set.
/// The stored pairs are reversed, then each axis is doubled, the footprint
/// word is added in sixteen bits, and the sum is shifted left three.
///
/// @param[in,out] search grid, start, found cell, flags
/// @param[in,out] memory unit, goal, and the route word on the unit
/// @param mode zero walks. Any other value stores the two ends
/// @param hooks definition, footprint words, and the waypoint store
/// @quirk More than 64 corners still walks the raw count, and the store
///        receives 64.
/// @quirk An unset waypoint store names `path_store_waypoints` and ends the
///        program.
void path_trace_waypoints(
    PathSearch& search, PathSearchMemory& memory, uint32_t mode, const PathSearchHooks& hooks
);

/// Fills a search from the unit and the navigator, then probes the goal.
///
/// The budget is clamped, the route word's low four bits are cleared one at a
/// time, and the class costs and the turn costs are written. The footprint is
/// primed, the marked cells are cleared, and the probe marks every returned
/// point. The nearest point is the one whose squared distance is strictly
/// smaller. A blocked start notes the search and stores an empty path. An
/// open start off the grid does the same with the other note. An open start
/// on the grid stores the cell cost and clears the cleared word.
///
/// @param[in,out] search the search being prepared
/// @param[in,out] memory unit, goal, cells, marks
/// @param navigator stored on the search. Its high byte is the probe tag
/// @param world match tick, active counts, path-count limit
/// @param hooks definition, marks, follower, prime, probe, blocked, cost, note
/// @quirk A budget below the low clamp is replaced with the high clamp.
/// @quirk A road multiplier below the road gate, including a negative one,
///        leaves the class costs at the defaults.
void path_prepare_search(
    PathSearch& search,
    PathSearchMemory& memory,
    uint32_t navigator,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
);

/// Restamps the unit and clears the unit and the footprint.
///
/// The goal and the navigator stay. The restamp is called even when the
/// footprint or the unit is null.
///
/// @param[in,out] search footprint token
/// @param[in,out] memory unit cleared, footprint passed to the restamp
/// @param hooks restamp
void path_release_search(
    PathSearch& search, PathSearchMemory& memory, const PathSearchHooks& hooks
);

/// Releases the search when `goal` is the goal it holds.
///
/// A different goal changes nothing. A match with a unit counts one release,
/// and a match with a footprint as well restamps before the four words are
/// cleared: unit, goal, navigator, footprint.
///
/// @param[in,out] search release count and the cleared tokens
/// @param[in,out] memory unit and goal
/// @param goal compared with the stored goal. Pointer equality
/// @param hooks restamp, and only when the unit and the footprint are both set
void path_release_search_if_match(
    PathSearch& search, PathSearchMemory& memory, PathSearchGoal* goal, const PathSearchHooks& hooks
);

/// Budget for one seat from the tick age, the retry, and how many paths are active.
///
/// A stamp of zero is replaced with the tick first, so the age is then zero.
/// An age above 300 becomes 300. A positive retry adds 30 per retry, and that
/// sum may wrap. The scale is 1.5, or 3 when the unit floats. The result is
/// truncated toward zero.
///
/// @param[in,out] search seat cursor, stamps, retry, unit token
/// @param memory unit. The seat and the definition are read through the hooks
/// @param[out] out receives the budget. Must be set
/// @param world tick, active counts, path-count limit
/// @param hooks definition, seat, and the move is read off the unit
/// @return `out`
/// @quirk An age that wraps past the top of an unsigned count becomes 300
///        before the retry is added.
/// @quirk The retry sum is compared with 7 as a signed value.
int32_t* path_budget_from_tick_age(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t* out,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
);

/// Releases the mask block, the grid block, the node block, and the heap block.
///
/// A null block is a no-op. The four pointers are not cleared.
///
/// @param[in,out] memory the four blocks
void path_free_search_grid(PathSearchMemory& memory);

/// Shares one pass of search budget across the seats that have active paths.
///
/// A divisor that is not positive, or a match with no players, returns before
/// the pass count moves. Otherwise the pass count gains one. A pass with no
/// eligible seat gains one empty count and returns. The share of an eligible
/// seat is the base, or five times the base when the seat has live units.
/// The base divides the numerator by the divisor, then by the weighted seat
/// total, each division toward zero.
///
/// @param[in,out] search shares, budget left, phase, counters
/// @param[in,out] memory unit, cursors, goal
/// @param divisor must be positive. A pass that is not returns at once
/// @param world players, tick, active counts, visit modulus
/// @param hooks window, goal, prepare, seed, pop, trace, release
/// @quirk Seat 10 is not walked, even when the record past the tenth seat
///        would have been eligible.
/// @quirk Exhausting a seat subtracts its remaining share and does not also
///        subtract the step.
/// @quirk The worked count gains one for the whole pass, not for each seat.
void path_advance_seat_searches(
    PathSearch& search,
    PathSearchMemory& memory,
    int32_t divisor,
    const PathSearchWorld& world,
    const PathSearchHooks& hooks
);

} // namespace oa::kingdoms::sim::movement

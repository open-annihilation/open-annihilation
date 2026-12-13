// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search: the open heap, the marked grid, and the budget
// shared across that seat's searches.
//
// The search record, its node and its cell belong to the map module
// (`map/search_records.hpp`). This unit does not declare them again. The
// node store, the heap, the grid and the mark words are spans the owner
// passes, with a count. The unit, the seat cursors, the goal, the navigator
// and the footprint are words in the record. What those words name is passed
// by the caller.
#pragma once

#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Seats walked while a search budget is shared. Seat 10 is not walked.
inline constexpr int32_t path_search_seats = 10;

/// Hold bit of KingdomsUnit::flags. An alive unit with this bit set is released.
///
/// The unit record does not name this bit. The unit owner should.
inline constexpr uint32_t unit_path_hold = 0x1000u;

/// Spans the owner keeps beside one search.
///
/// The shared path heap binds all four operations. Each uses the search as
/// its object and the owner's node indexes in `heap`. An unset operation
/// ends the program and names the missing call.
struct SearchStores {
    std::span<map::SearchCell> cells{};
    std::span<uint32_t> touched{};
    std::span<map::SearchNode> nodes{};
    std::span<int32_t> heap{};
    void* heap_context{};

    /// Moves the entry toward the root and updates the moved nodes' heap slots.
    void (*sift_up)(
        void* context,
        map::PathSearch& search,
        std::span<map::SearchNode> nodes,
        std::span<int32_t> heap,
        int32_t index
    ){};

    /// Moves the entry toward the leaves and updates the moved nodes' heap slots.
    void (*sift_down)(
        void* context,
        map::PathSearch& search,
        std::span<map::SearchNode> nodes,
        std::span<int32_t> heap,
        int32_t index
    ){};

    /// Frees the node at this heap position, shortens the heap and sifts
    /// the last entry down if it fills the gap.
    void (*remove_at)(
        void* context,
        map::PathSearch& search,
        std::span<map::SearchNode> nodes,
        std::span<int32_t> heap,
        int32_t index
    ){};

    /// Grows the node store when the open heap is full, and writes the new
    /// capacity on the search. The shared path heap binds this.
    void (*grow_nodes)(
        void* context,
        map::PathSearch& search,
        std::span<map::SearchNode> nodes,
        std::span<int32_t> heap
    ){};
};

/// Terrain class of one cell. This is the one call this unit still binds:
/// the orders module has not declared it. An unset call ends the program and
/// names `terrain_class`.
struct TerrainClassHooks {
    void* context{};

    /// Class of the cell. The whole return is the class. 4, 5 and 7 are
    /// counted apart from the rest. A class below 4, compared as unsigned,
    /// can block the step.
    int32_t (*terrain_class)(
        void* context, map::PathSearch& search, int32_t x, int32_t y, int32_t direction
    ){};
};

/// Hands the four search stores back to the owner.
///
/// The map search-grid owner binds this: that owner allocated the four blocks.
/// An unset call ends the program and names `path_free_search_grid`.
struct GridReleaseHooks {
    void* context{};

    /// Touched words, cells, nodes, then the heap. A zero word is nothing to
    /// take back. The four words on the search are left as they are.
    void (*release_blocks)(
        void* context, uint32_t touched, uint32_t cells, uint32_t nodes, uint32_t heap
    ){};
};

/// What the caller resolved for one unit a seat may select.
///
/// `goal` is the goal token. 0 means the unit has no goal. `navigator` is the
/// word stored on the search for that goal. `motion` is the unit's motion.
/// `path_motion` is the same motion, read as the path's hold word. The two
/// records share a layout and are not converted one into the other.
/// `footprint_class` is the class `motion.movement_class` names. `seat` is
/// the unit's seat.
struct SeatChoice {
    oa_ref32 goal{};
    uint32_t navigator{};
    Motion* motion{};
    const KingdomsUnitDef* definition{};
    data::defs_movement::MovementClass* footprint_class{};
    ClassGrid* class_grid{};
    const KingdomsPlayer* seat{};
    PathMotion* path_motion{};
};

/// Inclusive range in the match's unit window. Choice zero belongs to
/// `first_slot`. A cursor at `last_slot` wraps to `first_slot`.
struct SeatWalk {
    oa_ref32 first_slot{};
    oa_ref32 last_slot{};
    std::span<const SeatChoice> choices{};
};

/// Objects shared by a prepare, a trace and a seat pass.
///
/// The unit and the choice change as the pass walks. Those are arguments.
/// `walks` has one entry per seat. Both `unit_slot` and `unit_cursor`
/// index `units` across the match. Slot N names `units.begin + N`, and
/// zero means no unit.
struct SearchCaller {
    Navigator* navigator{};
    /// One active-path count per seat. The store takes ten; fewer ends the program.
    std::span<int32_t> counts{};
    UnitWindow units{};
    PathHooks path_hooks{};
    NavigatorHooks navigator_hooks{};
    void* held{};
    map::HeldCallHooks held_hooks{};
    map::SearchHooks seed_hooks{};
    std::span<const PathWaypoint> probes{};
    int32_t start_blocked{};
    const KingdomsGame* game{};
    std::span<const int32_t> active_counts{};
    int32_t path_count_limit{};
    int32_t visit_modulus{};
    std::span<const SeatWalk> walks{};
};

/// Marks one cell and sets its block bit.
///
/// A cell whose x is not below the width, or whose y is not below the height,
/// is left alone. Both compares are unsigned. The mark stored is the value 4.
/// Eight cells share one block bit, and one mark word covers 256 cells.
///
/// @param[in,out] search width and height
/// @param cells grid cells
/// @param touched mark words
/// @param x column
/// @param y row
void path_mark_cell(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    uint32_t x,
    uint32_t y
);

/// Opens one neighbor of `parent`, or cheapens the node already on that cell.
///
/// The octant is the cell's direction plus `step`, kept to three bits. The
/// step is added to the parent. A coordinate that is not below the width or
/// the height, unsigned, returns with nothing written. A mark whose low two
/// bits are 2 or 3 returns the same way. An open cell whose new cost is not
/// lower returns the same way: the node index is left as it was.
///
/// @param[in,out] search costs, weight, heap counters
/// @param[in,out] stores nodes, heap, cells, marks
/// @param parent the node the step leaves. The pop passes a copy
/// @param[in,out] cell the cell whose direction selects the octant
/// @param step direction delta, already masked to 0..7 by the pop
/// @param terrain terrain class
/// @param held object the cell-cost call is made on
/// @param held_hooks that call
/// @quirk A class below 4, read as unsigned, whose cell has neither bit of
///        value 0x18 set, marks the cell with 3 and opens no node.
void path_expand_neighbor(
    map::PathSearch& search,
    SearchStores& stores,
    const map::SearchNode& parent,
    map::SearchCell& cell,
    int32_t step,
    const TerrainClassHooks& terrain,
    void* held,
    const map::HeldCallHooks& held_hooks
);

/// Drops the open root and expands its neighbors.
///
/// The expand count and the expand total each gain one first. Past 100 expands
/// the distance weight grows, and it is capped. A pending root is unlinked
/// before the next root is copied. The copy is what the neighbors expand from.
///
/// @param[in,out] search heap, weight, found cell, neighbor span
/// @param[in,out] stores nodes, heap, cells
/// @param terrain terrain class of each new cell
/// @param held object the cell-cost call is made on
/// @param held_hooks that call
/// @return 1 when the root's cell carries mark value 4. Otherwise 0.
/// @quirk The neighbor steps run from the negated span through the span read
///        again at the end of each step. A negative span expands nothing.
[[nodiscard]] int32_t path_pop_and_expand(
    map::PathSearch& search,
    SearchStores& stores,
    const TerrainClassHooks& terrain,
    void* held,
    const map::HeldCallHooks& held_hooks
);

/// Walks the marked grid back to the start and stores the corners.
///
/// A zero `mode` walks. Any other value stores the found cell and the start.
/// The stored pairs are reversed, then each axis is doubled, the footprint
/// word is added in sixteen bits, and the sum is shifted left three.
///
/// @param[in,out] search grid, start, found cell, route flags
/// @param cells grid cells
/// @param unit unit whose route word is updated. May be null when no bit is set
/// @param choice definition, footprint class, motion and seat of that unit
/// @param mode zero walks. Any other value stores the two ends
/// @param caller navigator, counts and the waypoint store
/// @quirk More than 64 corners still walks the raw count, and the store
///        receives 64.
void path_trace_waypoints(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    KingdomsUnit* unit,
    const SeatChoice& choice,
    uint32_t mode,
    const SearchCaller& caller
);

/// Fills a search from the unit and the navigator word, then probes the goal.
///
/// The distance weight is clamped, the route word's low four bits are cleared
/// one at a time, and the class costs and the turn costs are written. The
/// marked cells are cleared, and each probe is marked. The nearest point is
/// the one whose squared distance is strictly smaller.
///
/// @param[in,out] search the search being prepared
/// @param cells grid cells
/// @param touched mark words
/// @param unit the moving unit
/// @param choice definition, motion, seat, footprint and the navigator word
/// @param caller probes, the blocked result, the held cost, the navigator
/// @quirk A weight outside the clamp is replaced with the high clamp.
/// @quirk A road multiplier below the road gate, including a negative one,
///        leaves the class costs at the defaults.
void path_prepare_search(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    KingdomsUnit& unit,
    const SeatChoice& choice,
    const SearchCaller& caller
);

/// Restamps the unit when a footprint class is on hand, then clears the unit
/// and the footprint.
///
/// The goal and the navigator stay. A null footprint class is a missing
/// MovementClass: the call is not made, and the two words are still cleared.
///
/// @param[in,out] search unit and footprint words
/// @param unit unit passed to the restamp. May be null
/// @param motion motion the unit names. May be null when the unit is null
/// @param footprint_class class the footprint word names. Null skips the call
/// @param class_grid words a restamp lowers into
void path_release_search(
    map::PathSearch& search,
    KingdomsUnit* unit,
    Motion* motion,
    data::defs_movement::MovementClass* footprint_class,
    ClassGrid* class_grid
);

/// Releases the search when `goal` is the goal it holds.
///
/// A different goal changes nothing. A match with a unit counts one release.
/// A match that also has a footprint class restamps, then clears the unit,
/// the goal, the navigator and the footprint.
///
/// @param[in,out] search release count and the cleared words
/// @param unit unit the search holds. May be null
/// @param motion motion the unit names
/// @param goal compared with the stored goal word
/// @param footprint_class class the footprint word names
/// @param class_grid words a restamp lowers into
void path_release_search_if_match(
    map::PathSearch& search,
    KingdomsUnit* unit,
    Motion* motion,
    uint32_t goal,
    data::defs_movement::MovementClass* footprint_class,
    ClassGrid* class_grid
);

/// Budget for one seat from the tick age, the retry, and how many paths are active.
///
/// A stamp of zero is replaced with the tick first, so the age is then zero.
/// An age above 300 becomes 300. A positive retry adds 30 per retry, and that
/// sum may wrap. The scale is 1.5, or 3 when the unit floats. The result is
/// truncated toward zero and is not written onto the search.
///
/// @param[in,out] search seat cursor, stamps, retry
/// @param unit the moving unit
/// @param definition the unit's definition
/// @param motion the unit's motion. Read when the motion word is set
/// @param seat the unit's seat. Its index selects the active count
/// @param[out] out receives the budget
/// @param game match whose tick is read
/// @param active_counts one count per seat index
/// @param path_count_limit count at which the budget grows
/// @return `out`
int32_t* path_budget_from_tick_age(
    map::PathSearch& search,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const Motion* motion,
    const KingdomsPlayer& seat,
    int32_t* out,
    const KingdomsGame& game,
    std::span<const int32_t> active_counts,
    int32_t path_count_limit
);

/// Hands the mask, the grid, the nodes and the heap back to their owner.
///
/// @param search the four words
/// @param hooks owner of the four blocks. Unset names `path_free_search_grid`
void path_free_search_grid(const map::PathSearch& search, const GridReleaseHooks& hooks);

/// Shares one pass of search budget across the seats that have active paths.
///
/// A divisor that is not positive, or a match with no players, returns before
/// the pass count moves. Otherwise the pass count gains one. A pass with no
/// eligible seat gains one empty count and returns. The share of an eligible
/// seat is the base, or five times the base when the seat has live units.
///
/// Each cursor advances within the seat's inclusive range of match slots.
/// Wrapping to the first slot stamps the seat with the match tick.
///
/// @param[in,out] search shares, budget, stage, counters
/// @param[in,out] stores grid, nodes and heap used while a search runs
/// @param divisor must be positive
/// @param caller seats, the match, and the calls a phase makes
/// @param terrain terrain class of a neighbor
/// @quirk Seat 10 is not walked.
/// @quirk Exhausting a seat subtracts its remaining share and does not also
///        subtract the step.
/// @quirk The worked count gains one for the whole pass, not for each seat.
void path_advance_seat_searches(
    map::PathSearch& search,
    SearchStores& stores,
    int32_t divisor,
    const SearchCaller& caller,
    const TerrainClassHooks& terrain
);

} // namespace oa::kingdoms::sim::movement

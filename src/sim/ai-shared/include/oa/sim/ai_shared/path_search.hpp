// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

namespace oa::sim::ai_shared {

/// The eight step directions, indexed by octant. North is negative.
inline constexpr std::array<int8_t, 8> step_x{0, -1, -1, -1, 0, 1, 1, 1};

/// The eight step rows, indexed by the same octant as `step_x`.
inline constexpr std::array<int8_t, 8> step_y{-1, -1, 0, 1, 1, 1, 0, -1};

/// Returns the cell count of a search grid: the map area rounded up to a
/// multiple of eight, with the area and the rounding wrapping at 32 bits.
///
/// @param width map width in cells
/// @param height map height in cells
/// @return the rounded cell count
[[nodiscard]] inline uint32_t rounded_cell_count(uint32_t width, uint32_t height) noexcept {
    const uint32_t product = width * height;
    return (product + uint32_t{7}) & ~uint32_t{7};
}

/// Returns a distance scaled by a 16.16 weight: the 64-bit product shifted
/// down by 16 with the sign kept, then kept at 32 bits.
///
/// @param distance distance to scale
/// @param weight 16.16 weight
/// @return the scaled distance
[[nodiscard]] inline int32_t scaled_distance(int32_t distance, int32_t weight) noexcept {
    const int64_t product = static_cast<int64_t>(distance) * static_cast<int64_t>(weight);
    return static_cast<int32_t>(product >> 16);
}

/// Returns the octant a heading points along: the heading biased by a
/// sixteenth of a turn (half an octant), shifted down by 13, keeping three bits.
///
/// @param heading heading, one full turn in 65536 steps
/// @return the octant, 0 to 7
[[nodiscard]] inline uint8_t heading_octant(uint16_t heading) noexcept {
    const auto biased = static_cast<int32_t>(static_cast<uint32_t>(heading) + 0x1000u);
    return static_cast<uint8_t>(biased >> 13) & 7u;
}

/// Tests whether a cell crossed the axis-aligned path from the start to
/// the nearest goal cell.
///
/// Coordinates are mirrored so the goal lies at nonnegative offsets; the
/// cell crosses on the start row between the start and the goal column, or
/// on the goal column between the start and the goal row.
///
/// @param start_x start column
/// @param start_y start row
/// @param goal_x nearest goal column
/// @param goal_y nearest goal row
/// @param cell_x tested cell column
/// @param cell_y tested cell row
/// @return true when the cell lies on that path
[[nodiscard]] inline bool crossed_start_goal_axis(
    int32_t start_x, int32_t start_y, int32_t goal_x, int32_t goal_y, int32_t cell_x, int32_t cell_y
) noexcept {
    int32_t goal_dx = goal_x - start_x;
    int32_t cell_dx = cell_x - start_x;
    int32_t cell_dy = cell_y - start_y;
    int32_t goal_dy = goal_y - start_y;
    if (goal_dx < 0) {
        goal_dx = static_cast<int32_t>(0u - static_cast<uint32_t>(goal_dx));
        cell_dx = static_cast<int32_t>(0u - static_cast<uint32_t>(cell_dx));
    }
    if (goal_dy < 0) {
        goal_dy = static_cast<int32_t>(0u - static_cast<uint32_t>(goal_dy));
        cell_dy = static_cast<int32_t>(0u - static_cast<uint32_t>(cell_dy));
    }
    if (cell_dy == 0 && cell_dx > 0)
        return cell_dx <= goal_dx;
    if (cell_dx != goal_dx)
        return false;
    if (cell_dy <= 0)
        return false;
    return cell_dy <= goal_dy;
}

/// Returns the word that holds a cell's touched bit: the cell index
/// shifted down by eight.
///
/// @param index row-major cell index
/// @return the touched word index
[[nodiscard]] inline uint32_t touched_word(uint32_t index) noexcept {
    return index >> 8;
}

/// Returns a cell's touched bit within its word: one shifted by the index
/// bits between the eight cells a bit covers and the 32 bits a word holds.
///
/// @param index row-major cell index
/// @return the bit mask in the touched word
[[nodiscard]] inline uint32_t touched_bit(uint32_t index) noexcept {
    return 1u << ((index >> 3) & 31u);
}

/// Returns a step's move cost: even octants are straight steps and odd
/// octants are diagonal steps.
///
/// @param direction step octant
/// @param straight cost of a straight step
/// @param diagonal cost of a diagonal step
/// @return the cost for that octant
template <class Cost>
[[nodiscard]] Cost move_cost_for(uint32_t direction, Cost straight, Cost diagonal) noexcept {
    return (direction & 1u) ? diagonal : straight;
}

/// Returns a step's total cost: the move cost, the turn cost, the terrain
/// cost and the parent's cost so far, plus the extra cost when the step
/// turns and the parent's run is below the caller's limit. Each game
/// supplies its own costs, its extra cost and its limit. The sums wrap
/// at 32 bits.
///
/// @param move_cost cost of the step's octant
/// @param turn_cost cost of the turn from the parent's direction
/// @param terrain_cost cost of the cell being entered
/// @param parent_cost parent's cost so far
/// @param extra_cost extra cost for an early turn
/// @param turned whether the step turns from the parent's direction
/// @param parent_below_limit whether the parent's run is below the limit
/// @return the total cost of reaching the cell through the parent
[[nodiscard]] inline int32_t step_cost(
    int32_t move_cost,
    int32_t turn_cost,
    int32_t terrain_cost,
    int32_t parent_cost,
    int32_t extra_cost,
    bool turned,
    bool parent_below_limit
) noexcept {
    uint32_t grown = static_cast<uint32_t>(move_cost);
    grown += static_cast<uint32_t>(turn_cost);
    grown += static_cast<uint32_t>(terrain_cost);
    grown += static_cast<uint32_t>(parent_cost);
    if (turned && parent_below_limit)
        grown += static_cast<uint32_t>(extra_cost);
    return static_cast<int32_t>(grown);
}

/// Returns the last touched word of a grid: `((count + 0xff) >> 8) - 1`, with
/// the add wrapping at 32 bits, and never below zero.
///
/// @param count number of cells in the grid
/// @return index of the last word `clear_marked_cells` reads
[[nodiscard]] inline int32_t last_touched_word(int32_t count) noexcept {
    const auto summed = static_cast<int32_t>(static_cast<uint32_t>(count) + uint32_t{0xff});
    return std::max((summed >> 8) - 1, 0);
}

/// Clears the cells selected by the touched words and zeroes each word it
/// reads. Every set bit clears its eight cells. In the last word each bit is
/// checked against the count by the group's first eight indexes, not by the
/// indexes of its own eight cells.
///
/// @param touched touched words, one per 256 cells; the caller has checked that it holds
///        `last_touched_word(count)`
/// @param count number of cells in the grid
/// @param clear_one clears the cell at the given index
template <class ClearOne>
void clear_marked_cells(std::span<uint32_t> touched, int32_t count, ClearOne&& clear_one) {
    const int32_t last = last_touched_word(count);
    for (int32_t group = 0; group <= last; ++group) {
        uint32_t& word = touched[static_cast<std::size_t>(group)];
        const int32_t first = group << 8;
        int32_t cell = first;
        for (uint32_t mask = std::exchange(word, 0u); mask != 0; mask >>= 1, cell += 8) {
            if ((mask & 1u) == 0)
                continue;
            for (int32_t offset = 0; offset < 8; ++offset) {
                if (group < last || first + offset < count)
                    clear_one(cell + offset);
            }
        }
    }
}

/// Marks one goal cell and its touched bit. A cell off the map is ignored.
///
/// @param width map width in cells
/// @param height map height in cells
/// @param x goal cell column
/// @param y goal cell row
/// @param set_goal writes the game's goal mark on the cell at a row-major index
/// @param touch sets the touched bit of the cell at a row-major index
template <class SetGoal, class Touch>
void mark_goal_cell(
    uint32_t width, uint32_t height, uint32_t x, uint32_t y, SetGoal&& set_goal, Touch&& touch
) {
    if (x >= width || y >= height)
        return;
    const uint32_t index = width * y + x;
    set_goal(index);
    touch(index);
}

/// Marks every cell of a goal and reports each one that is nearer to the
/// start than all before it, so the last report is the nearest goal cell and
/// the first of equals wins. Squared distances wrap at 32 bits and compare as
/// signed.
///
/// @param start_x start column
/// @param start_y start row
/// @param each_cell calls the function it is given with the column and row of each goal cell
/// @param mark marks the goal cell at a column and row
/// @param nearer receives the column and row of each nearer cell
template <class EachCell, class Mark, class Nearer>
void mark_goal_cells(
    int32_t start_x, int32_t start_y, EachCell&& each_cell, Mark&& mark, Nearer&& nearer
) {
    int32_t best = std::numeric_limits<int32_t>::max();
    each_cell([&](int32_t x, int32_t y) {
        mark(x, y);
        const uint32_t dx = static_cast<uint32_t>(start_x) - static_cast<uint32_t>(x);
        const uint32_t dy = static_cast<uint32_t>(start_y) - static_cast<uint32_t>(y);
        const auto distance = static_cast<int32_t>(dx * dx + dy * dy);
        if (distance < best) {
            best = distance;
            nearer(x, y);
        }
    });
}

/// Mark bits both games keep on a search cell: the state in the low two bits,
/// zero for an unvisited cell, then the goal bit.
inline constexpr uint8_t cell_state = 3;
inline constexpr uint8_t cell_open = 1;
inline constexpr uint8_t cell_closed = 2;
inline constexpr uint8_t cell_blocked = 3;
inline constexpr uint8_t cell_goal = 4;

/// What an open-list node holds in both games.
struct OpenNode {
    int16_t x{};            ///< cell column
    int16_t y{};            ///< cell row
    int32_t cost{};         ///< cost of the route so far
    int32_t key{};          ///< cost plus the weighted estimate, the open list's order
    int16_t terrain_cost{}; ///< cost of entering the cell
    int16_t run{};          ///< steps taken since the last turn
};

/// The values that differ between the games when a neighbour is expanded.
struct ExpandRules {
    uint32_t width{};          ///< map width in cells
    uint32_t height{};         ///< map height in cells
    uint32_t passable_class{}; ///< terrain classes below this are blocked
    uint8_t pass_marks{};      ///< mark bits that let a blocked class through
    int32_t goal_estimate{};   ///< an estimate up to this makes the cell a goal cell
    int32_t early_turn_cost{}; ///< extra cost of a turn made too early
    int32_t early_run_limit{}; ///< a turn is early when the parent's run is below this
};

/// Opens or improves one neighbour of an expanded node.
///
/// A cell off the map, closed or blocked is left alone. An unvisited cell is
/// touched and classified, then closed as blocked or opened with its cost. An
/// open cell that this step reaches for less takes the new direction, run and
/// cost, and moves up the open list.
///
/// `game` supplies the game's own records, by these calls:
/// - `cell(x, y)`: a reference to the cell
/// - `mark(cell)`, `set_mark(cell, mark)`, `set_direction(cell, octant)`
/// - `touch(index)`: sets the cell's touched bit
/// - `classify(cell, x, y, octant)`: the terrain class
/// - `estimate(x, y)`: the distance left, compared with `goal_estimate`
/// - `weighted(estimate)`: what the estimate adds to the key
/// - `move_cost(octant)`, `turn_cost(turn)`, `terrain_cost(terrain_class)`
/// - `open(cell, node)`: inserts the node and links the cell to it
/// - `node(cell)`: the open cell's node
/// - `lower(cell, node)`: stores the cheaper node and moves it up the open list
///
/// @param game the game's records
/// @param rules the game's values
/// @param parent the expanded node
/// @param direction octant the search reached the parent along
/// @param turn turn from that octant, 0 to 7
template <class Game>
void expand_neighbor(
    Game& game, const ExpandRules& rules, const OpenNode& parent, uint8_t direction, uint32_t turn
) {
    const uint32_t octant = (static_cast<uint32_t>(direction) + turn) & 7u;
    const int32_t x = int32_t{parent.x} + step_x[octant];
    const int32_t y = int32_t{parent.y} + step_y[octant];
    const auto column = static_cast<uint32_t>(x);
    const auto row = static_cast<uint32_t>(y);
    if (column >= rules.width || row >= rules.height)
        return;
    auto& cell = game.cell(x, y);
    const uint32_t state = game.mark(cell) & cell_state;
    if (state > cell_open)
        return;
    const auto run = turn == 0 ? static_cast<int16_t>(parent.run + 1) : int16_t{1};
    const auto cost_over = [&](int16_t terrain_cost) {
        return step_cost(
            game.move_cost(octant),
            game.turn_cost(turn),
            terrain_cost,
            parent.cost,
            rules.early_turn_cost,
            turn != 0,
            parent.run < rules.early_run_limit
        );
    };
    if (state == cell_open) {
        OpenNode node = game.node(cell);
        const int32_t cost = cost_over(node.terrain_cost);
        if (cost >= node.cost)
            return;
        game.set_direction(cell, static_cast<uint8_t>(octant));
        node.key = static_cast<int32_t>(
            static_cast<uint32_t>(node.key) + static_cast<uint32_t>(cost) -
            static_cast<uint32_t>(node.cost)
        );
        node.cost = cost;
        node.run = run;
        game.lower(cell, node);
        return;
    }
    game.touch(rules.width * row + column);
    const uint32_t terrain_class = game.classify(cell, x, y, octant);
    if (terrain_class < rules.passable_class && (game.mark(cell) & rules.pass_marks) == 0) {
        game.set_mark(cell, static_cast<uint8_t>(game.mark(cell) | cell_blocked));
        return;
    }
    const int32_t estimate = game.estimate(x, y);
    const uint32_t goal = estimate > rules.goal_estimate ? 0u : uint32_t{cell_goal};
    game.set_mark(cell, static_cast<uint8_t>(game.mark(cell) | cell_open | goal));
    game.set_direction(cell, static_cast<uint8_t>(octant));
    OpenNode node;
    node.x = static_cast<int16_t>(x);
    node.y = static_cast<int16_t>(y);
    node.terrain_cost = game.terrain_cost(terrain_class);
    node.run = run;
    node.cost = cost_over(node.terrain_cost);
    node.key = static_cast<int32_t>(
        static_cast<uint32_t>(node.cost) + static_cast<uint32_t>(game.weighted(estimate))
    );
    game.open(cell, node);
}

/// Takes the best open node and expands it over the search's fan of turns.
///
/// `game` supplies the game's own records, by these calls:
/// - `take_best()`: a copy of the open list's root, which is then popped
/// - `cell_of(node)`: a reference to the node's cell
/// - `mark(cell)`: the cell's mark
/// - `finish(node)`: records the node as the end of the route
/// - `close(cell)`: marks the cell closed
/// - `fan()`: turns expanded either side of straight ahead
/// - `expand(node, cell, turn)`: expands one neighbour
///
/// @param game the game's records
/// @return true when the node lies on a goal cell, with nothing expanded
template <class Game>
[[nodiscard]] bool expand_best_node(Game& game) {
    const auto node = game.take_best();
    auto& cell = game.cell_of(node);
    if ((game.mark(cell) & cell_goal) != 0) {
        game.finish(node);
        return true;
    }
    game.close(cell);
    for (int32_t turn = -game.fan(); turn <= game.fan(); ++turn)
        game.expand(node, cell, static_cast<uint32_t>(turn) & 7u);
    return false;
}

/// Corners a traced route keeps: the 64 nearest the start.
inline constexpr std::size_t route_corner_limit = 64;

/// One cell of a route.
struct RouteCell {
    int16_t x{}; ///< cell column
    int16_t y{}; ///< cell row

    /// Compares both coordinates.
    bool operator==(const RouteCell&) const = default;
};

/// The corners of a route from its finish back to its start. Once the ring is
/// full, each new corner replaces the oldest.
struct RouteCorners {
    std::array<RouteCell, route_corner_limit> ring{};
    uint32_t written{}; ///< corners written, those since replaced included

    /// Adds the next corner towards the start.
    ///
    /// @param cell the corner's cell
    void add(RouteCell cell) noexcept { ring[written++ % route_corner_limit] = cell; }
};

/// Walks a finished search back from its finish to its start, and keeps the
/// finish, each cell where the direction changes, and the start.
///
/// @param start start cell
/// @param finish finish cell
/// @param visit called with each cell the walk leaves, before its direction is read
/// @param direction_at returns the octant a cell was reached along; any other value stops the walk
/// @return the corners; none when the walk was stopped
template <class Visit, class DirectionAt>
[[nodiscard]] RouteCorners
trace_route(RouteCell start, RouteCell finish, Visit&& visit, DirectionAt&& direction_at) {
    RouteCorners corners;
    corners.add(finish);
    int32_t direction = direction_at(finish);
    RouteCell cell = finish;
    while (cell != start) {
        visit(cell);
        const int32_t next = direction_at(cell);
        if (next < 0 || next > 7)
            return {};
        if (next != direction)
            corners.add(cell);
        direction = next;
        cell.x = static_cast<int16_t>(cell.x - step_x[static_cast<std::size_t>(direction)]);
        cell.y = static_cast<int16_t>(cell.y - step_y[static_cast<std::size_t>(direction)]);
    }
    corners.add(start);
    return corners;
}

/// Returns the world coordinate of a footprint's centre along one axis: twice
/// the cell plus the footprint, times eight, kept at 16 bits.
///
/// @param cell cell coordinate
/// @param footprint footprint in cells along the axis
/// @return the world coordinate
[[nodiscard]] inline int16_t footprint_centre(int16_t cell, int16_t footprint) noexcept {
    return static_cast<int16_t>((int32_t{cell} * 2 + footprint) * 8);
}

/// Gives out a traced route's world points, the start first.
///
/// @param corners the route's corners
/// @param footprint_x footprint width in cells
/// @param footprint_y footprint depth in cells
/// @param emit receives each point's two world coordinates
template <class Emit>
void emit_route(
    const RouteCorners& corners, int16_t footprint_x, int16_t footprint_y, Emit&& emit
) {
    const auto kept = std::min<uint32_t>(corners.written, route_corner_limit);
    for (uint32_t back = 1; back <= kept; ++back) {
        const RouteCell cell = corners.ring[(corners.written - back) % route_corner_limit];
        emit(footprint_centre(cell.x, footprint_x), footprint_centre(cell.y, footprint_y));
    }
}

} // namespace oa::sim::ai_shared

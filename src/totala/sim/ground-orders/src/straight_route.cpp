// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/straight_route.hpp"

#include "oa/sim/ground_orders/crowd_routes.hpp"
#include "oa/sim/ground_orders/search_worker.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <optional>

namespace oa::sim::ground_orders {
namespace {

using Cell = ai_shared::RouteCell;

// A turn no search makes past its start. It costs more than any route, and a
// whole route of them still fits 32 bits.
constexpr int32_t forbidden_turn_cost = 1 << 24;
// Past the start a search turns by at most this many eighths.
constexpr uint32_t widest_turn = 2;

// How a unit walks at a corner.
struct Walk {
    uint32_t direction{};
    int32_t run{};   // steps since the last turn
    bool at_start{}; // where a search may turn right round
};

// The entry costs along a line, or none when it lies in none of the eight
// directions, crosses a blocked cell or costs more than the limit.
std::optional<int32_t>
entry_costs(const EntryCosts& costs, Cell from, Cell to, int32_t limit) noexcept {
    const int32_t dx = to.x - from.x, dz = to.y - from.y;
    if (dx != 0 && dz != 0 && std::abs(dx) != std::abs(dz))
        return std::nullopt;
    const auto direction = line_direction(dx, dz);
    int32_t x = from.x, z = from.y, sum = 0;
    for (auto left = line_steps(dx, dz); left > 0; --left) {
        x += ai_shared::step_x[direction];
        z += ai_shared::step_y[direction];
        const auto cost = costs.enter(costs.context, x, z, direction);
        if (cost < 0)
            return std::nullopt;
        sum += cost;
        if (sum > limit)
            return std::nullopt;
    }
    return sum;
}

// What a search charges for the steps and the turn of a line, without its
// entry costs. The walk moves on to the line's end.
int32_t walk_line(Walk& walk, Cell from, Cell to) noexcept {
    const int32_t dx = to.x - from.x, dz = to.y - from.y;
    const auto steps = line_steps(dx, dz);
    if (steps == 0)
        return 0;
    const uint32_t direction = line_direction(dx, dz);
    const auto turn = (direction - walk.direction) & 7u;
    auto cost =
        steps *
        int32_t{ai_shared::move_cost_for(direction, search_cardinal_cost, search_diagonal_cost)};
    if (turn != 0) {
        cost += search_turn_penalty[turn];
        if (walk.run < search_early_run_limit)
            cost += search_early_turn_penalty;
        if (!walk.at_start && std::min(turn, 8u - turn) > widest_turn)
            cost += forbidden_turn_cost;
        walk.run = 0;
    }
    walk = {direction, walk.run + steps, false};
    return cost;
}

// Finds where a diagonal and a straight line between two corners meet, when
// they cost less than the limit with the line to the corner after them.
std::optional<Cell> two_line_corner(
    const EntryCosts& costs,
    const Walk& walk,
    Cell from,
    Cell to,
    Cell after,
    int32_t cost_limit,
    int32_t entry_limit
) noexcept {
    const int32_t dx = to.x - from.x, dz = to.y - from.y;
    const auto diagonal = std::min(std::abs(dx), std::abs(dz));
    const auto shift_x = dx < 0 ? -diagonal : diagonal, shift_z = dz < 0 ? -diagonal : diagonal;
    // The diagonal first, then the straight line first.
    const std::array<Cell, 2> corners{
        Cell{static_cast<int16_t>(from.x + shift_x), static_cast<int16_t>(from.y + shift_z)},
        Cell{static_cast<int16_t>(to.x - shift_x), static_cast<int16_t>(to.y - shift_z)}
    };
    std::optional<Cell> best;
    for (const auto corner : corners) {
        auto ahead = walk;
        auto cost = walk_line(ahead, from, corner);
        cost += walk_line(ahead, corner, to);
        cost += walk_line(ahead, to, after);
        if (cost >= cost_limit)
            continue;
        const auto first = entry_costs(costs, from, corner, entry_limit);
        if (!first)
            continue;
        const auto second = entry_costs(costs, corner, to, entry_limit - *first);
        if (!second || cost + *first + *second >= cost_limit)
            continue;
        cost_limit = cost + *first + *second;
        best = corner;
    }
    return best;
}

std::array<int32_t, 2> heading_between(Cell from, Cell to) noexcept {
    return {(to.x > from.x) - (to.x < from.x), (to.y > from.y) - (to.y < from.y)};
}

// Adds a corner, in the last one's place when it carries on that one's line.
uint32_t append(RouteCornerList& route, uint32_t count, Cell corner) noexcept {
    if (count > 1 && heading_between(route.corners[count - 2], route.corners[count - 1]) ==
                         heading_between(route.corners[count - 1], corner))
        --count;
    route.corners[count] = corner;
    return count + 1;
}

} // namespace

void straighten_route(
    const EntryCosts& costs, uint8_t heading_direction, RouteCornerList& route
) noexcept {
    auto& corners = route.corners;
    const auto count = std::min<uint32_t>(route.count, ai_shared::route_corner_limit);
    // The entry costs from the start to each corner.
    std::array<int32_t, ai_shared::route_corner_limit> entered{};
    for (uint32_t at = 1; at < count; ++at) {
        const auto cost =
            entry_costs(costs, corners[at - 1], corners[at], std::numeric_limits<int32_t>::max());
        if (!cost)
            return;
        entered[at] = entered[at - 1] + *cost;
    }
    Walk walk{heading_direction, search_start_run, true};
    uint32_t kept = 1;
    // The corners before `from` are rewritten in place: a stretch of two lines
    // or more becomes two at most.
    for (uint32_t from = 0; from + 1 < count && kept < navigation_capacity;) {
        // What the route as found charges from here to each later corner.
        std::array<int32_t, ai_shared::route_corner_limit> charged{};
        auto ahead = walk;
        for (uint32_t at = from + 1; at < count; ++at)
            charged[at] = charged[at - 1] + walk_line(ahead, corners[at - 1], corners[at]);
        const auto start = corners[from];
        auto middle = start;
        auto to = count - 1;
        for (; to > from + 1; --to) {
            const auto after = std::min(to + 1, count - 1);
            const auto entry_limit = entered[to] - entered[from];
            const auto corner = two_line_corner(
                costs,
                walk,
                start,
                corners[to],
                corners[after],
                charged[after] + entry_limit,
                entry_limit
            );
            if (corner) {
                middle = *corner;
                break;
            }
        }
        const auto end = corners[to];
        (void)walk_line(walk, start, middle);
        (void)walk_line(walk, middle, end);
        if (middle != start && middle != end)
            kept = append(route, kept, middle);
        kept = append(route, kept, end);
        from = to;
    }
    route.count = kept;
}

} // namespace oa::sim::ground_orders

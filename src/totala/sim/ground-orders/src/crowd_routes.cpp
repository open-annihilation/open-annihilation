// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/crowd_routes.hpp"

#include "oa/sim/ai_shared/path_search.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace oa::sim::ground_orders {
namespace {

// What a unit of the middle speed books beside its route, and how much it
// minds the crowd.
constexpr int32_t middle_amount = 4;
constexpr int32_t middle_care = 16;
constexpr uint32_t least_amount = 2, most_amount = 12;
constexpr uint32_t least_care = 8, most_care = 40;

// One middling route through a block, as one middling unit minds it, and the
// most of those a step pays for.
constexpr int32_t one_route = 2 * middle_amount * middle_care;
constexpr int32_t most_routes = 12 * one_route;

// The straight way to the goal is looked at every so many steps.
constexpr int32_t look_distance = 4;
constexpr int32_t straight_step_cost = 16;

// A block is two cells wide, so every second step is booked.
constexpr int32_t booked_step = 2;

constexpr uint32_t direction_mask = crowd_directions - 1;

int32_t sign(int32_t value) noexcept {
    return (value > 0) - (value < 0);
}

// Columns and rows of a leg.
std::array<int32_t, 2> leg_span(const BookedRoute& route, int32_t leg) noexcept {
    const auto& from = route.corners[static_cast<std::size_t>(leg)];
    const auto& to = route.corners[static_cast<std::size_t>(leg) + 1];
    return {to[0] - from[0], to[1] - from[1]};
}

int32_t leg_steps(const BookedRoute& route, int32_t leg) noexcept {
    const auto span = leg_span(route, leg);
    return line_steps(span[0], span[1]);
}

// Adds an amount to the blocks beside every booked step of part of a leg, and
// twice as much to the block under it.
void book_leg(
    const CrowdCounts& crowd,
    const BookedRoute& route,
    int32_t leg,
    int32_t first,
    int32_t end,
    uint16_t amount
) noexcept {
    const auto span = leg_span(route, leg);
    const auto steps = line_steps(span[0], span[1]);
    if (steps == 0)
        return;
    const auto& from = route.corners[static_cast<std::size_t>(leg)];
    const auto direction = line_direction(span[0], span[1]);
    const auto across = (direction + 2u) & direction_mask;
    const auto add = [&](int32_t column, int32_t row, uint32_t by) {
        if (column < 0 || row < 0 || column >= crowd.columns || row >= crowd.rows)
            return;
        auto& count =
            crowd.counts
                [(static_cast<std::size_t>(row) * static_cast<std::size_t>(crowd.columns) +
                  static_cast<std::size_t>(column)) *
                     crowd_directions +
                 direction];
        count = static_cast<uint16_t>(count + by);
    };
    for (int32_t step = (first + 1) & ~1; step < end; step += booked_step) {
        const auto column = crowd_block(from[0] + span[0] * step / steps, route.footprint_x);
        const auto row = crowd_block(from[1] + span[1] * step / steps, route.footprint_z);
        const int32_t side_x = ai_shared::step_x[across], side_z = ai_shared::step_y[across];
        add(column - side_x, row - side_z, amount);
        add(column, row, 2u * amount);
        add(column + side_x, row + side_z, amount);
    }
}

void book_rest(const CrowdCounts& crowd, const BookedRoute& route, uint16_t amount) noexcept {
    for (int32_t leg = route.leg; leg + 1 < route.count; ++leg)
        book_leg(
            crowd, route, leg, leg == route.leg ? route.step : 0, leg_steps(route, leg), amount
        );
}

uint16_t taken_back(const BookedRoute& route) noexcept {
    return static_cast<uint16_t>(0u - route.amount);
}

// The first cell of a footprint whose middle is at a world coordinate.
int32_t footprint_cell(int32_t world, int32_t footprint) noexcept {
    return (world / 8 - footprint) / 2;
}

// How far along a leg a cell is, by the axis the leg goes farther on.
int32_t step_along(const BookedRoute& route, int32_t leg, std::array<int32_t, 2> cell) noexcept {
    const auto span = leg_span(route, leg);
    const auto steps = line_steps(span[0], span[1]);
    const std::size_t axis = std::abs(span[1]) == steps ? 1 : 0;
    const auto gone = cell[axis] - route.corners[static_cast<std::size_t>(leg)][axis];
    return std::min(span[axis] < 0 ? -gone : gone, steps);
}

} // namespace

uint8_t line_direction(int32_t dx, int32_t dz) noexcept {
    const auto columns = std::abs(dx), rows = std::abs(dz);
    const auto x = 2 * columns > rows ? sign(dx) : 0;
    const auto z = 2 * rows > columns ? sign(dz) : 0;
    for (uint8_t direction = 0; direction < crowd_directions; ++direction)
        if (ai_shared::step_x[direction] == x && ai_shared::step_y[direction] == z)
            return direction;
    return 0;
}

int32_t line_steps(int32_t dx, int32_t dz) noexcept {
    return std::max(std::abs(dx), std::abs(dz));
}

int32_t crowd_block(int32_t cell, int32_t footprint) noexcept {
    return (2 * cell + footprint) >> 2;
}

uint8_t crowd_amount(int32_t speed) noexcept {
    const auto pace = static_cast<uint32_t>(speed);
    if (pace == 0)
        return most_amount;
    constexpr uint32_t middle = uint32_t{middle_amount} * crowd_middle_speed;
    return static_cast<uint8_t>(std::clamp((middle + pace / 2) / pace, least_amount, most_amount));
}

int32_t crowd_care(int32_t speed) noexcept {
    constexpr uint32_t speed_step = crowd_middle_speed / middle_care;
    return static_cast<int32_t>(
        std::clamp(static_cast<uint32_t>(speed) / speed_step, least_care, most_care)
    );
}

int32_t crowd_charge(
    const CrowdView& view, int32_t x, int32_t z, uint32_t direction, int32_t against
) noexcept {
    if (view.counts == nullptr)
        return 0;
    const auto column = crowd_block(x, view.footprint_x), row = crowd_block(z, view.footprint_z);
    if (column < 0 || row < 0 || column >= view.columns || row >= view.rows)
        return 0;
    const auto* counts =
        view.counts + (static_cast<std::size_t>(row) * static_cast<std::size_t>(view.columns) +
                       static_cast<std::size_t>(column)) *
                          crowd_directions;
    const auto booked = [&](uint32_t turn) -> int32_t {
        return counts[(direction + turn) & direction_mask];
    };
    const auto along = view.care * (booked(0) + booked(1) + booked(2) + booked(6) + booked(7));
    const auto opposed = view.care * (booked(3) + booked(4) + booked(5));
    return (std::min(along, most_routes) * crowd_charge_along +
            std::min(opposed, most_routes) * against) /
           one_route;
}

int32_t crowd_weight(
    const CrowdView& view, int32_t weight, std::array<int32_t, 2> start, std::array<int32_t, 2> goal
) noexcept {
    if (view.counts == nullptr || weight >= crowd_weight_limit)
        return weight;
    const auto dx = goal[0] - start[0], dz = goal[1] - start[1];
    const auto steps = line_steps(dx, dz);
    const auto direction = line_direction(dx, dz);
    int32_t charged = 0, looks = 0;
    for (int32_t step = look_distance; step < steps; step += look_distance, ++looks)
        charged += crowd_charge(
            view,
            start[0] + dx * step / steps,
            start[1] + dz * step / steps,
            direction,
            crowd_charge_along
        );
    if (looks == 0)
        return weight;
    const auto raised = weight + int64_t{weight} * charged / (int64_t{straight_step_cost} * looks);
    return static_cast<int32_t>(std::min<int64_t>(raised, crowd_weight_limit));
}

BookedRoute booked_route(
    std::span<const RoutePoint> points,
    int32_t footprint_x,
    int32_t footprint_z,
    uint8_t amount,
    uint8_t player
) noexcept {
    BookedRoute route;
    const auto count = std::min(points.size(), route.corners.size());
    for (std::size_t at = 0; at < count; ++at)
        route.corners[at] = {
            static_cast<int16_t>(footprint_cell(points[at][0], footprint_x)),
            static_cast<int16_t>(footprint_cell(points[at][1], footprint_z))
        };
    route.count = static_cast<uint8_t>(count);
    route.amount = amount;
    route.footprint_x = static_cast<uint8_t>(footprint_x);
    route.footprint_z = static_cast<uint8_t>(footprint_z);
    route.player = player;
    return route;
}

bool booked_route_valid(const BookedRoute& route) noexcept {
    if (route.count == 0)
        return true;
    return route.count >= 2 && route.count <= route.corners.size() && route.leg + 1 < route.count &&
           route.player < OA_PLAYER_COUNT && route.amount <= most_amount && route.step >= 0 &&
           route.step <= leg_steps(route, route.leg);
}

void book_route(const CrowdCounts& crowd, const BookedRoute& route) noexcept {
    book_rest(crowd, route, route.amount);
}

void give_back_route(const CrowdCounts& crowd, BookedRoute& route) noexcept {
    book_rest(crowd, route, taken_back(route));
    route.count = 0;
}

void follow_route(
    const CrowdCounts& crowd,
    BookedRoute& route,
    const Navigation* navigation,
    std::array<int32_t, 2> cell
) noexcept {
    if (route.count == 0)
        return;
    const auto held = navigation != nullptr ? static_cast<int32_t>(navigation->count) : 0;
    const auto leg = route.count - held;
    const auto is_corner = [&](int32_t point, int32_t corner) {
        const auto& at = navigation->points[static_cast<std::size_t>(point)];
        const auto& booked = route.corners[static_cast<std::size_t>(corner)];
        return footprint_cell(at[0], route.footprint_x) == booked[0] &&
               footprint_cell(at[1], route.footprint_z) == booked[1];
    };
    if (held < 2 || leg < 0 || !is_corner(1, leg + 1) || !is_corner(held - 1, route.count - 1)) {
        give_back_route(crowd, route);
        return;
    }
    const auto passed = taken_back(route);
    while (route.leg < leg) {
        book_leg(crowd, route, route.leg, route.step, leg_steps(route, route.leg), passed);
        ++route.leg;
        route.step = 0;
    }
    if (route.leg != leg)
        return;
    const auto step = step_along(route, leg, cell);
    if (route.step < step) {
        book_leg(crowd, route, leg, route.step, step, passed);
        route.step = static_cast<int16_t>(step);
    }
}

} // namespace oa::sim::ground_orders

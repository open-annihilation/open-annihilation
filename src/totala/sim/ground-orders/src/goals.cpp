// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/goals.hpp"
#include "oa/sim/ai_shared/ground_goals.hpp"

namespace oa::sim::ground_orders {
namespace {
namespace shared = ai_shared::ground_goals;

constexpr uint32_t half_cell = 0x80000; // half a 16-unit cell in 16.16

// Footprint-origin cell of a 16.16 world coordinate (arithmetic shift).
int16_t origin_cell(Fixed position, int16_t footprint) noexcept {
    const auto biased = static_cast<int32_t>(
        static_cast<uint32_t>(position) - static_cast<uint32_t>(footprint) * half_cell + half_cell
    );
    return static_cast<int16_t>(biased >> 20);
}

// Whole cells in the range, squared.
int32_t squared_cells(int32_t range) noexcept {
    const auto cells = range / 0x10;
    return shared::wrap_mul(cells, cells);
}

shared::Centre centre_of(const Goal& g) noexcept {
    return {g.cell[0], g.cell[1]};
}

shared::Border border_of(const Goal& g) noexcept {
    return {g.left, g.right, g.top, g.bottom};
}

shared::Footprint footprint_of(const sim::unit_movement::Unit& u) noexcept {
    return {u.footprint[0], u.footprint[1]};
}
} // namespace

Goal make_goal(
    sim::simulation_state::Order& order,
    const sim::unit_movement::Unit& unit,
    const Point& target,
    int32_t tolerance
) {
    Goal g;
    g.order = &order;
    g.shape = GoalShape::circle;
    g.cell = {origin_cell(target[0], unit.footprint[0]), origin_cell(target[2], unit.footprint[1])};
    g.tolerance = tolerance;
    g.radius_squared = squared_cells(tolerance);
    return g;
}

Goal make_ring_goal(
    sim::simulation_state::Order& order,
    const sim::unit_movement::Unit& unit,
    const Point& centre,
    int32_t outer,
    int32_t inner
) {
    Goal g;
    g.order = &order;
    g.shape = GoalShape::ring;
    g.cell = {origin_cell(centre[0], unit.footprint[0]), origin_cell(centre[2], unit.footprint[1])};
    g.tolerance = outer;
    g.inner_range = inner;
    g.radius_squared = squared_cells(outer);
    g.inner_radius_squared = squared_cells(inner);
    return g;
}

Goal make_outline_goal(
    sim::simulation_state::Order& order,
    const sim::unit_movement::Unit& builder,
    std::array<int16_t, 2> site,
    std::array<int16_t, 2> size
) {
    Goal g;
    g.order = &order;
    g.shape = GoalShape::outline;
    g.left = int32_t{site[0]} - builder.footprint[0];
    g.top = int32_t{site[1]} - builder.footprint[1];
    g.right = int32_t{size[0]} + site[0];
    g.bottom = int32_t{size[1]} + site[1];
    return g;
}

Goal make_build_goal(
    sim::simulation_state::Order& order,
    const sim::unit_movement::Unit& builder,
    const Point& destination,
    int16_t footprint_x,
    int16_t footprint_z
) {
    return make_outline_goal(
        order,
        builder,
        {origin_cell(destination[0], footprint_x), origin_cell(destination[2], footprint_z)},
        {footprint_x, footprint_z}
    );
}

bool goal_contains(const Goal& g, int32_t x, int32_t z) noexcept {
    switch (g.shape) {
    case GoalShape::circle:
        return shared::circle_contains(centre_of(g), g.radius_squared, x, z);
    case GoalShape::ring: {
        const auto gap = shared::squared_gap(centre_of(g), x, z);
        return g.inner_radius_squared <= gap && gap <= g.radius_squared;
    }
    case GoalShape::outline:
        return shared::border_contains(border_of(g), x, z);
    }
    return false;
}

bool goal_contains_unit(const Goal& g, const sim::unit_movement::Unit& unit) noexcept {
    return goal_contains(g, unit.cell[0], unit.cell[1]);
}

bool same_goal(const Goal& a, const Goal& b) noexcept {
    return a.order == b.order && a.shape == b.shape && a.cell == b.cell &&
           a.tolerance == b.tolerance && a.radius_squared == b.radius_squared &&
           a.inner_range == b.inner_range && a.inner_radius_squared == b.inner_radius_squared &&
           a.left == b.left && a.right == b.right && a.top == b.top && a.bottom == b.bottom;
}

int32_t goal_cost(const Goal& g, int32_t x, int32_t z) noexcept {
    switch (g.shape) {
    case GoalShape::circle:
        return shared::circle_cost(centre_of(g), g.tolerance, x, z);
    case GoalShape::ring:
        // The inner range is measured by the same weighted distance as the outer.
        return shared::ring_cost(centre_of(g), g.tolerance, x, z, [&g](int32_t gap) {
            return gap < g.inner_range ? shared::wrap_sub(g.inner_range, gap) : 0;
        });
    case GoalShape::outline:
        return shared::border_cost(border_of(g), x, z);
    }
    return 0;
}

Point goal_position(const Goal& g, const sim::unit_movement::Unit& u) noexcept {
    const auto footprint = footprint_of(u);
    shared::Spot spot;
    switch (g.shape) {
    case GoalShape::circle:
        spot = shared::standing_spot(centre_of(g), footprint);
        break;
    case GoalShape::ring:
        spot = shared::ring_spot(
            centre_of(g), footprint, {u.position[0], u.position[2]}, g.inner_range, g.tolerance
        );
        break;
    case GoalShape::outline: {
        // The middle column of the border's bottom row.
        const auto column = static_cast<int16_t>(shared::wrap_add(g.right, g.left) / 2);
        spot = shared::standing_spot({column, static_cast<int16_t>(g.bottom)}, footprint);
        break;
    }
    }
    return {spot.x, 0, spot.z};
}
} // namespace oa::sim::ground_orders

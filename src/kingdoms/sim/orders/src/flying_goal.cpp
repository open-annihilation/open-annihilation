// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/orders/flying_goal.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/sim/air_goal_shared.hpp"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <type_traits>

namespace oa::kingdoms::sim::orders {
namespace {
namespace goals = oa::sim::air_goal_shared;
using map::CellPoint;

constexpr oa_ref32 target_kind = 2;
constexpr oa_ref32 seek_kind = 3;

/// Stops when the match cannot supply a required record.
[[noreturn]] void missing(const char* name) {
    std::fprintf(stderr, "flying goal requires %s\n", name);
    std::abort();
}

/// Requires the table operation reached by this order.
template <class Function>
Function need(Function fn, const char* name) {
    if (fn == nullptr)
        missing(name);
    return fn;
}

/// Reads a unit position by value.
CellPoint position(const KingdomsUnit& unit) {
    return {unit.pos_x, unit.pos_y, unit.pos_z};
}

/// Reads the selected weapon's range, checking the slot before indexing.
int32_t selected_range(const KingdomsUnit& unit, const FlyingGoalHooks& hooks) {
    const auto slot =
        static_cast<uint8_t>(need(hooks.selected_slot, "selected_slot")(hooks.context, unit));
    if (slot >= std::extent_v<decltype(unit.weapons)>)
        missing("weapon slot");
    return need(hooks.weapon, "weapon")(hooks.context, unit.weapons[slot].weapon).range;
}
} // namespace

OrderTarget& air_goal_follow_unit(
    OrderTarget& goal,
    const KingdomsOrder& order,
    KingdomsUnit& target,
    const movement::GoalHooks& links,
    const FlyingGoalHooks& hooks
) {
    goal.owner = {target_kind, order.self};
    movement::bind_flying_target(goal, &target, links);
    const auto resolve = need(hooks.unit, "unit");
    const KingdomsUnit& unit = resolve(hooks.context, order.bound);
    goals::follow_unit(
        goal,
        order.bound,
        [&] {
            goal.position_x = unit.pos_x;
            goal.position_y = unit.pos_y;
            goal.position_z = unit.pos_z;
        },
        [&] {
            const auto& linked = resolve(hooks.context, goal.target);
            const auto& def = need(hooks.definition, "definition")(hooks.context, linked.def);
            return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
        },
        [&] {
            if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0)
                return 0;
            return selected_range(unit, hooks);
        },
        goals::RangeRead::repeat_nonzero
    );
    return goal;
}

void air_goal_set_altitude(
    OrderTarget& goal,
    int16_t altitude,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots
) {
    goals::set_altitude(
        goal,
        altitude,
        [&] {
            const CellPoint point{goal.position_x, goal.position_y, goal.position_z};
            const int32_t sea = game.sea_level;
            if (sea < map::map_ground_height(game, plots, point))
                return map::map_ground_height(game, plots, point);
            return sea;
        },
        [&](int32_t height) { goal.position_y = height; }
    );
}

void air_goal_set_bearing(OrderTarget& goal, uint16_t bearing) {
    goals::set_bearing(goal, bearing);
}

void air_goal_set_arrival_radius(OrderTarget& goal, int16_t radius) {
    goals::set_arrival_radius(goal, radius);
}

SeekGoal&
air_goal_seek(SeekGoal& goal, const KingdomsOrder& order, CellPoint from, CellPoint step) {
    goal.owner = {seek_kind, order.self};
    goal.hold = 0;
    goals::seek(goal, order.bound, from, step);
    return goal;
}

int32_t air_goal_step(SeekGoal& goal, CellPoint& out, const FlyingGoalHooks& hooks) {
    goals::advance(goal, out, movement::sim_heading_between_points, [&] {
        const auto& unit = need(hooks.unit, "unit")(hooks.context, goal.unit);
        const auto& motion = need(hooks.motion, "motion")(hooks.context, unit.motion);
        const auto& def = need(hooks.definition, "definition")(hooks.context, unit.def);
        return movement::turn_rate_now(def, motion);
    });
    return 1;
}

int32_t air_goal_near(const SeekGoal& goal, const KingdomsUnit& unit) {
    return goals::near(goal, position(unit), [](int32_t x, int32_t z) {
        return base::game_math::planar_length(x, z, base::game_math::SumOfSquares{});
    });
}

int32_t air_goal_heading(const SeekGoal& goal, uint16_t& out, const FlyingGoalHooks& hooks) {
    const auto& unit = need(hooks.unit, "unit")(hooks.context, goal.unit);
    std::optional<uint16_t> hold;
    if (air_goal_near(goal, unit))
        hold = static_cast<uint16_t>(unit.heading);
    out = goals::seek_heading(goal, position(unit), movement::sim_heading_between_points, hold);
    return 1;
}

} // namespace oa::kingdoms::sim::orders

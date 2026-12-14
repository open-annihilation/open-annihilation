// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <span>

namespace oa::kingdoms::sim::movement {
struct GoalHooks;
struct Motion;
} // namespace oa::kingdoms::sim::movement

namespace oa::kingdoms::sim::orders {

using OrderTarget = map::FlyingGoal;
using SeekGoal = map::FlyingGoal::Seek;

/// Match tables for flying orders. A missing call ends the match and names it.
struct FlyingGoalHooks {
    void* context{};
    /// Resolves the flying or followed unit's reference.
    KingdomsUnit& (*unit)(void* context, oa_ref32 ref){};
    /// Resolves the type named by a unit.
    const KingdomsUnitDef& (*definition)(void* context, oa_ref32 ref){};
    /// Resolves a flying unit's motion, including road and water flags.
    const movement::Motion& (*motion)(void* context, oa_ref32 ref){};
    /// Returns the selected slot of the flying unit in the low byte. No writes.
    uint32_t (*selected_slot)(void* context, const KingdomsUnit& unit){};
    /// Resolves the weapon named by that slot.
    const KingdomsWeapon& (*weapon)(void* context, oa_ref32 ref){};
};

/// Follows a unit, matching a flyer's heading at the selected weapon's range.
/// @param[in,out] goal target storage
/// @param order owning order and flying unit
/// @param[in,out] target unit to link
/// @param links movement link operations
/// @param hooks match tables and weapon choice
/// @return the goal
OrderTarget& air_goal_follow_unit(
    OrderTarget& goal,
    const KingdomsOrder& order,
    KingdomsUnit& target,
    const movement::GoalHooks& links,
    const FlyingGoalHooks& hooks
);

/// Sets the altitude, measuring from the higher of ground and sea for a surface goal.
/// @param[in,out] goal target storage
/// @param altitude world units
/// @param game map dimensions and sea level
/// @param plots terrain in row order
void air_goal_set_altitude(
    OrderTarget& goal,
    int16_t altitude,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots
);

/// Fixes the heading.
/// @param[in,out] goal target storage
/// @param bearing heading in turns of 65536
void air_goal_set_bearing(OrderTarget& goal, uint16_t bearing);

/// Sets the arrival radius.
/// @param[in,out] goal target storage
/// @param radius world units
void air_goal_set_arrival_radius(OrderTarget& goal, int16_t radius);

/// Starts a sliding goal with the heading request clear.
/// @param[in,out] goal sliding goal storage
/// @param order owning order and flying unit
/// @param from starting point in 16.16
/// @param step displacement per tick in 16.16
/// @return the goal
SeekGoal&
air_goal_seek(SeekGoal& goal, const KingdomsOrder& order, map::CellPoint from, map::CellPoint step);

/// Advances a sliding point and turns its step toward the requested heading.
/// @param[in,out] goal sliding goal storage
/// @param[out] out point before the step
/// @param hooks match tables
/// @return one
int32_t air_goal_step(SeekGoal& goal, map::CellPoint& out, const FlyingGoalHooks& hooks);

/// Tests the horizontal distance to the sliding point.
/// @param goal sliding goal
/// @param unit flying unit
/// @return one inside 48 world units, zero otherwise
[[nodiscard]] int32_t air_goal_near(const SeekGoal& goal, const KingdomsUnit& unit);

/// Faces the point until arrival, then holds the requested or current heading.
/// @param goal sliding goal
/// @param[out] out heading in turns of 65536
/// @param hooks match tables
/// @return one
int32_t air_goal_heading(const SeekGoal& goal, uint16_t& out, const FlyingGoalHooks& hooks);

} // namespace oa::kingdoms::sim::orders

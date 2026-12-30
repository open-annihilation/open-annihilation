// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <span>

namespace oa::kingdoms::sim::movement {
struct AirborneLink;
struct GoalHooks;
struct Motion;
} // namespace oa::kingdoms::sim::movement

namespace oa::kingdoms::sim::orders {

using OrderTarget = map::FlyingGoal;
using SeekGoal = map::FlyingGoal::Seek;

/// Prepends the link to a live, free unit's callback list. Otherwise clears both links.
/// References are the list owner's tokens for the link and unit.
void boneyards_link_object_by_flags(
    movement::AirborneLink& link, oa_ref32 self, KingdomsUnit* unit, oa_ref32 target
) noexcept;

/// Builds a callback link, retaining its object even when no unit can be linked.
movement::AirborneLink& make_unit_link(
    movement::AirborneLink& link,
    oa_ref32 self,
    KingdomsUnit* unit,
    oa_ref32 target,
    oa_ref32 object
) noexcept;

/// Moves a flying goal's callback to a live, free unit or detaches it.
/// @param[in,out] env match units and callback stores
/// @param goal one-based goal token
/// @param[in,out] link link that movement stores back into the goal
/// @param[in,out] target new unit, or null to detach
void rebind_flying_goal_link(
    OrderQueueEnv& env, oa_ref32 goal, movement::AirborneLink& link, KingdomsUnit* target
) noexcept;

/// Removes a flying goal's callback before its slot is released.
/// @param[in,out] env match units and callback stores
/// @param goal one-based token of the live flying goal
void unlink_flying_goal(OrderQueueEnv& env, oa_ref32 goal) noexcept;

/// Both point and follow orders use the same flying target methods.
inline constexpr oa_ref32 flying_target_kind = 2;

/// A sliding goal continues to advance on arrival, even without a requested heading.
inline constexpr oa_ref32 seek_kind = 3;
inline constexpr int32_t keep_sliding_goal = 1;

/// A goal in the queue's bounded store and its one-based reference.
struct StoredFlyingGoal {
    OrderTarget& goal;
    uint32_t token{};
};

/// Starts a flying target's lifetime in the next available slot.
[[nodiscard]] StoredFlyingGoal take_flying_goal(GoalStore* store);

/// Sets the point, unit and owning order on a newly allocated goal.
void init_flying_point(
    OrderTarget& goal,
    const KingdomsOrder& order,
    const map::CellPoint& point,
    const movement::GoalHooks& links
);

/// Takes the next free slot and builds a point goal owned by the given order.
/// The caller sets any radius or bearing before attaching the token.
[[nodiscard]] StoredFlyingGoal air_goal_at_point(
    GoalStore& store,
    const KingdomsOrder& order,
    const map::CellPoint& point,
    const movement::GoalHooks& links
);

/// Where a circling worker flies next, and the heading it holds there.
struct CirclingPoint {
    map::CellPoint point{};
    uint16_t bearing{};
};

/// Picks a flying worker's next place on the circle around its work.
/// Two draws spread the heading, then two spread the distance by up to seven units each way.
/// @param[in,out] random_state match generator, drawn from four times
/// @param from worker's position
/// @param work point the worker circles, whose height the result keeps
/// @param build_distance radius of the circle in world units
/// @return the place to fly to and the heading that led there
[[nodiscard]] CirclingPoint air_circling_point(
    uint32_t& random_state,
    const map::CellPoint& from,
    const map::CellPoint& work,
    uint16_t build_distance
);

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

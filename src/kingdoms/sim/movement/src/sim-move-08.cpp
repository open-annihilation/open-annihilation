// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The heading a flying goal asks for, and whether the unit has reached it.

#include "oa/kingdoms/sim/movement/vtol_goal.hpp"

#include "oa/base/game_math/extended.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::movement {
namespace {

namespace gm = oa::base::game_math;

/// Wrapped 32-bit difference.
[[nodiscard]] int32_t wrapped_difference(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Absolute value of a wrapped difference.
///
/// The sign is the arithmetic shift, then the bits are flipped and adjusted.
/// The subtraction wraps, so the most negative 32-bit value stays that value.
[[nodiscard]] int32_t wrapped_absolute(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t sign = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ sign) - sign);
}

/// Horizontal distance in world units, at 53-bit precision.
///
/// Each square, their sum, the square root and the scale from 16.16 are
/// rounded once, to nearest, ties to even. That is the precision the
/// simulation leaves in place.
[[nodiscard]] gm::Extended horizontal_distance(int32_t dx, int32_t dz) noexcept {
    const gm::Extended east = gm::to_extended(dx);
    const gm::Extended north = gm::to_extended(dz);
    const gm::Extended east_square = gm::multiply(east, east, gm::Precision::bits_53);
    const gm::Extended north_square = gm::multiply(north, north, gm::Precision::bits_53);
    const gm::Extended sum = gm::add(east_square, north_square, gm::Precision::bits_53);
    const gm::Extended root = gm::square_root(sum, gm::Precision::bits_53);
    const gm::Extended scale = gm::to_extended(goal_position_scale);
    return gm::multiply(root, scale, gm::Precision::bits_53);
}

} // namespace

int32_t sim_pick_goal_heading(const VtolGoal& goal, uint16_t& heading, const VtolGoalHooks& hooks) {
    const uint16_t bits = goal.flags;
    if ((bits & goal_follow_target) != 0 && goal.target != nullptr) {
        if ((bits & goal_sweet_spot_heading) != 0) {
            if (hooks.sweet_spot == nullptr)
                not_implemented("sweet_spot");
            GoalPoint sweet{};
            hooks.sweet_spot(hooks.context, *goal.target, sweet);
            if (hooks.heading_between == nullptr)
                not_implemented("heading_between");
            GoalPoint from{};
            from.x = goal.unit->pos_x;
            from.y = goal.unit->pos_y;
            from.z = goal.unit->pos_z;
            const uint32_t turned = hooks.heading_between(hooks.context, from, sweet);
            heading = static_cast<uint16_t>(turned);
            return 1;
        }
        if ((bits & goal_use_stored_heading) == 0) {
            heading = goal.target->heading;
            return 1;
        }
        heading = goal.stored_heading;
        return 1;
    }
    if ((bits & goal_use_stored_heading) == 0)
        return 0;
    heading = goal.stored_heading;
    return 1;
}

int32_t
sim_unit_reaches_goal(const VtolGoal& goal, const KingdomsUnit& unit, const VtolGoalHooks& hooks) {
    if (hooks.goal_point == nullptr)
        not_implemented("goal_point");
    GoalPoint point{};
    hooks.goal_point(hooks.context, goal, point);
    const int32_t dz = wrapped_difference(unit.pos_z, point.z);
    const int32_t dx = wrapped_difference(unit.pos_x, point.x);
    const gm::Extended distance = horizontal_distance(dx, dz);
    const uint16_t bits = goal.flags;
    if ((bits & goal_own_radius) != 0) {
        const gm::Extended limit = gm::to_extended(static_cast<int32_t>(goal.arrive_radius));
        if (gm::compare(distance, limit) >= 0)
            return 0;
        return 1;
    }
    if (gm::compare(distance, gm::to_extended(goal_default_reach)) > 0)
        return 0;
    if ((bits & goal_requires_target) != 0 && goal.target == nullptr)
        return 0;
    if ((bits & goal_match_heading) != 0 && unit.heading != goal.target->heading)
        return 0;
    if ((bits & goal_same_height) != 0) {
        const int32_t dy = wrapped_difference(unit.pos_y, point.y);
        if (wrapped_absolute(dy) > goal_height_limit)
            return 0;
    }
    return 1;
}

} // namespace oa::kingdoms::sim::movement

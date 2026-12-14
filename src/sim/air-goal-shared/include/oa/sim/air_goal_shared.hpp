// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace oa::sim::air_goal_shared {

// Bits of AirGoal.flags for target goals.
inline constexpr uint16_t goal_track_unit = 0x0001;       // point follows the linked unit
inline constexpr uint16_t goal_stand_off = 0x0002;        // offset along the linked unit's heading
inline constexpr uint16_t goal_match_heading = 0x0004;    // arrival needs the linked unit's heading
inline constexpr uint16_t goal_fixed_altitude = 0x0008;   // altitude set explicitly
inline constexpr uint16_t goal_arrival_radius = 0x0010;   // arrival inside arrival_radius
inline constexpr uint16_t goal_terrain_altitude = 0x0020; // altitude is above the surface
inline constexpr uint16_t goal_fixed_bearing = 0x0040;    // heading from AirGoal.bearing

// Bit of AirGoal.flags for seek goals.
inline constexpr uint16_t seek_turn_to_heading = 0x0001;

// Altitude ceiling of every target goal point, 16.16.
inline constexpr int32_t goal_altitude_limit = 0x1ff0000;
// Stand-off used when the selected weapon has no range.
inline constexpr int32_t goal_default_stand_off = 0x640000;
// Arrival distance of seek goals, world units.
inline constexpr double seek_arrival_distance = 48.0;

/// Fixes a target altitude and, for a terrain goal, updates the point.
/// @param[in,out] goal target record
/// @param altitude height in world units
/// @param surface reads the surface at the target in whole units
/// @param set_y writes the target height in 16.16
template <class Goal, class Surface, class SetY>
void set_altitude(Goal& goal, int16_t altitude, Surface surface, SetY set_y) {
    goal.flags |= goal_fixed_altitude;
    goal.altitude = altitude;
    if ((goal.flags & goal_terrain_altitude) == 0)
        return;
    const uint32_t height = static_cast<uint32_t>(surface()) + static_cast<uint32_t>(altitude);
    set_y(std::min(static_cast<int32_t>(height << 16), goal_altitude_limit));
}

/// Fixes the target bearing.
/// @param[in,out] goal target record
/// @param bearing heading in turns of 65536
template <class Goal>
void set_bearing(Goal& goal, uint16_t bearing) noexcept {
    goal.flags |= goal_fixed_bearing;
    goal.bearing = bearing;
}

/// Sets the distance at which the flyer can stop.
/// @param[in,out] goal target record
/// @param radius distance in world units
template <class Goal>
void set_arrival_radius(Goal& goal, int16_t radius) noexcept {
    goal.flags |= goal_arrival_radius;
    goal.arrival_radius = radius;
}

/// Some flyers select their weapon again after finding a usable range.
enum class RangeRead { once, repeat_nonzero };

/// Starts tracking a linked unit from the flyer's current position.
/// @param[in,out] goal target with its link already bound
/// @param unit flying unit reference
/// @param start copies the flyer's position into the goal
/// @param flies tests the linked unit's definition
/// @param range reads the stand-off range in world units, zero for the default
/// @param read whether to select the weapon again for a nonzero range
template <class Goal, class Unit, class Start, class Flies, class Range>
void follow_unit(
    Goal& goal, Unit unit, Start start, Flies flies, Range range, RangeRead read = RangeRead::once
) {
    goal.arrival_radius = 0;
    goal.altitude = 0;
    goal.unit = unit;
    start();
    goal.query_point = -1;
    if (!flies()) {
        goal.flags = goal_track_unit;
        return;
    }
    goal.flags = goal_track_unit | goal_stand_off | goal_match_heading;
    const int32_t first = range();
    if (first == 0) {
        goal.stand_off = goal_default_stand_off;
        return;
    }
    const auto distance = static_cast<uint32_t>(read == RangeRead::once ? first : range());
    goal.stand_off = static_cast<int32_t>(distance << 16);
}

/// Starts a sliding goal without a turn request.
/// @param[in,out] goal seek record
/// @param unit flying unit reference
/// @param from starting point in 16.16
/// @param step displacement per tick in 16.16
template <class Goal, class Unit, class Point>
void seek(Goal& goal, Unit unit, Point from, Point step) noexcept {
    goal.unit = unit;
    goal.flags = 0;
    goal.point = from;
    goal.step = step;
}

/// Returns the current point and advances the horizontal step, wrapping both axes.
/// A turn drops the vertical step even when the turn rate is zero.
/// @param[in,out] goal seek record
/// @param[out] out point before the step
/// @param bearing reads the step heading in turns of 65536
/// @param rate reads the flying unit's turn rate
template <class Goal, class Point, class Bearing, class Rate>
void advance(Goal& goal, Point& out, Bearing bearing, Rate rate) {
    out = {goal.point.x, goal.point.y, goal.point.z};
    int32_t x = goal.step.x;
    int32_t z = goal.step.z;
    goal.point.x =
        static_cast<int32_t>(static_cast<uint32_t>(goal.point.x) + static_cast<uint32_t>(x));
    goal.point.z =
        static_cast<int32_t>(static_cast<uint32_t>(goal.point.z) + static_cast<uint32_t>(z));
    const auto direction = static_cast<uint16_t>(bearing(Point{}, Point{x, goal.step.y, z}));
    if ((goal.flags & seek_turn_to_heading) == 0 || direction == goal.heading)
        return;
    const int limit = static_cast<uint16_t>(rate()) >> 3;
    const int delta = static_cast<int16_t>(goal.heading - direction);
    const int turn = std::clamp(delta, -limit, limit);
    base::game_math::rotate_xz(static_cast<int16_t>(-turn), &x, &z);
    goal.step.y = 0;
    goal.step.x = x;
    goal.step.z = z;
}

/// Tests the strict horizontal arrival boundary.
/// @param goal seek record
/// @param position unit position in 16.16
/// @param length computes the planar length of two signed fixed-point differences
/// @return true inside the seek radius
template <class Goal, class Point, class Length>
[[nodiscard]] bool near(const Goal& goal, Point position, Length length) {
    const int32_t dx = static_cast<int32_t>(
        static_cast<uint32_t>(position.x) - static_cast<uint32_t>(goal.point.x)
    );
    const int32_t dz = static_cast<int32_t>(
        static_cast<uint32_t>(position.z) - static_cast<uint32_t>(goal.point.z)
    );
    return length(dx, dz) * (1.0 / 65536.0) < seek_arrival_distance;
}

/// Chooses a heading toward the point, or holds a heading at the destination.
/// @param goal seek record
/// @param from unit position in 16.16
/// @param bearing direction between two points
/// @param hold current heading when holding at the destination, otherwise empty
/// @return heading in turns of 65536
template <class Goal, class Point, class Bearing>
[[nodiscard]] uint16_t seek_heading(
    const Goal& goal, Point from, Bearing bearing, std::optional<uint16_t> hold = std::nullopt
) {
    if (hold)
        return (goal.flags & seek_turn_to_heading) != 0 ? goal.heading : *hold;
    return static_cast<uint16_t>(bearing(from, Point{goal.point.x, goal.point.y, goal.point.z}));
}

} // namespace oa::sim::air_goal_shared

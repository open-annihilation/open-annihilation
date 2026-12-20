// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"
#include "oa/sim/air_flight_shared.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace oa::sim::air_flight_shared {

/// Percent of the top speed kept at each pitch, from the steepest fall to the
/// steepest climb. A step of pitch is 2048 angle units.
inline constexpr std::array<int32_t, 11> pitch_percents{
    25, 55, 70, 85, 100, 100, 75, 50, 25, 20, 15
};

/// Offset between a unit and a point it steers for, in 16.16.
struct Offset {
    int32_t x{};
    int32_t z{};
};

/// Turns a unit by a requested change of heading, limited to its turn rate.
///
/// A zero request leaves the unit unmarked.
///
/// @param[in,out] unit unit whose heading and flags change
/// @param requested change of heading, 65536 per turn
/// @param limit largest change this tick, 65536 per turn
/// @param changed unit flag that records the change
/// @return change applied to the heading
template <class Unit>
int16_t turn_heading(Unit& unit, int16_t requested, uint16_t limit, uint32_t changed) noexcept {
    if (requested == 0)
        return 0;
    const int32_t bound = limit;
    const auto step = static_cast<int16_t>(std::clamp<int32_t>(requested, -bound, bound));
    unit.heading = static_cast<uint16_t>(unit.heading + static_cast<uint16_t>(step));
    unit.flags |= changed;
    return step;
}

/// Finds the percent of the top speed a slope leaves.
/// @param pitch unit pitch, 65536 per turn
/// @return percent, 15 to 100
inline int32_t pitch_percent(int16_t pitch) noexcept {
    constexpr int pitch_shift = 11;
    constexpr int32_t steepest = 5;
    const int32_t step = std::clamp<int32_t>(pitch >> pitch_shift, -steepest, steepest);
    return pitch_percents[static_cast<std::size_t>(step + steepest)];
}

/// Changes a ground unit's speed within its limit and rebuilds its velocity.
///
/// The changed speed is stored, and is never below zero, before the limit is
/// asked for.
///
/// @param unit unit whose pitch and heading are read
/// @param[in,out] motion speed and velocity
/// @param change speed change in 16.16
/// @param fields access to the velocity
/// @param limit returns the top speed in 16.16 for a slope's percent
template <class Unit, class Motion, class Fields, class Limit>
void change_speed(const Unit& unit, Motion& motion, int32_t change, Fields fields, Limit limit) {
    motion.speed = std::max<int32_t>(detail::add(motion.speed, change), 0);
    const int32_t maximum = limit(pitch_percent(static_cast<int16_t>(unit.pitch)));
    if (motion.speed > maximum)
        motion.speed = maximum;
    fields.set_velocity(motion, level_velocity(unit.heading, motion.speed));
}

/// Finds the distance a unit covers while it brakes to a stop.
/// @param speed distance per tick in 16.16
/// @param brake speed lost per tick in 16.16
/// @return speed^2 / (2 * brake) in 16.16, truncated toward zero, with the square and the
///         doubled brake kept to 32 bits; nullopt when the doubled brake is zero
[[nodiscard]] inline std::optional<int64_t>
stopping_distance(int32_t speed, int32_t brake) noexcept {
    const int32_t doubled = detail::add(brake, brake);
    if (doubled == 0)
        return std::nullopt;
    return int64_t(detail::scale(speed, speed)) * fixed_one / doubled;
}

/// Finds the distance a unit covers while it turns through an angle.
/// @param speed distance per tick in 16.16
/// @param angle size of the turn; its low 16 bits are used
/// @param rate turn per tick, not zero
/// @return distance in 16.16, low 32 bits
[[nodiscard]] inline int32_t
turning_distance(int32_t speed, int32_t angle, uint16_t rate) noexcept {
    constexpr uint32_t whole_turn = 0xffff;
    return static_cast<int32_t>(int64_t(speed) * (uint32_t(angle) & whole_turn) / rate);
}

/// Squares a distance and keeps whole world units.
/// @param value distance in 16.16
/// @return high 32 bits of the square
[[nodiscard]] inline int32_t squared_units(int32_t value) noexcept {
    constexpr int high_word = 32;
    return static_cast<int32_t>((int64_t(value) * value) >> high_word);
}

/// Squares the length of an offset. Each axis loses its fraction before the sum.
/// @param offset horizontal offset in 16.16
/// @return squared length in whole world units
[[nodiscard]] inline int32_t squared_units(Offset offset) noexcept {
    return detail::add(squared_units(offset.x), squared_units(offset.z));
}

/// Reports whether a unit has room to speed up instead of braking.
/// @param turning distance covered while it turns, in 16.16
/// @param stopping distance covered while it stops, in 16.16
/// @param aim offset to the point it turns toward
/// @param end offset to the point it must be able to stop at
/// @return true when the aim is past twice the turning distance and the end past the stopping one
[[nodiscard]] inline bool
room_to_speed_up(int32_t turning, int32_t stopping, Offset aim, Offset end) noexcept {
    constexpr uint32_t twice_squared = 4;
    const auto needed = static_cast<int32_t>(uint32_t(squared_units(turning)) * twice_squared);
    return squared_units(aim) > needed && squared_units(end) > squared_units(stopping);
}

/// Pulls a distant route point back along its segment toward the unit's reach.
///
/// A segment shorter than one world unit is left alone, and the point never
/// passes the start of its segment.
///
/// @param from start of the segment in 16.16
/// @param to route point in 16.16
/// @param distance distance from the unit to the route point in 16.16
/// @param reach farthest distance steered for in 16.16
/// @param length measures an offset in 16.16
/// @return point to steer for
template <class Length>
[[nodiscard]] Offset
shorten_aim(Offset from, Offset to, int32_t distance, int32_t reach, Length length) {
    if (distance <= reach)
        return to;
    const Offset segment{detail::difference(to.x, from.x), detail::difference(to.z, from.z)};
    const int32_t whole = length(segment.x, segment.z);
    if (whole < fixed_one)
        return to;
    const int32_t amount = std::min(whole, detail::difference(distance, reach));
    const auto pulled = [&](int32_t point, int32_t along) {
        const auto direction = static_cast<int32_t>(int64_t(along) * fixed_one / whole);
        return detail::difference(point, detail::scale(direction, amount));
    };
    return {pulled(to.x, segment.x), pulled(to.z, segment.z)};
}

/// Speeds that choose a unit's movement animation, in 16.16.
struct MoveRates {
    int32_t speed{};
    int32_t first{};
    int32_t second{};
};

/// Chooses the movement animation of a unit.
/// @param motion speed, turn and collision flags
/// @param carried whether another unit carries this one
/// @param rates returns the measured speed and the two thresholds; asked only of a moving unit
/// @return 0 for a still, blocked or carried unit, otherwise 1, 2 past the first threshold or 3
///         past the second
template <class Motion, class Rates>
[[nodiscard]] uint32_t move_rate(const Motion& motion, bool carried, Rates rates) {
    if ((motion.flags & blocked) != 0 || carried || (motion.speed == 0 && motion.turn == 0))
        return 0;
    const MoveRates measured = rates();
    if (measured.speed <= measured.first)
        return 1;
    return measured.speed > measured.second ? 3 : 2;
}

/// Finds the height of a carried floating unit, which its carrier cannot pull under.
/// @param height height of the carrying piece in 16.16
/// @param waterline depth of the hull in world units
/// @param sea_level sea level in world units
/// @return height in 16.16
[[nodiscard]] inline int32_t
floating_height(int32_t height, uint8_t waterline, uint32_t sea_level) noexcept {
    constexpr int fraction_bits = 16;
    return std::max(height, static_cast<int32_t>((sea_level - waterline) << fraction_bits));
}

/// Gives a carried unit its carrier's speed and velocity.
/// @param[in,out] unit carried unit, whose position flag is cleared
/// @param[out] motion motion of the carried unit
/// @param carrier motion of the carrier, or null when it cannot move
/// @param dirty unit flag that records a position of its own
/// @param fields access to the velocity
template <class Unit, class Motion, class Fields>
void follow_carrier(
    Unit& unit, Motion& motion, const Motion* carrier, uint32_t dirty, Fields fields
) noexcept {
    motion.speed = carrier ? carrier->speed : 0;
    fields.set_velocity(motion, carrier ? fields.velocity(*carrier) : Vector{});
    unit.flags &= ~dirty;
}

/// Moves a unit between the ground and the air.
/// @param[in,out] motion layer, speed and velocity
/// @param layer new layer
/// @param fields access to the velocity
/// @param level levels the unit once it has been stopped on the ground
/// @param activate tells the unit whether it is now active
template <class Motion, class Fields, class Level, class Activate>
void change_layer(Motion& motion, uint32_t layer, Fields fields, Level level, Activate activate) {
    constexpr uint32_t ground_layer = 1;
    if ((motion.flags & mode_mask) == layer)
        return;
    if (layer == ground_layer) {
        fields.set_velocity(motion, {});
        motion.speed = 0;
        level();
    }
    activate(layer != ground_layer);
    motion.flags =
        static_cast<decltype(motion.flags)>(((motion.flags ^ layer) & mode_mask) ^ motion.flags);
}

} // namespace oa::sim::air_flight_shared

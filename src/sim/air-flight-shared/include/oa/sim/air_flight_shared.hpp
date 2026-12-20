// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::sim::air_flight_shared {

using Vector = std::array<int32_t, 3>;
using Cell = std::array<int16_t, 2>;

inline constexpr uint32_t mode_mask = 3;
inline constexpr uint32_t blocked = 4;
inline constexpr int32_t attitude_decay = 0xf333;
inline constexpr int32_t fixed_one = 65536;
inline constexpr uint32_t half_cell = 0x80000;
inline constexpr uint32_t interior = half_cell - 1;

/// Accesses units and motions that store their axes in arrays.
struct ArrayFields {
    /// Reads the centre in 16.16.
    /// @param unit moving unit
    /// @return position in world axes
    static Vector position(const auto& unit) { return unit.position; }

    /// Writes the centre.
    /// @param[out] unit moving unit
    /// @param value position in 16.16
    static void set_position(auto& unit, Vector value) { unit.position = value; }

    /// Reads the per-tick displacement.
    /// @param motion movement state
    /// @return velocity in 16.16
    static Vector velocity(const auto& motion) { return motion.velocity; }

    /// Writes the per-tick displacement.
    /// @param[out] motion movement state
    /// @param value velocity in 16.16
    static void set_velocity(auto& motion, Vector value) { motion.velocity = value; }

    /// Reads the footprint.
    /// @param unit moving unit
    /// @return widths in cells
    static Cell footprint(const auto& unit) { return unit.footprint; }

    /// Records when a motion changed.
    /// @param[out] motion movement state
    /// @param tick current tick
    static void moved(auto& motion, uint32_t tick) { motion.last_motion_tick = tick; }
};

namespace detail {
/// Adds two 16.16 quantities with wraparound.
/// @param a first term
/// @param b second term
/// @return low word of the sum
inline int32_t add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(uint32_t(a) + uint32_t(b));
}

/// Subtracts two 16.16 quantities with wraparound.
/// @param a first term
/// @param b amount to subtract
/// @return low word of the difference
inline int32_t difference(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(uint32_t(a) - uint32_t(b));
}

/// Multiplies two signed fixed-point values.
/// @param value quantity in 16.16
/// @param factor multiplier in 16.16
/// @return product rounded down to 16.16
inline int32_t scale(int32_t value, int32_t factor) noexcept {
    constexpr int fraction_bits = 16;
    return static_cast<int32_t>((int64_t(value) * factor) >> fraction_bits);
}

/// Keeps a single rounding step, including between a product and a sum.
/// @param value intermediate result
/// @return value at the requested precision
template <class T = double>
T rounded(double value) noexcept {
    volatile T result = static_cast<T>(value);
    return result;
}
} // namespace detail

/// Filters one tick's velocity change and pitches the unit about its heading.
/// @param[in,out] unit heading and pitch of the flyer
/// @param[in,out] filtered accumulated velocity change, in 16.16
/// @param change velocity difference in 16.16
/// @param bank_scale roll multiplier in 16.16
/// @param pitch_scale pitch multiplier in 16.16
/// @param vertical gravity contribution in 16.16
/// @return bank angle in turns of 65536
/// @quirk Both angles use the same sideways component after rotation.
template <class Unit>
uint16_t attitude(
    Unit& unit,
    Vector& filtered,
    const Vector& change,
    int32_t bank_scale,
    int32_t pitch_scale,
    int32_t vertical
) noexcept {
    for (std::size_t i = 0; i < filtered.size(); ++i)
        filtered[i] = detail::add(detail::scale(filtered[i], attitude_decay), change[i]);
    int32_t x = filtered[0];
    int32_t z = filtered[2];
    base::game_math::rotate_xz(static_cast<int16_t>(unit.heading), &x, &z);
    const int32_t lateral = detail::difference(0, x);
    const auto bank = base::game_math::direction(detail::scale(bank_scale, lateral), vertical);
    unit.pitch = static_cast<decltype(unit.pitch)>(
        base::game_math::direction(detail::scale(pitch_scale, lateral), vertical)
    );
    return bank;
}

/// Steering inputs sampled once the flyer has supplied its aim.
struct Steering {
    Vector goal{};
    int32_t desired_x{};
    int32_t desired_z{};
    uint16_t heading{};
    int32_t acceleration{};
    int32_t brake{};
    int32_t damping{};
    bool outside{};
};

/// Component steering rounds both axes to float. Gain steering rounds the gain
/// to float and keeps both axes at double precision for the length test.
enum class SteeringRounding { components, gain };

struct FlightRules {
    SteeringRounding rounding{};
    int32_t close_descent_factor{};
};

namespace detail {
/// Measures horizontal speed or distance before conversion to world units.
/// @param x east-west component
/// @param z north-south component
/// @param rounding precision of the steering calculation
/// @return length in the components' units
inline double length(double x, double z, SteeringRounding rounding) noexcept {
    if (rounding == SteeringRounding::components)
        return base::game_math::hypotenuse(x, z);
    return base::game_math::square_root(rounded(rounded(x * x) + rounded(z * z)));
}
} // namespace detail

/// Advances a flying unit, or clears all motion when it has left the air layer.
/// @param[in,out] unit unit being steered
/// @param[in,out] motion velocity, speed, turn and layer
/// @param rules precision and descent response
/// @param fields access to coordinates and velocity
/// @param aim supplies the target and current movement limits
/// @param turn turns by the requested heading difference
/// @param bank applies the final change in velocity to the attitude
template <class Unit, class Motion, class Fields, class Aim, class Turn, class Bank>
void step_velocity(
    Unit& unit, Motion& motion, FlightRules rules, Fields fields, Aim aim, Turn turn, Bank bank
) {
    using detail::add;
    using detail::difference;
    using detail::rounded;
    using detail::scale;
    using base::game_math::truncate_low32;
    constexpr uint32_t air_layer = 2;
    constexpr double world = 1.0 / fixed_one;
    constexpr float minimum_distance = 8.0f;
    constexpr int32_t climb_divisor = 4;

    if ((motion.flags & mode_mask) != air_layer) {
        fields.set_velocity(motion, {});
        motion.speed = 0;
        motion.turn = 0;
        return;
    }
    const Vector previous = fields.velocity(motion);
    const Steering target = aim();
    Vector velocity = fields.velocity(motion);
    const float acceleration = rounded<float>(target.acceleration * world);
    for (auto& component : velocity)
        component = scale(component, difference(fixed_one, target.damping));

    const float horizontal =
        rounded<float>(detail::length(velocity[0], velocity[2], rules.rounding) * world);
    const float brake = rounded<float>(target.brake * world);
    if (horizontal > brake) {
        const int32_t keep = truncate_low32(rounded(double(brake) / horizontal) * fixed_one);
        const int32_t excess = truncate_low32(rounded(double(horizontal) - brake) * fixed_one);
        velocity[0] = difference(
            scale(velocity[0], keep), base::game_math::sine_scaled(unit.heading, excess)
        );
        velocity[2] = difference(
            scale(velocity[2], keep), base::game_math::cosine_scaled(unit.heading, excess)
        );
    }

    const Vector position = fields.position(unit);
    const int32_t dx = difference(position[0], target.goal[0]);
    const int32_t dy = difference(position[1], target.goal[1]);
    const int32_t dz = difference(position[2], target.goal[2]);
    const int32_t relative_x = difference(velocity[0], target.desired_x);
    const int32_t relative_z = difference(velocity[2], target.desired_z);
    if (!target.outside) {
        const int32_t quarter = motion.speed / climb_divisor;
        int32_t climb = quarter < fixed_one ? fixed_one : quarter;
        const auto magnitude = [](int32_t value) {
            return value < 0 ? difference(0, value) : value;
        };
        const int32_t close_range = dy / climb_divisor;
        if (dy > 0 && magnitude(dx) < close_range && magnitude(dz) < close_range)
            climb *= rules.close_descent_factor;
        velocity[1] = dy <= -climb ? climb : dy >= climb ? -climb : -dy;
    }

    const float distance = rounded<float>(detail::length(dx, dz, rules.rounding) * world);
    fields.set_velocity(motion, velocity);
    turn(static_cast<int16_t>(target.heading - unit.heading));
    const float range = distance < minimum_distance ? minimum_distance : distance;
    double gain =
        -base::game_math::square_root(rounded((double(acceleration) + acceleration) / range));
    const bool round_components = rules.rounding == SteeringRounding::components;
    if (!round_components)
        gain = rounded<float>(gain);
    double ax = rounded(rounded(dx * gain) * world - relative_x * world);
    double az = rounded(rounded(dz * gain) * world - relative_z * world);
    if (round_components) {
        ax = rounded<float>(ax);
        az = rounded<float>(az);
    }
    const double magnitude = detail::length(ax, az, rules.rounding);
    float stored_z = rounded<float>(az);
    if (magnitude > acceleration) {
        const double ratio = rounded(acceleration / magnitude);
        ax = rounded(ratio * ax);
        if (round_components)
            ax = rounded<float>(ax);
        stored_z = rounded<float>(rounded(ratio * stored_z));
    }
    velocity = fields.velocity(motion);
    velocity[0] = add(velocity[0], truncate_low32(ax * fixed_one));
    velocity[2] = add(velocity[2], truncate_low32(double(stored_z) * fixed_one));
    fields.set_velocity(motion, velocity);
    motion.speed = base::game_math::truncated_length(velocity[0], velocity[1], velocity[2]);
    bank(
        Vector{
            difference(velocity[0], previous[0]),
            difference(velocity[1], previous[1]),
            difference(velocity[2], previous[2])
        }
    );
}

/// Finds the displacement of a unit moving level along its heading.
/// @param heading direction of travel, 65536 per turn
/// @param speed distance per tick in 16.16
/// @return displacement in world axes, in 16.16
inline Vector level_velocity(uint16_t heading, int32_t speed) noexcept {
    return {
        detail::difference(0, base::game_math::sine_scaled(heading, speed)),
        0,
        detail::difference(0, base::game_math::cosine_scaled(heading, speed))
    };
}

/// Selects the first collision response and the speed limit after a block.
/// A zero first bit selects a single response on every collision.
struct GroundRules {
    uint32_t dirty{};
    uint32_t first_bit{};
    uint32_t first_threshold{};
    int32_t blocked_divisor{};
};

/// Finds the cell containing a footprint's origin.
/// @param position coordinate of the centre in 16.16
/// @param footprint width on this axis in cells
/// @return signed cell index
inline int16_t cell_for(int32_t position, int16_t footprint) noexcept {
    constexpr int cell_shift = 20;
    const auto biased = uint32_t(position) - uint32_t(footprint) * half_cell + half_cell;
    return static_cast<int16_t>(static_cast<int32_t>(biased) >> cell_shift);
}

/// Advances a free unit, keeping a blocked footprint in its old cell.
/// @param[in,out] unit position, cell and occupancy
/// @param[in,out] motion velocity, layer, collision flags and last movement tick
/// @param tick current simulation tick
/// @param rules collision response and position flag
/// @param fields coordinate and tick access
/// @param map occupancy test, plot changes and speed limit
template <class Unit, class Motion, class Fields, class Map>
void integrate_unattached(
    Unit& unit, Motion& motion, uint32_t tick, GroundRules rules, Fields fields, Map map
) {
    const Vector position = fields.position(unit);
    Vector next = fields.velocity(motion);
    for (std::size_t i = 0; i < next.size(); ++i)
        next[i] = detail::add(position[i], next[i]);
    const auto mode = static_cast<uint8_t>(motion.flags & mode_mask);
    const bool same_mode = (unit.flags & mode_mask) == mode;
    if (next == position && same_mode)
        return;
    fields.moved(motion, tick);
    const auto footprint = fields.footprint(unit);
    const Cell cell{cell_for(next[0], footprint[0]), cell_for(next[2], footprint[1])};
    if (cell[0] == unit.cell[0] && cell[1] == unit.cell[1] && same_mode) {
        fields.set_position(unit, next);
        unit.flags |= rules.dirty;
        return;
    }

    const uint32_t collision = rules.first_bit | blocked;
    if (map.local()) {
        if (map.can_occupy(cell, mode)) {
            motion.flags = static_cast<decltype(motion.flags)>(motion.flags & ~collision);
        } else {
            const auto bit =
                rules.first_bit && !(motion.flags & rules.first_bit) ? rules.first_bit : blocked;
            motion.flags = static_cast<decltype(motion.flags)>(motion.flags | bit);
        }
    }
    if ((motion.flags & collision) == 0) {
        map.clear();
        fields.set_position(unit, next);
        unit.cell[0] = cell[0];
        unit.cell[1] = cell[1];
        unit.flags = (unit.flags & ~mode_mask) | mode;
        map.link();
        unit.flags |= rules.dirty;
        if constexpr (requires { map.update(); })
            map.update();
        return;
    }
    const bool first = (motion.flags & blocked) == 0;
    const uint32_t threshold = first ? rules.first_threshold : interior;
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        const auto center =
            (uint32_t(footprint[axis]) + uint32_t(unit.cell[axis]) * 2u) * half_cell;
        auto& coordinate = next[axis * 2];
        // Test the upper boundary first even when a signed boundary wraps.
        if (coordinate > static_cast<int32_t>(center + threshold))
            coordinate = static_cast<int32_t>(center + interior);
        else if (coordinate < static_cast<int32_t>(center - threshold))
            coordinate = static_cast<int32_t>(center - interior);
    }
    constexpr int32_t first_divisor = 2;
    const int32_t reduced = map.speed_limit() / (first ? first_divisor : rules.blocked_divisor);
    if (motion.speed > reduced) {
        motion.speed = reduced;
        fields.set_velocity(motion, level_velocity(unit.heading, reduced));
    }
    fields.set_position(unit, next);
    unit.flags |= rules.dirty;
}

} // namespace oa::sim::air_flight_shared

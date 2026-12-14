// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/air/flight.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/air_flight_shared.hpp"

namespace oa::sim::air {
namespace {

using sim::unit_movement::Fixed;

namespace flight = oa::sim::air_flight_shared;

} // namespace

double planar_length(double x, double z) noexcept {
    return base::game_math::hypotenuse(x, z);
}

void rotate_xz(int16_t angle, int32_t* x, int32_t* z) noexcept {
    base::game_math::rotate_xz(angle, x, z);
}

void air_flight_step(
    sim::unit_movement::Unit& unit,
    sim::unit_movement::Movement& movement,
    std::array<Fixed, 3>& attitude,
    const AirSteeringTarget& target,
    const UnitDef& def,
    oa_fixed gravity,
    bool outside_map,
    int16_t* bank
) {
    constexpr flight::FlightRules rules{flight::SteeringRounding::components, 1};
    const auto aim = [&] {
        int32_t damping = 0;
        if (def.max_velocity != 0)
            damping = static_cast<int32_t>(
                (int64_t(def.acceleration) * flight::fixed_one) / def.max_velocity
            );
        return flight::Steering{
            {target.position.x, target.position.y, target.position.z},
            target.velocity.x,
            target.velocity.z,
            target.heading,
            def.acceleration,
            def.brake_rate,
            damping,
            outside_map
        };
    };
    const auto turn = [&](int16_t step) { sim::unit_movement::turn(unit, movement, step); };
    const auto tilt = [&](const flight::Vector& change) {
        air_attitude(unit, attitude, change, def.bank_scale, def.pitch_scale, gravity, bank);
    };
    flight::step_velocity(unit, movement, rules, flight::ArrayFields{}, aim, turn, tilt);
}

void air_attitude(
    sim::unit_movement::Unit& unit,
    std::array<Fixed, 3>& filtered,
    const std::array<Fixed, 3>& change,
    int32_t bank_scale,
    int32_t pitch_scale,
    oa_fixed gravity,
    int16_t* bank
) noexcept {
    const auto vertical =
        static_cast<int32_t>((int64_t(gravity) * flight::fixed_one) / attitude_gravity_divisor);
    const auto angle = flight::attitude(unit, filtered, change, bank_scale, pitch_scale, vertical);
    if (bank != nullptr)
        *bank = static_cast<int16_t>(angle);
}

} // namespace oa::sim::air

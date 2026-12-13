// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A scaled draw, aim words taken from the tick, units of another seat,
// turns of a three-axis vector, and a cleared startup-argument record.

#include "oa/kingdoms/sim/core/battle.hpp"

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

namespace oa::kingdoms::sim::core::battle {
namespace {

using oa::base::game_math::Extended;
using oa::base::game_math::Precision;
using oa::base::game_math::multiply;
using oa::base::game_math::rotate_xz;
using oa::base::game_math::to_extended;

/// Multiplier of one draw step.
constexpr uint32_t park_multiplier = 16807;

/// Divisor that separates the high part of a draw step.
constexpr uint32_t park_quotient = 127773;

/// Modulus subtracted with the high part. The difference wraps at 32 bits.
constexpr uint32_t park_modulus = 0x7fffffff;

/// Added when a draw step wraps to zero. The sum is the modulus.
constexpr uint32_t park_zero_residue = 0x7fffffff;

/// Binary32 bits of 2^-31, the scale from a draw state into the unit interval.
constexpr uint32_t unit_scale_bits = 0x30000000;

/// How far the low tick byte moves into the high half of an aim word.
constexpr unsigned tick_low_shift = 8;

/// Bits 8 to 15 of the tick, kept in the high half of the second aim word.
constexpr uint32_t tick_high_mask = 0xff00;

/// A type index of zero is not a unit.
constexpr uint16_t empty_type = 0;

/// Value written into every word of a cleared argument record.
constexpr uint32_t cleared = 0;

/// Names `name` and ends the program.
///
/// Nothing is written past the list.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Turns one coordinate pair. A zero angle leaves the pair unchanged.
void turn_pair(int16_t angle, int32_t& first, int32_t& second) noexcept {
    rotate_xz(angle, &first, &second);
}

} // namespace

Extended sim_park_miller_next(uint32_t& state, float scale) noexcept {
    const uint32_t hi = state / park_quotient;
    uint32_t next = state * park_multiplier - hi * park_modulus;
    if (next == 0) {
        next += park_zero_residue;
    }
    state = next;
    const float unit_scale = std::bit_cast<float>(unit_scale_bits);
    const Extended scaled = multiply(
        to_extended(static_cast<double>(next)),
        to_extended(static_cast<double>(unit_scale)),
        Precision::bits_64
    );
    return multiply(scaled, to_extended(static_cast<double>(scale)), Precision::bits_64);
}

void sim_store_tick_in_pair(const KingdomsGame& game, KingdomsWeaponSlot& slot) noexcept {
    const uint32_t tick = game.sim_tick;
    slot.aim_a = static_cast<uint16_t>(static_cast<uint8_t>(tick) << tick_low_shift);
    slot.aim_b = static_cast<uint16_t>(tick & tick_high_mask);
}

void sim_push_unit_if_foreign(
    ForeignUnitList& units, const KingdomsGame& game, const KingdomsUnit& unit
) noexcept {
    if (unit.type_index == empty_type) {
        return;
    }
    if (unit.seat_byte == game.periodic_seat) {
        return;
    }
    if (units.count < 0 || static_cast<std::size_t>(units.count) >= units.storage.size()) {
        end_list_full("foreign_units");
    }
    units.storage[static_cast<std::size_t>(units.count)] = &unit;
    ++units.count;
}

void sim_rotate_vector_three_axes(
    const AxisVector& src, AxisVector& dst, const AxisAngles& angles
) noexcept {
    int32_t x = src.x;
    int32_t y = src.y;
    turn_pair(angles.xy, x, y);
    int32_t turned_y = y;
    int32_t turned_z = src.z;
    turn_pair(angles.yz, turned_y, turned_z);
    dst.y = turned_y;
    int32_t turned_x = x;
    turn_pair(angles.xz, turned_x, turned_z);
    dst.x = turned_x;
    dst.z = turned_z;
}

void sim_rotate_vector_xy(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept {
    int32_t x = src.x;
    int32_t y = src.y;
    turn_pair(angle, x, y);
    const int32_t z = src.z;
    dst.x = x;
    dst.y = y;
    dst.z = z;
}

void sim_rotate_vector_xz(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept {
    int32_t x = src.x;
    int32_t z = src.z;
    turn_pair(angle, x, z);
    const int32_t y = src.y;
    dst.x = x;
    dst.y = y;
    dst.z = z;
}

void sim_rotate_vector_yz(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept {
    int32_t y = src.y;
    int32_t z = src.z;
    turn_pair(angle, y, z);
    const int32_t x = src.x;
    dst.x = x;
    dst.y = y;
    dst.z = z;
}

void sim_clear_matching_target(SplitArguments& args) noexcept {
    args.plain_count = static_cast<int32_t>(cleared);
    args.switch_count = static_cast<int32_t>(cleared);
    args.kept_after_switches = cleared;
    args.kept_tail = cleared;
    args.plain_args = cleared;
    args.switch_args = cleared;
    args.text = cleared;
}

} // namespace oa::kingdoms::sim::core::battle

static_assert(oa::kingdoms::sim::core::battle::battle_not_implemented.empty());

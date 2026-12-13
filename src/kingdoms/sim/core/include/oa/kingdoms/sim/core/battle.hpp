// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A scaled draw, aim words taken from the tick, units of another seat,
// and turns of a three-axis vector.
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::battle {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> battle_not_implemented = {};

/// Names the routines of this unit that have no body yet.
///
/// @return an empty list
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return battle_not_implemented;
}

/// How many foreign units one visit can name in a standard match.
///
/// The selectable ceiling is `OA_KINGDOMS_UNIT_MODULUS_MAX` units on a seat.
/// The pool is that count times the ten seats, plus the slot outside every
/// window. One visit adds a unit at most once.
inline constexpr std::size_t foreign_unit_limit =
    static_cast<std::size_t>(OA_KINGDOMS_UNIT_MODULUS_MAX) * OA_KINGDOMS_PLAYER_COUNT + 1;

/// Pointers to units whose seat is not the seat being walked.
///
/// `storage` holds at most `foreign_unit_limit` pointers for a standard
/// match. `count` is how many of those pointers are in use. A further unit
/// ends the program and names the list.
struct ForeignUnitList {
    std::span<const KingdomsUnit*> storage{};
    int32_t count{};
};

#pragma pack(push, 1)

/// One world vector, x then y then z, each a signed 32-bit count.
struct AxisVector {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

OA_ASSERT_SIZE(AxisVector, 12);
OA_ASSERT_OFFSET(AxisVector, x, 0);
OA_ASSERT_OFFSET(AxisVector, y, 4);
OA_ASSERT_OFFSET(AxisVector, z, 8);

/// Three turn angles, in memory order xy, xz, then yz.
///
/// A full turn is 65536. The three-axis turn uses xy, then yz, then xz.
struct AxisAngles {
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

OA_ASSERT_SIZE(AxisAngles, 6);
OA_ASSERT_OFFSET(AxisAngles, xy, 0);
OA_ASSERT_OFFSET(AxisAngles, xz, 2);
OA_ASSERT_OFFSET(AxisAngles, yz, 4);

#pragma pack(pop)

/// Advances the shot's draw state once and scales the new value.
///
/// The next state is `state * 16807 - (state / 127773) * (2^31 - 1)`, with
/// each product and the difference wrapping at 32 bits. Multiply the new
/// unsigned state by `2^-31` and then by `scale`. Each product rounds to
/// a 53-bit significand, to nearest with ties to even.
///
/// @param[in,out] state shot's draw state, replaced by the next state
/// @param scale finite factor applied after `2^-31`
/// @return the scaled magnitude
/// @quirk Only a zero result becomes `2^31 - 1`. Values with the high bit
///        set are kept and can give a magnitude above one before scaling.
[[nodiscard]] oa::base::game_math::Extended
sim_park_miller_next(uint32_t& state, float scale) noexcept;

/// Stores two aim words from the low half of the match tick.
///
/// The low byte of the tick is stored in the high half of `aim_a`. Bits 8
/// to 15 of the tick are stored in the high half of `aim_b`. The low half
/// of each word is cleared. No other field of the slot changes.
///
/// @param game match whose tick is read
/// @param[in,out] slot weapon slot that receives the aim words
void sim_store_tick_in_pair(const KingdomsGame& game, KingdomsWeaponSlot& slot) noexcept;

/// Appends a unit whose type is set and whose seat is not the seat being walked.
///
/// A type index of zero is left out. A seat byte equal to the match's
/// periodic seat is left out. Otherwise the unit's pointer is stored and
/// the count grows by one. A full list ends the program and names
/// `foreign_units`. The unit is not changed.
///
/// @param[in,out] units list that receives the pointer
/// @param game match whose periodic seat is compared
/// @param unit unit considered for the list
void sim_push_unit_if_foreign(
    ForeignUnitList& units, const KingdomsGame& game, const KingdomsUnit& unit
) noexcept;

/// Turns a vector on xy, then yz, then xz.
///
/// The source is read before the destination is written, so the two may be
/// the same vector. A zero angle leaves its pair unchanged. Each turned
/// coordinate is rounded to the nearest integer.
///
/// @param src vector to turn
/// @param[out] dst vector that receives the turn
/// @param angles xy, xz and yz angles, used in that memory order as the
///        first, third and second turn
void sim_rotate_vector_three_axes(
    const AxisVector& src, AxisVector& dst, const AxisAngles& angles
) noexcept;

/// Turns x and y, and copies z.
///
/// The source is read before the destination is written, so the two may be
/// the same vector. A zero angle leaves x and y unchanged.
///
/// @param src vector to turn
/// @param[out] dst vector that receives the turn
/// @param angle xy angle, 65536 to a full turn
void sim_rotate_vector_xy(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept;

/// Turns x and z, and copies y.
///
/// The source is read before the destination is written, so the two may be
/// the same vector. A zero angle leaves x and z unchanged.
///
/// @param src vector to turn
/// @param[out] dst vector that receives the turn
/// @param angle xz angle, 65536 to a full turn
void sim_rotate_vector_xz(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept;

/// Turns y and z, and copies x.
///
/// The source is read before the destination is written, so the two may be
/// the same vector. A zero angle leaves y and z unchanged.
///
/// @param src vector to turn
/// @param[out] dst vector that receives the turn
/// @param angle yz angle, 65536 to a full turn
void sim_rotate_vector_yz(const AxisVector& src, AxisVector& dst, int16_t angle) noexcept;

} // namespace oa::kingdoms::sim::core::battle

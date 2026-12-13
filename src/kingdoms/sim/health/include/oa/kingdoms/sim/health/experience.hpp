// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Experience stored from a veteran level.
#pragma once

#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::health {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> experience_not_implemented = {};

/// Half a veteran level, added before the level is multiplied by the definition's experience.
inline constexpr double level_half = 0.5;

/// Stores the experience for a veteran level.
///
/// A unit that does not gain veteran levels keeps the experience it has. So
/// does a unit whose level override is a number other than zero, including
/// an infinity. Zero of either sign, and a value that is not a number, are
/// not an override: the stored experience becomes the whole part of
/// (level + one half) times the definition's experience. The product is
/// rounded to a 53-bit significand, truncated toward zero, and the low 32
/// bits are kept. The definition's experience is read as a signed count.
/// The caller passes the definition the unit's def reference names.
///
/// @param[in,out] unit unit whose experience is stored
/// @param definition definition whose veteran flag and experience step are read
/// @param level veteran level
/// @quirk A level override that is not a number stores experience from the level.
void set_veteran_level(
    KingdomsUnit& unit, const KingdomsUnitDef& definition, int32_t level
) noexcept;

} // namespace oa::kingdoms::sim::health

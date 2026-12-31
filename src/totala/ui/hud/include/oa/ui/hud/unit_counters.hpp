// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The figures over a unit's health bar (ui.unit-counters): the shots it has
// stockpiled and the units it carries.

#pragma once

#include "oa/core/world.h"
#include "oa/ui/unit_counters.hpp"

#include <cstdint>

namespace oa::ui::hud {

using oa::ui::unit_counters::UnitCounterLines;
using oa::ui::unit_counters::UnitCounterOptions;

/// Returns the lines of a unit.
///
/// The stockpile line adds up the stockpiled shots of the unit's weapons and
/// gives the shots its build queue still has to make; a unit with neither, or
/// with no stockpiled weapon, has none. The transport line gives the units
/// attached to a transport and its transport capacity; one that carries
/// nothing has none, and neither has an aircraft that carries one unit at a time.
///
/// @param world World holding the unit's type and weapons.
/// @param unit The unit.
/// @param queued Shots its stockpile order still has to build.
/// @param options Which lines are wanted.
/// @return The lines.
[[nodiscard]] UnitCounterLines unit_counter_lines(
    const World& world, const Unit& unit, int32_t queued, const UnitCounterOptions& options
);

} // namespace oa::ui::hud

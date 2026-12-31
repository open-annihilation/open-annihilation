// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The figures over a unit's health bar (ui.unit-counters): the shots it has
// stockpiled and the units it carries.
#pragma once

#include <cstdint>
#include <string>

namespace oa::ui::unit_counters {

/// What a unit has stockpiled and carries.
struct UnitFigures {
    bool stockpiles{};   ///< it has a weapon whose shots are stockpiled
    uint32_t ready{};    ///< shots ready in all those weapons
    int32_t queued{};    ///< shots it still has to build; below 0 counts as 0
    uint32_t carried{};  ///< units it carries
    uint32_t capacity{}; ///< units it can carry; 0 for a unit that is no transport
    bool flies{};
};

/// Which lines are wanted.
struct UnitCounterOptions {
    bool stockpile{};
    bool transport{};
};

/// The lines over one unit's health bar; an empty one is not drawn.
struct UnitCounterLines {
    std::string stockpile{}; ///< "<ready> +<queued>"
    std::string transport{}; ///< "<carried>/<capacity>"
};

/// Writes a unit's lines.
///
/// A unit with no shots ready or queued has no stockpile line. A transport
/// that carries nothing has no transport line, and neither has an aircraft
/// that carries one unit at a time.
///
/// @param figures what the unit has stockpiled and carries
/// @param options which lines are wanted
/// @return the lines
[[nodiscard]] UnitCounterLines
unit_counter_lines(const UnitFigures& figures, const UnitCounterOptions& options);

} // namespace oa::ui::unit_counters

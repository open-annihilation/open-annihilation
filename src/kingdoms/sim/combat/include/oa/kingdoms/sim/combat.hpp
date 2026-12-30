// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms combat announcements and shots.
#pragma once

#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/flight.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/pulses.hpp"
#include "oa/kingdoms/sim/combat/shot_walk.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/combat/slots.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"

#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::combat {

/// Record type of a hit told to the seat that owns the unit.
inline constexpr uint8_t hit_record_type = 8;

/// Kind that restores health, up to the unit's maximum.
inline constexpr uint8_t hit_healing_kind = 12;

/// Kind kept on this machine.
inline constexpr uint8_t hit_kept_kind = 13;

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::combat

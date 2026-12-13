// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit experience. A veteran level becomes stored experience for a
// unit that gains veteran levels and has no level override. This library
// declares no routine.
#pragma once

#include "oa/kingdoms/sim/health/experience.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::health {

/// Names of the experience routines declared here that have no body yet.
///
/// @return those names; this module declares none
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return experience_not_implemented;
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::health

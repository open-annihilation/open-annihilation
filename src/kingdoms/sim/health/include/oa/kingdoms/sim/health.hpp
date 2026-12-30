// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit experience. A veteran level becomes stored experience for a
// unit that gains veteran levels and has no numeric level override.
#pragma once

#include "oa/kingdoms/sim/health/experience.hpp"

#include <string_view>

namespace oa::kingdoms::sim::health {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::health

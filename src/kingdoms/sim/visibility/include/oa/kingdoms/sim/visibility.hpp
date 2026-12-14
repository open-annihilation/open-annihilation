// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms visibility: sight cells, the sight queue, the shroud and the
// markers drawn where a seat can see.
#pragma once

#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/visibility/markers.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::visibility {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the call that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

/// Names every routine of this module that has no body yet.
///
/// @return the names of pending routines
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::visibility

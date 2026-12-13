// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How Kingdoms units move. Flying footprints and path grids are declared in
// their own headers. Path slots, squad size and carry links are not called
// from here.
#pragma once

#include "oa/kingdoms/sim/movement/flyers.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {

/// Names of the movement routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::movement

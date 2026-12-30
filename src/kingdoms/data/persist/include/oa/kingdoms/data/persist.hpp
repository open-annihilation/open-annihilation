// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms saved-game layout, sight-grid transfers and command-line save.
#pragma once

#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/data/persist/sight_grid.hpp"

#include <string_view>

namespace oa::kingdoms::data::persist {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::persist

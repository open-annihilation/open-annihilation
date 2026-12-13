// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved Kingdoms games. The engine's bank and block codec live in a module
// of the other game's tier today and have to move before this module can
// use them. No routine is named here.
#pragma once

#include "oa/kingdoms/data/persist/save-01.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::data::persist {

/// Names the saved-game routines that have no body yet.
///
/// @return the names; none are declared
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::persist

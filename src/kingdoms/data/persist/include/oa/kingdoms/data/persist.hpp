// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved Kingdoms games. The sight grid and a command-line save are written
// here. Bank calls go through hooks until that module can be called.
#pragma once

#include "oa/kingdoms/data/persist/save-01.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::data::persist {

/// Names the saved-game routines that have no body yet.
///
/// @return the names; none are waiting
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::persist

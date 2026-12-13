// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menus opened during a Kingdoms battle. Sixteen routines are named here
// and have no body yet.
#pragma once

#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"

#include <string_view>

namespace oa::kingdoms::ui::ingame_menus {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::ui::ingame_menus

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menu and battle music. No routine is declared.
#pragma once

#include "oa/kingdoms/audio/music/routines.hpp"

#include <string_view>

namespace oa::kingdoms::audio::music {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::audio::music

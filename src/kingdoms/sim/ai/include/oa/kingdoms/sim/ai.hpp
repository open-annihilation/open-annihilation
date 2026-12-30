// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms computer players: the profile margins, the seat step,
// and the squad records every seat uses. Each group lives in its own header.
#pragma once

#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"

#include <string_view>

namespace oa::kingdoms::sim::ai {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::ai

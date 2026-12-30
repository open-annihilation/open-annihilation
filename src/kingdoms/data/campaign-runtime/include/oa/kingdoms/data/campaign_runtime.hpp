// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Iron Plague availability.
#pragma once

#include "oa/kingdoms/data/campaign_runtime/progress.hpp"

#include <string_view>

namespace oa::kingdoms::data::campaign_runtime {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::campaign_runtime

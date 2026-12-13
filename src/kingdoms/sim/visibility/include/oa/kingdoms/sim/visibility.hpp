// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms visibility. No routine is declared yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::visibility {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

/// Names every routine of this module that has no body yet.
///
/// @return the names; none are declared
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::visibility

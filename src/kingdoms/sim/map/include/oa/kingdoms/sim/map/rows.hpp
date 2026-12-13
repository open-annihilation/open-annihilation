// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms map routines. None is declared yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map::rows {

/// Names of this unit that have no body yet.
///
/// @return the names; this unit has none
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map::rows

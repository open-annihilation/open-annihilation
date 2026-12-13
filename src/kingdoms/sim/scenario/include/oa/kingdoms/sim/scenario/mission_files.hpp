// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The save summary, the mission list and the units a mission places.
// None of those routines is declared here.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::mission_files {

/// Names of this group that have no body yet.
///
/// @return the names; this group has none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::scenario::mission_files

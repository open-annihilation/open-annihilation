// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One victory scan. The other victory tests stay with the existing handlers.
// This routine has no body yet and no signature yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::victory {

/// Names of the victory routines declared here that have no body yet.
///
/// sim_scan_move_to_radius asks which units stand inside the marked circle,
/// then reports whether that condition is already met.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::scenario::victory

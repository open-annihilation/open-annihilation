// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk and the two per-unit passes it runs.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::walk {

/// Names the walk routines that have no body yet.
///
/// sim_step_units_and_send_state walks the players and steps their units.
/// sim_apply_unit_effects applies one unit's timed effects.
/// sim_step_flagged_unit steps one unit that is shutting down.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::core::walk

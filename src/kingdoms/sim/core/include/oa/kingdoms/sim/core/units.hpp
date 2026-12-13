// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, spawning one from a message, and stepping one unit out.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::units {

/// Names the unit routines that have no body yet.
///
/// sim_place_unit places one unit for a player.
/// net_handle_unit_spawn fills a numbered slot from a message.
/// sim_step_unit steps one live unit out of the match.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::core::units

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach formation orders compare.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Named routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> order_reach_not_implemented = {};

/// Returns the larger absolute separation plus a quarter of the smaller.
///
/// Each separation is a difference of map cells and is taken as a positive
/// count. The quarter drops the remainder. Formation orders compare a unit
/// with this reach.
///
/// @param delta_x separation in map cells on x
/// @param delta_z separation in map cells on z
/// @return the reach in map cells
[[nodiscard]] int32_t sim_order_axis_reach(int32_t delta_x, int32_t delta_z) noexcept;

} // namespace oa::kingdoms::sim::orders

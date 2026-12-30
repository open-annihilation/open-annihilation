// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach formation orders compare.
#pragma once

#include <cstdint>

namespace oa::kingdoms::sim::orders {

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

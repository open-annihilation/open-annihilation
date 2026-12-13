// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL patrol and air-to-air orders. Not implemented yet.
inline constexpr std::array<std::string_view, 2> air_patrol_not_implemented = {
    "sim_order_vtol_patrol",
    "sim_order_air_to_air",
};

} // namespace oa::kingdoms::sim::orders

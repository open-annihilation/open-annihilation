// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Air strike and air-to-ground orders. Not implemented yet.
inline constexpr std::array<std::string_view, 2> air_strike_not_implemented = {
    "sim_order_air_strike",
    "sim_order_air_to_ground",
};

} // namespace oa::kingdoms::sim::orders

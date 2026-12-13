// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Suppress, chase, and follow orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Suppress, chase, and follow orders. Not implemented yet.
inline constexpr std::array<std::string_view, 3> chase_orders_not_implemented = {
    "sim_order_suppress",
    "sim_order_attack_chase",
    "sim_order_follow_ground",
};

} // namespace oa::kingdoms::sim::orders

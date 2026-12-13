// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL follow, landing, pickup, and the landing pad. Not implemented yet.
inline constexpr std::array<std::string_view, 4> landing_orders_not_implemented = {
    "sim_order_vtol_follow",
    "sim_order_vtol_landing",
    "sim_order_vtol_pickup",
    "sim_query_landing_pad",
};

} // namespace oa::kingdoms::sim::orders

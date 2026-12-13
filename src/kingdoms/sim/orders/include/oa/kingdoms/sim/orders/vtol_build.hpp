// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL reclaim and mobile build orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL reclaim and mobile build orders. Not implemented yet.
inline constexpr std::array<std::string_view, 5> vtol_build_not_implemented = {
    "sim_order_vtol_reclaim_area",
    "sim_order_vtol_mobile_build",
    "sim_order_vtol_reclaim",
    "sim_issue_mobile_build",
    "sim_issue_build_by_name",
};

} // namespace oa::kingdoms::sim::orders

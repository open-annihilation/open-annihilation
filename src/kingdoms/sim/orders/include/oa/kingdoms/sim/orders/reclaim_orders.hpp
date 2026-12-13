// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim, resurrect, mine, and pickup-seek orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Reclaim, resurrect, mine, and pickup-seek orders. Not implemented yet.
inline constexpr std::array<std::string_view, 6> reclaim_orders_not_implemented = {
    "sim_order_resurrect",
    "sim_order_reclaim",
    "sim_step_off_formation",
    "sim_order_standby_mine",
    "sim_order_attack_special",
    "sim_order_move_seek_pickup",
};

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL repair and formation move orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL repair and formation move orders. Not implemented yet.
inline constexpr std::array<std::string_view, 4> vtol_formation_not_implemented = {
    "sim_order_vtol_get_repaired",
    "sim_step_vtol_air_order",
    "sim_order_vtol_standby_and_vtol_move_formation",
    "sim_order_vtol_move_formation_standby",
};

} // namespace oa::kingdoms::sim::orders

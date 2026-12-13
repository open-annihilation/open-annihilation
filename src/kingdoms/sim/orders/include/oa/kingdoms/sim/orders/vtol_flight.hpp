// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL unload, evade, and seek-attack orders. Not implemented yet.
inline constexpr std::array<std::string_view, 3> vtol_flight_not_implemented = {
    "sim_order_vtol_unload",
    "sim_order_vtol_evade",
    "sim_order_vtol_seek_attack",
};

} // namespace oa::kingdoms::sim::orders

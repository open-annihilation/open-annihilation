// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units gathered near a point for an order.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Units gathered near a point for an order. Not implemented yet.
inline constexpr std::array<std::string_view, 2> nearby_units_not_implemented = {
    "sim_insert_sorted",
    "sim_pick_nearby_slot",
};

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint tests and the fields a placement order stores.
#pragma once

#include "oa/kingdoms/sim/orders/flying_goal.hpp"

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Footprint tests and the fields a placement order stores. Not implemented yet.
inline constexpr std::array<std::string_view, 1> placement_not_implemented = {
    "sim_probe_placement",
};

} // namespace oa::kingdoms::sim::orders

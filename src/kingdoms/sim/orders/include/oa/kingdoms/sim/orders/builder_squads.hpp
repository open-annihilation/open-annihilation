// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads and the reaction to a nearby unit.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Builder squads and the reaction to a nearby unit. Not implemented yet.
inline constexpr std::array<std::string_view, 3> builder_squads_not_implemented = {
    "sim_activate_around_unit",
    "sim_jitter_near_unit",
    "sim_walk_builder_orders",
};

} // namespace oa::kingdoms::sim::orders

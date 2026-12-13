// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// The order object and the queue on a unit. Not implemented yet.
inline constexpr std::array<std::string_view, 7> order_queue_not_implemented = {
    "sim_script_start_building",
    "sim_save_unit_type_name",
    "sim_lookup_unit_type_name",
    "sim_parse_build_script",
    "sim_lookup_build_script",
    "sim_issue_pickup",
    "sim_queue_chosen_order",
};

} // namespace oa::kingdoms::sim::orders

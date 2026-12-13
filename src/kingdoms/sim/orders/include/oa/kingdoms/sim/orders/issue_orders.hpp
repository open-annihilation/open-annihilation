// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a build or a move, and the activity bits an order sets.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Build, move, and activity routines that are not implemented yet.
inline constexpr std::array<std::string_view, 3> issue_orders_not_implemented = {
    "net_send_unit_activity",
    "sim_collect_units",
    "sim_issue_build_or_move",
};

} // namespace oa::kingdoms::sim::orders

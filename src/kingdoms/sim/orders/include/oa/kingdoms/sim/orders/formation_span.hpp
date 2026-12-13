// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a unit is inside its formation span.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Whether a unit is inside its formation span. Not implemented yet.
inline constexpr std::array<std::string_view, 4> formation_span_not_implemented = {
    "sim_scan_live_units",
    "sim_order_span_point",
    "sim_order_span",
    "sim_order_within_span",
};

} // namespace oa::kingdoms::sim::orders

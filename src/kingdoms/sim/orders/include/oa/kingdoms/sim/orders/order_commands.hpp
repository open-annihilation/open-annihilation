// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Resolving a command into an order. Not implemented yet.
inline constexpr std::array<std::string_view, 1> order_commands_not_implemented = {
    "sim_resolve_order_command",
};

} // namespace oa::kingdoms::sim::orders

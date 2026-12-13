// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing the order script for a command.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Choosing the order script for a command. Not implemented yet.
inline constexpr std::array<std::string_view, 1> order_choice_not_implemented = {
    "sim_choose_order_script",
};

} // namespace oa::kingdoms::sim::orders

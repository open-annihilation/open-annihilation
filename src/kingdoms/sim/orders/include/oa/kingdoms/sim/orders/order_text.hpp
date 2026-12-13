// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Order text and the checks an order makes on a unit. Not implemented yet.
inline constexpr std::array<std::string_view, 1> order_text_not_implemented = {
    "sim_parse_order_text",
};

} // namespace oa::kingdoms::sim::orders

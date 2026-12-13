// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad and ticking a builder.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Choosing a builder squad and ticking a builder. Not implemented yet.
inline constexpr std::array<std::string_view, 2> builder_tick_not_implemented = {
    "sim_tick_builder",
    "sim_gather_build_candidates",
};

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The factory build queue.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// The factory build queue. Not implemented yet.
inline constexpr std::array<std::string_view, 1> build_queue_not_implemented = {
    "sim_tick_build_queue",
};

} // namespace oa::kingdoms::sim::orders

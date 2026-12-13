// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flying footprints. A call names the routine and ends the program.
// Nothing here answers as if the routine had run.

#include "oa/kingdoms/sim/movement.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::movement {

namespace {

constexpr std::string_view k_pending[] = {
    "sim_step_flyers_second",
    "sim_step_flyers_first",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

void sim_step_flyers_second(KingdomsUnit&, KingdomsGame&) {
    not_implemented("sim_step_flyers_second");
}

void sim_step_flyers_first(KingdomsUnit&, KingdomsGame&, bool) {
    not_implemented("sim_step_flyers_first");
}

} // namespace oa::kingdoms::sim::movement

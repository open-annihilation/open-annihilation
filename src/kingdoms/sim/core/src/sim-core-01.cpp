// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, spawning one from a message, and stepping one unit out.
// A call names the routine and ends the program.

#include "oa/kingdoms/sim/core.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::core {
namespace {

constexpr std::string_view k_unit_names[] = {
    "sim_place_unit",
    "net_handle_unit_spawn",
    "sim_step_unit",
};

} // namespace

namespace units {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_unit_names;
}

} // namespace units

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::core

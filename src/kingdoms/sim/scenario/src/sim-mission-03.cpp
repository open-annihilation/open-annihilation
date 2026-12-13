// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scan that asks which units stand inside a marked circle.
// A call names the routine and ends the program.

#include "oa/kingdoms/sim/scenario.hpp"

namespace oa::kingdoms::sim::scenario {
namespace {

constexpr std::string_view k_victory[] = {
    "sim_scan_move_to_radius",
};

} // namespace

namespace victory {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_victory;
}

} // namespace victory
} // namespace oa::kingdoms::sim::scenario

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk and the two per-unit passes it runs.

#include "oa/kingdoms/sim/core/walk.hpp"

namespace oa::kingdoms::sim::core::walk {
namespace {

constexpr std::string_view k_walk_names[] = {
    "sim_step_units_and_send_state",
    "sim_apply_unit_effects",
    "sim_step_flagged_unit",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_walk_names;
}

} // namespace oa::kingdoms::sim::core::walk

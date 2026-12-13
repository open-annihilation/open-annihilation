// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named walk routines have no body yet.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

using std::string_view;

constexpr string_view k_walk[] = {
    "sim_step_units_and_send_state",
    "sim_apply_unit_effects",
    "sim_step_flagged_unit",
};

} // namespace

void check_player_walk() {
    const auto names = oa::kingdoms::sim::core::walk::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_walk / sizeof k_walk[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_walk / sizeof k_walk[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_walk[i]);
    }
}

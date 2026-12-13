// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named victory scan has no body yet.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_victory[] = {
    "sim_scan_move_to_radius",
};

} // namespace

void check_victory() {
    const auto names = oa::kingdoms::sim::scenario::victory::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_victory / sizeof k_victory[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_victory / sizeof k_victory[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_victory[i]);
    }
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named squad routines belong to every seat and have no body yet.

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_squads[] = {
    "sim_init_squad_record",
    "sim_free_squads",
    "sim_assign_unit_squad",
    "sim_set_squad_dword",
    "sim_squad_dword",
    "sim_squad_field",
    "sim_set_squad_mark",
};

} // namespace

void check_squads() {
    const auto names = oa::kingdoms::sim::ai::squads::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_squads / sizeof k_squads[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_squads / sizeof k_squads[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_squads[i]);
    }
}

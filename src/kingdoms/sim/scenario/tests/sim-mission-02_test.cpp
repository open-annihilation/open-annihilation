// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named map-script routines have no body yet.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_map_script[] = {
    "sim_load_trigger_rect",
    "sim_save_trigger_rect",
    "sim_create_map_script",
    "sim_save_map_script",
    "sim_load_map_script",
    "sim_script_unit_destroyed",
    "sim_script_map_start",
    "sim_place_player_start",
    "sim_script_unit_created",
    "sim_save_map_triggers",
    "sim_load_map_triggers",
    "sim_exec_mission_command",
};

} // namespace

void check_map_script() {
    const auto names = oa::kingdoms::sim::scenario::map_script::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_map_script / sizeof k_map_script[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_map_script / sizeof k_map_script[0];
         ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_map_script[i]);
    }
}

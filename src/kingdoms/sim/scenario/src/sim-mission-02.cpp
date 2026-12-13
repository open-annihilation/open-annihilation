// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map script, its triggers, and one mission-script command.
// A call names the routine and ends the program. Nothing here answers as if
// the routine had run.

#include "oa/kingdoms/sim/scenario.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::scenario {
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

namespace map_script {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_map_script;
}

} // namespace map_script

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::scenario

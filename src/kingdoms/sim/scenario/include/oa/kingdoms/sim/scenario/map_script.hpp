// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map script, its triggers, and one mission-script command.
// None of these routines has a body yet, and none has a signature yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::map_script {

/// Names of the map-script routines that have no body yet.
///
/// sim_load_trigger_rect reads one trigger's rectangle or radius.
/// sim_save_trigger_rect writes that rectangle or radius.
/// sim_create_map_script creates the map's script.
/// sim_save_map_script writes the map script and its triggers.
/// sim_load_map_script reads the map script and its triggers.
/// sim_script_unit_destroyed tells the map script that a unit was destroyed.
/// sim_script_map_start runs the map script's start and recenters the view.
/// sim_place_player_start places one player's starting unit.
/// sim_script_unit_created tells the map script that a unit appeared, and that it entered a trigger.
/// sim_save_map_triggers writes the trigger slots that are in use.
/// sim_load_map_triggers reads those trigger slots.
/// sim_exec_mission_command runs one mission-script command.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::scenario::map_script

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission paths, starting units and condition storage.
#pragma once

#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"

namespace oa::kingdoms::sim::scenario::mission_units {

/// Returns one of the mission's optional strings.
///
/// @param mission selected mission with terminated strings
/// @param slot zero-based string slot, from zero through eight
/// @return the string in the mission, or null for an empty string
[[nodiscard]] const char* sim_mission_string(const mission_state::Mission& mission, int32_t slot);

/// Places the mission's units in file order, then issues their orders in file order.
///
/// @param mission selected mission with the count of unit rows
/// @param[in,out] rows unit table named by the mission, updated with snapped positions
/// @param names strings indexed by the rows' name, identifier and order references
/// @param[out] scratch one unit pointer per row in the mission's Units section, null on failure
/// @param script match services for finding and placing units and issuing orders
/// @param[out] missing_service optional load diagnostic when an order cannot be issued
/// @quirk Health divides the wrapped unsigned product by 100. Mana uses the
///        single-precision percentage factor and rounds once to float. Only
///        current mana above the maximum is replaced by the maximum.
void sim_spawn_mission_units(
    const mission_state::Mission& mission,
    std::span<orders::MissionPlacement> rows,
    std::span<const char* const> names,
    std::span<KingdomsUnit*> scratch,
    const map_script::MapScriptHooks& script,
    std::string_view* missing_service = nullptr
);

/// Returns victory conditions, then defeat conditions, to the mission arena.
///
/// @param lists counted condition references, left intact
/// @param[in,out] free arena's free stack, with room for each nonzero reference
void sim_free_end_lists(const mission_end::EndLists& lists, mission_state::FreeBlocks& free);

} // namespace oa::kingdoms::sim::scenario::mission_units

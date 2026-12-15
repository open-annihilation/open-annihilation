// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission paths, starting units and condition storage.
#pragma once

#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"

namespace oa::kingdoms::sim::scenario::mission_units {

#pragma pack(push, 1)

/// The placement payload after the name and identifier in orders::MissionPlacement.
struct PlacementData {
    oa_ref32 orders{};
    map::CellPoint position{}; ///< 16.16 map coordinates
    uint16_t heading{};
    int16_t health_percent{};
    int16_t mana_percent{};
    uint16_t kills{};
    int32_t creation_countdown{};
    int16_t build_priority{};
    uint8_t seat{}; ///< one-based
    uint8_t flags{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PlacementData, 32);
OA_ASSERT_OFFSET(PlacementData, orders, 0);
OA_ASSERT_OFFSET(PlacementData, position, 4);
OA_ASSERT_OFFSET(PlacementData, heading, 16);
OA_ASSERT_OFFSET(PlacementData, health_percent, 18);
OA_ASSERT_OFFSET(PlacementData, mana_percent, 20);
OA_ASSERT_OFFSET(PlacementData, kills, 22);
OA_ASSERT_OFFSET(PlacementData, creation_countdown, 24);
OA_ASSERT_OFFSET(PlacementData, build_priority, 28);
OA_ASSERT_OFFSET(PlacementData, seat, 30);
OA_ASSERT_OFFSET(PlacementData, flags, 31);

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
/// @quirk Health divides the wrapped unsigned product by 100. Mana uses the
///        single-precision percentage factor and rounds once to float. Only
///        current mana above the maximum is replaced by the maximum.
void sim_spawn_mission_units(
    const mission_state::Mission& mission,
    std::span<orders::MissionPlacement> rows,
    std::span<const char* const> names,
    std::span<KingdomsUnit*> scratch,
    const map_script::MapScriptHooks& script
);

/// Returns victory conditions, then defeat conditions, to the mission arena.
///
/// @param lists counted condition references, left intact
/// @param[in,out] free arena's free stack, with room for each nonzero reference
void sim_free_end_lists(const mission_end::EndLists& lists, mission_state::FreeBlocks& free);

} // namespace oa::kingdoms::sim::scenario::mission_units

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign titles, map identity and the tables placed by one mission schema.
#pragma once

#include "oa/kingdoms/sim/scenario/mission_state.hpp"

#include <span>
#include <string_view>

namespace oa::formats::tdf {
struct Document;
}

namespace oa::kingdoms::sim::scenario::mission_files {

/// Returns the map's kingdom name, used to select its art.
///
/// @param mission active mission
/// @return the kingdom field, even when empty
[[nodiscard]] const char* map_get_mission_name(const mission_state::Mission& mission) noexcept;

/// Returns the selected mission number within the campaign.
///
/// @param mission active mission
/// @return the zero-based campaign index
[[nodiscard]] int32_t map_get_mission_file_size(const mission_state::Mission& mission) noexcept;

/// Returns the file size kept for this map in the map list.
///
/// @param mission active mission
/// @return the full size field in bytes
[[nodiscard]] int32_t map_get_mission_index(const mission_state::Mission& mission) noexcept;

/// Collects the consecutive mission titles starting at MISSION0.
///
/// @param[in,out] mission active campaign and its selected section
/// @param[in,out] campaign parsed campaign, left at the last selected section
/// @param sections references to campaign sections in mission number order
/// @param language prefix of the preferred title key
/// @param[in,out] titles caller's space, shortened to the reservation on success
/// @return number of titles, or zero for an empty campaign
/// @quirk Each title reserves 256 bytes but the next starts just past the
/// previous terminator or line feed.
[[nodiscard]] int32_t sim_load_mission_list(
    mission_state::Mission& mission,
    oa::formats::tdf::Document& campaign,
    std::span<const oa_ref32> sections,
    std::string_view language,
    std::span<char>& titles
) noexcept;

#pragma pack(push, 1)

/// Scenery in map coordinates. An empty name suppresses placement.
struct MissionFeature {
    char name[128]{};
    int32_t x{};
    int32_t z{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MissionFeature, 136);
OA_ASSERT_OFFSET(MissionFeature, name, 0);
OA_ASSERT_OFFSET(MissionFeature, x, 128);
OA_ASSERT_OFFSET(MissionFeature, z, 132);

/// The match supplies one row per child of each schema section. The unit
/// strings follow the rows in the mission's reference space. Their pool
/// reserves two extra 8192-byte pages beyond the complete pages of text.
/// Each span bounds the table for this load. References name their starts.
struct PlacementStore {
    std::span<orders::MissionPlacement> units{};
    std::span<char> strings{};
    std::span<ScenarioMarker> rules{};
    std::span<MissionFeature> features{};
    oa_ref32 unit_base{};
    oa_ref32 rule_base{};
    oa_ref32 feature_base{};
};

/// Loads the schema's units, starts and scenery in file order.
///
/// @param[in,out] mission receives the three table references, counts and new seats
/// @param schema name of the section under globalheader
/// @param[in,out] document parsed map, left at the selected section
/// @param[in,out] store match storage, shortened to the reservations on success
/// @quirk Horizontal positions use the map's cell scale. Height is always in map units.
void sim_load_mission_units(
    mission_state::Mission& mission,
    const char* schema,
    oa::formats::tdf::Document& document,
    PlacementStore& store
) noexcept;

/// Lists mission file operations waiting for a shared implementation.
///
/// @return the pending operation names
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::scenario::mission_files

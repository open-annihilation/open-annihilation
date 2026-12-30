// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign tables and the units a mission allows.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::data::campaign {

/// Bytes of a mission name, mission file or unit name, the terminating NUL
/// included. A longer text is cut to the bytes before that NUL.
inline constexpr std::size_t campaign_text_capacity = 0x100;

/// How many missions one campaign table can hold, from MISSION0 upward.
///
/// This is the engine's table, not a limit the game applies. The game sizes
/// its mission list from the count. The installed game reaches 48 missions.
/// A campaign that names another mission past this table fails to load.
/// The shared counter also serves the other game's table, which holds 256.
inline constexpr int32_t campaign_mission_capacity = 64;

/// How many units one mission list can name.
///
/// This is the engine's list, not a limit the game applies. The game keeps
/// no unit-name list; it marks unit records as it walks the sections. The
/// installed game reaches 203 names. A mission that names another unit past
/// this list fails to load.
inline constexpr int32_t mission_unit_capacity = 256;

/// One mission in a campaign table: the name the chapter list shows and the
/// mission file it opens.
///
/// A mission block with no name is listed as "Error -- Unnamed Mission". The
/// file is empty when the block does not name one.
struct CampaignMission {
    char name[campaign_text_capacity]{};
    char file[campaign_text_capacity]{};
};

/// The missions a campaign offers, from MISSION0 onward with no gap.
///
/// The header's campaign side is not part of the table. A campaign whose first
/// mission block is missing offers no missions. count is how many leading
/// mission blocks were stored, and it is never more than
/// campaign_mission_capacity.
struct CampaignTable {
    CampaignMission missions[campaign_mission_capacity]{};
    int32_t count{};
};

/// A campaign table, or the reason its text could not be read.
///
/// ok is false when the text is not a definition file, or when another mission
/// follows the last slot the table can hold. error is empty when ok is true.
struct CampaignLoad {
    bool ok{};
    char error[campaign_text_capacity]{};
    CampaignTable table{};
};

/// The units a mission names, in the order its unit list gives them.
///
/// Each name is the block's own spelling, cut to campaign_text_capacity.
/// A block's fields are not part of the list. count is how many names were
/// stored, and it is never more than mission_unit_capacity.
struct MissionUnits {
    char units[mission_unit_capacity][campaign_text_capacity]{};
    int32_t count{};
};

/// A mission's unit list, or the reason its text could not be read.
///
/// ok is false when the text is not a definition file, or when another unit
/// follows the last slot the list can hold. error is empty when ok is true.
struct MissionUnitLoad {
    bool ok{};
    char error[campaign_text_capacity]{};
    MissionUnits units{};
};

/// Reads a campaign file into the mission table.
///
/// Missions are the blocks MISSION0, MISSION1, and so on, and the list stops
/// at the first missing number. A mission's name is the language word joined
/// to `missionname` when that field is present, otherwise `missionname`. An
/// empty language word reads `missionname`. The count and the name come from
/// the shared mission list, filled into this table of 64.
///
/// The game also looks for a mission file whose name is the mission name, an
/// underscore, the language word and the extension TDF, before the file the
/// campaign names, and it allows each side's commander. Neither is done here.
///
/// @param text the campaign file's bytes; they need not be NUL-terminated
/// @param language the active language word, placed in front of `missionname`,
///        or empty to read the unprefixed name
/// @return the mission table, with ok false when the text is not a definition
///         file or the table cannot hold every mission
[[nodiscard]] CampaignLoad load_campaign(std::string_view text, std::string_view language = {});

/// Reads a mission's unit list.
///
/// The list is the top-level block names, in file order.
///
/// @param text the mission unit file's bytes; they need not be NUL-terminated
/// @return the unit names, with ok false when the text is not a definition
///         file or the list cannot hold every name
[[nodiscard]] MissionUnitLoad load_mission_units(std::string_view text);

} // namespace oa::kingdoms::data::campaign

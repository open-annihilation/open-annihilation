// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The local seat's list of available unit files.
#pragma once

#include "oa/kingdoms/data/defs_units.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::data::defs_units {

/// The saved prefixes each occupy at most three characters and a space.
inline constexpr std::size_t side_list_bytes =
    OA_KINGDOMS_PLAYER_COUNT * OA_KINGDOMS_SIDE_PREFIX_BYTES + 1;

/// Match and saved-game services. A missing service stops the load when needed.
struct UnitNameHooks {
    void* context{};
    /// Waits for the directory scan for the given milliseconds, then checks readiness again.
    void (*wait)(void*, uint32_t){};
    /// Reads the signed game type from the given mission.
    int32_t (*mission_kind)(void*, oa_ref32){};
    /// Resolves a seat's player_info reference to its side and other settings.
    const KingdomsPlayerInfo* (*info_for)(void*, oa_ref32){};
    /// Appends the saved players' side prefixes and spaces to the empty string.
    void (*saved_prefixes)(void*, oa_ref32, std::span<char, side_list_bytes>){};
};

/// State shared by the unit directory scan and match loading.
/// The synchronous directory reader has the lists ready when it starts selection.
struct UnitNameFilter {
    uint8_t crusades_balance{};
    uint8_t filter_by_side{1};
    uint8_t requested{};
    uint8_t ready{1};
    const KingdomsMatchSettings* settings{};
    UnitNameHooks hooks{};
    /// The unit files every player of a network match has. Only these are loaded. Null
    /// loads every selected file.
    const std::vector<std::string>* shared{};
};

/// Holds the local seat's names in directory order. At most one entry is
/// added per input name. The stems must outlive the views.
struct UnitNames {
    std::span<std::string_view> names;
    std::size_t count{};
};

/// Appends the available stems for the local seat in the chosen unit set.
///
/// @param game match with the participating players and side prefixes
/// @param[in,out] filter scan state and match options
/// @param standard unit file stems from the standard set
/// @param crusades unit file stems from Crusades Balance
/// @param[in,out] result bounded list with room for the selected stems
/// @quirk Monghoul stays available even when its prefix is absent.
void net_filter_unit_names(
    const KingdomsGame& game,
    UnitNameFilter& filter,
    std::span<const std::string> standard,
    std::span<const std::string> crusades,
    UnitNames& result
);

/// Loads the local match's unit files in stem order before assigning type numbers.
///
/// @param store discovered game files
/// @param game match with the participating players and side prefixes
/// @param[in,out] filter scan state and match options
/// @param[out] table definitions and weapons, cleared first
/// @param context movement classes, sides and map choices, or null
/// @param[out] error first parse error, or null
/// @return false for a missing table or a file that fails to parse
[[nodiscard]] bool load_installed(
    const AssetStore& store,
    const KingdomsGame& game,
    UnitNameFilter& filter,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
);

} // namespace oa::kingdoms::data::defs_units

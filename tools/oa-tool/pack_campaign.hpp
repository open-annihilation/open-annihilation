// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A folder of missions packed as a campaign: the manifest's campaign block
// completed from the folder's campaign table and each mission's own map.
#pragma once

#include "map_folder.hpp"

#include "oa/data/map_pack/manifest.hpp"
#include "oa/formats/hpi.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace oa::tool {

/// A campaign ready to be written.
struct BuiltCampaign {
    /// The manifest, its campaign complete.
    oa::data::map_pack::Manifest manifest;
    /// The picture drawn from the first mission's map, a PNG. Empty when the
    /// folder brings its own.
    std::vector<uint8_t> picture;
    /// One line for each mission, for the packer to print.
    std::vector<std::string> lines;
};

/// Completes a campaign from its folder.
///
/// The missions and their order are the header's. A header that lists none
/// takes them from the folder's one campaign table, `camps/<name>.tdf`, whose
/// titles and side also fill what a listed mission leaves out. A Kingdoms
/// mission's side is the one its map gives Player 1. Each mission's files are
/// its own map, script, unit list, briefing and films, the features it
/// places, its computer player's profile and, for Total Annihilation, the
/// briefing, narration, hint, unit list and pictures its map names. Every
/// sound in the folder is shared by the missions, beside the files the header
/// lists.
///
/// @param header the folder's manifest, whose campaign is set
/// @param sources the folder's files
/// @param sections the feature sections the folder defines
/// @param[in,out] store the game, read for its palette and terrain pictures
/// @return the campaign
/// @throws Failure when a mission has no map, or a file cannot be read
[[nodiscard]] BuiltCampaign build_campaign(
    const oa::data::map_pack::Manifest& header,
    const std::map<std::string, Source>& sources,
    const std::map<std::string, Section>& sections,
    oa::AssetStore& store
);

} // namespace oa::tool

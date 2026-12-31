// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map pack's campaign as the games read it: where each mission's files are
// shown, and the campaign table written from the manifest.
#pragma once

#include "oa/data/map_pack/manifest.hpp"

#include <string>
#include <string_view>

namespace oa::data::map_pack {

/// The stem of the campaign table a pack is shown under, camps/campaign@<id>.tdf.
inline constexpr std::string_view campaign_table_stem = "campaign";

/// Names a difficulty as the manifest writes it.
///
/// @param difficulty the difficulty
/// @return easy, medium or hard; empty when unrated
[[nodiscard]] std::string_view difficulty_word(Difficulty difficulty) noexcept;

/// The folder a game keeps its missions' maps in.
///
/// @param kingdoms whether the game is Kingdoms
/// @return "missions" for Kingdoms, "maps" for Total Annihilation
[[nodiscard]] std::string_view mission_folder(bool kingdoms) noexcept;

/// Tells whether a path is named after its mission, so it is shown under the
/// pack's own name.
///
/// `maps/<stem>.ota` and `.tnt` for Total Annihilation. For Kingdoms,
/// `missions/<stem>` with .ota, .tnt, .cob, .txt, .tdf or .crt, and the films
/// `movies/<stem>.bik` and `movies/post<stem>.bik`. ASCII case is ignored.
///
/// @param path the path in the pack
/// @param stem the mission's stem
/// @param kingdoms whether the pack's games are Kingdoms
/// @return true when it is one of those
[[nodiscard]] bool own_mission_file(std::string_view path, std::string_view stem, bool kingdoms);

/// The path the game reads a mission's file at.
///
/// A file own_mission_file accepts gains the pack's id before its extension.
/// Every other file keeps its own path.
///
/// @param path the path in the pack
/// @param stem the mission's stem
/// @param id the pack's id
/// @param kingdoms whether the pack's games are Kingdoms
/// @return the path shown
[[nodiscard]] std::string shown_mission_file(
    std::string_view path, std::string_view stem, std::string_view id, bool kingdoms
);

/// The name of a pack's campaign table, without its folder and extension.
///
/// @param id the pack's id
/// @return campaign@<id>
[[nodiscard]] std::string campaign_table_name(std::string_view id);

/// The pack a campaign table belongs to.
///
/// @param name the table's name or path, with or without .tdf
/// @return the pack's id, or an empty text when the table is not a pack's
[[nodiscard]] std::string campaign_table_id(std::string_view name);

/// Writes the campaign table the games read, from the manifest.
///
/// One HEADER with the first mission's side, then one MISSION<n> for each
/// mission, naming its map with the pack's id and its title.
///
/// @param manifest the pack's manifest
/// @return the table's text; empty when the pack holds no campaign
[[nodiscard]] std::string write_campaign_table(const Manifest& manifest);

} // namespace oa::data::map_pack

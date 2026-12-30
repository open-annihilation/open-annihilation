// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a language pack leaves in English: its tables against the texts a
// player's own game holds. Total Annihilation and Kingdoms keep their texts
// in different files, and one pack may hold tables for both.
#pragma once

#include "oa/data/languages/language_pack.hpp"
#include "oa/formats/json.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::tool {

/// Reads one file of the pack by its path in the pack; nothing when the pack
/// has no such file.
using ReadPackFile = std::function<std::optional<std::string>(std::string_view path)>;

/// Writes the `coverage` object of a language pack's report.
///
/// `game` names the game the folder holds. Each kind of text then has an
/// object with `count`, how many the game holds, `covered`, how many of them
/// the pack gives, and `missing`, the others in name order. Total
/// Annihilation has `texts` (gamedata/translate.tdf against translate.tdf)
/// and `units` (the unit files against units.tdf). Kingdoms has `texts` (the
/// string ids of the translate folder against text.tdf) and `briefings` (the
/// missions' text files against the same files under files/). A text left out
/// is not a fault: the game shows its own.
///
/// @param manifest the pack's manifest
/// @param read_file reads a file of the pack
/// @param game_dir the player's game
/// @param[in,out] writer the object the member is written into
/// @param[in,out] problems one sentence appended when a table does not read,
///        or the folder holds neither game's texts
void write_language_coverage(
    const oa::data::languages::PackManifest& manifest,
    const ReadPackFile& read_file,
    const std::filesystem::path& game_dir,
    oa::formats::json::JsonWriter& writer,
    std::vector<std::string>& problems
);

} // namespace oa::tool

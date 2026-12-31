// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map pack's manifest, oamap.yaml. The packer, the installer and the game
// read one description of the pack and of each map it lists.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::data::map_pack {

/// The manifest format this build reads: the manifest's oamap value.
inline constexpr int64_t format_version = 1;

/// The name of a pack's manifest.
inline constexpr std::string_view manifest_file = "oamap.yaml";

/// The most maps one pack lists.
inline constexpr std::size_t most_maps = 256;

/// The most paths one map's file list holds.
inline constexpr std::size_t most_files_per_map = 1024;

/// The most characters of a map's title, the manifest's name key.
inline constexpr std::size_t most_title_characters = 64;

/// The most bytes of a map's description.
///
/// A campaign's short texts are kCampaignShortTextBytes, and the description
/// leaves the last byte of that field for the terminating NUL.
inline constexpr std::size_t most_description_bytes = 127;

/// The most players a map lists.
inline constexpr int32_t most_players = 10;

/// The most cells along one side of a map.
inline constexpr int32_t most_map_side = 128;

/// One map in the pack's index.
///
/// `title` is the manifest's name key, the words players see. `size` is
/// `<width>x<height>` in map cells. `files` is everything that map loads
/// from the pack.
struct MapEntry {
    std::string stem{};               ///< the map's file name without its extension
    std::string title{};              ///< the name players see
    std::string description{};        ///< one line about the map; empty when unwritten
    std::string size{};               ///< the map's width and height, as `<width>x<height>`
    std::string preview{};            ///< the picker's thumbnail; empty when the map has none
    int32_t players{};                ///< how many players the map is for
    std::vector<std::string> files{}; ///< the paths the map loads from the pack
};

/// Who wrote the pack.
struct Author {
    std::string name{};  ///< the author, or "unknown" when nobody is known
    std::string email{}; ///< an e-mail address; empty when unwritten
};

/// Which build of the pack this file is.
struct Packaging {
    int64_t revision{};     ///< the repack of this version, from 1
    std::string date{};     ///< the day it was packed, YYYY-MM-DD
    std::string packager{}; ///< what packed it
};

/// How hard its author says a mission is.
enum class Difficulty : uint8_t {
    unrated, ///< the author did not say
    easy,    ///< easy
    medium,  ///< medium
    hard,    ///< hard
};

/// The most missions one campaign lists.
inline constexpr std::size_t most_missions = 64;

/// The most characters of a campaign's closing text.
inline constexpr std::size_t most_closing_characters = 2000;

/// One mission of a campaign.
///
/// `files` is everything that mission loads from the pack beside the
/// campaign's shared files.
struct Mission {
    std::string stem{};                         ///< its map's file name without its extension
    std::string title{};                        ///< the name players see
    std::string briefing{};                     ///< its briefing's path; empty without one
    std::string side{};                         ///< the side the player commands
    Difficulty difficulty{Difficulty::unrated}; ///< how hard its author says it is
    std::vector<std::string> files{};           ///< the paths the mission brings
};

/// A campaign: missions played in order.
struct Campaign {
    std::string title{};              ///< the name players see
    std::string picture{};            ///< the picture players see; empty when it has none
    std::string closing{};            ///< the text shown when it is won; empty when unwritten
    std::vector<std::string> files{}; ///< the paths every mission shares
    std::vector<Mission> missions{};  ///< the missions, in the order they are played
};

/// The mod a campaign's missions use units of.
struct ModNeed {
    std::string id{};   ///< the mod's id; empty when the pack needs none
    std::string name{}; ///< the mod's name, for a message; empty when unwritten
};

/// A pack's manifest: the header an author writes and the index the packer writes.
struct Manifest {
    int64_t format{};                ///< oamap: the format, format_version
    std::string id{};                ///< the pack's id, and the suffix of every map name
    std::string name{};              ///< the pack's name, as a player reads it
    std::string version{};           ///< the author's version text, never ordered
    std::string description{};       ///< one line about the pack; empty when unwritten
    std::string homepage{};          ///< an http or https address; empty when unwritten
    Author author{};                 ///< who wrote the pack
    Packaging packaging{};           ///< which build of the pack this file is
    std::vector<std::string> tags{}; ///< how the pack is filed, in the order written
    std::string requires_base{};     ///< the game data the pack builds on; empty when unwritten
    /// The engine requirement, as written. Empty when the manifest has none.
    /// Reading the manifest does not ask whether this build meets it.
    std::string requires_engine{};
    /// Base games the pack's maps run with. totala when supportedGames is
    /// omitted and requires.base does not name another title. A Kingdoms pack
    /// is still read; the lists grey it while this game is the other one.
    std::vector<std::string> supported_games{};
    /// True when supportedGames was written. False when the list is the
    /// default for an omitted key, so a folder that left the key out is not
    /// the same as one that wrote Total Annihilation.
    bool supported_games_written{false};
    /// Expansions that must be on. Empty when the manifest names none.
    std::vector<std::string> required_expansions{};
    ModNeed requires_mod{};       ///< the mod a campaign is played with
    std::vector<MapEntry> maps{}; ///< the maps, in the order written
    /// The campaign. A pack holds maps or a campaign, never both.
    std::optional<Campaign> campaign{};
};

/// Whether the manifest is a source an author is writing or a packed index.
enum class ManifestUse : uint8_t {
    /// A folder may leave `maps` out. A listed entry names its stem and may
    /// set name, description and players; the packer rewrites every other field.
    /// A campaign may leave `missions` out, or any key of a mission but its stem.
    source,
    package, ///< every map entry and mission is complete, including its files
};

/// One broken rule, where it is written.
struct Problem {
    uint32_t line{};       ///< the 1-based line of the value
    uint32_t column{};     ///< the 1-based byte column of the value
    std::string key{};     ///< the path of the value, such as maps[0].stem
    std::string message{}; ///< what is wrong
};

/// Reads a manifest.
///
/// Collects every broken rule. A document that is not the strict YAML of a
/// mod profile is one problem. `homepage`, `tags` and `requires.engine`
/// follow the shared package-key rules. supportedGames and
/// requiredExpansions name built-in base games and expansions. An omitted
/// supportedGames means totala, or the one game a known requires.base names:
/// ta-3.1c is totala, tak-30bb is kingdoms, and a base-game id is itself.
/// An engine requirement this build does not meet is still read. A pack lists
/// maps or a campaign; requires.mod belongs to a campaign.
///
/// @param bytes the manifest's bytes
/// @param use whether a map entry must be a complete packed index
/// @param[out] manifest the manifest; left unchanged when any rule is broken
/// @param[in,out] problems one entry appended for each broken rule
/// @return true when the manifest was read and `problems` gained nothing
[[nodiscard]] bool read_manifest(
    std::span<const uint8_t> bytes,
    ManifestUse use,
    Manifest& manifest,
    std::vector<Problem>& problems
);

/// Lists every file a packed manifest names beside its pictures.
///
/// Each map's files, or the campaign's shared files and each mission's, in
/// the manifest's order. A file two of them name is listed twice.
///
/// @param manifest the manifest
/// @return the paths
[[nodiscard]] std::vector<std::string> listed_files(const Manifest& manifest);

/// Lists every picture a packed manifest names.
///
/// Each map's preview, or the campaign's picture.
///
/// @param manifest the manifest
/// @return the paths
[[nodiscard]] std::vector<std::string> listed_pictures(const Manifest& manifest);

/// Tells whether every id is Kingdoms or its demo.
///
/// A profile id is not one of those, and neither is another title. An empty
/// list is not. A pack that names both titles is not: it keeps Total
/// Annihilation's file rules.
///
/// @param games the pack's supported games
/// @return true when the list is non-empty and every id is one of those
[[nodiscard]] bool kingdoms_pack(std::span<const std::string> games);

/// Writes a manifest as strict YAML.
///
/// Keys are written in a fixed order, with two-space indentation. Every
/// string is double-quoted. A description or a preview that is empty is left
/// out, and so are an empty homepage, an empty tag list, an empty engine
/// requirement, supportedGames that is only totala, and an empty
/// requiredExpansions. One file path is written per line.
///
/// @param manifest the manifest
/// @return its text, ending in a line break
[[nodiscard]] std::string write_manifest(const Manifest& manifest);

/// Describes a problem the way a manifest's diagnostics read.
///
/// @param problem the problem
/// @return `oamap.yaml:<line>:<column>: <key>: <message>`
[[nodiscard]] std::string describe(const Problem& problem);

} // namespace oa::data::map_pack

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/shell/expansion_entry.hpp"
#include "oa/data/content_bundles/record.hpp"

namespace oa::app::content {

/// The optional expansion for the console supplied with Kingdoms.
inline constexpr std::string_view war_room_package = "kingdoms-boneyards";

/// Reads the version of the complete, recorded War Room package.
///
/// @param user the player's shared folder
/// @return the installed version line without its newline, or empty if missing or damaged
[[nodiscard]] std::string war_room_version(const std::filesystem::path& user);

/// The package fields kept after the catalogue snapshot goes away.
struct ListedPackage {
    std::string registry{};
    std::string version{};
    int64_t release{};
    base::sha256::Digest sha256{};
};

/// Asks the registries for their current catalogues once per entry.
///
/// @param[in,out] service the game's registries
/// @param own_check true to ask only registries the player added
void refresh_expansions(Service& service, bool own_check);

/// Checks whether the catalogues have answered.
///
/// @param service the game's registries
/// @return true while a refresh is queued or running
[[nodiscard]] bool refreshing_expansions(const Service& service);

/// Finds the requested expansion in a catalogue this entry reaches.
///
/// @param service the game's registries
/// @param ask the package and registry choices
/// @return the first matching expansion, if any
[[nodiscard]] std::optional<ListedPackage>
listed_expansion(const Service& service, const ExpansionEntryAsk& ask);

/// Locates a managed expansion.
///
/// @param user the player's shared folder
/// @param bundle an expansion with a base game
/// @return its installed folder
[[nodiscard]] std::filesystem::path
expansion_folder(const std::filesystem::path& user, const data::content_bundles::Bundle& bundle);

/// Compares the installed copy with the whole package offered.
///
/// @param user the player's shared folder
/// @param bundle the expansion
/// @param package the listing
/// @return the state of the copy
[[nodiscard]] data::content_bundles::PackageCheck compare_expansion(
    const std::filesystem::path& user,
    const data::content_bundles::Bundle& bundle,
    const ListedPackage& package
);

/// Checks the deadline shared by the feed, the catalogue and a stalled download.
///
/// @param[in,out] began start time in milliseconds, zero to start now
/// @return true once half a minute has passed
[[nodiscard]] bool entry_timed_out(int64_t& began);

/// What an entry can show of the download or claim once it is installed.
struct ExpansionProgress {
    DownloadState state{};
    int percent{};
    std::string failure{};
};

/// Leaves a registry check with the Library's question while the player can answer.
///
/// @param[in,out] downloads the game's queue
/// @param id the download to watch
/// @param way whether a player can answer the registry
/// @return progress or the final outcome, absent while the item is invisible
[[nodiscard]] std::optional<ExpansionProgress>
watch_expansion(Downloads& downloads, uint64_t id, EntryWay way);

/// Installs only an expansion of this game with the id the caller expects.
///
/// @param file the package to install
/// @param user the player's shared folder
/// @param game the base game id
/// @param origin the catalogue identity, release and digest, or a file origin
/// @param opened_id the manifest id for a file the player opened, empty for a download
/// @param[out] installed receives the installed folder, or null
/// @param[out] problem why the package was refused
/// @param timing the waits for files held by other programs
/// @return true once the files and record are in place
[[nodiscard]] bool install_game_expansion(
    const std::filesystem::path& file,
    const std::filesystem::path& user,
    std::string_view game,
    const package_install::Origin& origin,
    std::string_view opened_id,
    std::filesystem::path* installed,
    package_install::Problem& problem,
    const package_install::ChangeOptions& timing = {}
);

} // namespace oa::app::content

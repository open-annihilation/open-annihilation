// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/uninstall.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::content {

/// Returns where a queued download stands, as the Library's queue line says it.
///
/// @param state the queue's state
/// @return the phase, absent for a cancelled download
[[nodiscard]] std::optional<ui::library::QueueItem::Phase> phase_of(DownloadState state) noexcept;

/// Adds the catalogue listings and the expansion chooser's entries in order.
///
/// @param[in,out] inputs the Library's lists
/// @param snapshot the catalogue for this game
/// @param describe fills a listing's details and pictures, never called for
///     an expansion, installer or missing package
void append_library_listings(
    ui::library::Inputs& inputs,
    const Snapshot& snapshot,
    const std::function<void(ui::library::Listing&, const Entry&)>& describe
);

/// Adds a download to the Library's queue, leaving out demos and cancelled downloads.
///
/// @param[in,out] inputs the Library's lists
/// @param queued the download
/// @param snapshot the catalogues to look up the version in, null when unavailable
/// @param[in,out] finished_scans first installed-data reading for each completed download
/// @param look_up the Library's words, null for English
void append_library_download(
    ui::library::Inputs& inputs,
    const DownloadView& queued,
    const Snapshot* snapshot,
    std::map<uint64_t, uint64_t>& finished_scans,
    LookUp look_up
);

/// The Library kind of a package kind's name.
///
/// @param name the kind's name, such as oamod
/// @return the kind, or nothing for a kind the Library does not list
[[nodiscard]] inline std::optional<ui::library::Kind> library_kind(std::string_view name) noexcept {
    using ui::library::Kind;
    if (name == "oamod")
        return Kind::mod;
    if (name == "oamap")
        return Kind::map_pack;
    if (name == "oalang")
        return Kind::language;
    if (name == "oamut")
        return Kind::mutator;
    if (name == "oabrain")
        return Kind::brain;
    if (name == "oakeys")
        return Kind::key_layout;
    if (name == "oagfx")
        return Kind::graphics_pack;
    if (name == "oashader")
        return Kind::shader;
    return std::nullopt;
}

/// The package kind's name for a Library kind.
///
/// @param kind the Library kind
/// @return oamod, oamap, and the others; empty when the kind has none
[[nodiscard]] inline std::string_view package_kind_name(ui::library::Kind kind) noexcept {
    using ui::library::Kind;
    switch (kind) {
    case Kind::mod:
        return "oamod";
    case Kind::map_pack:
        return "oamap";
    case Kind::language:
        return "oalang";
    case Kind::mutator:
        return "oamut";
    case Kind::brain:
        return "oabrain";
    case Kind::key_layout:
        return "oakeys";
    case Kind::graphics_pack:
        return "oagfx";
    case Kind::shader:
        return "oashader";
    }
    return {};
}

/// Copies one installed package's fields onto a Library row.
///
/// The caller sets the catalogue fields, the rules and the badge after this.
/// `author` is already the name to show: a caller that hides an unknown
/// author passes an empty name.
///
/// @param[out] shown the row
/// @param kind the Library kind
/// @param key the row's key
/// @param package the installed package
/// @param author the author's name; empty when none is shown
/// @param playing true when this mod is the one being played
void copy_installed_row(
    ui::library::Installed& shown,
    ui::library::Kind kind,
    std::string key,
    const InstalledPackage& package,
    std::string author,
    bool playing
);

/// Copies one map pack's name, and one of its maps, onto a Library pack.
///
/// The pack's name, key and game lists are written only while the pack is
/// still empty. A later call adds a map and leaves that head as it was.
/// `with_map` false writes only the head, for a pack whose manifest lists
/// no map.
///
/// @param[in,out] pack the pack
/// @param name the pack's name, used only while the pack is empty
/// @param key the package key, used only while the pack is empty
/// @param supported_games the pack's games, used only while the pack is empty
/// @param required_expansions the pack's expansions, used only while the pack is empty
/// @param title the map's title; empty uses `stem`
/// @param stem the map's file name without its extension
/// @param players how many players the map is for
/// @param size the map's size as written
/// @param description the map's description
/// @param with_map false writes no map line
void append_library_map_pack(
    ui::library::InstalledMaps& pack,
    std::string name,
    std::string key,
    std::vector<std::string> supported_games,
    std::vector<std::string> required_expansions,
    std::string title,
    std::string stem,
    int32_t players,
    std::string size,
    std::string description,
    bool with_map = true
);

/// What removing one installed package did.
struct LibraryRemoval {
    bool removed{}; ///< the folder left the player's folder
    /// Set when the package is in use and nothing was removed.
    std::optional<ui::library::UninstallStep> blocked{};
    /// Set when the folder was not removed, and why.
    std::optional<ui::library::UninstallProblem> problem{};
    /// Folders to delete. The caller deletes them.
    std::vector<std::filesystem::path> discards{};
    std::string detail{}; ///< English, for the log, when nothing was removed
};

/// Removes one installed package, or refuses while it is in use or outside
/// the player's folder for its kind.
///
/// `expected` is what the folder held when the caller decided to remove it.
/// A folder that no longer holds that is not removed. Nothing here asks a
/// question or shows a notice: the caller does.
///
/// @param user_folder the player's folder
/// @param kind the package's kind
/// @param folder the installed folder
/// @param expected what the folder must still hold
/// @param mod_in_use true when this mod is being played
/// @param language_in_use true when this language pack is in use
/// @param timing the waits and hooks of the rename; `expected` is set here
/// @return what it did
[[nodiscard]] LibraryRemoval remove_library_package(
    const std::filesystem::path& user_folder,
    const package_install::PackageKind& kind,
    const std::filesystem::path& folder,
    const package_install::InstalledPackage& expected,
    bool mod_in_use,
    bool language_in_use,
    const package_install::ChangeOptions& timing
);

/// Installs packages waiting in the inbox, then copies installed packages into the Library.
///
/// A mod is resolved for Kingdoms when a Kingdoms row is the one playing, and
/// for Total Annihilation otherwise. A mod whose folder is `played_mod` is
/// marked playing. That folder is remembered for this run of the process and
/// is not written as the Total Annihilation mod folder.
///
/// @param[in,out] inputs the Library's lists; its games say which title is playing
/// @param user_folder the player's folder
/// @param played_mod the mod folder in use; empty when the game itself is in use
/// @param game_folder the game in play, for shaders that need expansions
/// @return the problems of packages that were not installed; empty when every queued file was
[[nodiscard]] std::string fill_library_packages(
    ui::library::Inputs& inputs,
    const std::filesystem::path& user_folder,
    const std::filesystem::path& played_mod,
    const std::filesystem::path& game_folder = {}
);

/// What Play now, Switch off or Uninstall did.
struct LibraryActionResult {
    /// True when the Library should be read again.
    bool reload{false};
    /// What Uninstall did. Empty for Play now and Switch off.
    std::optional<LibraryRemoval> removal{};
};

/// Carries out Play now, Switch off or Uninstall for one Library entry.
///
/// Play now remembers the mod's folder in `played_mod`. Switch off clears it.
/// Uninstall removes the package's folder when its step is ask, and returns
/// the removal, including why it removed nothing. Nothing here asks a
/// question or shows a notice: the caller does. Nothing is written as the
/// Total Annihilation mod folder.
///
/// @param user_folder the player's folder
/// @param[in,out] played_mod the mod folder in use
/// @param action the action
/// @param library the Library the entry was read from
/// @param entry the entry
/// @param remembered the preferences that store the Kingdoms mod folder;
///     null stores nothing. Play now writes the folder, and Switch off and
///     uninstall of that folder clear it. The Total Annihilation key is not written.
/// @return whether the Library should be read again, and what Uninstall did
[[nodiscard]] LibraryActionResult act_on_library_package(
    const std::filesystem::path& user_folder,
    std::filesystem::path& played_mod,
    ui::library::Action action,
    const ui::library::Library& library,
    const ui::library::EntryId& entry,
    oa::platform::preferences::Values* remembered = nullptr
);

} // namespace oa::app::content

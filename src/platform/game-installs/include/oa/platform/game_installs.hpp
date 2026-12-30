// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Folders of a game found where GOG and Steam put them, and where Heroic, Lutris
// or Bottles put them on Linux: the places looked in, the readers of the files
// those programs keep (GOG's goggame info records, Steam's library list and app
// manifests, Heroic's installed list) and the search itself, which reads only
// within fixed bounds. A folder is offered only when it holds the marker files
// of the game's descriptor. Also the places a folder browser starts from: the
// home folder, its Downloads folder and the drives that are mounted.
#pragma once

#include "oa/platform/preferences/identity.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdint.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::platform::game_installs {

/// Total Annihilation's app number on Steam.
inline constexpr uint32_t total_annihilation_steam_app =
    oa::platform::steam_app_number(oa::platform::total_annihilation());
/// The archive every folder of the game in play holds, matched without regard to case.
inline constexpr std::string_view game_archive_name = oa::platform::game_in_play().marker_file;
/// The most bytes of a library or manifest file read.
inline constexpr std::size_t library_file_limit = std::size_t{1} * 1024 * 1024;
/// The most bytes of Heroic's installed list read.
inline constexpr std::size_t heroic_file_limit = std::size_t{4} * 1024 * 1024;
/// How deep a Wine prefix is searched for the game's folder, below drive_c.
inline constexpr uint32_t prefix_search_depth = 4;
/// The most entries listed in one folder while searching a prefix.
inline constexpr std::size_t prefix_entries_limit = 4096;
/// The most folders find_candidates returns.
inline constexpr std::size_t most_candidates = 32;
/// The most library folders taken from one libraryfolders.vdf, and the most install paths
/// taken from one Heroic list.
inline constexpr std::size_t most_library_entries = 256;
/// The most folders looked into below one prefix's drive_c.
inline constexpr std::size_t prefix_folders_limit = 2048;
/// The deepest the key-values and JSON readers follow nested blocks; deeper text is a fault.
inline constexpr std::size_t most_nesting = 64;

/// Where a folder was found.
enum class Source : uint8_t {
    steam,   ///< a Steam library
    heroic,  ///< Heroic's installed list
    lutris,  ///< a Wine prefix under ~/Games
    bottles, ///< a Bottles bottle
    gog,     ///< a GOG library, or the game folder inside a GOG application
};

/// What the search matches a folder against.
///
/// `marker_files` must stay valid for the search. A folder a store records under the game's name,
/// without every marker file, is not offered.
struct InstallDescriptor {
    /// The game's app number on Steam. Zero searches by marker files alone.
    uint32_t steam_app_id{};
    /// The product number in goggame-<id>.info. Empty accepts any product whose folder holds the
    /// marker files.
    std::string_view gog_game_id{};
    /// Files the game folder must hold, matched without regard to case. Every one of them.
    std::span<const std::string_view> marker_files{};
};

/// The product number and the name a goggame info record states.
struct GogRecord {
    std::string game_id{}; ///< the product number; empty when the record states none
    std::string name{};    ///< the name the record gives, which does not by itself offer a folder
};

/// Returns the descriptor of a game record: its store ids and its marker files.
///
/// The marker span is the record's and stays valid while `game` does. A record that names no
/// GOG product accepts a GOG folder when it holds the marker files.
///
/// @param game the record
/// @return the descriptor
[[nodiscard]] inline InstallDescriptor
descriptor_of(const oa::platform::GameIdentity& game) noexcept {
    return InstallDescriptor{
        .steam_app_id = oa::platform::steam_app_number(game),
        .gog_game_id = oa::platform::store_text(game, oa::platform::Store::gog),
        .marker_files = game.marker_files,
    };
}

/// Reads a goggame info record.
///
/// A record that breaks off gives the fields read before the fault. Text that is not a record
/// gives nothing.
///
/// @param text the record's text
/// @return the fields, or nothing when the text is not a record
[[nodiscard]] std::optional<GogRecord> gog_game_record(std::string_view text);

/// A folder holding game_archive_name, and where it was found.
struct Candidate {
    std::filesystem::path folder{}; ///< the folder
    Source source{Source::steam};   ///< where it was found
    bool removable{};               ///< under a removable drive's mount (an SD card)
};

/// The places looked in.
struct SearchRoots {
    std::filesystem::path home{}; ///< the player's home folder
    /// Steam's own folders (native, Debian, Flatpak, Snap, and on macOS and Windows the
    /// installation the system reports).
    std::vector<std::filesystem::path> steam_roots{};
    /// GOG's library folders and application folders.
    std::vector<std::filesystem::path> gog_roots{};
    /// Heroic's config folders (native, Flatpak).
    std::vector<std::filesystem::path> heroic_configs{};
    /// Folders whose children are Wine prefixes (~/Games, Bottles').
    std::vector<std::filesystem::path> prefix_parents{};
    /// Where removable drives mount (/run/media).
    std::vector<std::filesystem::path> removable_mounts{};
    /// Which program keeps the prefixes of each of prefix_parents, by its place there: lutris or
    /// bottles. A parent past the end of this list is Lutris's.
    std::vector<Source> prefix_sources{};
};

/// Returns the usual places under a home folder: ~/.local/share/Steam, ~/.steam/steam,
/// ~/.var/app/com.valvesoftware.Steam/.local/share/Steam, ~/.steam/debian-installation,
/// ~/snap/steam/common/.local/share/Steam; ~/GOG Games; ~/.config/heroic and
/// ~/.var/app/com.heroicgameslauncher.hgl/config/heroic; ~/Games (Lutris), then
/// ~/.local/share/bottles/bottles and ~/.var/app/com.usebottles.bottles/data/bottles/bottles
/// (Bottles); and /run/media. A Steam Deck uses these places, so a library on a card is found
/// when Steam's library list names it.
///
/// @param home the home folder
/// @return the places
[[nodiscard]] SearchRoots search_roots_under(const std::filesystem::path& home);

/// The folders and registry values Windows reports for Steam and GOG.
struct WindowsInstallPlaces {
    std::filesystem::path home{};              ///< the player's home folder
    std::filesystem::path program_files{};     ///< Program Files
    std::filesystem::path program_files_x86{}; ///< Program Files (x86)
    std::filesystem::path system_drive{};      ///< the system drive, such as "C:"
    std::filesystem::path steam_folder{};      ///< Steam's folder from the registry; empty for none
    /// Game folders the GOG registry names.
    std::vector<std::filesystem::path> gog_folders{};
};

/// Returns the places Windows searches, from the folders and registry values given.
///
/// Steam's own folder comes first, then Steam under Program Files. GOG's folder on the system
/// drive and GOG Galaxy's Games folders come before the registry's game folders. A path named
/// twice is kept once. Empty paths are left out.
///
/// @param places the folders and registry values
/// @return the places
[[nodiscard]] SearchRoots windows_search_roots(const WindowsInstallPlaces& places);

/// Returns this machine's places.
///
/// On Linux, search_roots_under($HOME) with XDG_DATA_HOME and XDG_CONFIG_HOME honoured. On macOS,
/// Steam under ~/Library/Application Support and the Applications folders. On Windows,
/// windows_search_roots of the registry and the usual folders. Elsewhere none.
///
/// @return the places; empty without a home folder, and off those systems
[[nodiscard]] SearchRoots default_search_roots();
/// Returns the library folders a Steam libraryfolders.vdf (text key-values) names: each
/// "path" value, unescaped; malformed text gives those read before the fault.
///
/// Older files name each library as the value of a numbered key directly under the top
/// block; those are taken too. At most most_library_entries are returned.
///
/// @param text the file's text
/// @return the folders, in the order named
[[nodiscard]] std::vector<std::filesystem::path> library_folders(std::string_view text);
/// Returns the "installdir" of an appmanifest_<app>.acf whose "appid" is `app`.
///
/// @param text the file's text
/// @param app the app number
/// @return the folder's name under steamapps/common, or none
[[nodiscard]] std::optional<std::string> manifest_install_dir(std::string_view text, uint32_t app);
/// Returns every "install_path" of Heroic's gog_store/installed.json "installed" array.
///
/// At most most_library_entries are returned.
///
/// @param text the file's text
/// @return the folders, in the order listed; malformed text gives those read before the fault
[[nodiscard]] std::vector<std::filesystem::path> heroic_install_paths(std::string_view text);
/// Returns every folder of `game` found from the roots.
///
/// Steam libraries come first, including those named in libraryfolders.vdf. A Steam id
/// selects the folder its manifest names. Without an id, check the games under steamapps/common
/// and each numbered Proton prefix's GOG Games. Every marker file must be present.
/// Then GOG's folders: a folder holding a
/// goggame-<id>.info record of the descriptor's product (any product when the descriptor names
/// none) whose gameId, when the record states one, is that product, and a macOS application
/// wrapper. The record sits in the outer application's Contents/Resources. The application GOG
/// ships keeps a second application under Contents/Resources/game; that inner application's
/// Contents/Resources/drive_c is the drive, and the outer record stands for the game folder
/// inside it. A drive_c link at the inner application's root is not followed. A wrapper that
/// keeps its own Contents/Resources/drive_c is searched the same way. Then Heroic, then Lutris
/// prefixes under ~/Games, then Bottles. Each folder once (by its canonical path), at most
/// most_candidates. Reads only within the bounds above; unreadable places are skipped.
///
/// A folder a store records under the game's name, without every marker file, is not offered.
/// A prefix, and a wrapper's drive, is searched to prefix_search_depth, leaving out drive_c's
/// windows and users folders, every folder named by folder_cannot_hold_game, and every link to
/// a folder, and not below a folder that holds the marker files. A shipped wrapper's
/// Contents/Resources/game is listed once.
///
/// @param roots the places looked in
/// @param game which game, and the files its folder must hold
/// @return the folders found, in that order
[[nodiscard]] std::vector<Candidate>
find_candidates(const SearchRoots& roots, const InstallDescriptor& game);
/// Returns every folder of the game in play found from the roots: find_candidates for
/// descriptor_of(game_in_play()).
///
/// @param roots the places looked in
/// @return the folders found, in that order
[[nodiscard]] std::vector<Candidate> find_candidates(const SearchRoots& roots);
/// Returns words for where a folder was found: "your Steam library", "your Steam library on the
/// SD card", "GOG", "your GOG library on the SD card", "Heroic", "Lutris", "Bottles".
///
/// @param source where it was found
/// @param removable it lies on a removable drive
/// @return the words, untranslated
[[nodiscard]] std::string_view source_words(Source source, bool removable) noexcept;

/// Returns the main menu's words for a folder found on this machine: "Playing Total Annihilation
/// from your Steam library:" and the folder on the next line.
///
/// @param game the game played from the folder; its name is the one shown
/// @param found_from the words for where the folder was found, as source_words gives them
/// @param folder the folder
/// @return the notice's text, UTF-8
[[nodiscard]] std::string found_install_notice(
    const GameIdentity& game, std::string_view found_from, const std::filesystem::path& folder
);

/// Tells whether a folder holds game_archive_name, matched without regard to case, among the
/// first prefix_entries_limit entries it lists.
///
/// @param folder the folder
/// @return true when it holds the archive as a file; false when it does not or cannot be read
[[nodiscard]] bool holds_game_archive(const std::filesystem::path& folder);

/// Tells whether a folder's name is one that cannot hold the game, so a search
/// does not walk into it. ASCII letters are compared regardless of case.
/// Applications, Downloads, Documents, Desktop, a game's own folders and a
/// wrapper whose name ends in .app are not named here.
///
/// @param name the folder's own name, not a path
/// @return true when a search should leave the folder unopened
[[nodiscard]] bool folder_cannot_hold_game(std::string_view name) noexcept;

/// Returns the player's home folder: HOME, or USERPROFILE on Windows.
///
/// @return the folder; empty when the environment names none
[[nodiscard]] std::filesystem::path home_folder();

/// Returns the folders where drives other than the system's appear, for a folder browser: on
/// Linux each folder under /run/media/<user> and /media/<user> (and each folder directly under
/// /run/media that is not a user's); on macOS each volume under /Volumes but the start-up disk;
/// on Windows each drive's root from D: to Z:; elsewhere none. Each is listed once, in name
/// order, at most most_candidates.
///
/// @return the folders
[[nodiscard]] std::vector<std::filesystem::path> drive_folders();

/// Which band of the locator's sidebar a place belongs to. Found installs are added by the
/// screen, not by locator_places.
enum class LocatorGroup : uint8_t {
    places,     ///< Home, Desktop, Documents, Downloads, Applications, and a Deck's cards
    volumes,    ///< disks and other drives
    deck_games, ///< Steam, Heroic, Lutris and Bottles
};

/// One place the locator can open, before it is checked against the disk.
struct LocatorPlace {
    std::filesystem::path folder{};           ///< the folder
    std::string label{};                      ///< "Downloads", "Steam · Proton"
    LocatorGroup group{LocatorGroup::places}; ///< which band
};

/// The folders a machine might offer the locator. An empty path is left out.
struct LocatorFacts {
    std::filesystem::path home{};         ///< the home folder
    std::filesystem::path desktop{};      ///< the desktop
    std::filesystem::path documents{};    ///< documents
    std::filesystem::path downloads{};    ///< downloads
    std::filesystem::path applications{}; ///< Applications, or Program Files
    bool program_files{};                 ///< applications is Program Files
    /// Disks and other drives. On a Steam Deck these are the microSD cards instead, and
    /// `sd_cards` is used.
    std::vector<std::filesystem::path> volumes{};
    /// Removable cards on a Steam Deck.
    std::vector<std::filesystem::path> sd_cards{};
    std::filesystem::path steam{};   ///< a Steam Proton prefix
    std::filesystem::path heroic{};  ///< Heroic's games folder
    std::filesystem::path lutris{};  ///< Lutris's games folder
    std::filesystem::path bottles{}; ///< Bottles' bottles folder
    bool deck{};                     ///< Steam Deck: cards under places, no volumes
};

/// Returns the places a locator shows, in sidebar order, leaving out every empty path.
///
/// Home, Desktop, Documents, Downloads and Applications come first. On a Steam Deck the cards
/// follow them, labelled "microSD card". Elsewhere the volumes follow, each labelled with its
/// last name, or "System" for the root folder. Steam, Heroic, Lutris and Bottles come last.
///
/// @param facts the folders; empty ones are skipped
/// @return the places
[[nodiscard]] std::vector<LocatorPlace> locator_places(const LocatorFacts& facts);

/// Gathers the places that exist on this machine. A path that is not a folder is left empty,
/// so locator_places leaves it out. Nothing is created.
///
/// @param deck this is a Steam Deck, so removable drives are cards and volumes are left out
/// @return the facts
[[nodiscard]] LocatorFacts locator_place_facts(bool deck);

/// Writes a folder the way a player can share it. A folder under `home` is `~` or `~/…`,
/// so a screenshot does not name whose computer it was. Any other folder is written as it is.
///
/// @param home the player's home folder; empty leaves `folder` unchanged
/// @param folder the folder
/// @return the path to show
[[nodiscard]] std::string
path_under_home(const std::filesystem::path& home, const std::filesystem::path& folder);

/// What kind of place a setup source is. A loose folder is not offered.
enum class SetupPlace : uint8_t {
    installation, ///< a folder that is a game installation
    installer,    ///< an installer file
    loose,        ///< a folder of loose files
};

/// The facts the setup ranks a place by. The caller fills them from what the place holds.
struct SetupSource {
    std::string token{};                 ///< the caller's name for this place
    SetupPlace place{SetupPlace::loose}; ///< which kind of place
    int bundle_count{};                  ///< how many built-in bundles it holds
    /// 2 when it holds the base game, 1 when it holds only the demo, 0 otherwise.
    int base_rank{};
    int expansion_count{}; ///< how many of those bundles are expansions
};

/// Tells whether a folder's name is one a player keeps loose files in: Downloads, Desktop or
/// Documents, ASCII letters regardless of case.
///
/// @param name the folder's own name, not its path
/// @return true for those three names
[[nodiscard]] bool drop_folder_name(std::string_view name) noexcept;

/// Tells whether a folder is offered as a game installation.
///
/// The home folder, a drop folder, a folder with no game archive, and a folder that also holds
/// an installer file are not. The installer files are listed on their own.
///
/// @param folder_name the folder's own name
/// @param holds_archive it holds the game's archive
/// @param holds_installer_file it holds an installer file
/// @param home_itself it is the home folder
/// @return true when the folder itself is a row
[[nodiscard]] bool offer_as_installation(
    std::string_view folder_name, bool holds_archive, bool holds_installer_file, bool home_itself
) noexcept;

/// What a folder contributes to the setup's list.
struct SetupFolderOffer {
    bool folder_offered{};                           ///< the folder itself is an installation
    std::vector<std::filesystem::path> installers{}; ///< installer files directly inside it
};

/// Lists the installer files directly in a folder, and whether the folder itself is an
/// installation. `is_installer` says which regular files are installers; null treats none as
/// one. At most prefix_entries_limit entries are read. Subfolders are not opened.
///
/// @param folder the folder
/// @param is_installer which files are installers; null when the caller has none
/// @param context passed to `is_installer`
/// @return the offer; a folder that cannot be read offers nothing
[[nodiscard]] SetupFolderOffer offer_from_folder(
    const std::filesystem::path& folder,
    bool (*is_installer)(const std::filesystem::path& file, uint64_t size, void* context),
    void* context
);

/// Drops loose places and orders the rest. More bundles come first, then a higher base rank,
/// then more expansions, then an installer or an installation ahead of a loose place. Equal
/// places keep the order they were given. The first place is the one to preselect.
///
/// @param found the places, loose ones included
/// @return the places to list, fullest first
[[nodiscard]] std::vector<SetupSource> rank_setup_sources(std::vector<SetupSource> found);

} // namespace oa::platform::game_installs

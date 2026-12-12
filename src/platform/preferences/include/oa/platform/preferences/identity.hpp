// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One record per game: the names, store ids, files, archive groups, parts,
// preferences and language words that say which game a shared engine is
// playing. Total Annihilation fills total_annihilation() with the values the
// engine already uses. Another game fills its own record, including its own
// hashed installers. The application is still Open Annihilation: a game's
// user_subfolder is empty when that game's files stay in the application
// folder players already have.
#pragma once

#include <cstddef>
#include <filesystem>
#include <stdint.h>
#include <span>
#include <string_view>
#include <vector>

namespace oa::platform {

/// A file the game is recognised by, with its size and SHA-256.
struct HashedFile {
    /// The published file name. Empty when any name of that size and hash matches.
    std::string_view file_name{};
    /// Size in bytes.
    uint64_t size_bytes{};
    /// SHA-256 as 64 hexadecimal characters.
    std::string_view sha256_hex{};
};

/// Which published installer a hashed file is.
enum class InstallerRole : uint8_t {
    windows_pack,  ///< the Windows installer of the Commander Pack
    macos_pack,    ///< the macOS installer package
    older_mac_pack ///< the disk image for older Macs
};

/// One hashed installer of a game.
struct HashedInstaller {
    HashedFile file{};                               ///< its name, size and SHA-256
    InstallerRole role{InstallerRole::windows_pack}; ///< which installer
};

/// The archive groups a folder is scanned in.
struct ArchivePlan {
    /// File name of the revision archive, matched without case.
    std::string_view revision_archive{};
    /// Pattern of the group mounted after the revision archive.
    std::string_view ccx_pattern{};
    /// Pattern of the group mounted after the ccx group.
    std::string_view ufo_pattern{};
    /// Pattern of the main group, of which at most hpi_limit mount.
    std::string_view hpi_pattern{};
    /// Most archives of the hpi group mounted.
    int hpi_limit{};
    /// Pattern of the archives mounted from each removable root.
    std::string_view disc_pattern{};
};

/// A file every installation of the game provides.
struct RequiredFile {
    /// The data directory it lies in. Empty when `name` is the whole path.
    std::string_view directory{};
    /// The file's name, or its path when `directory` is empty.
    std::string_view name{};
};

/// The words one language is known by.
struct LanguageWords {
    /// Its BCP-47 tag: "en", "zh-Hans".
    std::string_view tag{};
    /// Its name in itself, in UTF-8.
    std::string_view endonym{};
    /// Its name in English.
    std::string_view english_name{};
    /// The word the game's data knows the language by.
    std::string_view game_name{};
};

/// Everything that says which game the shared engine is playing.
struct GameIdentity {
    /// Short id, also the managed copy's folder under Games.
    std::string_view id{};
    /// The game's name, and the folder a player copies it into.
    std::string_view name{};
    /// The game's app number on Steam. Zero when it has none.
    uint32_t steam_app_id{};
    /// The archive every folder of the game holds, matched without case.
    std::string_view marker_file{};
    /// Files every installation provides.
    std::span<const RequiredFile> required_files{};
    /// How a folder of the game is scanned.
    ArchivePlan archives{};
    /// The game's own archives, the marker first.
    std::span<const std::string_view> game_archives{};
    /// The update archive's file name.
    std::string_view update_archive{};
    /// The Core Contingency expansion's archives.
    std::span<const std::string_view> core_contingency{};
    /// The Battle Tactics expansion's .ccx archives.
    std::span<const std::string_view> battle_tactics{};
    /// The start of the Battle Tactics mission archives.
    std::string_view tactics_prefix{};
    /// The last Battle Tactics mission archive's number, as a digit.
    char tactics_last_digit{};
    /// Extensions an extra unit or map pack comes in.
    std::span<const std::string_view> extra_extensions{};
    /// Archive extensions taken at a folder's top, besides the update archive.
    std::span<const std::string_view> archive_extensions{};
    /// The folder the game's music lies in.
    std::string_view music_folder{};
    /// Extensions a music track is read from.
    std::span<const std::string_view> music_extensions{};
    /// The folder the movies lie in.
    std::string_view movies_folder{};
    /// The movies' extension.
    std::string_view movie_extension{};
    /// The settings file the game and its libraries read.
    std::string_view settings_file{};
    /// The settings section of the game's own values.
    std::string_view settings_section{};
    /// The settings section of a skirmish.
    std::string_view settings_skirmish_section{};
    /// Languages the game's data knows, then languages a pack is known for.
    std::span<const LanguageWords> languages{};
    /// The demo's bundle id.
    std::string_view demo_bundle_id{};
    /// The game's hashed installers. Another game's record holds its own.
    std::span<const HashedInstaller> installers{};
    /// The demo installer, recognised by size and SHA-256, whatever its name.
    HashedFile demo_installer{};
    /// The archive the demo installer unpacks.
    HashedFile demo_archive{};
    /// The application's name, shared by every game.
    std::string_view application_name{};
    /// The player's folder name inside Documents.
    std::string_view user_folder_name{};
    /// Documents and the player's folder, as one relative path.
    std::string_view documents_user_folder{};
    /// A folder under the player's folder for this game. Empty keeps the
    /// files where they already are.
    std::string_view user_subfolder{};
    /// The prefix of this game's preference keys.
    std::string_view preference_namespace{};
    /// The preference that remembers the game folder.
    std::string_view install_folder_preference{};
    /// The preference that moves the player's folder.
    std::string_view user_folder_preference{};
    /// The preferences file's name.
    std::string_view preferences_file_name{};
    /// The engine's folder in Application Support.
    std::string_view apple_support_folder{};
    /// The name earlier versions gave that folder.
    std::string_view earlier_apple_support_folder{};
    /// The publisher folder under Local AppData on Windows.
    std::string_view windows_publisher_folder{};
    /// The folder of saved games inside the player's folder.
    std::string_view saves_folder{};
    /// The folder of managed copies inside the player's folder.
    std::string_view managed_games_folder{};
    /// The extension of a saved game, matched without case.
    std::string_view saved_game_extension{};
    /// "A folder that holds the marker, or a Commander Pack or the demo installer."
    std::string_view folder_holds_marker_or_installer{};
    /// "Choose the folder that holds the marker."
    std::string_view choose_folder_holding_marker{};
    /// "Choose the game's folder that holds the marker, or the demo installer."
    std::string_view choose_game_folder_or_demo{};
    /// "Pick the folder that holds the marker: {places}. …"
    std::string_view pick_folder_holding_marker{};
    /// "The folder that holds the marker: {places}."
    std::string_view the_folder_holding_marker{};
    /// "The folder may be missing the marker."
    std::string_view folder_may_be_missing_marker{};
    /// "{problem} The folder may be missing the marker."
    std::string_view problem_folder_may_be_missing_marker{};
    /// The note that says how large the game folder is.
    std::string_view game_folder_size_note{};
};

/// Returns Total Annihilation's record.
///
/// The values are the ones the engine already uses for that game. The
/// player's folder is the application's folder, with no game subfolder.
///
/// @return the record, valid for the process
[[nodiscard]] constexpr const GameIdentity& total_annihilation() noexcept;

/// A player's preferences, saved games and imported files, as an installed
/// release left them.
struct InstalledRelease {
    /// The preferences file. Empty when none of the usual places holds one.
    std::filesystem::path preferences_file{};
    /// The player's folder. The default is Documents and the game's user folder
    /// under `home`, unless the preferences name another absolute folder.
    std::filesystem::path user_folder{};
    /// Saved games found in the player's Saves folder.
    std::vector<std::filesystem::path> saves{};
    /// Imported game files: the marker in the remembered game folder, and the
    /// files of a managed copy under the player's Games folder.
    std::vector<std::filesystem::path> imported_files{};
};

/// Finds a player's preferences, saved games and imported files under `home`.
///
/// Looks for the preferences file where a release leaves it (Application
/// Support, the earlier Application Support name, Local AppData, and
/// `.config`), reads the remembered game folder and player folder from it,
/// and lists saved games and imported files where they already stand. Creates,
/// renames and removes nothing. Throws std::runtime_error when a preferences
/// file is present but cannot be read.
///
/// @param home a home folder, or a copy of one
/// @param game the game whose names to look for
/// @return the files found; a missing kind is empty
[[nodiscard]] InstalledRelease find_installed_release(
    const std::filesystem::path& home, const GameIdentity& game = total_annihilation()
);

namespace identity_detail {

inline constexpr RequiredFile k_required_files[]{
    {"guis", "mainmenu.gui"},
    {"", "palettes/palette.pal"},
    {"gamedata", "sidedata.tdf"},
    {"gamedata", "sound.tdf"},
};

inline constexpr std::string_view k_game_archives[]{
    "totala1.hpi", "totala2.hpi", "totala3.hpi", "totala4.hpi", "worlds.hpi"
};
inline constexpr std::string_view k_core_contingency[]{"ccdata.ccx", "ccmaps.ccx", "ccmiss.ccx"};
inline constexpr std::string_view k_battle_tactics[]{"btdata.ccx", "btmaps.ccx"};
inline constexpr std::string_view k_extra_extensions[]{".ufo", ".ccx", ".hpi", ".gp3"};
inline constexpr std::string_view k_archive_extensions[]{".hpi", ".ufo", ".ccx"};
inline constexpr std::string_view k_music_extensions[]{".mp3", ".ogg", ".wav", ".flac"};

inline constexpr LanguageWords k_languages[]{
    {"en", "English", "English", "English"},
    {"de", "Deutsch", "German", "German"},
    {"es",
     "Espa\xC3\xB1"
     "ol",
     "Spanish",
     "Spanish"},
    {"fr",
     "Fran\xC3\xA7"
     "ais",
     "French",
     "French"},
    {"it", "Italiano", "Italian", "Italian"},
    {"zh-Hans",
     "\347\256\200\344\275\223\344\270\255\346\226\207",
     "Chinese (Simplified)",
     "Chinese"},
};

inline constexpr HashedInstaller k_installers[]{
    {HashedFile{
         "setup_total_annihilation_commander_pack_3.1_(22139).exe",
         1093885504,
         "6cff1971d413049e7712e11142ac6cfb73dc98c4faa7d34667a2f45234295b43",
     },
     InstallerRole::windows_pack},
    {HashedFile{
         "total_annihilation__commander_pack_en_1_3_15733.pkg",
         2559350261,
         "e7c20739768a7e8195020ba60b1a812ffa62598b42b9c651090beabe523d9bcc",
     },
     InstallerRole::macos_pack},
    {HashedFile{
         "total_annihilation_commander_pack_2.0.0.10.dmg",
         1144736288,
         "a7c401f8df653f6718a3df97ee6e745edf09135ebefc3df885f84241c3593771",
     },
     InstallerRole::older_mac_pack},
};

inline constexpr GameIdentity k_total_annihilation{
    .id = "totala",
    .name = "Total Annihilation",
    .steam_app_id = 298030,
    .marker_file = k_game_archives[0],
    .required_files = k_required_files,
    .archives =
        ArchivePlan{
            .revision_archive = "rev31.GP3",
            .ccx_pattern = "*.CCX",
            .ufo_pattern = "*.UFO",
            .hpi_pattern = "*.HPI",
            .hpi_limit = 10,
            .disc_pattern = "*.hpi",
        },
    .game_archives = k_game_archives,
    .update_archive = "rev31.gp3",
    .core_contingency = k_core_contingency,
    .battle_tactics = k_battle_tactics,
    .tactics_prefix = "tactics",
    .tactics_last_digit = '8',
    .extra_extensions = k_extra_extensions,
    .archive_extensions = k_archive_extensions,
    .music_folder = "music",
    .music_extensions = k_music_extensions,
    .movies_folder = "data",
    .movie_extension = ".zrb",
    .settings_file = "totala.ini",
    .settings_section = "Total Annihilation",
    .settings_skirmish_section = "Total Annihilation\\Skirmish",
    .languages = k_languages,
    .demo_bundle_id = "totala-demo",
    .installers = k_installers,
    .demo_installer =
        HashedFile{
            "",
            21540864,
            "5e41cf05226c274b4ac9e4398f74f6b321506bd7a4317ee1744ff7aceba34c49",
        },
    .demo_archive =
        HashedFile{
            "TADemo.hpi",
            20474804,
            "fd53a2637ecf8fb5ca6d2c02a34b4ef783a4441f8be070137276afc4d5627e1e",
        },
    .application_name = "Open Annihilation",
    .user_folder_name = "Open Annihilation",
    .documents_user_folder = "Documents/Open Annihilation",
    .user_subfolder = "",
    .preference_namespace = "open-annihilation",
    .install_folder_preference = "open-annihilation.game-directory",
    .user_folder_preference = "open-annihilation.user-folder",
    .preferences_file_name = "preferences.conf",
    .apple_support_folder = "net.coreprime.open-annihilation",
    .earlier_apple_support_folder = "com.coreprime.open-annihilation",
    .windows_publisher_folder = "CorePrime",
    .saves_folder = "Saves",
    .managed_games_folder = "Games",
    .saved_game_extension = ".SAV",
    .folder_holds_marker_or_installer =
        "A folder that holds totala1.hpi, or a Commander Pack or the 1997 demo installer.",
    .choose_folder_holding_marker = "Choose the folder that holds totala1.hpi.",
    .choose_game_folder_or_demo =
        "Choose the Total Annihilation folder that holds totala1.hpi, or the folder that holds "
        "the installer of the Total Annihilation demo (1997).",
    .pick_folder_holding_marker =
        "Pick the folder that holds totala1.hpi: {places}. It is checked, then copied in.",
    .the_folder_holding_marker = "The folder that holds totala1.hpi: {places}.",
    .folder_may_be_missing_marker = "The folder may be missing totala1.hpi.",
    .problem_folder_may_be_missing_marker = "{problem} The folder may be missing totala1.hpi.",
    .game_folder_size_note =
        "You need the folder of an installed copy of Total Annihilation, the one that holds "
        "totala1.hpi: about 1.1 GB with both expansions and the music. Installers of the full "
        "game are Windows programs and cannot be used here; install the game on a computer and "
        "bring its folder.",
};

} // namespace identity_detail

/// Returns Total Annihilation's record.
///
/// The values are the ones the engine already uses for that game. The
/// player's folder is the application's folder, with no game subfolder.
///
/// @return the record, valid for the process
constexpr const GameIdentity& total_annihilation() noexcept {
    return identity_detail::k_total_annihilation;
}

/// The marker archive's file name as a null-terminated string.
///
/// The name is a string literal, so the pointer stays valid for the process
/// and ends in a zero byte.
///
/// @return the file name
[[nodiscard]] constexpr const char* marker_file_c_str() noexcept {
    return identity_detail::k_game_archives[0].data();
}

} // namespace oa::platform

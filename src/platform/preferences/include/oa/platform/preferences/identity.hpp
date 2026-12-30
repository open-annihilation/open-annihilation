// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Two records. application() is this program: its name, its bundle id, the
// preferences file and the player's folder. A game record is one game the
// program can play: its name, its store ids, the files and archives a folder
// of it holds, its expansions and the words the screens say. Total
// Annihilation fills total_annihilation(). game_in_play() is the game the
// program is playing, which is Total Annihilation today. Another game fills
// its own record and does not take the application's folder.
//
// known_games() is the one list of the games. GameId is a game's place in it,
// and every other table of the games is indexed by GameId.
#pragma once

#include <stdint.h>
#include <array>
#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>

namespace oa::platform {

/// A game, by its place in known_games().
enum class GameId : uint8_t {
    totala,   ///< Total Annihilation
    kingdoms, ///< Total Annihilation: Kingdoms
};

/// A file the game is recognised by, with its size and SHA-256.
struct HashedFile {
    /// The published file name. Empty when any name of that size and hash matches.
    std::string_view file_name{};
    /// Size in bytes.
    uint64_t size_bytes{};
    /// SHA-256 as 64 hexadecimal characters.
    std::string_view sha256_hex{};
};

/// One hashed installer of a game. `role` is the installer's name in the record,
/// such as "windows_pack", compared exactly.
struct HashedInstaller {
    HashedFile file{};       ///< its name, size and SHA-256
    std::string_view role{}; ///< which installer
};

/// A store that sells a game.
enum class Store : uint8_t {
    steam, ///< Steam
    gog,   ///< GOG
};

/// One product id at one store. The id is the text the store writes.
struct StoreId {
    Store store{Store::steam}; ///< which store
    std::string_view id{};     ///< the product id, as the store writes it
};

/// The kind of archive a folder is scanned for.
enum class ArchiveKind : uint8_t {
    hpi,         ///< an .hpi archive
    ccx,         ///< a .ccx archive
    ufo,         ///< a .ufo archive
    gp3,         ///< a .gp3 archive
    map_package, ///< a package of maps
};

/// What an archive entry is for. A role is a name, not a position in the list.
enum class ArchiveRole : uint8_t {
    marker,   ///< the archive every folder of the game holds
    base,     ///< one of the game's own archives
    campaign, ///< the campaign disc
    update,   ///< the update archive
    revision, ///< the revision archive discovery mounts first
    scan_ccx, ///< the pattern of the ccx group
    scan_ufo, ///< the pattern of the ufo group
    scan_hpi, ///< the pattern of the main group, of which at most `limit` mount
    disc,     ///< the pattern mounted from each removable root
    expansion ///< an expansion's archive named on the game, rather than on the expansion
};

/// One archive a game's folder is known by: a file name or a pattern, its kind and its role.
struct ArchiveEntry {
    /// The file name, or the pattern when `pattern` is set.
    std::string_view name{};
    ArchiveKind kind{ArchiveKind::hpi};  ///< what kind of archive
    ArchiveRole role{ArchiveRole::base}; ///< what the entry is for
    /// True when `name` is a pattern. False when it is one file's name.
    bool pattern{false};
    /// The most archives of this entry that mount. Zero means the scan's own limit.
    int limit{0};
};

/// One expansion of a game: its name, the files a folder of it holds, and its store ids.
struct Expansion {
    std::string_view id{};   ///< the expansion's bundle id
    std::string_view name{}; ///< the name a player reads
    /// Files a folder of the expansion holds, matched without case.
    std::span<const std::string_view> marker_files{};
    /// The expansion's own archives, by file name.
    std::span<const std::string_view> archives{};
    /// Product ids of the expansion, one per store.
    std::span<const StoreId> store_ids{};
    /// The start of a numbered mission-archive series. Empty when it has none.
    std::string_view mission_prefix{};
    /// The last mission archive's number, as a digit. Unused when `mission_prefix` is empty.
    char mission_last_digit{};
    /// The extension of a mission archive, including the dot.
    std::string_view mission_extension{};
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

/// The scan groups and the archive list a content planner reads from a game record.
///
/// A group the record does not name stays empty. Nothing is filled in from another game.
struct ContentPlan {
    /// File name of the revision archive. Empty when the record names none.
    std::string_view revision_archive{};
    /// Pattern of the ccx group. Empty when the record names none.
    std::string_view ccx_pattern{};
    /// Pattern of the ufo group. Empty when the record names none.
    std::string_view ufo_pattern{};
    /// Pattern of the main group. Empty when the record names none.
    std::string_view hpi_pattern{};
    /// Most archives of the main group mounted. Zero when that group is absent.
    int hpi_limit{};
    /// Pattern of the archives mounted from each removable root. Empty when absent.
    std::string_view disc_pattern{};
    /// The game's archive list, in the record's order.
    std::span<const ArchiveEntry> archives{};
    /// The game's expansions.
    std::span<const Expansion> expansions{};
};

/// This program, apart from any game it plays.
struct ApplicationIdentity {
    /// The program's name.
    std::string_view name{};
    /// The program's bundle id, and its folder in Application Support.
    std::string_view bundle_id{};
    /// The bundle id earlier versions gave that folder.
    std::string_view earlier_bundle_id{};
    /// The preferences file's name.
    std::string_view preferences_file{};
    /// The player's folder name inside Documents.
    std::string_view user_folder{};
    /// The XDG config folder and the XDG data folder.
    std::string_view xdg_folder{};
    /// The publisher folder under Local AppData on Windows.
    std::string_view windows_publisher{};
    /// The preference that moves the player's folder.
    std::string_view user_folder_preference{};
    /// The folder of saved games inside the player's folder.
    std::string_view saves_folder{};
    /// The folder of managed copies inside the player's folder.
    std::string_view managed_games_folder{};
    /// The extension of a saved game, matched without case.
    std::string_view saved_game_extension{};
};

/// How Core Prime's replay service lists a game's recordings.
///
/// The service began with one list, which names no game and holds .oademo files.
/// A list that names its game holds that game's own recordings, sent unchanged.
struct RecordingList {
    /// The game's name in a request and in an answer. Empty for the list that names none.
    std::string_view name{};
    /// The recording's name in an entry, and its ending without the dot.
    std::string_view file{"oademo"};
    /// The address recordings are downloaded from.
    std::string_view downloads{"http://downloads.coreprime.net/api/v1"};
    /// What the player reads while the service does not offer the list.
    std::string_view not_offered{};

    /// Tells a list of a game's own recordings from the first one.
    ///
    /// @return true when the list names its game
    [[nodiscard]] constexpr bool named() const noexcept { return !name.empty(); }
};

/// Everything that says which game a shared engine is playing.
///
/// A field here is the one place the engine reads that value. The application's
/// folder and the preferences file's name belong to application(), not here.
/// The settings file's name belongs to the generated mod profile.
struct GameIdentity {
    /// The id a bundle and a save use, such as "totala".
    std::string_view id{};
    /// The game's name, and the folder a player copies it into.
    std::string_view name{};
    /// The id a mod profile's requires.base writes.
    std::string_view profile_id{};
    /// The name a mod profile shows for that id.
    std::string_view profile_name{};
    /// The letters a chooser shows for the full game.
    std::string_view letters{};
    /// The archive every folder of the game holds, matched without case.
    std::string_view marker_file{};
    /// Those marker files. The span addresses this record and stays valid with it.
    std::span<const std::string_view> marker_files{};
    /// Files every installation provides.
    std::span<const RequiredFile> required_files{};
    /// How a folder of the game is scanned, and the game's own archives.
    std::span<const ArchiveEntry> archives{};
    /// The game's expansions.
    std::span<const Expansion> expansions{};
    /// Product ids, one per store the record names.
    std::span<const StoreId> store_ids{};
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
    /// The settings section of the game's own values.
    std::string_view settings_section{};
    /// The settings section of a skirmish.
    std::string_view settings_skirmish_section{};
    /// Languages the game's data knows, then languages a pack is known for.
    std::span<const LanguageWords> languages{};
    /// The demo's bundle id, and the folder of its managed copy under Games.
    std::string_view demo_bundle_id{};
    /// The demo's name.
    std::string_view demo_name{};
    /// The letters a chooser shows for the demo.
    std::string_view demo_letters{};
    /// The demo's title on the Library's Games.
    std::string_view demo_title{};
    /// The question asked before this game starts in place of the other one.
    std::string_view switch_title{};
    /// What that question says happens to the other game and to this one.
    std::string_view switch_lead{};
    /// The built-in computer player has levels the player chooses from.
    bool built_in_brain_levels{true};
    /// The Library's details page shows a package's badge beside its status.
    bool badge_beside_status{false};
    /// How Core Prime lists the game's recordings.
    RecordingList recordings{};
    /// The game's hashed installers. Another game's record holds its own.
    std::span<const HashedInstaller> installers{};
    /// The demo installer, recognised by size and SHA-256, whatever its name.
    HashedFile demo_installer{};
    /// The archive the demo installer unpacks.
    HashedFile demo_archive{};
    /// The prefix of this game's preference keys. Empty when the game has none yet.
    std::string_view preference_namespace{};
    /// The preference that remembers the game folder. Stored whole, so an existing key
    /// stays the key players already have.
    std::string_view install_folder_preference{};
    /// The preference that remembers the folder of the mod this game is played with.
    std::string_view mod_folder_preference{};
    /// The preference that records a first-run setup finished in this game.
    std::string_view first_run_preference{};
    /// The game keeps a log of its own in the folder a start names for it.
    bool keeps_own_log{false};
    /// The folder of this game's own files inside the player's folder. Empty for a game
    /// that keeps them in the player's folder itself.
    std::string_view files_folder{};
    /// The settings key that keeps hack overrides when no mod is selected.
    std::string_view hack_overrides_key{};
    /// "A folder that holds the marker, or a Commander Pack or the demo installer."
    std::string_view folder_holds_marker_or_installer{};
    /// "Choose the game's folder", the title of the system's folder dialog. It names no file.
    std::string_view choose_game_folder{};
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

/// Returns this program's record.
///
/// The player's folder, the preferences file and the saved-game names are the
/// application's, the same ones for every game.
///
/// @return the record, valid for the process
[[nodiscard]] constexpr const ApplicationIdentity& application() noexcept;

/// Returns Total Annihilation's record.
///
/// The values are the ones the engine already uses for that game.
///
/// @return the record, valid for the process
[[nodiscard]] constexpr const GameIdentity& total_annihilation() noexcept;

/// Returns Total Annihilation: Kingdoms' record.
///
/// @return the record, valid for the process
[[nodiscard]] constexpr const GameIdentity& kingdoms() noexcept;

/// Returns the game the program is playing.
///
/// Today that is Total Annihilation.
///
/// @return the record, valid for the process
[[nodiscard]] constexpr const GameIdentity& game_in_play() noexcept;

/// Returns the games the program knows, Total Annihilation first.
///
/// @return the records; each pointer stays valid for the process
[[nodiscard]] constexpr std::span<const GameIdentity* const> known_games() noexcept;

/// Returns the game that a file, a package or a setting means when it names none.
///
/// Those formats began with one game. A game added later is always named. The order of
/// known_games() does not choose it.
///
/// @return Total Annihilation's record, valid for the process
[[nodiscard]] constexpr const GameIdentity& first_game() noexcept;

/// Returns a game's record.
///
/// @param game the game
/// @return its record in known_games(), valid for the process
[[nodiscard]] constexpr const GameIdentity& game_identity(GameId game) noexcept;

/// Finds a game by its id, its demo's id or its profile id.
///
/// An expansion's id is not a game. An empty id matches nothing.
///
/// @param id the id
/// @return the game, or null when the id is not one
[[nodiscard]] constexpr const GameIdentity* find_game(std::string_view id) noexcept;

/// Returns the product id `game` names at `store`.
///
/// @param game the record
/// @param store which store
/// @return the id, or empty when the record names none
[[nodiscard]] constexpr std::string_view store_text(const GameIdentity& game, Store store) noexcept;

/// Returns the game's Steam app number.
///
/// The number is the steam id read as a decimal. A missing id, a non-digit
/// and a number that does not fit in 32 bits are zero.
///
/// @param game the record
/// @return the app number, or zero
[[nodiscard]] constexpr uint32_t steam_app_number(const GameIdentity& game) noexcept;

/// Returns the first archive of `role`.
///
/// @param game the record
/// @param role which entry
/// @return its name, or empty when the record has none
[[nodiscard]] constexpr std::string_view
archive_name(const GameIdentity& game, ArchiveRole role) noexcept;

/// Returns the expansion that names a mission-archive series.
///
/// @param game the record
/// @return that expansion, or null when none does
[[nodiscard]] constexpr const Expansion* mission_expansion(const GameIdentity& game) noexcept;

/// Returns the installer of `role`.
///
/// @param game the record
/// @param role the role, compared exactly
/// @return the installer, or null
[[nodiscard]] constexpr const HashedInstaller*
installer_with_role(const GameIdentity& game, std::string_view role) noexcept;

/// Returns the scan groups and archive list `game` names.
///
/// A group the record does not name stays empty.
///
/// @param game the record
/// @return the plan
[[nodiscard]] constexpr ContentPlan plan_content(const GameIdentity& game) noexcept;

/// The marker archive's file name as a null-terminated string.
///
/// The name is a string literal of the game in play, so the pointer stays
/// valid for the process and ends in a zero byte.
///
/// @return the file name
[[nodiscard]] constexpr const char* marker_file_c_str() noexcept;

namespace identity_detail {

inline constexpr RequiredFile k_required_files[]{
    {"guis", "mainmenu.gui"},
    {"", "palettes/palette.pal"},
    {"gamedata", "sidedata.tdf"},
    {"gamedata", "sound.tdf"},
};

inline constexpr std::string_view k_marker_files[]{"totala1.hpi"};
inline constexpr std::string_view k_core_archives[]{"ccdata.ccx", "ccmaps.ccx", "ccmiss.ccx"};
inline constexpr std::string_view k_tactics_archives[]{"btdata.ccx", "btmaps.ccx"};
inline constexpr std::string_view k_extra_extensions[]{".ufo", ".ccx", ".hpi", ".gp3"};
inline constexpr std::string_view k_archive_extensions[]{".hpi", ".ufo", ".ccx"};
inline constexpr std::string_view k_music_extensions[]{".mp3", ".ogg", ".wav", ".flac"};

inline constexpr StoreId k_ta_stores[]{{Store::steam, "298030"}};

inline constexpr ArchiveEntry k_ta_archives[]{
    {"rev31.GP3", ArchiveKind::gp3, ArchiveRole::revision, false, 0},
    {"*.CCX", ArchiveKind::ccx, ArchiveRole::scan_ccx, true, 0},
    {"*.UFO", ArchiveKind::ufo, ArchiveRole::scan_ufo, true, 0},
    {"*.HPI", ArchiveKind::hpi, ArchiveRole::scan_hpi, true, 10},
    {"*.hpi", ArchiveKind::hpi, ArchiveRole::disc, true, 0},
    {k_marker_files[0], ArchiveKind::hpi, ArchiveRole::marker, false, 0},
    {"totala2.hpi", ArchiveKind::hpi, ArchiveRole::campaign, false, 0},
    {"totala3.hpi", ArchiveKind::hpi, ArchiveRole::base, false, 0},
    {"totala4.hpi", ArchiveKind::hpi, ArchiveRole::base, false, 0},
    {"worlds.hpi", ArchiveKind::hpi, ArchiveRole::base, false, 0},
    {"rev31.gp3", ArchiveKind::gp3, ArchiveRole::update, false, 0},
};

inline constexpr Expansion k_ta_expansions[]{
    {
        .id = "core-contingency",
        .name = "Core Contingency",
        .archives = k_core_archives,
    },
    {
        .id = "battle-tactics",
        .name = "Battle Tactics",
        .archives = k_tactics_archives,
        .mission_prefix = "tactics",
        .mission_last_digit = '8',
        .mission_extension = ".hpi",
    },
};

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
     "windows_pack"},
    {HashedFile{
         "total_annihilation__commander_pack_en_1_3_15733.pkg",
         2559350261,
         "e7c20739768a7e8195020ba60b1a812ffa62598b42b9c651090beabe523d9bcc",
     },
     "macos_pack"},
    {HashedFile{
         "total_annihilation_commander_pack_2.0.0.10.dmg",
         1144736288,
         "a7c401f8df653f6718a3df97ee6e745edf09135ebefc3df885f84241c3593771",
     },
     "older_mac_pack"},
};

/// Total Annihilation's record: the names, files and preferences the engine uses.
inline constexpr GameIdentity k_total_annihilation{
    .id = "totala",
    .name = "Total Annihilation",
    .profile_id = "ta-3.1c",
    .profile_name = "Total Annihilation",
    .letters = "TA",
    .marker_file = k_marker_files[0],
    .marker_files = k_marker_files,
    .required_files = k_required_files,
    .archives = k_ta_archives,
    .expansions = k_ta_expansions,
    .store_ids = k_ta_stores,
    .extra_extensions = k_extra_extensions,
    .archive_extensions = k_archive_extensions,
    .music_folder = "music",
    .music_extensions = k_music_extensions,
    .movies_folder = "data",
    .movie_extension = ".zrb",
    .settings_section = "Total Annihilation",
    .settings_skirmish_section = "Total Annihilation\\Skirmish",
    .languages = k_languages,
    .demo_bundle_id = "totala-demo",
    .demo_name = "Total Annihilation demo",
    .demo_letters = "DEMO",
    .demo_title = "Total Annihilation Demo",
    .switch_title = "Switch to Total Annihilation?",
    .switch_lead =
        "Kingdoms closes. Total Annihilation starts at its main menu. Each game keeps its own "
        "settings, saved games and recordings.",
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
    .preference_namespace = "open-annihilation",
    .install_folder_preference = "open-annihilation.game-directory",
    .mod_folder_preference = "open-annihilation.mod-directory",
    .first_run_preference = "open-annihilation.first-run",
    .keeps_own_log = true,
    .hack_overrides_key = "open-annihilation.hack-overrides.ta-3.1c",
    .folder_holds_marker_or_installer =
        "A folder that holds totala1.hpi, or a Commander Pack or the 1997 demo installer.",
    .choose_game_folder = "Choose the Total Annihilation folder",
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

inline constexpr Expansion k_kingdoms_expansions[]{
    {
        .id = "iron-plague",
        .name = "Iron Plague",
    },
};

/// Kingdoms' record. The ids and names are the ones the content table already uses.
/// The record names no archive or store id.
inline constexpr GameIdentity k_kingdoms{
    .id = "kingdoms",
    .name = "Total Annihilation: Kingdoms",
    .profile_id = "tak-30bb",
    .profile_name = "Kingdoms",
    .letters = "TAK",
    .expansions = k_kingdoms_expansions,
    .demo_bundle_id = "kingdoms-demo",
    .demo_name = "Total Annihilation: Kingdoms demo",
    .demo_letters = "DEMO",
    .demo_title = "Total Annihilation: Kingdoms Demo",
    .switch_title = "Switch to Total Annihilation: Kingdoms?",
    .switch_lead =
        "Total Annihilation closes. Total Annihilation: Kingdoms starts at its main menu. Each "
        "game keeps its own settings, saved games and recordings.",
    .built_in_brain_levels = false,
    .badge_beside_status = true,
    .recordings =
        {
            .name = "kingdoms",
            .file = "tkd",
            .downloads = "https://downloads.coreprime.net/api/v1",
            .not_offered = "Core Prime does not offer Kingdoms replays yet.",
        },
    .demo_installer =
        HashedFile{
            "",
            45315072,
            "45dbab72cc9c8d11e4159782218082ef4cb0212b68c9a00a0c9579ca583b1ec2",
        },
    .demo_archive =
        HashedFile{
            "demo.hpi",
            30058928,
            "8359b445eaa32bc4565a5885be7f458bbee7c3b6ead3a425d72b91d9d2bf2766",
        },
    .install_folder_preference = "open-annihilation.kingdoms.game-directory",
    .mod_folder_preference = "open-annihilation.kingdoms.mod-directory",
    .first_run_preference = "open-annihilation.kingdoms.first-run",
    .files_folder = "Kingdoms",
    .hack_overrides_key = "open-annihilation.hack-overrides.tak-30bb",
};

inline constexpr ApplicationIdentity k_application{
    .name = "Open Annihilation",
    .bundle_id = "net.coreprime.open-annihilation",
    .earlier_bundle_id = "com.coreprime.open-annihilation",
    .preferences_file = "preferences.conf",
    .user_folder = "Open Annihilation",
    .xdg_folder = "open-annihilation",
    .windows_publisher = "CorePrime",
    .user_folder_preference = "open-annihilation.user-folder",
    .saves_folder = "Saves",
    .managed_games_folder = "Games",
    .saved_game_extension = ".SAV",
};

inline constexpr const GameIdentity* k_known_games[]{&k_total_annihilation, &k_kingdoms};

} // namespace identity_detail

/// How many games the program knows.
inline constexpr std::size_t game_count = std::size(identity_detail::k_known_games);

/// Every game, in the order of known_games().
inline constexpr std::array<GameId, game_count> all_games = [] {
    std::array<GameId, game_count> games{};
    for (std::size_t index = 0; index < game_count; ++index)
        games[index] = static_cast<GameId>(index);
    return games;
}();

/// Returns this program's record.
constexpr const ApplicationIdentity& application() noexcept {
    return identity_detail::k_application;
}

/// Returns Total Annihilation's record.
constexpr const GameIdentity& total_annihilation() noexcept {
    return identity_detail::k_total_annihilation;
}

/// Returns Total Annihilation: Kingdoms' record.
constexpr const GameIdentity& kingdoms() noexcept {
    return identity_detail::k_kingdoms;
}

/// Returns the game the program is playing.
constexpr const GameIdentity& game_in_play() noexcept {
    return total_annihilation();
}

/// Returns the games the program knows, Total Annihilation first.
constexpr std::span<const GameIdentity* const> known_games() noexcept {
    return identity_detail::k_known_games;
}

/// Returns the game that a file, a package or a setting means when it names none.
constexpr const GameIdentity& first_game() noexcept {
    return total_annihilation();
}

/// Returns a game's record.
constexpr const GameIdentity& game_identity(GameId game) noexcept {
    return *known_games()[static_cast<std::size_t>(game)];
}

static_assert(&game_identity(GameId::totala) == &total_annihilation());
static_assert(&game_identity(GameId::kingdoms) == &kingdoms());

/// Finds a game by its id, its demo's id or its profile id.
constexpr const GameIdentity* find_game(std::string_view id) noexcept {
    if (id.empty())
        return nullptr;
    for (const GameIdentity* game : known_games()) {
        if (game->id == id || (!game->demo_bundle_id.empty() && game->demo_bundle_id == id) ||
            (!game->profile_id.empty() && game->profile_id == id))
            return game;
    }
    return nullptr;
}

/// Returns the product id `game` names at `store`.
constexpr std::string_view store_text(const GameIdentity& game, Store store) noexcept {
    for (const StoreId& id : game.store_ids) {
        if (id.store == store)
            return id.id;
    }
    return {};
}

/// Returns the game's Steam app number.
constexpr uint32_t steam_app_number(const GameIdentity& game) noexcept {
    const std::string_view text = store_text(game, Store::steam);
    uint32_t value = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9')
            return 0;
        const uint32_t piece = static_cast<uint32_t>(digit - '0');
        if (value > (uint32_t{0xffffffffu} - piece) / 10u)
            return 0;
        value = value * 10u + piece;
    }
    return value;
}

/// Returns the first archive of `role`.
constexpr std::string_view archive_name(const GameIdentity& game, ArchiveRole role) noexcept {
    for (const ArchiveEntry& entry : game.archives) {
        if (entry.role == role)
            return entry.name;
    }
    return {};
}

/// Returns the expansion that names a mission-archive series.
constexpr const Expansion* mission_expansion(const GameIdentity& game) noexcept {
    for (const Expansion& expansion : game.expansions) {
        if (!expansion.mission_prefix.empty())
            return &expansion;
    }
    return nullptr;
}

/// Returns the installer of `role`.
constexpr const HashedInstaller*
installer_with_role(const GameIdentity& game, std::string_view role) noexcept {
    for (const HashedInstaller& installer : game.installers) {
        if (installer.role == role)
            return &installer;
    }
    return nullptr;
}

/// Returns the scan groups and archive list `game` names.
constexpr ContentPlan plan_content(const GameIdentity& game) noexcept {
    ContentPlan plan;
    plan.archives = game.archives;
    plan.expansions = game.expansions;
    for (const ArchiveEntry& entry : game.archives) {
        switch (entry.role) {
        case ArchiveRole::revision:
            if (plan.revision_archive.empty())
                plan.revision_archive = entry.name;
            break;
        case ArchiveRole::scan_ccx:
            if (plan.ccx_pattern.empty())
                plan.ccx_pattern = entry.name;
            break;
        case ArchiveRole::scan_ufo:
            if (plan.ufo_pattern.empty())
                plan.ufo_pattern = entry.name;
            break;
        case ArchiveRole::scan_hpi:
            if (plan.hpi_pattern.empty()) {
                plan.hpi_pattern = entry.name;
                plan.hpi_limit = entry.limit;
            }
            break;
        case ArchiveRole::disc:
            if (plan.disc_pattern.empty())
                plan.disc_pattern = entry.name;
            break;
        default:
            break;
        }
    }
    return plan;
}

/// The marker archive's file name as a null-terminated string.
constexpr const char* marker_file_c_str() noexcept {
    return game_in_play().marker_file.data();
}

} // namespace oa::platform

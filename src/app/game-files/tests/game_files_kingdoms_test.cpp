// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA: Kingdoms import: each part present and absent, a copy the runtime
// accepts, files left out, and a search that lists both games. With --data,
// the reference install is copied and checked the same way. Add --copy-to
// DIR to leave the checked copy in DIR/Kingdoms for a native start.
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/package_install.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/test/check.hpp"
#include "oa/test/folder_state.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::app::game_files;
namespace fs = std::filesystem;

/// A version-2 archive header, long enough for the folder check.
constexpr uint8_t version_two[] = {'H', 'A', 'P', 'I', 0, 0, 2, 0};
/// A header the folder check refuses.
constexpr uint8_t version_one[] = {'H', 'A', 'P', 'I', 0, 0, 1, 0};
/// Bytes that are not an archive.
constexpr uint8_t plain_bytes[] = {'n', 'o', 't', 'e'};

/// Writes bytes, making the folders above the file.
///
/// @param path the file
/// @param bytes what it holds
void write_bytes(const fs::path& path, std::span<const uint8_t> bytes) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    OA_CHECK(!error);
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(static_cast<bool>(out));
}

/// Writes text, making the folders above the file.
///
/// @param path the file
/// @param text what it holds
void write_text(const fs::path& path, std::string_view text) {
    write_bytes(path, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

/// One part of a report.
///
/// @param report the report
/// @param part the part
/// @return that part's row
const KingdomsPartReport& part_of(const KingdomsReport& report, KingdomsPart part) {
    return report.parts[static_cast<std::size_t>(part)];
}

/// Tells whether a folder holds a file whose name ends with an extension, without case.
///
/// @param folder the folder
/// @param extension the extension, with its dot
/// @return true when one such file is there
bool holds_extension(const fs::path& folder, std::string_view extension) {
    std::error_code error;
    fs::recursive_directory_iterator entry(
        folder, fs::directory_options::skip_permission_denied, error
    );
    for (const fs::recursive_directory_iterator end; !error && entry != end;
         entry.increment(error)) {
        if (!entry->is_regular_file(error))
            continue;
        std::string name = entry->path().filename().string();
        for (char& letter : name) {
            if (letter >= 'A' && letter <= 'Z')
                letter = static_cast<char>(letter - 'A' + 'a');
        }
        if (name.size() >= extension.size() &&
            name.compare(name.size() - extension.size(), extension.size(), extension) == 0)
            return true;
    }
    return false;
}

/// Each part is present when its files are there, and absent when they are not.
///
/// @param root a folder this check owns
void each_part(const fs::path& root) {
    OA_CHECK(kingdoms_part_count == 7);
    const fs::path empty = root / "empty";
    fs::create_directories(empty);
    const KingdomsReport none = kingdoms_presence(empty);
    OA_CHECK(!none.runtime_accepts);
    OA_CHECK(!part_of(none, KingdomsPart::base).present);
    OA_CHECK(!part_of(none, KingdomsPart::iron_plague).present);
    OA_CHECK(!part_of(none, KingdomsPart::online).present);
    OA_CHECK(!part_of(none, KingdomsPart::movies).present);
    OA_CHECK(!part_of(none, KingdomsPart::music).present);
    OA_CHECK(!part_of(none, KingdomsPart::maps).present);
    OA_CHECK(!part_of(none, KingdomsPart::atlas).present);
    OA_CHECK(!none.module_in_folder);

    const fs::path old = root / "old";
    write_bytes(old / "data.hpi", version_one);
    OA_CHECK(!kingdoms_presence(old).runtime_accepts);

    const fs::path game = root / "game";
    write_bytes(game / "data.hpi", version_two);
    KingdomsReport report = kingdoms_presence(game);
    OA_CHECK(report.runtime_accepts);
    OA_CHECK(part_of(report, KingdomsPart::base).present);
    OA_CHECK(part_of(report, KingdomsPart::base).files == 1);
    OA_CHECK(part_of(report, KingdomsPart::iron_plague).files == 0);
    OA_CHECK(!part_of(report, KingdomsPart::iron_plague).present);
    OA_CHECK(!part_of(report, KingdomsPart::online).present);
    OA_CHECK(!part_of(report, KingdomsPart::movies).present);
    OA_CHECK(!part_of(report, KingdomsPart::music).present);
    OA_CHECK(!part_of(report, KingdomsPart::maps).present);
    OA_CHECK(!part_of(report, KingdomsPart::atlas).present);

    write_bytes(game / "IPData.hpi", version_two);
    report = kingdoms_presence(game);
    OA_CHECK(part_of(report, KingdomsPart::iron_plague).files > 0);
    OA_CHECK(!part_of(report, KingdomsPart::iron_plague).present);
    write_bytes(game / "IPMissions.hpi", version_one);
    OA_CHECK(!part_of(kingdoms_presence(game), KingdomsPart::iron_plague).present);
    write_bytes(game / "IPMissions.hpi", version_two);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::iron_plague).present);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::iron_plague).files == 2);
    write_bytes(game / "xp.hpi", version_two);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::iron_plague).files == 2);

    write_bytes(game / "boneyards.hpi", version_two);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::online).present);
    write_bytes(game / "Movies" / "intro.bin", plain_bytes);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::movies).present);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::movies).files == 1);
    write_bytes(game / "Music" / "track.bin", plain_bytes);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::music).present);
    write_bytes(game / "Maps" / "sub" / "two.kmp", version_two);
    write_bytes(game / "Maps" / "readme.txt", plain_bytes);
    OA_CHECK(!part_of(kingdoms_presence(game), KingdomsPart::maps).present);
    write_bytes(game / "Maps" / "one.kmp", version_two);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::maps).present);
    write_bytes(game / "Atlas" / "page.bin", plain_bytes);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::atlas).present);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::atlas).files == 1);
    const auto base_bytes = part_of(kingdoms_presence(game), KingdomsPart::base).bytes;
    write_bytes(game / "module.icd", plain_bytes);
    write_bytes(game / "notes" / "other.icd", plain_bytes);
    OA_CHECK(kingdoms_presence(game).module_in_folder);
    OA_CHECK(!kingdoms_keeps_module());
    write_bytes(game / "goggame.dll", plain_bytes);
    write_bytes(game / "Kingdoms.exe", plain_bytes);
    OA_CHECK(kingdoms_presence(game).gog);
    OA_CHECK(part_of(kingdoms_presence(game), KingdomsPart::base).bytes == base_bytes);

    const fs::path nested = root / "nested";
    write_bytes(nested / "data.hpi", version_two);
    write_bytes(nested / "pack" / "boneyards.hpi", version_two);
    OA_CHECK(part_of(kingdoms_presence(nested), KingdomsPart::online).present);
    OA_CHECK(part_of(kingdoms_presence(nested), KingdomsPart::online).files == 1);

    const fs::path not_movies = root / "not-movies";
    write_bytes(not_movies / "data.hpi", version_two);
    write_bytes(not_movies / "Xovies" / "clip.bin", plain_bytes);
    OA_CHECK(!part_of(kingdoms_presence(not_movies), KingdomsPart::movies).present);

    // Sizes from the published file rows: the base archive, Iron Plague's archive, and the
    // other game's archive. Only the first two belong to Kingdoms.
    OA_CHECK(kingdoms_known_file("data.hpi", 51735874));
    OA_CHECK(kingdoms_known_file("IPData.hpi", 51012805));
    OA_CHECK(!kingdoms_known_file("totala1.hpi", 32311035));
    OA_CHECK(!kingdoms_known_file("data.hpi", 8));

    const fs::path blocked = root / "blocked-dest";
    fs::create_directories(blocked / "data.hpi");
    std::string blocked_error;
    OA_CHECK(!copy_kingdoms_folder(game, blocked, {}, &blocked_error));
    OA_CHECK(blocked_error.find("data.hpi") != std::string::npos);
    OA_CHECK(!copy_kingdoms_folder(game, blocked, {}, nullptr));

    const fs::path copied = root / "copied";
    std::string error;
    OA_CHECK(copy_kingdoms_folder(game, copied, {}, &error));
    if (!error.empty())
        std::fprintf(stderr, "copy: %s\n", error.c_str());
    const KingdomsReport dest = kingdoms_presence(copied);
    OA_CHECK(dest.runtime_accepts);
    OA_CHECK(oa::inspect_kingdoms_install(copied).present);
    OA_CHECK(part_of(dest, KingdomsPart::movies).present);
    OA_CHECK(part_of(dest, KingdomsPart::music).present);
    OA_CHECK(part_of(dest, KingdomsPart::maps).present);
    OA_CHECK(part_of(dest, KingdomsPart::atlas).present);
    OA_CHECK(part_of(dest, KingdomsPart::iron_plague).present);
    OA_CHECK(part_of(dest, KingdomsPart::online).present);
    OA_CHECK(!dest.module_in_folder);
    OA_CHECK(!holds_extension(copied, ".icd"));
    OA_CHECK(!holds_extension(copied, ".exe"));
    OA_CHECK(!holds_extension(copied, ".dll"));
    OA_CHECK(!dest.gog);

    KingdomsSwitches quiet;
    quiet.copy[static_cast<std::size_t>(KingdomsPart::maps)] = false;
    quiet.copy[static_cast<std::size_t>(KingdomsPart::movies)] = false;
    const fs::path no_movies = root / "no-movies";
    error.clear();
    OA_CHECK(copy_kingdoms_folder(game, no_movies, quiet, &error));
    OA_CHECK(kingdoms_presence(no_movies).runtime_accepts);
    OA_CHECK(fs::exists(no_movies / "Maps" / "one.kmp"));
    OA_CHECK(!part_of(kingdoms_presence(no_movies), KingdomsPart::movies).present);
    OA_CHECK(part_of(kingdoms_presence(no_movies), KingdomsPart::music).present);

    error.clear();
    OA_CHECK(!copy_kingdoms_folder(empty, root / "refused", {}, &error));
    OA_CHECK(error == "This folder does not hold a Kingdoms installation.");

    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::game_folder));
    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::disk_image));
    OA_CHECK(!kingdoms_source_accepted(KingdomsSourceKind::package));
    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::offline_installer));
    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::demo_installer));
    OA_CHECK(kingdoms_copy_folder(root / "Open Annihilation").filename() == "Kingdoms");
    OA_CHECK(!kingdoms_known_file("data.hpi", sizeof version_two));
}

/// Tells whether the search offered a folder for a game, found in the words given.
///
/// @param found the search's folders
/// @param folder the folder
/// @param game the game id
/// @param where where it was found
/// @return true when one row matches
bool offered(
    const std::vector<LocatedInstall>& found,
    const fs::path& folder,
    std::string_view game,
    std::string_view where
) {
    std::error_code error;
    const fs::path canonical = fs::weakly_canonical(folder, error);
    for (const LocatedInstall& row : found) {
        if (row.game_id != game || row.where != where)
            continue;
        if (row.folder == folder || row.folder == canonical)
            return true;
    }
    return false;
}

/// Both games are found, and a folder that only carries a name is not.
///
/// @param root a folder this check owns
void both_games(const fs::path& root) {
    const fs::path steam = root / "steam";
    const fs::path home = root / "home";
    const uint32_t steam_app = oa::platform::game_installs::total_annihilation_steam_app;
    const std::string steam_text = steam.generic_string();
    write_text(
        steam / "steamapps" / "libraryfolders.vdf",
        "\"libraryfolders\" { \"0\" { \"path\" \"" + steam_text + "\" } }"
    );
    write_text(
        steam / "steamapps" / ("appmanifest_" + std::to_string(steam_app) + ".acf"),
        "\"AppState\"\n{\n\t\"appid\"\t\t\"" + std::to_string(steam_app) +
            "\"\n\t\"installdir\"\t\t\"Total Annihilation\"\n}\n"
    );
    write_bytes(steam / "steamapps" / "common" / "Total Annihilation" / "totala1.hpi", plain_bytes);
    const fs::path steam_kingdoms = steam / "steamapps" / "common" / "Kingdoms";
    write_bytes(steam_kingdoms / "dAta.hpi", plain_bytes);
    write_bytes(steam_kingdoms / "mAps.hpi", plain_bytes);
    const fs::path steam_decoy = steam / "steamapps" / "common" / "Decoy";
    write_bytes(steam_decoy / "data.hpi", plain_bytes);
    write_text(
        steam / "steamapps" / "common" / "Total Annihilation Kingdoms" / "readme.txt", "name"
    );

    const fs::path gog = root / "gog" / "Kingdoms";
    write_text(
        gog / "goggame-1207658912.info", "{\"gameId\":\"1207658912\",\"name\":\"Kingdoms\"}\n"
    );
    write_bytes(gog / "data.hpi", plain_bytes);
    write_bytes(gog / "maps.hpi", plain_bytes);
    const fs::path gog_name = root / "gog" / "Total Annihilation Kingdoms";
    write_text(gog_name / "readme.txt", "name");

    const fs::path heroic_game = root / "heroic-game";
    write_bytes(heroic_game / "data.hpi", plain_bytes);
    write_bytes(heroic_game / "maps.hpi", plain_bytes);
    const fs::path heroic = root / "heroic";
    write_text(
        heroic / "gog_store" / "installed.json",
        "{\"installed\":[{\"install_path\":\"" + heroic_game.generic_string() + "\"}]}"
    );

    const fs::path lutris = home / "Games" / "kingdoms" / "drive_c" / "Program Files" / "Kingdoms";
    write_bytes(lutris / "data.hpi", plain_bytes);
    write_bytes(lutris / "maps.hpi", plain_bytes);
    const fs::path bottles = root / "bottles" / "tak" / "drive_c" / "Kingdoms";
    write_bytes(bottles / "data.hpi", plain_bytes);
    write_bytes(bottles / "maps.hpi", plain_bytes);
    // Four folders under the bottle's drive: a walk that stops one level early misses it.
    // One folder deeper than that is not offered.
    const fs::path crossover = home / "Library" / "Application Support" / "CrossOver" / "Bottles" /
                               "Tak" / "drive_c" / "one" / "two" / "three" / "Kingdoms";
    write_bytes(crossover / "data.hpi", plain_bytes);
    write_bytes(crossover / "maps.hpi", plain_bytes);
    const fs::path crossover_deep = home / "Library" / "Application Support" / "CrossOver" /
                                    "Bottles" / "Deep" / "drive_c" / "one" / "two" / "three" /
                                    "four" / "Kingdoms";
    write_bytes(crossover_deep / "data.hpi", plain_bytes);
    write_bytes(crossover_deep / "maps.hpi", plain_bytes);
    const fs::path linked = root / "linked-game";
    write_bytes(linked / "data.hpi", plain_bytes);
    write_bytes(linked / "maps.hpi", plain_bytes);
    const fs::path whisky_link = home / "Library" / "Application Support" / "Whisky" / "Bottles" /
                                 "Link" / "drive_c" / "game";
    fs::create_directories(whisky_link.parent_path());
    std::error_code link_error;
    fs::create_directory_symlink(linked, whisky_link, link_error);
    OA_CHECK(!link_error);
    const fs::path whisky = home / "Library" / "Application Support" / "Whisky" / "Bottles" /
                            "Tak" / "drive_c" / "Kingdoms";
    write_bytes(whisky / "data.hpi", plain_bytes);
    write_bytes(whisky / "maps.hpi", plain_bytes);
    const fs::path whisky_movies = home / "Library" / "Application Support" / "Whisky" / "Bottles" /
                                   "Tak" / "drive_c" / "Movies" / "Kingdoms";
    write_bytes(whisky_movies / "data.hpi", plain_bytes);
    write_bytes(whisky_movies / "maps.hpi", plain_bytes);

    const fs::path ignored = home / "Library" / "Application Support" / "Whisky" / "Bottles" /
                             "Ignored" / "drive_c" / "Windows" / "Kingdoms";
    write_bytes(ignored / "data.hpi", plain_bytes);
    write_bytes(ignored / "maps.hpi", plain_bytes);
    InstallSearchPlaces places;
    places.home = home;
    places.steam_roots = {steam};
    places.gog_roots = {root / "gog"};
    places.heroic_configs = {heroic};
    places.prefix_parents = {root / "bottles", home / "Games"};
    // 1 is a Bottles prefix and 0 is a Lutris prefix. Bottles is first, so skipping the first
    // parent would leave it labelled as Lutris. The third kind names no parent.
    OA_CHECK(prefix_kind_lutris == 0 && prefix_kind_bottles == 1);
    places.prefix_kinds = {prefix_kind_bottles, prefix_kind_lutris, prefix_kind_bottles};
    const std::vector<LocatedInstall> found = locate_game_folders(places);
    OA_CHECK(offered(
        found, steam / "steamapps" / "common" / "Total Annihilation", "totala", "your Steam library"
    ));
    OA_CHECK(offered(found, steam_kingdoms, "kingdoms", "your Steam library"));
    OA_CHECK(!offered(found, steam_decoy, "kingdoms", "your Steam library"));
    OA_CHECK(offered(found, gog, "kingdoms", "GOG"));
    OA_CHECK(!offered(found, gog_name, "kingdoms", "GOG"));
    OA_CHECK(offered(found, heroic_game, "kingdoms", "Heroic"));
    OA_CHECK(offered(found, lutris, "kingdoms", "Lutris"));
    OA_CHECK(offered(found, bottles, "kingdoms", "Bottles"));
    OA_CHECK(offered(found, crossover, "kingdoms", "CrossOver"));
    OA_CHECK(!offered(found, crossover_deep, "kingdoms", "CrossOver"));
    OA_CHECK(offered(found, whisky, "kingdoms", "Whisky"));
    OA_CHECK(!offered(found, ignored, "kingdoms", "Whisky"));
    OA_CHECK(!offered(found, whisky_movies, "kingdoms", "Whisky"));
    OA_CHECK(!offered(found, whisky_link, "kingdoms", "Whisky"));
}

/// Finds and opens Kingdoms on a second drive through each desktop's Steam library list.
///
/// @param root a folder this check owns
void steam_libraries(const fs::path& root) {
    namespace installs = oa::platform::game_installs;
    const fs::path home = root / "home";
    const auto windows = installs::windows_search_roots(
        {.program_files_x86 = root / "Program Files (x86)", .steam_folder = root / "Valve"}
    );
    const auto linux_roots = installs::search_roots_under(home);
    const fs::path clients[]{
        root / "Valve",
        root / "Program Files (x86)/Steam",
        home / "Library/Application Support/Steam",
        home / ".local/share/Steam",
        home / ".steam/steam",
        home / ".var/app/com.valvesoftware.Steam/.local/share/Steam",
        home / "snap/steam/common/.local/share/Steam",
    };
    InstallSearchPlaces places;
    places.steam_roots = windows.steam_roots;
    places.steam_roots.push_back(home / "Library/Application Support/Steam");
    places.steam_roots.insert(
        places.steam_roots.end(), linux_roots.steam_roots.begin(), linux_roots.steam_roots.end()
    );
    const fs::path library = root / "Second drive";
    const fs::path common = library / "steamapps/common";
    const fs::path game = common / "Total Annihilation Kingdoms";
    write_bytes(game / "DaTa.HPI", version_two);
    write_bytes(game / "MAPS.HPI", version_two);
    write_bytes(game / "ipdata.HPI", version_two);
    write_bytes(game / "IpMissions.hpi", version_two);
    write_bytes(game / "mUsIc/track1.wav", plain_bytes);
    write_bytes(game / "mApS/extra.KMP", version_two);
    write_bytes(game / "launcher.dll", plain_bytes);
    write_bytes(common / "Kingdoms/data.hpi", version_two);
    write_bytes(common / "Kingdoms/Maps/maps.hpi", version_two);
    write_bytes(common / "Other/totala1.hpi", version_one);
    const auto path = oa::platform::path_to_generic_utf8(library);
    for (const auto& client : clients) {
        const auto list = client / "steamapps/libraryfolders.vdf";
        write_text(list, "\"libraryfolders\" { \"1\" { \"path\" \"" + path + "\" } }");
        const auto found = locate_game_folders(places);
        OA_CHECK(found.size() == 1);
        OA_CHECK(offered(found, game, "kingdoms", "your Steam library"));
        OA_CHECK(fs::remove(list));
    }

    // A non-Steam shortcut has its own numbered Proton folder. Older lists name the
    // library directly, and the base game needs neither the expansion nor music.
    const fs::path debian = home / ".steam/debian-installation";
    write_text(
        debian / "config/libraryfolders.vdf", "\"LibraryFolders\" { \"1\" \"" + path + "\" }"
    );
    const auto drive = library / "steamapps/compatdata/3456789012/pfx/drive_c";
    const auto base = drive / "GOG Games/Total Annihilation Kingdoms";
    write_bytes(base / "data.hpi", version_two);
    write_bytes(base / "maps.hpi", version_two);
    write_bytes(drive / "users/backup/data.hpi", version_two);
    write_bytes(drive / "users/backup/maps.hpi", version_two);
    const auto found = locate_game_folders(places);
    OA_CHECK(found.size() == 2);
    OA_CHECK(offered(found, base, "kingdoms", "your Steam library"));
    OA_CHECK(offered(found, game, "kingdoms", "your Steam library"));
    for (const auto& row : found) {
        KingdomsReport report;
        const auto kind = describe_kingdoms_place(row.folder, report);
        OA_CHECK(kind == KingdomsPlace::folder);
        OA_CHECK(report.runtime_accepts);
        // Only the two base archives count, even beside a launcher.
        OA_CHECK(part_of(report, KingdomsPart::base).files == 2);
        const bool expanded = row.folder == fs::canonical(game);
        OA_CHECK(part_of(report, KingdomsPart::iron_plague).present == expanded);
        OA_CHECK(part_of(report, KingdomsPart::music).present == expanded);
        OA_CHECK(part_of(report, KingdomsPart::maps).present == expanded);
        std::string error;
        OA_CHECK(open_kingdoms_place(row.folder, kind, error) != nullptr);
        OA_CHECK(error.empty());
        if (!expanded) {
            write_bytes(base / "data.hpi", version_one);
            OA_CHECK(describe_kingdoms_place(row.folder, report) == KingdomsPlace::none);
            OA_CHECK(!open_kingdoms_place(row.folder, kind, error));
            OA_CHECK(error == "This folder does not hold a Kingdoms installation.");
        }
    }
}

/// Fills a bottle drive with empty folders, then a Kingdoms folder last in name order.
///
/// The walk counts the drive, each empty folder, the parent, then Kingdoms, so Kingdoms is
/// visit empties + 3. A limit of 2048 reaches 2045 empty folders and misses 2046.
///
/// @param drive the bottle's drive_c
/// @param empties how many empty folders come before Kingdoms
void fill_bound(const fs::path& drive, int empties) {
    for (int index = 0; index < empties; ++index) {
        char name[8];
        std::snprintf(name, sizeof(name), "e%04d", index);
        std::error_code error;
        fs::create_directories(drive / name, error);
        OA_CHECK(!error);
    }
    const fs::path game = drive / "z" / "Kingdoms";
    write_bytes(game / "data.hpi", plain_bytes);
    write_bytes(game / "maps.hpi", plain_bytes);
}

/// One bottle still offers Kingdoms at the last folder the walk may enter, and the next does not.
///
/// @param root a folder this check owns
void bottle_bound(const fs::path& root) {
    const fs::path home = root / "home";
    const fs::path bottles = home / "Library" / "Application Support" / "CrossOver" / "Bottles";
    const fs::path early_drive = bottles / "Early" / "drive_c";
    const fs::path late_drive = bottles / "Late" / "drive_c";
    fill_bound(early_drive, 2045);
    fill_bound(late_drive, 2046);
    InstallSearchPlaces places;
    places.home = home;
    const std::vector<LocatedInstall> found = locate_game_folders(places);
    OA_CHECK(offered(found, early_drive / "z" / "Kingdoms", "kingdoms", "CrossOver"));
    OA_CHECK(!offered(found, late_drive / "z" / "Kingdoms", "kingdoms", "CrossOver"));
}

/// At most 32 folders are offered, even when more hold the marker files.
///
/// @param root a folder this check owns
void candidate_cap(const fs::path& root) {
    const fs::path steam = root / "steam";
    for (int index = 0; index < 33; ++index) {
        const fs::path folder =
            steam / "steamapps" / "common" / ("kingdoms-" + std::to_string(index));
        write_bytes(folder / "data.hpi", plain_bytes);
        write_bytes(folder / "maps.hpi", plain_bytes);
    }
    InstallSearchPlaces places;
    places.steam_roots = {steam};
    const std::vector<LocatedInstall> found = locate_game_folders(places);
    OA_CHECK(found.size() == 32);
}

#if defined(__linux__)
/// Sets a variable for this object and puts the previous value back.
class ScopedVariable {
  public:

    ScopedVariable(const char* name, const char* value) : name_(name) {
        if (const char* old = std::getenv(name))
            old_ = std::string(old);
        setenv(name, value, 1);
    }

    ~ScopedVariable() {
        if (old_)
            setenv(name_.c_str(), old_->c_str(), 1);
        else
            unsetenv(name_.c_str());
    }

    ScopedVariable(const ScopedVariable&) = delete;
    ScopedVariable& operator=(const ScopedVariable&) = delete;

  private:

    std::string name_{};
    std::optional<std::string> old_{};
};
#endif

/// The desktop search, pointed at a home this check owns, finds Kingdoms in a
/// Lutris prefix, a Bottles prefix, Steam's own folder, and Heroic's list.
///
/// @param root a folder this check owns
void search_here(const fs::path& root) {
#if !defined(__linux__)
    (void)root;
#else
    const fs::path home = root / "home";
    const fs::path data = root / "data";
    const fs::path config = root / "config";
    const ScopedVariable home_var("HOME", home.string().c_str());
    const ScopedVariable data_var("XDG_DATA_HOME", data.string().c_str());
    const ScopedVariable config_var("XDG_CONFIG_HOME", config.string().c_str());

    const fs::path lutris = home / "Games" / "kingdoms" / "drive_c" / "Program Files" / "Kingdoms";
    write_bytes(lutris / "data.hpi", plain_bytes);
    write_bytes(lutris / "maps.hpi", plain_bytes);
    const fs::path bottles = data / "bottles" / "bottles" / "tak" / "drive_c" / "Kingdoms";
    write_bytes(bottles / "data.hpi", plain_bytes);
    write_bytes(bottles / "maps.hpi", plain_bytes);
    const fs::path steam = data / "Steam" / "steamapps" / "common" / "Kingdoms";
    write_bytes(steam / "data.hpi", plain_bytes);
    write_bytes(steam / "maps.hpi", plain_bytes);
    const fs::path heroic_game = root / "heroic-game";
    write_bytes(heroic_game / "data.hpi", plain_bytes);
    write_bytes(heroic_game / "maps.hpi", plain_bytes);
    const fs::path heroic = config / "heroic";
    write_text(
        heroic / "gog_store" / "installed.json",
        "{\"installed\":[{\"install_path\":\"" + heroic_game.generic_string() + "\"}]}"
    );
    const fs::path crossover = home / "Library" / "Application Support" / "CrossOver" / "Bottles" /
                               "Tak" / "drive_c" / "Kingdoms";
    write_bytes(crossover / "data.hpi", plain_bytes);
    write_bytes(crossover / "maps.hpi", plain_bytes);
    const std::vector<LocatedInstall> found = locate_game_folders_here();
    OA_CHECK(offered(found, lutris, "kingdoms", "Lutris"));
    OA_CHECK(offered(found, bottles, "kingdoms", "Bottles"));
    OA_CHECK(offered(found, steam, "kingdoms", "your Steam library"));
    OA_CHECK(offered(found, heroic_game, "kingdoms", "Heroic"));
    OA_CHECK(offered(found, crossover, "kingdoms", "CrossOver"));
#endif
}

/// Copies the reference install and checks the runtime accepts it.
///
/// @param install the reference folder
/// @param root a folder this check owns
void reference_copy(const fs::path& install, const fs::path& root) {
    const KingdomsReport source = kingdoms_presence(install);
    OA_CHECK(source.runtime_accepts);
    OA_CHECK(source.gog);
    OA_CHECK(source.module_in_folder);
    OA_CHECK(part_of(source, KingdomsPart::base).present);
    OA_CHECK(part_of(source, KingdomsPart::iron_plague).present);
    OA_CHECK(part_of(source, KingdomsPart::online).present);
    OA_CHECK(part_of(source, KingdomsPart::movies).present);
    OA_CHECK(part_of(source, KingdomsPart::music).present);
    OA_CHECK(part_of(source, KingdomsPart::maps).present);
    OA_CHECK(part_of(source, KingdomsPart::atlas).present);
    OA_CHECK(part_of(source, KingdomsPart::movies).bytes > 400'000'000);

    const fs::path dest = kingdoms_copy_folder(root);
    OA_CHECK(dest == root / "Kingdoms");
    std::error_code failure;
    const bool fresh = fs::create_directories(dest, failure);
    OA_CHECK(fresh);
    if (!fresh) {
        std::fprintf(stderr, "reference copy needs a new Kingdoms folder\n");
        return;
    }
    std::string error;
    const bool complete = copy_kingdoms_folder(install, dest, {}, &error);
    OA_CHECK(complete);
    if (!complete) {
        std::fprintf(stderr, "reference copy: %s\n", error.c_str());
        return;
    }
    const KingdomsReport copied = kingdoms_presence(dest);
    OA_CHECK(copied.runtime_accepts);
    const auto checked = oa::inspect_kingdoms_install(dest);
    OA_CHECK(checked.present);
    std::printf(
        "inspect_kingdoms_install: %s in %s\n",
        checked.present ? "present" : "absent",
        oa::platform::path_to_utf8(dest).c_str()
    );
    OA_CHECK(part_of(copied, KingdomsPart::iron_plague).present);
    OA_CHECK(part_of(copied, KingdomsPart::online).present);
    OA_CHECK(part_of(copied, KingdomsPart::movies).present);
    OA_CHECK(part_of(copied, KingdomsPart::music).present);
    OA_CHECK(part_of(copied, KingdomsPart::maps).present);
    OA_CHECK(part_of(copied, KingdomsPart::atlas).present);
    OA_CHECK(!copied.module_in_folder);
    OA_CHECK(!holds_extension(dest, ".icd"));
    OA_CHECK(!holds_extension(dest, ".exe"));
    OA_CHECK(!fs::exists(dest / "SavedGames"));

    const fs::path data = dest / "data.hpi";
    const auto size = static_cast<uint64_t>(fs::file_size(data));
    OA_CHECK(size == static_cast<uint64_t>(fs::file_size(install / "data.hpi")));
    OA_CHECK(kingdoms_known_file("data.hpi", size));
    std::ifstream input(data, std::ios::binary);
    oa::base::sha256::Hasher hasher;
    std::vector<uint8_t> buffer(1u << 20);
    while (input) {
        input.read(
            reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size())
        );
        const auto count = input.gcount();
        if (count > 0) {
            oa::base::sha256::update(
                hasher, std::span(buffer.data(), static_cast<std::size_t>(count))
            );
        }
    }
    const auto match = oa::data::content_bundles::match_file("data.hpi", size);
    OA_CHECK(static_cast<bool>(match));
    if (match) {
        OA_CHECK(
            oa::data::content_bundles::known_hash(*match.file, oa::base::sha256::finish(hasher))
        );
    }
}

/// Reads a file's text.
std::string text_of(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// What a copy reported, and when it is told to stop.
struct Reports {
    std::vector<std::string> parts{}; ///< each part once, in the order reported
    uint64_t bytes{};
    uint64_t total{};
    uint32_t files{};
    uint32_t files_total{};
    std::atomic<bool> stop{};
    std::string stop_at{}; ///< stops while this file is copied
};

void report_copy(void* context, const oa::app::CopyProgress& progress) {
    auto& reports = *static_cast<Reports*>(context);
    if (reports.parts.empty() || reports.parts.back() != progress.bundle_id)
        reports.parts.emplace_back(progress.bundle_id);
    OA_CHECK(progress.bytes_done >= reports.bytes);
    reports.bytes = progress.bytes_done;
    reports.total = progress.bytes_total;
    reports.files = progress.files_done;
    reports.files_total = progress.files_total;
    if (progress.copy_name == reports.stop_at)
        reports.stop.store(true);
}

/// Copies a folder into a player's folder as the setup does.
oa::app::CopyResult copy_place(
    const fs::path& source,
    const fs::path& player,
    Reports& reports,
    std::vector<KingdomsCopiedFile>& copied
) {
    std::string error;
    const auto open = open_kingdoms_place(source, KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    if (!open)
        return {};
    oa::app::CopyRequest request;
    request.user_folder = player;
    request.chunk_bytes = 4;
    request.on_progress = report_copy;
    request.progress_context = &reports;
    request.stop = &reports.stop;
    return copy_kingdoms_to_player(*open, request, copied);
}

/// Counts the archives of a bundle a game folder lacks.
///
/// @param bundle_id the bundle
/// @param game the game folder
/// @return how many of those Kingdoms reads from its own folder are not there
uint32_t archives_missing(std::string_view bundle_id, const fs::path& game) {
    uint32_t missing = 0;
    for (const auto& file : oa::data::content_bundles::find_bundle(bundle_id)->files)
        if (file.copy_name.ends_with(".hpi") &&
            file.copy_name.find('/') == std::string_view::npos &&
            !fs::exists(game / file.copy_name))
            ++missing;
    return missing;
}

/// Tells whether a check lists a file as differing.
///
/// @param bundle the check's row
/// @param name the file
/// @return true when it does
bool names(const oa::app::ContentBundleCheck& bundle, std::string_view name) {
    return std::ranges::any_of(bundle.differing, [name](const auto& file) {
        return file.copy_name == name;
    });
}

/// A place with an archive at another size copies nothing and names it; one
/// that only lacks archives is copied.
///
/// @param root a folder this check owns
void changed_place(const fs::path& root) {
    write_bytes(root / "game" / "data.hpi", version_two);
    write_bytes(root / "game" / "IPData.hpi", version_two);
    write_text(root / "game" / "Own.hpi", "the player's own");
    std::string error;
    const auto open = open_kingdoms_place(root / "game", KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    oa::app::CopyRequest request;
    request.user_folder = root / "player";
    request.bundles = kingdoms_bundles();
    std::vector<KingdomsCopiedFile> copied;
    const auto result = copy_kingdoms_to_player(*open, request, copied);
    OA_CHECK(result.status == oa::app::CopyStatus::changed && copied.empty());
    OA_CHECK(result.error.find("This Kingdoms has been changed") == 0);
    OA_CHECK(result.changed.size() == 2);
    if (result.changed.size() == 2) {
        OA_CHECK(result.changed[0].copy_name == "data.hpi" && result.changed[0].source_size == 8);
        OA_CHECK(result.changed[1].bundle_id == "iron-plague" && result.changed[1].size > 8);
    }
    OA_CHECK(!fs::exists(root / "player"));
}

/// What a run that ended in the middle of a copy left goes at the next start,
/// unless another copy of the game is at work on it.
///
/// @param player scratch player folder
void unfinished_copy(const fs::path& player) {
    const auto staging = player / "Kingdoms.incoming";
    const auto lock = player / "Kingdoms.incoming.lock";
    write_bytes(staging / "data.hpi", version_two);
    write_text(player / "Kingdoms" / "SavedGames" / "mine.sav", "a saved game");
    {
        const auto held = oa::app::package_install::FileLock::take(lock);
        OA_CHECK(held != nullptr);
        drop_unfinished_kingdoms_copy(player);
        OA_CHECK(fs::exists(staging / "data.hpi"));
        // A second copy, stopped at its first bytes, leaves the first one's files.
        write_bytes(player / "source" / "data.hpi", version_two);
        Reports reports;
        reports.stop.store(true);
        std::vector<KingdomsCopiedFile> copied;
        OA_CHECK(
            copy_place(player / "source", player, reports, copied).status ==
            oa::app::CopyStatus::failed
        );
        OA_CHECK(copied.empty() && fs::exists(staging / "data.hpi"));
        // A repair does the same, and tells the player to try again.
        std::string error;
        const auto place = open_kingdoms_place(player / "source", KingdomsPlace::folder, error);
        OA_CHECK(place != nullptr);
        if (place) {
            oa::app::CopyRequest request;
            request.user_folder = player;
            oa::app::ContentCheck checked;
            const auto repair = repair_kingdoms_copy(*place, request, nullptr, checked);
            OA_CHECK(repair.status == oa::app::CopyStatus::failed);
            OA_CHECK(
                repair.error == "Open Annihilation, or another copy of it, is still changing its "
                                "folder. Try again in a moment."
            );
            OA_CHECK(fs::exists(staging / "data.hpi"));
        }
    }
    drop_unfinished_kingdoms_copy(player);
    OA_CHECK(!fs::exists(staging) && !fs::exists(lock));
    OA_CHECK(text_of(player / "Kingdoms" / "SavedGames" / "mine.sav") == "a saved game");
    // The player's own folder behind a link is not the game's to empty.
    write_text(player / "elsewhere" / "kept", "kept");
    std::error_code link_error;
    fs::create_directory_symlink(player / "elsewhere", staging, link_error);
    if (!link_error) {
        drop_unfinished_kingdoms_copy(player);
        OA_CHECK(text_of(player / "elsewhere" / "kept") == "kept");
    }
    drop_unfinished_kingdoms_copy({});
}

/// A start reads a file once and again only when its size or time changed, and
/// tells of a file the copy was given that has gone.
///
/// @param root a folder this check owns
void checked_at_start(const fs::path& root) {
    const auto source = root / "game";
    write_bytes(source / "data.hpi", version_two);
    write_text(source / "Music" / "track1.wav", "music");
    Reports reports;
    std::vector<KingdomsCopiedFile> copied;
    OA_CHECK(
        copy_place(source, root / "player", reports, copied).status == oa::app::CopyStatus::finished
    );
    const auto game = kingdoms_copy_folder(root / "player");
    // A copy made without a record is read whole, once.
    OA_CHECK(check_kingdoms_at_start(game, nullptr).files_hashed == 2);
    OA_CHECK(check_kingdoms_at_start(game, nullptr).files_hashed == 0);
    OA_CHECK(fs::remove(game / ".oa-content"));
    // The setup's own check leaves the record the first start reads.
    OA_CHECK(check_kingdoms_copy(game, copied).files_hashed == 2);
    const auto first = check_kingdoms_at_start(game, nullptr);
    OA_CHECK(first.files_hashed == 0 && first.bundles.size() == 1);
    if (first.bundles.size() == 1)
        OA_CHECK(
            names(first.bundles[0], "data.hpi") && names(first.bundles[0], "Music/track1.wav")
        );
    write_text(game / "Music" / "track1.wav", "other music");
    OA_CHECK(check_kingdoms_at_start(game, nullptr).files_hashed == 1);
    OA_CHECK(fs::remove(game / "Music" / "track1.wav"));
    for (int start = 0; start < 2; ++start) {
        const auto gone = check_kingdoms_at_start(game, nullptr);
        OA_CHECK(gone.files_hashed == 0 && gone.bundles.size() == 1);
        if (gone.bundles.size() == 1)
            OA_CHECK(names(gone.bundles[0], "Music/track1.wav"));
    }
}

/// The setup's copy: each part in turn, stopped and gone on with, beside the
/// player's own files, then read back and compared.
///
/// @param root a folder this check owns
void setup_copy(const fs::path& root) {
    const fs::path source = root / "Total Annihilation Kingdoms";
    write_bytes(source / "data.hpi", version_two);
    write_bytes(source / "maps.hpi", version_two);
    write_bytes(source / "IPData.hpi", version_two);
    write_bytes(source / "IPMissions.hpi", version_two);
    write_text(source / "Movies" / "own.bik", "a film");
    write_text(source / "Maps" / "Own Map.kmp", "a map");
    write_text(source / "Kingdoms.exe", "a program");
    write_text(source / "KINGDOMS.icd", "a module");
    write_text(source / "SavedGames" / "Walk" / "highwater.tak", "far on");
    write_text(source / "SavedGames" / "Mia" / "highwater.tak", "new");

    const fs::path progress = "Saves/Walk/highwater.tak";
    write_text(source / progress, "away");
    fs::create_directories(source / "SavedGames" / "anna");
    fs::create_directories(source / "Saves" / "Joe");
    for (const auto* saves : {"SavedGames", "Saves"})
        fs::create_directories(source / saves / "Ben");
    fs::create_directories(source / "SavedGames" / "mia");
    std::error_code link_error;
    fs::create_directory_symlink(
        source / "Saves" / "Walk", source / "SavedGames" / "link", link_error
    );

    KingdomsReport report;
    OA_CHECK(describe_kingdoms_place(source, report) == KingdomsPlace::folder);
    OA_CHECK(part_of(report, KingdomsPart::base).files == 5);
    OA_CHECK(part_of(report, KingdomsPart::movies).bytes == 6);
    OA_CHECK(describe_kingdoms_place(root, report) == KingdomsPlace::none);
    OA_CHECK(describe_kingdoms_place(source / "Kingdoms.exe", report) == KingdomsPlace::none);

    // Kingdoms keeps saved games in the folder the copy goes into.
    const fs::path player = root / "player";
    const fs::path game = kingdoms_copy_folder(player);
    write_text(game / "SavedGames" / "mine.sav", "a saved game");
    const fs::path direct = root / "direct";
    for (const auto& target : {game, direct}) {
        write_text(target / "SavedGames" / "Walk" / "highwater.tak", "my own");
        write_text(target / progress, "home");
        for (const auto* saves : {"SavedGames", "Saves"})
            write_text(target / saves / "ben" / "highwater.tak", "already here");
    }
    std::string error;
    OA_CHECK(copy_kingdoms_folder(source, direct, {}, &error));

    // Stopped in the films: nothing is in the game's folder, and nothing is kept beside it.
    Reports stopped;
    stopped.stop_at = "Movies/own.bik";
    std::vector<KingdomsCopiedFile> copied;
    const auto interrupted = copy_place(source, player, stopped, copied);
    if (interrupted.status != oa::app::CopyStatus::stopped)
        std::fprintf(
            stderr,
            "Stopping the copy returned status %d: %s\n",
            static_cast<int>(interrupted.status),
            interrupted.error.c_str()
        );
    OA_CHECK(interrupted.status == oa::app::CopyStatus::stopped);
    OA_CHECK(copied.empty() && !fs::exists(game / "data.hpi"));
    OA_CHECK(!fs::exists(game / "SavedGames" / "anna"));
    OA_CHECK(!fs::exists(player / "Kingdoms.incoming"));
    OA_CHECK(!fs::exists(player / "Kingdoms.incoming.lock"));
    // A run that ended in the middle leaves its files, and the next copy goes on from them. A
    // file another place left there is not part of this copy.
    write_bytes(player / "Kingdoms.incoming" / "data.hpi", version_two);
    write_text(player / "Kingdoms.incoming" / "other.hpi", "from another place");

    Reports reports;
    const auto done = copy_place(source, player, reports, copied);
    if (done.status != oa::app::CopyStatus::finished || !done.error.empty())
        std::fprintf(
            stderr,
            "Resuming the copy returned status %d: %s\n",
            static_cast<int>(done.status),
            done.error.c_str()
        );
    OA_CHECK(done.status == oa::app::CopyStatus::finished && done.error.empty());
    OA_CHECK(
        reports.parts ==
        std::vector<std::string>({"kingdoms", "iron-plague", "kingdoms-movies", "kingdoms-maps"})
    );
    OA_CHECK(reports.total == 56 && reports.bytes == 56);
    OA_CHECK(reports.files == 9 && reports.files_total == 9);
    // The players come along, and the progress already there is not replaced.
    OA_CHECK(copied.size() == 7);
    OA_CHECK(text_of(game / "SavedGames" / "Mia" / "highwater.tak") == "new");
    for (const auto& file : copied) {
        OA_CHECK(file.path != "SavedGames/Walk/highwater.tak");
        OA_CHECK(file.path != "Saves/Walk/highwater.tak");
    }
    for (const auto& target : {game, direct}) {
        OA_CHECK(text_of(target / "SavedGames" / "Walk" / "highwater.tak") == "my own");
        OA_CHECK(text_of(target / progress) == "home");
        for (const auto* saves : {"SavedGames", "Saves"}) {
            const auto folder = target / saves;
            OA_CHECK(text_of(folder / "ben" / "highwater.tak") == "already here");
            for (const auto& entry : fs::directory_iterator(folder))
                OA_CHECK(entry.path().filename() != "Ben" && entry.path().filename() != "mia");
        }
        OA_CHECK(text_of(target / "SavedGames" / "Mia" / "highwater.tak") == "new");
        for (const auto& empty : {target / "SavedGames" / "anna", target / "Saves" / "Joe"})
            OA_CHECK(fs::is_directory(empty) && fs::is_empty(empty));
        OA_CHECK(!fs::exists(target / "SavedGames" / "link"));
    }
    OA_CHECK(text_of(source / progress) == "away");
    OA_CHECK(text_of(source / "SavedGames" / "Walk" / "highwater.tak") == "far on");
    OA_CHECK(oa::inspect_kingdoms_install(game).iron_plague);
    OA_CHECK(text_of(game / "Movies" / "own.bik") == "a film");
    OA_CHECK(text_of(game / "Maps" / "Own Map.kmp") == "a map");
    OA_CHECK(text_of(game / "SavedGames" / "mine.sav") == "a saved game");
    OA_CHECK(!fs::exists(game / "Kingdoms.exe") && !fs::exists(game / "KINGDOMS.icd"));
    OA_CHECK(!fs::exists(game / "other.hpi") && !fs::exists(player / "Kingdoms.incoming"));
    OA_CHECK(text_of(source / "Movies" / "own.bik") == "a film");

    // Kingdoms' own archives have known bytes, which these are not. The
    // player's own map and film have none to compare with but the source's.
    const auto check = check_kingdoms_copy(game, copied);
    OA_CHECK(check.bundles.size() == 4 && check.files_hashed == 7);
    if (check.bundles.size() == 4) {
        OA_CHECK(check.bundles[0].id == "kingdoms" && check.bundles[0].file_count == 3);
        OA_CHECK(check.bundles[0].files_differ == 2);
        OA_CHECK(check.bundles[1].files_differ == 2);
        OA_CHECK(check.bundles[2].files_differ == 0 && check.bundles[3].files_differ == 0);
    }
    // Settings checks the folder later, with no list of what was copied: the
    // two archives of each, those the folder lacks, and nothing of the player's own.
    const auto folder = oa::app::game_files::check_kingdoms_folder(game);
    OA_CHECK(folder.bundles.size() == 2 && folder.files_hashed == 4);
    if (folder.bundles.size() == 2) {
        OA_CHECK(folder.bundles[0].id == "kingdoms" && folder.bundles[1].id == "iron-plague");
        for (const auto& bundle : folder.bundles)
            OA_CHECK(
                bundle.files_differ == bundle.file_count &&
                bundle.file_count == 2 + archives_missing(bundle.id, game)
            );
        OA_CHECK(names(folder.bundles[0], "maps.hpi") && names(folder.bundles[0], "terrain.hpi"));
        OA_CHECK(!names(folder.bundles[0], "Music/track1.wav"));
    }
    OA_CHECK(oa::app::game_files::check_kingdoms_folder(player / "none").bundles.empty());
    // A copy whose bytes changed on the disk differs from its source.
    write_text(game / "Maps" / "Own Map.kmp", "a mop");
    const auto damaged = check_kingdoms_copy(game, copied);
    OA_CHECK(damaged.bundles.size() == 4 && damaged.bundles.back().files_differ == 1);
    if (damaged.bundles.size() == 4 && !damaged.bundles.back().differing.empty())
        OA_CHECK(damaged.bundles.back().differing.front().copy_name == "Maps/Own Map.kmp");

    // A game that is already there is never written over.
    Reports again;
    OA_CHECK(copy_place(source, player, again, copied).status == oa::app::CopyStatus::failed);
    OA_CHECK(again.parts.empty() && text_of(game / "Maps" / "Own Map.kmp") == "a mop");

    // Both players have folders without progress under the names the campaign shows.
    namespace players = oa::kingdoms::ui::frontend::players;
    const auto incoming = root / "incoming";
    write_bytes(incoming / "data.hpi", version_two);
    // Both spellings hold a different file, so neither can stand in for the other.
    write_text(incoming / "SavedGames" / "rex" / "highwater.tak", "installed");
    write_text(incoming / "SavedGames" / "Rex" / "campaign.sav", "saved");
    write_text(incoming / "Saves" / "sam" / "highwater.tak", "local");
    write_text(incoming / "Saves" / "sam" / "mission.sav", "another");
    const auto rex = incoming / "SavedGames" / "rex";
    const auto other = incoming / "SavedGames" / "Rex";
    const bool distinct = !fs::equivalent(rex, other);
    if (distinct) {
        // Each spelling has one newer file, independent of directory order.
        write_text(other / "highwater.tak", "earlier progress");
        write_text(rex / "campaign.sav", "earlier save");
        const auto earlier = file_time_from_seconds(1600000000);
        fs::last_write_time(other / "highwater.tak", earlier);
        fs::last_write_time(rex / "campaign.sav", earlier);
    }
    const auto user = root / "overlay";
    const auto staged = kingdoms_copy_folder(user);
    const auto added = root / "added";
    for (const auto& target : {added, staged}) {
        fs::create_directories(target / "SavedGames" / "Rex");
        write_text(target / "Saves" / "Sam" / "MISSION.SAV", "my own");
    }
    std::ostringstream messages;
    auto* previous = std::cerr.rdbuf(messages.rdbuf());
    const bool added_ok = copy_kingdoms_folder(incoming, added, {}, &error);
    std::cerr.rdbuf(previous);
    OA_CHECK(added_ok);
    const auto check_messages = [&] {
        if (distinct) {
            OA_CHECK(
                messages.str().find("Left out SavedGames/Rex/highwater.tak") != std::string::npos
            );
            OA_CHECK(
                messages.str().find("Left out SavedGames/rex/campaign.sav") != std::string::npos
            );
        }
    };
    check_messages();
    messages.str({});
    previous = std::cerr.rdbuf(messages.rdbuf());
    Reports overlay;
    const auto result = copy_place(incoming, user, overlay, copied);
    std::cerr.rdbuf(previous);
    OA_CHECK(result.status == oa::app::CopyStatus::finished);
    check_messages();
    for (const auto& target : {added, staged}) {
        const players::Folders roots{target / "Saves", target / "SavedGames"};
        OA_CHECK(players::names(roots) == std::vector<std::string>({"Rex", "Sam"}));
        OA_CHECK(text_of(roots.installed / "Rex" / "campaign.sav") == "saved");
        for (const std::string name : {"Rex", "Sam"}) {
            const auto& saves = name == "Rex" ? roots.installed : roots.own;
            OA_CHECK(std::distance(fs::directory_iterator(saves), fs::directory_iterator{}) == 1);
            const auto files = players::files_of(roots, name, "highwater.tak");
            OA_CHECK(files.size() == 1);
            if (!files.empty()) {
                OA_CHECK(files.front() == saves / name / "highwater.tak");
                OA_CHECK(text_of(files.front()) == (name == "Rex" ? "installed" : "local"));
            }
        }
    }
    // A save the player has under other capitals stays the only one of its name.
    for (const auto& target : {added, staged}) {
        const auto sam = target / "Saves" / "Sam";
        OA_CHECK(std::distance(fs::directory_iterator(sam), fs::directory_iterator{}) == 2);
        const auto kept = players::files_of({target / "Saves", {}}, "Sam", "mission.sav");
        OA_CHECK(kept.size() == 1 && text_of(kept.front()) == "my own");
    }
    // The result names the files in place. Where a disk ignores case, either spelling does.
    OA_CHECK(copied.size() == 4);
    std::error_code missing;
    for (const auto* path : {"SavedGames/Rex/highwater.tak", "Saves/Sam/highwater.tak"})
        OA_CHECK(std::count_if(copied.begin(), copied.end(), [&](const auto& file) {
                     return fs::equivalent(staged / file.path, staged / path, missing);
                 }) == 1);
}

/// Keeps the player's folder at each step of a copy, or stops the copy at one.
struct KeptSteps {
    fs::path player{};
    fs::path kept{}; ///< where the folders are kept; empty to keep none
    std::size_t count{};
    std::size_t stop_at{}; ///< the report that stops the copy, from 1; 0 for none
    std::atomic<bool> stop{};
};

/// Copies a folder a few bytes at a time and keeps the steps. Reports go to the steps alone.
///
/// @param source the installation
/// @param steps the player's folder, and what is kept of it
/// @param[out] copied the files in place
/// @return how the copy ended
oa::app::CopyResult
copy_in_steps(const fs::path& source, KeptSteps& steps, std::vector<KingdomsCopiedFile>& copied) {
    std::string error;
    const auto open = open_kingdoms_place(source, KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    oa::app::CopyRequest request;
    request.user_folder = steps.player;
    request.chunk_bytes = 4;
    request.stop = &steps.stop;
    request.progress_context = &steps;
    request.on_progress = [](void* context, const oa::app::CopyProgress&) {
        auto& at = *static_cast<KeptSteps*>(context);
        if (++at.count == at.stop_at)
            at.stop.store(true);
        if (!at.kept.empty())
            oa::test::copy_folder(at.player, at.kept / std::to_string(at.count));
    };
    return copy_kingdoms_to_player(*open, request, copied);
}

/// Goes on with a copy that ended, once after the clearing of a new start and once without
/// it, and checks that the player's folder is the same as after a copy nothing ended.
///
/// @param source the installation
/// @param player the player's folder as the copy left it
/// @param want what it must hold in the end
void goes_on(const fs::path& source, const fs::path& player, const oa::test::FolderState& want) {
    for (const bool started : {false, true}) {
        KeptSteps steps;
        steps.player = player;
        steps.player += started ? "-started" : "-again";
        oa::test::copy_folder(player, steps.player);
        if (started) {
            drop_unfinished_kingdoms_copy(steps.player);
            OA_CHECK(!fs::exists(steps.player / "Kingdoms.incoming"));
        }
        std::vector<KingdomsCopiedFile> copied;
        const auto status = copy_in_steps(source, steps, copied).status;
        OA_CHECK(status == oa::app::CopyStatus::finished);
        OA_CHECK(oa::test::folder_state(steps.player) == want);
    }
}

/// The setup's copy ended at each of its steps, by a program that closes, by Stop, and by a
/// file that cannot be put in place. The source is never written to.
///
/// @param root a folder this check owns
void interrupted_setup_copy(const fs::path& root) {
    const fs::path source = root / "game";
    for (const auto* name : {"data.hpi", "maps.hpi", "terrain.hpi", "english.hpi", "IPData.hpi"})
        write_bytes(source / name, version_two);
    write_text(source / "Movies" / "own.bik", "a film");
    write_text(source / "SavedGames" / "Mia" / "highwater.tak", "new");
    const auto untouched = oa::test::folder_state(source);
    const auto start = root / "start";
    write_text(start / "Kingdoms" / "SavedGames" / "mine.sav", "a saved game");

    KeptSteps whole;
    whole.player = root / "whole";
    whole.kept = root / "step";
    oa::test::copy_folder(start, whole.player);
    std::vector<KingdomsCopiedFile> copied;
    OA_CHECK(copy_in_steps(source, whole, copied).status == oa::app::CopyStatus::finished);
    const auto want = oa::test::folder_state(whole.player);
    OA_CHECK(copied.size() == 7 && whole.count > copied.size());

    for (std::size_t step = 1; step <= whole.count; ++step) {
        const auto kept = whole.kept / std::to_string(step);
        OA_CHECK(!kingdoms_presence(kingdoms_copy_folder(kept)).runtime_accepts);
        goes_on(source, kept, want);
    }
    // Every file is gathered, and some are in place: the game's own archives go last, and
    // data.hpi, which makes the folder a game, after all of them.
    const auto gathered = whole.kept / std::to_string(whole.count);
    std::ranges::stable_sort(copied, {}, [](const KingdomsCopiedFile& file) {
        return file.path == "data.hpi" ? 2 : file.part == KingdomsPart::base ? 1 : 0;
    });
    for (std::size_t moved = 1; moved < copied.size(); ++moved) {
        const auto player = root / ("moved-" + std::to_string(moved));
        oa::test::copy_folder(gathered, player);
        for (std::size_t index = 0; index < moved; ++index) {
            const auto target = kingdoms_copy_folder(player) / copied[index].path;
            fs::create_directories(target.parent_path());
            fs::rename(player / "Kingdoms.incoming" / copied[index].path, target);
        }
        OA_CHECK(!kingdoms_presence(kingdoms_copy_folder(player)).runtime_accepts);
        goes_on(source, player, want);
    }
    // Stop keeps none of it.
    const auto before = oa::test::folder_state(start);
    for (std::size_t report = 1; report <= whole.count; ++report) {
        KeptSteps stopped;
        stopped.player = root / ("stopped-" + std::to_string(report));
        stopped.stop_at = report;
        oa::test::copy_folder(start, stopped.player);
        const auto status = copy_in_steps(source, stopped, copied).status;
        const bool ended = status == oa::app::CopyStatus::stopped;
        OA_CHECK(ended || report == whole.count);
        OA_CHECK(oa::test::folder_state(stopped.player) == (ended ? before : want));
    }
    // A move that fails leaves no folder that passes for the game, whichever file it was.
    for (const auto* name : {"maps.hpi", "terrain.hpi", "english.hpi"}) {
        KeptSteps blocked;
        blocked.player = root / ("blocked-" + std::string(name));
        oa::test::copy_folder(start, blocked.player);
        const auto game = kingdoms_copy_folder(blocked.player);
        write_text(game / name / "in the way", "a file");
        OA_CHECK(copy_in_steps(source, blocked, copied).status == oa::app::CopyStatus::failed);
        OA_CHECK(!kingdoms_presence(game).runtime_accepts);
        fs::remove_all(game / name);
        goes_on(source, blocked.player, want);
    }
    OA_CHECK(oa::test::folder_state(source) == untouched);
}

/// The setup's copy counts the bytes an earlier one gathered, to the last byte of room, and
/// a copy without room leaves them where they are.
///
/// @param root a folder this check owns
void setup_copy_counts_gathered(const fs::path& root) {
    write_bytes(root / "game" / "data.hpi", version_two);
    write_bytes(root / "game" / "maps.hpi", version_two);
    write_bytes(root / "player" / "Kingdoms.incoming" / "data.hpi", version_two);
    const auto gathered = oa::test::folder_state(root / "player");
    std::string error;
    const auto open = open_kingdoms_place(root / "game", KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    uint64_t room = oa::app::content_copy_margin + 7;
    oa::app::CopyRequest request;
    request.user_folder = root / "player";
    request.free_space_context = &room;
    request.free_space = [](void* context, const fs::path&) {
        return oa::app::FreeSpace{*static_cast<uint64_t*>(context), true};
    };
    std::vector<KingdomsCopiedFile> copied;
    OA_CHECK(
        copy_kingdoms_to_player(*open, request, copied).status == oa::app::CopyStatus::no_space
    );
    OA_CHECK(oa::test::folder_state(root / "player") == gathered);
    ++room;
    OA_CHECK(
        copy_kingdoms_to_player(*open, request, copied).status == oa::app::CopyStatus::finished
    );
}

/// The setup's copy of a disk with no room says so and writes nothing.
void setup_copy_needs_room(const fs::path& root) {
    write_bytes(root / "game" / "data.hpi", version_two);
    std::string error;
    const auto open = open_kingdoms_place(root / "game", KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    oa::app::CopyRequest request;
    request.user_folder = root / "player";
    request.free_space = [](void*, const fs::path&) { return oa::app::FreeSpace{7, true}; };
    std::vector<KingdomsCopiedFile> copied;
    const auto result = copy_kingdoms_to_player(*open, request, copied);
    OA_CHECK(result.status == oa::app::CopyStatus::no_space && !result.error.empty());
    OA_CHECK(!fs::exists(root / "player" / "Kingdoms.incoming"));
    OA_CHECK(!open_kingdoms_place(root, KingdomsPlace::folder, error) && !error.empty());
}

/// The online check lists only strays in the game's own folder. A file
/// wearing the name and size of a shipped archive must also have its bytes.
///
/// @param player scratch player folder
void entry_files(const fs::path& player) {
    const auto game = kingdoms_copy_folder(player);
    const auto missing = check_kingdoms_folder(game, nullptr, nullptr, nullptr, true);
    OA_CHECK(oa::app::stock_files_refusal(missing, player).file == "data.hpi");
    write_bytes(game / "data.hpi", version_two);
    write_bytes(game / "IPData.hpi", version_two);
    write_text(game / "Music" / "track.mp3", "changed music");
    write_text(game / "gog-mod.hpi", std::string(1099, 'x'));
    write_bytes(game / "Ridge.UFO", version_two);
    const auto check = check_kingdoms_folder(game);
    const auto refused = oa::app::stock_files_refusal(check, player);
    OA_CHECK(refused.refused && refused.stray);
    OA_CHECK(refused.file == "Ridge.UFO" && refused.folder == game);
    OA_CHECK(refused.sentence.find("Kingdoms") != std::string::npos);
    OA_CHECK(refused.sentence.find("Ridge.UFO") != std::string::npos);
    OA_CHECK(refused.sentence.find(oa::platform::path_to_utf8(game)) != std::string::npos);
    OA_CHECK(check.bundles.size() == 2);
    if (check.bundles.size() != 2)
        return;
    const auto& strays = check.bundles.front().strays;
    OA_CHECK(strays.size() == 2 && strays.back().name == "gog-mod.hpi");
    OA_CHECK(check.bundles.back().strays.empty());

    oa::app::ContentCheck music;
    auto& tracks = music.bundles.emplace_back();
    tracks.id = "kingdoms-music";
    tracks.differing.push_back({"Music/track.mp3"});
    tracks.files_differ = 1;
    OA_CHECK(!oa::app::stock_files_refusal(music, player).refused);
}

/// The reference install's parts match their known bytes after the setup's copy.
void reference_setup_copy(const fs::path& install, const fs::path& player) {
    Reports reports;
    std::vector<KingdomsCopiedFile> copied;
    std::string error;
    const auto open = open_kingdoms_place(install, KingdomsPlace::folder, error);
    OA_CHECK(open != nullptr);
    oa::app::CopyRequest request;
    request.user_folder = player;
    request.on_progress = report_copy;
    request.progress_context = &reports;
    OA_CHECK(
        copy_kingdoms_to_player(*open, request, copied).status == oa::app::CopyStatus::finished
    );
    const auto check = check_kingdoms_copy(kingdoms_copy_folder(player), copied);
    OA_CHECK(check.bundles.size() == 7);
    for (const auto& part : check.bundles)
        OA_CHECK(part.files_differ == 0);
    const auto game = kingdoms_copy_folder(player);
    const auto later = check_kingdoms_folder(game);
    OA_CHECK(!oa::app::stock_files_refusal(later, player).refused);
    OA_CHECK(later.bundles.size() == 2);
    for (const auto& bundle : later.bundles)
        OA_CHECK(bundle.file_count > 0 && bundle.files_differ == 0);
    const auto start = check_kingdoms_at_start(game, nullptr);
    OA_CHECK(start.files_hashed == 0 && !oa::app::content_notice_due(start));
    const auto online = [&] {
        return check_kingdoms_folder(game, nullptr, nullptr, nullptr, true);
    };
    // A battle asks again at every report. Files that stand as they were are
    // not read again, and one that changed is.
    const auto old = fs::file_time_type::clock::now() - std::chrono::hours(1);
    for (const auto& entry : fs::directory_iterator(game))
        if (entry.is_regular_file())
            fs::last_write_time(entry.path(), old);
    const auto first = online();
    OA_CHECK(first.files_hashed > 0);
    OA_CHECK(!oa::app::stock_files_refusal(first, player).refused);
    const auto again = online();
    OA_CHECK(again.files_hashed == 0);
    OA_CHECK(!oa::app::stock_files_refusal(again, player).refused);
    const auto map_archive = game / "maps.hpi";
    const std::string shipped = text_of(map_archive);
    std::string altered = shipped;
    altered.back() = static_cast<char>(altered.back() ^ 1);
    write_text(map_archive, altered);
    OA_CHECK(oa::app::stock_files_refusal(online(), player).file == "maps.hpi");
    write_text(map_archive, shipped);
    OA_CHECK(!oa::app::stock_files_refusal(online(), player).refused);
    // The copy can have other tracks. A partial expansion must still
    // fail, before spending time reading every archive.
    OA_CHECK(fs::remove(game / "Music" / "track1.wav"));
    write_text(game / "Music" / "track1.wav", "changed music");
    OA_CHECK(!oa::app::stock_files_refusal(online(), player).refused);
    OA_CHECK(fs::remove(game / "IPMissions.hpi"));
    const auto partial = online();
    OA_CHECK(partial.files_hashed == 0);
    OA_CHECK(oa::app::stock_files_refusal(partial, player).file == "IPMissions.hpi");
    write_bytes(game / "IPMissions.hpi", version_two);
    const auto refused = oa::app::stock_files_refusal(online(), player);
    OA_CHECK(refused.refused && !refused.stray);
    OA_CHECK(refused.file == "IPMissions.hpi" && refused.folder == game);
    OA_CHECK(refused.sentence.find("Kingdoms") != std::string::npos);
    OA_CHECK(fs::remove(game / "Jersey.hpi"));
    OA_CHECK(oa::app::stock_files_refusal(online(), player).file == "Jersey.hpi");
}

} // namespace

int main(int argc, char** argv) {
    const bool data = oa::test::game_data_requested(argc, argv);
    fs::path install;
    if (data)
        install = oa::test::require_kingdoms_game_directory("the Kingdoms import");
    const fs::path scratch = oa::test::make_scratch_directory("kingdoms-game-files");
    OA_CHECK(kingdoms_copy_fits(far_too_large_bytes, 0));
    OA_CHECK(!kingdoms_copy_fits(far_too_large_bytes + 1, 0));
    OA_CHECK(kingdoms_copy_fits(7, far_too_large_bytes - 7));
    OA_CHECK(!kingdoms_copy_fits(7, far_too_large_bytes - 6));
    OA_CHECK(!kingdoms_copy_fits(1, UINT64_MAX));
    each_part(scratch / "parts");
    both_games(scratch / "search");
    steam_libraries(scratch / "steam");
    bottle_bound(scratch / "bound");
    candidate_cap(scratch / "cap");
    search_here(scratch / "here");
    setup_copy(scratch / "setup");
    changed_place(scratch / "changed");
    unfinished_copy(scratch / "unfinished");
    checked_at_start(scratch / "start");
    entry_files(scratch / "entry");
    setup_copy_needs_room(scratch / "room");
    setup_copy_counts_gathered(scratch / "gathered");
    interrupted_setup_copy(scratch / "interrupted");
    if (data) {
        const bool keep = argc == 4 && std::string_view(argv[2]) == "--copy-to" && *argv[3];
        OA_CHECK(argc == 2 || keep);
        const auto root = keep ? oa::platform::path_from_utf8(argv[3]) : scratch / "reference";
        reference_copy(install, root);
        reference_setup_copy(install, scratch / "setup-reference");
    }
    std::error_code error;
    fs::remove_all(scratch, error);
    return oa::test::check_exit_status();
}

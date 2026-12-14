// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA: Kingdoms import: each part present and absent, a copy the runtime
// accepts, files left out, and a search that lists both games. With --data,
// the reference install is copied and checked the same way. Add --copy-to
// DIR to leave the checked copy in DIR/Kingdoms for a native start.
#include "oa/app/game_files_import.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <span>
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
    quiet.copy[static_cast<std::size_t>(KingdomsPart::movies)] = false;
    const fs::path no_movies = root / "no-movies";
    error.clear();
    OA_CHECK(copy_kingdoms_folder(game, no_movies, quiet, &error));
    OA_CHECK(kingdoms_presence(no_movies).runtime_accepts);
    OA_CHECK(!part_of(kingdoms_presence(no_movies), KingdomsPart::movies).present);
    OA_CHECK(part_of(kingdoms_presence(no_movies), KingdomsPart::music).present);

    error.clear();
    OA_CHECK(!copy_kingdoms_folder(empty, root / "refused", {}, &error));
    OA_CHECK(error == "This folder does not hold a Kingdoms installation.");

    OA_CHECK(kingdoms_source_accepted(KingdomsSourceKind::game_folder));
    OA_CHECK(!kingdoms_source_accepted(KingdomsSourceKind::disk_image));
    OA_CHECK(!kingdoms_source_accepted(KingdomsSourceKind::package));
    OA_CHECK(!kingdoms_source_accepted(KingdomsSourceKind::offline_installer));
    OA_CHECK(!kingdoms_source_accepted(KingdomsSourceKind::demo_installer));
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
    bottle_bound(scratch / "bound");
    candidate_cap(scratch / "cap");
    search_here(scratch / "here");
    if (data) {
        const bool keep = argc == 4 && std::string_view(argv[2]) == "--copy-to" && *argv[3];
        OA_CHECK(argc == 2 || keep);
        const auto root = keep ? oa::platform::path_from_utf8(argv[3]) : scratch / "reference";
        reference_copy(install, root);
    }
    std::error_code error;
    fs::remove_all(scratch, error);
    return oa::test::check_exit_status();
}

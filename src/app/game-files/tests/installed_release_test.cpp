// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A copy of the folders a 0.7 release leaves, written as those folders were
// written. The engine's own lookups find the preferences, the saved games and
// the imported files. The copy is not computed from the game record, and it
// is byte for byte the same afterwards.
#include "oa/app/game_files/content_copy.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/content_bundles/record.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace {

namespace fs = std::filesystem;
namespace preferences = oa::platform::preferences;
namespace installs = oa::platform::game_installs;

/// Writes `text` to `file`, making the folders.
///
/// @param file the file
/// @param text its bytes
void write_text(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
    OA_CHECK(static_cast<bool>(out));
}

/// Reads a file's bytes.
///
/// @param file the file
/// @return its bytes
[[nodiscard]] std::string read_text(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Every regular file under `root`, by its generic path relative to `root`.
///
/// @param root the folder
/// @return the files' bytes
[[nodiscard]] std::map<std::string, std::string> files_of(const fs::path& root) {
    std::map<std::string, std::string> files;
    std::error_code error;
    for (const auto& entry : fs::recursive_directory_iterator(root, error)) {
        if (!entry.is_regular_file())
            continue;
        const auto relative = entry.path().lexically_relative(root).generic_string();
        files.emplace(relative, read_text(entry.path()));
    }
    OA_CHECK(!error);
    return files;
}

/// Quotes paths as a 0.7 preferences file does, including Windows backslashes.
///
/// @param key the preference name
/// @param folder the absolute folder
/// @return the file's bytes
[[nodiscard]] std::string folder_preferences(std::string_view key, const fs::path& folder) {
    std::ostringstream out;
    out << "open-annihilation-preferences 1\n"
        << std::quoted(key) << ' ' << std::quoted(oa::platform::path_to_utf8(folder)) << '\n';
    return out.str();
}

/// Writes one home folder as a 0.7 release left it: macOS, Windows and Linux
/// beside one Documents tree, a managed copy, the demo and an expansion.
///
/// @param home the copied home folder
/// @param game the game folder the preferences name
/// @param moved the player's folder a second preferences file names
void write_release(const fs::path& home, const fs::path& game, const fs::path& moved) {
    const std::string preferences = folder_preferences("open-annihilation.game-directory", game);
    write_text(
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" /
            "preferences.conf",
        preferences
    );
    write_text(
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" /
            "renderer-state.conf",
        "renderer\n"
    );
    write_text(
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" / "content" /
            "keep.txt",
        "content\n"
    );
    write_text(
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" / "logs" /
            "log.txt",
        "log\n"
    );
    write_text(
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" / "updates" /
            "note.txt",
        "update\n"
    );
    write_text(
        home / "Library" / "Application Support" / "com.coreprime.open-annihilation" / "left.txt",
        "left\n"
    );
    write_text(
        home / "AppData" / "Local" / "CorePrime" / "Open Annihilation" / "preferences.conf",
        preferences
    );
    write_text(home / ".config" / "open-annihilation" / "preferences.conf", preferences);
    write_text(home / ".config" / "user-dirs.dirs", "XDG_DOCUMENTS_DIR=\"$HOME/Documents\"\n");
    write_text(home / ".local" / "share" / "open-annihilation" / "unpacked.txt", "unpacked\n");

    const fs::path user = home / "Documents" / "Open Annihilation";
    write_text(user / "Saves" / "Campaign.SAV", "campaign\n");
    write_text(user / "Saves" / "MyMod" / "Skirmish.SAV", "skirmish\n");
    write_text(user / "Screenshots" / "keep.txt", "shot\n");
    write_text(user / "Films" / "keep.txt", "film\n");
    write_text(user / "Recordings" / "keep.txt", "recording\n");
    write_text(user / "Mods" / "sample.txt", "mod\n");
    write_text(user / "Cache" / "keep.txt", "cache\n");
    write_text(user / "Games" / "totala" / "totala1.hpi", "marker\n");
    write_text(
        user / "Games" / "totala" / ".oa-content",
        "oa-content 1\nbundle totala\nsource /games/Total Annihilation\n"
    );
    write_text(user / "Games" / "totala-demo" / "TADemo.hpi", "demo\n");
    write_text(
        user / "Games" / "totala-demo" / ".oa-content",
        "oa-content 1\nbundle totala-demo\nsource /games/demo\n"
    );
    write_text(user / "Expansions" / "totala" / "campaign" / "ccdata.ccx", "expansion\n");
    write_text(
        user / "Expansions" / "totala" / "campaign" / ".oa-content",
        "oa-content 1\nbundle campaign\nsource /games/cc\n"
    );
    write_text(game / "totala1.hpi", "marker\n");
    write_text(moved / "Saves" / "Moved.SAV", "moved\n");
    write_text(moved / "Saves" / "Deep" / "Nested.SAV", "nested\n");
    write_text(
        home / "moved-preferences.conf", folder_preferences("open-annihilation.user-folder", moved)
    );
}

/// Finds the release's files through the lookups `layout` selects.
///
/// @param layout which platform's folders to resolve
/// @param roots the copied home
/// @param preferences_file the preferences file that layout names
/// @param data the data folder that layout names
/// @param documents the Documents folder
/// @param game the game folder
/// @param home the copied home folder
/// @param moved the moved player folder
void find_release(
    preferences::LocationLayout layout,
    const preferences::LocationRoots& roots,
    const fs::path& preferences_file,
    const fs::path& data,
    const fs::path& documents,
    const fs::path& game,
    const fs::path& home,
    const fs::path& moved
) {
    preferences::use_location_roots(layout, roots);
    OA_CHECK(preferences::default_file() == preferences_file);
    OA_CHECK(preferences::data_directory() == data);
    OA_CHECK(preferences::documents_directory() == documents);
    OA_CHECK(oa::app::preference_file(std::nullopt) == preferences_file);
    OA_CHECK(!read_text(preferences_file).empty());

    const preferences::Values values = preferences::load(preferences::default_file());
    const std::optional<std::string> stored = oa::app::stored_game_directory(values);
    OA_CHECK(stored.has_value());
    if (!stored.has_value())
        return;
    OA_CHECK(oa::platform::path_from_utf8(*stored) == game);
    OA_CHECK(installs::holds_game_archive(game));
    OA_CHECK(read_text(game / "totala1.hpi") == "marker\n");

    const fs::path user = preferences::default_user_folder();
    OA_CHECK(user == documents / "Open Annihilation");
    const fs::path chosen = oa::app::choose_user_folder(std::nullopt, values, user);
    OA_CHECK(chosen == user);

    const fs::path loose = user / std::string(oa::app::saves_folder_name) / "Campaign.SAV";
    OA_CHECK(loose == documents / "Open Annihilation" / "Saves" / "Campaign.SAV");
    OA_CHECK(read_text(loose) == "campaign\n");
    const fs::path nested = oa::app::saves_folder(user, "MyMod") / "Skirmish.SAV";
    OA_CHECK(nested == documents / "Open Annihilation" / "Saves" / "MyMod" / "Skirmish.SAV");
    OA_CHECK(read_text(nested) == "skirmish\n");

    const fs::path games = user / std::string(oa::data::content_bundles::managed_games_folder);
    OA_CHECK(games == documents / "Open Annihilation" / "Games");
    std::string error;
    const oa::app::ContentRecord totala =
        oa::app::read_content_record(games / "totala" / ".oa-content", &error);
    OA_CHECK(error.empty());
    OA_CHECK(totala.valid);
    OA_CHECK(totala.bundle_id == "totala");
    OA_CHECK(installs::holds_game_archive(games / "totala"));
    const oa::app::ContentRecord demo =
        oa::app::read_content_record(games / "totala-demo" / ".oa-content", &error);
    OA_CHECK(demo.valid);
    OA_CHECK(demo.bundle_id == "totala-demo");
    OA_CHECK(read_text(games / "totala-demo" / "TADemo.hpi") == "demo\n");

    const fs::path expansion = user /
                               std::string(oa::data::content_bundles::managed_expansions_folder) /
                               "totala" / "campaign";
    OA_CHECK(expansion == documents / "Open Annihilation" / "Expansions" / "totala" / "campaign");
    const oa::app::ContentRecord campaign =
        oa::app::read_content_record(expansion / ".oa-content", &error);
    OA_CHECK(campaign.valid);
    OA_CHECK(campaign.bundle_id == "campaign");
    OA_CHECK(read_text(expansion / "ccdata.ccx") == "expansion\n");

    const preferences::Values moved_values = preferences::load(home / "moved-preferences.conf");
    const fs::path moved_user = oa::app::choose_user_folder(std::nullopt, moved_values, user);
    OA_CHECK(moved_user == moved);
    OA_CHECK(read_text(moved / "Saves" / "Moved.SAV") == "moved\n");
    OA_CHECK(read_text(moved / "Saves" / "Deep" / "Nested.SAV") == "nested\n");
}

} // namespace

int main() {
    const fs::path temporary =
        fs::temp_directory_path() /
        ("oa-installed-release-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    struct Cleanup {
        fs::path path;

        ~Cleanup() {
            preferences::use_location_roots(preferences::LocationLayout::host);
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{temporary};

    const fs::path home = temporary / "home";
    const fs::path game = temporary / "game";
    const fs::path moved = temporary / "moved";
    write_release(home, game, moved);
    const auto before = files_of(home);

    const fs::path documents = home / "Documents";
    const preferences::LocationRoots roots{
        .application_support = home / "Library" / "Application Support",
        .local_appdata = home / "AppData" / "Local",
        .config_home = home / ".config",
        .data_home = home / ".local" / "share",
        .home = home,
    };
    find_release(
        preferences::LocationLayout::apple,
        roots,
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation" /
            "preferences.conf",
        home / "Library" / "Application Support" / "net.coreprime.open-annihilation",
        documents,
        game,
        home,
        moved
    );
    OA_CHECK(
        read_text(
            home / "Library" / "Application Support" / "net.coreprime.open-annihilation" /
            "content" / "keep.txt"
        ) == "content\n"
    );
    OA_CHECK(
        read_text(
            home / "Library" / "Application Support" / "com.coreprime.open-annihilation" /
            "left.txt"
        ) == "left\n"
    );
    find_release(
        preferences::LocationLayout::windows,
        roots,
        home / "AppData" / "Local" / "CorePrime" / "Open Annihilation" / "preferences.conf",
        home / "AppData" / "Local" / "CorePrime" / "Open Annihilation",
        documents,
        game,
        home,
        moved
    );
    find_release(
        preferences::LocationLayout::linux,
        roots,
        home / ".config" / "open-annihilation" / "preferences.conf",
        home / ".local" / "share" / "open-annihilation",
        documents,
        game,
        home,
        moved
    );
    OA_CHECK(
        read_text(home / ".local" / "share" / "open-annihilation" / "unpacked.txt") == "unpacked\n"
    );

    // Only the earlier Application Support name: the engine's lookup is what
    // renames it, and the preferences bytes survive. This tree is not the
    // 0.7 copy above.
    const fs::path earlier = temporary / "earlier-support";
    write_text(earlier / "com.coreprime.open-annihilation" / "preferences.conf", "earlier-only\n");
    const std::string earlier_bytes =
        read_text(earlier / "com.coreprime.open-annihilation" / "preferences.conf");
    const fs::path settled = preferences::apple_data_directory(earlier);
    OA_CHECK(read_text(settled / "preferences.conf") == earlier_bytes);
    OA_CHECK(settled.filename() == "net.coreprime.open-annihilation");

    OA_CHECK(files_of(home) == before);
    return oa::test::check_exit_status();
}

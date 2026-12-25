// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The players of the engine's own folder and of the game's installation:
// their list, their files and their deletion.
#include "oa/kingdoms/ui/frontend/player_folders.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <fstream>
#include <iterator>

namespace {

namespace fs = std::filesystem;
namespace players = oa::kingdoms::ui::frontend::players;
using Names = std::vector<std::string>;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
    out.close();
    OA_CHECK(out.good());
    OA_CHECK(fs::file_size(file) == text.size());
}

std::string read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    OA_CHECK(in.is_open());
    return {std::istreambuf_iterator<char>(in), {}};
}

/// Both places make one list, in the order of the alphabet and without hidden names.
void one_list(const fs::path& home) {
    const players::Folders folders{home / "Saves", home / "game" / "SavedGames"};
    OA_CHECK(players::names(folders).empty());
    OA_CHECK(players::names({}).empty());
    for (const char* name : {"zoe", "Berta", ".removed-9"})
        fs::create_directories(folders.own / name);
    for (const char* name : {"carl van dyke", "ZOE", "aaron", ".hidden", "Dora"})
        fs::create_directories(folders.installed / name);
    write(folders.own / "battle.tak", "a skirmish");
    write(folders.installed / "loose.tak", "a file");
    OA_CHECK((players::names(folders) == Names{"Aaron", "Berta", "Carl Van Dyke", "Dora", "Zoe"}));
    OA_CHECK((players::names({folders.own, {}}) == Names{"Berta", "Zoe"}));

    Names list{"Aaron", "Berta", "Zoe"};
    players::add_name(list, "mia");
    players::add_name(list, "BERTA");
    OA_CHECK((list == Names{"Aaron", "Berta", "Mia", "Zoe"}));
}

/// A name finds its folder in any case, and one that no folder can have makes none.
void folders_of_names(const fs::path& home) {
    const auto saves = home / "New" / "Saves";
    OA_CHECK(players::make_folder(saves, "walk"));
    OA_CHECK(fs::is_directory(saves / "walk"));
    OA_CHECK(players::make_folder(saves, "Walk"));
    OA_CHECK((players::names({saves, {}}) == Names{"Walk"}));
    OA_CHECK(fs::equivalent(players::folder_of(saves, "WALK"), saves / "walk"));
    OA_CHECK(players::folder_of(saves, "Mia") == saves / "Mia");
    for (const char* name : {"", ".", "..", ".mia", "a/b", "a\\b", "c:", "mia ", "mia.", "a?"})
        OA_CHECK(!players::make_folder(saves, name));
    OA_CHECK(std::distance(fs::directory_iterator(saves), fs::directory_iterator{}) == 1);
    write(home / "file", "not a folder");
    OA_CHECK(!players::make_folder(home / "file", "Mia"));
    OA_CHECK(!players::plain_folder(home / "file"));
}

/// Both places have a player of one name. The files stay apart, and deleting the
/// player keeps every file while the name goes from the list.
void one_name_in_both(const fs::path& home) {
    const players::Folders folders{home / "Saves", home / "SavedGames"};
    write(folders.own / "Walk" / "highwater.tak", "ours");
    write(folders.installed / "WALK" / "Highwater.TAK", "the original's");
    write(folders.installed / "Olga" / "highwater.tak", "Olga's");
    const auto files = players::files_of(folders, "walk", "highwater.tak");
    OA_CHECK(files.size() == 2);
    if (files.size() == 2) {
        OA_CHECK(read(files[0]) == "ours");
        OA_CHECK(read(files[1]) == "the original's");
    }
    OA_CHECK(players::files_of(folders, "walk", "other.tak").empty());
    OA_CHECK(
        fs::equivalent(players::installed_folder_of(folders, "walk"), folders.installed / "WALK")
    );
    OA_CHECK(players::installed_folder_of({folders.own, {}}, "walk").empty());
    OA_CHECK(players::files_of(folders, "Olga", "highwater.tak").size() == 1);

    OA_CHECK(players::remove_player(folders, "Walk"));
    OA_CHECK((players::names(folders) == Names{"Olga"}));
    OA_CHECK(players::files_of(folders, "Walk", "highwater.tak").empty());
    OA_CHECK(players::installed_folder_of(folders, "Walk").empty());
    OA_CHECK(read(folders.own / ".removed-1" / "Walk" / "highwater.tak") == "ours");
    OA_CHECK(read(folders.installed / "WALK" / "Highwater.TAK") == "the original's");

    // Only the installation has Olga.
    OA_CHECK(players::remove_player(folders, "Olga"));
    OA_CHECK(players::names(folders).empty());
    OA_CHECK(read(folders.installed / "Olga" / "highwater.tak") == "Olga's");
    OA_CHECK(fs::is_directory(folders.own / ".removed-2" / "Olga"));

    // A new player of that name starts afresh, and can be deleted again.
    OA_CHECK(players::make_folder(folders.own, "Olga"));
    OA_CHECK((players::names(folders) == Names{"Olga"}));
    OA_CHECK(players::files_of(folders, "Olga", "highwater.tak").empty());
    OA_CHECK(players::remove_player(folders, "Olga"));
    OA_CHECK(players::names(folders).empty());

    // A name typed and never used has nothing to delete.
    OA_CHECK(players::remove_player(folders, "Nobody"));
    OA_CHECK(!fs::exists(folders.own / ".removed-4"));
    OA_CHECK(!players::retire_folder(folders.own, "Nobody"));
    OA_CHECK(players::retire_folder({}, "Nobody"));
}

/// The first deletion comes before the engine has a folder of its own.
void first_deletion(const fs::path& home) {
    const players::Folders folders{home / "none" / "Saves", home / "SavedGames"};
    fs::create_directories(folders.installed / "Olga");
    OA_CHECK(players::remove_player(folders, "olga"));
    OA_CHECK(players::names(folders).empty());
    OA_CHECK(fs::is_directory(folders.installed / "Olga"));
}

} // namespace

int main() {
    const auto scratch = oa::test::make_scratch_directory("player-folders");
    one_list(scratch / "list");
    folders_of_names(scratch / "names");
    one_name_in_both(scratch / "both");
    first_deletion(scratch / "first");
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}

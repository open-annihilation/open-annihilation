// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each game's row tells the start-up: which demo a start plays, and what
// the game files screen leaves out.
#include "game_locate.hpp"
#include "startup_stand_ins.hpp"

#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace {

using namespace oa::app;
using Slot = oa::ui::library::GameSlot;
namespace fs = std::filesystem;

/// Both games and both demos, each in a folder of its own name.
GameFolders everything() {
    GameFolders folders;
    folders[Slot::totala] = "ta";
    folders[Slot::totala_demo] = "ta-demo";
    folders[Slot::kingdoms] = "kingdoms";
    folders[Slot::kingdoms_demo] = "kingdoms-demo";
    folders.found(GameId::totala).managed = true;
    return folders;
}

/// Asks a game's row whether a start plays its demo.
bool plays_demo(GameId game, const UnpickedStart& start) {
    const GameRow& row = game_row(game);
    return row.starts_demo(row, everything(), start);
}

void totala_plays_the_demo_it_is_given_or_played_last() {
    const GameId game = GameId::totala;
    OA_CHECK(plays_demo(game, {.demo_last = true}));
    OA_CHECK(!plays_demo(game, {}));
    OA_CHECK(plays_demo(game, {.folder = "ta-demo"}));
    OA_CHECK(plays_demo(game, {.folder = "ta-demo", .named = true}));
    // A folder named for this start comes before what was played last.
    OA_CHECK(!plays_demo(game, {.folder = "ta", .demo_last = true}));
}

void kingdoms_plays_the_demo_a_named_folder_holds() {
    const GameId game = GameId::kingdoms;
    const fs::path root = oa::test::make_scratch_directory("game-rows");
    const fs::path full = root / "full";
    const fs::path other = root / "other";
    fs::create_directories(full);
    fs::create_directories(other);
    // The first bytes of an archive of the version Kingdoms reads.
    constexpr char archive[] = {'H', 'A', 'P', 'I', 0, 0, 2, 0};
    std::ofstream(full / "data.hpi", std::ios::binary).write(archive, sizeof archive);

    OA_CHECK(plays_demo(game, {.demo_last = true}));
    OA_CHECK(!plays_demo(game, {}));
    OA_CHECK(!plays_demo(game, {.named = true}));
    OA_CHECK(plays_demo(game, {.folder = other, .named = true}));
    OA_CHECK(!plays_demo(game, {.folder = full, .named = true}));
    // With no `--game` the folder is not Kingdoms'.
    OA_CHECK(!plays_demo(game, {.folder = other}));
    fs::remove_all(root);
}

void the_demo_played_last_is_still_there() {
    GameFolders folders = everything();
    OA_CHECK(demo_last_played(folders, GameId::totala, "totala-demo"));
    OA_CHECK(!demo_last_played(folders, GameId::totala, "totala"));
    OA_CHECK(!demo_last_played(folders, GameId::totala, "kingdoms-demo"));
    OA_CHECK(demo_last_played(folders, GameId::kingdoms, "kingdoms-demo"));
    OA_CHECK(!demo_last_played(folders, GameId::kingdoms, ""));
    folders[Slot::kingdoms_demo].clear();
    OA_CHECK(!demo_last_played(folders, GameId::kingdoms, "kingdoms-demo"));
}

void the_game_files_screen_leaves_out_only_that_game() {
    GameFolders folders = everything();
    fs::path named = "given";
    leave_out_full_install(folders, GameId::totala, named);
    OA_CHECK(folders[Slot::totala].empty());
    OA_CHECK(!folders.found(GameId::totala).managed);
    OA_CHECK(folders[Slot::totala_demo] == "ta-demo");
    OA_CHECK(folders[Slot::kingdoms] == "kingdoms");
    OA_CHECK(named.empty());

    folders = everything();
    named = "given";
    leave_out_full_install(folders, GameId::kingdoms, named);
    OA_CHECK(folders[Slot::kingdoms].empty());
    OA_CHECK(folders[Slot::kingdoms_demo] == "kingdoms-demo");
    OA_CHECK(folders[Slot::totala] == "ta");
    OA_CHECK(folders.found(GameId::totala).managed);
    OA_CHECK(named == "given");
}

void a_choice_names_its_game() {
    OA_CHECK(game_chosen(StartChoice::totala) == GameId::totala);
    OA_CHECK(game_chosen(StartChoice::kingdoms) == GameId::kingdoms);
    OA_CHECK(game_chosen(StartChoice::ask) == GameId::totala);
}

/// Settings starts Kingdoms again from a folder chosen for it, and leaves
/// Total Annihilation's for its next start.
void a_folder_chosen_in_settings() {
    OA_CHECK(game_row(GameId::kingdoms).restarts_on_folder);
    OA_CHECK(!game_row(GameId::totala).restarts_on_folder);
}

} // namespace

int main() {
    totala_plays_the_demo_it_is_given_or_played_last();
    kingdoms_plays_the_demo_a_named_folder_holds();
    the_demo_played_last_is_still_there();
    the_game_files_screen_leaves_out_only_that_game();
    a_choice_names_its_game();
    a_folder_chosen_in_settings();
    return oa::test::check_exit_status();
}

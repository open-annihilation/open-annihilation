// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each game's row tells the start-up: which demo a start plays, and what
// the game files screen leaves out.
#include "game_locate.hpp"
#include "startup_stand_ins.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/setup_before_game.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/scratch_directory.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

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

/// Writes a file, making the folders above it.
void write_file(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    const std::vector<uint8_t> bytes(text.begin(), text.end());
    OA_CHECK(oa::platform::replace_file(path, bytes, nullptr));
}

/// Waits for the copying step's copy to end.
oa::ui::first_run::CopyView finished_copy() {
    oa::ui::first_run::CopyView view;
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    do {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        static_cast<void>(setup_pull_copy(view));
    } while (view.running && std::chrono::steady_clock::now() < limit);
    return view;
}

/// Kingdoms' places are rows of the game step and its copy fills the copying
/// step, as Total Annihilation's do.
void kingdoms_is_copied_on_the_setup_steps() {
    namespace first_run = oa::ui::first_run;
    constexpr std::string_view archive("HAPI\0\0\2\0", 8);
    const fs::path root = oa::test::make_scratch_directory("game-rows-copy");
    const fs::path game = root / "disc" / "Total Annihilation Kingdoms";
    const fs::path player = root / "player";
    for (const char* name : {"data.hpi", "maps.hpi", "IPData.hpi", "IPMissions.hpi"})
        write_file(game / name, archive);
    write_file(game / "Movies" / "own.bik", "a film");

    const GameRow& row = game_row(GameId::kingdoms);
    first_run::GameOffer offer;
    offer_game(GameId::kingdoms, offer);
    first_run::choose_how(offer, first_run::How::copy);
    OA_CHECK(!first_run::offer_ready(offer));
    Gathered gathered;
    row.gather({.player = player, .chosen = {root / "disc"}}, offer, gathered);
    OA_CHECK(offer.sources.empty());
    row.gather({.player = player, .chosen = {game}}, offer, gathered);
    OA_CHECK(offer.sources.size() == 1 && first_run::offer_ready(offer));
    if (offer.sources.size() != 1)
        return;
    const first_run::GameSource& place = offer.sources.front();
    OA_CHECK(place.title == "Total Annihilation Kingdoms");
    OA_CHECK(place.mark == first_run::SourceMark::folder && place.footnote == "38 B");
    std::vector<std::string> parts;
    for (const first_run::SourceChip& chip : place.chips)
        parts.push_back(chip.name);
    OA_CHECK(
        parts == std::vector<std::string>({"Total Annihilation: Kingdoms", "Iron Plague", "Movies"})
    );
    // The same place again is the same row.
    row.gather({.player = player, .chosen = {game}}, offer, gathered);
    OA_CHECK(offer.sources.size() == 1);

    OA_CHECK(row.copy({.player = player, .offer = &offer}));
    first_run::CopyView view = finished_copy();
    OA_CHECK(view.checked && !view.running);
    OA_CHECK(view.title == "Copying Total Annihilation: Kingdoms");
    OA_CHECK(view.destination == "To Documents › Open Annihilation › Kingdoms");
    // One file of the five matches: the film.
    OA_CHECK(view.from == "Total Annihilation Kingdoms" && view.overall == "1 of 5 · 20%");
    OA_CHECK(view.done == 200 && view.whole == 1000);
    OA_CHECK(view.bundles.size() == 3);
    if (view.bundles.size() == 3) {
        OA_CHECK(view.bundles[0].name == "Total Annihilation: Kingdoms");
        // These archives are not Kingdoms' own, and the film has none to compare with.
        OA_CHECK(view.bundles[0].phase == first_run::CopyPhase::differ);
        OA_CHECK(view.bundles[2].name == "Movies" && view.bundles[2].done == 1000);
        OA_CHECK(view.bundles[2].phase == first_run::CopyPhase::done);
    }
    const fs::path copied = player / "Kingdoms";
    OA_CHECK(row.present(copied) && fs::exists(copied / "Movies" / "own.bik"));

    // Back on the game step after a cancelled check, the same place copies nothing
    // again: what is in place is checked. A film changed since then differs.
    write_file(copied / "Movies" / "own.bik", "a fool");
    OA_CHECK(row.copy({.player = player, .offer = &offer}));
    view = finished_copy();
    OA_CHECK(view.checked && !first_run::copy_failed(view) && view.bundles.size() == 3);
    if (view.bundles.size() == 3)
        OA_CHECK(view.bundles[2].phase == first_run::CopyPhase::differ);

    // The player's own copy is no place to copy from.
    first_run::GameOffer own;
    offer_game(GameId::kingdoms, own);
    row.gather({.player = player, .chosen = {copied}}, own, gathered);
    OA_CHECK(own.sources.empty());

    // A place that cannot be read says why, and copies nothing.
    fs::remove(game / "data.hpi");
    OA_CHECK(row.copy({.player = root / "second", .offer = &offer}));
    view = finished_copy();
    OA_CHECK(first_run::copy_failed(view));
    OA_CHECK(view.verdict == "This folder does not hold a Kingdoms installation.");
    OA_CHECK(!fs::exists(root / "second" / "Kingdoms"));
    setup_stop_join();
    fs::remove_all(root);
}

/// The place the chooser in the game's window is told to answer with.
fs::path place_answered;

/// What the chooser was last asked for.
PlaceAsk place_asked;

/// Locates a game where no folder dialog opens, as in Steam's Game Mode.
Located locate_without_dialog(
    GameId game, LocateFor why, const LocateRequest& request, const fs::path& place
) {
    SDL_setenv_unsafe("SteamGamepadUI", "1", 1);
    place_answered = place;
    place_asked = {};
    answer_place = [](const PlaceAsk& ask) {
        place_asked = ask;
        OA_CHECK(!ask.wanted.empty() && !ask.refusal.empty());
        return ask.accepts(place_answered) ? place_answered : fs::path{};
    };
    Located found = locate_game(game, why, request);
    answer_place = nullptr;
    SDL_unsetenv_unsafe("SteamGamepadUI");
    return found;
}

/// With no folder dialog, the chooser in the window gives either game a place to copy from,
/// and a copy that fails says why in the player's language.
void another_place_is_located_without_a_dialog() {
    namespace first_run = oa::ui::first_run;
    namespace languages = oa::data::languages;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("game rows", 64, 64, SDL_WINDOW_HIDDEN);
    OA_CHECK(window != nullptr);
    const fs::path root = oa::test::make_scratch_directory("game-rows-place");
    const fs::path player = root / "player";
    const Options options;
    // Each is its game's archive by its name and size, and Kingdoms' by its first bytes too.
    write_file(root / "TA" / "totala1.hpi", "");
    fs::resize_file(root / "TA" / "totala1.hpi", 32311035);
    write_file(root / "TAK" / "data.hpi", std::string_view("HAPI\0\0\2\0", 8));
    fs::resize_file(root / "TAK" / "data.hpi", 51735874);

    languages::InterfaceText french;
    OA_CHECK(french.add(
        "[This folder does not hold a Kingdoms installation.]\n{\nfr=Rien ici.;\n}\n"
        "[the folder could not be read]\n{\nfr=dossier illisible;\n}\n"
        "[The game could not be copied into Open Annihilation: {problem}.]\n"
        "{\nfr=Pas de copie : {problem}.;\n}\n"
    ));
    const auto locate = [&](GameId game, const char* own, const char* other, const char* why) {
        first_run::GameOffer offer;
        offer_game(game, offer);
        first_run::choose_how(offer, first_run::How::copy);
        const LocateRequest request{
            .options = &options, .window = window, .player = player, .offer = &offer
        };
        OA_CHECK(!locate_without_dialog(game, LocateFor::copy, request, root / other).added);
        OA_CHECK(offer.sources.empty());
        OA_CHECK(locate_without_dialog(game, LocateFor::copy, request, root / own).added);
        OA_CHECK(place_asked.files);
        OA_CHECK(offer.sources.size() == 1 && first_run::offer_ready(offer));
        if (offer.sources.size() != 1)
            return;
        // The place is gone by the time it is copied.
        fs::remove_all(root / own);
        languages::set_interface_language(&french, *languages::find_by_tag("fr"));
        OA_CHECK(game_row(game).copy({.player = player, .offer = &offer}));
        const first_run::CopyView view = finished_copy();
        languages::set_interface_language(nullptr, languages::english());
        OA_CHECK(first_run::copy_failed(view) && view.verdict == why);
        setup_stop_join();
    };
    write_file(root / "none" / "readme.txt", "no game");
    // To play Kingdoms where it is, the same chooser takes its folder and no installer.
    const LocateRequest in_place{.options = &options, .window = window, .player = player};
    const auto play = [&](const char* place) {
        return locate_without_dialog(GameId::kingdoms, LocateFor::play, in_place, root / place);
    };
    OA_CHECK(play("TAK").folder == root / "TAK");
    OA_CHECK(place_asked.game == "kingdoms" && !place_asked.files);
    const Located refused = play("none");
    OA_CHECK(refused.folder.empty() && refused.problem.empty());
    locate(GameId::totala, "TA", "TAK", "Pas de copie : dossier illisible.");
    locate(GameId::kingdoms, "TAK", "none", "Rien ici.");
    fs::remove_all(root);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

/// The registry whose packs the language step offers, in the state given.
oa::app::content::Snapshot core_prime(bool fetched, bool refreshing, std::string error) {
    oa::app::content::RegistryView view;
    view.registry.descriptor.id = "coreprime";
    if (fetched)
        view.catalogue = std::make_shared<const oa::data::catalogue::Catalogue>();
    view.refreshing = refreshing;
    view.last_error = std::move(error);
    oa::app::content::Snapshot snapshot;
    snapshot.registries.push_back(std::move(view));
    return snapshot;
}

/// A first start with no catalogue is still reading one, until the fetch ends.
void the_language_step_waits_for_its_catalogue() {
    using oa::ui::first_run::CatalogueNote;
    const auto note = [](const oa::app::content::Snapshot& snapshot) {
        return setup_catalogue_note(&snapshot, true, false);
    };
    OA_CHECK(note(core_prime(false, true, "")) == CatalogueNote::reading);
    OA_CHECK(note(core_prime(false, false, "no answer")) == CatalogueNote::unread);
    OA_CHECK(note(core_prime(false, true, "no answer")) == CatalogueNote::reading);
    OA_CHECK(note(core_prime(true, true, "")) == CatalogueNote::none);
    OA_CHECK(setup_catalogue_note(nullptr, true, false) == CatalogueNote::unread);
}

} // namespace

int main() {
    totala_plays_the_demo_it_is_given_or_played_last();
    kingdoms_plays_the_demo_a_named_folder_holds();
    the_demo_played_last_is_still_there();
    the_game_files_screen_leaves_out_only_that_game();
    a_choice_names_its_game();
    a_folder_chosen_in_settings();
    kingdoms_is_copied_on_the_setup_steps();
    another_place_is_located_without_a_dialog();
    the_language_step_waits_for_its_catalogue();
    return oa::test::check_exit_status();
}

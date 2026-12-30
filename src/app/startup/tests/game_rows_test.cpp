// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each game's row tells the start-up: which demo a start plays, and what
// the game files screen leaves out. How a copy is counted on the setup's steps.
#include "copy_progress.hpp"
#include "oa/app/startup/game_locate.hpp"
#include "startup_stand_ins.hpp"
#include "oa/app/content/service.hpp"
#include "oa/app/startup/setup_before_game.hpp"

#include "oa/data/content_bundles.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/environment.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/library/games.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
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
    folders[oa::ui::library::slot_of(oa::platform::GameId::totala, false)] = "ta";
    folders[oa::ui::library::slot_of(oa::platform::GameId::totala, true)] = "ta-demo";
    folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false)] = "kingdoms";
    folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)] = "kingdoms-demo";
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
    folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)].clear();
    OA_CHECK(!demo_last_played(folders, GameId::kingdoms, "kingdoms-demo"));
}

void the_game_files_screen_leaves_out_only_that_game() {
    GameFolders folders = everything();
    fs::path named = "given";
    leave_out_full_install(folders, GameId::totala, named);
    OA_CHECK(folders[oa::ui::library::slot_of(oa::platform::GameId::totala, false)].empty());
    OA_CHECK(!folders.found(GameId::totala).managed);
    OA_CHECK(folders[oa::ui::library::slot_of(oa::platform::GameId::totala, true)] == "ta-demo");
    OA_CHECK(
        folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false)] == "kingdoms"
    );
    OA_CHECK(named.empty());

    folders = everything();
    named = "given";
    leave_out_full_install(folders, GameId::kingdoms, named);
    OA_CHECK(folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, false)].empty());
    OA_CHECK(
        folders[oa::ui::library::slot_of(oa::platform::GameId::kingdoms, true)] == "kingdoms-demo"
    );
    OA_CHECK(folders[oa::ui::library::slot_of(oa::platform::GameId::totala, false)] == "ta");
    OA_CHECK(folders.found(GameId::totala).managed);
    OA_CHECK(named == "given");
}

/// A start that neither the command line nor the last game settles plays
/// Total Annihilation, also while the player is still to be asked.
void nothing_chosen_plays_the_usual_game() {
    OA_CHECK(game_chosen(std::nullopt) == GameId::totala);
    OA_CHECK(game_chosen(GameId::kingdoms) == GameId::kingdoms);
    OA_CHECK(game_chosen(choose_start({}, std::nullopt, true, true)) == GameId::totala);
    OA_CHECK(game_chosen(choose_start({}, std::nullopt, true, false)) == GameId::totala);
    OA_CHECK(game_chosen(choose_start({}, GameId::kingdoms, true, true)) == GameId::kingdoms);
}

void each_game_has_two_rows_in_the_library() {
    namespace library = oa::ui::library;
    for (const GameId game : all_games) {
        const GameRow& row = game_row(game);
        OA_CHECK(row.game == game);
        OA_CHECK(library::game_of(row.full()) == game && library::game_of(row.demo()) == game);
        OA_CHECK(library::slot_game_id(static_cast<std::size_t>(row.full())) == row.token());
        OA_CHECK(library::slot_game_id(static_cast<std::size_t>(row.demo())) == row.demo_id());
    }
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

/// Makes a file as long as Kingdoms' own of that name, its new bytes all zero.
///
/// @param file an archive the content table names
/// @return the size
uint64_t lengthen(const fs::path& file) {
    for (const char* bundle : {"kingdoms", "iron-plague"})
        for (const auto& known : oa::data::content_bundles::find_bundle(bundle)->files)
            if (known.copy_name == file.filename().string()) {
                fs::resize_file(file, known.size);
                return known.size;
            }
    OA_CHECK(false);
    return 0;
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
    const uint64_t base_bytes = lengthen(game / "data.hpi") + lengthen(game / "maps.hpi");
    const uint64_t plague_bytes = lengthen(game / "IPData.hpi") + lengthen(game / "IPMissions.hpi");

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
    OA_CHECK(
        place.mark == first_run::SourceMark::folder && place.bytes == base_bytes + plague_bytes + 6
    );
    std::vector<std::string> parts;
    std::vector<uint64_t> sizes;
    for (const first_run::SourceChip& chip : place.chips) {
        parts.push_back(chip.name);
        sizes.push_back(chip.bytes);
    }
    // Two archives, two more, and the film.
    OA_CHECK(sizes == std::vector<uint64_t>({base_bytes, plague_bytes, 6}));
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
    OA_CHECK(view.ready_title == "Total Annihilation: Kingdoms is ready");
    // The wide classic face needs the short game name at Compact.
    first_run::Session session;
    session.model.step = first_run::Step::copying;
    session.model.copy = view;
    const auto compact = first_run::setup_frame(640, 480, 100, true);
    const auto wide = first_run::setup_frame(1280, 720, 100, true);
    OA_CHECK(first_run::lay_out(session, compact, nullptr).title_text == "TA: Kingdoms is ready");
    OA_CHECK(first_run::lay_out(session, wide, nullptr).title_text == view.ready_title);
    session.model.copy.checked = false;
    session.model.copy.running = true;
    OA_CHECK(first_run::lay_out(session, compact, nullptr).title_text == "Copying TA: Kingdoms");
    OA_CHECK(first_run::lay_out(session, wide, nullptr).title_text == view.title);
    // The bytes are all there; what the check found is the rows' to say.
    const std::string copied_words = first_run::size_words(base_bytes + plague_bytes + 6);
    OA_CHECK(
        view.from == "Total Annihilation Kingdoms" && view.overall == copied_words + " copied"
    );
    OA_CHECK(view.done == view.whole && view.whole == 1000);
    OA_CHECK(view.bundles.size() == 3);
    if (view.bundles.size() == 3) {
        OA_CHECK(view.bundles[0].name == "Total Annihilation: Kingdoms");
        // These archives are not Kingdoms' own, and the film has none to compare with.
        OA_CHECK(view.bundles[0].phase == first_run::CopyPhase::differ);
        OA_CHECK(view.bundles[2].name == "Movies" && view.bundles[2].done == 1000);
        OA_CHECK(view.bundles[0].bytes_done == base_bytes && view.bundles[2].bytes_done == 6);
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

    // An archive at another size copies nothing, and the step asks in Kingdoms' words.
    write_file(root / "changed" / "data.hpi", archive);
    first_run::GameOffer changed;
    offer_game(GameId::kingdoms, changed);
    first_run::choose_how(changed, first_run::How::copy);
    row.gather({.player = root / "third", .chosen = {root / "changed"}}, changed, gathered);
    OA_CHECK(row.copy({.player = root / "third", .offer = &changed}));
    view = finished_copy();
    OA_CHECK(!view.checked && !first_run::copy_failed(view) && !fs::exists(root / "third"));
    OA_CHECK(view.changed.size() == 1 && view.changed.front().name == "data.hpi");
    OA_CHECK(view.changed_title == "Your Kingdoms has been changed");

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

/// A copy as the copying step counts it: the number and the bar count the
/// same bytes, each part fills its own bar over its own size, and a place that
/// gives the parts' files in turn mixes neither.
void a_copy_counts_each_part_by_itself() {
    namespace first_run = oa::ui::first_run;
    first_run::CopyView view;
    view.whole = 1000;
    view.opening = true;
    first_run::CopyBundle base{.name = "Base", .id = "base", .bytes = 200, .whole = 1000};
    first_run::CopyBundle music{.name = "Music", .id = "music", .bytes = 50, .whole = 1000};
    view.bundles = {base, music};
    uint64_t done = 0;
    const auto copied = [&](uint64_t now, std::string_view part) {
        oa::app::CopyProgress progress;
        progress.bytes_done = now;
        progress.bytes_total = 250;
        progress.bundle_id = part;
        oa::app::count_copied(view, progress, done);
        done = now;
    };
    copied(100, "base");
    OA_CHECK(!view.opening && view.done == 400);
    OA_CHECK(view.bundles[0].bytes_done == 100 && view.bundles[0].done == 500);
    OA_CHECK(view.bundles[0].phase == first_run::CopyPhase::copying);
    OA_CHECK(view.bundles[1].phase == first_run::CopyPhase::waiting);
    copied(125, "music");
    OA_CHECK(view.done == 500);
    OA_CHECK(view.bundles[1].bytes_done == 25 && view.bundles[1].done == 500);
    OA_CHECK(view.bundles[0].done == 500);
    OA_CHECK(view.bundles[0].phase == first_run::CopyPhase::copying);
    copied(225, "base");
    OA_CHECK(view.bundles[0].bytes_done == 200 && view.bundles[0].done == 1000);
    copied(250, "music");
    OA_CHECK(view.bundles[0].phase == first_run::CopyPhase::done);
    OA_CHECK(view.done == 1000 && view.bundles[1].done == 1000);
    OA_CHECK(oa::app::setup_copy_line(94'900'000, 303'000'000) == "94.9 MB of 303 MB · 31%");
    OA_CHECK(oa::app::setup_copy_line(0, 1'040'000'000) == "0 bytes of 1.04 GB · 0%");
}

/// The time left is not said before the speed is steady, follows the last ten
/// seconds, and starts again after a pause.
void the_time_left_waits_for_a_steady_speed() {
    constexpr uint64_t second = 1'000'000'000;
    oa::app::CopyRate rate;
    rate.start();
    // The place takes ten seconds to open, which says nothing of the speed.
    for (uint64_t at = 0; at < 10; ++at) {
        rate.note(at * second, 0);
        OA_CHECK(!rate.seconds_left(at * second, 10'000));
    }
    // Slow for a second, then a hundred bytes a second.
    for (uint64_t at = 0; at <= 4; ++at)
        rate.note((10 + at) * second, at == 0 ? 0 : 1 + (at - 1) * 100);
    OA_CHECK(!rate.seconds_left(14 * second, 10'000));
    for (uint64_t at = 5; at <= 14; ++at)
        rate.note((10 + at) * second, 1 + (at - 1) * 100);
    const std::optional<uint32_t> left = rate.seconds_left(24 * second, 2'301);
    OA_CHECK(left && *left == 10);
    rate.start();
    rate.note(100 * second, 1'301);
    rate.note(101 * second, 1'401);
    OA_CHECK(!rate.seconds_left(101 * second, 2'301));
    // A copy of more than it was to copy says nothing.
    OA_CHECK(!rate.seconds_left(120 * second, 1'000));
}

/// The place the chooser in the game's window is told to answer with.
fs::path place_answered;

/// What the chooser was last asked for.
PlaceAsk place_asked;

/// Locates a game with the locator in the window. A folder to play is asked for there only
/// where no folder dialog opens, as in Steam's Game Mode; a place to copy from is always.
Located
locate_in_window(GameId game, LocateFor why, const LocateRequest& request, const fs::path& place) {
    if (why == LocateFor::play)
        oa::test::set_environment("SteamGamepadUI", "1");
    place_answered = place;
    place_asked = {};
    answer_place = [](const PlaceAsk& ask) {
        place_asked = ask;
        OA_CHECK(!ask.wanted.empty() && !ask.refusal.empty());
        // The title is the game's, and no title names a file.
        const std::string_view name = ask.game == "kingdoms" ? "Kingdoms" : "Total Annihilation";
        for (const std::string_view title : {ask.title, ask.dialog_title}) {
            OA_CHECK(title.empty() || title.find(name) != std::string_view::npos);
            OA_CHECK(title.find(".hpi") == std::string_view::npos);
        }
        OA_CHECK(!ask.title.empty() && ask.files == !ask.dialog_title.empty());
        OA_CHECK(!ask.files || ask.title.find("installer") != std::string_view::npos);
        OA_CHECK(!ask.files || ask.dialog_title.find("installer") != std::string_view::npos);
        return ask.accepts(place_answered) ? place_answered : fs::path{};
    };
    Located found = locate_game(game, why, request);
    answer_place = nullptr;
    oa::test::set_environment("SteamGamepadUI", nullptr);
    return found;
}

/// The chooser in the window gives either game a place to copy from, a folder or an installer,
/// and a copy that fails says why in the player's language.
void another_place_is_located_in_the_window() {
    namespace first_run = oa::ui::first_run;
    namespace languages = oa::data::languages;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    SDL_Window* window = SDL_CreateWindow("game rows", 64, 64, SDL_WINDOW_HIDDEN);
    OA_CHECK(window != nullptr);
    const fs::path root = oa::test::make_scratch_directory("game-rows-place");
    const fs::path player = root / "player";
    const StartOptions options;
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
        OA_CHECK(!locate_in_window(game, LocateFor::copy, request, root / other).added);
        OA_CHECK(offer.sources.empty());
        OA_CHECK(locate_in_window(game, LocateFor::copy, request, root / own).added);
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
        return locate_in_window(GameId::kingdoms, LocateFor::play, in_place, root / place);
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

} // namespace

int main() {
    totala_plays_the_demo_it_is_given_or_played_last();
    kingdoms_plays_the_demo_a_named_folder_holds();
    the_demo_played_last_is_still_there();
    the_game_files_screen_leaves_out_only_that_game();
    nothing_chosen_plays_the_usual_game();
    each_game_has_two_rows_in_the_library();
    a_folder_chosen_in_settings();
    kingdoms_is_copied_on_the_setup_steps();
    a_copy_counts_each_part_by_itself();
    the_time_left_waits_for_a_steady_speed();
    another_place_is_located_in_the_window();
    return oa::test::check_exit_status();
}

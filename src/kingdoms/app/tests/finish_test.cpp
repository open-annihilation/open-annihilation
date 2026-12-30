// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Play through both monarch outcomes and operate the score panel on the live desktop.
#include "menu_controls.hpp"
#ifdef OA_KINGDOMS_TEST_WINDOW
#include "oa_screens_probe.hpp"
#endif
#include "match_end.hpp"
#include "runtime.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "skirmish.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "saved_bank.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using namespace oa::kingdoms::app;

/// A handoff is refused before mounting files if its owner cannot start the wait.
void check_invalid_finish() {
    using namespace oa::kingdoms;
    auto game = std::make_unique<KingdomsGame>();
    game->finish_clock = -1;
    sim::scenario::mission_state::Mission mission{};
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo info{};
    present::surface::Frame frame(640, 480);
    auto resolve = [](void* p, oa_ref32) -> const KingdomsPlayerInfo& {
        return *static_cast<KingdomsPlayerInfo*>(p);
    };
    app::MatchFinish finish{*game, mission, rules, &info, resolve, {}, frame, "Castle", false};
    // The match draws on, or is gone, while the finish shows its last picture.
    constexpr uint16_t drawn_later = 0x7fff;
    frame.pixels()[0] = drawn_later;
    OA_CHECK(finish.picture.pixels()[0] == 0);
    app::Launch launch;
    launch.headless = launch.skip_intro = launch.mute = true;
    launch.finish = &finish;
    OA_CHECK(app::run(launch, quiet) == 2);
    finish.desktop = std::make_shared<MenuInput>(oa::formats::gui::Widget{});
    finish.resolve = nullptr;
    OA_CHECK(app::run(launch, quiet) == 2);
    finish.resolve = resolve;
    game->finish_clock = 0;
    OA_CHECK(app::run(launch, quiet) == 2);
}

/// A match keeps its own settings record for a vacant seat, and takes the seat's
/// label and empty network id from the room. Occupied seats are left alone.
void vacant_seats_keep_their_labels() {
    using namespace oa::kingdoms;
    const auto room = std::make_unique<KingdomsGame>();
    const auto match = std::make_unique<KingdomsGame>();
    constexpr uint32_t empty_id = 0xffffffff;
    for (size_t i = 0; i < std::size(room->players); ++i) {
        auto& seat = room->players[i];
        seat.occupied = i == 1 || i == 2;
        seat.directplay_id = empty_id;
        seat.player_info = 99;
        const auto label = "Player " + std::to_string(i + 1);
        std::copy(label.begin(), label.end(), seat.name);
        match->players[i].player_info = static_cast<oa_ref32>(i + 1);
    }
    take_vacant_seats(*match, *room);
    for (size_t i = 0; i < std::size(match->players); ++i) {
        const auto& seat = match->players[i];
        const bool vacant = !room->players[i].occupied;
        OA_CHECK(seat.player_info == i + 1);
        OA_CHECK(std::string_view(seat.name) == (vacant ? "Player " + std::to_string(i + 1) : ""));
        OA_CHECK(seat.directplay_id == (vacant ? empty_id : 0));
    }
}

/// A run of the game without a window, driven by the events a player's input makes.
struct Play {
    Runtime run{quiet};
    oa::app::GameHooks hooks;

    explicit Play(const char* what) {
        run.folder = oa::test::require_kingdoms_game_directory(what);
        run.headless = run.skip_intro = run.cinema.muted = true;
        run.frame_limit = 100;
        run.seed = 7;
        hooks = run.game_hooks();
    }

    void send(const MenuEvent& event) {
        run.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(&run));
    }

    void click(int x, int y) {
        run.cinema.input.push_back({MenuEvent::Kind::move, x, y});
        run.cinema.input.push_back({MenuEvent::Kind::press, x, y});
        send({MenuEvent::Kind::release, x, y});
    }

    void key(int code) { send({MenuEvent::Kind::key, 0, 0, code}); }

    /// Opens the room from Play the Machine of the main menu.
    bool open_room() {
        click(121, 298);
        return in_room();
    }

    [[nodiscard]] bool in_room() const {
        return run.in_setup && run.skirmish && !run.battle && !run.match;
    }

    /// Moves the map list's selection to a map.
    void choose_map(std::string_view name) {
        key(menu_keys::home);
        for (int i = 0; i < 200 && !same_name(run.setup_battle->map, name); ++i)
            key(menu_keys::down);
        OA_CHECK(same_name(run.setup_battle->map, name));
    }

    /// The room as it is drawn with the pointer on none of its controls.
    std::vector<uint16_t> room_picture() {
        send({MenuEvent::Kind::move, 320, 8});
        const auto& picture = *run.composed;
        return {picture.pixels(), picture.pixels() + picture.pixel_count()};
    }

    [[nodiscard]] bool saw(std::string_view text) const {
        return std::ranges::any_of(run.pending, [&](const auto& line) {
            return line.find(text) != std::string::npos;
        });
    }

    /// Exit and Main Menu of the battle's menu.
    void leave_by_menu() {
        OA_CHECK(hooks.step(&run));
        key(menu_keys::f1);
        OA_CHECK(battle_menu_open(*run.battle));
        click(256, 204);
        click(256, 200);
        OA_CHECK(!run.in_setup && !run.battle && !run.showing_battle);
        OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
    }
};

constexpr int kPlayX = 563, kPlayY = 432;
constexpr int kStartsX = 564, kStartsY = 138;
constexpr int kSideX = 231, kFirstRowY = 70, kRowHeight = 22;

/// Starts a second battle from the room, with another map and another side.
void play_again(Play& play) {
    auto& run = play.run;
    const auto before = run.setup_battle->info[0].side;
    play.choose_map("Adamantine Gate");
    play.click(kSideX, kFirstRowY);
    OA_CHECK(run.setup_battle->info[0].side != before);
    const std::string side =
        run.setup_battle->game.sides[run.setup_battle->info[0].side].nameprefix;
    run.pending.clear();
    // The last stretch of the bar fills before the room gives way to the battle.
    std::vector<uint16_t> bar;
    run.ground.present_loading = [&](const auto& frame) {
        OA_CHECK(!run.showing_battle);
        bar.push_back(frame.pixels()[448 * frame.stride() + 605]);
    };
    play.click(kPlayX, kPlayY);
    run.ground.present_loading = {};
    OA_CHECK(bar.size() > 1 && bar.front() != bar.back());
    OA_CHECK(run.showing_battle && run.battle);
    OA_CHECK(play.saw("Terrain: Adamantine Gate, 192x192 cells"));
    OA_CHECK(play.saw("Seat 0 (local, " + side + ")"));
}

/// Tells whether a room opened again shows what it did before, but for the names of its
/// computers, which are all others.
bool renamed_room(
    const std::vector<uint16_t>& before,
    const std::vector<uint16_t>& again,
    int first_computer,
    int computers
) {
    constexpr int width = 640, left = 64, right = 190;
    const int top = kFirstRowY + first_computer * kRowHeight - kRowHeight / 2;
    std::vector<bool> renamed(static_cast<std::size_t>(computers));
    if (before.size() != again.size())
        return false;
    for (int y = 0; y < static_cast<int>(before.size()) / width; ++y)
        for (int x = 0; x < width; ++x) {
            const auto at = static_cast<std::size_t>(y * width + x);
            if (before[at] == again[at])
                continue;
            if (x < left || x >= right || y < top || y >= top + computers * kRowHeight)
                return false;
            renamed[static_cast<std::size_t>((y - top) / kRowHeight)] = true;
        }
    return std::ranges::all_of(renamed, [](bool row) { return row; });
}

/// The computers' names in the room.
std::vector<std::string> computer_names(const Play& play) {
    constexpr uint8_t computer = 2;
    std::vector<std::string> names;
    for (const auto& seat : play.run.setup_battle->game.players)
        if (seat.occupied && seat.status == computer)
            names.emplace_back(seat.name);
    return names;
}

/// The orders that end the skirmish on Inner Circle, for slot 54 at its fixed start.
///
/// The computer raises its dungeon at (162, 42), beside the road north
/// and the ridge. Victory flies past its buildings and turns on the
/// monarch, which falls at tick 4620. Defeat stops on the ridge: the
/// tower ordered at (161, 55) is destroyed while it is raised, and the
/// king, stepping to (149, 47) alone, falls at tick 4950.
std::vector<MatchMove> deciding_moves(bool win) {
    if (win)
        return {
            {1, 54, 154, 164},
            {1280, 54, 154, 135},
            {1610, 54, 162, 131},
            {1744, 54, 167, 39},
            {2820, 54, 167, 47},
        };
    return {
        {1, 54, 154, 164},
        {1280, 54, 154, 135},
        {1610, 54, 162, 131},
        {2000, 54, 161, 55, "ARAAT"},
        {4200, 54, 149, 47},
    };
}

/// Plays a battle of the room to its end, with the decisive tick left to the live frame pump.
void finish_battle(bool win, bool hurry = false) {
    Play play("the skirmish outcome");
    auto& run = play.run;
    if (!play.hooks.create(&run) || !play.open_room()) {
        OA_CHECK(false);
        return;
    }
    play.choose_map("Inner Circle");
    play.click(kStartsX, kStartsY);
    OA_CHECK(run.setup_battle->rules.random_start_locations == 0);
    const auto before = play.room_picture();
    const auto moves = deciding_moves(win);
    run.ground.moves = moves;
    run.match_ticks = win ? 4619 : 4949;
    play.click(kPlayX, kPlayY);
    if (!run.match_completed || !run.battle) {
        for (const auto& line : run.pending)
            std::cerr << line << '\n';
        OA_CHECK(false);
        return;
    }
    run.match_ticks.reset();
    run.ground.moves = {};
    OA_CHECK(battle_cursor(*run.battle) != wait_cursor_sequence);
    OA_CHECK(play.hooks.step(&run));
    OA_CHECK(run.showing_battle && !run.match);
    OA_CHECK(play.saw(win ? "Victory at tick 4620." : "Defeat at tick 4950."));
    const auto* pixels = run.frame->pixels();
    const std::vector<uint16_t> banner(pixels, pixels + run.frame->pixel_count());
    // The battle goes on under the word. The wait is 90 ticks, and the match looks every 30
    // whether it is over.
    const uint32_t decided = win ? 4620 : 4950;
    if (hurry)
        play.key(menu_keys::escape);
    const uint32_t last = hurry ? decided : decided + 120;
    for (uint32_t tick = decided; tick < last; ++tick) {
        OA_CHECK(battle_game(*run.battle)->sim_tick == tick);
        OA_CHECK(battle_cursor(*run.battle) == wait_cursor_sequence);
        OA_CHECK(play.hooks.step(&run));
        OA_CHECK(!run.match && run.showing_battle);
    }
    play.send({MenuEvent::Kind::move, 307, 257});
    OA_CHECK(play.hooks.step(&run));
    OA_CHECK(run.menu->pointer_x() == 307 && run.menu->pointer_y() == 257);
    OA_CHECK(run.match && !run.showing_battle && run.battle);
    if (!run.match)
        return;
    OA_CHECK(battle_game(*run.battle)->sim_tick == last);
    OA_CHECK(run.match->cursor() == cursor_sequence);
    OA_CHECK(!run.in_setup && !run.covered_menu);
    OA_CHECK(play.saw(win ? "VictoryARA.gui" : "Defeat.gui"));
    OA_CHECK(!std::equal(banner.begin(), banner.end(), run.frame->pixels()));
    // Proceed opens the room. The main menu opens it with Play the Machine.
    if (win) {
        play.click(552, 432);
        OA_CHECK(play.saw("Opened the skirmish room."));
    } else {
        play.click(88, 432);
        OA_CHECK(!run.match && !run.battle && !run.in_setup && play.saw("MainMenu1.gui"));
        (void)play.open_room();
    }
    if (!play.in_room()) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(renamed_room(before, play.room_picture(), 1, 1));
    play_again(play);
}

/// A battle whose ticks run past its result while it loads opens its statistics on the first
/// frame, though no frame of the battle was drawn.
void over_before_its_first_frame(bool window) {
    Play play("a skirmish over before its first frame");
    auto& run = play.run;
    run.headless = !window;
    if (!play.hooks.create(&run) || !play.open_room()) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK((run.window != nullptr) == window);
    play.choose_map("Inner Circle");
    play.click(kStartsX, kStartsY);
    const auto moves = deciding_moves(false);
    run.ground.moves = moves;
    run.match_ticks = 6000;
    play.click(kPlayX, kPlayY);
    OA_CHECK(run.match_completed && run.battle && run.showing_battle && !run.match);
    OA_CHECK(play.saw("Defeat at tick 4950."));
    if (!run.battle)
        return;
    // The wait under the word is over too.
    OA_CHECK(battle_game(*run.battle)->sim_tick == 4950 + 120);
    OA_CHECK(play.hooks.step(&run));
    OA_CHECK(run.match && !run.showing_battle && play.saw("Defeat.gui"));
    if (!run.match)
        return;
    // Proceed leads back to the room, as it does after a battle that was watched.
    play.click(552, 432);
    OA_CHECK(play.in_room());
}

/// A battle with more players, left by its menu, returns to every one of its seats.
void leave_battle() {
    Play play("a skirmish left by its menu");
    auto& run = play.run;
    if (!play.hooks.create(&run) || !play.open_room()) {
        OA_CHECK(false);
        return;
    }
    const auto fresh = play.room_picture();
    // Seat two more computers, and give the second row another side and colour and a team.
    constexpr int name_x = 100, colour_x = 295, team_x = 345;
    play.click(name_x, kFirstRowY + 2 * kRowHeight);
    play.click(name_x, kFirstRowY + 3 * kRowHeight);
    play.click(kSideX, kFirstRowY + kRowHeight);
    play.click(colour_x, kFirstRowY + kRowHeight);
    play.click(team_x, kFirstRowY + kRowHeight);
    play.click(kStartsX, kStartsY);
    play.choose_map("Alkhest Quadrille");
    // The list is scrolled past its selection.
    for (int i = 0; i < 3; ++i)
        play.click(570, 374);
    const auto before = play.room_picture();
    OA_CHECK(before != fresh);
    const auto first_names = computer_names(play);
    OA_CHECK(first_names.size() == 3);
    play.click(kPlayX, kPlayY);
    OA_CHECK(run.showing_battle && run.battle);
    if (!run.battle)
        return;
    play.leave_by_menu();
    OA_CHECK(play.open_room());
    if (!play.in_room())
        return;
    const auto returned = play.room_picture();
    OA_CHECK(renamed_room(before, returned, 1, 3));
    // The three new names are three different ones.
    auto names = computer_names(play);
    names.insert(names.end(), first_names.begin(), first_names.end());
    std::ranges::sort(names);
    OA_CHECK(names.size() == 6 && std::ranges::adjacent_find(names) == names.end());
    // So does a second battle from the same room.
    play.click(kPlayX, kPlayY);
    OA_CHECK(run.battle && run.showing_battle);
    if (!run.battle)
        return;
    play.leave_by_menu();
    OA_CHECK(play.open_room() && renamed_room(returned, play.room_picture(), 1, 3));
    // Previous leaves the room, and the next one starts with two seats again.
    play.click(78, 432);
    OA_CHECK(!run.in_setup && !run.covered_menu);
    OA_CHECK(play.open_room() && play.room_picture() != before);
    OA_CHECK(std::ranges::count_if(run.setup_battle->game.players, [](const auto& seat) {
                 return seat.occupied != 0;
             }) == 2);
    play_again(play);
}

/// Send a press during the wait of a supplied position, which no room started.
void room_after_wait() {
    Play play("the skirmish room");
    auto& run = play.run;
    auto& finish = run.script.skirmish.emplace();
    finish.map = "Abnar's Terrace";
    finish.side = "Ara";
    finish.enemy_units = 1;
    finish.tick = 1320;
    auto& seats = finish.players.emplace();
    seats[0] = {"Player", "Ara", 0, 1, 0, 1, 0, 1170};
    seats[1] = {"AI Stephen", "Tar", 1, 3, 0, 0, 0, 1320};
    if (!play.hooks.create(&run)) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(run.match && run.frozen && run.position && run.cinema.film.empty());
    play.click(552, 432);
    OA_CHECK(run.match && !run.in_setup && run.frozen);
    if (!run.match)
        return;
    OA_CHECK(run.match->cursor() == wait_cursor_sequence);
    for (run.frames_drawn = 1; run.frames_drawn < 93; ++run.frames_drawn)
        OA_CHECK(play.hooks.receive_input(&run));
    OA_CHECK(run.match->cursor() == cursor_sequence);
    play.click(552, 432);
    OA_CHECK(play.in_room() && !run.position && !run.frozen);
    if (!play.in_room())
        return;
    OA_CHECK(run.setup_battle->map == "Abnar's Terrace");
    play.choose_map("Adamantine Gate");
    const auto room = play.room_picture();
    namespace saves = oa::kingdoms::ui::screens_loadsave;
    saves::SaveSession session;
    session.folder = oa::test::make_scratch_directory("kingdoms-room-saves");
    session.mode = saves::SaveMode::campaign;
    saves::SaveRequest received{};
    bool accepted = false;
    session.accept = [&](const saves::SaveRequest& request) {
        received = request;
        accepted = true;
    };
    run.saves = &session;
    play.click(143, 432);
    // The game says so in its own box, and the room waits under it.
    const auto dismiss = [&] {
        OA_CHECK(!run.chooser && run.requester && run.message_box.choice == 0);
        OA_CHECK(std::ranges::any_of(run.message_box.root.children, [](const auto& w) {
            return w.name.text == "Message" && w.state >= 0 &&
                   w.texts.at(static_cast<size_t>(w.state)).text.text ==
                       "There are no saved games.";
        }));
        play.key(menu_keys::enter);
        OA_CHECK(!run.requester && !run.paused && run.menu);
    };
    OA_CHECK(play.saw("NO_SAVED_GAMES") && !accepted);
    dismiss();
    OA_CHECK(play.in_room() && play.room_picture() == room);
    saves::test::write_bank(
        session.folder / "one.tak", "Aramon", "Terrace", "Abnar's Terrace.ota", 1
    );
    play.click(143, 432);
    OA_CHECK(run.chooser);
    play.key(menu_keys::enter);
    OA_CHECK(accepted && received.loading && received.mode == saves::SaveMode::skirmish);
    OA_CHECK(received.path == session.folder / "one.tak");
    OA_CHECK(!run.chooser && play.in_room() && run.setup_battle->map == "Adamantine Gate");
    run.saves = nullptr;
    std::filesystem::remove_all(session.folder);
    play.click(kPlayX, kPlayY);
    OA_CHECK(run.showing_battle && run.battle);
    OA_CHECK(play.saw("Terrain: Adamantine Gate, 192x192 cells"));
    if (!run.battle)
        return;
    OA_CHECK(play.hooks.step(&run));
    play.key(menu_keys::f1);
    OA_CHECK(battle_menu_open(*run.battle));
    // Load Game with nothing saved says so over the battle, which then goes on in its menu.
    run.saves = &session;
    play.click(340, 204);
    OA_CHECK(run.battle && !run.showing_battle);
    dismiss();
    OA_CHECK(run.battle && run.showing_battle && battle_menu_open(*run.battle));
    OA_CHECK(play.hooks.step(&run));
    run.saves = nullptr;
    // Exit, then Main Menu, leaves at once. Only leaving the game asks first.
    play.click(256, 204);
    play.click(256, 200);
    OA_CHECK(!run.requester && !run.paused);
    OA_CHECK(!run.showing_battle && !run.battle && !run.in_setup);
    OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
#ifdef OA_KINGDOMS_TEST_WINDOW
    // Turn the wheel's zoom off and cancel, then reopen the same page to check
    // that OK keeps the choice.
    const OaScreensProbe probe{*run.oa_screens};
    const auto settings = [&] {
        OA_CHECK(run.oa_screens->open_settings());
        OA_CHECK(run.oa_screens->modal() && run.oa_screens->screen_id() == "oa_settings");
    };
    const auto wheel_zooms = [&] {
        const auto row = probe.control("settings.wheel-zoom");
        OA_CHECK(row.has_value());
        return row && row->checked;
    };
    settings();
    OA_CHECK(wheel_zooms());
    OA_CHECK(probe.press("settings.wheel-zoom"));
    OA_CHECK(!wheel_zooms());
    play.click(454, 377);
    OA_CHECK(!run.oa_screens->modal());
    settings();
    OA_CHECK(wheel_zooms());
    OA_CHECK(probe.press("settings.wheel-zoom"));
    play.click(518, 377);
    OA_CHECK(!run.oa_screens->modal());
    settings();
    OA_CHECK(!wheel_zooms());
    play.click(454, 377);
    OA_CHECK(!run.oa_screens->modal());
#endif
    play.click(518, 300);
    OA_CHECK(run.in_multiplayer && run.oa_screens->screen_id() == "selectgame");
    OA_CHECK(run.problem.empty());
}

/// A standing has room for 31 name bytes and one terminator. Colours are zero based.
void standing_limits() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("skirmish standings"));
    store.discover(oa::kingdoms_discovery_plan());
    SkirmishFinish finish{};
    finish.side = "Ara";
    finish.enemy_units = 1;
    auto& rows = finish.players.emplace();
    rows[0].name = std::string(31, 'X');
    rows[0].side = "Ara";
    rows[0].colour = 9;
    rows[1].side = "Tar";
    auto position = std::make_unique<SkirmishMatch>();
    position->resume(store, finish);
    OA_CHECK(position->game.players[0].name[31] == 0);
    OA_CHECK(position->game.players[0].name[30] == 'X');
    OA_CHECK(position->info[0].colour == 9);
    OA_CHECK(position->game.players[2].occupied == 0);
    OA_CHECK(position->game.players[2].index == 10);
    const auto refused = [&] {
        try {
            std::make_unique<SkirmishMatch>()->resume(store, finish);
        } catch (const std::runtime_error& e) {
            return std::string_view(e.what()) == "Invalid skirmish name or colour.";
        }
        return false;
    };
    rows[0].name += 'Y';
    OA_CHECK(refused());
    rows[0].name.clear();
    rows[0].colour = 10;
    OA_CHECK(refused());
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--data") {
        standing_limits();
        room_after_wait();
        leave_battle();
        finish_battle(true);
        finish_battle(true, true);
        finish_battle(false);
    } else if (argc == 2 && std::string_view(argv[1]) == "--undrawn") {
        over_before_its_first_frame(false);
    } else if (argc == 2 && std::string_view(argv[1]) == "--undrawn-window") {
        over_before_its_first_frame(true);
    } else {
        check_invalid_finish();
        vacant_seats_keep_their_labels();
    }
    return oa::test::check_exit_status();
}

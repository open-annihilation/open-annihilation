// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Play through both monarch outcomes and operate the score panel on the live desktop.
#include "menu_controls.hpp"
#ifdef OA_KINGDOMS_TEST_WINDOW
#include "oa_screens_probe.hpp"
#endif
#include "result_room.hpp"
#include "runtime.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "skirmish.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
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
    OA_CHECK(app::run(launch) == 2);
    finish.desktop = std::make_shared<MenuInput>(oa::formats::gui::Widget{});
    finish.resolve = nullptr;
    OA_CHECK(app::run(launch) == 2);
    finish.resolve = resolve;
    game->finish_clock = 0;
    OA_CHECK(app::run(launch) == 2);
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

/// Run the approach at full speed and leave the decisive tick to the live frame pump.
void finish_battle(bool win) {
    Runtime run;
    run.folder = oa::test::require_kingdoms_game_directory("the skirmish outcome");
    run.headless = true;
    run.skip_intro = true;
    run.cinema.muted = true;
    run.frame_limit = 100;
    auto hooks = run.game_hooks();
    if (!hooks.create(&run)) {
        OA_CHECK(false);
        return;
    }
    run.cinema.input.push_back({MenuEvent::Kind::move, 121, 298});
    run.cinema.input.push_back({MenuEvent::Kind::press, 121, 298});
    run.cinema.input.push_back({MenuEvent::Kind::release, 121, 298});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(run.in_setup && run.covered_menu);
    OA_CHECK(run.cinema.film.empty());
    const auto press_side = [&] {
        run.cinema.input.push_back({MenuEvent::Kind::press, 231, 70});
        run.cinema.input.push_back({MenuEvent::Kind::release, 231, 70});
        OA_CHECK(hooks.receive_input(&run));
    };
    // The room keeps its own two sides until Play.
    const auto chosen = [&] {
        const auto& room = *run.setup_battle;
        return SkirmishSides{
            room.game.sides[room.info[0].side].name, room.game.sides[room.info[1].side].name
        };
    };
    const auto original = chosen();
    press_side();
    const auto edited = chosen();
    OA_CHECK(edited.player != original.player && edited.computer == original.computer);
    // The computer raises its dungeon at (162, 42), beside the road north
    // and the ridge. Victory keeps the flight onto its buildings: the step
    // to (164, 45) drops the monarch at tick 5130. Defeat stops on the
    // ridge: the tower ordered at (161, 55) is destroyed while it is raised,
    // and the king, stepping to (149, 47) alone, falls at tick 4950.
    const std::vector<MatchMove> moves = win
        ? std::vector<MatchMove>{
              {1, 54, 154, 164},
              {1280, 54, 154, 135},
              {1610, 54, 162, 131},
              {1770, 54, 162, 36},
              {2810, 54, 133, 36},
              {3050, 54, 160, 39},
              {3600, 54, 164, 45},
          }
        : std::vector<MatchMove>{
              {1, 54, 154, 164},
              {1280, 54, 154, 135},
              {1610, 54, 162, 131},
              {2000, 54, 161, 55, "ARAAT"},
              {4200, 54, 149, 47},
          };
    // The orders for slot 54 use the fixed starting positions on Inner Circle.
    run.ground.moves = moves;
    run.battle = begin_battle();
    std::string report;
    auto fixed = skirmish_settings();
    fixed.random_start_locations = 0;
    const auto error = check_terrain(
        run.keyboard,
        *run.store,
        "Inner Circle",
        false,
        win ? 5129 : 4949,
        run.frame,
        report,
        run.match_completed,
        7,
        {},
        nullptr,
        false,
        &run.ground,
        run.battle.get(),
        nullptr,
        nullptr,
        nullptr,
        &fixed
    );
    if (!error.empty() || !run.match_completed) {
        std::cerr << error << '\n' << report;
        OA_CHECK(false);
        return;
    }
    run.showing_battle = true;
    OA_CHECK(hooks.step(&run));
    OA_CHECK(run.showing_battle && !run.match);
    const auto saw = [&](const char* text) {
        return std::any_of(run.pending.begin(), run.pending.end(), [&](const auto& line) {
            return line.find(text) != std::string::npos;
        });
    };
    OA_CHECK(saw(win ? "Victory at tick 5130." : "Defeat at tick 4950."));
    const auto* pixels = run.frame->pixels();
    const std::vector<uint16_t> banner(pixels, pixels + run.frame->pixel_count());
    for (int i = 0; i < 90; ++i)
        OA_CHECK(hooks.step(&run));
    OA_CHECK(!run.match && run.showing_battle);
    OA_CHECK(std::equal(banner.begin(), banner.end(), run.frame->pixels()));
    run.cinema.input.push_back({MenuEvent::Kind::move, 307, 257});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(hooks.step(&run));
    OA_CHECK(run.menu->pointer_x() == 307 && run.menu->pointer_y() == 257);
    OA_CHECK(run.match && !run.showing_battle && run.battle);
    OA_CHECK(!run.in_setup && !run.covered_menu);
    OA_CHECK(saw(win ? "VictoryARA.gui" : "Defeat.gui"));
    OA_CHECK(!std::equal(banner.begin(), banner.end(), run.frame->pixels()));
    const int x = win ? 552 : 88;
    run.cinema.input.push_back({MenuEvent::Kind::press, x, 432});
    run.cinema.input.push_back({MenuEvent::Kind::release, x, 432});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(!run.match && !run.battle && !run.showing_battle);
    OA_CHECK(static_cast<bool>(run.room) == win);
    OA_CHECK(saw(win ? "Opened the skirmish room." : "MainMenu1.gui"));
    if (!run.room)
        return;
    const auto map_name = [&] {
        const auto& view = run.panel_root;
        int index = run.map_list.first_visible;
        for (const auto& field : view.children)
            if (field.name.text == "MapNameTemplate" && index++ == run.map_list.selection &&
                !field.texts.empty())
                return field.texts.at(field.state).text.text;
        return std::string{};
    };
    OA_CHECK(run.in_setup && run.maps.at(run.map_list.selection) == "Inner Circle");
    OA_CHECK(run.seats.player == original.player && run.seats.computer == original.computer);
    OA_CHECK(map_name() == "Inner Circle");
    const auto toggle_starts = [&] {
        run.cinema.input.push_back({MenuEvent::Kind::press, 564, 138});
        run.cinema.input.push_back({MenuEvent::Kind::release, 564, 138});
        OA_CHECK(hooks.receive_input(&run));
    };
    OA_CHECK(run.room->settings.random_start_locations == 0);
    toggle_starts();
    OA_CHECK(run.room->settings.random_start_locations == 1);
    press_side();
    OA_CHECK(run.seats.player == edited.player && run.seats.computer == edited.computer);
#ifdef OA_KINGDOMS_TEST_WINDOW
    run.cinema.input.push_back({MenuEvent::Kind::press, 500, 434});
    run.cinema.input.push_back({MenuEvent::Kind::release, 500, 434});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(run.oa_screens->modal() && run.oa_screens->screen_id() == "oa_settings");
    run.cinema.input.push_back({MenuEvent::Kind::move, 312, 275});
    run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::escape});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(!run.oa_screens->modal());
    OA_CHECK(run.menu->pointer_x() == 312 && run.menu->pointer_y() == 275);
#endif
    OA_CHECK(map_name() == "Inner Circle");
    OA_CHECK(run.seats.player == edited.player && run.seats.computer == edited.computer);
    OA_CHECK(run.maps.at(run.map_list.selection) == "Inner Circle");
    OA_CHECK(run.room->settings.random_start_locations == 1);
    toggle_starts();
    OA_CHECK(run.room->settings.random_start_locations == 0);
    run.cinema.input.push_back({MenuEvent::Kind::press, 78, 432});
    run.cinema.input.push_back({MenuEvent::Kind::release, 78, 432});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(!run.room && !run.in_setup && !run.covered_menu);
    run.cinema.input.push_back({MenuEvent::Kind::press, 121, 298});
    run.cinema.input.push_back({MenuEvent::Kind::release, 121, 298});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(run.in_setup && chosen().player == original.player);
    OA_CHECK(chosen().computer == original.computer);
    OA_CHECK(run.setup_battle->map == "Abnar's Terrace");
}

enum class RoomChoice { starts, change_map, damaged_save };

/// Send a press during the wait. The room gets its own copy of the two
/// standings before the match and its last picture are released.
void room_after_wait(RoomChoice choice) {
    const bool damaged_save = choice == RoomChoice::damaged_save;
    Runtime run;
    run.folder = oa::test::require_kingdoms_game_directory("the skirmish room");
    run.headless = run.skip_intro = run.cinema.muted = true;
    run.frame_limit = 100;
    auto& finish = run.script.skirmish.emplace();
    run.seed = 7;
    finish.map = "Abnar's Terrace";
    finish.side = "Ara";
    finish.enemy_units = 1;
    finish.tick = 1320;
    auto& seats = finish.players.emplace();
    seats[0] = {"Player", "Ara", 0, 1, 0, 1, 0, 1170};
    seats[1] = {"AI Stephen", "Tar", 1, 3, 0, 0, 0, 1320};
    auto hooks = run.game_hooks();
    if (!hooks.create(&run)) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(run.match && run.frozen && run.position && run.cinema.film.empty());
    auto click = [&](int x, int y) {
        run.cinema.input.push_back({MenuEvent::Kind::press, x, y});
        run.cinema.input.push_back({MenuEvent::Kind::release, x, y});
        OA_CHECK(hooks.receive_input(&run));
    };
    click(552, 432);
    OA_CHECK(run.match && !run.room && run.frozen);
    for (run.frames_drawn = 1; run.frames_drawn < 93; ++run.frames_drawn)
        OA_CHECK(hooks.receive_input(&run));
    click(552, 432);
    OA_CHECK(run.room && !run.position && !run.frozen && !run.match);
    if (!run.room)
        return;
    const auto check_seats = [&] {
        const auto& room = run.panel_root;
        std::vector<std::string> players;
        std::vector<int> colours;
        for (const auto& field : room.children) {
            if (field.name.text == "PlayerName" && !field.texts.empty())
                players.push_back(field.texts.at(field.state).text.text);
            if (field.name.text == "PlayerName" || field.name.text == "PlayerSide")
                OA_CHECK(field.kind == oa::formats::gui::Kind::static_widget);
            if (field.name.text == "StartLocations" && !field.frames.empty()) {
                const auto& controls = run.room->panel.children;
                const auto saved = std::ranges::find_if(controls, [](const auto& control) {
                    return control.name.text == "StartLocations";
                });
                OA_CHECK(
                    saved != controls.end() && !saved->frames.empty() &&
                    field.frames.front().sequence.text == saved->frames.front().sequence.text
                );
            }
            if (field.name.text == "PlayerColor" && !field.frames.empty()) {
                OA_CHECK(field.kind == oa::formats::gui::Kind::window);
                OA_CHECK(field.frames.front().gaf.text == "teamlogos.gaf");
                colours.push_back(field.frames.front().frame);
            }
        }
        OA_CHECK((players == std::vector<std::string>{"Player", "AI Stephen"}));
        OA_CHECK((colours == std::vector<int>{2, 3}));
    };
    check_seats();
    OA_CHECK(run.in_setup && run.maps.at(run.map_list.selection) == "Abnar's Terrace");
    OA_CHECK(run.map_list.first_visible == 0 && run.map_list.last_visible == 4);
    const auto reported = [&](std::string_view text) {
        return std::ranges::any_of(run.pending, [&](const auto& line) {
            return line.find(text) != std::string::npos;
        });
    };
    if (choice == RoomChoice::starts) {
        click(564, 138);
        OA_CHECK(run.room->settings.random_start_locations == 0);
        click(563, 432);
        OA_CHECK(run.showing_battle && run.battle);
        OA_CHECK(reported("LIVE slot 54 ARAKING ") && reported("LIVE slot 277 TARNECRO "));
        // Leave by the battle menu's Exit and Main Menu. The finished match's room and its
        // fixed starts are gone, and the setup screen has its own random ones.
        OA_CHECK(hooks.step(&run));
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::f1});
        OA_CHECK(hooks.receive_input(&run));
        for (const int y : {204, 200}) {
            run.cinema.input.push_back({MenuEvent::Kind::move, 256, y});
            click(256, y);
        }
        OA_CHECK(!run.in_setup && !run.battle);
        click(121, 298);
        OA_CHECK(run.in_setup && run.skirmish && !run.room);
        if (!run.setup_battle)
            return;
        OA_CHECK(run.setup_battle->rules.random_start_locations == 1);
        run.pending.clear();
        click(563, 432);
        OA_CHECK(run.showing_battle && run.battle);
        OA_CHECK(reported("LIVE slot 127 ARAKING ") && reported("LIVE slot 244 TARNECRO "));
        return;
    }
    click(564, 71);
    click(564, 93);
    click(564, 115);
    OA_CHECK(run.room->settings.los_on == 0 && run.room->settings.mapping_on == 0);
    OA_CHECK(run.room->settings.monarch_death == 0);
    const auto first_row = run.composed->pixels()[285 * run.composed->stride() + 530];
    const auto second_row = run.composed->pixels()[305 * run.composed->stride() + 530];
    click(263, 305);
    OA_CHECK(run.maps.at(run.map_list.selection) == "Adamantine Gate");
    OA_CHECK(run.composed->pixels()[285 * run.composed->stride() + 530] != first_row);
    OA_CHECK(run.composed->pixels()[305 * run.composed->stride() + 530] != second_row);
    for (int i = 0; i < 4; ++i)
        click(570, 374);
    OA_CHECK(run.map_list.selection == 5);
    OA_CHECK(run.map_list.first_visible > 0 && run.map_list.last_visible == 5);
    for (int i = 0; i < 4; ++i) {
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::up});
        OA_CHECK(hooks.receive_input(&run));
    }
    OA_CHECK(run.map_list.selection == 1 && run.map_list.first_visible <= 1);
    const auto key = [&](int code) {
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
    };
    key(menu_keys::home);
    OA_CHECK(run.map_list.first_visible == 0 && run.map_list.selection == 0);
    key(menu_keys::page_down);
    key(menu_keys::up);
    OA_CHECK(run.map_list.selection == 4);
    OA_CHECK(run.maps.at(run.map_list.selection) == "alkhest quadrille");
    key(menu_keys::home);
    click(263, 305);
    OA_CHECK(run.map_list.selection == 1);
    click(231, 93);
    OA_CHECK(run.seats.player == "ARAMON" && run.seats.computer == "VERUNA");
    // The side change opened the panel again. The pointer stays on the side cell.
    OA_CHECK(run.menu->pointer_x() == 231 && run.menu->pointer_y() == 93);
#ifdef OA_KINGDOMS_TEST_WINDOW
    // Toggle Show on buttons, cancel, then reopen the same page to check the saved choice.
    // Its switch is at (524, 273), under the key layout card; the card's own
    // button sits at the point this test used before the card changed.
    const auto settings = [&] {
        click(500, 434);
        OA_CHECK(run.oa_screens->modal() && run.oa_screens->screen_id() == "oa_settings");
    };
    const auto show_keys = [&] {
        const auto row = OaScreensProbe{*run.oa_screens}.control("settings.show-keys-on-buttons");
        OA_CHECK(row.has_value());
        return row && row->checked;
    };
    settings();
    OA_CHECK(!show_keys());
    click(524, 273);
    OA_CHECK(show_keys());
    click(454, 377);
    OA_CHECK(!run.oa_screens->modal());
    settings();
    OA_CHECK(!show_keys());
    click(524, 273);
    click(518, 377);
    OA_CHECK(!run.oa_screens->modal());
    settings();
    OA_CHECK(show_keys());
    click(454, 377);
    OA_CHECK(!run.oa_screens->modal());
#endif
    check_seats();
    OA_CHECK(run.seats.player == "ARAMON" && run.seats.computer == "VERUNA");
    OA_CHECK(run.maps.at(run.map_list.selection) == "Adamantine Gate");
    OA_CHECK(run.room->settings.los_on == 0 && run.room->settings.mapping_on == 0);
    OA_CHECK(run.room->settings.monarch_death == 0);
    click(564, 71);
    click(564, 93);
    click(564, 115);
    OA_CHECK(run.room->settings.los_on == 1 && run.room->settings.mapping_on == 1);
    OA_CHECK(run.room->settings.monarch_death == 1);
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
    if (damaged_save)
        std::ofstream(session.folder / "one.tak") << "damaged";
    click(143, 432);
    OA_CHECK(run.pause_mode == saves::SaveMode::skirmish);
    if (damaged_save) {
        OA_CHECK(run.chooser && reported("OA screen loadgame"));
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::enter});
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(!run.chooser && reported("SAVED_GAME_CURRUPT"));
        OA_CHECK(!run.room && !run.in_setup && !run.covered_menu);
        OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
        run.saves = nullptr;
        std::filesystem::remove_all(session.folder);
        return;
    }
    // The game says so in its own box, and the room waits under it.
    const auto dismiss = [&] {
        OA_CHECK(!run.chooser && run.requester && run.message_box.choice == 0);
        OA_CHECK(std::ranges::any_of(run.message_box.root.children, [](const auto& w) {
            return w.name.text == "Message" && w.state >= 0 &&
                   w.texts.at(static_cast<size_t>(w.state)).text.text ==
                       "There are no saved games.";
        }));
        run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::enter});
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(!run.requester && !run.paused && run.menu);
    };
    OA_CHECK(reported("NO_SAVED_GAMES") && !accepted);
    dismiss();
    OA_CHECK(run.in_setup && run.room);
    saves::test::write_bank(
        session.folder / "one.tak", "Aramon", "Terrace", "Abnar's Terrace.ota", 1
    );
    click(143, 432);
    OA_CHECK(run.chooser);
    run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, menu_keys::enter});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(accepted && received.loading && received.mode == saves::SaveMode::skirmish);
    OA_CHECK(received.path == session.folder / "one.tak");
    OA_CHECK(!run.chooser && run.in_setup && run.room && run.map_list.selection == 1);
    run.saves = nullptr;
    std::filesystem::remove_all(session.folder);
    click(563, 432);
    OA_CHECK(run.showing_battle && run.battle);
    OA_CHECK(reported("Terrain: Adamantine Gate, 192x192 cells"));
    OA_CHECK(reported("Seat 1 (computer, VER)"));
    if (!run.battle)
        return;
    OA_CHECK(hooks.step(&run));
    run.cinema.input.push_back({MenuEvent::Kind::key, 0, 0, 1073741882});
    OA_CHECK(hooks.receive_input(&run));
    OA_CHECK(battle_menu_open(*run.battle));
    // Load Game with nothing saved says so over the battle, which then goes on in its menu.
    run.saves = &session;
    click(340, 204);
    OA_CHECK(run.battle && !run.showing_battle);
    dismiss();
    OA_CHECK(run.battle && run.showing_battle && battle_menu_open(*run.battle));
    OA_CHECK(hooks.step(&run));
    run.saves = nullptr;
    // Exit, then Main Menu, leaves at once. Only leaving the game asks first.
    click(256, 204);
    click(256, 200);
    OA_CHECK(!run.requester && !run.paused);
    OA_CHECK(!run.room && !run.showing_battle && !run.battle && !run.in_setup);
    OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
    click(518, 300);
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
        room_after_wait(RoomChoice::starts);
        room_after_wait(RoomChoice::change_map);
        room_after_wait(RoomChoice::damaged_save);
        finish_battle(true);
        finish_battle(false);
    } else {
        check_invalid_finish();
        vacant_seats_keep_their_labels();
    }
    return oa::test::check_exit_status();
}

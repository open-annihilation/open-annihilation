// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the route from application input to the active profile's save requests.
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "saved_bank.hpp"
#ifdef OA_KINGDOMS_TEST_WINDOW
#include "window.hpp"
#include <SDL3/SDL.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace fs = std::filesystem;
using namespace oa::kingdoms::app;
using namespace oa::kingdoms::ui::screens_loadsave;
using oa::kingdoms::ui::gui::WindowMessage;

void desktop_input() {
    bool held = false;
    WindowMessage message{};
    const auto chooser_key = [&](int32_t key, int32_t expected) {
        OA_CHECK(chooser_message({MenuEvent::Kind::key, 0, 0, key}, held, message));
        OA_CHECK(message.code == 6 && message.key == expected);
        OA_CHECK(!chooser_message({MenuEvent::Kind::key_up, 0, 0, key}, held, message));
    };
    const auto check = [&](int32_t key, int32_t expected) {
        OA_CHECK(menu_key(static_cast<uint32_t>(key)) == key);
        chooser_key(key, expected);
    };
    check(menu_keys::up, 0x194);
    check(menu_keys::down, 0x196);
    check(menu_keys::left, 0x193);
    check(menu_keys::right, 0x195);
    check(8, 8);
    check(13, 13);
    check('f', 'f');
#ifdef OA_KINGDOMS_TEST_WINDOW
    chooser_key(SDLK_HOME, 0x18f);
    chooser_key(SDLK_END, 0x190);
    chooser_key(SDLK_PAGEUP, 0x191);
    chooser_key(SDLK_PAGEDOWN, 0x192);
    chooser_key(SDLK_DELETE, 0x18e);
    Window window;
    window.open("Load and save", 640, 480);
    OA_CHECK(window.pump(0));
    for (uint8_t clicks = 1; clicks <= 3; ++clicks) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.clicks = clicks;
        event.button.x = 161;
        event.button.y = 141;
        OA_CHECK(SDL_PushEvent(&event));
        event.type = SDL_EVENT_MOUSE_BUTTON_UP;
        OA_CHECK(SDL_PushEvent(&event));
        std::vector<MenuEvent> events;
        OA_CHECK(window.pump(0, events));
        int count = 0;
        for (auto& input : events) {
            if (input.kind != MenuEvent::Kind::press && input.kind != MenuEvent::Kind::release)
                continue;
            OA_CHECK(input.double_click == (clicks == 2));
            OA_CHECK(chooser_message(input, held, message));
            OA_CHECK(message.x == 161 && message.y == 141);
            if (count++ == 0) {
                OA_CHECK(message.code == (clicks == 2 ? 0x203 : 0x201));
                OA_CHECK(held && message.buttons == 1);
                OA_CHECK(chooser_message({MenuEvent::Kind::move, 165, 142}, held, message));
                OA_CHECK(
                    message.code == 0x200 && message.buttons == 1 && message.x == 165 &&
                    message.y == 142
                );
            } else {
                OA_CHECK(message.code == 0x202 && !held && message.buttons == 0);
            }
        }
        OA_CHECK(count == 2);
    }
    window.close();
#endif
}

void activation(const fs::path& installed) {
    oa::AssetStore assets(installed);
    assets.discover(oa::kingdoms_discovery_plan());
    const auto bytes = assets.read("guis/f2menuskirmish.gui");
    const auto doc = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(bytes.bytes.data()), bytes.bytes.size()}
    );
    OA_CHECK(doc.ok());
    MenuInput menu(doc.value->roots.at(0));
    for (int x : {358, 442}) {
        (void)menu.handle({MenuEvent::Kind::move, x, 139});
        (void)menu.handle({MenuEvent::Kind::press, x, 139});
        OA_CHECK(menu.take_choice().empty());
        (void)menu.handle({MenuEvent::Kind::release, x, 139});
        OA_CHECK(menu.take_choice() == (x == 358 ? "LoadGame" : "SaveGame"));
        (void)menu.handle({MenuEvent::Kind::move, 0, 0});
        OA_CHECK(menu.take_choice().empty());
    }
}

// Play the Machine opens the room; its Load button opens the chooser.
// A campaign profile stays in campaign mode when this room loads a game.
void room_requests(const fs::path& installed) {
    const auto home = oa::test::make_scratch_directory("kingdoms-room-load");
    std::vector<SaveRequest> received;
    SaveSession session{home / "Marin", SaveMode::campaign, "Marin", [&](const SaveRequest& r) {
                            received.push_back(r);
                        }};
    Launch launch;
    launch.folder = installed;
    launch.saves = &session;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.input_events = home / "events.json";
    launch.snapshot = home / "room.ppm";
    launch.frame_limit = 10;
    const auto visit = [&](std::string_view answer, std::string_view notice) {
        received.clear();
        std::ofstream events(launch.input_events);
        events << R"({"menu":"mainmenu1","steps":[)";
        int frame = 1;
        const auto click = [&](int x, int y) {
            events << R"({"frame":)" << frame++ << R"(,"events":[{"kind":"pointer_move","x":)" << x
                   << R"(,"y":)" << y << R"(},{"kind":"button_down"},{"kind":"button_up"}]},)";
        };
        click(121, 298);
        click(238, 374);
        click(565, 221);
        click(330, 70);
        click(132, 420);
        events << R"({"frame":6,"events":[)" << answer
               << R"(]},{"frame":7,"events":[{"kind":"pointer_move","x":4,"y":4}]}]})";
        events.close();
        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        const int status = run(launch, quiet);
        std::cout.rdbuf(previous);
        OA_CHECK(status == 0);
        const auto output = report.str();
        OA_CHECK(output.find("Opened battlemenusingle.") != std::string::npos);
        OA_CHECK(output.find(notice) != std::string::npos);
        OA_CHECK(
            (output.find("OA screen loadgame") == std::string::npos) ==
            (output.find("NO_SAVED_GAMES") != std::string::npos)
        );
        OA_CHECK(output.find("The preview has no battle") == std::string::npos);
        OA_CHECK(session.mode == SaveMode::campaign);
        std::ifstream picture(launch.snapshot, std::ios::binary);
        OA_CHECK(picture.good());
        return std::string(std::istreambuf_iterator<char>(picture), {});
    };
    constexpr auto enter = R"({"kind":"key_down","scancode":40,"keycode":13})";
    const auto room = visit(enter, "NO_SAVED_GAMES");
    OA_CHECK(received.empty() && !fs::exists(session.folder));
    fs::create_directory(session.folder);
    for (const auto* file : {"Highwater.tak", "hIgHwAtErExPBook.TaK", "other.sav"})
        std::ofstream(session.folder / file) << "reserved";
    OA_CHECK(visit(enter, "NO_SAVED_GAMES") == room && received.empty());
    // Until it is answered the game's message box covers the room.
    OA_CHECK(visit("", "Message box ok") != room && received.empty());
    const auto game = session.folder / "Sea Fort.tak";
    std::ofstream(game) << "truncated";
    constexpr auto cancel = R"({"kind":"key_down","scancode":41,"keycode":27})";
    // The game's box says so over the main menu, which is left once it is answered.
    const auto twice = std::string(enter) + "," + enter;
    const auto told = visit(enter, "Message box ok");
    OA_CHECK(told != room && received.empty());
    const auto menu = visit(twice, "SAVED_GAME_CURRUPT\nReturned to the main menu.");
    OA_CHECK(menu != room && menu != told && received.empty());
    test::write_bank(game, "Aramon", "Terrace", "Abnar's Terrace.ota", 1);
    oa::AssetStore assets(installed);
    assets.discover(oa::kingdoms_discovery_plan());
    Chooser chooser(assets, session, "LoadGame");
    std::vector<std::string> names;
    for (const auto& row : chooser.panel().children)
        if (row.name.text == "FileName")
            names.push_back(row.texts.at(static_cast<size_t>(row.state)).text.text);
    OA_CHECK(names == std::vector<std::string>{"Sea Fort"});
    OA_CHECK(visit("", "OA screen loadgame") != room && received.empty());
    OA_CHECK(visit(cancel, "OA screen loadgame") == room && received.empty());
    OA_CHECK(visit(enter, "OA screen loadgame") == room);
    OA_CHECK(
        received.size() == 1 && received.front().loading &&
        received.front().mode == SaveMode::skirmish && received.front().path == game &&
        received.front().max_units == 321
    );
    fs::remove_all(home);
}

// A player of the installed game loads the chapters kept there beside the player's own.
void installed_saves(const fs::path& game) {
    const auto home = oa::test::make_scratch_directory("kingdoms-installed-saves");
    const auto own = home / "Saves" / "Walk", kept = home / "SavedGames" / "WALK";
    fs::create_directories(own);
    fs::create_directories(kept);
    const auto now = fs::file_time_type::clock::now();
    int age = 0;
    const auto save = [&](const fs::path& path) {
        test::write_bank(path, "Aramon", "Terrace", "Abnar's Terrace.ota", 1);
        fs::last_write_time(path, now - std::chrono::minutes(++age));
    };
    save(kept / "Both.tak");
    save(kept / "original.tak");
    save(own / "both.tak");
    save(own / "ours.tak");
    std::ofstream(kept / "highwater.tak") << "progress";
    std::vector<SaveRequest> received;
    SaveSession session{own, SaveMode::campaign, "Walk", [&](const SaveRequest& r) {
                            received.push_back(r);
                        }};
    session.installed = kept;
    oa::AssetStore assets(game);
    assets.discover(oa::kingdoms_discovery_plan());
    const auto rows = [](const Chooser& chooser) {
        std::vector<std::string> names;
        for (const auto& row : chooser.panel().children)
            if (row.name.text == "FileName")
                names.push_back(row.texts.at(static_cast<size_t>(row.state)).text.text);
        return names;
    };
    using Names = std::vector<std::string>;
    // Newest first. The player's own Both hides the installed game's.
    Chooser load(assets, session, "LoadGame");
    OA_CHECK((rows(load) == Names{"Original", "Both", "Ours"}));
    // Delete leaves the installed game's file and says so.
    load.input({0x201, 0, 221, 342, 1});
    load.input({0x202, 0, 221, 342, 0});
    OA_CHECK(!load.take_notice().empty() && load.action() == Chooser::Action::none);
    OA_CHECK(fs::exists(kept / "original.tak"));
    load.input({6, 13});
    OA_CHECK(received.size() == 1 && received.front().path == kept / "original.tak");
    Chooser second(assets, session, "LoadGame");
    second.input({6, 0x196});
    second.input({6, 13});
    OA_CHECK(received.size() == 2 && received.back().path == own / "both.tak");
    // Save writes the player's own folder alone, and lists what is there.
    OA_CHECK((rows(Chooser(assets, session, "SaveGame")) == Names{"Both", "Ours"}));
    fs::remove_all(home);
}

/// The first and last columns and rows of a part of a picture.
struct Part {
    int left{}, top{}, right{}, bottom{};

    bool operator==(const Part&) const = default;
};

/// Returns the smallest part that holds every pixel two snapshots of 640x480 differ in.
Part changed_part(const std::string& before, const std::string& after) {
    constexpr int width = 640, height = 480, samples = 3;
    constexpr size_t bytes = size_t{width} * height * samples;
    OA_CHECK(before.size() == after.size() && before.size() > bytes);
    if (before.size() != after.size() || before.size() <= bytes)
        return {};
    const size_t start = before.size() - bytes;
    Part part{width, height, -1, -1};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const size_t at =
                start + (static_cast<size_t>(y) * width + static_cast<size_t>(x)) * samples;
            if (before.compare(at, samples, after, at, samples) == 0)
                continue;
            part = {
                std::min(part.left, x),
                std::min(part.top, y),
                std::max(part.right, x),
                std::max(part.bottom, y)
            };
        }
    return part;
}

void requests(const fs::path& installed) {
    const auto home = oa::test::make_scratch_directory("kingdoms-save-input");
    std::vector<SaveRequest> received;
    SaveSession session{
        home / "SavedGames" / "Marin", SaveMode::skirmish, "Marin", [&](const SaveRequest& r) {
            received.push_back(r);
        }
    };
    Launch launch;
    launch.folder = installed;
    launch.saves = &session;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.input_events = home / "events.json";
    launch.snapshot = home / "frame.ppm";
    launch.frame_limit = 6;
    std::string output;
    const auto play = [&](int button, std::string_view keys, bool empty = false) {
        received.clear();
        std::ofstream events(launch.input_events);
        events
            << R"({"battle_menu_preview":true,"steps":[{"frame":2,"events":[{"kind":"pointer_move","x":121,"y":298},{"kind":"key_down","scancode":59,"keycode":1073741883},{"kind":"key_up","scancode":59,"keycode":1073741883}]},{"frame":3,"events":[{"kind":"pointer_move","x":)"
            << button
            << R"(,"y":139},{"kind":"button_down"},{"kind":"button_up"}]},{"frame":4,"events":[)"
            << keys << "]}]}";
        events.close();
        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        const int status = run(launch, quiet);
        std::cout.rdbuf(previous);
        OA_CHECK(status == 0);
        output = report.str();
        const auto pause = session.mode == SaveMode::campaign ? "OA screen f2menusingleplayer"
                                                              : "OA screen f2menuskirmish";
        OA_CHECK(output.find(pause) != std::string::npos);
        OA_CHECK(
            output.find(
                empty ? "NO_SAVED_GAMES"
                      : (button == 358 ? "OA screen loadgame" : "OA screen savegame")
            ) != std::string::npos
        );
        if (launch.saves)
            OA_CHECK(output.find("The preview has no battle") == std::string::npos);
        std::ifstream picture(launch.snapshot, std::ios::binary);
        OA_CHECK(picture.good());
        return std::string(std::istreambuf_iterator<char>(picture), {});
    };
    const auto cancel = play(442, R"({"kind":"key_down","scancode":41,"keycode":27})");
    OA_CHECK(received.empty() && !fs::exists(session.folder));
    // An empty Load closes on opening. Its message box is answered over the pause menu.
    (void)play(
        358,
        R"({"kind":"key_down","scancode":40,"keycode":13},{"kind":"pointer_move","x":442,"y":139},{"kind":"button_down"},{"kind":"button_up"})",
        true
    );
    OA_CHECK(received.empty() && output.find("OA screen savegame") != std::string::npos);
    OA_CHECK(output.find("OA screen loadgame") == std::string::npos);
    // Save without a name says so in the game's box, over the dialog. The name takes the
    // letters typed after it.
    constexpr std::string_view enter = R"({"kind":"key_down","scancode":40,"keycode":13})";
    constexpr std::string_view letter = R"({"kind":"key_down","scancode":9,"keycode":102})";
    const auto unnamed = play(442, "");
    const auto told = play(442, enter);
    OA_CHECK(output.find("YOU_MUST_ENTER_A_GAME_NAME\nMessage box ok") != std::string::npos);
    OA_CHECK(received.empty() && told != unnamed);
    const auto answered = std::string(enter) + "," + std::string(enter);
    OA_CHECK(play(442, answered) == unnamed && received.empty());
    const auto named = play(442, answered + "," + std::string(letter));
    OA_CHECK(received.empty() && named == play(442, letter) && named != unnamed);
    const auto saved = play(
        442,
        R"({"kind":"key_down","scancode":9,"keycode":102},{"kind":"key_down","scancode":40,"keycode":13})"
    );
    OA_CHECK(saved == cancel && fs::is_directory(session.folder));
    OA_CHECK(
        received.size() == 1 && !received.front().loading &&
        received.front().mode == session.mode && received.front().path == session.folder / "f.tak"
    );
    const auto first = session.folder / "one.tak";
    const auto second = session.folder / "two.tak";
    test::write_bank(first, "Aramon", "Terrace", "Abnar's Terrace.ota", 1);
    test::write_bank(second, "Veruna", "Vale", "Abnar's Terrace.OTA", 7);
    fs::last_write_time(second, fs::last_write_time(first) - std::chrono::seconds(10));
    const auto north = play(358, "");
    OA_CHECK(received.empty());
    test::write_bank(first, "Aramon", "Terrace", "Abnar's Terrace.ota", 255);
    const auto south = play(358, "");
    OA_CHECK(received.empty() && north != south);
    // The map's control is 127 by 127 at 377,133. The original leaves its last column and
    // row to the dialog's picture, and steps over the map in whole 65536ths of a sample:
    // the second of two columns begins at the 65th pixel, the third of three rows at the 86th.
    test::write_bank(first, "Aramon", "Terrace", "Abnar's Terrace.ota", 255, 0x7c);
    OA_CHECK((changed_part(south, play(358, "")) == Part{441, 218, 502, 258}));
    test::write_bank(first, "Aramon", "Terrace", "Abnar's Terrace.ota", 255);
    const auto moved = play(358, R"({"kind":"pointer_move","x":181,"y":139})");
    OA_CHECK(received.empty() && moved != south);
    // The right button presses Delete as the left one does. It chooses no row of the list.
    (void)play(
        358,
        R"({"kind":"pointer_move","x":181,"y":160},{"kind":"button_down","button":"right"},{"kind":"button_up","button":"right"})"
    );
    OA_CHECK(received.empty() && fs::exists(first) && fs::exists(second));
    (void)play(
        358,
        R"({"kind":"pointer_move","x":221,"y":342},{"kind":"button_down","button":"right"},{"kind":"button_up","button":"right"})"
    );
    OA_CHECK(received.empty() && !fs::exists(first) && fs::exists(second));
    test::write_bank(first, "Aramon", "Terrace", "Abnar's Terrace.ota", 255);
    const auto loaded = play(
        358,
        R"({"kind":"key_down","scancode":81,"keycode":1073741905},{"kind":"key_down","scancode":40,"keycode":13})"
    );
    OA_CHECK(loaded != south);
    OA_CHECK(
        received.size() == 1 && received.front().loading && received.front().path == second &&
        received.front().max_units == 321 && received.front().mode == SaveMode::skirmish
    );
    session.mode = SaveMode::campaign;
    const auto book = play(358, R"({"kind":"key_down","scancode":40,"keycode":13})");
    OA_CHECK(
        received.size() == 1 && received.front().mode == SaveMode::campaign &&
        received.front().loading && received.front().campaign == "the iron plague.tdf" &&
        received.front().path == first
    );
    OA_CHECK(play(358, R"({"kind":"key_down","scancode":41,"keycode":27})") == book);
    OA_CHECK(received.empty());
    // Cancel leaves the pause panel able to open Save. A corrupt exit returns
    // to the title menu, where the same click must not open a second chooser.
    (void)play(
        358,
        R"({"kind":"key_down","scancode":41,"keycode":27},{"kind":"pointer_move","x":442,"y":139},{"kind":"button_down"},{"kind":"button_up"})"
    );
    OA_CHECK(received.empty() && output.find("OA screen savegame") != std::string::npos);
    session.mode = SaveMode::skirmish;
    std::ofstream(first, std::ios::trunc) << "damaged";
    const auto corrupt = play(358, R"({"kind":"key_down","scancode":40,"keycode":13})");
    OA_CHECK(received.empty() && corrupt != loaded && corrupt != south);
    (void)play(
        358,
        answered +
            R"(,{"kind":"pointer_move","x":442,"y":139},{"kind":"button_down"},{"kind":"button_up"})"
    );
    OA_CHECK(
        received.empty() && output.find("SAVED_GAME_CURRUPT\nMessage box ok") != std::string::npos
    );
    OA_CHECK(output.find("OA screen savegame") == std::string::npos);
#ifdef __linux__
    // The Linux preview resolves its default save directory under HOME.
    const auto* env = std::getenv("HOME");
    const std::string previous_home = env ? env : "";
    if (::setenv("HOME", home.c_str(), 1) == 0) {
        launch.saves = nullptr;
        (void)play(
            442,
            R"({"kind":"key_down","scancode":9,"keycode":102},{"kind":"key_down","scancode":40,"keycode":13})"
        );
        const auto preview =
            home / "Documents" / "Open Annihilation" / "kingdoms" / "Saves" / "f.tak";
        OA_CHECK(output.find("OA save skirmish " + preview.string()) != std::string::npos);
        OA_CHECK(output.find("The preview has no battle") != std::string::npos);
        OA_CHECK(received.empty() && !fs::exists(preview));
        if (previous_home.empty())
            (void)::unsetenv("HOME");
        else
            (void)::setenv("HOME", previous_home.c_str(), 1);
    }
#endif
    fs::remove_all(home);
}
} // namespace

int main() {
    desktop_input();
    const auto installed = oa::test::kingdoms_game_directory();
    if (!installed.empty()) {
        activation(installed);
        requests(installed);
        room_requests(installed);
        installed_saves(installed);
    } else if (oa::test::kingdoms_game_data_required())
        (void)oa::test::require_kingdoms_game_directory("the Kingdoms pause menu");
    return oa::test::check_exit_status();
}

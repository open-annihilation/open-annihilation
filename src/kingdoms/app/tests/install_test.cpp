// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game mounts its archives, reaches the main menu, draws its
// background picture and says what this start cannot do, from the folder it
// is given and from the variable that names the installation. The device checks use SDL's
// dummy drivers. A stand-in folder's menu names no picture, and the start
// says so.

#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "menu_controls.hpp"
#include "loading.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/platform/preferences.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "stand_in_menu.hpp"

#include "campaign.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include "oa/test/check.hpp"
#include "oa/test/environment.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/base/sha256.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/test/kingdoms_frame.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#ifdef OA_KINGDOMS_TEST_WINDOW
#include "menu_audio.hpp"
#include <SDL3/SDL.h>
#endif

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <cstring>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <initializer_list>
#include <random>
#include <utility>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

// The reference installation mounts 16 archives.
constexpr const char* kName = "Total Annihilation: Kingdoms\n";
constexpr const char* kInstalledArchives = "Archives mounted: 16\n";
constexpr const char* kMenu =
    "main menu\n"
    "MainMenu\n"
    "Version\n"
    "PlayComputer\n"
    "PlayStory\n"
    "Options\n"
    "PlayPlayer\n"
    "HelpText\n"
    "Exit\n"
    "Credits\n"
    "Background: anims/TitleScreen.jpg, 640x480\n"
    "Control Version: static at 174,408, 295x14, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, text \"v4.0BB  Open Annihilation v" OA_ENGINE_VERSION
    "\": its text is drawn.\n"
    "Control PlayComputer: button at 40,192, 149x188, state 2 of 3, picture singlemachine.gaf "
    "SingleMachine0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control PlayStory: button at 242,202, 148x192, state 2 of 3, picture bodgirl.gaf BODGirl0 "
    "frame 2: the main menu makes it a movie button, which draws nothing at rest.\n"
    "Control Options: button at 524,406, 58x56, state 2 of 3, picture MainScreen.gaf "
    "OptionsButton frame 2: its picture is drawn.\n"
    "Control PlayPlayer: button at 419,136, 161x243, state 2 of 3, picture multiknight.gaf "
    "MultiKnight0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control HelpText: static at 172,441, 296x31, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, no text: nothing is drawn.\n"
    "Control Exit: button at 68,407, 39x51, state 2 of 3, picture MainScreen.gaf ExitButton "
    "frame 2: its picture is drawn.\n"
    "Control Credits: button at 67,20, 143x156, state 2 of 3, no picture: the main menu makes "
    "it a movie button, which draws nothing at rest.\n"
    "OA button oa.library Library / Games 520,12 48x48\n"
    "OA button oa.settings Open Annihilation settings 580,12 48x48\n"
    "The intro is not played.\n"
    "The main menu shows its background picture, its controls and the pointer. Options and "
    "Exit show themselves pressed while held, the help line names the control under the "
    "pointer, and Exit ends the game. Play the Machine opens skirmish setup. Credits plays over "
    "the menu.\n"
    "The frame is not presented: this run has no window.\n"
    "The main menu is ready.\n";

std::string
run_installed(const oa::kingdoms::app::Launch& launch, int expected_status, std::string& err) {
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_err);
    OA_CHECK(status == expected_status);
    err = errors.str();
    return output.str();
}

// Check the startup consumer before it allocates a pool, then with three
// occupied seats and an invalid third start in otherwise installed map data.
void check_pool_inputs(const std::filesystem::path& folder) {
    namespace app = oa::kingdoms::app;
    namespace ota = oa::formats::ota;
    namespace tnt = oa::formats::tnt;
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    auto battle = std::make_unique<oa::kingdoms::ui::screens_skirmish::Battle>();
    auto description = store.read_if_present("maps/Alkhest Quadrille.ota");
    auto terrain = store.read_if_present("maps/Alkhest Quadrille.tnt");
    OA_CHECK(description && terrain);
    if (!description || !terrain)
        return;
    const auto& bytes = description->bytes;
    auto map = ota::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    const auto loaded = tnt::parse(terrain->bytes, tnt::Accepted::kingdoms);
    OA_CHECK(loaded.ok() && map.ok() && map.metadata->kingdoms_map);
    if (!loaded.ok() || !map.ok() || !map.metadata->kingdoms_map)
        return;
    auto& starts = map.metadata->kingdoms_map->specials;
    starts.resize(3);
    starts[2].special_what = "StartPos3";
    std::ostringstream report;
    app::BattleKeyboard keyboard{};
    oa::kingdoms::present::surface::Frame frame(640, 480);
    bool completed{};
    const auto start = [&] {
        return app::check_match(
            keyboard,
            store,
            "maps/Alkhest Quadrille.tnt",
            *terrain,
            *map.metadata,
            *loaded.map,
            starts[0],
            &starts[1],
            640,
            480,
            0,
            frame,
            nullptr,
            report,
            completed,
            {},
            {},
            nullptr,
            {},
            false,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            {},
            battle.get()
        );
    };
    for (auto limit : {19, 1501}) {
        battle->rules.unit_modulus = limit;
        OA_CHECK(start() == "Invalid unit limit.");
        OA_CHECK(report.str().empty());
    }
    battle->rules.unit_modulus = 20;
    battle->game.player_count = 3;
    for (uint8_t i = 0; i < 3; ++i) {
        auto& seat = battle->game.players[i];
        seat.occupied = 1;
        seat.index = i;
        seat.status = i == 0 ? 1 : 2;
        seat.player_info = i + 1u;
        battle->info[i].colour = i;
    }
    battle->game.players[0].occupied = 0;
    OA_CHECK(start() == "Invalid local roster.");
    battle->game.players[0].occupied = 1;
    battle->game.players[10].occupied = 1;
    OA_CHECK(start() == "Invalid local roster.");
    battle->game.players[10].occupied = 0;
    battle->game.local_seat = 1;
    OA_CHECK(start() == "Invalid local roster.");
    battle->game.local_seat = 0;
    for (const auto outside : {-1, static_cast<int32_t>(loaded.map->kingdoms->width)}) {
        starts[2].x = outside;
        starts[2].z = 0;
        OA_CHECK(start() == "Missing or invalid StartPos3.");
    }
    starts[2].x = 0;
    starts[2].z = -1;
    OA_CHECK(start() == "Missing or invalid StartPos3.");
    OA_CHECK(report.str().find("Players: 3") != std::string::npos);

    // Neither invalid sides nor invalid colour indices may reach the commander tables.
    battle->info[2].side = 255;
    OA_CHECK(start() == "Invalid skirmish side or colour.");
    battle->info[2].side = 0;
    battle->info[2].colour = OA_KINGDOMS_PLAYER_COUNT;
    OA_CHECK(start() == "Invalid skirmish side or colour.");
    battle->info[2].colour = 2;
    battle->game.players[2].player_info = 0;
    OA_CHECK(start() == "Invalid skirmish seat.");
    battle->game.players[2].player_info = 3;
    battle->game.players[2].status = 3;
    OA_CHECK(start() == "Invalid skirmish seat.");
    battle->game.players[2].status = 2;

    // The third start is still invalid. A watcher keeps its place in the
    // count, while only the other two players need valid starts.
    battle->info[2].flags_hi = OA_KINGDOMS_INFO_HI_OPEN | OA_KINGDOMS_INFO_HI_CRUSADES;
    report.str("");
    OA_CHECK(start().empty());
    OA_CHECK(report.str().find("Players: 3") != std::string::npos);
    OA_CHECK(
        report.str().find("Seat 1 (computer, ARA), slots 21-40: StartPos2") != std::string::npos
    );
    OA_CHECK(report.str().find("Seat 2 (") == std::string::npos);
    OA_CHECK(report.str().find("Start 3 ground height") == std::string::npos);
    // A watcher must not add a duplicate start for either participant.
    const auto log = report.str();
    for (const auto* marker : {"Start 1 ground height", "Start 2 ground height"}) {
        const auto first = log.find(marker);
        OA_CHECK(first != std::string::npos);
        OA_CHECK(log.rfind(marker) == first);
    }
    OA_CHECK(report.str().find("Pending:") == std::string::npos);
}

// Leave the host panel after choosing a map. Play the Machine opens the
// installed room, which keeps its own map and commanders.
void check_setup(const std::filesystem::path& folder) {
    const auto scratch = oa::test::make_scratch_directory("installed-room");
    const auto events = scratch / "events.json";
    std::ofstream(events) << R"({"menu":"battlemenumulti","steps":[
        {"frame":1,"events":[{"kind":"key_down","keycode":1073741902,"scancode":78},{"kind":"key_up","keycode":1073741902,"scancode":78},
                              {"kind":"button_down","x":136,"y":420},{"kind":"button_up","x":136,"y":420}]},
        {"frame":2,"events":[{"kind":"button_down","x":151,"y":101},{"kind":"button_up","x":151,"y":101},
                              {"kind":"button_down","x":151,"y":118},{"kind":"button_up","x":151,"y":118}]},
        {"frame":3,"events":[{"kind":"button_down","x":151,"y":118},{"kind":"button_up","x":151,"y":118}]},
        {"frame":4,"events":[{"kind":"key_down","keycode":27,"scancode":41},{"kind":"key_up","keycode":27,"scancode":41}]},
        {"frame":5,"events":[{"kind":"button_down","x":121,"y":298},{"kind":"button_up","x":121,"y":298}]},
        {"frame":6,"events":[{"kind":"button_down","x":238,"y":308},{"kind":"button_up","x":238,"y":308},
                              {"kind":"button_down","x":565,"y":221},{"kind":"button_up","x":565,"y":221},
                              {"kind":"key_down","keycode":1073741902,"scancode":78},{"kind":"key_up","keycode":1073741902,"scancode":78},
                              {"kind":"key_down","keycode":1073741899,"scancode":75},{"kind":"key_up","keycode":1073741899,"scancode":75},
                              {"kind":"key_down","keycode":1073741899,"scancode":75},{"kind":"key_up","keycode":1073741899,"scancode":75}]},
        {"frame":7,"events":[{"kind":"button_down","x":78,"y":420},{"kind":"button_up","x":78,"y":420}]},
        {"frame":8,"events":[{"kind":"button_down","x":121,"y":298},{"kind":"button_up","x":121,"y":298},
                              {"kind":"button_down","x":560,"y":424},{"kind":"button_up","x":560,"y":424}]}
    ]})";
    std::string errors;
    oa::kingdoms::app::Launch request{};
    request.folder = folder;
    request.headless = request.skip_intro = true;
    request.input_events = events;
    request.frame_limit = 9;
    const auto result = run_installed(request, 0, errors);
    OA_CHECK(errors.empty());
    OA_CHECK(result.find("OA button oa.library") == std::string::npos);
    std::size_t at = 0;
    for (const auto* line :
         {"Opened battlemenumulti.",
          "Opened choosemap.",
          "Selected Alkhest Quadrille.",
          "Returned to the main menu.",
          "Opened battlemenusingle.",
          "Terrain: Alkhest Quadrille, 322x328 cells",
          "Unit pool: 1521 slots, 152 per seat, one spare",
          "Loading: Player / AI "}) {
        at = result.find(line, at);
        if (at == std::string::npos) {
            std::fprintf(stderr, "Missing %s in %s", line, result.c_str());
            OA_CHECK(false);
            break;
        }
        ++at;
    }
    // Play the Machine, then the map, unit limit, one colour and one side. Two allies need
    // the third commander as an opponent when the match starts.
    std::ofstream(events) << R"({"menu":"mainmenu1","steps":[
        {"frame":1,"events":[{"kind":"button_down","x":121,"y":298},{"kind":"button_up","x":121,"y":298}]},
        {"frame":2,"events":[{"kind":"button_down","x":238,"y":308},{"kind":"button_up","x":238,"y":308},
                              {"kind":"button_down","x":565,"y":221},{"kind":"button_up","x":565,"y":221},
                              {"kind":"key_down","keycode":1073741899,"scancode":75},{"kind":"key_up","keycode":1073741899,"scancode":75}]},
        {"frame":3,"events":[{"kind":"button_down","x":110,"y":114},{"kind":"button_up","x":110,"y":114},
                              {"kind":"button_down","x":330,"y":70},{"kind":"button_up","x":330,"y":70},
                              {"kind":"button_down","x":330,"y":92},{"kind":"button_up","x":330,"y":92}]},
        {"frame":4,"events":[{"kind":"button_down","x":294,"y":70},{"kind":"button_up","x":294,"y":70},
                              {"kind":"button_down","x":230,"y":92},{"kind":"button_up","x":230,"y":92},
                              {"kind":"button_down","x":560,"y":424},{"kind":"button_up","x":560,"y":424}]}
    ]})";
    request.frame_limit = 5;
    const auto started = run_installed(request, 0, errors);
    OA_CHECK(errors.empty());
    for (const auto* expected :
         {"Terrain: Alkhest Quadrille, 322x328 cells",
          "Unit pool: 1521 slots, 152 per seat, one spare",
          "Players: 3",
          "Player 0: Player, colour 3, team 0",
          "colour 1, team 0",
          "Seat 1 (computer, VER), slots 153-304: StartPos2",
          "Seat 2 (computer, ARA), slots 305-456: StartPos3",
          "definition VERMAGE #",
          "Ready for play.",
          "Skirmish battle at tick 1,"}) {
        if (started.find(expected) == std::string::npos) {
            std::fprintf(stderr, "Missing %s in %s", expected, started.c_str());
            OA_CHECK(false);
            break;
        }
    }
    // A guest may inspect a map but cannot choose a replacement. The
    // campaign selector returns to the book and leaves the overlay closed.
    for (auto menu : {"viewmap", "playerdialogue", "choosemap", "battlemenusingle"}) {
        std::ofstream(events) << "{\"menu\":\"" << menu << "\",\"steps\":[]}";
        const auto opened = run_installed(request, 0, errors);
        OA_CHECK(errors.empty());
        OA_CHECK(opened.find(std::string("Opened ") + menu + ".") != std::string::npos);
        OA_CHECK(opened.find("OA button oa.library") == std::string::npos);
    }
    std::filesystem::remove_all(scratch);
}

/// A row selects on press. OK acts only on release over the same button.
void campaign_clicks(const std::filesystem::path& folder) {
    using namespace oa::kingdoms::app;
    using Kind = MenuEvent::Kind;
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    OA_CHECK(menu_key(0x400000e1) == 0x400000e1);
    OA_CHECK(menu_key(0x400000e5) == 0x400000e5);
    // The same menu returns both choices for the shell to handle.
    const auto panel = store.read_if_present("guis/mainmenu1.gui");
    const auto decoded = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(panel->bytes.data()), panel->bytes.size()}
    );
    MenuInput standalone(decoded.value->roots.front());
    standalone.handle({Kind::press, 553, 434});
    standalone.handle({Kind::release, 553, 434});
    OA_CHECK(standalone.take_choice() == "Options");
    standalone.handle({Kind::press, 320, 300});
    standalone.handle({Kind::release, 320, 300});
    OA_CHECK(
        standalone.take_action() == MenuAction::story && standalone.take_choice() == "PlayStory"
    );
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::ui::screens_campaign::Adventure game(store, *match);
    const auto home = oa::test::make_scratch_directory("kingdoms-clicks");
    game.open(home);
    std::filesystem::remove_all(home);
    game.key('a');
    MenuInput menu(game.root, false, nullptr, nullptr, true);
    menu.handle({Kind::move, 500, 375});
    OA_CHECK(menu.take_choice().empty());
    menu.handle({Kind::press, 500, 375});
    OA_CHECK(menu.take_choice().empty());
    menu.handle({Kind::move, 1, 0});
    menu.handle({Kind::release, 1, 0});
    OA_CHECK(menu.take_choice().empty());
    menu.handle({Kind::move, 350, 230});
    OA_CHECK(menu.take_choice().empty());
    using Action = oa::kingdoms::ui::screens_campaign::ListPointer::Action;
    OA_CHECK(game.lists.handle(game.root, game.choice, game.rows, Action::press, 350, 230));
    OA_CHECK(game.lists.row == "IronPlague");
    game.click(game.lists.row);
    OA_CHECK(game.choice.iron);
    OA_CHECK(game.lists.handle(game.root, game.choice, game.rows, Action::press, 350, 204));
    game.click(game.lists.row);
    OA_CHECK(!game.choice.iron);
}

/// Uses one clock sample for every input and the picture belonging to that frame.
uint32_t clock_frame{};
uint32_t clock_step{};

uint32_t frame_clock() {
    return 60000 + clock_frame++ * clock_step;
}

struct Shot {
    std::vector<uint8_t> bytes{};
    std::string report{};
};

/// Runs an installed screen up to a precise input frame in its own player directory.
Shot snapshot(
    const std::filesystem::path& folder,
    const std::filesystem::path& script,
    size_t frames,
    uint32_t interval,
    bool suppress = false,
    bool existing = false,
    std::string_view favorite = {}
) {
    using namespace oa::kingdoms::app;
    const auto home = oa::test::make_scratch_directory("kingdoms-journal");
    Launch launch;
    launch.folder = folder;
    launch.profiles = home;
    launch.preferences_file = home / "options";
    if (existing)
        std::filesystem::create_directories(home / "SavedGames" / "Ada");
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.input_events = script;
    launch.frame_limit = frames;
    launch.snapshot = home / "screen.ppm";
    clock_frame = 0;
    clock_step = interval;
    launch.clock_ms = frame_clock;
    if (suppress || !favorite.empty()) {
        oa::kingdoms::platform::Options options;
        options.set_flag("", "PretendNoExpansion", suppress);
        if (suppress)
            options.set_text("", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(folder));
        if (!favorite.empty()) {
            std::filesystem::create_directories(home / "SavedGames" / "Ada");
            std::filesystem::create_directories(home / "SavedGames" / "Zoe");
            options.set_text("GameOptions", "FavoriteUser", std::string(favorite));
            options.set_text("GameOptions", "FavoriteCampaign", "The Iron Plague");
        }
        oa::platform::preferences::save(*launch.preferences_file, options.preference_entries());
    }
    std::ostringstream output;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    const int status = run(launch, quiet);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    Shot result;
    result.report = output.str();
    {
        std::ifstream file(launch.snapshot, std::ios::binary);
        result.bytes.assign(std::istreambuf_iterator<char>(file), {});
    }
    OA_CHECK(result.bytes.size() == 640 * 480 * 3 + 15);
    std::filesystem::remove_all(home);
    return result;
}

/// Checks the screen in view before dismissal, including the picture beneath the cursor.
void views(const std::filesystem::path& folder, const char* script) {
    namespace sha = oa::base::sha256;

    struct View {
        size_t frame;
        const char* expected;
    };

    const View screens[] = {
        {3, "972f560ccc1f2ecae99471d84d171c3551c7651451d86ae4eebab25d31cf248b"},
        // Chapter one starts with Previous Chapter disabled.
        {6, "b52fcf7288bf25d23c1c0004d6228efef547439165d05c58ac1109a5194204f5"},
        // The battle under its aims, its first tick, and Game Information over it.
        {8, "706e02db58eca7444736a244ab98929539412af4ae82b49dd3beb4e20e13e2d0"},
        {9, "6d8ccc7dd5401ae362551e927aeae8d6ef83d651068ee353fe3a48c6b6575413"},
        {10, "a04547de721fb22d367dc294b3659c92bc8dd92a61efa842936eec8ae302efc3"}
    };
    for (const auto& scene : screens) {
        const auto shot = snapshot(folder, script, scene.frame, 16);
        if (scene.frame == 8)
            OA_CHECK(shot.report.find("Ready for play.") != std::string::npos);
        const auto digest = sha::digest_of(shot.bytes);
        if (digest != sha::parse_hex(scene.expected)) {
            const auto hex = sha::to_hex(digest);
            std::fprintf(stderr, "screen at frame %zu: %.64s\n", scene.frame, hex.data());
            OA_CHECK(false);
        }
    }
}

/// Uses actual presses on the chooser and title page, with a key that skips the films.
void timing(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("kingdoms-timing");
    const auto inputs = home / "input.json";
    constexpr auto begin = R"({"steps":[
        {"frame":1,"events":[{"kind":"pointer_move","x":320,"y":300},{"kind":"button_down"},{"kind":"button_up"}]},
        {"frame":2,"events":[{"kind":"key_down","scancode":4,"keycode":97}]},)";
    std::ofstream(inputs) << begin << R"(
        {"frame":3,"events":[{"kind":"pointer_move","x":350,"y":230},{"kind":"button_down"},{"kind":"button_up"}]},
        {"frame":4,"events":[{"kind":"button_down"},{"kind":"button_up"}]}]})";
    OA_CHECK(
        snapshot(folder, inputs, 4, 499).report.ends_with("Chapter takx01_dh\nOA screen bod\n")
    );
    OA_CHECK(snapshot(folder, inputs, 4, 500)
                 .report.ends_with("Opened campaign choice.\nOA screen playerdialogue\n"));
    OA_CHECK(snapshot(folder, inputs, 4, 499, true)
                 .report.ends_with("Opened campaign choice.\nOA screen playerdialogue\n"));
    std::ofstream(inputs) << begin << R"(
        {"frame":3,"events":[{"kind":"key_down","scancode":40,"keycode":13}]},
        {"frame":4,"events":[{"kind":"key_down","scancode":40,"keycode":13},
          {"kind":"key_down","scancode":41,"keycode":27}]}]})";
    constexpr auto launched = "Chapter takmission01_mt\nOA screen bod\n"
                              "Campaign movie Movies\\ARAMON.bik: skipped\nLoadScreen\n";
    const auto end = snapshot(folder, inputs, 4, 16);
    OA_CHECK(
        end.report.find(launched) != std::string::npos &&
        end.report.find("Mission started. Live units: 62.") != std::string::npos
    );
    namespace sha = oa::base::sha256;
    OA_CHECK(
        sha::digest_of(end.bytes) ==
        sha::parse_hex("706e02db58eca7444736a244ab98929539412af4ae82b49dd3beb4e20e13e2d0")
    );
    std::ofstream(inputs) << R"({"steps":[
        {"frame":1,"events":[{"kind":"pointer_move","x":320,"y":300},{"kind":"button_down"},{"kind":"button_up"}]},
        {"frame":2,"events":[{"kind":"key_down","scancode":40,"keycode":13}]}]})";
    OA_CHECK(snapshot(folder, inputs, 2, 16, false, true)
                 .report.ends_with("Chapter takmission01_mt\nOA screen bod\n"));
    const auto zoe = snapshot(folder, inputs, 2, 16, false, false, "Zoe");
    const auto ada = snapshot(folder, inputs, 2, 16, false, false, "Ada");
    OA_CHECK(zoe.report.ends_with("Chapter takx01_dh\nOA screen bod\n"));
    OA_CHECK(ada.report.ends_with("Chapter takx01_dh\nOA screen bod\n"));
    OA_CHECK(zoe.bytes != ada.bytes);
    // A new player cannot turn the page with a pointer press or change the launch mission.
    std::ofstream(inputs) << begin << R"(
        {"frame":3,"events":[{"kind":"key_down","scancode":40,"keycode":13}]},
        {"frame":4,"events":[{"kind":"pointer_move","x":575,"y":353},{"kind":"button_down"},{"kind":"button_up"}]},
        {"frame":5,"events":[{"kind":"key_down","scancode":40,"keycode":13},
          {"kind":"key_down","scancode":41,"keycode":27}]}]})";
    OA_CHECK(snapshot(folder, inputs, 5, 16).report.find(launched) != std::string::npos);
    // Leave the chooser before releasing the original PlayStory press.
    std::ofstream(inputs) << R"({"steps":[
        {"frame":1,"events":[{"kind":"pointer_move","x":320,"y":300},{"kind":"button_down"}]},
        {"frame":2,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},
        {"frame":3,"events":[{"kind":"pointer_move","x":1,"y":0},{"kind":"button_up"}]}]})";
    OA_CHECK(
        snapshot(folder, inputs, 3, 16)
            .report.ends_with(
                "Opened campaign choice.\nOA screen playerdialogue\nMainMenu\nOA screen mainmenu1\n"
            )
    );
    // Start the battle, open Game Information on its briefing and close it with Ok.
    std::ofstream(inputs) << begin << R"(
        {"frame":3,"events":[{"kind":"key_down","scancode":40,"keycode":13}]},
        {"frame":4,"events":[{"kind":"key_down","scancode":40,"keycode":13},
          {"kind":"key_down","scancode":41,"keycode":27}]},
        {"frame":6,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},
        {"frame":7,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},
        {"frame":8,"events":[{"kind":"pointer_move","x":220,"y":111},{"kind":"button_down"},{"kind":"button_up"}]},
        {"frame":9,"events":[{"kind":"pointer_move","x":439,"y":351},{"kind":"button_down"},{"kind":"button_up"}]}]})";
    const auto read = snapshot(folder, inputs, 9, 16).report;
    const auto page = read.find("Game information page gameinfobriefing of ");
    OA_CHECK(
        page != std::string::npos && page > read.find("Aims closed at tick 0.") &&
        read.find("Game information closed\n", page) != std::string::npos
    );
    auto hover = [&](int x, int y) {
        std::ofstream(inputs) << begin << R"({"frame":3,"events":[{"kind":"pointer_move","x":)" << x
                              << R"(,"y":)" << y << "}]}]}";
        return snapshot(folder, inputs, 3, 16, true).bytes;
    };
    const auto edge = hover(333, 225);
    const auto above = hover(333, 224);
    const auto outside = hover(483, 225);
    // The normal command-line owner also reads suppression from the active player's settings.
    namespace prefs = oa::platform::preferences;
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = home / "config", .home = home}
    );
    oa::kingdoms::platform::Options options;
    options.set_flag("", "PretendNoExpansion", true);
    options.set_text("", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(folder));
    prefs::save(prefs::default_file(), options.preference_entries());
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    facts.headless = true;
    const std::string options_words[] = {"--skip-intro", "--mute"};
    facts.command_words = options_words;
    facts.input_events = inputs;
    facts.frame_limit = 3;
    facts.snapshot = home / "command.ppm";
    std::ostringstream report;
    auto* original = std::cout.rdbuf(report.rdbuf());
    const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
    std::cout.rdbuf(original);
    prefs::use_location_roots(prefs::LocationLayout::host);
    OA_CHECK(
        status == 0 && report.str().ends_with("Opened campaign choice.\nOA screen playerdialogue\n")
    );
    {
        std::ifstream image(facts.snapshot, std::ios::binary);
        const std::vector<uint8_t> painted{std::istreambuf_iterator<char>(image), {}};
        OA_CHECK(painted == outside);
    }
    // The pointer cannot overlap the help text. Only the missing row supplies the reason.
    auto help = [](const auto& pixels) {
        std::vector<uint8_t> text;
        for (int y = 376; y < 411; ++y) {
            const auto first = 15 + 3 * (640 * y + 208);
            text.insert(text.end(), pixels.begin() + first, pixels.begin() + first + 223 * 3);
        }
        return text;
    };
    if (edge.size() == 921615 && above.size() == edge.size() && outside.size() == edge.size()) {
        OA_CHECK(help(edge) != help(above));
        OA_CHECK(help(above) == help(outside));
        bool grey = true;
        for (int y = 225; y < 269; ++y)
            for (int x = 333; x < 483; ++x) {
                const auto i = static_cast<size_t>(15 + 3 * (640 * y + x));
                grey = grey && outside[i] == outside[i + 1] && outside[i + 1] == outside[i + 2];
            }
        OA_CHECK(grey);
    }
    std::filesystem::remove_all(home);
}

std::string run_from_environment() {
    std::ostringstream output;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    oa::app::GameStartFacts facts;
    facts.headless = true;
    const std::string options[] = {"--skip-intro", "--mute"};
    facts.command_words = options;
    const int status = oa::kingdoms::app::start_from_command_line(facts, quiet);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    return output.str();
}

/// Check the controls inside the installed groups as well as the panel names.
void installed_panel_controls(const std::filesystem::path& folder) {
    using namespace oa::kingdoms;
    using app::menu::Destination;
    oa::AssetStore assets(folder);
    assets.discover(oa::kingdoms_discovery_plan());
    ui::frontend::OptionsDialog options{};
    ui::frontend::SelectGame opponent{};
    netgame::lobby::BattleRoomMenu room{};
    const oa::kingdoms::platform::Options preferences;
    app::MenuPanels panels(assets, preferences, quiet, nullptr);
    panels.open(Destination::options, &options, 0, 0);
    OA_CHECK(options.current != 0);
    panels.open(Destination::opponent, &opponent, 0, 0);
    OA_CHECK(opponent.game_list != 0);
    bool template_closed = false;
    if (panels.root) {
        for (const auto& list : panels.root->children)
            for (const auto& item : list.children)
                if (app::menu::same_name(item.name.text, "GameInfoTemplate"))
                    template_closed = !item.enabled && !item.hittable;
    }
    OA_CHECK(template_closed);
    panels.open(Destination::machine, &room, 0, 0);
    OA_CHECK(room.options.picture[0] != 0);
    OA_CHECK(room.options.picture[1] != 0);
    OA_CHECK(room.options.picture[2] != 0);
    OA_CHECK(room.options.picture[3] != 0);
    OA_CHECK(room.options.picture[4] != 0);
    OA_CHECK(room.options.picture[10] != 0);
    OA_CHECK(room.options.picture[11] != 0);
}

/// Finds a control by name anywhere inside a panel.
const oa::formats::gui::Widget*
panel_control(const oa::formats::gui::Widget& widget, std::string_view name) {
    if (oa::kingdoms::app::menu::same_name(widget.name.text, name))
        return &widget;
    for (const auto& child : widget.children)
        if (const auto* found = panel_control(child, name))
            return found;
    return nullptr;
}

/// The lobby opens the installed online battle room with its chat list and its
/// options named after their rules.
void installed_online_room(const std::filesystem::path& folder) {
    using namespace oa::kingdoms;
    oa::AssetStore assets(folder);
    assets.discover(oa::kingdoms_discovery_plan());
    const oa::kingdoms::platform::Options preferences;
    app::MenuPanels panels(assets, preferences, quiet, nullptr);
    netgame::lobby::BattleRoomMenu room{};
    panels.open(app::menu::Destination::machine, &room, 1, 1);
    OA_CHECK(panels.problem.empty());
    OA_CHECK(panels.take().panel == "guis/bybattlemenumulti.gui");
    OA_CHECK(panels.root.has_value());
    if (!panels.root)
        return;
    OA_CHECK(room.mode == 1);
    OA_CHECK(room.list_live != 0);
    OA_CHECK(room.slider != 0);
    OA_CHECK(room.people != 0);
    for (const char* rule : {"MonarchDeath", "StartLocations", "Mapping", "LineOfSight"})
        OA_CHECK(panel_control(*panels.root, rule) != nullptr);
    OA_CHECK(panel_control(*panels.root, "Button01") == nullptr);
    const auto* label = panel_control(*panels.root, "Desc01");
    OA_CHECK(label != nullptr && !label->texts.empty());
    if (label != nullptr && !label->texts.empty())
        OA_CHECK(label->texts.front().text.text == "Monarch Expendable");
}

void navigate(const std::filesystem::path& folder, const char* menu) {
    const auto scratch = oa::test::make_scratch_directory("menu-route");
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.headless = true;
    launch.skip_intro = true;
    launch.input_events = scratch / "input.json";
    std::ofstream script(launch.input_events);
    script << R"({"menu":")" << menu << R"(","steps":[)";
    int frame = 1;
    const auto step = [&](const std::string& events) {
        script << (frame == 1 ? "" : ",") << R"({"frame":)" << frame << R"(,"events":[)" << events
               << "]}";
        ++frame;
    };
    const auto click = [&](int x, int y, bool skip = false) {
        step(
            R"({"kind":"pointer_move","x":)" + std::to_string(x) + R"(,"y":)" + std::to_string(y) +
            R"(},{"kind":"button_down"},{"kind":"button_up"})" +
            std::string(skip ? R"(,{"kind":"key_down","scancode":41,"keycode":27})" : "")
        );
    };
    const auto escape = [&] {
        step(
            R"({"kind":"key_down","scancode":41,"keycode":27},{"kind":"key_up","scancode":41,"keycode":27})"
        );
    };
    click(320, 415); // Version
    click(320, 450); // HelpText
    click(553, 434);
    escape();
    click(121, 298);
    escape();
    click(518, 300);
    escape(); // The first visit's hint.
    escape();
    click(159, 107, true);
    click(320, 300, true);
    step(R"({"kind":"pointer_move","x":90,"y":429})");
    escape(); // Leave the book.
    click(320, 300);
    escape(); // The second visit goes straight to the book.
    click(87, 432);
    script << "]}";
    script.close();
    launch.frame_limit = static_cast<std::size_t>(frame);
    std::ostringstream output;
    auto* old = std::cout.rdbuf(output.rdbuf());
    const int result = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(old);
    const auto report = output.str();
    const std::string expected =
        std::string(
            "Options page interfaceoptions\n"
            "Options cancelled\n"
            "Opened guis/battlemenusingle.gui\n"
            "Opened battlemenusingle.\n"
            "OA screen battlemenusingle\n"
            "Returned to the main menu.\n"
            "OA screen " +
            std::string(menu) +
            "\n"
            "Opened guis/selectgame.gui\n"
            "Multiplayer screen selectgame\n"
            "OA screen selectgame\n"
            "Multiplayer closed.\n"
            "OA screen " +
            std::string(menu) +
            "\n"
            "Movies\\Credits.bik finished. "
        ) +
        (std::string_view(menu) == "mainmenu" ? "MainMenu.gui\n" : "MainMenu1.gui\n");
    const auto start = report.find(expected);
    if (start == std::string::npos)
        std::fprintf(stderr, "navigate report:\n%s", report.c_str());
    OA_CHECK(start != std::string::npos);
    const auto film = report.find("Movies\\intro.bik finished.\n", start);
    OA_CHECK(film != std::string::npos);
    OA_CHECK(report.find("Book of Darien: 48 chapters\n", start) < film);
    OA_CHECK(report.find("Opened guis/bod.gui\n", start) < film);
    const auto returned = report.find("OA screen " + std::string(menu) + "\n", film);
    OA_CHECK(returned != std::string::npos);
    OA_CHECK(report.find("The Iron Plague: 25 chapters\n", returned) != std::string::npos);
    OA_CHECK(report.find("Movies\\intro.bik") == report.rfind("Movies\\intro.bik"));
    OA_CHECK(report.find("Requested guis/playercampaigndialogue.gui") != std::string::npos);
    OA_CHECK(report.ends_with("Exit was clicked: the game ends.\n"));
    OA_CHECK(result == 0);
    OA_CHECK(report.find("Missing screen") == std::string::npos);
    OA_CHECK(report.find("Cannot play") == std::string::npos);
    std::filesystem::remove_all(scratch);
}

/// Each launch has its own dialog but shares the same scratch profile.
void options_profile(const std::filesystem::path& folder) {
    namespace prefs = oa::platform::preferences;
    const auto root = oa::test::make_scratch_directory("kingdoms-options");
    const auto file = root / "profile.conf";
    const auto events = root / "input.json";
    const auto snapshot = root / "menu.ppm";
    const std::array<std::string, 3> words{"--skip-intro", "--mute", "--preferences-file"};
    auto play = [&](const std::string& steps,
                    size_t frames,
                    bool headless = true,
                    bool user_profile = false) {
        std::filesystem::remove(snapshot);
        std::ofstream(events) << "{\"battle_menu_preview\":true,\"steps\":[" << steps << "]}";
        oa::app::GameStartFacts facts;
        facts.folder = folder;
        facts.command_words = std::span{words}.first(user_profile ? 2 : words.size());
        facts.headless = headless;
        facts.input_events = events;
        if (!user_profile)
            facts.preferences_file = file;
        facts.frame_limit = frames;
        facts.snapshot = snapshot;
        // The shell reads the profile, as the program's own does.
        namespace settings = oa::ui::settings;
        oa::test::QuietGameServices shell;
        auto stored = settings::read_profile_settings(
            prefs::load(file), {.units_per_player = oa::kingdoms::app::unit_limits}
        );
        if (!user_profile)
            shell.request.profile = &file;
        shell.settings = &stored;
        std::ostringstream out;
        auto* previous = std::cout.rdbuf(out.rdbuf());
        auto status = oa::kingdoms::app::start_from_command_line(facts, shell);
        std::cout.rdbuf(previous);
        OA_CHECK(status == 0);
        return out.str();
    };
    const std::string open =
        R"({"frame":1,"events":[{"kind":"button_down","x":553,"y":434},{"kind":"button_up"}]},)";
    const std::string sound =
        R"({"frame":2,"events":[{"kind":"button_down","x":355,"y":125},{"kind":"button_up"}]},)"
        R"({"frame":3,"events":[{"kind":"button_down","x":269,"y":222},{"kind":"button_up"}]},)";
    const std::string enter =
        R"({"frame":4,"events":[{"kind":"key_down","scancode":40,"keycode":13}]})";
    const std::string cancel =
        R"({"frame":4,"events":[{"kind":"key_down","scancode":41,"keycode":27}]})";
    const std::string report = "Options page interfaceoptions\nOptions page soundoptions\n";
    prefs::save(file, {{"keep", "value"}});
    OA_CHECK(play(open + sound + enter, 4).ends_with(report + "Options saved\n"));
    const auto saved = prefs::load(file);
    OA_CHECK(saved.contains("SoundOptions\\SpeechFXOn"));
    if (saved.contains("SoundOptions\\SpeechFXOn"))
        OA_CHECK(saved.at("SoundOptions\\SpeechFXOn") == "0");
    OA_CHECK(saved.at("keep") == "value");
    OA_CHECK(play(open + sound + cancel, 4).ends_with(report + "Options cancelled\n"));
    OA_CHECK(prefs::load(file) == saved);
    OA_CHECK(play(open + sound + enter, 4).ends_with(report + "Options saved\n"));
    auto restored = prefs::load(file);
    OA_CHECK(restored["SoundOptions\\SpeechFXOn"] == "1");

    // Move off the panel before comparing the open pages.
    const std::string parked = R"({"frame":4,"events":[{"kind":"pointer_move","x":1,"y":1}]})";
    const std::string preview =
        R"({"frame":1,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883},{"kind":"key_up","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":2,"events":[{"kind":"button_down","x":188,"y":137},{"kind":"button_up"}]},)";
    const std::string preview_report = "Game information preview page gamesettings\n";
    auto bytes = [&] {
        std::ifstream input(snapshot, std::ios::binary);
        std::ostringstream pixels;
        pixels << input.rdbuf();
        OA_CHECK(!pixels.str().empty());
        return pixels.str();
    };
    auto picture = [&](const std::string& prefix) {
        OA_CHECK(play(prefix + parked, 4).ends_with(preview_report));
        return bytes();
    };
    const auto initial = picture(preview);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "150";
    prefs::save(file, restored);
    OA_CHECK(picture(preview) == initial);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "200";
    prefs::save(file, restored);
    OA_CHECK(picture(preview) != initial);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "20";
    prefs::save(file, restored);
    const auto minimum = picture(preview);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "21";
    prefs::save(file, restored);
    OA_CHECK(picture(preview) != minimum);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "1";
    prefs::save(file, restored);
    OA_CHECK(picture(preview) == minimum);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "1499";
    prefs::save(file, restored);
    const auto below_maximum = picture(preview);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "1500";
    prefs::save(file, restored);
    const auto maximum = picture(preview);
    OA_CHECK(maximum != below_maximum);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "1501";
    prefs::save(file, restored);
    OA_CHECK(picture(preview) == maximum);
    restored["GameOptions\\FavoriteUnitsPerPlayer"] = "20";
    prefs::save(file, restored);
    const std::string skirmish =
        R"({"frame":1,"events":[{"kind":"pointer_move","x":121,"y":298},)"
        R"({"kind":"key_down","scancode":59,"keycode":1073741883},{"kind":"key_up","scancode":59,"keycode":1073741883}]},)"
        R"({"frame":2,"events":[{"kind":"button_down","x":188,"y":137},{"kind":"button_up"}]},)";
    const auto fixed = picture(skirmish);
    OA_CHECK(fixed != minimum);
    restored["GameOptions\\RandomStartLocations"] = "1";
    prefs::save(file, restored);
    const auto random = picture(skirmish);
    OA_CHECK(random != fixed);
    restored["GameOptions\\MonarchDeath"] = "0";
    prefs::save(file, restored);
    const auto expendable = picture(skirmish);
    OA_CHECK(expendable != random);
    OA_CHECK(picture(preview) == minimum);
    restored["GameOptions\\MappingOn"] = "0";
    prefs::save(file, restored);
    const auto revealed = picture(skirmish);
    OA_CHECK(revealed != expendable);
    restored["GameOptions\\LosOn"] = "0";
    prefs::save(file, restored);
    OA_CHECK(picture(skirmish) != revealed);

    // Hold the modifier across frames, dismiss the overlay, then try a
    // plain comma after releasing the modifier. Try both shortcuts on each
    // page, with both devices and both sides of the keyboard represented.
    const std::string comma =
        R"({"kind":"key_down","scancode":54,"keycode":44},{"kind":"key_up","scancode":54,"keycode":44})";
    const std::string escape =
        R"({"kind":"key_down","scancode":41,"keycode":27},{"kind":"key_up","scancode":41,"keycode":27})";
    const auto chord = [&](int frame, int scan, int code, bool show) {
        const auto key = R"(,"scancode":)" + std::to_string(scan) + R"(,"keycode":)" +
                         std::to_string(code) + "}";
        auto steps = R"({"frame":)" + std::to_string(frame) + R"(,"events":[{"kind":"key_down")" +
                     key + "]}," + R"({"frame":)" + std::to_string(frame + 1) + R"(,"events":[)" +
                     comma + R"(,{"kind":"key_up")" + key;
        if (show)
            steps += R"(]},{"frame":)" + std::to_string(frame + 2) + R"(,"events":[)";
        else
            steps += ",";
        return steps + escape + "," + comma + "]}";
    };
    const auto through_settings = [&](bool headless) {
        // Capture the returned page through SDL. Without a window, save
        // the edit and close the preview to prove input reached them again.
        prefs::save(file, {{"open-annihilation.screen-size", "640x480"}});
        const auto check = [&](const std::string& prefix,
                               const std::string& page,
                               const std::string& menu,
                               bool info) {
            const auto start = prefix + parked;
            std::string before;
            if (!headless) {
                OA_CHECK(play(start, 4, false).ends_with(page));
                before = bytes();
            }
            const auto visit = "OA screen oa_settings\nOA screen " + menu + "\n";
            const auto ctrl =
                info ? chord(5, 228, 1073742052, !headless) : chord(5, 224, 1073742048, !headless);
            const auto cmd =
                info ? chord(8, 231, 1073742055, false) : chord(8, 227, 1073742051, false);
            auto script = start + "," + ctrl + "," + cmd;
            auto expected = page + visit + visit;
            if (headless) {
                script += info ? R"(,{"frame":10,"events":[{"kind":"pad_down","button":"b"}]})"
                               : R"(,{"frame":10,"events":[{"kind":"pad_down","button":"start"}]})";
                expected += info ? "Game information closed\n" : "Options saved\n";
            }
            const auto result = play(script, 10, headless);
            if (!result.ends_with(expected))
                std::cerr << result;
            OA_CHECK(result.ends_with(expected));
            if (!headless)
                OA_CHECK(bytes() == before);
        };
        check(open + sound, report, "mainmenu1", false);
        if (headless)
            OA_CHECK(prefs::load(file)["SoundOptions\\SpeechFXOn"] == "0");
        check(preview, preview_report, "f2menusingleplayer", true);
    };
    through_settings(true);

    // Exercise the installed page selectors, defaults, check boxes and
    // adjustment buttons. Changes to all four pages must survive the switch.
    auto click = [](int x, int y) {
        return R"({"kind":"button_down","x":)" + std::to_string(x) + R"(,"y":)" +
               std::to_string(y) + R"(},{"kind":"button_up"})";
    };
    auto sequence = [&](int frame, std::initializer_list<std::pair<int, int>> points) {
        auto events_text = R"({"frame":)" + std::to_string(frame) + R"(,"events":[)";
        for (const auto& [x, y] : points)
            events_text += click(x, y) + ",";
        events_text.pop_back();
        return events_text + "]}";
    };
    // Both a period and a system key leave Credits. After returning from
    // setup, the click following either key in the same queue reaches Options.
    const auto after_movie = [&](const std::string& interrupt) {
        const auto events = sequence(1, {{121, 298}}) + "," + sequence(2, {{78, 432}}) + "," +
                            R"({"frame":3,"events":[)" + click(159, 107) + "," + interrupt + "," +
                            click(553, 434) + "," + escape + "]}";
        return play(events, 3);
    };
    const std::string returned = "Options page interfaceoptions\nOptions cancelled\n";
    const auto period = after_movie(R"({"kind":"key_down","scancode":55,"keycode":46})");
    OA_CHECK(period.ends_with("Movies\\Credits.bik finished. MainMenu1.gui\n" + returned));
    // Left Alt interrupts before the first movie frame is presented.
    const auto alt = after_movie(R"({"kind":"key_down","scancode":226,"keycode":1073742050})");
    OA_CHECK(alt.ends_with(returned));

    prefs::save(file, {});
    const auto music = open + sequence(2, {{275, 125}}) + ",";
    OA_CHECK(play(music + parked, 4).ends_with("Options page musicoptions\n"));
    const auto page = bytes();
    OA_CHECK(page.starts_with("P6\n640 480\n255\n"));
    // The cursor is undimmed and the uncovered menu behind the page is dimmed.
    OA_CHECK(page.substr(15 + 3 * (6 * 640 + 6), 3) == "\x31\x39\x18");
    OA_CHECK(page.substr(15 + 3 * (450 * 640 + 600), 3) == "\x42\x42\x31");

    // The first held track repeat should paint the same position as two
    // separate presses. Releasing ends the repeat, even away from the track.
    const auto twice = sequence(3, {{283, 223}, {283, 223}});
    OA_CHECK(play(music + twice, 4).ends_with("Options page musicoptions\n"));
    const auto released = bytes();
    const auto held = music + R"({"frame":3,"events":[{"kind":"button_down","x":283,"y":223}]})";
    OA_CHECK(play(held, 34).ends_with("Options page musicoptions\n"));
    const auto waiting = bytes();
    OA_CHECK(play(held, 35).ends_with("Options page musicoptions\n"));
    OA_CHECK(bytes() != waiting);
    OA_CHECK(play(held + R"(,{"frame":35,"events":[{"kind":"button_up"}]})", 40)
                 .ends_with("Options page musicoptions\n"));
    OA_CHECK(bytes() == released);
    // After 29 track pulses the arrow press and the next pulse both
    // wait. The second pulse moves one step. Compare at the same pointer
    // position with ordinary track clicks checked by the screen tests.
    auto volume_picture = [&](const std::string& prefix, int frame) {
        const auto stop =
            R"(,{"frame":)" + std::to_string(frame) +
            R"(,"events":[{"kind":"button_up"},{"kind":"pointer_move","x":1,"y":1}]})";
        OA_CHECK(play(prefix + stop, frame).ends_with("Options page musicoptions\n"));
        return bytes();
    };
    const auto once = volume_picture(held, 4);
    const auto after_two = volume_picture(music + twice, 4);
    OA_CHECK(once != after_two);
    const auto transfer = held + R"(,{"frame":32,"events":[{"kind":"button_up"},)"
                                 R"({"kind":"button_down","x":)";
    const std::string row = R"(,"y":223}]})";
    for (const std::string side : {"268", "414"}) {
        const auto arrow = transfer + side + row;
        OA_CHECK(volume_picture(arrow, 33) == once);
        OA_CHECK(volume_picture(arrow, 34) == (side == "268" ? after_two : page));
    }

    // Start with an edit on Sound, answer the cursor question, and then
    // save the dialog or discard all changes. Enter alone must leave the
    // question open so that the following answer still goes to it.
    const std::string ask = open + sound + sequence(4, {{425, 125}, {446, 266}}) + ",";
    auto answer_cursor =
        [&](const char* language, const std::string& answer, bool keep, bool save) {
            prefs::save(file, {{"InterfaceOptions\\Language", language}});
            const auto original = prefs::load(file);
            const auto script =
                ask +
                R"({"frame":5,"events":[{"kind":"key_down","scancode":40,"keycode":13},)"
                R"({"kind":"key_up","scancode":40,"keycode":13}]},)"
                R"({"frame":6,"events":[)" +
                answer + "]}," + sequence(7, {{save ? 500 : 139, 368}});
            const auto text = play(script, 7);
            const auto result = save ? "Options saved\n" : "Options cancelled\n";
            OA_CHECK(text.ends_with(
                std::string("Options page okcancel\nOptions page visualoptions\n") + result
            ));
            auto profile = prefs::load(file);
            if (save) {
                OA_CHECK(profile["RendererOptions\\UseHardwareCursor"] == (keep ? "1" : "0"));
                OA_CHECK(profile["SoundOptions\\SpeechFXOn"] == "0");
                OA_CHECK(profile["InterfaceOptions\\Language"] == language);
            } else {
                OA_CHECK(profile == original);
            }
        };
    const std::string a = R"({"kind":"key_down","scancode":4,"keycode":97})";
    const std::string c = R"({"kind":"key_down","scancode":6,"keycode":99})";
    const std::string o = R"({"kind":"key_down","scancode":18,"keycode":111})";
    answer_cursor("english", escape, false, true);
    answer_cursor("english", click(500, 300), true, true);
    answer_cursor("english", click(140, 300), false, true);
    answer_cursor("english", o, true, false);
    answer_cursor("english", c, false, true);
    answer_cursor("german", a, false, true);
    answer_cursor("german", o, true, true);
    answer_cursor("french", c, true, true);
    answer_cursor("french", a, false, true);

    const auto controls =
        open +
        sequence(
            2,
            {{320, 330},
             {414, 201},
             {414, 223},
             {414, 245},
             {414, 267},
             {269, 289},
             {447, 289},
             {275, 125}}
        ) +
        "," + sequence(3, {{321, 330}, {268, 223}, {269, 200}, {355, 125}}) + "," +
        sequence(4, {{321, 330}, {414, 245}, {269, 222}, {269, 200}, {425, 125}}) + "," +
        sequence(
            5,
            {{321, 330},
             {394, 200},
             {446, 244},
             {446, 222},
             {269, 222},
             {269, 266},
             {269, 244},
             {446, 266}}
        ) +
        ",";
    prefs::save(file, {});
    const auto answered =
        controls + R"({"frame":6,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},)" +
        sequence(7, {{446, 266}}) + "," +
        R"({"frame":8,"events":[{"kind":"key_down","scancode":40,"keycode":13}]},)" +
        sequence(9, {{500, 300}, {210, 125}, {500, 368}});
    OA_CHECK(play(answered, 9)
                 .ends_with(
                     "Options page visualoptions\nOptions page interfaceoptions\n"
                     "Battle frame: 800x600\nOptions saved\n"
                 ));
    auto chosen = prefs::load(file);
    OA_CHECK(chosen["InterfaceOptions\\GameSpeed"] == "11");
    OA_CHECK(chosen["InterfaceOptions\\ScrollSpeed"] == "33");
    OA_CHECK(chosen["InterfaceOptions\\TextScrollTime"] == "11");
    OA_CHECK(chosen["InterfaceOptions\\MaxTextLines"] == "11");
    OA_CHECK(chosen["InterfaceOptions\\ChatLevel"] == "0");
    OA_CHECK(chosen["InterfaceOptions\\UseLeftClickIface"] == "0");
    OA_CHECK(chosen["MusicOptions\\MusicOn"] == "0");
    OA_CHECK(chosen["SoundOptions\\SoundMode"] == "0");
    OA_CHECK(chosen["SoundOptions\\SpeechFXOn"] == "0");
    OA_CHECK(chosen["VisualOptions\\PixelSamplingRate"] == "0");
    OA_CHECK(chosen["VisualOptions\\DisplayDamageBars"] == "1");
    OA_CHECK(chosen["VisualOptions\\DoShading"] == "0");
    OA_CHECK(chosen["VisualOptions\\DrawShadows"] == "0");
    OA_CHECK(chosen["VisualOptions\\AntiAlias"] == "0");
    OA_CHECK(chosen["RendererOptions\\UseHardwareCursor"] == "1");
    const std::string size_key = "open-annihilation.screen-size";
    const auto old_pair = [](const prefs::Values& values) {
        return values.contains("VisualOptions\\InGameScreenWidth") ||
               values.contains("VisualOptions\\InGameScreenHeight");
    };
    OA_CHECK(chosen[size_key] == "800x600" && !old_pair(chosen));
    OA_CHECK(play(
                 preview +
                     sequence(
                         3, {{250, 119}, {334, 119}, {210, 180}, {440, 182}, {440, 280}, {476, 350}}
                     ),
                 3
    )
                 .ends_with("Game information closed\n"));
    OA_CHECK(prefs::load(file) == chosen);
#ifdef OA_KINGDOMS_TEST_WINDOW
    // The saved size reaches the real SDL window, including the first
    // launch after pressing OK. An invalid size leaves the menu at 640x480.
    OA_CHECK(play("", 2, false).find("The frame is presented in the window.") != std::string::npos);
    OA_CHECK(bytes().starts_with("P6\n800 600\n255\n"));
    chosen[size_key] = "8193x600";
    prefs::save(file, chosen);
    (void)play("", 2, false);
    OA_CHECK(bytes().starts_with("P6\n640 480\n255\n"));
    prefs::save(file, {});
    // Opening the menu at its own default size is not a player resize.
    OA_CHECK(
        play(open + sequence(2, {{425, 125}, {500, 368}}), 4, false).ends_with("Options saved\n")
    );
    const auto untouched = prefs::load(file);
    OA_CHECK(!untouched.contains(size_key) && !old_pair(untouched));
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
    );
    const auto user_file = prefs::default_file();
    OA_CHECK(play(open + sound + enter, 4, true, true).ends_with("Options saved\n"));
    OA_CHECK(!std::filesystem::exists(user_file));
    OA_CHECK(play(open + sound + enter, 4, false, true).ends_with("Options saved\n"));
    OA_CHECK(prefs::load(user_file)["SoundOptions\\SpeechFXOn"] == "0");
    prefs::use_location_roots(prefs::LocationLayout::host);

    // The system cursor is separate from the window snapshot. At startup
    // the saved choice must already apply even before any pointer event.
    prefs::save(file, {});
    (void)play("", 2, false);
    const auto software = bytes();
    prefs::save(file, {{"RendererOptions\\UseHardwareCursor", "1"}});
    (void)play("", 2, false);
    const auto hardware = bytes();
    OA_CHECK(hardware != software);
    (void)play(parked, 4, false);
    OA_CHECK(bytes() == hardware);
    through_settings(false);
    OA_CHECK(play(open + sequence(2, {{425, 125}, {394, 200}, {500, 368}}), 4, false)
                 .ends_with("Options saved\n"));
    OA_CHECK(bytes().starts_with("P6\n800 600\n255\n"));
#endif
    std::filesystem::remove_all(root);
}

/// Sends the installed selection shortcuts before leaving each match.
void selection_keys(std::ostream& events, bool retry) {
    bool first = true;
    const auto key = [&](int code, int scan, bool down) {
        if (!first)
            events << ',';
        first = false;
        events << R"({"kind":")" << (down ? "key_down" : "key_up") << R"(","scancode":)" << scan
               << R"(,"keycode":)" << code << '}';
    };
    const auto tap = [&](int code, int scan) {
        key(code, scan, true);
        key(code, scan, false);
    };
    if (retry) {
        tap('0', 39);
        return;
    }
    const auto control = [&](bool down) { key(0x400000e0, 224, down); };
    const auto shift = [&](bool down) { key(0x400000e1, 225, down); };
    const auto alt = [&](bool down) { key(0x400000e6, 230, down); };

    // Store all in squad ten. Adding empty squad one keeps the king, replacing clears him.
    control(true);
    tap('a', 4);
    control(false);
    alt(true);
    tap('0', 39);
    alt(false);
    control(true);
    shift(true);
    tap('1', 30);
    shift(false);
    control(false);
    tap('1', 30);
    tap('0', 39);

    // No factories yet. Add the monarch, then replace and extend by what is on screen.
    control(true);
    tap('f', 9);
    shift(true);
    tap('m', 16);
    shift(false);
    tap('f', 9);
    tap('u', 24);
    tap('f', 9);
    shift(true);
    tap('u', 24);
    shift(false);
    control(false);
}

/// Placing without ticking preserves an existing trace and permits another start.
void check_skirmish_start(
    const std::filesystem::path& installation, const std::filesystem::path& scratch
) {
    oa::kingdoms::app::Launch request{{.folder = installation, .headless = true}};
    request.terrain_map = "Abnar's Terrace";
    request.match_ticks = 0;
    request.seed = 0;
    request.trace_digest = scratch / "previous.oat";
    {
        std::ofstream previous(request.trace_digest, std::ios::binary);
        previous << "previous trace";
    }
    std::string err;
    const auto direct = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        direct.find("Requested match seed: 0\nNo tick trace written.\nTicks run: 0 of 0.") !=
        std::string::npos
    );
    std::ifstream previous(request.trace_digest, std::ios::binary);
    std::string contents;
    std::getline(previous, contents, '\0');
    OA_CHECK(contents == "previous trace");
    const auto map = direct.find("Terrain: Abnar's Terrace, 288x224 cells");
    const auto seed = direct.find("Requested match seed:");
    OA_CHECK(map < seed && seed != std::string::npos);
    if (map >= seed || seed == std::string::npos)
        return;
    const auto start = direct.substr(map, seed - map);
    OA_CHECK(start.find("Unit pool: 1501 slots, 150 per seat, one spare\n") != std::string::npos);
    OA_CHECK(
        start.find("Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells") != std::string::npos
    );
    OA_CHECK(
        start.find("Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells") !=
        std::string::npos
    );
    OA_CHECK(
        start.find(
            "Start 1 ground height: 62\nStart 2 ground height: 62\n"
            "Match types: 70, ARAKING #14, TARNECRO #59\n"
            "Play area: 1152x912 pixels.\n"
            "Loading: Player / AI Andrew, acknowledgements 1,1, gate 1\n"
            "Terrain loaded: 208 sections, 64512 plots, 16128 sight words.\n"
            "Terrain file: maps/Abnar's Terrace.tnt, 16128 graphic cells, veruna palette, 256 grey "
            "entries.\n"
            "Mission load: 100%, 87 texture archives, 412 feature files, 300 smoke slots, 2048 "
            "splash slots, damage flames 1/1/1, 31 explosion classes, gate 11.\n"
            "Match phase: 3\n"
            "LIVE slot 141 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
            "LIVE slot 177 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    OA_CHECK(
        direct.find("Loading: Player / AI Andrew, acknowledgements 1,1, gate 1\n") !=
        std::string::npos
    );
    // The two-seat shuffle can also exchange the starts before either slot is drawn.
    request.seed = 2;
    const auto swapped = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        swapped.find(
            "LIVE slot 84 ARAKING #14 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
            "LIVE slot 176 TARNECRO #59 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    OA_CHECK(
        swapped.find("Loading: Player / AI Eric, acknowledgements 1,1, gate 1\n") !=
        std::string::npos
    );
    // A fixed room skips the draw even without a battle picture.
    request.seed = 7;
    request.input_events = scratch / "fixed.json";
    {
        std::ofstream events(request.input_events);
        events << R"({"steps":[],"random_start_locations":false})";
    }
    const auto fixed = run_installed(request, 0, err);
    OA_CHECK(err.empty());
    OA_CHECK(
        fixed.find(
            "LIVE slot 54 ARAKING #14 XYZ 38797312,4063232,199229440 facing 32768 health 16000\n"
            "LIVE slot 277 TARNECRO #59 XYZ 225443840,4063232,39845888 facing 32768 health 16000\n"
        ) != std::string::npos
    );
    OA_CHECK(
        fixed.find("Loading: Player / AI Matt, acknowledgements 1,1, gate 1\n") != std::string::npos
    );
    request.terrain_map.clear();
    run_installed(request, 2, err);
    OA_CHECK(err == "Skirmish settings need --terrain and --match-ticks.\n");

    oa::kingdoms::app::Launch menu{{.folder = installation, .headless = true}};
    menu.skip_intro = true;
    menu.mute = true;
    menu.input_events = scratch / "play.json";
    {
        std::ofstream events(menu.input_events);
        events << R"({"steps":[)";

        // Start, leave by the battle menu, then start again and leave the same way.
        struct Click {
            int x, y;
        };

        constexpr Click skirmish{121, 298}, play{563, 432}, exit{256, 204}, main_menu{256, 200};
        int frame = 1;
        const auto click = [&](const Click& at) {
            if (frame > 1)
                events << ',';
            events << R"({"frame":)" << ++frame << R"(,"events":[)";
            for (const auto* kind : {"pointer_move", "button_down", "button_up"}) {
                if (std::string_view(kind) != "pointer_move")
                    events << ',';
                events << R"({"kind":")" << kind << R"(","x":)" << at.x << R"(,"y":)" << at.y
                       << '}';
            }
            events << "]}";
        };
        for (const bool again : {false, true}) {
            click(skirmish);
            click(play);
            events << R"(,{"frame":)" << ++frame << R"(,"events":[)";
            selection_keys(events, again);
            events << R"(]},{"frame":)" << ++frame
                   << R"(,"events":[{"kind":"key_down","scancode":58,"keycode":1073741882},)"
                      R"({"kind":"key_up","scancode":58,"keycode":1073741882}]})";
            click(exit);
            click(main_menu);
        }
        menu.frame_limit = frame;
        events << "]}";
    }
    const auto report = run_installed(menu, 0, err);
    OA_CHECK(err.empty());
    // Play uses the session seed. The occupied slot and heading can vary.
    constexpr std::string_view menu_start = "Terrain: Abnar's Terrace, 288x224 cells";
    const auto first = report.find(menu_start);
    OA_CHECK(first != std::string::npos);
    if (first == std::string::npos)
        return;
    const auto retry = report.find(menu_start, first + menu_start.size());
    OA_CHECK(retry != std::string::npos);
    const auto check_commanders = [](std::string_view log, bool again) {
        OA_CHECK(log.find("Play area: 512x432 pixels.") != std::string_view::npos);
        OA_CHECK(
            log.find("Seat 0 (local, ARA), slots 1-150: StartPos1 37,190 cells") !=
            std::string_view::npos
        );
        OA_CHECK(
            log.find("Seat 1 (computer, TAR), slots 151-300: StartPos2 215,38 cells") !=
            std::string_view::npos
        );
        OA_CHECK(log.find("Loading: Player / AI ") != std::string_view::npos);
        OA_CHECK(log.find("Match phase: 3") != std::string_view::npos);
        const auto first = log.find("LIVE slot ");
        OA_CHECK(first != std::string_view::npos);
        if (first == std::string_view::npos)
            return;
        const auto second = log.find("LIVE slot ", first + 1);
        OA_CHECK(second != std::string_view::npos);
        if (second == std::string_view::npos)
            return;
        OA_CHECK(log.find(" ARAKING #14 XYZ ", first) < second);
        OA_CHECK(log.find(" TARNECRO #59 XYZ ", second) != std::string_view::npos);
        OA_CHECK(log.find("LIVE slot ", second + 1) == std::string_view::npos);
        OA_CHECK(log.find("Skirmish battle at tick 1,", second) != std::string_view::npos);

        std::istringstream roster{std::string(log.substr(first))};
        std::string line, slot, selections;
        roster >> line >> line >> slot;
        while (std::getline(roster, line))
            if (line.starts_with("Selected "))
                selections += line + '\n';
        const std::string empty = "Selected local units: 0.\n";
        const std::string king = "Selected local units: 1.\nSelected slot " + slot + "\n";
        if (again)
            OA_CHECK(selections == empty);
        else {
            const auto squads = king + king + empty + king;
            const auto filters = empty + king + empty + king + empty + king;
            if (selections != squads + filters)
                std::fprintf(stderr, "Unexpected selections:\n%s", selections.c_str());
            OA_CHECK(selections == squads + filters);
        }
    };
    if (retry == std::string::npos)
        return;
    check_commanders(report.substr(first, retry - first), false);
    check_commanders(report.substr(retry), true);
    OA_CHECK(report.find("OA screen mainmenu1", retry) != std::string::npos);
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/install_test.txt"
};

enum StagesBuffer : int8_t { stages_load };

struct StagesCase {
    const char* name{};
    uint8_t load_percent[9]{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& stages_cases = reference_file.cases<StagesCase, 4>("stages");

/// The interactive chapter uses the window movie player, and its battle ends by the menu's Exit.
void chapter_movie(const std::filesystem::path& folder) {
    using namespace oa::kingdoms::app;
    using Kind = MenuEvent::Kind;
    const auto home = oa::test::make_scratch_directory("kingdoms-chapter");
    Runtime run(quiet);
    run.folder = folder;
    run.profiles = home;
    run.headless = true;
    run.seed = 7;
    run.preferences_file = home / "options";
    run.skip_intro = true;
    run.cinema.muted = true;
    auto hooks = run.game_hooks();
    if (hooks.create(hooks.context)) {
        run.cinema.input = {
            {Kind::press, 320, 300},
            {Kind::release, 320, 300},
            {Kind::key, 0, 0, 'a'},
            {Kind::key, 0, 0, menu_keys::enter}
        };
        OA_CHECK(hooks.receive_input(hooks.context));
        using Screen = oa::kingdoms::ui::screens_campaign::Screen;
        OA_CHECK(run.story && run.story->journal.screen == Screen::book);
        if (!run.story)
            return;
        const char* labels[] = {"LOAD_MAPDATA", "LOAD_UNITS", "LOAD_FEATURES", "LOAD_MOVEINFO"};
        size_t step = 0;
        std::vector<uint16_t> last;
        run.ground.present_loading = [&](const auto& frame) {
            const auto& journal = run.story->journal;
            const bool ready = step == std::size(stages_cases);
            OA_CHECK(step <= std::size(stages_cases));
            if (step > std::size(stages_cases))
                return;
            const auto percent = ready ? 100 : stages_cases[step].result;
            const char* label = ready ? "LOAD_MOVEINFO" : labels[step];
            std::string status =
                oa::kingdoms::data::languages::translate(&journal.captions(), label);
            status += ":  100%";
            int hidden = 0;
            bool text = false, number = false, bar = false, name = false;
            for (const auto& field : journal.root.children) {
                const std::string_view control_name = field.name.text;
                if (control_name == "LoadText")
                    text = field.enabled && field.texts.at(1).text.text == status &&
                           field.texts.at(1).text.length == static_cast<int32_t>(status.size());
                if (control_name == "LoadMap")
                    name = field.texts.at(1).text.text == "All Hell Broken Loose";
                if (control_name == "Percent")
                    number = field.enabled &&
                             field.texts.at(1).text.text == std::to_string(percent) + "%";
                if (control_name == "MainProgress")
                    bar = field.enabled && field.value == percent && field.range == 100;
                if (control_name.starts_with("Player") && !field.enabled)
                    ++hidden;
            }
            OA_CHECK(name && text && number && bar && hidden == 21);
            OA_CHECK(frame.width() == 640 && frame.height() == 480);
            if (step)
                OA_CHECK(!std::equal(last.begin(), last.end(), frame.pixels()));
            last.assign(frame.pixels(), frame.pixels() + frame.pixel_count());
            ++step;
        };
        const auto press = [&](int key) {
            run.cinema.input = {{Kind::key, 0, 0, key}, {Kind::key_up, 0, 0, key}};
            OA_CHECK(hooks.receive_input(hooks.context));
        };
        // Play, with the key that skips the films waiting behind it.
        const auto play = [&] {
            run.cinema.input = {
                {Kind::key, 0, 0, menu_keys::enter}, {Kind::key, 0, 0, menu_keys::escape}
            };
            OA_CHECK(hooks.receive_input(hooks.context));
        };
        play();
        OA_CHECK(step == 5 && run.match_completed && run.battle);
        OA_CHECK(std::any_of(run.pending.begin(), run.pending.end(), [](const auto& report) {
            return report.find("Loading: a, 200 units per seat") != std::string::npos;
        }));
        OA_CHECK(
            std::equal(
                last.begin(),
                last.end(),
                run.frame->pixels(),
                run.frame->pixels() + run.frame->pixel_count()
            )
        );
        // Escape in the side's film leaves out the chapter's.
        OA_CHECK(run.cinema.film == "Movies\\ARAMON.bik");
        OA_CHECK(
            run.story &&
            run.story->journal.screen == oa::kingdoms::ui::screens_campaign::Screen::loading
        );
        OA_CHECK(run.cinema.input.empty());
        // The battle opens by itself, and waits under the chapter's aims for a key.
        OA_CHECK(run.showing_battle && hooks.step(hooks.context));
        OA_CHECK(run.battle && battle_aims_open(*run.battle));
        run.cinema.input = {{Kind::press, 256, 200}, {Kind::release, 256, 200}};
        OA_CHECK(hooks.receive_input(hooks.context) && battle_aims_open(*run.battle));
        press(' ');
        OA_CHECK(!battle_aims_open(*run.battle) && hooks.step(hooks.context));
        // Escape leaves the battle running. The menu's Exit and Main Menu end it.
        press(menu_keys::escape);
        OA_CHECK(run.showing_battle && run.battle);
        press(menu_keys::f1);
        for (const int y : {204, 200}) {
            run.cinema.input = {
                {Kind::move, 256, y}, {Kind::press, 256, y}, {Kind::release, 256, y}
            };
            OA_CHECK(hooks.receive_input(hooks.context));
        }
        OA_CHECK(!run.showing_battle && !run.battle && !run.story);
        run.cinema.input = {
            {Kind::press, 320, 300},
            {Kind::release, 320, 300},
            {Kind::key, 0, 0, 'a'},
            {Kind::key, 0, 0, menu_keys::enter}
        };
        OA_CHECK(hooks.receive_input(hooks.context));
        OA_CHECK(run.story && run.story->journal.screen == Screen::book);
        if (!run.story)
            return;
        OA_CHECK(
            run.story->journal.mission() == "takmission01_mt" && run.story->journal.player() == "a"
        );
        // The illustration offers no action and the orders wait for Play.
        run.pending.clear();
        run.cinema.input = {{Kind::move, 425, 215}};
        OA_CHECK(hooks.receive_input(hooks.context));
        OA_CHECK(run.story->notice.empty());
        run.cinema.input = {{Kind::press, 425, 215}, {Kind::release, 425, 215}};
        OA_CHECK(hooks.receive_input(hooks.context));
        OA_CHECK(run.story->journal.screen == Screen::book);
        OA_CHECK(std::ranges::find(run.pending, run.story->orders) == run.pending.end());

        // A bounded capture ends on the battlefield, with no loading panel to restore.
        run.ground.present_loading = {};
        run.match_ticks = 1;
        run.snapshot = home / "battle.ppm";
        play();
        OA_CHECK(run.showing_battle && run.match_completed && !run.battle);
        OA_CHECK(!run.story->loading_picture);
        press(menu_keys::escape);
        OA_CHECK(!run.showing_battle && run.story->journal.screen == Screen::book);
        run.cinema.open_menu("MainMenu1.gui");
        OA_CHECK(!run.story && !run.covered_menu && run.menu);
    } else {
        OA_CHECK(false);
    }
    std::filesystem::remove_all(home);
}

/// Exercise an empty dialog and one whose progress bar crosses the left
/// edge. Only a temporary copy of the layout changes.
void loading_edges(
    oa::AssetStore& assets,
    const std::vector<oa::DiscoveredArchive>& archives,
    const oa::kingdoms::app::InterfaceLabels& labels
) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-load");
    std::filesystem::create_directory(scratch / "guis");
    std::ofstream(scratch / "guis" / "LoadScreen.gui") << " ";
    oa::AssetStore empty(scratch);
    oa::kingdoms::present::surface::Frame target(640, 480);
    try {
        oa::kingdoms::app::LoadDialog missing(empty, labels, target, "Map", 2);
        OA_CHECK(false);
    } catch (const std::runtime_error& problem) {
        OA_CHECK(std::string_view(problem.what()) == "Could not read the loading screen.");
    }

    auto file = assets.read("guis/LoadScreen.gui");
    auto parsed = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}
    );
    if (!parsed.ok()) {
        OA_CHECK(false);
        return;
    }
    int row = -1;
    auto move_bar = [&](auto& visit, oa::formats::gui::Widget& widget) -> void {
        if (widget.name.text == "MainProgress") {
            widget.x = -1;
            row = widget.y;
        }
        for (auto& child : widget.children)
            visit(visit, child);
    };
    for (auto& root : parsed.value->roots)
        move_bar(move_bar, root);
    if (row < 0 || row >= target.height()) {
        OA_CHECK(false);
        return;
    }
    {
        std::ofstream copy(scratch / "guis" / "LoadScreen.gui", std::ios::binary);
        for (const auto& token : oa::formats::gui::tokens(*parsed.value))
            copy << token << ' ';
    }
    oa::AssetStore overlay(scratch);
    for (const auto& archive : archives)
        if (archive.mounted)
            overlay.mount(archive.path);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::app::LoadDialog dialog(overlay, labels, target, "Map", 2);
    dialog.update(*game, {.map = 100, .terrain = 100, .map_data = 100});
    const auto* pixels = target.pixels() + row * target.stride();
    // The clipped end is as blue as the rest, over whatever stone lies behind it.
    constexpr int blue_of_the_bar = 8;
    for (int x = 0; x <= 25; ++x)
        OA_CHECK((pixels[x] & 31) >= blue_of_the_bar);
    std::filesystem::remove_all(scratch);
}

/// A picture's 5-bit samples, for a comparison with one seen on the original's screen.
std::string picture_digest(
    const oa::kingdoms::present::surface::Frame& frame, int x, int y, int width, int height
) {
    std::vector<uint8_t> bytes;
    for (int row = y; row < y + height; ++row)
        for (int column = x; column < x + width; ++column) {
            const uint16_t pixel = frame.pixels()[row * frame.stride() + column];
            bytes.push_back(static_cast<uint8_t>((pixel >> 10) & 31));
            bytes.push_back(static_cast<uint8_t>((pixel >> 5) & 31));
            bytes.push_back(static_cast<uint8_t>(pixel & 31));
        }
    oa::base::sha256::Hasher hash;
    oa::base::sha256::update(hash, bytes);
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::finish(hash));
    return std::string(hex.data(), hex.size());
}

/// The first mission at 18%, held against a picture of the original's screen then.
void loading_a_mission(oa::AssetStore& assets, const oa::kingdoms::app::InterfaceLabels& labels) {
    oa::kingdoms::present::surface::Frame frame(640, 480);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::app::LoadDialog dialog(assets, labels, frame, "All Hell Broken Loose", 1);
    game->start_percent = 100;
    game->load_percent = 20;
    // The film shows the picture looked up by the update before.
    dialog.update(*game, {.textures = 100});
    dialog.update(*game, {.textures = 100});
    OA_CHECK(dialog.percent == 18);
    // The name and most of the film, then the rest of it, the captions and the bar. A patch
    // of the film between them is one of its pictures further on the original's screen.
    OA_CHECK(
        picture_digest(frame, 0, 0, 640, 194) ==
        "ce00097a4b094d697e72634fddb8a18b9c3850c4fb8949e53be0bd2fd0fe089b"
    );
    OA_CHECK(
        picture_digest(frame, 0, 212, 640, 268) ==
        "f2cc820fce01ad39e65f702a515d8b3aa63a5c4b70020a2e0859dd6c6219d3b0"
    );
}

/// While a network match waits for a player's list of units, the screen names that player. The
/// installed screen has no line for it, so this one gives the map's line that name.
void loading_waits(
    oa::AssetStore& assets,
    const std::vector<oa::DiscoveredArchive>& archives,
    const oa::kingdoms::app::InterfaceLabels& labels
) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-load-waits");
    std::filesystem::create_directory(scratch / "guis");
    const auto file = assets.read("guis/LoadScreen.gui");
    std::string screen(file.bytes.begin(), file.bytes.end());
    const auto map_line = screen.find("7 LoadMap");
    OA_CHECK(map_line != std::string::npos);
    if (map_line == std::string::npos)
        return;
    screen.replace(map_line, std::strlen("7 LoadMap"), "11 Multiplayer");
    std::ofstream(scratch / "guis" / "LoadScreen.gui", std::ios::binary) << screen;
    oa::AssetStore overlay(scratch);
    for (const auto& archive : archives)
        if (archive.mounted)
            overlay.mount(archive.path);
    oa::kingdoms::present::surface::Frame frame(640, 480);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    constexpr int32_t network = 3;
    oa::kingdoms::app::LoadDialog dialog(overlay, labels, frame, "Abnar's Terrace", network);
    const auto line = [&dialog] {
        for (const auto& child : dialog.panel().children)
            if (child.name.text == "Multiplayer" && !child.texts.empty())
                return child.texts.front().text.text;
        return std::string("no such line");
    };
    const char* late = "Bea";
    dialog.waiting_name = [&late] { return late; };
    dialog.update(*game, {});
    OA_CHECK(line().ends_with(" Bea"));
    late = nullptr;
    dialog.update(*game, {});
    OA_CHECK(line().empty());
    std::filesystem::remove_all(scratch);
}

/// The application draws the installed dialog, controls and animation together.
void loading_panel(const std::filesystem::path& folder, const std::filesystem::path& directory) {
    namespace video = oa::kingdoms::media::video;
    using oa::kingdoms::present::surface::Frame;
    oa::AssetStore assets(folder);
    const auto archives = assets.discover(oa::kingdoms_discovery_plan());
    oa::kingdoms::app::InterfaceLabels labels{};
    labels.load(assets, nullptr);
    loading_edges(assets, archives, labels);
    loading_a_mission(assets, labels);
    loading_waits(assets, archives, labels);
    Frame frame(640, 480);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::app::LoadDialog owner(assets, labels, frame, "Abnar's Terrace", 2);
    OA_CHECK(owner.screen.movie_frames == 234);
    OA_CHECK(owner.screen.movie.locked == 168 && owner.screen.movie.lock_arg == 46);
    Frame first(640, 480);
    // The four installed-length seeks checked in the movie test.
    constexpr uint32_t next[] = {95, 135, 154, 175};
    static_assert(std::size(next) == oa::test::row_count<decltype(stages_cases)>);
    for (size_t i = 0; i < std::size(stages_cases); ++i) {
        const auto& stage = stages_cases[i];
        const auto& marks = stage.load_percent;
        game->start_percent = marks[0];
        game->load_percent = marks[2];
        owner.update(*game, {marks[1], marks[3], marks[4], marks[5], marks[6], marks[7], marks[8]});
        OA_CHECK(owner.percent == stage.result);
        OA_CHECK(owner.clip.picture.index + 1 == (i == 0 ? 1u : next[i - 1]));
        OA_CHECK(owner.storage.movie.frame == next[i]);
        if (i == 0)
            first = frame;
    }
    OA_CHECK(first.pixels()[0] != 0 || first.pixels()[100 * first.stride() + 100] != 0);
    const auto changed = [&](int x, int y, int width, int height) {
        for (int row = y; row < y + height; ++row) {
            const auto offset = row * frame.stride() + x;
            if (!std::equal(
                    first.pixels() + offset,
                    first.pixels() + offset + width,
                    frame.pixels() + offset
                ))
                return true;
        }
        return false;
    };
    OA_CHECK(changed(168, 46, 422, 351));
    OA_CHECK(changed(17, 422, 490, 20));
    OA_CHECK(changed(520, 422, 94, 20));
    OA_CHECK(changed(19, 444, 597, 10));
    OA_CHECK(!changed(401, 4, 227, 20));
    // Take the picture from actual map setup, after closing its dialog.
    oa::kingdoms::app::Runtime setup(quiet);
    setup.folder = folder;
    setup.headless = true;
    setup.terrain_map = "Abnar's Terrace";
    setup.match_ticks = 0;
    auto hooks = setup.game_hooks();
    if (!hooks.create(hooks.context) || !setup.frame) {
        OA_CHECK(false);
        return;
    }
    OA_CHECK(
        setup.terrain_report.find("Loading screen: 41% to 75%, movie picture 154 of 234\n") !=
        std::string::npos
    );
    OA_CHECK(setup.frame->width() == 640 && setup.frame->height() == 480);
    OA_CHECK(
        std::equal(
            frame.pixels(),
            frame.pixels() + frame.pixel_count(),
            setup.frame->pixels(),
            setup.frame->pixels() + setup.frame->pixel_count()
        )
    );
    oa::test::capture_kingdoms_frame(
        directory,
        "x_loadscreen_movie",
        video::load_screen_movie,
        owner.clip.picture.index,
        *setup.frame
    );
}

/// Start both installed menus through the same shell callbacks as the game.
/// The final victory always selects the later menu and makes it interactive.
void movie_handoffs(const std::filesystem::path& folder, const std::filesystem::path& captures) {
    namespace app = oa::kingdoms::app;
    namespace movies = oa::kingdoms::ui::screens_movies;
    std::vector<uint16_t> main_picture;
    for (bool earlier : {false, true}) {
        app::Runtime run(quiet);
        run.folder = folder;
        run.headless = true;
        run.skip_intro = true;
        run.script.earlier_menu = earlier;
        run.script.battle_menu_preview = earlier;
        auto hooks = run.game_hooks();
        if (!hooks.create(hooks.context)) {
            OA_CHECK(false);
            return;
        }
        const auto pixels = [&] {
            const auto* data = run.frame->pixels();
            return std::vector<uint16_t>(data, data + run.frame->pixel_count());
        };
        if (earlier)
            OA_CHECK(pixels() != main_picture);
        else
            main_picture = pixels();
        auto& cinema = run.cinema;
        auto screens = cinema.screens(*run.store);
        const app::MenuEvent escape{app::MenuEvent::Kind::key, 0, 0, app::menu_keys::escape};
        if (!earlier) {
            // A click over Exit skips Credits. Its release goes back to
            // the menu. Escape bounds playback if the click was missed.
            cinema.input.push_back({app::MenuEvent::Kind::press, 87, 432});
            cinema.input.push_back({app::MenuEvent::Kind::release, 87, 432});
            cinema.input.push_back(escape);
            screens.video_play_menu_movie();
            OA_CHECK(cinema.player.result == 2 && cinema.input.size() == 2);
            if (!cinema.input.empty())
                cinema.input.pop_back();
            OA_CHECK(hooks.receive_input(hooks.context));
            OA_CHECK(!run.menu->quit());
            cinema.input.push_back(escape);
            OA_CHECK(screens.video_play_bink(movies::first_time_movie) == 2);
            OA_CHECK(cinema.film == "Boneyards\\Metagame\\FTUIMovie.bik");
        }
        // Leave one menu under a pause panel and one with a button held down.
        if (earlier)
            cinema.input.push_back({app::MenuEvent::Kind::key, 0, 0, app::menu_keys::f2});
        else
            cinema.input.push_back({app::MenuEvent::Kind::press, 87, 432});
        OA_CHECK(hooks.receive_input(hooks.context));
        OA_CHECK(bool(run.covered_menu) == earlier);
        run.changed = false;
        // The results owner selects the final-win branch. Use the installed
        // panel and its real button activation at that boundary.
        const auto file = run.store->read("guis/victoryara.gui");
        const auto victory = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}
        );
        OA_CHECK(victory.ok() && !victory.value->roots.empty());
        if (!victory.ok() || victory.value->roots.empty())
            return;
        app::MenuInput result(victory.value->roots.front());
        (void)result.handle({app::MenuEvent::Kind::press, 553, 432});
        OA_CHECK(result.take_choice().empty());
        (void)result.handle({app::MenuEvent::Kind::release, 553, 432});
        const auto choice = result.take_choice();
        OA_CHECK(choice == "Proceed");
        oa::kingdoms::KingdomsWindow panel{};
        cinema.input.push_back(escape);
        if (choice == "Proceed")
            screens.video_play_end_movie(panel);
        OA_CHECK(cinema.film == "Movies\\Victory.bik");
        OA_CHECK(panel.close == 1 && run.changed && !run.script.earlier_menu);
        OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
        OA_CHECK(!run.covered_menu);
        OA_CHECK(run.background == "anims/TitleScreen.jpg");
        OA_CHECK(pixels() == main_picture);
        if (earlier)
            oa::test::capture_kingdoms_frame(
                captures, "mainmenu1", "MainMenu1.gui after Victory", 0, *run.frame
            );
        cinema.input.push_back({app::MenuEvent::Kind::release, 87, 432});
        OA_CHECK(hooks.receive_input(hooks.context));
        cinema.input.push_back({app::MenuEvent::Kind::press, 87, 432});
        cinema.input.push_back({app::MenuEvent::Kind::release, 87, 432});
        OA_CHECK(!hooks.receive_input(hooks.context));
        OA_CHECK(run.menu->quit());
    }
}

#ifdef OA_KINGDOMS_TEST_WINDOW
/// Queue a period after the first visible picture. Read the texture back without
/// uploading the canvas again, so clearing memory alone would fail.
void period_clears_movie(const std::filesystem::path& folder, const std::filesystem::path& dir) {
    namespace app = oa::kingdoms::app;
    namespace movies = oa::kingdoms::ui::screens_movies;

    struct Playback : app::Cinema {
        decltype(movies::MovieHooks::present) display{};
        unsigned visible{};
    } host;

    app::Window window;
    window.open("Credits", 640, 480);
    MenuMusic music;
    host.music = &music;
    host.window = &window;
    host.muted = true;
    oa::AssetStore assets(folder);
    assets.discover(oa::kingdoms_discovery_plan());
    auto screens = host.screens(assets);
    host.display = screens.hooks.present;
    screens.hooks.present = [](void* p,
                               std::string_view name,
                               const oa::kingdoms::present::surface::Frame& frame,
                               const oa::formats::bink::Frame& picture) {
        auto& cinema = *static_cast<Playback*>(static_cast<app::Cinema*>(p));
        OA_CHECK(static_cast<MenuMusic*>(cinema.music)->events == "pause ");
        cinema.display(p, name, frame, picture);
        if (std::any_of(
                frame.pixels(),
                frame.pixels() + frame.pixel_count(),
                [](uint16_t pixel) { return pixel != 0; }
            ) &&
            ++cinema.visible == 1) {
            SDL_Event key{};
            key.type = SDL_EVENT_KEY_DOWN;
            key.key.key = SDLK_PERIOD;
            OA_CHECK(SDL_PushEvent(&key));
            key.key.mod = SDL_KMOD_ALT;
            key.key.key = SDLK_F3;
            OA_CHECK(SDL_PushEvent(&key));
        }
    };
    screens.video_play_menu_movie();
    OA_CHECK(host.player.result == 2);
    OA_CHECK(music.events == "pause resume");
    OA_CHECK(host.visible == 1 && !host.failure);
    OA_CHECK(screens.hooks.poll(&host) == movies::Event::system_key);
    const auto path = dir / "after-period.ppm";
    host.canvas.fill(0x7fff);
    window.present(host.canvas, false, &path);
    std::ifstream file(path, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), {}};
    OA_CHECK(bytes.ends_with(std::string(640 * 480 * 3, '\0')));
}
#endif

/// An enabled logo returns to the installed menu. Press Credits, skip with
/// a character, then activate Exit on that same menu.
void movies_return_to_menu(const std::filesystem::path& folder) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-cinema");
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.headless = true;
#ifdef OA_KINGDOMS_TEST_WINDOW
    // Headless playback on the requested dummy driver still skips movie packets.
    MovieAudio device;
    oa::audio::set_sound_output(&device);
    launch.mute = false;
#endif
    launch.input_events = scratch / "movies.json";
    launch.frame_limit = 3;
    // If the period is lost, the movie consumes Exit. Escape after that
    // click keeps even a broken run from waiting through the whole film.
    constexpr auto credits =
        R"({"frame":2,"events":[{"kind":"button_down","x":159,"y":107},{"kind":"button_up"},
          {"kind":"key_down","scancode":55,"keycode":46},
          {"kind":"button_down","x":87,"y":432},{"kind":"button_up"},
          {"kind":"key_down","scancode":41,"keycode":27}]} ]})";
    std::ofstream(launch.input_events) << R"({"steps":[)" << credits;
#ifdef OA_KINGDOMS_TEST_WINDOW
    // A failed device opens a notice over the menu. Accept it before pressing Credits.
    const auto normal = launch.input_events;
    launch.input_events = scratch / "no-sound.json";
    std::ofstream(launch.input_events)
        << R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":40,"keycode":13}]},)"
        << credits;
#endif

    std::ostringstream output;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    const auto status = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    OA_CHECK(output.str().find("The intro is not played.") == std::string::npos);
    constexpr auto sequence = "Movies\\logo.bik finished. MainMenu1.gui\n"
#ifdef OA_KINGDOMS_TEST_WINDOW
                              "OA screen mainmenu1\n"
#endif
                              "Movies\\Credits.bik finished. MainMenu1.gui\n"
                              "Exit was clicked: the game ends.\n";
    OA_CHECK(output.str().ends_with(sequence));
#ifdef OA_KINGDOMS_TEST_WINDOW
    OA_CHECK(device.starts == 1 && device.packets == 0);
    period_clears_movie(folder, scratch);
    // The first Credits picture has sound. Check the mute switch, an
    // unavailable device and then an accepting stream on the dummy window.
    oa::app::GameStartFacts facts;
    facts.folder = folder;
    facts.input_events = normal;
    facts.frame_limit = launch.frame_limit;
    const std::string options[] = {"--skip-intro", "--mute"};
    facts.command_words = options;
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts, quiet) == 0);
    OA_CHECK(device.starts == 1 && device.packets == 0);
    facts.command_words = std::span(options).first(1);
    facts.input_events = launch.input_events;
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts, quiet) == 0);
    OA_CHECK(device.starts == 2 && device.stops == 0 && device.packets == 0);
    device.available = true;
    facts.input_events = normal;
    OA_CHECK(oa::kingdoms::app::start_from_command_line(facts, quiet) == 0);
    OA_CHECK(device.starts == 4 && device.stops == 2);
    OA_CHECK(device.resumes == 1 && device.packets == 1 && device.releases == 1);
    OA_CHECK(device.blocks == 1 && device.active_music == 0);
    OA_CHECK(device.music == "play pause resume pause close ");
    oa::audio::set_sound_output(nullptr);
#endif
    std::filesystem::remove_all(scratch);
}

/// The installed chooser must accept both favorites without another edit or row click.
void installed_campaign_favorites(const std::filesystem::path& folder) {
    namespace app = oa::kingdoms::app;
    using Kind = app::MenuEvent::Kind;
    const auto scratch = oa::test::make_scratch_directory("menu-favorites");
    const auto profile = scratch / "preferences";
    oa::platform::preferences::save(
        profile,
        {{"GameOptions\\FavoriteUser", "ada"},
         {"GameOptions\\FavoriteCampaign", "The Iron Plague.tdf"}}
    );
    oa::test::QuietGameServices shell;
    shell.request.profile = &profile;
    app::Runtime run(shell);
    run.folder = folder;
    run.preferences_file = profile;
    run.headless = true;
    run.skip_intro = true;
    run.cinema.muted = true;
    run.frame_limit = 3;
    run.profiles = scratch;
    for (const char* name : {"Aaron", "Ada"})
        std::filesystem::create_directories(scratch / "SavedGames" / name);
    run.progress[{"Aaron", "book of darien.tdf"}] = 1;
    run.progress[{"Ada", "the iron plague.tdf"}] = 2;
    const auto hooks = run.game_hooks();
    OA_CHECK(hooks.create(&run));
    if (run.menu) {
        run.cinema.input.push_back({Kind::press, 320, 300});
        run.cinema.input.push_back({Kind::key, 0, 0, app::menu_keys::escape});
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(run.oa_screens->screen_id() == "playerdialogue");
        OA_CHECK(run.menu->edit_text() == "Ada");
        OA_CHECK(
            std::any_of(
                run.panel_root.children.begin(),
                run.panel_root.children.end(),
                [](const auto& control) {
                    return control.name.text == "PlayerEditName" &&
                           control.edit_text.text == "Ada" && control.edit_text.length == 3;
                }
            )
        );
        OA_CHECK(
            std::count(
                run.pending.begin(), run.pending.end(), "Requested guis/playercampaigndialogue.gui"
            ) == 1
        );
        run.cinema.input.push_back({Kind::move, 501, 374});
        run.cinema.input.push_back({Kind::press, 501, 374});
        run.cinema.input.push_back({Kind::release, 501, 374});
        OA_CHECK(hooks.receive_input(&run));
        OA_CHECK(run.oa_screens->screen_id() == "bod");
        OA_CHECK(std::any_of(run.pending.begin(), run.pending.end(), [](const auto& line) {
            return line.starts_with("The Iron Plague, chapter 2: ");
        }));
        hooks.shutdown(&run);
    }
    std::filesystem::remove_all(scratch);
}

/// The name box of Play the Adventure over the players there are, worked with the mouse and the
/// keyboard. The names, the presses and what the field shows are the original's, recorded.
void installed_name_box(const std::filesystem::path& folder) {
    namespace app = oa::kingdoms::app;
    using Kind = app::MenuEvent::Kind;

    struct Step {
        int32_t row;            ///< the row to press, or -1
        std::string_view typed; ///< the letters to type after it
        std::string_view field; ///< what the field shows then
    };

    struct Box {
        std::vector<std::string> players;
        std::vector<Step> steps;
        std::string_view opened; ///< the player whose book OK opens, or none while it is dark
        std::string_view back;   ///< the field after Change User: the list's first leaves it empty
    };

    const std::string wide = "Walabcdefghijklmnopqrstu", just = "Walabcdefghijklmnopr";
    const std::string narrow(32, 'i');
    const Box boxes[] = {
        {{}, {}, "", ""},
        {{}, {{-1, "x", "x"}}, "x", ""},
        // A narrow letter finds room where a wide one did not, and no count ends the name.
        {{}, {{-1, "Walabcdefghijklmnoprs", just}}, just, ""},
        {{}, {{-1, narrow, narrow}}, narrow, ""},
        {{"Walk"}, {}, "Walk", ""},
        {{"Walk"}, {{0, "", ""}, {-1, "Zed", "Zed"}, {0, "", "Zed"}}, "Zed", "Zed"},
        {{"Aaron", "Berta", "Walk"}, {}, "Aaron", ""},
        {{"Aaron", "Berta", "Walk"},
         {{1, "", "Berta"}, {-1, "x", "Bertax"}, {1, "", "Bertax"}, {2, "", "Walk"}},
         "Walk",
         "Walk"},
        {{"Ada", wide, just},
         {{2, "", "Walabcdefghijklmnopr"}, {0, "", "Ada"}, {1, "", "Walabcdefghijklmnop"}},
         wide,
         "Walabcdefghijklmnop"},
    };
    for (const auto& box : boxes) {
        const auto scratch = oa::test::make_scratch_directory("name-box");
        for (const auto& name : box.players)
            std::filesystem::create_directories(scratch / "SavedGames" / name);
        app::Runtime run(quiet);
        run.folder = folder;
        run.preferences_file = scratch / "preferences";
        run.profiles = scratch;
        run.headless = true;
        run.skip_intro = true;
        run.cinema.muted = true;
        run.frame_limit = 3;
        const auto hooks = run.game_hooks();
        OA_CHECK(hooks.create(&run));
        const auto press = [&](int32_t x, int32_t y) {
            for (const auto kind : {Kind::move, Kind::press, Kind::release})
                run.cinema.input.push_back({kind, x, y});
            OA_CHECK(hooks.receive_input(&run));
        };
        press(320, 300);
        if (run.cinema.input.empty() && run.menu && run.story) {
            OA_CHECK(run.menu->edit_text().empty());
            for (const auto& step : box.steps) {
                constexpr int32_t first_row = 215, row_height = 22;
                // The presses are too far apart for a double click.
                run.last_row.clear();
                if (step.row >= 0)
                    press(199, first_row + row_height * step.row);
                for (const char letter : step.typed)
                    run.cinema.input.push_back({Kind::key, 0, 0, letter});
                OA_CHECK(hooks.receive_input(&run));
                OA_CHECK(run.menu->edit_text() == step.field);
            }
            press(501, 374);
            const bool open = !box.opened.empty();
            OA_CHECK(run.oa_screens->screen_id() == (open ? "bod" : "playerdialogue"));
            OA_CHECK(run.story->journal.player() == box.opened);
            if (!open) {
                // Pressing the dark OK takes the keys away from the name field.
                run.cinema.input.push_back({Kind::key, 0, 0, 'x'});
                OA_CHECK(hooks.receive_input(&run));
                OA_CHECK(run.menu->edit_text().empty());
            } else {
                press(143, 431);
                OA_CHECK(run.oa_screens->screen_id() == "playerdialogue");
                OA_CHECK(run.menu->edit_text() == box.back);
                if (box.opened == "Walk" && box.players.size() == 3) {
                    // Leave another row highlighted, cancel Change User and leave the book.
                    press(199, 237);
                    OA_CHECK(run.menu->edit_text() == "Berta");
                    const app::MenuEvent escape{Kind::key, 0, 0, app::menu_keys::escape};
                    run.cinema.input.push_back(escape);
                    run.cinema.input.push_back(escape);
                    OA_CHECK(hooks.receive_input(&run));
                    OA_CHECK(run.oa_screens->screen_id() == "mainmenu1");
                    press(320, 300);
                    OA_CHECK(run.oa_screens->screen_id() == "playerdialogue");
                    OA_CHECK(run.menu->edit_text() == "Walk");
                }
            }
        } else
            OA_CHECK(false);
        hooks.shutdown(&run);
        if (box.opened == "Walk" && box.players.size() == 3) {
            // A new game reads the same profile from disk.
            app::Runtime next(quiet);
            next.folder = folder;
            next.preferences_file = scratch / "preferences";
            next.profiles = scratch;
            next.headless = true;
            next.skip_intro = true;
            next.cinema.muted = true;
            next.frame_limit = 3;
            const auto restart = next.game_hooks();
            OA_CHECK(restart.create(&next));
            next.cinema.input.push_back({Kind::press, 320, 300});
            OA_CHECK(restart.receive_input(&next));
            OA_CHECK(next.oa_screens->screen_id() == "playerdialogue");
            OA_CHECK(next.menu && next.menu->edit_text() == "Walk");
            restart.shutdown(&next);
        }
        std::filesystem::remove_all(scratch);
    }
}

/// Replay a returning player's chapter through the menu and battle. The initial
/// page is a fixture. Only the battle result may advance it during the run.
void replay_chapter(const std::filesystem::path& folder, char** args) {
    namespace app = oa::kingdoms::app;
    app::Runtime run(quiet);
    run.folder = folder;
    run.headless = true;
    run.skip_intro = true;
    run.cinema.muted = true;
    run.seed = 7;
    const auto page = static_cast<uint32_t>(std::stoul(args[1]));
    const auto profile = std::make_pair(std::string("Walk"), std::string(args[0]));
    run.progress[profile] = page;
    std::ifstream input(args[2]);
    run.script = app::read_input_script(std::string(std::istreambuf_iterator<char>(input), {}));
    OA_CHECK(run.script.problem.empty() && !run.script.steps.empty());
    if (!run.script.problem.empty() || run.script.steps.empty())
        return;
    run.frame_limit = run.script.steps.back().frame;
    if (std::string_view(args[3]) != "live")
        run.match_ticks = std::stoul(args[3]);
    if (std::string_view(args[4]) != "-")
        run.snapshot = args[4];
    oa::app::GameSession session;
    const bool started = session.start(run.game_hooks());
    OA_CHECK(started);
    if (!started)
        std::cerr << run.problem << '\n';
    else
        session.drive();
    OA_CHECK(run.reported && !run.failed && run.match_completed);
    std::cout << "Playable through chapter " << run.progress.at(profile) << ".\n";
}

namespace setup = oa::kingdoms::ui::screens_skirmish;
namespace app = oa::kingdoms::app;

void feed(
    app::Runtime& run, oa::app::GameHooks& hooks, std::initializer_list<app::MenuEvent> events
) {
    for (const auto& event : events)
        run.cinema.input.push_back(event);
    OA_CHECK(hooks.receive_input(hooks.context));
}

void click_at(app::Runtime& run, oa::app::GameHooks& hooks, int32_t x, int32_t y) {
    using Kind = app::MenuEvent::Kind;
    feed(run, hooks, {{Kind::press, x, y}, {Kind::release, x, y}});
}

bool open_menu(
    app::Runtime& run,
    oa::app::GameHooks& hooks,
    const std::filesystem::path& folder,
    std::string_view menu
) {
    const auto home = oa::test::make_scratch_directory("kingdoms-setup-pin");
    run.folder = folder;
    run.profiles = home;
    run.headless = true;
    run.seed = 7;
    run.preferences_file = home / "options";
    run.skip_intro = true;
    run.cinema.muted = true;
    if (!menu.empty())
        run.script.setup = std::string(menu);
    // A headless run with no limit accepts input only before its first frame.
    run.frame_limit = 64;
    hooks = run.game_hooks();
    const bool opened = hooks.create(hooks.context);
    OA_CHECK(opened);
    if (!opened)
        std::fprintf(stderr, "setup pin: %s\n", run.problem.c_str());
    return opened;
}

std::string captured_report(oa::app::GameHooks& hooks) {
    std::ostringstream sink;
    const auto previous = std::cout.rdbuf(sink.rdbuf());
    hooks.produce_frame(hooks.context);
    std::cout.rdbuf(previous);
    return sink.str();
}

bool slider_point(const oa::formats::gui::Widget& root, int32_t& x, int32_t& y, int32_t& value) {
    using oa::formats::gui::Kind;
    if (root.kind == Kind::slider && root.width > 0 && root.height > 0 && root.state != 0) {
        x = root.x + root.width / 2;
        y = root.y + root.height / 2;
        value = root.value;
        return true;
    }
    for (const auto& child : root.children)
        if (slider_point(child, x, y, value))
            return true;
    return false;
}

/// Pins edges the landed room and the editable room must keep apart.
void pin_setup_edges(const std::filesystem::path& folder) {
    using namespace oa::kingdoms::app;
    using Kind = MenuEvent::Kind;
    OA_CHECK(Runtime{quiet}.setup_row == -1);

    Runtime caller_run(quiet);
    oa::app::GameHooks caller_hooks;
    if (!open_menu(caller_run, caller_hooks, folder, "battlemenumulti"))
        return;
    OA_CHECK(caller_run.caller);
    if (!caller_run.caller)
        return;
    if (!oa::kingdoms::ui::gui::panel::find_deep(*caller_run.caller, "PlayerSide")) {
        for (const auto& child : caller_run.caller->children)
            std::fprintf(stderr, "caller child %s\n", child.name.text.c_str());
    }
    OA_CHECK(oa::kingdoms::ui::gui::panel::find_deep(*caller_run.caller, "PlayerSide"));
    const auto* play = oa::kingdoms::ui::gui::panel::find_deep(*caller_run.caller, "Play");
    OA_CHECK(play && play->enabled == 0 && play->hittable == 0);
    for (const auto& child : caller_run.caller->children)
        if (child.enabled != 0 && child.kind != oa::formats::gui::Kind::button)
            OA_CHECK(child.hittable == 0);
    feed(caller_run, caller_hooks, {{Kind::key, 0, 0, 0x400000e7}});
    OA_CHECK(caller_run.right_command);
    const auto caller_report = captured_report(caller_hooks);
    OA_CHECK(caller_report.find("OA button oa.") == std::string::npos);

    Runtime room(quiet);
    oa::app::GameHooks room_hooks;
    if (!open_menu(room, room_hooks, folder, "battlemenusingle"))
        return;
    OA_CHECK(room.skirmish && room.menu);
    if (!room.skirmish || !room.menu)
        return;
    bool found_starts = false;
    const auto& children = room.skirmish->panel().children;
    for (size_t i = 0; i < children.size(); ++i) {
        if (children[i].name.text != "StartLocations")
            continue;
        found_starts = true;
        const auto state = room.menu->state(i);
        if (state != 4)
            std::fprintf(stderr, "StartLocations state %d\n", state);
        OA_CHECK(state == 4);
    }
    if (!found_starts) {
        for (const auto& child : children)
            if (child.kind == oa::formats::gui::Kind::check_box)
                std::fprintf(stderr, "room box %s\n", child.name.text.c_str());
    }
    OA_CHECK(found_starts);
    const auto room_report = captured_report(room_hooks);
    OA_CHECK(room_report.find("OA button oa.") == std::string::npos);

    auto room_panel = room.skirmish->panel();
    const auto* options = oa::kingdoms::ui::gui::panel::find_deep(room_panel, "Options");
    OA_CHECK(options);
    if (options) {
        const int32_t options_x = options->x + options->width / 2;
        const int32_t options_y = options->y + options->height / 2;
        // A plain button activates on release. The release is still on the room:
        // the dialog opens only after this click returns.
        click_at(room, room_hooks, options_x, options_y);
        if (!room.options_dialog)
            click_at(room, room_hooks, 490, 420);
        if (!room.options_dialog) {
            std::fprintf(
                stderr,
                "options click missed at %d,%d size %d,%d installed %d page %d\n",
                options_x,
                options_y,
                options->width,
                options->height,
                static_cast<int>(room.options_installed),
                static_cast<int>(room.skirmish->page())
            );
            for (const auto& line : room.pending)
                std::fprintf(stderr, "options pending: %s\n", line.c_str());
        }
        OA_CHECK(room.options_dialog);
        if (room.options_dialog) {
            int32_t x = 0;
            int32_t y = 0;
            int32_t value = 0;
            auto drawing = room.options_dialog->drawing();
            if (!slider_point(drawing, x, y, value)) {
                for (const auto& child : drawing.children)
                    std::fprintf(
                        stderr,
                        "options %s kind %d state %d\n",
                        child.name.text.c_str(),
                        int(child.kind),
                        child.state
                    );
            }
            OA_CHECK(slider_point(drawing, x, y, value));
            if (slider_point(drawing, x, y, value)) {
                feed(room, room_hooks, {{Kind::press, x, y}});
                OA_CHECK(slider_point(room.options_dialog->drawing(), x, y, value));
                // Step away from the end, then back. Right alone must move the thumb.
                feed(room, room_hooks, {{Kind::key, 0, 0, menu_keys::left}});
                int32_t stepped = value;
                OA_CHECK(slider_point(room.options_dialog->drawing(), x, y, stepped));
                feed(room, room_hooks, {{Kind::key, 0, 0, menu_keys::right}});
                int32_t after = stepped;
                OA_CHECK(slider_point(room.options_dialog->drawing(), x, y, after));
                if (after == stepped)
                    std::fprintf(stderr, "options slider stayed %d at %d,%d\n", stepped, x, y);
                OA_CHECK(after != stepped);
            }
        }
    }

    if (room.store && room.frame) {
        auto* help = oa::kingdoms::ui::gui::panel::find_deep(room_panel, "HelpText");
        OA_CHECK(help);
        if (help) {
            oa::formats::gui::Widget bad;
            bad.width = 4;
            bad.font.name.text = "no-such-font";
            std::string ignored = "xxxx";
            PictureCache cache;
            wrap_caption(*room.store, *room.frame, cache, bad, ignored);
            oa::formats::gui::Widget good;
            good.width = 4;
            good.font = help->font;
            const std::string original = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            std::string text = original;
            wrap_caption(*room.store, *room.frame, cache, good, text);
            OA_CHECK(text == original);
        }
    }

    Runtime maps(quiet);
    oa::app::GameHooks map_hooks;
    if (!open_menu(maps, map_hooks, folder, "choosemap"))
        return;
    OA_CHECK(maps.skirmish && maps.skirmish->page() == setup::Page::choose_map);
    feed(maps, map_hooks, {{Kind::press, 151, 101}});
    if (maps.setup_row < 0)
        std::fprintf(stderr, "map press missed, row %d\n", maps.setup_row);
    OA_CHECK(maps.setup_row >= 0);
    OA_CHECK(maps.skirmish);
    // Ten pixels is past the four-pixel double-click tolerance, still on the row.
    feed(maps, map_hooks, {{Kind::press, 161, 101}});
    OA_CHECK(maps.skirmish && maps.skirmish->page() == setup::Page::choose_map);
    OA_CHECK(std::none_of(maps.pending.begin(), maps.pending.end(), [](const std::string& line) {
        return line.starts_with("Selected ");
    }));
}

/// An empty home for the runs of this test. The map lists take the maps in the player's own
/// Documents too, so a run in the home of someone who plays the game chooses another map.
class OwnHome {
  public:

    OwnHome() {
        const auto home = folder_.string();
        oa::test::set_environment("HOME", home.c_str());
        // macOS finds the player's folders by this one.
        oa::test::set_environment("CFFIXED_USER_HOME", home.c_str());
    }

    ~OwnHome() {
        std::error_code error;
        std::filesystem::remove_all(folder_, error);
    }

    OwnHome(const OwnHome&) = delete;
    OwnHome& operator=(const OwnHome&) = delete;

  private:

    std::filesystem::path folder_{oa::test::make_scratch_directory("oa-kingdoms-home")};
};

} // namespace

int main(int argc, char** argv) {
    // A chapter is played in the home its caller gives, where the caller finds what it saved.
    if (argc == 9 && std::string_view(argv[1]) == "--chapter" &&
        std::string_view(argv[7]) == "--skip-intro" && std::string_view(argv[8]) == "--mute") {
        replay_chapter(oa::test::require_kingdoms_game_directory("chapter replay"), argv + 2);
        return oa::test::check_exit_status();
    }
    const OwnHome home;
    if (argc == 2 && std::string_view(argv[1]) == "--name-box") {
        installed_name_box(oa::test::require_kingdoms_game_directory("the campaign's name box"));
        return oa::test::check_exit_status();
    }
    const auto installed = oa::test::kingdoms_game_directory();
    std::mt19937 generator{std::random_device{}()};
    std::uniform_int_distribution<unsigned> values;
    const auto root = std::filesystem::temp_directory_path();
    std::filesystem::path folder;
    bool created = false;
    for (int attempt = 0; attempt < 100; ++attempt) {
        folder = root / ("oa-kingdoms-data-" + std::to_string(values(generator)));
        if (std::filesystem::create_directory(folder)) {
            created = true;
            break;
        }
    }
    OA_CHECK(created);
    if (!created)
        return oa::test::check_exit_status();
    if (installed.empty()) {
        if (oa::test::kingdoms_game_data_required())
            (void)oa::test::require_kingdoms_game_directory("the Kingdoms main menu");
        const auto bytes = oa::kingdoms::app::stand_in::archive();
        {
            std::ofstream out(folder / "data.hpi", std::ios::binary);
            out.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        }
        std::string err;
        const std::string report = run_installed({{.folder = folder, .headless = true}}, 1, err);
        std::error_code error;
        std::filesystem::remove_all(folder, error);
        if (!report.empty() || err != "The main menu names no background picture.\n")
            std::fprintf(stderr, "stand-in report:\n%s%s", report.c_str(), err.c_str());
        OA_CHECK(report.empty());
        OA_CHECK(err == "The main menu names no background picture.\n");
        return oa::test::check_exit_status();
    }
    if (argc == 2) {
        campaign_clicks(installed);
        chapter_movie(installed);
        views(installed, argv[1]);
        timing(installed);
        oa::kingdoms::app::Launch launch;
        launch.folder = installed;
        launch.headless = true;
        launch.skip_intro = true;
        launch.mute = true;
        launch.profiles = folder;
        launch.preferences_file = folder / "options";
        launch.frame_limit = 13;
        launch.input_events = argv[1];
        std::string err;
        const std::string expected = std::string(kName) + kInstalledArchives + kMenu;
        const std::string route = run_installed(launch, 0, err);
        OA_CHECK(err.empty());
        launch.frame_limit = 8;
        launch.match_ticks = 1;
        launch.seed = 7;
        launch.snapshot = folder / "battle.ppm";
        const auto bounded = run_installed(launch, 0, err);
        OA_CHECK(bounded.find("Battle view: 640x480") != std::string::npos);
        OA_CHECK(bounded.find("Ticks run: 1 of 1.") != std::string::npos);
        OA_CHECK(bounded.find("Ready for play.") == std::string::npos);
        std::filesystem::remove_all(folder);
        OA_CHECK(err.empty());
        OA_CHECK(route.starts_with(expected + "Book of Darien: 48 chapters\n"));
        OA_CHECK(route.find("Mission started. Live units: 62.") != std::string::npos);
        OA_CHECK(route.find("Campaign seat 0 ARAMON colour 3 active 1") != std::string::npos);
        OA_CHECK(route.find("Campaign seat 1 TAROS colour 1 active 1") != std::string::npos);
        OA_CHECK(route.find("Ready for play.") != std::string::npos);
        std::istringstream lines(route);
        lines.ignore(static_cast<std::streamsize>(expected.size()));
        std::string screens;
        for (std::string line; std::getline(lines, line);)
            if (line == "Opened campaign choice." || line.starts_with("Chapter ") ||
                line.starts_with("Campaign movie ") || line == "LoadScreen" ||
                line.starts_with("Aims ") || line.starts_with("Game information ") ||
                line == "OA screen mainmenu1")
                screens += line + "\n";
        OA_CHECK(
            screens == "Opened campaign choice.\nChapter takmission01_mt\n"
                       "Chapter takmission02_mt\nChapter takmission01_mt\n"
                       "Campaign movie Movies\\ARAMON.bik: skipped\n"
                       "LoadScreen\nAims at 1,46 opened at tick 0.\nAims closed at tick 0.\n"
                       "Game information page gameinfobriefing of takmission01_mt\n"
                       "Game information closed\n"
                       "Chapter takmission01_mt\nOA screen mainmenu1\n"
        );
        return oa::test::check_exit_status();
    }
    options_profile(installed);
    check_skirmish_start(installed, folder);
    std::error_code error;
    std::filesystem::remove_all(folder, error);
    movies_return_to_menu(installed);
    // Interrupt the real logo before the first idle poll. The menu still
    // offers the story film once, and a skip leaves the chooser ready.
    {
        namespace app = oa::kingdoms::app;
        app::Runtime runtime(quiet);
        OA_CHECK(runtime.campaign_chapters == 0);
        OA_CHECK(!runtime.campaign_defeat);
        OA_CHECK(!runtime.campaign_revisit);
        OA_CHECK(!runtime.campaign_open_only);
        OA_CHECK(runtime.campaign_win);
        runtime.folder = installed;
        runtime.headless = true;
        runtime.frame_limit = 4;
        const app::MenuEvent escape{app::MenuEvent::Kind::key, 0, 0, app::menu_keys::escape};
        runtime.cinema.input.push_back(escape);
        auto hooks = runtime.game_hooks();
        OA_CHECK(hooks.create(&runtime));
        OA_CHECK(runtime.cinema.player.result == 2);
        OA_CHECK(runtime.cinema.film == "Movies\\logo.bik");
        if (runtime.menu) {
            for (int visit = 0; visit < 3; ++visit) {
                // The last visit is after a battle, which opens the main menu afresh.
                if (visit == 2)
                    OA_CHECK(app::runtime_calls::open_main_menu(runtime, false));
                runtime.cinema.film.clear();
                runtime.cinema.input.push_back({app::MenuEvent::Kind::press, 320, 300});
                if (!visit)
                    runtime.cinema.input.push_back(escape);
                OA_CHECK(hooks.receive_input(&runtime));
                OA_CHECK(runtime.cinema.film == (visit ? "" : "Movies\\intro.bik"));
                OA_CHECK(runtime.panels->played == 1 && !runtime.panels->paused);
                OA_CHECK(runtime.covered_menu != nullptr);
                runtime.cinema.input.push_back(escape);
                OA_CHECK(hooks.receive_input(&runtime));
                OA_CHECK(!runtime.covered_menu);
            }
        }
    }
    const auto directory = argc == 3 && std::string_view(argv[1]) == "--capture"
                               ? std::filesystem::path(argv[2])
                               : std::filesystem::path{};
    movie_handoffs(installed, directory);
    loading_panel(installed, directory);
    const std::string expected = std::string(kName) + kInstalledArchives + kMenu;
    std::string err;
    oa::kingdoms::app::Launch launch{{.folder = installed, .headless = true}};
    launch.skip_intro = true;
    const std::string report = run_installed(launch, 0, err);
    if (report != expected || !err.empty())
        std::fprintf(stderr, "report:\n%s%s", report.c_str(), err.c_str());
    OA_CHECK(err.empty());
    OA_CHECK(report == expected);
    const std::string from_environment = run_from_environment();
    if (from_environment != expected)
        std::fprintf(stderr, "environment report:\n%s", from_environment.c_str());
    OA_CHECK(from_environment == expected);
    installed_panel_controls(installed);
    installed_online_room(installed);
    installed_campaign_favorites(installed);
    navigate(installed, "mainmenu1");
    navigate(installed, "mainmenu");
    check_pool_inputs(installed);
    check_setup(installed);
    pin_setup_edges(installed);
    return oa::test::check_exit_status();
}

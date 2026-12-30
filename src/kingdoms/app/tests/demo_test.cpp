// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The three play buttons, missing content and the player's separate demo files.
#include "oa/kingdoms/app/start.hpp"

#include "demo.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "stand_in_menu.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

namespace fs = std::filesystem;
namespace prefs = oa::platform::preferences;
using oa::kingdoms::app::MenuEvent;
using oa::kingdoms::app::MenuInput;

void check_player_files(MenuInput& menu) {
    const auto config = prefs::default_file();
    const auto user = prefs::default_user_folder();
    const auto saves = user / "kingdoms" / "Saves";
    fs::create_directories(saves);
    std::ofstream(saves / "full.sav") << "full";
    prefs::save(config, {{"InterfaceOptions\\Language", "french"}});
    prefs::save(
        config.parent_path() / "kingdoms" / config.filename(),
        {{"InterfaceOptions\\Language", "german"}}
    );
    const auto options = [&] {
        menu.handle({MenuEvent::Kind::press, 553, 434});
        menu.handle({MenuEvent::Kind::release, 553, 434});
        return menu.help_text();
    };
    OA_CHECK(options() == "Demo language: english. Saved games: 0.");
    const auto demo = user / "kingdoms-demo" / "Saves";
    fs::create_directories(demo);
    std::ofstream(demo / "one.SAV") << "demo";
    std::ofstream(demo / "two.sav") << "demo";
    std::ofstream(demo / "notes.txt") << "notes";
    fs::create_directory(demo / "folder.sav");
    prefs::save(
        config.parent_path() / "kingdoms-demo" / config.filename(),
        {{"InterfaceOptions\\Language", "spanish"}}
    );
    OA_CHECK(options() == "Demo language: spanish. Saved games: 2.");
}

void check_notices(MenuInput& menu) {
    menu.handle({MenuEvent::Kind::press, 518, 300});
    menu.handle({MenuEvent::Kind::release, 518, 300});
    OA_CHECK(
        menu.help_text() ==
        "The full game adds LAN and Internet play, more maps and longer campaigns."
    );
    const auto messages = menu.take_reports();
    OA_CHECK(
        messages.size() == 1 &&
        messages.front() ==
            "The full game adds LAN and Internet play, more maps and longer campaigns."
    );
    menu.handle({MenuEvent::Kind::move, 121, 298});
    OA_CHECK(menu.help_text() == "Play the Machine");
    check_player_files(menu);
}

void check_buttons(const fs::path& folder) {
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read("guis/mainmenu1.gui");
    const auto screen = oa::formats::gui::parse(std::string(file.bytes.begin(), file.bytes.end()));
    OA_CHECK(screen.ok());
    if (!screen.ok())
        return;
    MenuInput menu(screen.value->roots.front(), &store);
    OA_CHECK(store.find("unitscb\\*.fbi").empty());
    OA_CHECK(store.find("units\\cre*.fbi").empty());
    OA_CHECK(!store.read_if_present("guis/selectgame.gui"));
    OA_CHECK(!store.read_if_present("guis/battlemenumulti.gui"));
    for (const char* path :
         {"guis/savegame.gui",
          "guis/loadgame.gui",
          "guis/battlemenusingle.gui",
          "guis/bod.gui",
          "guis/victoryara.gui",
          "guis/victorytar.gui",
          "guis/victoryzon.gui",
          "guis/victoryver.gui"}) {
        const auto screen_file = store.read(path);
        OA_CHECK(
            oa::formats::gui::parse(std::string(screen_file.bytes.begin(), screen_file.bytes.end()))
                .ok()
        );
    }
    check_notices(menu);
}

// A small loose map and a one-chapter book exercise the missing-file paths
// independently of the installed game.
void check_incomplete_install(const fs::path& root) {
    namespace stand_in = oa::kingdoms::app::stand_in;
    using oa::kingdoms::app::demo_choice;
    auto screen = stand_in::picture_menu_text(0, 0, 640, 480, 1, "a", "b");
    for (const auto& button :
         {std::pair{"Options", stand_in::button_control("Options", 524, 406, 58, 56, "a", "b")},
          std::pair{
              "PlayPlayer", stand_in::button_control("PlayPlayer", 419, 136, 161, 243, "a", "b")
          },
          std::pair{
              "PlayComputer",
              stand_in::button_control(
                  "PlayComputer", 40, 192, 149, 188, "a", "b", 2, "Play the Machine"
              )
          }}) {
        const auto old = stand_in::window(button.first, 1, 1, 0);
        screen.replace(screen.find(old), old.size(), button.second);
    }
    const auto parsed = oa::formats::gui::parse(screen);
    OA_CHECK(parsed.ok());
    if (!parsed.ok())
        return;
    for (const char* dir : {"gamedata", "maps", "ai", "camps", "missions", "units"})
        fs::create_directory(root / dir);
    oa::AssetStore store(root);
    store.discover(oa::kingdoms_discovery_plan());
    MenuInput menu(parsed.value->roots.front(), &store);
    check_notices(menu);
    std::vector<std::string> reports;
    OA_CHECK(demo_choice(store, "PlayComputer", reports) == "No skirmish map found.");
    OA_CHECK(demo_choice(store, "Credits", reports).empty());
    const auto sides = root / "gamedata" / "sidedata.tdf";
    const auto commander = root / "units" / "leader.fbi";
    std::ofstream(sides) << "[SIDE0]{name=TEST";
    std::ofstream(commander) << "[UNITINFO]{";
    std::ofstream(root / "gamedata" / "moveinfo.tdf") << "[CLASS0]{name=Ground;}";
    std::ofstream(root / "units" / "old.fbi") << "[UNITINFO]{UnitName=Old;Version=2;}";
    constexpr auto copyright = "Copyright 1999 Humongous Entertainment. All rights reserved.";
    std::ofstream(root / "units" / "guard.fbi")
        << "[UNITINFO]{UnitName=Guard;Copyright=" << copyright << ";}";
    const auto description = "[GlobalHeader]{[Map Data]{Type=Schema;AIProfile=practice;}}";
    std::ofstream(root / "maps" / "tiny.ota") << description;
    std::ofstream(root / "maps" / "tiny.tnt") << "bad";
    std::ofstream(root / "ai" / "practice.txt")
        << "weight Old 1\nweight Guard 1\nlimit Missing 2\nlimit Guard 5\n";
    store.discover(oa::kingdoms_discovery_plan());
    const auto rejected = [&](const char* reason) {
        reports.clear();
        OA_CHECK(
            demo_choice(store, "PlayComputer", reports) == "The demo could not open this selection."
        );
        OA_CHECK(!reports.empty() && reports.back() == reason);
    };
    rejected("Cannot read the sides or movement classes.");
    std::ofstream(sides) << "[SIDE0]{name=TEST;Commander=Leader;}"
                            "[SIDE1]{name=OTHER;Commander=Missing;}";
    rejected("Cannot read the units or build menus.");
    std::ofstream(commander) << "[UNITINFO]{UnitName=Leader;Copyright=" << copyright << ";}";
    rejected("Cannot read the terrain.");

    // Two by two cells with empty height, feature and texture grids.
    const auto write_terrain = [](const fs::path& file) {
        std::vector<uint8_t> bytes(70);
        std::size_t at = 0;
        for (const uint32_t word : {16384, 2, 2, 0, 52, 56, 64, 0, 64, 68, 69, 0, 0}) {
            stand_in::put_u32(bytes, at, word);
            at += 4;
        }
        std::ofstream(file, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
    };
    write_terrain(root / "maps" / "tiny.tnt");
    reports.clear();
    OA_CHECK(
        demo_choice(store, "PlayComputer", reports) == "tiny loaded. Play is not available yet."
    );
    OA_CHECK(reports.size() == 2);
    if (reports.size() == 2) {
        OA_CHECK(reports[0] == "Standard balance, 2 units. Sides: TEST");
        OA_CHECK(
            reports[1] ==
            "maps/tiny.ota 2x2, 0 specials, 0 units, AI practice 2 entries, 2 skipped."
        );
    }
    std::ofstream(root / "camps" / "book of darien.tdf") << "[HEADER]{}";
    OA_CHECK(demo_choice(store, "PlayStory", reports) == "The demo could not open this selection.");
    OA_CHECK(!reports.empty() && reports.back() == "Cannot read the campaign.");
    std::ofstream(root / "camps" / "book of darien.tdf")
        << "[MISSION0]{MissionFile=short.ota;MissionName=Short;}";
    std::ofstream(root / "missions" / "short.tdf") << "[Leader]{}[Old]{}[Missing]{}[Guard]{}";
    std::ofstream(root / "missions" / "short.ota") << description;
    write_terrain(root / "missions" / "short.tnt");
    OA_CHECK(
        demo_choice(store, "PlayStory", reports) ==
        "Book of Darien: 1 chapter loaded. Play is not available yet."
    );
    OA_CHECK(
        reports.size() >= 2 && reports[reports.size() - 2] == "Short, 2 listed units available."
    );
    std::ofstream(root / "missions" / "short.ota")
        << "[GlobalHeader]{[Map Data]{Type=Schema;AIProfile=practice;"
           "[units]{[unit0]{unitname=Missing;XPos=1;YPos=1;ZPos=0;}}}}";
    OA_CHECK(demo_choice(store, "PlayStory", reports) == "The demo could not open this selection.");
    OA_CHECK(!reports.empty() && reports.back() == "The map needs a missing unit.");
    std::ofstream(root / "missions" / "short.ota") << "[GlobalHeader]{}";
    OA_CHECK(demo_choice(store, "PlayStory", reports) == "The demo could not open this selection.");
    OA_CHECK(!reports.empty() && reports.back() == "Cannot read the map description.");
}

void check_start(const fs::path& folder, const fs::path& scratch) {
    oa::kingdoms::app::Launch launch;
    launch.headless = true;
    launch.folder = folder;
    launch.input_events = scratch / "buttons.json";
    launch.snapshot = scratch / "menu.ppm";
    std::ofstream(launch.input_events) << R"({"steps":[
        {"frame":1,"events":[{"kind":"button_down","x":121,"y":298},{"kind":"button_up"}]},
        {"frame":2,"events":[{"kind":"button_down","x":320,"y":300},{"kind":"button_up"}]},
        {"frame":3,"events":[{"kind":"button_down","x":518,"y":300},{"kind":"button_up"}]}
    ]})";
    launch.frame_limit = 3;
    std::ostringstream out;
    auto* previous = std::cout.rdbuf(out.rdbuf());
    const int result = oa::kingdoms::app::run(launch, quiet);
    std::cout.rdbuf(previous);
    OA_CHECK(result == 0);
    std::cout << out.str();
    const auto report = out.str();
    OA_CHECK(
        report.starts_with("Total Annihilation: Kingdoms demo\nArchives mounted: 1\nmain menu\n")
    );
    OA_CHECK(
        report.find("The full game adds more maps, missions, units and multiplayer.") !=
        std::string::npos
    );
    OA_CHECK(
        report.find("The Pits of Namtar loaded. Play is not available yet.") != std::string::npos
    );
    OA_CHECK(report.find("text \"v2.0 Demo\": its text is drawn.") != std::string::npos);
    OA_CHECK(
        report.find("Standard balance, 48 units. Sides: ARAMON TAROS VERUNA ZHON\n") !=
        std::string::npos
    );
    OA_CHECK(
        report.find(
            "maps/The Pits of Namtar.ota 194x200, 4 specials, 0 units, AI demo 88 entries, 120 "
            "skipped."
        ) != std::string::npos
    );
    OA_CHECK(
        report.find(
            "Taros: Kaf Mountains Battle, 22 listed units available.\n"
            "missions/kafbattle.ota 180x180, 2 specials, 8 units, AI DEFAULT 88 entries, 120 "
            "skipped.\n"
            "Zhon: Wrath of the Huntress, 34 listed units available.\n"
            "missions/wrath.ota 226x168, 2 specials, 69 units, AI DEFAULT 88 entries, 120 "
            "skipped.\n"
            "Veruna: East Shore, 23 listed units available.\n"
            "missions/eastshore.ota 322x200, 2 specials, 91 units, AI DEFAULT 88 entries, 120 "
            "skipped.\n"
            "Aramon: Defending our Homeland, 23 listed units available.\n"
            "missions/defend.ota 226x296, 2 specials, 31 units, AI DEFAULT 88 entries, 120 "
            "skipped.\n"
            "Book of Darien: 4 chapters loaded. Play is not available yet.\n"
        ) != std::string::npos
    );
    OA_CHECK(report.ends_with(
        "The full game adds LAN and Internet play, more maps and longer campaigns.\n"
    ));
    OA_CHECK(fs::is_regular_file(launch.snapshot));
}

void installed(const fs::path& folder, const fs::path& scratch) {
    check_buttons(folder);
    const auto bundle = scratch / "bundle";
    fs::create_directory(bundle);
    fs::copy_file(folder / "demo.hpi", bundle / "DEMO.HPI");
    // Only the demo mounts, even with another archive and a full-game key beside it.
    const auto extra = oa::kingdoms::app::stand_in::archive();
    for (const auto* name : {"extra.hpi", "extra.ufo"})
        std::ofstream(bundle / name, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(extra.data()),
                static_cast<std::streamsize>(extra.size())
            );
    std::ofstream(bundle / "Kingdoms.key") << "invalid";
    check_start(bundle, scratch);
}
} // namespace

int main(int argc, char** argv) {
    fs::path folder;
    if (oa::test::game_data_requested(argc, argv))
        folder = oa::test::require_directory(
            {"OA_KINGDOMS_DEMO_DIR", nullptr, "set OA_KINGDOMS_DEMO_DIR to the demo folder"},
            "Kingdoms demo"
        );
    const auto scratch = oa::test::make_scratch_directory("kingdoms-demo");
    prefs::use_location_roots(
        prefs::LocationLayout::linux, {.config_home = scratch / "config", .home = scratch}
    );
    if (folder.empty())
        check_incomplete_install(scratch);
    else
        installed(folder, scratch);
    prefs::use_location_roots(prefs::LocationLayout::host);
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The demo's opponent notice, its missing content and its start.
#include "oa/kingdoms/app/start.hpp"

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
}

void check_buttons(const fs::path& folder) {
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read("guis/mainmenu1.gui");
    const auto screen = oa::formats::gui::parse(std::string(file.bytes.begin(), file.bytes.end()));
    OA_CHECK(screen.ok());
    if (!screen.ok())
        return;
    MenuInput menu(screen.value->roots.front(), true);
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

/// The notice needs none of the demo's files.
void check_notice_without_files() {
    namespace stand_in = oa::kingdoms::app::stand_in;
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
    MenuInput menu(parsed.value->roots.front(), true);
    check_notices(menu);
}

void check_start(const fs::path& folder, const fs::path& scratch) {
    oa::kingdoms::app::Launch launch;
    launch.headless = true;
    launch.folder = folder;
    launch.input_events = scratch / "buttons.json";
    launch.snapshot = scratch / "menu.ppm";
    std::ofstream(launch.input_events) << R"({"steps":[
        {"frame":1,"events":[{"kind":"button_down","x":518,"y":300},{"kind":"button_up"}]},
        {"frame":2,"events":[{"kind":"button_down","x":121,"y":298},{"kind":"button_up"}]}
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
    OA_CHECK(report.find("text \"v2.0 Demo\": its text is drawn.") != std::string::npos);
    const auto notice =
        report.find("The full game adds LAN and Internet play, more maps and longer campaigns.\n");
    const auto room = report.find("Opened battlemenusingle.");
    OA_CHECK(notice != std::string::npos && room != std::string::npos && notice < room);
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
        check_notice_without_files();
    else
        installed(folder, scratch);
    prefs::use_location_roots(prefs::LocationLayout::host);
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}

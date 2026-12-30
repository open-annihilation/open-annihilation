// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A recorded For Fun battle ends without the Library having been opened.
// The War Room extension, over the pretend service the other War Room checks use, asks
// on the results. Share… opens the Library on that recording with the share
// question. Not now leaves the results. A battle with no recording, and a
// start that does not offer Core Prime, ask nothing.

#include "runtime.hpp"

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/app/shell/automation_control.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <SDL3/SDL_stdinc.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

struct OaScreensProbe {
    static oa::ui::oa_layer::OaLayer& layer(OaScreens& screens) { return *screens.layer_; }
};

} // namespace oa::kingdoms::app

namespace {

namespace app = oa::kingdoms::app;
namespace fs = std::filesystem;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;
using oa::boneyards::kingdoms_warroom::fill_kingdoms_extension;

oa::test::QuietGameServices quiet{};

constexpr const char* kQuestion = "Share this battle on Core Prime?";
constexpr const char* kShare = "Share…";
constexpr const char* kLater = "Not now";

/// A recorded reply whose host answer is a For Fun launch.
const fs::path kForFunReplay = fs::path(OA_KINGDOMS_WARROOM_TEST_DATA) / "for-fun-host.replay";

void pump_session(WarRoomSession& session) {
    for (int frame = 0; frame < 8; ++frame)
        session.pump(0);
}

/// Logs in and hosts, so the pretend service's For Fun reply is stored.
void host_for_fun(WarRoomSession& session, const fs::path& replay) {
    SessionConfig config{.services = &quiet};
    config.replay_file = oa::platform::path_to_utf8(replay);
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    for (int frame = 0; frame < 60 && session.dialogue().screen() != "byloginconsole"; ++frame)
        session.pump(0);
    OA_CHECK(session.dialogue().screen() == "byloginconsole");
    oa::formats::gui::Widget panel;
    const std::pair<const char*, const char*> entries[] = {
        {"Username", "oa_check"}, {"Password", "secret"}
    };
    for (const auto& [control, text] : entries) {
        auto& entry = panel.children.emplace_back();
        entry.name.text = control;
        entry.kind = oa::formats::gui::Kind::edit_box;
        entry.edit_text = {static_cast<int32_t>(std::strlen(text)), text};
    }
    for (const char* control : {"Okay", "Cancel"}) {
        auto& button = panel.children.emplace_back();
        button.name.text = control;
        button.kind = oa::formats::gui::Kind::button;
        button.state = 2;
    }
    session.dialogue().press(panel, "Okay");
    pump_session(session);
    OA_CHECK(session.dialogue().screen() == "bywarconsole");
    session.dialogue().press(panel, "BattleAction");
    auto& name = panel.children.emplace_back();
    name.name.text = "GameName";
    name.edit_text.text = "dawn";
    session.dialogue().press(panel, "Okay");
    OA_CHECK(session.dialogue().screen() == "bywarconsole");
    pump_session(session);
    pump_session(session);
}

struct World {
    app::Launch launch{};
    app::Runtime runtime{quiet};

    explicit World(const fs::path& home, const app::WarRoomHooks& filled) {
        const fs::path installation = oa::test::require_kingdoms_game_directory("share battle");
        runtime.store = std::make_unique<oa::AssetStore>(installation);
        runtime.store->discover(oa::kingdoms_discovery_plan());
        launch.user_folder = home;
        runtime.launch = &launch;
        runtime.user_folder = home / "Kingdoms";
        runtime.screen.width = 640;
        runtime.screen.height = 480;
        runtime.war_room = filled;
        runtime.oa_screens = std::make_unique<app::OaScreens>(runtime);
    }

    oa::ui::oa_layer::OaLayer& layer() { return app::OaScreensProbe::layer(*runtime.oa_screens); }

    bool shows(std::string_view words) {
        layer().tick();
        std::vector<oa::app::AutomationControl> controls;
        layer().automation_controls(controls);
        for (const auto& control : controls)
            if (control.text.find(words) != std::string::npos ||
                control.name.find(words) != std::string::npos)
                return true;
        return false;
    }

    void press(std::string_view words) {
        layer().tick();
        std::vector<oa::app::AutomationControl> controls;
        layer().automation_controls(controls);
        const oa::app::AutomationControl* found = nullptr;
        for (const auto& control : controls) {
            if (control.text == words) {
                found = &control;
                break;
            }
        }
        OA_CHECK(found != nullptr);
        if (found == nullptr)
            return;
        app::MenuEvent event{};
        event.x = found->x + found->width / 2;
        event.y = found->y + found->height / 2;
        using Kind = app::MenuEvent::Kind;
        // A question on the results takes the pointer through the same door
        // the game's own menus use.
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            event.kind = kind;
            (void)runtime.oa_screens->take_first(event);
        }
        layer().tick();
    }
};

void write_ppm(const fs::path& path, const oa::kingdoms::present::surface::Frame& frame) {
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << frame.width() << ' ' << frame.height() << "\n255\n";
    std::vector<uint8_t> rgb(static_cast<std::size_t>(frame.width()) * 3);
    for (int32_t y = 0; y < frame.height(); ++y) {
        const uint16_t* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        std::size_t at = 0;
        for (int32_t x = 0; x < frame.width(); ++x) {
            const int five_r = (row[x] >> 11) & 31;
            const int five_b = row[x] & 31;
            const int six_g = (row[x] >> 5) & 63;
            rgb[at++] = static_cast<uint8_t>((five_r << 3) | (five_r >> 2));
            rgb[at++] = static_cast<uint8_t>((six_g << 2) | (six_g >> 4));
            rgb[at++] = static_cast<uint8_t>((five_b << 3) | (five_b >> 2));
        }
        out.write(
            reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size())
        );
    }
    std::cout << "SHAREBATTLE_PICTURE " << path.string() << '\n' << std::flush;
}

void shoot(World& world, int width, int height, const fs::path& folder, std::string_view name) {
    world.runtime.screen.width = width;
    world.runtime.screen.height = height;
    world.layer().tick();
    oa::kingdoms::present::surface::Frame frame(width, height);
    frame.fill(0x00301810);
    const uint16_t filled = frame.pixels()[0];
    world.runtime.oa_screens->draw(frame);
    int changed = 0;
    for (int32_t i = 0; i < frame.pixel_count(); ++i)
        changed += frame.pixels()[i] != filled ? 1 : 0;
    OA_CHECK(changed > 1000);
    if (folder.empty())
        return;
    fs::create_directories(folder);
    write_ppm(folder / name, frame);
}

} // namespace

int main() {
    const fs::path home = oa::test::make_scratch_directory("oa-warroom-share-battle");
    const fs::path& replay = kForFunReplay;
    WarRoomSession session;
    host_for_fun(session, replay);
    app::Extension table{};
    fill_kingdoms_extension(&table);
    OA_CHECK(table.war_room != nullptr);
    app::WarRoomLaunch handed{};
    OA_CHECK(table.war_room->take_launch(table.war_room->context, &handed));
    const app::WarRoomHooks filled = *table.war_room;
    const fs::path recording = home / "Kingdoms" / "Recordings" / "dawn.tkd";
    fs::create_directories(recording.parent_path());
    {
        std::ofstream file(recording, std::ios::binary);
        file << "tkd";
    }

    {
        World world(home, filled);
        OA_CHECK(!world.shows(kQuestion));
        world.runtime.oa_screens->tell_recorded_battle({});
        OA_CHECK(!world.shows(kQuestion));
    }
    {
        World world(home, filled);
        world.runtime.headless = true;
        world.runtime.oa_screens->tell_recorded_battle(recording);
        OA_CHECK(!world.shows(kQuestion));
    }
    // The folder the pictures go to. A run that names none takes none.
    const char* const asked = SDL_getenv("OA_SHAREBATTLE_PICTURES");
    const fs::path pictures = asked != nullptr ? fs::path(asked) : fs::path();
    {
        World world(home, filled);
        world.runtime.oa_screens->tell_recorded_battle(recording);
        OA_CHECK(world.shows(kQuestion));
        OA_CHECK(world.shows(kShare));
        OA_CHECK(world.shows(kLater));
        shoot(world, 1920, 1080, pictures, "question-1920x1080.ppm");
        shoot(world, 640, 480, pictures, "question-640x480.ppm");
        world.press(kLater);
        OA_CHECK(!world.shows(kQuestion));
    }
    {
        World world(home, filled);
        world.runtime.oa_screens->tell_recorded_battle(recording);
        OA_CHECK(world.shows(kQuestion));
        world.press(kShare);
        (void)world.runtime.war_room.pump(world.runtime.war_room.context, 0);
        OA_CHECK(world.layer().find(oa::ui::oa_layer::library_screen_name) != nullptr);
        OA_CHECK(world.shows(oa::ui::library::words::share_title) || world.shows("dawn.tkd"));
        shoot(world, 1920, 1080, pictures, "library-1920x1080.ppm");
        shoot(world, 640, 480, pictures, "library-640x480.ppm");
    }
    session.shutdown();
    std::error_code ignored;
    fs::remove_all(home, ignored);
    return oa::test::check_exit_status();
}

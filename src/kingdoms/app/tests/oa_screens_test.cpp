// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Open Annihilation's screens over a run of Kingdoms: the menus' buttons,
// Settings with Kingdoms' own pages, the Library, the notices and the
// questions, worked with the pointer, the keys and a gamepad. The run has no
// window, so the screens stand on the 640x480 picture.

#include "held_files.hpp"
#include "input_events.hpp"
#include "game_sound.hpp"
#include "match_keys.hpp"
#include "oa_screens_probe.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"

#include "oa/app/content/library.hpp"
#include "oa/app/package_install/inbox.hpp"
#include "oa/app/package_install/oamod.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/settings_store.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/shell/web_address_opener.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/formats/zip.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/netgame/http_fixture/server.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/screen_reader/announce.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/game_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/environment.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_editor/model.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/kingdoms/ui/settings/pages.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace {

namespace app = oa::kingdoms::app;
namespace engine = oa::ui::engine_settings;
namespace fs = std::filesystem;
namespace game_switch = oa::ui::game_switch;
namespace keys = oa::kingdoms::app::menu_keys;
namespace kit = oa::ui::kit;
namespace languages = oa::data::languages;
namespace library = oa::ui::library;
namespace prefs = oa::platform::preferences;
namespace settings = oa::ui::settings;
namespace stored = oa::ui::engine_settings::key;
using oa::platform::GameId;
using oa::app::automation::PadButton;
using Kind = app::MenuEvent::Kind;

/// A run at one of its menus, and the folders it asked the system to show.
struct Run {
    app::Runtime runtime;
    std::vector<fs::path> opened{};
    oa::app::FolderOpenerHooks opener{
        &opened, [](void* context, const fs::path& folder) {
            static_cast<std::vector<fs::path>*>(context)->push_back(folder);
            return oa::app::FolderOpening{true, {}, {}};
        }
    };
    app::OaScreens& screens{*runtime.oa_screens};
    app::OaScreensProbe probe{screens};

    explicit Run(game_switch::GameServices& services, const char* menu = "mainmenu1")
        : runtime(services) {
        runtime.headless = true;
        runtime.screen.width = 640;
        runtime.screen.height = 480;
        runtime.opener = &opener;
        runtime.sound = std::make_unique<app::GameSound>();
        screens.open_menu(menu);
    }

    /// Shows a battle's own menu, as the main menu previews it.
    void preview(const char* menu) {
        runtime.covered_menu = std::make_shared<app::MenuInput>(oa::formats::gui::Widget{});
        screens.open_menu(menu);
    }

    [[nodiscard]] bool shows(std::string_view screen) const {
        return screens.screen_id() == screen;
    }

    /// Takes the last folder the run showed.
    std::string last_opened() {
        if (opened.empty())
            return {};
        const auto folder = opened.back().filename().string();
        opened.clear();
        return folder;
    }

    [[nodiscard]] kit::Control control(const std::string& name) const {
        const auto found = probe.control(name);
        if (!found)
            std::fprintf(stderr, "Missing control %s\n", name.c_str());
        OA_CHECK(found.has_value());
        return found.value_or(kit::Control{});
    }

    /// Checks the ring on the face of a question's button.
    bool marked(std::string_view name) const {
        const auto list = probe.list();
        const auto* button = kit::control_of(list, kit::control_named(list, name));
        return button && std::ranges::any_of(list.items, [&](const auto& item) {
                   return item.role == kit::Role::focus_ring && item.rect.x == button->rect.x &&
                          item.rect.y == button->rect.y;
               });
    }

    /// Walks a question without accepting either answer.
    void walk(std::string_view first, std::string_view second) const {
        OA_CHECK(marked(first));
        OA_CHECK(probe.key(keys::tab));
        OA_CHECK(marked(second));
        for (const int32_t key : {keys::escape, int32_t{'y'}, int32_t{'n'}, int32_t{'q'}}) {
            OA_CHECK(probe.key(key));
            OA_CHECK(marked(second));
        }
        OA_CHECK(probe.key(keys::left));
        OA_CHECK(marked(first));
    }

    [[nodiscard]] bool checked(const std::string& name) const { return control(name).checked; }
};

/// A shell with a profile: it stores what OK keeps, and gives the games'
/// folders.
struct Shell : oa::test::QuietGameServices {
    fs::path folder;
    fs::path profile{folder / "preferences.conf"};
    fs::path files{folder / "files"};
    fs::path totala{folder / "totala"};
    settings::ProfileSettings read{};
    int switches{};
    std::vector<GameId> choices{};
    std::string picked{};
    std::string error{};

    Shell(const char* name, const prefs::Values& values)
        : folder(oa::test::make_scratch_directory(name)) {
        for (const char* kept : {"Saves", "Screenshots", "Recordings", "Mods"})
            fs::create_directories(files / "Kingdoms" / kept);
        fs::create_directories(totala);
        prefs::save(profile, values);
        request.profile = &profile;
        request.files = &files;
        request.ta_folder = &totala;
        request.playing = GameId::kingdoms;
        request.both_installed = true;
        settings = &read;
        read_profile();
    }

    ~Shell() override {
        std::error_code ignored;
        fs::remove_all(folder, ignored);
    }

    /// Reads the profile as it is now.
    void read_profile() { read = settings::read_profile_settings(prefs::load(profile), {}); }

    [[nodiscard]] prefs::Values values() const { return prefs::load(profile); }

    std::string choose_folder(GameId game, std::string& problem) override {
        choices.push_back(game);
        problem = error;
        return picked;
    }

    bool press(library::GameSlot game) override {
        OA_CHECK(game == oa::ui::library::slot_of(oa::platform::GameId::totala, false));
        ++switches;
        return true;
    }
};

/// A shell that shows its words in the language chosen, from a catalogue.
struct SpokenShell : Shell {
    using Shell::Shell;
    const languages::InterfaceText* catalogue{};

    void show_language(std::string_view choice) override {
        languages::set_interface_language(catalogue, languages::chosen_language(choice, {}));
    }
};

/// The main menu's buttons take the keys and a gamepad as well as the
/// pointer, and each opens its screen.
void the_menu_buttons_open_the_screens() {
    Shell shell("oa-screens-buttons", {});
    for (const char* menu : {"mainmenu", "mainmenu1"}) {
        Run run(shell, menu);
        const auto& marks = run.screens.marks.menu();
        const auto& probe = run.probe;
        OA_CHECK(!run.screens.modal() && marks.focus == -1);
        OA_CHECK(!probe.key(keys::enter));
        // No button starts the other game from the menu's bottom left.
        OA_CHECK(!probe.send({Kind::move, 36, 444}) && marks.focus == -1);
        OA_CHECK(!probe.send({Kind::press, 36, 444}));

        OA_CHECK(probe.key(keys::tab) && marks.focus == 0);
        OA_CHECK(run.screens.marks.help_text({}) == "Library");
        OA_CHECK(probe.key(keys::enter) && run.shows("oa_library"));
        OA_CHECK(!probe.list().controls.empty());
        OA_CHECK(probe.key(keys::escape) && !run.screens.modal() && marks.focus == 0);
        OA_CHECK(probe.key(keys::tab) && marks.focus == 1);
        OA_CHECK(probe.pad(PadButton::a) && run.shows("oa_settings"));
        OA_CHECK(probe.layer().game().tones == &kit::parchment_tones);
        OA_CHECK(probe.pad(PadButton::b) && !run.screens.modal() && marks.focus == 1);
        OA_CHECK(probe.key(keys::right) && marks.focus == 0);
        OA_CHECK(probe.pad(PadButton::left) && marks.focus == 1);
        OA_CHECK(shell.switches == 0);
    }
    // A button the pointer lit goes dark with its window, once the pointer has
    // left it, and the help line is the menu's own again. Still on the button,
    // the pointer keeps it lit.
    for (const bool left : {true, false}) {
        Run lit(shell);
        lit.probe.click(544, 36);
        OA_CHECK(lit.shows("oa_library"));
        OA_CHECK(lit.screens.marks.help_text({}) == "Library");
        if (left)
            (void)lit.probe.send({Kind::move, 210, 280});
        OA_CHECK(lit.probe.key(keys::escape) && !lit.screens.modal());
        OA_CHECK(
            lit.screens.marks.help_text("the menu's own") == (left ? "the menu's own" : "Library")
        );
    }
    // Games in the Library starts the other game.
    Run run(shell);
    run.probe.click(544, 36);
    OA_CHECK(run.checked("library.tab.games") && !run.screens.switching());
    OA_CHECK(run.probe.press("library.games.totala.play"));
    OA_CHECK(run.marked("game-switch.cancel") && shell.switches == 0);
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(run.checked("library.tab.games") && !run.screens.switching());
    OA_CHECK(run.probe.press("library.games.totala.play"));
    OA_CHECK(run.probe.press("game-switch.play"));
    OA_CHECK(run.screens.switching() && shell.switches == 1);
}

/// The Active tile offers the other edition through the same switch as Games.
void choose_the_other_edition() {
    struct Editions : Shell {
        using Shell::Shell;

        library::Games games() const override {
            library::Games shown;
            const bool playing_demo = picked == "kingdoms-demo";
            shown.rows[2].installed = shown.rows[3].installed = true;
            shown.rows[2].playing = !playing_demo;
            shown.rows[3].playing = playing_demo;
            return shown;
        }

        bool press(library::GameSlot slot) override {
            OA_CHECK(
                slot == (picked == "kingdoms-demo"
                             ? library::slot_of(oa::platform::GameId::kingdoms, false)
                             : library::slot_of(oa::platform::GameId::kingdoms, true))
            );
            ++switches;
            return true;
        }
    } shell("oa-screens-editions", {});

    for (const bool demo : {false, true}) {
        shell.picked = demo ? "kingdoms-demo" : "kingdoms";
        for (const auto& [width, height] : {std::pair{640, 480}, std::pair{1920, 1080}}) {
            Run run(shell);
            run.runtime.screen.width = width;
            run.runtime.screen.height = height;
            run.runtime.demo = demo;
            run.probe.click(544, 36);
            OA_CHECK(run.probe.press("library.tab.active"));
            OA_CHECK(run.probe.press("library.active.change"));
            OA_CHECK(run.checked("library.base." + shell.picked));
            OA_CHECK(!run.probe.control("library.base.totala"));
            const auto other = demo ? "library.base.kingdoms" : "library.base.kingdoms-demo";
            OA_CHECK(run.probe.press(other));
            OA_CHECK(run.probe.press("library.base.cancel"));
            OA_CHECK(!run.screens.switching());
            OA_CHECK(run.probe.press("library.active.change"));
            OA_CHECK(run.probe.press(other));
            OA_CHECK(run.probe.press("library.base.use"));
            OA_CHECK(run.marked("game-switch.cancel") && !run.screens.switching());
            OA_CHECK(run.probe.press("game-switch.play"));
            OA_CHECK(run.screens.switching());
        }
    }
    OA_CHECK(shell.switches == 4);
}

/// A press beside the menu's button, or let go off it, opens nothing.
void a_battle_menus_button_opens_settings() {
    Shell shell("oa-screens-battle", {});
    for (const auto& [menu, shared] :
         {std::pair{"f2menusingleplayer", false},
          {"f2menuskirmish", false},
          {"f2menumultiplayer", true}}) {
        Run run(shell);
        run.preview(menu);
        const auto& probe = run.probe;
        OA_CHECK(!probe.send({Kind::press, 436, 220}));
        OA_CHECK(run.screens.marks.help_text("Resume") == "Resume");
        OA_CHECK(probe.send({Kind::move, 94, 212}));
        OA_CHECK(run.screens.marks.help_text({}) == "Open Annihilation settings");
        OA_CHECK(probe.send({Kind::press, 94, 212}));
        (void)probe.send({Kind::release, 450, 212});
        OA_CHECK(!run.screens.modal());
        probe.click(94, 212);
        OA_CHECK(run.shows("oa_settings"));
        // It is already open.
        OA_CHECK(!run.screens.open_settings());
        OA_CHECK(probe.press("settings.nav.engine-limits"));
        const auto limit = run.control("settings.unit-limit");
        OA_CHECK(!limit.enabled && !limit.focusable);
        OA_CHECK(limit.description == (shared ? "Set by the host" : "Locked during a game"));
        OA_CHECK(probe.press("settings.nav.games"));
        OA_CHECK(!probe.control("settings.games.play"));
        OA_CHECK(probe.key(keys::escape));
        OA_CHECK(!run.screens.modal() && !run.screens.switching() && run.shows(menu));
    }
}

/// Every menu opens the same dialog: the same sections and the same rows. A
/// battle locks the links that leave the game.
void every_menu_opens_one_dialog() {
    Shell shell("oa-screens-one", {});
    const auto rows = [](Run& run) {
        // A finger and a gamepad that were used have their pages.
        app::MenuEvent finger{Kind::move, 5, 5};
        finger.finger = true;
        (void)run.probe.send(finger);
        (void)run.probe.send({Kind::move, 5, 5});
        (void)run.probe.pad(PadButton::lb);
        OA_CHECK(run.screens.open_settings());
        std::vector<std::string> sections;
        for (const auto& control : run.probe.list().controls)
            if (control.name.starts_with("settings.nav."))
                sections.push_back(control.name);
        std::vector<std::string> names;
        for (const auto& section : sections) {
            OA_CHECK(run.probe.press(section));
            names.push_back("== " + section);
            if (section == "settings.nav.games")
                continue;
            for (const auto& control : run.probe.list().controls)
                names.push_back(control.name + "=" + control.text);
        }
        return names;
    };
    Run front(shell);
    const auto menu = rows(front);
    for (const char* section :
         {"controls", "touch", "controller", "graphics", "language", "games", "mods"})
        OA_CHECK(std::ranges::count(menu, std::string("== settings.nav.") + section) == 1);
    // Open replay files is offered: a .tkd recording opens in this copy.
    OA_CHECK(std::ranges::any_of(menu, [](const std::string& name) {
        return name.starts_with("settings.open-replay-files");
    }));
    Run other(shell, "mainmenu");
    OA_CHECK(rows(other) == menu);
}

/// A notice says what it was given over the menu, and its folder button
/// shows Kingdoms' own folder.
void notices_return_to_the_menu() {
    Shell shell("oa-screens-notices", {});
    Run run(shell);
    run.runtime.folder = shell.folder / "Kingdoms game";
    const auto notice = [&](bool folder) {
        run.screens.notice("oa_box_found_install", "Game folder found", "Games", folder);
        OA_CHECK(run.screens.modal() && run.shows("oa_box_found_install"));
    };
    notice(true);
    OA_CHECK(!run.screens.open_settings());
    OA_CHECK(run.probe.shows("Games"));
    OA_CHECK(run.probe.shows("Game folder found") || run.probe.shows("GAME FOLDER FOUND"));
    run.walk("prompt.ok", "prompt.open");
    OA_CHECK(run.probe.key(' '));
    OA_CHECK(!run.screens.modal() && run.opened.empty());
    notice(true);
    OA_CHECK(run.probe.key(keys::right));
    OA_CHECK(run.marked("prompt.open"));
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(!run.screens.modal() && run.last_opened() == "Kingdoms game");
    notice(true);
    OA_CHECK(run.probe.pad(PadButton::right));
    OA_CHECK(run.probe.pad(PadButton::a));
    OA_CHECK(!run.screens.modal() && run.last_opened() == "Kingdoms game");
    notice(false);
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(!run.screens.modal() && run.opened.empty());
    // A question after a notice has buttons of its own.
    run.screens.details = {"Kingdoms", "TA", true};
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.games"));
    OA_CHECK(run.probe.press("settings.games.play.play"));
    OA_CHECK(run.shows("oa_confirm_switch"));
    OA_CHECK(run.probe.key(keys::right));
    OA_CHECK(run.marked("game-switch.play"));
    OA_CHECK(run.probe.key(' '));
    // The question stays until this game has closed.
    OA_CHECK(run.shows("oa_confirm_switch") && run.opened.empty() && run.screens.switching());
}

/// The Iron Plague notice waits for the notice before it, and the run reports
/// where it stands once it shows.
void notices_show_one_at_a_time() {
    Shell shell("oa-screens-queue", {});
    Run run(shell);
    const auto reported = [&run] {
        return std::ranges::any_of(run.runtime.pending, [](const std::string& line) {
            return line.starts_with("Notice ok ");
        });
    };
    run.screens.notice("oa_box_found_install", "Game folder found", "Games", true);
    run.screens.show_iron_plague_notice();
    OA_CHECK(run.shows("oa_box_found_install") && !reported());
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(run.shows("oa_box_iron_plague_missing") && reported());
    OA_CHECK(run.probe.shows("Creon"));
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(!run.screens.modal() && run.opened.empty());
    // An answer to what the player asked for stands over the open screen.
    OA_CHECK(run.screens.open_settings());
    run.screens.notice_now("oa_box_atlas", "Atlas of Darien", "No pages");
    OA_CHECK(run.shows("oa_box_atlas"));
    run.walk("prompt.ok", "prompt.ok");
    OA_CHECK(run.probe.key(' ') && run.shows("oa_settings"));
}

/// A finger that lands beside a button presses it, as far as the touch
/// controls reach. A mouse does not.
void a_finger_reaches_a_button_beside_it() {
    Shell shell("oa-screens-finger", {});
    // The controls' pick distance is 22 of the display's points.
    for (const auto& [finger, beside, closes] :
         {std::tuple{false, 12, false}, {true, 12, true}, {true, 30, false}}) {
        Run run(shell);
        run.screens.notice("oa_box_found_install", "Game folder found", "Games");
        kit::Rect button{};
        for (const auto& one : run.probe.list().controls)
            if (one.name.ends_with(".ok"))
                button = one.rect;
        OA_CHECK(button.width > 0);
        const auto at =
            run.probe.shown_at({button.x + button.width / 2, button.y + button.height + beside});
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            app::MenuEvent event{kind, at.x, at.y};
            event.finger = finger;
            (void)run.probe.send(event);
        }
        OA_CHECK(run.screens.modal() == !closes);
    }
}

/// OK stores what changed under the keys both games read, Cancel and Escape
/// put everything back, and the buttons of Kingdoms' pages do what they say.
void settings_are_kept_and_put_back() {
    Shell shell("oa-screens-settings", {{"untouched", "kept"}});
    Run run(shell);
    auto& screens = run.screens;
    const auto& probe = run.probe;
    const auto press = [&](const std::string& name) { OA_CHECK(probe.press(name)); };
    OA_CHECK(!screens.escape_opens_menu());
    probe.click(604, 36);
    OA_CHECK(run.shows("oa_settings"));
    // The sections both games share come first, then Kingdoms' own.
    OA_CHECK(run.checked("settings.nav.controls"));
    for (const char* page :
         {"controls",
          "accessibility",
          "graphics",
          "user-interface",
          "language",
          "downloads",
          "updates",
          "game-content",
          "replays",
          "engine-limits",
          "system",
          "developer",
          "games",
          "mods"}) {
        const auto section = std::string("settings.nav.") + page;
        press(section);
        OA_CHECK(run.checked(section) && run.shows("oa_settings"));
    }
    press("settings.nav.user-interface");
    OA_CHECK(!run.checked("settings.escape-opens-menu"));
    press("settings.escape-opens-menu");
    press("settings.ok");
    OA_CHECK(!screens.modal() && screens.escape_opens_menu());
    const auto saved = shell.values();
    OA_CHECK((
        saved == prefs::Values{{"untouched", "kept"}, {std::string(stored::escape_opens_menu), "1"}}
    ));
    Run again(shell);
    OA_CHECK(again.screens.escape_opens_menu());

    // It opens on the page it was left on, and Escape is Cancel.
    OA_CHECK(screens.open_settings());
    OA_CHECK(run.checked("settings.nav.user-interface"));
    OA_CHECK(run.checked("settings.escape-opens-menu"));
    press("settings.escape-opens-menu");
    OA_CHECK(probe.key(keys::escape));
    OA_CHECK(!screens.modal() && screens.escape_opens_menu() && shell.values() == saved);

    // The folder buttons, of Kingdoms' pages and of the shared one.
    OA_CHECK(screens.open_settings());
    press("settings.nav.mods");
    press("settings.mods.open.open");
    OA_CHECK(run.last_opened() == "Mods");
    press("settings.nav.games");
    press("settings.games.recordings.open");
    OA_CHECK(run.last_opened() == "Recordings");
    // System opens the other folders, and Replays has the switch.
    for (const char* name : {"saves", "screenshots", "mods", "record"})
        OA_CHECK(!probe.control(std::string("settings.games.") + name));
    press("settings.nav.system");
    for (int part = 0; const char* folder : {"Saves", "Screenshots", "Mods"}) {
        OA_CHECK(probe.press("settings.user-folder", part++, 3));
        OA_CHECK(run.last_opened() == folder);
    }
    // Both games record by the one setting on the shared page.
    press("settings.nav.replays");
    OA_CHECK(run.checked("settings.record-games"));
    press("settings.record-games");
    press("settings.ok");
    OA_CHECK(!oa::app::replays_record_setting(shell.values()));

    OA_CHECK(screens.open_settings());
    OA_CHECK(!run.checked("settings.record-games"));
    press("settings.nav.graphics");
    for (const auto& [item, caption] :
         {std::pair{"hardware-2d", "Hardware 2D"}, {"software", "Software"}}) {
        OA_CHECK(probe.choose("settings.renderer", item));
        OA_CHECK(run.control("settings.renderer").text == caption);
    }
    press("settings.native-density");
    press("settings.vertical-sync");
    press("settings.nav.user-interface");
    OA_CHECK(probe.choose("settings.menu-scaling", "whole-steps"));
    OA_CHECK(probe.choose("settings.window-frame", "always-shown"));
    press("settings.nav.graphics");
    press("settings.max-frame-rate");
    OA_CHECK(run.control("settings.max-frame-rate").text == "75 fps");
    press("settings.ok");
    OA_CHECK(screens.frame_wait_ms() == 13);
    OA_CHECK(screens.display().native_density && screens.display().sync);
    OA_CHECK(screens.display().framed);
    OA_CHECK(screens.display().scaling == engine::MenuScaling::whole_steps);
    const auto changed = shell.values();
    OA_CHECK(
        (changed == prefs::Values{
                        {"untouched", "kept"},
                        {std::string(stored::escape_opens_menu), "1"},
                        {std::string(stored::max_frame_rate), "75"},
                        {std::string(stored::menu_scaling), "whole-steps"},
                        {std::string(stored::native_density), "1"},
                        {std::string(stored::replays_record), "off"},
                        {std::string(stored::vertical_sync), "1"},
                        {std::string(stored::window_frame), "always-shown"},
                    })
    );

    // Restore defaults shows them, and Cancel leaves the stored ones.
    OA_CHECK(screens.open_settings());
    OA_CHECK(run.checked("settings.vertical-sync"));
    press("settings.restore-defaults");
    OA_CHECK(!run.checked("settings.vertical-sync"));
    press("settings.cancel");
    OA_CHECK(!screens.modal() && shell.values() == changed);
    OA_CHECK(screens.display().sync);
}

/// Opens the converted Atlas page through the desktop with each input.
void the_games_page_opens_the_atlas() {
    Shell shell("oa-screens-atlas", {});
    app::Launch launch;
    launch.headless = true;
    launch.data_folder = shell.folder / "player data";
    const auto game = shell.folder / "game";
    fs::create_directories(game / "atlas");
    std::ofstream(game / "atlas" / "index.html") << "<html>Darien</html>";
    const auto page = fs::weakly_canonical(shell.folder) / "player data/kingdoms-atlas/index.html";
    const std::vector<std::string> expected{oa::app::file_uri(page)};
    constexpr auto button = "settings.games.atlas.open";
    for (const auto& [width, height] : {std::pair{640, 480}, std::pair{1920, 1080}}) {
        Run run(shell);
        run.runtime.folder = game;
        run.runtime.launch = &launch;
        app::bind_lan(run.runtime);
        auto& requests = run.runtime.web_links.requests;
        run.runtime.screen.width = width;
        run.runtime.screen.height = height;
        run.screens.details = {"Kingdoms", "TA", true};
        const auto& probe = run.probe;
        const auto focused = [&](std::string_view name) {
            const auto* top = probe.layer().top();
            const auto control = probe.control(name);
            return top && control && top->interaction().focused == control->id;
        };
        // Navigate from the main menu with the pad before any pointer input.
        OA_CHECK(probe.pad(PadButton::lb));
        OA_CHECK(probe.pad(PadButton::a));
        OA_CHECK(run.shows("oa_settings"));
        for (int steps = 0; steps < 20 && !probe.control(button); ++steps)
            OA_CHECK(probe.pad(PadButton::lb));
        OA_CHECK(probe.control(button));
        OA_CHECK(probe.pad(PadButton::right));
        for (int steps = 0; steps < 6 && !focused(button); ++steps) {
            // The short window enters the footer, then the top of the scrolled page.
            const bool above = focused("settings.games.playing.open");
            OA_CHECK(probe.pad(above ? PadButton::down : PadButton::up));
        }
        OA_CHECK(focused(button));
        OA_CHECK(probe.pad(PadButton::a));
        OA_CHECK(fs::is_regular_file(page));
        OA_CHECK(requests == expected);
        requests.clear();

        OA_CHECK(probe.key(keys::tab, true));
        OA_CHECK(!focused(button));
        for (size_t left = probe.list().controls.size(); left && !focused(button); --left)
            OA_CHECK(probe.key(keys::tab));
        OA_CHECK(focused(button));
        OA_CHECK(probe.key(' '));
        OA_CHECK(requests == expected);
        requests.clear();
        OA_CHECK(probe.press(button));
        OA_CHECK(requests == expected);
        OA_CHECK(run.shows("oa_settings"));

        const auto opener = run.runtime.web_links.opener;
        run.runtime.web_links.opener = {};
        OA_CHECK(probe.press(button));
        OA_CHECK(run.shows("oa_box_atlas"));
        run.runtime.web_links.opener = opener;
    }
}

/// The Games page shows the folders, asks before it starts the other game,
/// and lets the player choose a folder unless the command line named the game.
void the_games_page_reaches_the_folders() {
    Shell shell("oa-screens-games", {});
    shell.offers_folders = true;
    Run run(shell);
    auto& screens = run.screens;
    const auto& probe = run.probe;
    const auto open = [&] {
        OA_CHECK(screens.open_settings());
        OA_CHECK(probe.press("settings.nav.games"));
    };
    const auto press = [&](const char* name) { OA_CHECK(probe.press(name)); };
    run.runtime.folder = shell.folder / "Kingdoms game";
    screens.details = {"Kingdoms", "TA", true};
    open();
    press("settings.games.playing.open");
    OA_CHECK(run.last_opened() == "Kingdoms game");
    press("settings.games.ta.open");
    OA_CHECK(run.last_opened() == "totala");
    press("settings.games.library.open");
    OA_CHECK(run.shows("oa_library"));
    OA_CHECK(probe.key(keys::escape));
    // The first answer leaves the game running.
    for (const auto answer : {keys::enter, int32_t{' '}}) {
        open();
        press("settings.games.play.play");
        OA_CHECK(run.shows("oa_confirm_switch"));
        run.walk("game-switch.cancel", "game-switch.play");
        OA_CHECK(shell.switches == 0);
        OA_CHECK(probe.key(answer));
        OA_CHECK(!screens.modal() && !screens.switching() && shell.switches == 0);
    }

    // A lock removes the routes, the locator of a missing game among them.
    shell.request.both_installed = false;
    shell.request.command_line_chose = true;
    screens.details.other.clear();
    screens.open_menu("mainmenu1");
    open();
    for (const char* name :
         {"settings.games.change.change", "settings.games.ta.locate", "settings.games.play.play"})
        OA_CHECK(!probe.control(name));
    OA_CHECK(probe.shows("This start was told which folder to play from."));
    OA_CHECK(probe.key(keys::escape));
    OA_CHECK(shell.choices.empty());

    // First give up both choices, without touching either game.
    shell.request.command_line_chose = false;
    screens.open_menu("mainmenu1");
    open();
    press("settings.games.change.change");
    press("settings.games.ta.locate");
    OA_CHECK(run.shows("oa_settings") && !screens.switching() && screens.details.other.empty());
    OA_CHECK((shell.choices == std::vector{GameId::kingdoms, GameId::totala}));
    shell.error = "Not a game";
    press("settings.games.ta.locate");
    OA_CHECK(run.shows("oa_box_folder_error") && probe.shows("Not a game"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(!screens.modal() && screens.details.other.empty());

    // A folder found adds no button to the menu.
    shell.error.clear();
    shell.picked = "Found TA";
    open();
    press("settings.games.ta.locate");
    OA_CHECK(!screens.modal() && !screens.switching());
    OA_CHECK(screens.details.other == "Found TA");
    OA_CHECK(screens.marks.menu().control_count == 2);
    shell.picked = "Other Kingdoms";
    open();
    press("settings.games.change.change");
    OA_CHECK(shell.choices.back() == GameId::kingdoms && screens.switching());
}

/// Kingdoms offers three renderers, the three the game has. Legacy 3D's
/// word, stored before it stopped being a renderer, shows as Full 3D and is
/// written as Full 3D's with the next save, whichever setting changed.
void kingdoms_offers_three_renderers() {
    const std::string key(stored::renderer);
    const std::string sync(stored::vertical_sync);
    Shell shell("oa-screens-renderer", {{key, "legacy-3d"}, {sync, "0"}});
    Run run(shell);
    const auto open = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.graphics"));
        return run.control("settings.renderer").text;
    };
    OA_CHECK(open() == "Full 3D");
    OA_CHECK(!run.probe.shows("Legacy 3D"));
    OA_CHECK(run.probe.press("settings.vertical-sync"));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values().at(sync) == "1" && shell.values().at(key) == "full-3d");
    // The note stays for the game that offered Legacy 3D to tell the player.
    OA_CHECK(shell.values().at(std::string(stored::renderer_note)) == "legacy-3d");
    OA_CHECK(open() == "Full 3D");
    OA_CHECK(run.probe.choose("settings.renderer", "software"));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values().at(key) == "software");
    OA_CHECK(open() == "Software");
}

/// Settings opens with the performance statistics as the run shows them. OK
/// stores that state only when the row was moved.
void statistics_shown_for_the_run_are_not_stored() {
    const std::string key("open-annihilation.kingdoms.frame-stats");
    const std::string row("settings.frame-stats");
    Shell shell("oa-screens-stats", {{key, "0"}});
    Run run(shell);
    auto& stats = run.runtime.frame_stats;
    const auto open = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.developer"));
        return run.control(row).text;
    };
    // Nothing has set the run's state yet: the row is the stored one.
    const std::string off = open();
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(!stats.shown);

    // Shown for the run alone, as the console does.
    stats.shown = true;
    const std::string on = open();
    OA_CHECK(!on.empty() && on != off);
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(stats.shown && shell.values().at(key) == "0");

    // Cancel leaves the run's state too, and a row that was moved is stored.
    OA_CHECK(open() == on);
    OA_CHECK(run.probe.press(row));
    OA_CHECK(run.probe.press("settings.cancel"));
    OA_CHECK(stats.shown && shell.values().at(key) == "0");
    stats.shown = false;
    OA_CHECK(open() == off);
    OA_CHECK(run.probe.press(row));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(stats.shown && shell.values().at(key) == "1");
}

/// Leaves the shell's settings file to be read and not written, on every system.
/// A save writes a file of its own beside it first, and those names are taken.
void refuse_saves(const Shell& shell) {
#ifdef _WIN32
    const auto process = _getpid();
#else
    const auto process = getpid();
#endif
    for (int taken = 0; taken < 2048; ++taken)
        std::ofstream(
            fs::path(shell.profile)
                .concat(".tmp-" + std::to_string(process) + "-" + std::to_string(taken))
        );
}

/// Presses a control whose save is refused: the game goes on, and says so.
template <typename Press>
void press_with_saves_refused(Press press) {
    std::ostringstream told;
    auto* const before = std::cerr.rdbuf(told.rdbuf());
    std::string thrown;
    try {
        OA_CHECK(press());
    } catch (const std::exception& failure) {
        thrown = failure.what();
    }
    std::cerr.rdbuf(before);
    OA_CHECK(thrown.empty());
    OA_CHECK(told.str().find("settings were not saved: ") != std::string::npos);
}

/// Returns the bytes of a file.
///
/// @param file the file
/// @return what it holds
std::string bytes_of(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

/// In a battle a failed save outside Settings takes no key and no pointer: one
/// box waits for the battle's end, however many saves failed. After OK in
/// Settings, over the battle's menu, the box shows at once.
void a_failed_save_in_a_battle() {
    Shell shell("oa-screens-refused-battle", {});
    refuse_saves(shell);
    {
        Run run(shell);
        run.runtime.showing_battle = true;
        for (const bool unlocked : {true, false, true})
            press_with_saves_refused([&shell, unlocked] {
                oa::app::shell::change_setting(shell, [unlocked](auto& chosen) {
                    chosen.unlocked_camera = unlocked;
                });
                return true;
            });
        run.probe.layer().tick();
        OA_CHECK(!run.screens.modal() && !run.probe.key(keys::enter));
        run.runtime.showing_battle = false;
        run.probe.layer().tick();
        OA_CHECK(run.screens.modal() && run.probe.shows("Settings were not saved."));
        OA_CHECK(run.probe.key(keys::enter));
        run.probe.layer().tick();
        OA_CHECK(!run.screens.modal());
    }
    Run run(shell);
    run.preview("f2menusingleplayer");
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.user-interface"));
    OA_CHECK(run.probe.press("settings.escape-opens-menu"));
    press_with_saves_refused([&] { return run.probe.press("settings.ok"); });
    OA_CHECK(run.screens.modal() && run.probe.shows("Settings were not saved."));
}

/// What the player chose holds for the run, and the game goes on, when the
/// settings file cannot be written: from Settings, outside it, and from the key editor.
void settings_that_cannot_be_saved() {
    {
        Shell shell("oa-screens-refused", {});
        Run run(shell);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.user-interface"));
        OA_CHECK(run.probe.press("settings.escape-opens-menu"));
        refuse_saves(shell);
        press_with_saves_refused([&] { return run.probe.press("settings.ok"); });
        OA_CHECK(run.probe.shows("Settings were not saved."));
        OA_CHECK(run.probe.key(keys::enter));
        OA_CHECK(!run.screens.modal() && run.screens.escape_opens_menu());
        OA_CHECK(bytes_of(shell.profile) == "open-annihilation-preferences 1\n");
    }
    {
        // A battle key or a page of the game's own changes one without the dialog.
        Shell shell("oa-screens-refused-outside", {});
        Run run(shell);
        refuse_saves(shell);
        press_with_saves_refused([&shell] {
            oa::app::shell::change_setting(shell, [](auto& chosen) {
                chosen.unlocked_camera = true;
            });
            return true;
        });
        OA_CHECK(run.probe.shows("Settings were not saved."));
        OA_CHECK(run.probe.key(keys::enter));
        OA_CHECK(!run.screens.modal() && shell.read.current.unlocked_camera);
        OA_CHECK(bytes_of(shell.profile) == "open-annihilation-preferences 1\n");
    }
    a_failed_save_in_a_battle();
    Shell shell("oa-screens-refused-keys", {});
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    const auto& probe = run.probe;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));
    OA_CHECK(probe.press("settings.key-layout.edit"));
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    OA_CHECK(probe.press("key-editor.detail.chord.1"));
    OA_CHECK(probe.key('j'));
    OA_CHECK(probe.press("key-editor.capture.ok"));
    OA_CHECK(probe.key(keys::escape));
    OA_CHECK(probe.key(keys::escape));
    refuse_saves(shell);
    press_with_saves_refused([&] { return probe.key(' '); });
    OA_CHECK(run.shows("oa_settings"));
    OA_CHECK(probe.shows("1 change of your own"));
}

/// Checks the bytes of the player's settings file.
///
/// @param shell the shell whose file it is
/// @param expected the lines after the file's first one
void holds(const Shell& shell, std::string_view expected) {
    const auto held = bytes_of(shell.profile);
    const auto whole = "open-annihilation-preferences 1\n" + std::string(expected);
    OA_CHECK(held == whole);
    if (held != whole)
        std::fprintf(stderr, "The settings file holds\n%s", held.c_str());
}

/// What Settings writes of a file both games have written: Kingdoms' own
/// settings under its own names, the other game's as they were, a retired
/// renderer's word replaced, and the game's own options with what they are
/// chosen with. An OK that changes nothing leaves the rest alone.
void settings_write_the_shared_file() {
    Shell shell(
        "oa-screens-bytes",
        {{"open-annihilation.mod-directory", "/mods/one"},
         {"open-annihilation.picked-mod-directory", "/mods/one"},
         {"open-annihilation.modern-fonts", "0"},
         {"open-annihilation.enhanced-mode", "1"},
         {"open-annihilation.path-search-nodes", "20000"},
         {"open-annihilation.developer-mode", "0"},
         {"open-annihilation.kingdoms.developer-mode", "1"},
         {"open-annihilation.kingdoms.path-search-nodes", "4000"},
         {"open-annihilation.renderer", "legacy-3d"},
         {"open-annihilation.interface-size", "100"},
         {"open-annihilation.unknown", "kept"},
         {"multiplayer|tcpaddr", "192.0.2.7"}}
    );
    Run run(shell);
    app::runtime_calls::share_game_options(shell, {});
    const auto keep = [&](const char* page, std::initializer_list<const char*> pressed) {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press(page));
        for (const char* control : pressed)
            OA_CHECK(run.probe.press(control));
        OA_CHECK(run.probe.press("settings.ok"));
    };
    keep("settings.nav.controls", {});
    holds(shell, R"("multiplayer|tcpaddr" "192.0.2.7"
"open-annihilation.developer-mode" "0"
"open-annihilation.enhanced-mode" "1"
"open-annihilation.interface-size" "100"
"open-annihilation.kingdoms.developer-mode" "1"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.mod-directory" "/mods/one"
"open-annihilation.modern-fonts" "0"
"open-annihilation.path-search-nodes" "20000"
"open-annihilation.picked-mod-directory" "/mods/one"
"open-annihilation.renderer" "full-3d"
"open-annihilation.renderer-note" "legacy-3d"
"open-annihilation.unknown" "kept"
)");
    keep("settings.nav.developer", {"settings.developer-mode"});
    keep("settings.nav.user-interface", {"settings.escape-opens-menu"});
    keep("settings.nav.controls", {"settings.left-click-orders", "settings.wheel-zoom"});
    holds(shell, R"("InterfaceOptions\\UseLeftClickIface" "0"
"MusicOptions\\MusicOn" "1"
"MusicOptions\\MusicVolume" "64"
"RendererOptions\\UseHardwareCursor" "0"
"SoundOptions\\SoundVolume" "32"
"SoundOptions\\SpeechFXOn" "1"
"multiplayer|tcpaddr" "192.0.2.7"
"open-annihilation.developer-mode" "0"
"open-annihilation.enhanced-mode" "1"
"open-annihilation.escape-opens-menu" "1"
"open-annihilation.interface-size" "100"
"open-annihilation.kingdoms.developer-mode" "0"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.mod-directory" "/mods/one"
"open-annihilation.modern-fonts" "0"
"open-annihilation.path-search-nodes" "20000"
"open-annihilation.picked-mod-directory" "/mods/one"
"open-annihilation.renderer" "full-3d"
"open-annihilation.renderer-note" "legacy-3d"
"open-annihilation.unknown" "kept"
"open-annihilation.wheel-zoom" "0"
)");
    keep("settings.nav.controls", {"settings.restore-defaults"});
    constexpr std::string_view restored = R"("InterfaceOptions\\UseLeftClickIface" "1"
"MusicOptions\\MusicOn" "1"
"MusicOptions\\MusicVolume" "64"
"RendererOptions\\UseHardwareCursor" "0"
"SoundOptions\\SoundVolume" "32"
"SoundOptions\\SpeechFXOn" "1"
"multiplayer|tcpaddr" "192.0.2.7"
"open-annihilation.developer-mode" "0"
"open-annihilation.enhanced-mode" "1"
"open-annihilation.kingdoms.path-search-nodes" "4000"
"open-annihilation.mod-directory" "/mods/one"
"open-annihilation.modern-fonts" "0"
"open-annihilation.nanolathe-lighting.intensity" "20"
"open-annihilation.path-search-nodes" "20000"
"open-annihilation.picked-mod-directory" "/mods/one"
"open-annihilation.renderer-note" "legacy-3d"
"open-annihilation.unknown" "kept"
"open-annihilation.wreck-glow.intensity" "30"
)";
    holds(shell, restored);

    // Restore defaults writes the game's own options though none of them moves.
    auto values = shell.values();
    OA_CHECK(values.erase("SoundOptions\\SoundVolume") == 1);
    prefs::save(shell.profile, values);
    keep("settings.nav.controls", {"settings.restore-defaults"});
    holds(shell, restored);
}

/// A setting changed outside Settings is stored as OK stores it: beside what
/// others wrote since, and with the game's own options only when one of them
/// changed. The battle takes another renderer at once. Without a profile the
/// change lasts as long as the game runs.
void settings_changed_outside_the_dialog() {
    Shell shell("oa-screens-outside", {{"untouched", "kept"}});
    const auto change_setting = [&shell](const auto& change) {
        oa::app::shell::change_setting(shell, change);
    };
    oa::app::BattleRendererChoice battle{.renderer = engine::Renderer::software, .named = true};
    app::Launch launch;
    launch.battle_renderer = &battle;
    Run run(shell);
    run.runtime.launch = &launch;
    change_setting([](auto& chosen) { chosen.language = "fr"; });
    OA_CHECK(shell.read.current.language == "fr");
    OA_CHECK(
        (shell.values() ==
         prefs::Values{{std::string(stored::language), "fr"}, {"untouched", "kept"}})
    );
    OA_CHECK(battle.renderer == engine::Renderer::software && battle.named);

    const std::string sound("SoundOptions\\SoundVolume");
    const auto stores_the_options = [&](const auto& change) {
        auto values = shell.values();
        values.erase(sound);
        prefs::save(shell.profile, values);
        change_setting(change);
        return shell.values().contains(sound);
    };
    OA_CHECK(!stores_the_options([](auto& chosen) { chosen.language = "de"; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.effects_volume ^= 1; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.music_volume ^= 1; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.music_enabled ^= true; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.unit_speech ^= true; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.left_click_orders ^= true; }));
    OA_CHECK(stores_the_options([](auto& chosen) { chosen.hardware_cursor ^= true; }));
    // The other game's cursor stays as the player set it there.
    OA_CHECK(!shell.values().contains(std::string(stored::hardware_cursor)));
    OA_CHECK(!stores_the_options([](auto&) {}));

    const auto before = shell.values();
    shell.request.profile = nullptr;
    const auto other = shell.read.current.renderer == engine::Renderer::full_3d
                           ? engine::Renderer::hardware_2d
                           : engine::Renderer::full_3d;
    change_setting([other](auto& chosen) { chosen.set_renderer(other); });
    OA_CHECK(shell.read.current.renderer == other && shell.values() == before);
    OA_CHECK(battle.renderer == other && !battle.named);
}

/// The Screen size slider stores the size it was moved to, and an untouched
/// one stores none.
void a_moved_screen_size_is_stored() {
    const std::string key(stored::screen_size);
    Shell shell("oa-screens-size", {});
    Run run(shell);
    const auto open = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.graphics"));
    };
    open();
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(!shell.values().contains(key));
    open();
    (void)run.probe.key(keys::tab);
    OA_CHECK(run.probe.press("settings.screen-size"));
    const auto size = [&] { return run.control("settings.screen-size").text; };
    OA_CHECK(size() != "Desktop");
    for (int step = 0; step < 30 && size() != "Desktop"; ++step)
        (void)run.probe.key(keys::left);
    OA_CHECK(size() == "Desktop");
    for (int step = 0; step < 2; ++step)
        (void)run.probe.key(keys::right);
    const auto shown = size();
    OA_CHECK(run.probe.press("settings.ok"));
    auto words = shell.values()[key];
    const auto cross = words.find('x');
    OA_CHECK(cross != std::string::npos);
    if (cross != std::string::npos)
        words.replace(cross, 1, " x ");
    OA_CHECK(shown == words);
}

/// Interface size draws the dialog larger while it is chosen, Cancel takes
/// it back and OK keeps it.
void interface_size_scales_the_dialog() {
    Shell shell("oa-screens-interface", {{std::string(stored::modern_fonts), "1"}});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    const auto width = [&] { return run.probe.place().shown.width; };
    const auto choose = [&](const char* size) {
        OA_CHECK(run.screens.open_settings());
        const auto before = width();
        OA_CHECK(run.probe.press("settings.nav.user-interface"));
        OA_CHECK(run.probe.choose("settings.interface-size", size));
        return before;
    };
    const auto automatic = choose("100");
    const auto whole = width();
    OA_CHECK(whole < automatic);
    OA_CHECK(run.probe.key(keys::escape));
    OA_CHECK(choose("100") == automatic);
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(width() == whole);
    const auto placed = run.probe.place().shown;
    OA_CHECK(placed.x == (1600 - placed.width) / 2 && placed.y == (1200 - placed.height) / 2);
}

/// 150% is drawn and offered with the other game's modern fonts Off, and that
/// choice stays as it is.
void interface_size_needs_no_modern_fonts() {
    const std::string fonts(stored::modern_fonts);
    const std::string size(stored::interface_size);
    Shell shell("oa-screens-interface-fonts", {{fonts, "0"}, {size, "100"}});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    const auto width = [&] { return run.probe.place().shown.width; };
    OA_CHECK(run.screens.open_settings());
    const auto whole = width();
    OA_CHECK(run.probe.press("settings.nav.user-interface"));
    OA_CHECK(run.probe.choose("settings.interface-size", "150"));
    // The pointer over a window grows with it, on the screen the window is on.
    const auto& layer = run.probe.layer();
    OA_CHECK(layer.modal_scale_percent(false) == 150 && layer.modal_scale_percent(true) == 100);
    const auto larger = width();
    OA_CHECK(larger > whole);
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values()[size] == "150" && shell.values()[fonts] == "0");
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(width() == larger);
}

/// Enable developer mode is Kingdoms' own switch, with Kingdoms' own hacks under it. A hack
/// turned on there is stored for the game without a mod.
void developer_mode_is_kept_apart() {
    const std::string kingdoms("open-annihilation.kingdoms.developer-mode");
    const std::string overrides("open-annihilation.hack-overrides.tak-30bb");
    Shell shell("oa-screens-developer", {});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.developer"));
    OA_CHECK(run.probe.shows("Your own changes to the mod"));
    OA_CHECK(run.probe.shows("Game Setup") && run.probe.shows("Interface"));
    // An area with none of Kingdoms' hacks is left out.
    OA_CHECK(!run.probe.shows("Transports"));
    OA_CHECK(run.probe.press("settings.developer-mode"));
    OA_CHECK(!shell.values().contains(kingdoms));
    // The hack acts as soon as it is turned on, before Settings closes.
    const auto& countdown = run.runtime.ui_rules.self_destruct_countdown;
    OA_CHECK(run.probe.press("settings.hack-area.ui"));
    OA_CHECK(!countdown.enabled);
    // The row's switch is at its right end.
    constexpr int parts = 40;
    OA_CHECK(run.probe.press("settings.hack.ui.self-destruct-countdown", parts - 1, parts));
    OA_CHECK(countdown.enabled);
    OA_CHECK(!run.runtime.ui_rules.select_commander_at_start.enabled);
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values()[kingdoms] == "1");
    OA_CHECK(shell.values()[overrides] == R"({"ui.self-destruct-countdown":true})");
    OA_CHECK(!shell.values().contains(std::string(stored::developer_mode)));
}

/// Smooth motion is Kingdoms' own switch and starts Off. Turning it on stores
/// Kingdoms' key and leaves Total Annihilation's key as it was.
void smooth_motion_is_kept_apart() {
    const std::string kingdoms("open-annihilation.kingdoms.smooth-motion");
    Shell shell("oa-screens-smooth", {{std::string(stored::smooth_motion), "0"}});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.graphics"));
    OA_CHECK(!run.control("settings.smooth-motion").checked);
    OA_CHECK(run.control("settings.smooth-motion").text == "Off");
    OA_CHECK(run.probe.press("settings.smooth-motion"));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values()[kingdoms] == "1");
    OA_CHECK(shell.values().at(std::string(stored::smooth_motion)) == "0");
}

/// Controls has a button for the key editor and one for the Library's key
/// layouts. The other links open the tab they name.
void links_open_their_library_tab() {
    Shell shell("oa-screens-links", {});
    {
        Run run(shell);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.controls"));
        OA_CHECK(run.control("settings.key-layout.edit").text == "Edit keys…");
        // A battle has no keys overlay for the card to name.
        OA_CHECK(!run.probe.shows("in a match shows the keys"));
        OA_CHECK(run.probe.press("settings.key-layout.change"));
        OA_CHECK(run.shows("oa_library") && run.checked("library.tab.keys"));
    }
    for (const auto& [section, link, tab] :
         {std::array{"settings.nav.language", "settings.more-in-library", "library.tab.languages"},
          {"settings.nav.downloads", "settings.registries-in-library", "library.tab.registries"}}) {
        Run run(shell);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press(section));
        OA_CHECK(run.probe.press(link));
        OA_CHECK(run.shows("oa_library") && run.checked(tab));
    }
}

/// Edit keys opens the key editor over Settings. What it saves is the
/// player's own layout, and the screens' keys follow it at once.
void edit_keys_changes_the_players_layout() {
    Shell shell("oa-screens-keys", {});
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    const auto& probe = run.probe;
    constexpr int32_t key_j = 'j';
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));
    OA_CHECK(probe.shows("OA default"));
    OA_CHECK(probe.press("settings.key-layout.edit"));
    OA_CHECK(run.shows("oa_key-editor"));
    const auto sounds = probe.layer().sounds_played();
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    OA_CHECK(probe.layer().sounds_played() == sounds + 1);
    // A small screen shows the action on a page of its own, which the press opens.
    OA_CHECK(run.control("key-editor.detail.chord.1").text == "S");
    OA_CHECK(probe.press("key-editor.detail.chord.1"));
    OA_CHECK(probe.control("key-editor.capture").has_value());
    OA_CHECK(probe.key(key_j));
    OA_CHECK(probe.press("key-editor.capture.ok"));
    OA_CHECK(run.control("key-editor.detail.chord.1").text == "J");
    // Leave the details page and then the editor. No pointer event comes
    // between the opening Escape and the keys that answer the question.
    OA_CHECK(probe.key(keys::escape));
    OA_CHECK(probe.key(keys::escape));
    const auto marked = [&](std::string_view name) {
        std::vector<oa::app::AutomationControl> controls;
        run.screens.list_controls(controls);
        return std::ranges::any_of(controls, [&](const auto& control) {
            return control.name == name && control.focused && control.focus_shown;
        });
    };
    OA_CHECK(marked("oa.key-editor.leave.save"));
    run.walk("key-editor.leave.save", "key-editor.leave.discard");
    OA_CHECK(marked("oa.key-editor.leave.save"));
    OA_CHECK(probe.key(keys::tab));
    OA_CHECK(marked("oa.key-editor.leave.discard"));
    OA_CHECK(probe.key(keys::up));
    OA_CHECK(marked("oa.key-editor.leave.save"));
    OA_CHECK(probe.key(' '));

    // A save closes the editor. Settings stayed open under it, and counts the change.
    OA_CHECK(run.shows("oa_settings"));
    OA_CHECK(probe.shows("1 change of your own"));
    OA_CHECK(fs::exists(shell.files / "Keys" / "own-oa-default" / "oakeys.yaml"));
    OA_CHECK(probe.press("settings.cancel"));
    OA_CHECK(fs::exists(shell.files / "Keys" / "own-oa-default" / "oakeys.yaml"));
    OA_CHECK(!run.screens.modal());
}

/// A captured key and a pasted layout both offer a clash with Move. Only
/// the marked confirmation may change Stop or settle the draft.
void keys_ask_before_changing_a_binding() {
    Shell shell("oa-screens-key-questions", {});
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    run.runtime.screen.width = 1280;
    run.runtime.screen.height = 720;
    run.runtime.folder = shell.folder;
    const auto& probe = run.probe;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));
    OA_CHECK(probe.press("settings.key-layout.edit"));
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    const auto stop = [&] { return run.control("key-editor.detail.chord.1").text; };
    const auto capture_move = [&] {
        OA_CHECK(probe.key('m'));
        OA_CHECK(probe.press("key-editor.capture.ok"));
        OA_CHECK(run.marked("key-editor.clash.another"));
    };
    OA_CHECK(stop() == "S");
    OA_CHECK(probe.press("key-editor.detail.chord.1"));
    capture_move();
    OA_CHECK(probe.key(' '));
    OA_CHECK(probe.control("key-editor.capture").has_value());
    capture_move();
    run.walk("key-editor.clash.another", "key-editor.clash.cancel");
    OA_CHECK(probe.key(keys::right));
    OA_CHECK(run.marked("key-editor.clash.cancel"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(stop() == "S" && !run.control("key-editor.undo").enabled);

    OA_CHECK(probe.press("key-editor.detail.chord.1"));
    capture_move();
    OA_CHECK(probe.key(keys::up));
    OA_CHECK(run.marked("key-editor.clash.swap"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(run.checked("key-editor.clash.swap"));
    OA_CHECK(probe.key(keys::left));
    OA_CHECK(run.marked("key-editor.clash.replace"));
    OA_CHECK(probe.key(keys::left));
    OA_CHECK(run.marked("key-editor.clash.confirm"));
    OA_CHECK(probe.key(' '));
    OA_CHECK(stop() == "M");
    OA_CHECK(probe.press("key-editor.undo"));
    OA_CHECK(stop() == "S");

    // An empty source replaces the picker with only Cancel enabled.
    OA_CHECK(probe.press("key-editor.more"));
    OA_CHECK(probe.press("key-editor.import"));
    OA_CHECK(probe.press("key-editor.import.from.tdraw"));
    OA_CHECK(!run.control("key-editor.import.apply").enabled);
    run.walk("key-editor.import.cancel", "key-editor.import.cancel");
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(stop() == "S" && !run.control("key-editor.undo").enabled);

    // Keep the check's clipboard private to the dummy video driver.
    OA_CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    OA_CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    const auto paste = [&] {
        OA_CHECK(probe.press("key-editor.more"));
        OA_CHECK(probe.key(keys::end));
        OA_CHECK(probe.press("key-editor.paste"));
        OA_CHECK(run.marked("key-editor.paste.cancel"));
    };
    OA_CHECK(SDL_SetClipboardText("Not a layout"));
    paste();
    run.walk("key-editor.paste.cancel", "key-editor.paste.cancel");
    OA_CHECK(probe.key(' '));
    OA_CHECK(stop() == "S");

    OA_CHECK(SDL_SetClipboardText("order.stop: [M]\n"));
    paste();
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(stop() == "S" && !run.control("key-editor.undo").enabled);
    paste();
    run.walk("key-editor.paste.cancel", "key-editor.paste.apply");
    OA_CHECK(probe.key(keys::down));
    OA_CHECK(run.marked("key-editor.paste.apply"));
    OA_CHECK(probe.key(' '));
    // Paste holds the claim until Settle. Move still has M and Stop still has S.
    OA_CHECK(stop() == "S" && !run.control("key-editor.save").enabled);
    OA_CHECK(probe.press("key-editor.row.order.move"));
    OA_CHECK(run.control("key-editor.detail.chord.1").text == "M");
    OA_CHECK(probe.press("key-editor.card.settle"));
    run.walk("key-editor.clash.another", "key-editor.clash.cancel");
    OA_CHECK(probe.key(keys::tab));
    OA_CHECK(probe.key(' '));
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    OA_CHECK(stop() == "S" && !run.control("key-editor.save").enabled);
    // Stop cannot change a chord it does not yet hold. Cancel comes first.
    OA_CHECK(probe.press("key-editor.card.settle"));
    OA_CHECK(!probe.control("key-editor.clash.another"));
    run.walk("key-editor.clash.cancel", "key-editor.clash.confirm");
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(stop() == "S" && !run.control("key-editor.save").enabled);
    OA_CHECK(probe.press("key-editor.card.settle"));
    OA_CHECK(run.marked("key-editor.clash.cancel"));
    OA_CHECK(probe.key(keys::down));
    OA_CHECK(run.marked("key-editor.clash.confirm"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(stop() == "S" && run.control("key-editor.detail.chord.2").text == "M");
    OA_CHECK(run.control("key-editor.save").enabled);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
}

/// Switching layouts asks about the unsaved copy on the menu and in battle.
void switching_layouts_with_edits() {
    for (bool battle : {false, true}) {
        Shell shell("oa-screens-keep-keys", {});
        app::Launch launch;
        launch.preferences_file = shell.profile;
        launch.user_folder = shell.files;
        Run run(shell);
        run.runtime.launch = &launch;
        run.runtime.preferences_file = shell.profile;
        if (battle)
            run.preview("f2menusingleplayer");
        const auto& probe = run.probe;
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(probe.press("settings.nav.controls"));
        OA_CHECK(probe.press("settings.key-layout.edit"));
        OA_CHECK(probe.press("key-editor.more"));
        OA_CHECK(probe.press("key-editor.layout.clone"));
        OA_CHECK(probe.press("key-editor.layout-ok"));
        OA_CHECK(probe.press("key-editor.more"));
        OA_CHECK(probe.press("key-editor.layout.oa-default"));
        run.walk("prompt.keep-them", "prompt.set-aside");
        OA_CHECK(probe.key(keys::left));
        OA_CHECK(run.marked("prompt.cancel"));
        OA_CHECK(probe.key(keys::enter));
        OA_CHECK(run.shows("oa_key-editor"));
        OA_CHECK(probe.key(keys::escape));
        OA_CHECK(run.marked("key-editor.leave.save"));
        OA_CHECK(probe.key(keys::down));
        OA_CHECK(probe.key(' '));
        OA_CHECK(run.shows("oa_settings"));
        OA_CHECK(!fs::exists(shell.files / "Keys" / "copy-of-oa-default"));
    }
}

/// Edit keys lists the commands Kingdoms has. Photo mode is one of them.
/// Watching belongs to the replay viewer, which this list does not offer.
void edit_keys_lists_kingdoms_commands() {
    Shell shell("oa-screens-key-list", {});
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    const auto& probe = run.probe;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));
    OA_CHECK(probe.press("settings.key-layout.edit"));
    OA_CHECK(run.shows("oa_key-editor"));
    OA_CHECK(probe.shows("Stop"));
    // The groups are in a drop-down at this size.
    OA_CHECK(probe.press("key-editor.category"));
    OA_CHECK(probe.shows("Orders"));
    OA_CHECK(probe.shows("Photo mode"));
    OA_CHECK(!probe.shows("Watching"));
}

/// Escape held for a second in the editor's capture offers Escape itself, and
/// the held key's repeats close nothing: not the capture, the editor or
/// Settings under it. A tap still cancels.
void a_held_escape_leaves_the_capture_open() {
    Shell shell("oa-screens-held-escape", {});
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    const auto& probe = run.probe;
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));
    OA_CHECK(probe.press("settings.key-layout.edit"));
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(probe.press("key-editor.detail.chord.1"));
    OA_CHECK(probe.control("key-editor.capture").has_value());

    app::MenuEvent escape{Kind::key, 0, 0, keys::escape};
    (void)probe.send(escape);
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    (void)run.screens.update();
    escape.repeat = true;
    for (int repeat = 0; repeat < 4; ++repeat) {
        (void)probe.send(escape);
        (void)run.screens.update();
    }
    OA_CHECK(run.shows("oa_key-editor"));
    OA_CHECK(probe.control("key-editor.capture").has_value());
    escape.repeat = false;
    escape.kind = Kind::key_up;
    (void)probe.send(escape);
    OA_CHECK(probe.control("key-editor.capture").has_value());

    // The next press is a tap of its own.
    OA_CHECK(probe.key(keys::escape));
    OA_CHECK(run.shows("oa_key-editor"));
    OA_CHECK(!probe.control("key-editor.capture").has_value());
}

/// A shell that uninstalls the packages of the player's folder, as the
/// program's does.
struct PackageShell : Shell {
    using Shell::Shell;

    game_switch::PackageActionResult act_on_package(
        library::Action action, const library::Library& model, const library::EntryId& entry
    ) override {
        auto stored = values();
        fs::path played;
        game_switch::PackageActionResult result;
        result.reload =
            oa::app::content::act_on_library_package(files, played, action, model, entry, &stored)
                .reload;
        prefs::save(profile, stored);
        return result;
    }
};

/// Installs the layout offered in the Library and Controls.
fs::path install_ridge_keys(const fs::path& files) {
    const auto folder = files / "Keys" / "ridge-keys";
    fs::create_directories(folder);
    std::ofstream(folder / "oakeys.yaml", std::ios::binary)
        << "oakeys: 1\nid: ridge-keys\nname: \"Ridge keys\"\nversion: \"1.0\"\n"
           "author: {name: \"Open Annihilation\"}\ndescription: \"Stop on N.\"\n"
           "tags: [mouse]\nbase: oa-default\nhelpers:\n  sticky-modifiers: true\n"
           "bindings:\n  order.stop: [\"N\"]\n";
    return folder;
}

/// A mod's choice follows the mod alone, including after Cancel and a restart.
void mod_controls(int width, int height) {
    Shell shell("oa-screens-mod-keys", {{"open-annihilation.content-updates", "never"}});
    install_ridge_keys(shell.files);
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    launch.mod_id = "ridge";
    const auto open = [&](Run& run) {
        run.runtime.launch = &launch;
        run.runtime.preferences_file = shell.profile;
        run.runtime.screen.width = width;
        run.runtime.screen.height = height;
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.controls"));
    };
    constexpr auto row = "settings.key-layout-for-mod";
    {
        Run run(shell);
        open(run);
        OA_CHECK(run.probe.choose(row, "ridge-keys"));
        OA_CHECK(run.probe.press("settings.ok"));
        OA_CHECK(shell.values()["open-annihilation.keys.layout.ridge"] == "ridge-keys");
        OA_CHECK(!shell.values().contains("open-annihilation.keys.layout"));
    }
    shell.read_profile();
    {
        Run run(shell);
        open(run);
        OA_CHECK(run.probe.shows("Ridge keys"));
        OA_CHECK(run.probe.choose(row, "same"));
        OA_CHECK(run.probe.key(keys::escape));
        OA_CHECK(shell.values()["open-annihilation.keys.layout.ridge"] == "ridge-keys");
    }
    launch.mod_id.clear();
    Run plain(shell);
    open(plain);
    OA_CHECK(!plain.probe.control(row) && !plain.probe.shows("Ridge keys"));
}

/// The Library's Use puts an installed layout in effect from the key layout
/// card, Undo takes it back, Edit keys opens the editor on it, and
/// uninstalling it plays OA default again.
void the_library_uses_a_layout() {
    PackageShell shell("oa-screens-use-keys", {});
    const auto folder = install_ridge_keys(shell.files);
    app::Launch launch;
    launch.preferences_file = shell.profile;
    launch.user_folder = shell.files;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    const auto& probe = run.probe;
    const std::string choice(oa::ui::key_bindings::layout_preference);
    const auto use = [&] {
        OA_CHECK(probe.press("settings.key-layout.change"));
        OA_CHECK(run.shows("oa_library"));
        OA_CHECK(probe.press("library.row.ridge-keys"));
        OA_CHECK(probe.press("library.action.use"));
        // What moves is worked out from the player's keys.
        OA_CHECK(probe.shows("Stop"));
        run.walk("prompt.cancel", "prompt.use");
        OA_CHECK(!shell.values().contains(choice));
        OA_CHECK(probe.key(keys::enter));
        OA_CHECK(!probe.control("prompt.use") && !shell.values().contains(choice));
        OA_CHECK(probe.press("library.action.use"));
        OA_CHECK(run.marked("prompt.cancel"));
        OA_CHECK(probe.key(keys::right));
        OA_CHECK(run.marked("prompt.use"));
        OA_CHECK(probe.key(' '));
        OA_CHECK(probe.shows("Using Ridge keys for every game."));
    };
    // Escape leaves the layout's page first, then the Library.
    const auto leave_library = [&] {
        for (int step = 0; step < 2 && run.shows("oa_library"); ++step)
            OA_CHECK(probe.key(keys::escape));
        return run.shows("oa_settings");
    };
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(probe.press("settings.nav.controls"));

    use();
    OA_CHECK(shell.values()[choice] == "ridge-keys");
    run.walk("prompt.ok", "prompt.undo");
    OA_CHECK(probe.key(keys::tab));
    OA_CHECK(probe.key(keys::enter)); // Undo
    OA_CHECK(!shell.values().contains(choice));
    OA_CHECK(!shell.read.current.sticky_modifiers);
    OA_CHECK(leave_library() && probe.shows("OA default"));

    use();
    OA_CHECK(probe.key(' ')); // OK
    OA_CHECK(shell.read.current.sticky_modifiers);
    OA_CHECK(probe.press("library.action.edit-keys"));
    OA_CHECK(run.shows("oa_key-editor"));
    OA_CHECK(probe.press("key-editor.row.order.stop"));
    OA_CHECK(probe.key(keys::enter));
    OA_CHECK(run.control("key-editor.detail.chord.1").text == "N");
    for (int step = 0; step < 2 && run.shows("oa_key-editor"); ++step)
        OA_CHECK(probe.key(keys::escape));
    OA_CHECK(run.shows("oa_library"));
    OA_CHECK(leave_library() && probe.shows("Ridge keys"));

    OA_CHECK(probe.press("settings.key-layout.change"));
    OA_CHECK(probe.press("library.row.ridge-keys"));
    OA_CHECK(probe.press("library.action.uninstall"));
    OA_CHECK(probe.key('q'));
    OA_CHECK(probe.key(keys::right));
    OA_CHECK(probe.key(' ')); // Uninstall
    OA_CHECK(!fs::exists(folder) && !shell.values().contains(choice));
    OA_CHECK(leave_library() && probe.shows("OA default"));
    // Cancel does not take the layout's helpers back.
    OA_CHECK(probe.press("settings.cancel"));
    OA_CHECK(shell.read.current.sticky_modifiers);
}

/// The key editor opens at Kingdoms' own keys from Games.
void games_asks_for_the_games_own_keys() {
    Shell shell("oa-screens-own-keys", {});
    settings::KingdomsPages pages;
    const auto shown = pages.build({}, shell.request, false);
    OA_CHECK(shown.size() == 2);
    const auto& games = shown[0];
    bool found = false;
    for (std::size_t at = 0; at < games.row_count; ++at) {
        const auto& row = games.rows[at];
        if (row.id != "keys")
            continue;
        found = true;
        OA_CHECK(row.label == "Kingdoms key bindings" && row.buttons[0] == "Change…");
        games.act(games.state, row.actions[0]);
    }
    OA_CHECK(found);
    OA_CHECK(pages.take_request() == settings::PageRequest::keys);
}

/// What the Library reads and does, for a menu with installed mods in the
/// player's folder and a shell that only counts what is asked of it.
struct Shelf : oa::test::QuietGameServices {
    fs::path files{oa::test::make_scratch_directory("oa-screens-shelf")};
    bool refuse{};
    int calls{};
    int restarts{};
    library::Action action{library::Action::play_now};

    Shelf() {
        install("ridge");
        request.playing = GameId::kingdoms;
        request.files = &files;
    }

    ~Shelf() override {
        std::error_code ignored;
        fs::remove_all(files, ignored);
    }

    /// Returns the manifest of a mod made for Kingdoms.
    static std::string manifest(const std::string& id, const std::string& version) {
        return "oamod: 1\nid: " + id + "\nname: " + id + "\nversion: \"" + version +
               "\"\ndescription: A mod.\n"
               "requires: {base: tak-30bb, catalogue: 1}\n"
               "supportedGames: [\"kingdoms\"]\n"
               "author: {name: unknown}\n"
               "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n";
    }

    /// Writes a mod made for Kingdoms into the player's Mods folder.
    void install(const std::string& id) const {
        fs::create_directories(files / "Mods" / id);
        std::ofstream(files / "Mods" / id / "oamod.yaml") << manifest(id, "1.0");
    }

    void restart(const fs::path& /*folder*/) override { ++restarts; }

    game_switch::PackageActionResult act_on_package(
        library::Action asked, const library::Library& /*model*/, const library::EntryId& /*entry*/
    ) override {
        ++calls;
        action = asked;
        game_switch::PackageActionResult result;
        if (refuse)
            result.problem = library::UninstallProblem::outside;
        else
            result.reload = true;
        return result;
    }
};

/// The Library's button counts the packages the player added, and counts
/// them again once the Library has read them again.
void the_library_button_counts_the_packages() {
    oa::test::QuietGameServices none;
    none.request.playing = GameId::kingdoms;
    Run bare(none);
    OA_CHECK(bare.probe.library_words() == "Library");
    Shelf shelf;
    Run run(shelf);
    OA_CHECK(run.probe.library_words().ends_with("1 package"));
    shelf.install("mod1");
    shelf.install("mod2");
    run.probe.click(544, 36);
    OA_CHECK(run.shows("oa_library"));
    OA_CHECK(run.probe.key(keys::escape));
    OA_CHECK(!run.screens.modal() && run.probe.library_words().ends_with("3 packages"));
}

/// Settings offers the mods the Library installed and those in Kingdoms' own
/// folder, read again each time it opens. Of two copies of one mod the row
/// is the one in play, or else the Library's.
void settings_lists_the_librarys_mods() {
    Shell shell("oa-screens-mods", {});
    const auto place = [](const fs::path& mods, const char* id, const char* name, bool kingdoms) {
        fs::create_directories(mods / id);
        std::ofstream(mods / id / "oamod.yaml")
            << "oamod: 1\nid: " << id << "\nname: " << name
            << "\nversion: \"1.0\"\ndescription: A mod.\nrequires: {base: "
            << (kingdoms ? "tak-30bb" : "ta-3.1c") << ", catalogue: 1}\nsupportedGames: ["
            << (kingdoms ? "kingdoms" : "totala")
            << "]\nauthor: {name: unknown}\n"
               "packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}\n";
    };
    const auto installed = shell.files / "Mods";
    const auto placed = shell.files / "Kingdoms" / "Mods";
    place(placed, "own", "Own Rules", true);
    prefs::save(
        shell.profile,
        {{std::string(oa::app::user_folder_preference), shell.files.generic_string()}}
    );
    app::Launch launch;
    launch.preferences_file = shell.profile;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.user_folder = shell.files / "Kingdoms";
    const auto offered = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.key(keys::escape));
        const auto names = run.screens.details.mods.names;
        return std::vector<std::string>(names.begin(), names.end());
    };
    using Names = std::vector<std::string>;
    OA_CHECK((offered() == Names{"No Mod", "Own Rules"}));
    place(installed, "ridge", "Ridge", true);
    place(installed, "arm", "Arm", false);
    OA_CHECK((offered() == Names{"No Mod", "Ridge", "Own Rules"}));
    place(placed, "ridge", "Ridge copy", true);
    OA_CHECK((offered() == Names{"No Mod", "Ridge", "Own Rules"}));
    run.runtime.mod_folder = (placed / "ridge").lexically_normal();
    OA_CHECK((offered() == Names{"No Mod", "Ridge copy", "Own Rules"}));
    // A run that keeps its files elsewhere still lists what Open Mods folder shows.
    run.runtime.user_folder = shell.folder / "elsewhere";
    place(run.runtime.user_folder / "Mods", "far", "Far Rules", true);
    OA_CHECK((offered() == Names{"No Mod", "Ridge copy", "Own Rules", "Far Rules"}));
}

/// Offer a pair of mutators. A request for a download fails so Retry can
/// ask again and Cancel can stop that second request before it answers.
///
/// @param server serves the list and receives download requests
/// @param files the player's folder
/// @param install_id whether the registry asks for an install ID: "none" or "required"
void offer_mutators(
    oa::netgame::http_fixture::Server& server,
    const fs::path& files,
    std::string_view install_id = "none"
) {
    OA_CHECK(server.start(nullptr));
    std::ofstream(files / "Registries.yaml")
        << "disabled: [coreprime]\nregistries:\n  - id: ridge\n    name: Ridge\n"
           "    url: "
        << server.url("/registry.yaml") << "\n    catalogue: " << server.url("/catalogue.json")
        << "\n    trusted-keys: []\n    downloads:\n      mode: tokens\n      api: "
        << server.url("/api/v1") << "\n      install-id: " << install_id
        << "\n    added: 2026-11-03\n    enabled: true\n";
    const auto package = [](std::string id, char digit, std::string extra) {
        const std::string hash(64, digit);
        return R"({"kind":"oamut","id":")" + id + R"(","name":")" + id +
               R"(","release":1,"version":"1.0","size":100,"supportedGames":["kingdoms"],)"
               R"("works_with":["*"],"layers":["units"],"sha256":")" +
               hash + R"(","file":"/v1/p/)" + hash + R"(.oamut",)" + extra + "}";
    };
    const std::string catalogue =
        R"({"catalogue":1,"registry":"ridge","sequence":1,"generated":"2026-11-01T00:00:00Z",)"
        R"("expires":"2099-01-01T00:00:00Z","keys":[],"packages":[)" +
        package("tower", '1', R"("homepage":"https://example.org/tower")") + "," +
        package("keep", '2', R"("requires":{"mutators":[{"id":"tower"}]})") + "]}";
    server.serve_bytes("/catalogue.json", {catalogue.begin(), catalogue.end()}, "application/json");
    server.handle("POST", "/api/v1/downloads", [](const auto&) {
        oa::netgame::http_fixture::Reply refused;
        refused.status = 403;
        return refused;
    });
}

/// One window the walk below opens, and what is done in it before the key.
struct WalkStep {
    const char* window{};
    std::vector<const char*> pressed{};
    std::vector<int32_t> typed{};
};

/// What a run shows: the screens, the controls and where the focus is.
std::string picture_of(const Run& run) {
    std::string made = run.screens.screen_line();
    std::vector<oa::app::AutomationControl> controls;
    run.screens.list_controls(controls);
    for (const auto& one : controls)
        made += '\n' + one.name + '|' + one.text + '|' + std::to_string(one.x) + ',' +
                std::to_string(one.y) + (one.focused ? "|focused" : "") +
                (one.focus_shown ? "|ring" : "") + (one.checked ? "|checked" : "");
    for (const auto& item : run.probe.list().items)
        made += '\n' + (item.lines.empty() ? std::string() : item.lines.front()) + '@' +
                std::to_string(item.rect.x) + ',' + std::to_string(item.rect.y);
    return made;
}

/// Every command the key editor offers for the engine's own windows changes
/// one of them on a new key. J with no command changes none, so a command
/// nothing answers fails here.
void the_windows_answer_every_offered_command() {
    OA_CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    namespace editor = oa::ui::key_editor;
    editor::EditorInputs inputs;
    inputs.action_use = [](void*, std::string_view id, oa::ui::key_bindings::PointerScheme) {
        return app::action_use({}, id);
    };
    const editor::Editor stock(inputs);
    const std::vector<WalkStep> steps{
        {"settings", {}, {keys::down}},
        {"settings", {}, {keys::tab}},
        {"settings", {"settings.nav.controls"}, {keys::tab, keys::tab, keys::end}},
        {"library", {}, {}},
        {"registry", {}, {}},
        {"library", {}, {keys::tab, keys::tab}},
        {"library", {"library.tab.mods"}, {keys::down}},
        {"editor", {}, {}},
        {"editor", {}, {keys::end}},
        {"editor", {"key-editor.search"}, {}},
        {"editor", {"key-editor.row.order.stop"}, {}},
    };
    // Whether J changes what one step shows, with J given to a command or to none.
    const auto changes = [&](const std::string& id, const WalkStep& step) {
        Shell shell("oa-screens-walk", {{"open-annihilation.kingdoms.developer-mode", "1"}});
        const auto folder = shell.files / "Keys" / "walk";
        fs::create_directories(folder);
        std::ofstream(folder / "oakeys.yaml", std::ios::binary)
            << "oakeys: 1\nid: walk\nname: \"Walk\"\nversion: \"1.0\"\n"
               "author: {name: \"Open Annihilation\"}\ndescription: \"One key moved.\"\n"
               "tags: [mouse]\nbase: oa-default\nbindings:\n  "
            << (id.empty() ? "order.stop" : id) << ": ["
            << (id == "ui.screen-cancel" ? "\"Escape\", " : "") << (id.empty() ? "\"K\"" : "\"J\"")
            << "]\n";
        auto values = shell.values();
        values[std::string(oa::ui::key_bindings::layout_preference)] = "walk";
        prefs::save(shell.profile, values);
        shell.read_profile();
        app::Launch launch;
        launch.preferences_file = shell.profile;
        launch.user_folder = shell.files;
        Run run(shell);
        run.runtime.launch = &launch;
        run.runtime.preferences_file = shell.profile;
        const std::string_view window = step.window;
        oa::netgame::http_fixture::Server server;
        if (window == "registry") {
            offer_mutators(server, shell.files);
            launch.headless = true;
            launch.data_folder = shell.folder / "data";
            run.runtime.user_folder = shell.files / "Kingdoms";
        }
        if (window == "library" || window == "registry") {
            OA_CHECK(run.probe.key(keys::tab) && run.probe.key(keys::enter));
            OA_CHECK(run.shows("oa_library"));
        } else {
            OA_CHECK(run.screens.open_settings());
            if (window == "editor") {
                OA_CHECK(run.probe.press("settings.nav.controls"));
                OA_CHECK(run.probe.press("settings.key-layout.edit"));
            }
        }
        for (const char* control : step.pressed)
            OA_CHECK(run.probe.press(control));
        for (const int32_t key : step.typed)
            (void)run.probe.key(key);
        OA_CHECK(SDL_SetClipboardText("stop"));
        (void)run.screens.update();
        const auto before = picture_of(run);
        (void)run.probe.key('j');
        (void)run.screens.update();
        // The window switches to the full screen before a menu sees the key.
        oa::ui::key_bindings::InputEvent pressed;
        pressed.kind = oa::ui::key_bindings::InputKind::key;
        pressed.key_code = 'j';
        pressed.down = true;
        return picture_of(run) != before || run.screens.switches_full_screen(pressed);
    };
    for (const auto& step : steps)
        OA_CHECK(!changes({}, step));
    std::size_t pressed = 0;
    for (const auto& row : stock.rows("all", editor::Filter::all, "")) {
        // The keys overlay and the battle HUD focus act over a battle, and the
        // focus is not drawn, so neither changes a menu picture.
        if (row.read_only || !row.id.starts_with("ui.") || row.id == "ui.keys-overlay" ||
            row.id == "ui.hud-focus")
            continue;
        const bool answered =
            std::ranges::any_of(steps, [&](const auto& step) { return changes(row.id, step); });
        if (!answered)
            std::fprintf(stderr, "No window answers %s\n", row.id.c_str());
        OA_CHECK(answered);
        ++pressed;
    }
    OA_CHECK(pressed > 12);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/// Models an attended start in the windowless host while it stands.
struct Attended {
    /// Takes a variable out of the environment and returns what it held.
    static std::string take(const char* key) {
        const char* old = SDL_getenv_unsafe(key);
        const std::string value = old ? old : "";
        oa::test::set_environment(key, nullptr);
        return value;
    }

    std::string ci{take("CI")};
    std::string driver{take("SDL_VIDEO_DRIVER")};

    Attended() = default;
    Attended(const Attended&) = delete;
    Attended& operator=(const Attended&) = delete;

    ~Attended() {
        oa::test::set_environment("SDL_VIDEO_DRIVER", driver.c_str());
        oa::test::set_environment("CI", ci.c_str());
    }
};

/// Only Automatically asks for the catalogue before the Library opens.
void startup_catalogue(int width, int height) {
    namespace fixture = oa::netgame::http_fixture;
    fixture::Server server;
    Shell shell(
        "oa-screens-startup",
        {{"open-annihilation.kingdoms.developer-mode", "1"},
         {"open-annihilation.content-updates", "never"}}
    );
    offer_mutators(server, shell.files);
    {
        Run run(shell);
        run.runtime.screen.width = width;
        run.runtime.screen.height = height;
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.downloads"));
        OA_CHECK(run.probe.choose("settings.content-updates", "automatically"));
        OA_CHECK(run.probe.press("settings.nav.accessibility"));
        OA_CHECK(run.probe.press("settings.always-show-focus"));
        OA_CHECK(run.probe.press("settings.ok"));
    }
    shell.read_profile();
    OA_CHECK(shell.values()["open-annihilation.content-updates"] == "automatically");
    app::Launch launch;
    launch.data_folder = shell.folder / "data";
    launch.preferences_file = shell.profile;
    // The only registry is local.
    const Attended attended;
    {
        Run run(shell);
        run.runtime.screen.width = width;
        run.runtime.screen.height = height;
        run.runtime.launch = &launch;
        run.runtime.preferences_file = shell.profile;
        run.screens.open_menu("mainmenu1");
        OA_CHECK(run.probe.layer().family_ring_shown());
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (server.requests().empty() && std::chrono::steady_clock::now() < until) {
            (void)run.screens.update();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        OA_CHECK(
            std::ranges::count(
                server.requests(), "/catalogue.json", &fixture::LoggedRequest::target
            ) == 1
        );
    }
}

/// What OK leaves Check for content updates at holds at once, in the session
/// that opening Settings started: the Library then opens without a request
/// after Never, and with one after Automatically. Check now always asks.
void the_check_for_content_holds_from_ok() {
    namespace fixture = oa::netgame::http_fixture;
    using namespace std::chrono_literals;
    for (const bool never : {true, false}) {
        fixture::Server server;
        // Neither choice asks as the session starts, so the list stays due.
        Shell shell(
            "oa-screens-content-check",
            {{"open-annihilation.kingdoms.developer-mode", "1"},
             {"open-annihilation.content-updates", never ? "library" : "never"}}
        );
        offer_mutators(server, shell.files);
        app::Launch launch;
        launch.data_folder = shell.folder / "data";
        launch.preferences_file = shell.profile;
        const Attended attended;
        Run run(shell);
        run.runtime.launch = &launch;
        run.runtime.preferences_file = shell.profile;
        const auto lists = [&] {
            return std::ranges::count(
                server.requests(), "/catalogue.json", &fixture::LoggedRequest::target
            );
        };
        const auto wait = [&](std::chrono::milliseconds most, std::ptrdiff_t wanted) {
            const auto until = std::chrono::steady_clock::now() + most;
            while (lists() < wanted && std::chrono::steady_clock::now() < until) {
                (void)run.screens.update();
                std::this_thread::sleep_for(1ms);
            }
        };
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.downloads"));
        OA_CHECK(run.probe.choose("settings.content-updates", never ? "never" : "automatically"));
        wait(300ms, 1);
        OA_CHECK(server.requests().empty());
        OA_CHECK(run.probe.press("settings.ok"));
        OA_CHECK(!run.screens.modal());
        run.probe.click(544, 36);
        OA_CHECK(run.shows("oa_library"));
        if (never) {
            wait(500ms, 1);
            OA_CHECK(server.requests().empty());
            OA_CHECK(run.probe.press("library.refresh"));
        }
        wait(5s, 1);
        OA_CHECK(lists() == 1);
    }
}

/// An install ID that was switched off goes with no request for the rest of
/// the run, though the settings file could not be written and still has it.
/// The player is told so. Switched on again, the registry gets a new ID.
void a_switched_off_install_id_stays_off() {
    using library::Action;
    namespace fixture = oa::netgame::http_fixture;
    const std::string id = "7f3a90d2-1b2c-4d5e-8f90-a1b2c3d4c91e";
    const std::string key = "open-annihilation.install-id.ridge";
    fixture::Server server;
    Shell shell(
        "oa-screens-install-id", {{key, id}, {"open-annihilation.kingdoms.developer-mode", "1"}}
    );
    offer_mutators(server, shell.files, "required");
    app::Launch launch;
    launch.headless = true;
    launch.data_folder = shell.folder / "data";
    launch.preferences_file = shell.profile;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    auto& host =
        *static_cast<oa::ui::oa_layer::LibraryHost*>(run.probe.layer().engine().library_host);
    const library::EntryId tower{"ridge", library::Kind::mutator, "tower"};
    const library::EntryId keep{"ridge", library::Kind::mutator, "keep"};
    const auto send = [&](Action action, const library::EntryId& entry = {}) {
        library::ScreenResult result{.action = action, .entry = entry};
        host.perform(host.context, host, &result);
        (void)run.screens.update();
    };
    // The bodies of the requests for a download since the last call.
    const auto asked = [&] {
        std::vector<std::string> bodies;
        for (const auto& request : server.requests())
            if (request.target == "/api/v1/downloads")
                bodies.emplace_back(request.body.begin(), request.body.end());
        server.clear_log();
        return bodies;
    };
    // The same, once the one request the caller expects has come. A download
    // asks from a thread of its own.
    const auto asked_once = [&] {
        oa::test::wait_for_end([&] {
            (void)run.screens.update();
            return std::ranges::any_of(server.requests(), [](const auto& request) {
                return request.target == "/api/v1/downloads";
            });
        });
        const auto bodies = asked();
        OA_CHECK(bodies.size() == 1);
        return bodies.empty() ? std::string{} : bodies.front();
    };
    const auto press_switch = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.downloads"));
        OA_CHECK(run.probe.press("settings.install-id.ridge"));
        press_with_saves_refused([&] { return run.probe.press("settings.ok"); });
        OA_CHECK(run.probe.shows("Settings were not saved."));
        OA_CHECK(run.probe.key(keys::enter));
        OA_CHECK(!run.screens.modal());
        run.probe.click(544, 36);
        OA_CHECK(run.shows("oa_library"));
    };
    run.probe.click(544, 36);
    send(Action::check_now);
    send(Action::get, tower);
    OA_CHECK(asked_once().find(id) != std::string::npos);
    OA_CHECK(run.probe.key(keys::escape));
    refuse_saves(shell);

    press_switch();
    std::ifstream file(shell.profile);
    const std::string stored{std::istreambuf_iterator<char>(file), {}};
    OA_CHECK(stored.find(id) != std::string::npos);
    send(Action::retry, tower);
    OA_CHECK(asked().empty());
    send(Action::get, keep);
    OA_CHECK(run.probe.shows("Couldn't download"));
    OA_CHECK(run.probe.key(keys::enter));
    OA_CHECK(asked().empty());
    // Every other part of the program that reads the file finds it off.
    OA_CHECK(shell.values().at(key) == "off");
    OA_CHECK(run.probe.key(keys::escape));

    press_switch();
    send(Action::get, keep);
    const auto after = asked_once();
    OA_CHECK(after.find(id) == std::string::npos);
    const auto made = shell.values()[key];
    OA_CHECK(made.size() == id.size() && after.find(made) != std::string::npos);
}

/// Work each action with the package or recording that offers it. The two
/// native checks named below exercise installs and Watch in the running game.
void the_library_actions() {
    namespace layer = oa::ui::oa_layer;
    using library::Action;
    namespace fixture = oa::netgame::http_fixture;
    const std::string recording(oa::app::replays_record_preference);
    fixture::Server server;
    SpokenShell shell(
        "oa-screens-actions",
        {{recording, "off"}, {"open-annihilation.kingdoms.developer-mode", "1"}}
    );
    const auto folder = shell.files / "Brains" / "steady";
    fs::create_directories(folder);
    std::ofstream(folder / "oabrain.yaml")
        << "oabrain: 1\nid: steady\nname: Steady\nversion: \"1.0\"\nauthor: {name: Ada}\n"
           "description: A brain.\ntags: [classic]\nworks-with: [tak-30bb]\n"
           "levels:\n  - id: steady\n    name: Steady\n    difficulty: easy\nentry: brain.lua\n";
    std::ofstream(folder / "brain.lua") << "return {}\n";
    const auto mutator = shell.files / "Mutators" / "range";
    fs::create_directories(mutator);
    std::ofstream(mutator / "oamut.yaml")
        << "oamut: 1\nid: range\nname: Range\nversion: \"1.0\"\nauthor: {name: Ada}\n"
           "tags: [gameplay]\nworks-with: [tak-30bb]\nlayers: [units]\n";
    std::ofstream(mutator / "mutator.lua") << "function mutate(ctx) return {} end\n";
    // The mod has a prior release on disk and needs an expansion that is absent.
    const auto mod = shell.files / "Mods" / "ridge";
    fs::create_directories(mod / ".backup");
    for (const auto& where : {mod, mod / ".backup"})
        std::ofstream(where / "oamod.yaml")
            << "oamod: 1\nid: ridge\nname: Ridge\nversion: \"" << (where == mod ? "2.0" : "1.0")
            << "\"\ndescription: A mod.\nrequires: {base: tak-30bb, catalogue: 1}\n"
               "supportedGames: [kingdoms]\nrequiredExpansions: [iron-plague]\n"
               "author: {name: Ada}\npackaging: {revision: 1, date: 2026-10-04, packager: Ada}\n";
    offer_mutators(server, shell.files);
    app::Launch launch;
    launch.headless = true;
    launch.data_folder = shell.folder / "data";
    launch.preferences_file = shell.profile;
    Run run(shell);
    run.runtime.launch = &launch;
    run.runtime.preferences_file = shell.profile;
    run.runtime.user_folder = shell.files / "Kingdoms";
    run.probe.click(544, 36);
    auto& host = *static_cast<layer::LibraryHost*>(run.probe.layer().engine().library_host);
    auto& model = host.model;
    const library::EntryId brain{{}, library::Kind::brain, "steady"};
    const library::EntryId tower{"ridge", library::Kind::mutator, "tower"};
    const library::EntryId keep{"ridge", library::Kind::mutator, "keep"};
    const library::EntryId ridge{{}, library::Kind::mod, "ridge"};
    const library::EntryId range{{}, library::Kind::mutator, "range"};
    const auto* walker = library::find_entry(model, brain);
    OA_CHECK(walker && walker->installed && walker->installed->brain);
    const auto* longer = library::find_entry(model, range);
    OA_CHECK(longer && longer->installed && longer->installed->mutator);
    const auto* rules = library::find_entry(model, ridge);
    OA_CHECK(
        rules && rules->installed && rules->installed->version == "2.0" &&
        rules->installed->required_expansions == std::vector<std::string>{"iron-plague"} &&
        library::content_lines(model, *rules).blocks_play
    );
    const auto backup = oa::app::package_install::oamod::read_backup(mod);
    OA_CHECK(backup && backup->id == "ridge" && backup->version == "1.0");
    const auto replay_folder = run.runtime.user_folder / "Recordings" / "default";
    fs::create_directories(replay_folder);
    const std::string replay = "default/game.tkd";
    std::ofstream(replay_folder / "game.tkd") << "not a demo";
    const auto offered = [&](const library::EntryId& id, Action action) {
        const auto* found = library::find_entry(model, id);
        return found &&
               std::ranges::any_of(library::entry_actions(model, *found), [&](const auto& button) {
                   return button.action == action && button.enabled;
               });
    };
    const auto send = [&](library::ScreenResult result) {
        return host.perform(host.context, host, &result);
    };
    const auto requests = [&](std::string_view path) {
        return std::ranges::count(server.requests(), path, &fixture::LoggedRequest::target);
    };
    // Ask for the list before exercising any package actions. Only a press
    // can cause a request in an unattended game.
    OA_CHECK(requests("/catalogue.json") == 0);
    send({.action = Action::check_now});
    (void)run.screens.update();
    OA_CHECK(requests("/catalogue.json") == 1);
    OA_CHECK(offered(tower, Action::get));
    OA_CHECK(offered(keep, Action::get_with));
    send({.action = Action::get_with, .entry = keep});
    OA_CHECK(run.probe.control("prompt.get-both"));
    OA_CHECK(run.probe.key(keys::escape));
    OA_CHECK(requests("/api/v1/downloads") == 0);
    send({.action = Action::get, .entry = tower});
    (void)run.screens.update();
    OA_CHECK(requests("/api/v1/downloads") == 1);
    OA_CHECK(offered(tower, Action::retry));
    fixture::Reply delayed;
    delayed.status = 403;
    delayed.head_delay_ms = 10000;
    server.override_next("/api/v1/downloads", delayed);
    send({.action = Action::retry, .entry = tower});
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (requests("/api/v1/downloads") < 2 && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    OA_CHECK(requests("/api/v1/downloads") == 2);
    host.rebuild(host.context, host);
    OA_CHECK(offered(tower, Action::cancel));
    send({.action = Action::cancel, .entry = tower});
    (void)run.screens.update();
    OA_CHECK(model.inputs.queue.empty() && offered(tower, Action::get));

    // Accept the same question. Both attempts reach the registry, the
    // prerequisite first, even though the server refuses each download.
    server.clear_log();
    send({.action = Action::get_with, .entry = keep});
    OA_CHECK(run.probe.press("prompt.get-both"));
    (void)run.screens.update();
    OA_CHECK(requests("/api/v1/downloads") == 2);
    OA_CHECK(
        model.inputs.queue.size() == 2 && model.inputs.queue.front().key == tower.key &&
        model.inputs.queue.back().key == keep.key
    );
    const auto hidden = [&](Action action) {
        for (const auto& entry : model.entries)
            for (const auto& button : library::entry_actions(model, entry))
                OA_CHECK(button.action != action);
    };
    for (int index = 0; index <= static_cast<int>(Action::open_brain_lab); ++index) {
        const auto action = static_cast<Action>(index);
        const auto& inputs = model.inputs;
        switch (action) {
        case Action::roll_back:
        case Action::turn_on:
            hidden(action);
            break;
        case Action::open_brain_lab:
            OA_CHECK(offered(brain, action));
            OA_CHECK(!offered(range, action));
            break;
        case Action::change_base_game:
        case Action::copy_base_game:
        case Action::add_expansion:
        case Action::ask_expansion_off:
            OA_CHECK(inputs.content.fixed && library::active_content(model).change_offered);
            break;
        case Action::check_with_mod:
            OA_CHECK(offered(brain, action));
            OA_CHECK(offered(range, action));
            OA_CHECK(!offered(library::built_in_brain_id(), action));
            OA_CHECK(!offered(tower, action));
            break;
        case Action::watch_from: {
            library::ReplayRow row;
            row.replay.path = replay;
            row.replay.watched_tick = 12;
            model.inputs.replays.rows = {row};
            library::land_on_replay(model, row.replay.path);
            const auto buttons = library::replay_buttons(model);
            for (const Action wanted : {Action::watch_from, Action::export_replays})
                OA_CHECK(std::ranges::any_of(buttons, [&](const auto& button) {
                    return button.action == wanted && button.enabled;
                }));
            break;
        }
        case Action::export_replays:
        case Action::choose_export_folder:
        case Action::run_export:
        case Action::show_export_folder:
        case Action::export_browse_up:
        case Action::export_browse_open:
        case Action::export_browse_use:
            // The form's own buttons are no buttons of the page.
            OA_CHECK(inputs.replays.export_offered && !model.export_dialog.open);
            if (action == Action::export_replays)
                break;
            for (const auto& button : library::replay_buttons(model))
                OA_CHECK(button.action != action);
            break;
        case Action::download_replay:
        case Action::browse_core_prime:
        case Action::sign_in:
        case Action::submit_sign_in:
        case Action::sign_out:
        case Action::share_replay:
        case Action::submit_share:
        case Action::open_shared_replay:
        case Action::cancel_sign_in:
        case Action::cancel_share:
            OA_CHECK(!inputs.replays.core_prime_offered && !inputs.replays.core_sign_in_offered);
            break;
        case Action::close:
            OA_CHECK(send({.action = action}) == layer::LayerAnswer::close);
            break;
        case Action::use_by_default:
            OA_CHECK(send({.action = action, .entry = brain}) == layer::LayerAnswer::redraw);
            OA_CHECK(shell.values()[std::string(stored::brain_default)] == "steady");
            OA_CHECK(model.inputs.default_brain == "steady");
            OA_CHECK(
                send({.action = action, .entry = library::built_in_brain_id()}) ==
                layer::LayerAnswer::redraw
            );
            OA_CHECK(!shell.values().contains(std::string(stored::brain_default)));
            break;
        case Action::settings:
            OA_CHECK(send({.action = action}) == layer::LayerAnswer::redraw);
            OA_CHECK(run.shows("oa_settings"));
            OA_CHECK(run.probe.key(keys::escape));
            break;
        case Action::use_now:
            for (const auto* tag : {"de", "en"}) {
                const auto id = library::built_in_language_id(tag);
                OA_CHECK(library::find_entry(model, id));
                OA_CHECK(send({.action = action, .entry = id}) == layer::LayerAnswer::redraw);
                OA_CHECK(shell.values()[std::string(stored::language)] == tag);
                OA_CHECK(model.inputs.language.tag == tag);
            }
            break;
        case Action::open_folder:
            OA_CHECK(send({.action = action, .entry = brain}) == layer::LayerAnswer::redraw);
            OA_CHECK(run.opened == std::vector<fs::path>{folder});
            break;
        case Action::add_registry:
            OA_CHECK(send({.action = action}) == layer::LayerAnswer::redraw);
            OA_CHECK(run.probe.control("add-registry.url"));
            OA_CHECK(run.probe.key(keys::escape));
            break;
        case Action::homepage: {
            OA_CHECK(offered(tower, action));
            std::string opened;
            const auto previous = oa::app::installed_web_address_opener();
            oa::app::install_web_address_opener({&opened, [](void* context, const char* page) {
                                                     *static_cast<std::string*>(context) = page;
                                                     return true;
                                                 }});
            send({.action = action, .entry = tower});
            oa::app::install_web_address_opener(previous);
            OA_CHECK(opened == "https://example.org/tower");
            break;
        }
        case Action::add_mirror:
            send({.action = action, .registry = "ridge"});
            OA_CHECK(run.probe.control("add-registry.name"));
            OA_CHECK(run.probe.key(keys::escape));
            break;
        case Action::refresh_registry:
            send({.action = action, .registry = "ridge"});
            (void)run.screens.update();
            OA_CHECK(requests("/catalogue.json") == 1);
            break;
        case Action::remove_registry:
        case Action::set_registry:
            // Done together below, after the last refresh.
            break;
        case Action::open_replay_folder:
            send({.action = action, .replay = replay});
            OA_CHECK(run.opened.size() == 2 && run.opened.back() == replay_folder);
            break;
        case Action::turn_on_recording:
            OA_CHECK(shell.values()[recording] == "off");
            send({.action = action});
            OA_CHECK(shell.values()[recording] == "on" && inputs.replays.recording_on);
            break;
        case Action::delete_replays:
            send({.action = action, .replays = {replay}});
            OA_CHECK(run.probe.control("prompt.delete"));
            OA_CHECK(run.probe.key(keys::escape));
            OA_CHECK(fs::exists(replay_folder / "game.tkd"));
            break;
        case Action::get:
        case Action::check_now:
        case Action::get_with:
        case Action::cancel:
        case Action::retry:
            // The loopback registry above saw each request in order.
            break;
        case Action::update:
        case Action::update_all:
            // native-kingdoms-library-registry checks each installed version.
            break;
        case Action::details:
        case Action::back:
        case Action::play_now:
        case Action::switch_off:
            // the_library_plays_a_package opens the card both ways and checks the shell calls.
            break;
        case Action::uninstall:
            // uninstall_asks_first checks the request and the refusal.
            break;
        case Action::use_layout:
        case Action::edit_keys:
            // the_library_uses_a_layout checks the choice and opens the editor.
            break;
        case Action::watch_replay:
        case Action::keep_replays:
        case Action::open_replay_file:
            // native-kingdoms-recordings imports, keeps and watches real files.
            break;
        }
    }
    const auto registry = [&] {
        return std::ranges::find(model.inputs.registries, "ridge", &library::Registry::id);
    };
    OA_CHECK(registry() != model.inputs.registries.end() && registry()->on);
    send({.action = Action::set_registry, .registry = "ridge", .registry_on = false});
    OA_CHECK(registry() != model.inputs.registries.end() && !registry()->on);
    send({.action = Action::remove_registry, .registry = "ridge"});
    OA_CHECK(registry() == model.inputs.registries.end());
}

/// Play now and Switch off ask the shell and read the packages again, and the
/// mod they leave in use is the one marked playing.
void the_library_plays_a_package() {
    Shelf shelf;
    Run run(shelf);
    run.runtime.folder = shelf.files;
    run.probe.click(544, 36);
    OA_CHECK(run.probe.press("library.tab.mods"));
    OA_CHECK(run.probe.press("library.row.ridge"));
    OA_CHECK(run.probe.press("library.back"));
    OA_CHECK(run.probe.control("library.row.ridge"));
    OA_CHECK(!run.probe.control("library.action.play-now"));
    OA_CHECK(run.probe.press("library.details"));
    OA_CHECK(run.probe.control("library.back"));
    OA_CHECK(!run.probe.control("library.action.switch-off"));
    OA_CHECK(run.probe.press("library.action.play-now"));
    OA_CHECK(shelf.calls == 1 && shelf.action == library::Action::play_now);
    OA_CHECK(!run.probe.control("library.action.play-now"));
    OA_CHECK(run.probe.press("library.action.switch-off"));
    OA_CHECK(shelf.calls == 1 && run.probe.control("prompt.switch"));
    OA_CHECK(run.probe.press("prompt.cancel"));
    OA_CHECK(shelf.calls == 1 && run.probe.press("library.action.switch-off"));
    OA_CHECK(run.probe.press("prompt.switch"));
    OA_CHECK(shelf.calls == 2 && shelf.action == library::Action::switch_off);
    (void)run.screens.update();
    OA_CHECK(run.probe.control("library.action.play-now").has_value());
}

/// Where the choice is stored, Play now and a confirmed Switch off reload the
/// game, and a mod the game cannot play changes nothing.
void a_change_of_mod_reloads_the_game() {
    Shelf shelf;
    const fs::path profile = shelf.files / "preferences.conf";
    prefs::save(profile, {});
    shelf.request.profile = &profile;
    const auto open = [](Run& run) {
        run.probe.click(544, 36);
        OA_CHECK(run.probe.press("library.tab.mods"));
        OA_CHECK(run.probe.press("library.row.ridge"));
    };
    {
        // A copied install of another mod carries no mod folder.
        Run refused(shelf);
        refused.runtime.folder = shelf.files / "Mods" / "ridge";
        open(refused);
        OA_CHECK(refused.probe.press("library.action.play-now"));
        OA_CHECK(refused.probe.control("prompt.ok").has_value());
        OA_CHECK(shelf.calls == 0 && shelf.restarts == 0 && !refused.screens.switching());
    }
    {
        Run run(shelf);
        run.runtime.folder = shelf.files;
        open(run);
        OA_CHECK(run.probe.press("library.action.play-now"));
        OA_CHECK(shelf.calls == 1 && shelf.restarts == 1 && run.screens.switching());
    }
    {
        // Each run here starts at the menu, not where the last one left the Library.
        shelf.library_return.reset();
        Run run(shelf);
        run.runtime.folder = shelf.files;
        run.runtime.mod_folder = shelf.files / "Mods" / "ridge";
        open(run);
        OA_CHECK(run.probe.press("library.action.switch-off"));
        OA_CHECK(run.probe.press("prompt.cancel"));
        OA_CHECK(shelf.restarts == 1 && !run.screens.switching());
        OA_CHECK(run.probe.press("library.action.switch-off"));
        OA_CHECK(run.probe.press("prompt.switch"));
        OA_CHECK(shelf.calls == 2 && shelf.action == library::Action::switch_off);
        OA_CHECK(shelf.restarts == 2 && run.screens.switching());
    }
    {
        // --mod-dir would bring the same mod back, so Switch off is greyed.
        app::Launch launch;
        launch.mod_from_command_line = true;
        shelf.library_return.reset();
        Run run(shelf);
        run.runtime.launch = &launch;
        run.runtime.folder = shelf.files;
        run.runtime.mod_folder = shelf.files / "Mods" / "ridge";
        open(run);
        const auto button = run.probe.control("library.action.switch-off");
        OA_CHECK(button && !button->enabled);
        (void)run.probe.press("library.action.switch-off");
        OA_CHECK(!run.probe.control("prompt.switch"));
        OA_CHECK(shelf.calls == 2 && shelf.restarts == 2 && !run.screens.switching());
    }
}

/// A battle's Library locks Games and keeps Replays open under an import notice.
void a_battles_library() {
    Shell shell("oa-screens-match-library", {});
    Run run(shell);
    run.preview("f2menusingleplayer");
    OA_CHECK(run.screens.open_settings());
    // During a battle Settings itself does not lead there. The Library
    // button on Games does.
    OA_CHECK(run.probe.press("settings.nav.language"));
    OA_CHECK(!run.probe.control("settings.more-in-library"));
    OA_CHECK(run.probe.press("settings.nav.games"));
    OA_CHECK(run.probe.press("settings.games.library.open"));
    OA_CHECK(run.shows("oa_library"));
    OA_CHECK(run.screens.screen_line() == "oa_library Switch games from the main menu.");
    OA_CHECK(run.probe.press("library.tab.games"));
    OA_CHECK(run.probe.shows("Switch games from the main menu."));

    OA_CHECK(run.probe.press("library.tab.replays"));
    OA_CHECK(run.checked("library.tab.replays"));
    auto& layer = run.probe.layer();
    const auto sounds = layer.sounds_played();
    layer.show_replay_notice("Added abnar's terrace to Replays");
    OA_CHECK(layer.sounds_played() == sounds + 1);
    const auto notice = run.probe.place().shown;
    OA_CHECK(notice.width > 0 && notice.height > 0);
    OA_CHECK(run.probe.shows("Added abnar's terrace to Replays"));
    OA_CHECK(run.probe.key(keys::escape));
    OA_CHECK(layer.sounds_played() == sounds + 2);
    OA_CHECK(layer.find("replay-import") == nullptr);
    OA_CHECK(run.shows("oa_library") && run.checked("library.tab.replays"));
}

/// Uninstall asks first, and Cancel leaves the package in place. A mod being
/// played shows a notice, and confirming that notice does not uninstall it.
/// A removal that moves nothing says why. The shell acts only after Uninstall.
void uninstall_asks_first() {
    const auto open = [](const Run& run) {
        run.probe.click(544, 36);
        OA_CHECK(run.probe.press("library.tab.mods"));
        OA_CHECK(run.probe.press("library.row.ridge"));
        OA_CHECK(run.probe.press("library.action.uninstall"));
    };
    const auto button = [](const Run& run, std::string_view word) {
        const auto drawn = run.probe.list();
        return std::ranges::any_of(drawn.controls, [word](const auto& control) {
            return control.name.ends_with(word);
        });
    };
    Shelf playing;
    {
        Run run(playing);
        run.runtime.mod_folder = playing.files / "Mods" / "ridge";
        open(run);
        OA_CHECK(run.probe.shows("Switch it off first"));
        OA_CHECK(button(run, ".ok") && !button(run, ".uninstall"));
        OA_CHECK(run.probe.key(' '));
        OA_CHECK(playing.calls == 0 && button(run, "library.action.uninstall"));
    }
    Shelf idle;
    idle.refuse = true;
    {
        Run run(idle);
        open(run);
        OA_CHECK(idle.calls == 0 && button(run, ".uninstall"));
        OA_CHECK(run.probe.shows("Its folder, Mods/ridge,"));
        run.walk("prompt.cancel", "prompt.uninstall");
        OA_CHECK(idle.calls == 0);
        OA_CHECK(run.probe.key(keys::down));
        OA_CHECK(run.probe.key(keys::enter));
        OA_CHECK(idle.calls == 1 && idle.action == library::Action::uninstall);
        OA_CHECK(run.probe.shows("was not uninstalled") && button(run, ".ok"));
        run.walk("prompt.ok", "prompt.ok");
        OA_CHECK(run.probe.key(' '));
        OA_CHECK(idle.calls == 1 && button(run, "library.action.uninstall"));
    }
    Shelf cancelled;
    {
        Run run(cancelled);
        open(run);
        OA_CHECK(run.marked("prompt.cancel"));
        OA_CHECK(run.probe.key(' '));
        OA_CHECK(cancelled.calls == 0 && button(run, "library.action.uninstall"));
    }
}

/// A room can clear its list without clearing the launch's. Both the launch
/// and an active choice follow an update, even when one option disappears.
void mutators_after_an_update(bool change_room) {
    namespace install = oa::app::package_install;
    namespace mut = oa::data::mutators;
    namespace zip = oa::formats::zip;
    Shell shell("oa-screens-mutators", {});
    std::ofstream(shell.files / "Registries.yaml") << "disabled: [coreprime]\n";
    app::Launch launch;
    launch.headless = true;
    launch.data_folder = shell.folder / "data";
    Run run(shell);
    auto& runtime = run.runtime;
    runtime.launch = &launch;
    runtime.mutators_folder = shell.files / "Mutators";
    run.probe.click(544, 36);
    const auto deliver = [&](int release) {
        std::string manifest =
            "oamut: 1\nid: range\nname: Range\nversion: \"" + std::to_string(release) +
            ".0\"\nauthor: {name: Ada}\ntags: [gameplay]\nworks-with: [tak-30bb]\nlayers: [units]\n"
            "options:\n  wide:\n    type: toggle\n    label: Wide\n    default: false\n";
        if (release == 1)
            manifest += "  high:\n    type: toggle\n    label: High\n    default: false\n";
        const std::string script = "function mutate(ctx) return {} end\n";
        const std::vector<uint8_t> text(manifest.begin(), manifest.end());
        const std::vector<uint8_t> code(script.begin(), script.end());
        const std::array entries{
            zip::NewEntry{"oamut.yaml", text}, zip::NewEntry{"mutator.lua", code}
        };
        std::vector<uint8_t> archive;
        zip::ZipError error{};
        OA_CHECK(zip::write_archive(entries, archive, error));
        const auto file = shell.folder / "range.oamut";
        std::ofstream(file, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(archive.data()),
                static_cast<std::streamsize>(archive.size())
            );
        install::post_package_file(
            file, {install::OriginKind::catalogue, "ridge", "range", release}
        );
        oa::test::wait_for_end([&] {
            (void)run.screens.update();
            const auto& host = *static_cast<oa::ui::oa_layer::LibraryHost*>(
                run.probe.layer().engine().library_host
            );
            return std::ranges::any_of(host.model.inputs.installed, [&](const auto& entry) {
                return entry.key == "range" && entry.version == std::to_string(release) + ".0";
            });
        });
        return oa::base::sha256::digest_of(archive);
    };
    deliver(1);
    const auto choice =
        mut::parse_choice(change_room ? "range:wide=true" : "range:wide=true,high=true");
    OA_CHECK(choice);
    if (!choice)
        return;
    auto start = mut::resolve_choice(*choice, runtime.mutators_folder);
    OA_CHECK(start);
    if (!start)
        return;
    runtime.mutators.push_back(std::move(*start));
    if (change_room) {
        const auto& game = run.probe.layer().game();
        game.set_mutators(game.context, {});
    }
    const auto latest = deliver(2);
    const auto& chosen = runtime.launched_mutators();
    OA_CHECK(chosen.size() == 1 && chosen.front().manifest.version.major == 2);
    OA_CHECK(chosen.size() == 1 && chosen.front().package == latest);
    OA_CHECK(chosen.size() == 1 && mut::format_choice(chosen.front().choice) == "range:wide=true");
    OA_CHECK(runtime.mutators.empty() == change_room);
    if (!change_room)
        OA_CHECK(run.probe.shows("range has no option high"));
}

/// While another program holds a package's files, the Library goes on: the
/// entry says what is done to it and offers nothing, until the change ends.
void the_library_waits_for_held_files() {
    namespace install = oa::app::package_install;

    // The shell's uninstall waits until the test ends it.
    struct Removal : Shelf {
        fs::path mod{files / "Mods" / "ridge"};
        bool ended{};

        game_switch::PackageActionResult act_on_package(
            library::Action /*action*/,
            const library::Library& /*model*/,
            const library::EntryId& /*entry*/
        ) override {
            return {.waiting = true};
        }

        game_switch::PackageActionResult end_package_action() override {
            if (ended)
                fs::remove_all(mod);
            return {.reload = ended, .waiting = !ended};
        }
    } shelf;

    const fs::path& mod = shelf.mod;
    fs::create_directories(mod / ".backup");
    std::ofstream(mod / ".backup" / "oamod.yaml") << Shelf::manifest("ridge", "0.9");
    const auto version = [&] { return install::oamod::read_installed_mod(mod).version; };
    {
        Run run(shelf);
        run.runtime.folder = shelf.files;
        const auto& probe = run.probe;
        const auto goes_on = [&](std::string_view words) {
            for (int frame = 0; frame < 5; ++frame) {
                (void)run.screens.update();
                OA_CHECK(run.shows("oa_library") && probe.shows(words));
                const auto button = probe.control("library.action.uninstall");
                OA_CHECK(button && !button->enabled);
            }
        };
        const auto until_gone = [&](std::string_view words) {
            oa::test::wait_for_end([&] {
                (void)run.screens.update();
                return !probe.shows(words);
            });
        };
        probe.click(544, 36);
        OA_CHECK(probe.press("library.tab.mods"));
        OA_CHECK(probe.press("library.row.ridge"));

        // A roll back.
        oa::test::HeldFiles held(2000);
        held.pause();
        const auto timing = held.timing();
        run.runtime.package_timing = &timing;
        OA_CHECK(probe.press("library.action.roll-back"));
        OA_CHECK(probe.press("prompt.roll-back"));
        goes_on("Rolling back");
        held.resume();
        until_gone("Rolling back");
        OA_CHECK(held.waited() >= 2000 && version() == "0.9");
        const auto button = probe.control("library.action.uninstall");
        OA_CHECK(button && button->enabled);

        // A package that arrives as the Library is read.
        oa::test::HeldFiles arriving(2000);
        arriving.pause();
        const auto later = arriving.timing();
        run.runtime.package_timing = &later;
        const std::string text = Shelf::manifest("tower", "1.0");
        std::vector<uint8_t> archive;
        oa::formats::zip::ZipError error{};
        const std::vector<uint8_t> bytes(text.begin(), text.end());
        const std::array entries{oa::formats::zip::NewEntry{"oamod.yaml", bytes}};
        OA_CHECK(oa::formats::zip::write_archive(entries, archive, error));
        const fs::path package = shelf.files / "tower.oamod";
        std::ofstream(package, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(archive.data()),
                static_cast<std::streamsize>(archive.size())
            );
        install::Origin origin;
        origin.kind = install::OriginKind::catalogue;
        origin.registry = "ridge";
        origin.catalogue_id = "tower";
        origin.release = 1;
        install::post_package_file(package, origin);
        OA_CHECK(probe.key(keys::escape));
        if (run.shows("oa_library"))
            OA_CHECK(probe.key(keys::escape));
        probe.click(544, 36);
        OA_CHECK(probe.press("library.tab.mods"));
        for (int frame = 0; frame < 5; ++frame)
            (void)run.screens.update();
        OA_CHECK(run.shows("oa_library") && !probe.control("library.row.tower"));
        arriving.resume();
        oa::test::wait_for_end([&] {
            (void)run.screens.update();
            return probe.control("library.row.tower").has_value();
        });
        OA_CHECK(arriving.waited() >= 2000);

        // An uninstall.
        OA_CHECK(probe.press("library.row.ridge"));
        OA_CHECK(probe.press("library.action.uninstall"));
        OA_CHECK(probe.press("prompt.uninstall"));
        goes_on("Uninstalling");
        shelf.ended = true;
        until_gone("Uninstalling");
        OA_CHECK(run.shows("oa_library") && !probe.control("library.row.ridge"));
    }
    // The Library over a battle hears of it as well.
    shelf.install("ridge");
    shelf.ended = false;
    {
        Run run(shelf);
        run.preview("f2menusingleplayer");
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.games"));
        OA_CHECK(run.probe.press("settings.games.library.open"));
        OA_CHECK(run.probe.press("library.tab.mods"));
        OA_CHECK(run.probe.press("library.row.ridge"));
        OA_CHECK(run.probe.press("library.action.uninstall"));
        OA_CHECK(run.probe.press("prompt.uninstall"));
        (void)run.screens.update();
        OA_CHECK(run.probe.shows("Uninstalling"));
        shelf.ended = true;
        (void)run.screens.update();
        OA_CHECK(run.shows("oa_library") && !run.probe.control("library.row.ridge"));
    }
    std::ignore = install::take_package_outcomes();
}

/// The language list offers a pack's language as it is installed, OK changes
/// the words of the menu's buttons, and the Games page names the language of
/// the voices.
void a_language_changes_the_menus_words() {
    Shell shell("oa-screens-language", {});
    languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add("[Open Annihilation settings]{de=Einstellungen;}"));
    Run run(shell);
    run.screens.details.speech = [] { return "Packed speech"; };
    const auto open = [&] {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.language"));
    };
    languages::set_pack_languages({}, {});
    open();
    OA_CHECK(run.probe.press("settings.language"));
    OA_CHECK(run.probe.control("settings.language.system").has_value());
    OA_CHECK(!run.probe.control("settings.language.qps-ploc"));
    // Escape closes the list, then the dialog.
    OA_CHECK(run.probe.key(keys::escape) && run.screens.modal());
    OA_CHECK(run.probe.key(keys::escape) && !run.screens.modal());

    languages::LanguageEntry pseudo;
    pseudo.tag = "qps-ploc";
    pseudo.endonym = "Pseudo";
    pseudo.english_name = "Pseudo";
    pseudo.word = "Pseudo";
    pseudo.needs = languages::TextNeeds::game_fonts;
    const languages::LanguageEntry installed[] = {pseudo};
    languages::set_pack_languages(installed, {});
    open();
    OA_CHECK(run.probe.press("settings.language"));
    // The list is longer than its room, and ends with the pack's language.
    if (const auto first = run.probe.control("settings.language.system")) {
        const auto at = run.probe.shown_at({first->rect.x + 9, first->rect.y + 9});
        app::MenuEvent wheel{Kind::wheel, at.x, at.y};
        wheel.notches = -20;
        OA_CHECK(run.probe.send(wheel));
    }
    OA_CHECK(run.control("settings.language.qps-ploc").text == "Pseudo");
    OA_CHECK(run.probe.key(keys::escape));
    OA_CHECK(run.probe.press("settings.nav.games"));
    OA_CHECK(run.probe.shows("Packed speech"));
    OA_CHECK(run.probe.key(keys::escape));
    languages::set_pack_languages({}, {});

    languages::set_interface_language(&catalogue, languages::chosen_language("de", {}));
    open();
    OA_CHECK(run.probe.choose("settings.language", "de"));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(!run.screens.modal());
    OA_CHECK(std::string_view(oa::kingdoms::ui::language::active_word()) == "german");
    OA_CHECK(shell.values().at(std::string(stored::language)) == "de");
    (void)run.probe.send({Kind::move, 604, 36});
    OA_CHECK(run.screens.marks.help_text({}) == "Einstellungen");
    languages::set_interface_language(nullptr, languages::english());
    oa::kingdoms::ui::language::bind_word("english");
}

/// A language chosen in the list changes the open dialog's words at once,
/// Cancel puts the first language back, and OK is not needed for either.
void a_language_shows_as_it_is_chosen() {
    SpokenShell shell("oa-screens-language-live", {});
    static languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add("[Cancel]{de=Abbrechen;}"));
    shell.catalogue = &catalogue;
    languages::set_interface_language(&catalogue, languages::english());
    Run run(shell);
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.language"));
    OA_CHECK(run.control("settings.cancel").text == "Cancel");
    OA_CHECK(run.probe.choose("settings.language", "de"));
    OA_CHECK(run.screens.modal());
    OA_CHECK(run.control("settings.cancel").text == "Abbrechen");
    OA_CHECK(std::string_view(oa::kingdoms::ui::language::active_word()) == "german");
    OA_CHECK(!shell.values().contains(std::string(stored::language)));
    OA_CHECK(run.probe.press("settings.cancel"));
    OA_CHECK(languages::interface_language().tag == "en");
    OA_CHECK(std::string_view(oa::kingdoms::ui::language::active_word()) == "english");
    OA_CHECK(!shell.values().contains(std::string(stored::language)));
    languages::set_interface_language(nullptr, languages::english());
}

/// The command line's language holds for the shared words as for the game's
/// own, at the start and after an OK, though the shell shows the stored one.
void the_command_line_names_the_language_of_every_word() {
    SpokenShell shell("oa-screens-language-named", {{std::string(stored::language), "en"}});
    static languages::InterfaceText catalogue;
    OA_CHECK(catalogue.add("[Cancel]{de=Abbrechen;}"));
    shell.catalogue = &catalogue;
    languages::set_interface_language(&catalogue, languages::english());
    Run run(shell);
    run.runtime.interface_language = "german";
    app::show_interface_language(run.runtime);
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.control("settings.cancel").text == "Abbrechen");
    OA_CHECK(run.probe.press("settings.nav.language"));
    OA_CHECK(run.probe.choose("settings.language", "fr"));
    OA_CHECK(languages::interface_language().tag == "de");
    // A language pack that arrives shows the shell's words in its own language.
    shell.show_language("fr");
    OA_CHECK(languages::interface_language().tag == "fr");
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(shell.values().at(std::string(stored::language)) == "fr");
    OA_CHECK(languages::interface_language().tag == "de");
    OA_CHECK(std::string_view(oa::kingdoms::ui::language::active_word()) == "german");
    languages::set_interface_language(nullptr, languages::english());
    oa::kingdoms::ui::language::bind_word("english");
}

/// Game Content lists what the shell gives over its three buttons, follows
/// the check, and hands the buttons on. Remove… asks before anything goes.
void game_content_lists_the_shells_files() {
    struct Files : Shell {
        using Shell::Shell;
        std::vector<engine::DialogAction> asked{};
        std::string removed{};
        bool finished{};
        bool checked{};

        void fill_content(engine::Dialog& dialog) override {
            engine::GameContentRow row;
            row.id = "kingdoms";
            row.name = "The game";
            row.size = "240 MB";
            row.check = "Not added";
            dialog.game_content = {row};
            engine::GameContentStray stray;
            stray.name = "odd.hpi";
            stray.line = "odd.hpi is not one of its files";
            dialog.game_content_strays = {stray};
        }

        bool refresh_content(engine::Dialog& dialog) override {
            if (!checked)
                return false;
            dialog.game_content.front().name = "The game, checked";
            return true;
        }

        void take_content(engine::Dialog& /*dialog*/, engine::DialogAction action) override {
            asked.push_back(action);
        }

        kit::Question ask_stray(const engine::GameContentStray& stray) override {
            kit::Question question;
            question.title = "Remove " + stray.name + "?";
            question.buttons = {{"Cancel", false, "cancel"}, {"Move to Trash", true, "remove"}};
            question.primary_button = 1;
            return question;
        }

        void remove_stray(engine::Dialog* dialog, const engine::GameContentStray& stray) override {
            OA_CHECK(dialog != nullptr);
            removed = stray.name;
        }

        void finish_content() override { finished = true; }
    } files("oa-screens-content", {});

    Run run(files);
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.game-content"));
    OA_CHECK(run.probe.shows("The game"));
    files.checked = true;
    (void)run.screens.update();
    OA_CHECK(run.probe.shows("The game, checked"));
    OA_CHECK(run.probe.press("settings.content-check.check-again"));
    OA_CHECK(run.probe.press("settings.content-copy.copy-again"));
    const std::vector wanted{
        engine::DialogAction::check_content, engine::DialogAction::copy_content_again
    };
    OA_CHECK(files.asked == wanted);
    OA_CHECK(run.probe.press("settings.content-open.open-folder"));
    OA_CHECK(run.opened.size() == 1 && run.opened.front().parent_path() == files.files);
    OA_CHECK(run.probe.press("settings.stray-0.remove-stray"));
    OA_CHECK(files.removed.empty());
    OA_CHECK(run.probe.shows("Remove odd.hpi?"));
    run.walk("prompt.cancel", "prompt.remove");
    OA_CHECK(run.probe.key(' ') && files.removed.empty());
    OA_CHECK(run.probe.press("settings.stray-0.remove-stray"));
    OA_CHECK(run.probe.key(keys::right));
    OA_CHECK(run.probe.key(keys::enter) && files.removed == "odd.hpi");
    OA_CHECK(!files.finished);
    OA_CHECK(run.probe.press("settings.cancel"));
    OA_CHECK(files.finished);
}

/// Updates is the same page as Total Annihilation's: the shell fills it, its
/// words follow the choice at once, its buttons reach the shell, and OK tells
/// the shell what it kept. Each frame tells it where the player is, and gives
/// it the layer its own windows show on. The shell can close the game.
void updates_follow_the_shells_check() {
    struct Check : oa::test::QuietGameUpdates {
        std::vector<engine::DialogAction> asked{};
        std::vector<std::array<bool, 3>> places{}; ///< at the menu, settled, in a battle
        oa::ui::oa_layer::OaLayer* layer{};
        bool opens_pages{};
        bool close{};
        engine::UpdateCheck kept{engine::UpdateCheck::automatically};

        bool paint(engine::Dialog& dialog) override {
            auto offer = dialog.updates;
            offer.show_download = true;
            offer.mode = static_cast<int32_t>(dialog.chosen.update_check);
            offer.card_status = "9.9.9 is out";
            offer.actions = {{0, "check-now", "Check now"}};
            const bool moved = offer.mode != dialog.updates.mode;
            dialog.updates = offer;
            return moved;
        }

        void take(engine::Dialog& /*dialog*/, engine::DialogAction action) override {
            asked.push_back(action);
        }

        void keep(const engine::Dialog& dialog) override { kept = dialog.chosen.update_check; }

        bool tick(const game_switch::UpdateScene& scene) override {
            places.push_back({scene.at_menu, scene.settled, scene.in_match});
            layer = scene.layer;
            opens_pages = scene.opens_pages;
            return close;
        }

        std::string note() override { return "9.9.9 is ready"; }
    };

    struct Updated : Shell {
        using Shell::Shell;
        Check check{};

        game_switch::GameUpdates& updates() override { return check; }
    } shell("oa-screens-updates", {});

    auto& check = shell.check;
    Run run(shell);
    (void)run.screens.update();
    OA_CHECK((check.places.back() == std::array{true, true, false}));
    // Without a window no browser opens, and the shell tells of the page instead.
    OA_CHECK(check.layer != nullptr && !check.opens_pages);
    OA_CHECK(run.screens.open_settings());
    (void)run.screens.update();
    OA_CHECK((check.places.back() == std::array{true, false, false}));
    OA_CHECK(run.probe.press("settings.nav.updates"));
    OA_CHECK(run.probe.shows("9.9.9 is out"));
    OA_CHECK(run.probe.shows("at every start"));
    OA_CHECK(run.probe.control("settings.update-check").has_value());
    OA_CHECK(run.probe.choose("settings.update-check", "never"));
    OA_CHECK(!run.probe.shows("at every start"));
    OA_CHECK(run.probe.shows("OA doesn't look for a newer Open Annihilation."));
    OA_CHECK(run.probe.press("settings.update-status.check-now"));
    OA_CHECK((check.asked == std::vector{engine::DialogAction::check_updates}));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(check.kept == engine::UpdateCheck::never);
    OA_CHECK(shell.values().at(std::string(stored::update_check)) == "never");
    OA_CHECK(!run.screens.switching());
    check.close = true;
    (void)run.screens.update();
    OA_CHECK(run.screens.switching());
}

/// A stored mod is offered only after the release check. Refusing the
/// switch preserves it. Accepting it remembers exactly one return trip.
void online_mod_and_return() {
    constexpr auto mod = "open-annihilation.kingdoms.mod-directory";
    constexpr auto pending = "open-annihilation.kingdoms.expansion.enter-once";
    constexpr auto folder = "open-annihilation.kingdoms.expansion.switched-folder";
    using game_switch::EntryAction;
    using game_switch::EntryResult;
    using game_switch::EntryUpdate;

    struct Release : oa::test::QuietGameUpdates {
        EntryUpdate entry(EntryAction action) override {
            return {action == EntryAction::check ? EntryResult::waiting : EntryResult::current};
        }
    };

    struct Checked : Shell {
        using Shell::Shell;
        Release release{};
        std::vector<EntryAction> asked{};

        void restart(const fs::path& /*folder*/) override { ++switches; }

        // The files are read beside the game, so the answer comes a frame later.
        std::optional<game_switch::GameFileProblem>
        follow_entry_files(const fs::path& /*folder*/, EntryAction action) override {
            asked.push_back(action);
            if (action != EntryAction::poll)
                return std::nullopt;
            return game_switch::GameFileProblem{};
        }

        game_switch::GameUpdates& updates() override { return release; }
    } shell("oa-screens-entry", {{mod, "Ridge"}});

    const auto& asked = shell.asked;
    {
        // Cancel ends the check, and nothing goes on without a new press.
        Run stopped(shell);
        stopped.runtime.headless = false;
        stopped.screens.begin_online_entry();
        OA_CHECK(stopped.shows("expansion-check-files"));
        OA_CHECK(stopped.probe.pad(PadButton::b));
        (void)stopped.screens.update();
        OA_CHECK(!stopped.screens.modal() && !stopped.screens.take_online_entry());
        OA_CHECK((asked == std::vector{EntryAction::check, EntryAction::cancel}));
    }
    {
        Run run(shell);
        run.runtime.headless = false;
        run.runtime.mod_folder = "Ridge";
        for (bool accept : {false, true}) {
            run.screens.begin_online_entry();
            OA_CHECK(run.shows("expansion-check-files"));
            (void)run.screens.update();
            OA_CHECK(run.shows("expansion-check-feed"));
            (void)run.screens.update();
            OA_CHECK(run.shows("expansion-mod"));
            OA_CHECK(run.probe.shows("Kingdoms") && run.probe.shows("Ridge"));
            OA_CHECK(!run.screens.take_online_entry());
            if (accept)
                OA_CHECK(run.probe.press("expansion-mod.switch-off"));
            else {
                OA_CHECK(run.probe.pad(PadButton::b));
                OA_CHECK(!run.screens.switching() && shell.values().at(mod) == "Ridge");
                OA_CHECK(!shell.values().contains(pending));
            }
        }
        OA_CHECK(run.screens.switching() && shell.switches == 1);
    }
    auto values = shell.values();
    OA_CHECK(!values.contains(mod) && values.contains(folder) && values.contains(pending));
    // A quiet start leaves the pending visit and the mod untouched.
    {
        Run quiet(shell);
        quiet.screens.begin_online_entry();
        OA_CHECK(quiet.screens.take_online_entry() && !quiet.screens.take_online_entry());
        (void)quiet.screens.update();
        OA_CHECK(!quiet.screens.modal() && shell.values() == values);
    }
    // An ordinary return to the menu after the visit asks once, even if
    // the player comes back to the menu several more times.
    values.erase(pending);
    for (bool restore : {false, true}) {
        prefs::save(shell.profile, values);
        Run next(shell);
        next.runtime.headless = false;
        (void)next.screens.update();
        OA_CHECK(next.shows("expansion-leave") && next.probe.shows("Ridge"));
        OA_CHECK(next.probe.key(restore ? keys::enter : keys::escape));
        (void)next.screens.update();
        OA_CHECK(!next.shows("expansion-leave") || next.screens.switching());
        OA_CHECK(!shell.values().contains(folder));
        OA_CHECK(shell.values().contains(mod) == restore);
        OA_CHECK(next.screens.switching() == restore);
    }
    OA_CHECK(shell.switches == 2);
}

/// Cancelling the download or opening a release page leaves no request.
/// A finished install keeps just one request for the new run.
void online_download() {
    using game_switch::EntryAction;
    using game_switch::EntryResult;
    using game_switch::EntryUpdate;
    constexpr auto pending = "open-annihilation.kingdoms.expansion.enter-once";

    struct Offer : oa::test::QuietGameUpdates {
        EntryResult end{};

        EntryUpdate entry(EntryAction action) override {
            if (action == EntryAction::check)
                return {EntryResult::offer, "9.9.9"};
            if (action == EntryAction::update && end != EntryResult::page)
                return {EntryResult::downloading, "Downloading", 42};
            if (end == EntryResult::cancelled)
                OA_CHECK(action == EntryAction::cancel);
            return {end, "Download stopped"};
        }
    };

    struct Offered : Shell {
        using Shell::Shell;
        Offer offer{};

        game_switch::GameUpdates& updates() override { return offer; }
    } shell("oa-screens-online-update", {});

    for (auto outcome :
         {EntryResult::page,
          EntryResult::cancelled,
          EntryResult::download_failed,
          EntryResult::restarting}) {
        shell.offer.end = outcome;
        Run run(shell);
        run.runtime.headless = false;
        run.screens.begin_online_entry();
        (void)run.screens.update();
        OA_CHECK(run.shows("expansion-update") && run.probe.shows("9.9.9"));
        OA_CHECK(run.probe.pad(PadButton::a));
        if (outcome != EntryResult::page) {
            OA_CHECK(run.shows("expansion-updating") && run.probe.shows("Downloading"));
            if (outcome == EntryResult::cancelled)
                OA_CHECK(run.probe.key(keys::escape));
            else
                (void)run.screens.update();
        }
        OA_CHECK(!run.screens.take_online_entry());
        OA_CHECK(shell.values().contains(pending) == (outcome == EntryResult::restarting));
        OA_CHECK(run.shows("expansion-failure") == (outcome == EntryResult::download_failed));
    }
}

/// One-finger drag is on the Touch page. Scroll, Box and Automatic are kept,
/// and Cancel leaves the choice the page opened on. Latches, haptics and
/// control size are on this page as well.
void one_finger_drag_is_on_the_settings_page() {
    using engine::TouchDrag;
    Shell shell("oa-screens-touch-drag", {});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    app::MenuEvent finger{Kind::move, 5, 5};
    finger.finger = true;
    (void)run.probe.send(finger);
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.touch"));
    OA_CHECK(run.probe.control("settings.touch-drag").has_value());
    OA_CHECK(run.probe.control("settings.touch-hold-delay").has_value());
    OA_CHECK(run.probe.control("settings.touch-left-handed").has_value());
    for (const char* row :
         {"settings.touch-latches", "settings.touch-haptics", "settings.touch-control-size"})
        OA_CHECK(run.probe.control(row).has_value());
    OA_CHECK(run.control("settings.touch-drag").text == "Automatic");
    OA_CHECK(run.runtime.touch_drag == TouchDrag::automatic);

    const auto keep = [&](const char* word, TouchDrag drag) {
        const char* caption = "Automatic";
        if (drag == TouchDrag::box)
            caption = "Box";
        else if (drag == TouchDrag::scroll)
            caption = "Scroll";
        OA_CHECK(run.probe.choose("settings.touch-drag", word));
        OA_CHECK(run.control("settings.touch-drag").text == caption);
        OA_CHECK(run.probe.press("settings.ok"));
        OA_CHECK(run.runtime.touch_drag == drag);
        OA_CHECK(shell.values()[std::string(stored::touch_drag)] == word);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.press("settings.nav.touch"));
    };
    keep("scroll", TouchDrag::scroll);
    keep("box", TouchDrag::box);
    keep("automatic", TouchDrag::automatic);

    OA_CHECK(run.probe.choose("settings.touch-drag", "scroll"));
    OA_CHECK(run.probe.press("settings.cancel"));
    OA_CHECK(run.runtime.touch_drag == TouchDrag::automatic);
    OA_CHECK(shell.values()[std::string(stored::touch_drag)] == "automatic");
}

/// Settings lists no row that does nothing in Kingdoms. The water rows are
/// offered. Restore defaults leaves the other game's choices as they are.
void rows_that_do_nothing_are_left_out() {
    const std::string text_size(stored::text_size);
    const std::string hud(stored::hud_scaling);
    const std::string water(stored::water_ripples_intensity);
    Shell shell("oa-screens-left-out", {{hud, "0"}, {text_size, "150"}, {water, "60"}});
    Run run(shell);
    run.runtime.screen.width = 1600;
    run.runtime.screen.height = 1200;
    OA_CHECK(run.screens.open_settings());
    const auto lists = [&](const char* section, const char* row) {
        OA_CHECK(run.probe.press(section));
        return run.probe.control(row).has_value();
    };
    OA_CHECK(lists("settings.nav.user-interface", "settings.menu-scaling"));
    OA_CHECK(lists("settings.nav.user-interface", "settings.hud-scaling"));
    OA_CHECK(lists("settings.nav.user-interface", "settings.cursor-size"));
    OA_CHECK(lists("settings.nav.language", "settings.language"));
    OA_CHECK(lists("settings.nav.language", "settings.text-size"));
    OA_CHECK(lists("settings.nav.language", "settings.modern-fonts"));
    OA_CHECK(lists("settings.nav.language", "settings.text-outline"));
    OA_CHECK(lists("settings.nav.language", "settings.text-shadow"));
    OA_CHECK(lists("settings.nav.language", "settings.text-background"));
    OA_CHECK(lists("settings.nav.graphics", "settings.graphics-card"));
    OA_CHECK(lists("settings.nav.graphics", "settings.smooth-motion"));
    OA_CHECK(lists("settings.nav.graphics", "settings.new-unit-shadows"));
    OA_CHECK(lists("settings.nav.graphics", "settings.explosion-flash"));
    OA_CHECK(lists("settings.nav.graphics", "settings.weapon-lighting"));
    OA_CHECK(lists("settings.nav.graphics", "settings.fog-of-war"));
    OA_CHECK(lists("settings.nav.graphics", "settings.heat-distortion"));
    OA_CHECK(lists("settings.nav.graphics", "settings.zoomed-out-units"));
    OA_CHECK(lists("settings.nav.graphics", "settings.zoomed-out-after"));
    OA_CHECK(lists("settings.nav.graphics", "settings.lighter-far-units"));
    OA_CHECK(!lists("settings.nav.graphics", "settings.wreck-glow"));
    OA_CHECK(lists("settings.nav.graphics", "settings.water-ripples"));
    OA_CHECK(lists("settings.nav.graphics", "settings.coastal-waves"));
    OA_CHECK(lists("settings.nav.graphics", "settings.underwater-shimmer"));
    OA_CHECK(lists("settings.nav.graphics", "settings.naval-reflections"));
    const auto motion = run.control("settings.smooth-motion");
    OA_CHECK(!motion.checked && motion.text == "Off");
    // A heading goes with its last row.
    OA_CHECK(run.probe.shows("WATER"));
    OA_CHECK(run.probe.shows("DISPLAY"));
    OA_CHECK(lists("settings.nav.updates", "settings.update-check"));
    OA_CHECK(run.probe.press("settings.restore-defaults"));
    OA_CHECK(run.probe.press("settings.ok"));
    // Text size is Kingdoms' own row. Restore defaults puts Kingdoms' size
    // back and leaves the other game's stored size. HUD scaling is Kingdoms'
    // own row too, so the shared key this run stored stays. Water ripples
    // keep the intensity this run stored.
    // Keep the map: find() on the temporary would dangle under -Wdangling-gsl.
    const auto& values = shell.values();
    OA_CHECK(values.at(hud) == "0");
    // The shared text size is the other game's. Kingdoms' own key is absent
    // at its default, 100.
    const auto own_size = engine::kept_key(stored::text_size, settings::own_key_prefix);
    const auto own_kept = values.find(own_size);
    OA_CHECK(values.at(text_size) == "150");
    OA_CHECK(own_kept == values.end() || own_kept->second == "100");
    OA_CHECK(values.at(water) == "60");
}

/// The Controls, Touch and Replays rows that act are offered, and a choice
/// survives OK, Cancel and Restore defaults under Kingdoms' own keys.
void the_control_rows_that_act_are_offered() {
    Shell shell("oa-screens-control-rows", {});
    shell.request.phone = true;
    Run run(shell);
    const auto press = [&](const char* name) { OA_CHECK(run.probe.press(name)); };
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.control("settings.group-keys-centre").text == "Never");
    OA_CHECK(run.control("settings.view-past-map-edge").text == "Off");
    OA_CHECK(run.control("settings.window-edge").text == "Free");
    OA_CHECK(run.control("settings.focus-lost").text == "Keep playing");
    OA_CHECK(run.control("settings.double-click-selects").text == "On screen");
    OA_CHECK(!run.checked("settings.show-keys-on-buttons"));
    OA_CHECK(run.probe.choose("settings.group-keys-centre", "every-press"));
    OA_CHECK(run.control("settings.group-keys-centre").text == "On every press");
    press("settings.cancel");
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.control("settings.group-keys-centre").text == "Never");
    OA_CHECK(run.probe.choose("settings.group-keys-centre", "every-press"));
    press("settings.ok");
    const std::string centre =
        engine::kept_key(stored::group_keys_centre, settings::own_key_prefix);
    OA_CHECK(shell.values().at(centre) == "every-press");
    OA_CHECK(!shell.values().contains(std::string(stored::group_keys_centre)));
    OA_CHECK(run.screens.open_settings());
    press("settings.restore-defaults");
    press("settings.ok");
    OA_CHECK(!shell.values().contains(centre));

    const auto keeps = [&](const char* row,
                           const char* word,
                           const char* caption,
                           std::string key,
                           const char* stored_word,
                           bool own_key) {
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.probe.choose(row, word));
        OA_CHECK(run.control(row).text == caption);
        press("settings.cancel");
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(run.control(row).text != caption);
        OA_CHECK(run.probe.choose(row, word));
        press("settings.ok");
        const std::string full = own_key ? engine::kept_key(key, settings::own_key_prefix) : key;
        OA_CHECK(shell.values().at(full) == stored_word);
        if (own_key)
            OA_CHECK(!shell.values().contains(key));
        OA_CHECK(run.screens.open_settings());
        press("settings.restore-defaults");
        press("settings.ok");
        OA_CHECK(!shell.values().contains(full));
    };
    keeps(
        "settings.view-past-map-edge",
        "50",
        "50%",
        std::string(stored::view_past_map_edge),
        "50",
        true
    );
    keeps(
        "settings.window-edge",
        "capture",
        "Capture",
        std::string(stored::window_edge),
        "capture",
        true
    );
    keeps(
        "settings.focus-lost",
        "pause",
        "Pause single player",
        std::string(stored::focus_lost),
        "pause",
        true
    );
    keeps(
        "settings.double-click-selects",
        "on-map",
        "On the map",
        std::string(stored::double_click_selects),
        "on-map",
        false
    );

    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.choose("settings.window-edge", "sticky"));
    OA_CHECK(run.control("settings.window-edge-stickiness").text == "1.0");
    OA_CHECK(run.probe.key(keys::down));
    OA_CHECK(run.probe.key(keys::left));
    OA_CHECK(run.control("settings.window-edge-stickiness").text == "0.9");
    press("settings.cancel");
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.control("settings.window-edge").text == "Free");
    OA_CHECK(run.probe.choose("settings.window-edge", "sticky"));
    OA_CHECK(run.probe.key(keys::down));
    OA_CHECK(run.probe.key(keys::left));
    press("settings.ok");
    const std::string edge = engine::kept_key(stored::window_edge, settings::own_key_prefix);
    OA_CHECK(shell.values().at(edge) == "sticky");
    OA_CHECK(shell.values().at(std::string(stored::edge_stickiness)) == "0.9");
    OA_CHECK(!shell.values().contains(std::string(stored::window_edge)));
    OA_CHECK(run.screens.open_settings());
    press("settings.restore-defaults");
    press("settings.ok");
    OA_CHECK(!shell.values().contains(edge));
    OA_CHECK(!shell.values().contains(std::string(stored::edge_stickiness)));

    OA_CHECK(run.screens.open_settings());
    press("settings.show-keys-on-buttons");
    OA_CHECK(run.checked("settings.show-keys-on-buttons"));
    press("settings.cancel");
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(!run.checked("settings.show-keys-on-buttons"));
    press("settings.show-keys-on-buttons");
    press("settings.ok");
    OA_CHECK(shell.values().at(std::string(stored::keys_show_on_buttons)) == "1");
    OA_CHECK(run.screens.open_settings());
    press("settings.restore-defaults");
    press("settings.ok");
    OA_CHECK(!shell.values().contains(std::string(stored::keys_show_on_buttons)));

    OA_CHECK(run.screens.open_settings());
    press("settings.nav.replays");
    OA_CHECK(run.control("settings.keep-replays").text == "Forever");
    OA_CHECK(run.checked("settings.open-replay-files"));
    OA_CHECK(run.probe.shows(".tkd"));
    OA_CHECK(run.probe.choose("settings.keep-replays", "30-days"));
    OA_CHECK(run.control("settings.keep-replays").text == "30 days");
    press("settings.ok");
    const std::string keep = engine::kept_key(stored::replays_keep, settings::own_key_prefix);
    OA_CHECK(shell.values().at(keep) == "30-days");
    OA_CHECK(!shell.values().contains(std::string(stored::replays_keep)));

    OA_CHECK(run.screens.open_settings());
    press("settings.nav.touch");
    OA_CHECK(run.control("settings.touch-latches").text == "Stay on");
    OA_CHECK(run.checked("settings.touch-haptics"));
    OA_CHECK(run.control("settings.touch-control-size").text == "Standard");
    OA_CHECK(run.probe.control("settings.touch-drag").has_value());
    OA_CHECK(run.probe.choose("settings.touch-latches", "one-action"));
    OA_CHECK(run.control("settings.touch-latches").text == "One action");
    press("settings.cancel");
    OA_CHECK(run.screens.open_settings());
    press("settings.nav.touch");
    OA_CHECK(run.control("settings.touch-latches").text == "Stay on");
    press("settings.nav.language");
    OA_CHECK(!run.probe.control("settings.unicode-chat"));
    press("settings.nav.user-interface");
    OA_CHECK(run.probe.control("settings.hud-scaling"));
    OA_CHECK(!run.checked("settings.hud-scaling"));
    press("settings.hud-scaling");
    OA_CHECK(run.checked("settings.hud-scaling"));
    press("settings.cancel");
    OA_CHECK(run.screens.open_settings());
    press("settings.nav.user-interface");
    OA_CHECK(!run.checked("settings.hud-scaling"));
    press("settings.hud-scaling");
    press("settings.ok");
    const std::string hud = engine::kept_key(stored::hud_scaling, settings::own_key_prefix);
    OA_CHECK(shell.values().at(hud) == "1");
    OA_CHECK(!shell.values().contains(std::string(stored::hud_scaling)));
    OA_CHECK(run.screens.open_settings());
    press("settings.restore-defaults");
    press("settings.ok");
    OA_CHECK(!shell.values().contains(hud));
}

/// The sound sliders are heard as they move. Cancel puts back the levels
/// and the switches Settings opened with.
void cancel_puts_the_sound_back() {
    Shell shell("oa-screens-sound", {});
    Run run(shell);
    auto& options = run.runtime.options;
    options.set_dword("SoundOptions", "SoundVolume", 0);
    options.set_flag("SoundOptions", "SoundMode", false);
    const auto before = options.preference_entries();
    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.controls"));
    OA_CHECK(!run.probe.control("settings.effects-volume").has_value());
    OA_CHECK(run.probe.press("settings.nav.sound"));
    (void)run.probe.key(keys::tab);
    OA_CHECK(run.probe.press("settings.effects-volume"));
    OA_CHECK(run.probe.key(keys::left));
    OA_CHECK(options.preference_entries() != before);
    OA_CHECK(run.probe.press("settings.cancel"));
    OA_CHECK(options.preference_entries() == before);
}

/// Colour vision, the preview, shape cues and the spoken rows act in Kingdoms.
/// Speak the ticker stays off the list.
void colour_and_speech_follow_the_rows() {
    namespace vision = oa::present::colour_vision;
    namespace speech = oa::platform::screen_reader;
    Shell shell("oa-screens-colour-speech", {});
    Run run(shell);
    OA_CHECK(run.screens.open_settings());
    const auto lists = [&](const char* row) {
        OA_CHECK(run.probe.press("settings.nav.accessibility"));
        return run.probe.control(row).has_value();
    };
    OA_CHECK(lists("settings.colour-vision"));
    OA_CHECK(lists("settings.shape-cues"));
    OA_CHECK(lists("settings.speak-chat"));
    OA_CHECK(lists("settings.speak-lobby"));
    OA_CHECK(run.probe.shows("Preview"));
    OA_CHECK(!lists("settings.speak-ticker"));
    OA_CHECK(!run.probe.shows("Speak the ticker"));
    OA_CHECK(run.probe.choose("settings.colour-vision", "protanopia"));
    OA_CHECK(vision::active_mode() == vision::Mode::protanopia);
    OA_CHECK(vision::shape_cues_active());
    OA_CHECK(run.probe.choose("settings.speak-chat", "pages"));
    OA_CHECK(run.probe.press("settings.speak-lobby"));
    OA_CHECK(run.probe.press("settings.ok"));
    const auto saved = shell.values();
    const std::string colour(stored::colour_vision);
    const std::string chat(stored::speak_chat);
    const std::string lobby(stored::speak_lobby);
    OA_CHECK(saved.contains(colour) && saved.at(colour) == "protanopia");
    OA_CHECK(saved.contains(chat) && saved.at(chat) == "pages");
    OA_CHECK(saved.contains(lobby) && saved.at(lobby) == "0");
    OA_CHECK(vision::active_mode() == vision::Mode::protanopia);

    speech::set_preference(speech::Preference::on);
    speech::testing_reset_announcements();
    speech::SpokenOffer hello;
    hello.text = "hello";
    hello.collapsible = false;
    speech::offer_spoken(speech::SpokenKind::chat, hello, 0);
    OA_CHECK(speech::take_announcements().empty());
    speech::SpokenOffer page;
    page.text = "page";
    page.collapsible = false;
    speech::offer_spoken(speech::SpokenKind::page, page, 0);
    const auto spoken = speech::take_announcements();
    OA_CHECK(spoken.size() == 1 && spoken[0].text == "page");
    speech::set_preference(speech::Preference::automatic);

    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.nav.accessibility"));
    OA_CHECK(run.probe.choose("settings.colour-vision", "deuteranopia"));
    OA_CHECK(vision::active_mode() == vision::Mode::deuteranopia);
    OA_CHECK(run.probe.press("settings.cancel"));
    const auto kept = shell.values();
    OA_CHECK(kept.contains(colour) && kept.at(colour) == "protanopia");
    OA_CHECK(vision::active_mode() == vision::Mode::protanopia);

    OA_CHECK(run.screens.open_settings());
    OA_CHECK(run.probe.press("settings.restore-defaults"));
    OA_CHECK(run.probe.press("settings.ok"));
    OA_CHECK(!shell.values().contains(colour));
    OA_CHECK(vision::active_mode() == vision::Mode::off);
    OA_CHECK(!vision::shape_cues_active());
    vision::follow_mode_on_ramps(false);
    speech::set_spoken(speech::SpeakChat::all, true, false);
}

/// Leaving Kingdoms drops its text hooks only while they still name it.
/// Total Annihilation's hooks, installed in between, stay until Kingdoms
/// is back and then leaves again.
void switching_games_keeps_the_text_hooks_of_the_one_showing() {
    oa::present::set_game_text_hooks({});
    oa::present::set_drawn_cursor_percent(100);
    {
        Shell shell("oa-screens-hooks-kingdoms", {});
        Run run(shell);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(oa::present::game_text_hooks().settings != nullptr);
        int totala = 0;
        oa::present::GameTextHooks taken{};
        taken.context = &totala;
        taken.settings = [](void*) { return oa::present::TextSettings{}; };
        oa::present::set_game_text_hooks(taken);
        oa::present::set_drawn_cursor_percent(200);
    }
    OA_CHECK(oa::present::game_text_hooks().context != nullptr);
    OA_CHECK(oa::present::drawn_cursor_percent() == 200);
    {
        Shell shell("oa-screens-hooks-back", {});
        Run run(shell);
        OA_CHECK(run.screens.open_settings());
        OA_CHECK(oa::present::game_text_hooks().settings != nullptr);
        OA_CHECK(oa::present::game_text_hooks().context != nullptr);
        OA_CHECK(oa::present::drawn_cursor_percent() == 100);
    }
    OA_CHECK(oa::present::game_text_hooks().settings == nullptr);
    OA_CHECK(oa::present::drawn_cursor_percent() == 100);
}

} // namespace

int main() {
    online_mod_and_return();
    online_download();
    the_menu_buttons_open_the_screens();
    choose_the_other_edition();
    a_battle_menus_button_opens_settings();
    every_menu_opens_one_dialog();
    notices_return_to_the_menu();
    notices_show_one_at_a_time();
    a_finger_reaches_a_button_beside_it();
    settings_are_kept_and_put_back();
    the_games_page_opens_the_atlas();
    the_games_page_reaches_the_folders();
    kingdoms_offers_three_renderers();
    statistics_shown_for_the_run_are_not_stored();
    settings_that_cannot_be_saved();
    settings_write_the_shared_file();
    settings_changed_outside_the_dialog();
    a_moved_screen_size_is_stored();
    interface_size_scales_the_dialog();
    interface_size_needs_no_modern_fonts();
    developer_mode_is_kept_apart();
    smooth_motion_is_kept_apart();
    links_open_their_library_tab();
    edit_keys_changes_the_players_layout();
    keys_ask_before_changing_a_binding();
    switching_layouts_with_edits();
    edit_keys_lists_kingdoms_commands();
    a_held_escape_leaves_the_capture_open();
    the_library_uses_a_layout();
    the_windows_answer_every_offered_command();
    games_asks_for_the_games_own_keys();
    the_library_button_counts_the_packages();
    settings_lists_the_librarys_mods();
    mod_controls(640, 480);
    mod_controls(1920, 1080);
    startup_catalogue(640, 480);
    startup_catalogue(1920, 1080);
    the_check_for_content_holds_from_ok();
    a_switched_off_install_id_stays_off();
    the_library_actions();
    the_library_plays_a_package();
    a_change_of_mod_reloads_the_game();
    a_battles_library();
    uninstall_asks_first();
    mutators_after_an_update(true);
    mutators_after_an_update(false);
    the_library_waits_for_held_files();
    a_language_changes_the_menus_words();
    a_language_shows_as_it_is_chosen();
    the_command_line_names_the_language_of_every_word();
    game_content_lists_the_shells_files();
    updates_follow_the_shells_check();
    one_finger_drag_is_on_the_settings_page();
    rows_that_do_nothing_are_left_out();
    the_control_rows_that_act_are_offered();
    cancel_puts_the_sound_back();
    colour_and_speech_follow_the_rows();
    switching_games_keeps_the_text_hooks_of_the_one_showing();
    return oa::test::check_exit_status();
}

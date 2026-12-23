// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's pointer and keys over its window records. The menu here
// has the main menu's controls, rectangles, states, sounds and help captions.
// The pointer hovers each control and the help line names it; Options and
// Exit show themselves pressed while held over them and act only when let go
// over them; the movie buttons act when pressed inside their hit boxes;
// Escape does what the menu's help text says. The input file's steps are
// read and refused as they should be.

#include "campaign.hpp"
#include "input_script.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "menu_panels.hpp"
#include "match_keys.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "prepare_seat.hpp"
#include "skirmish.hpp"
#include "stand_in_menu.hpp"

#include <fstream>
#include <sstream>

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstring>
#include "oa/app/shell/user_folder.hpp"
#include "oa/platform/preferences.hpp"

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/test/overlay_pointer.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace gui = oa::formats::gui;
using oa::kingdoms::app::MenuAction;
using oa::kingdoms::app::MenuEvent;
using oa::kingdoms::app::MenuInput;

/// The controls' places among the root's children, in the file's order.
enum Child : std::size_t {
    version,
    play_computer,
    play_story,
    options,
    play_player,
    help_text,
    exit_button,
    credits,
};

gui::TextSpan span(std::string_view text) {
    gui::TextSpan made;
    made.length = static_cast<int32_t>(text.size());
    made.text = std::string(text);
    return made;
}

gui::Widget control(
    gui::Kind kind,
    std::string_view name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t state,
    int32_t states,
    std::vector<std::string_view> sounds,
    std::string_view help
) {
    gui::Widget made;
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.width = width;
    made.height = height;
    made.enabled = 1;
    made.name = span(name);
    made.state = state;
    made.state_count = states;
    for (const auto sound : sounds) {
        gui::Named named;
        named.kind = 1;
        named.name = span(sound);
        made.sounds.push_back(named);
    }
    made.help.kind = 2;
    made.help.text = span(help);
    return made;
}

/// The main menu's screen: its panel and its eight controls.
gui::Widget main_menu(std::string_view escape = "") {
    gui::Widget root = control(gui::Kind::window, "MainMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.escape_key = std::string(escape);
    const auto button = gui::Kind::button;
    const auto text = gui::Kind::static_widget;
    root.children = {
        control(text, "Version", 174, 408, 295, 14, 1, 2, {}, ""),
        control(
            button,
            "PlayComputer",
            40,
            192,
            149,
            188,
            2,
            3,
            {"Default", "skirmish.wav", "Default"},
            "Play the Machine"
        ),
        control(
            button,
            "PlayStory",
            242,
            202,
            148,
            192,
            2,
            3,
            {"", "single.wav", ""},
            "Play the Adventure"
        ),
        control(button, "Options", 524, 406, 58, 56, 2, 3, {"", "menubutton.wav", ""}, "Options"),
        control(
            button,
            "PlayPlayer",
            419,
            136,
            161,
            243,
            2,
            3,
            {"Default", "multi.wav", "Default"},
            "Play an Opponent"
        ),
        control(text, "HelpText", 172, 441, 296, 31, 1, 2, {}, ""),
        control(
            button,
            "Exit",
            68,
            407,
            39,
            51,
            2,
            3,
            {"Default", "previous.wav", "Default"},
            "Exit to Windows"
        ),
        control(button, "Credits", 67, 20, 143, 156, 2, 3, {"", "", ""}, ""),
        // A control with no name, away from the others.
        control(text, "", 600, 0, 20, 20, 1, 2, {}, ""),
    };
    return root;
}

MenuEvent move(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::move, x, y, 0};
}

MenuEvent press(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::press, x, y, 0};
}

MenuEvent release(int32_t x, int32_t y) {
    return MenuEvent{MenuEvent::Kind::release, x, y, 0};
}

MenuEvent key(int32_t code) {
    return MenuEvent{MenuEvent::Kind::key, 0, 0, code};
}

void the_help_line_names_the_control_under_the_pointer() {
    MenuInput menu(main_menu());
    OA_CHECK(menu.help_text().empty());
    OA_CHECK(menu.help_line() == help_text);
    auto upper = main_menu();
    upper.children[help_text].name = span("HELPTEXT");
    OA_CHECK(MenuInput(upper).help_line() == help_text);

    OA_CHECK(menu.handle(move(553, 434)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(menu.help_text() == "Options");
    OA_CHECK(menu.pointer_x() == 553 && menu.pointer_y() == 434);

    // The game's "Exit to Windows" reads "Exit to the system".
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(menu.hover_name() == "Exit");
    OA_CHECK(menu.help_text() == "Exit to the system");

    // A movie button takes the pointer inside its hit box only.
    OA_CHECK(menu.handle(move(121, 298)));
    OA_CHECK(menu.hover_name() == "PlayComputer");
    OA_CHECK(menu.help_text() == "Play the Machine");
    OA_CHECK(menu.handle(move(45, 195)));
    OA_CHECK(menu.hover_name() == "MainMenu");
    OA_CHECK(menu.help_text().empty());

    OA_CHECK(menu.handle(move(320, 300)));
    OA_CHECK(menu.help_text() == "Play the Adventure");
    OA_CHECK(menu.handle(move(518, 300)));
    OA_CHECK(menu.help_text() == "Play an Opponent");

    // Moving within the same control changes nothing.
    OA_CHECK(!menu.handle(move(519, 301)));

    // Controls without a help caption leave the line empty.
    OA_CHECK(menu.handle(move(159, 107)));
    OA_CHECK(menu.hover_name() == "Credits");
    OA_CHECK(menu.help_text().empty());
    OA_CHECK(!menu.handle(move(300, 455)));
    OA_CHECK(menu.hover_name() == "HelpText");
    OA_CHECK(!menu.handle(move(300, 412)));
    OA_CHECK(menu.hover_name() == "Version");

    // A control without a name is hovered as one.
    (void)menu.handle(move(610, 10));
    OA_CHECK(menu.hover_name().empty());
    OA_CHECK(menu.help_text().empty());

    // Hovering presses nothing and plays nothing.
    for (std::size_t child = 0; child <= credits; ++child)
        OA_CHECK(menu.state(child) == main_menu().children[child].state);
    OA_CHECK(menu.sounds().empty());
    OA_CHECK(!menu.quit());
}

/// Checks the names shown in HelpText and the handoff back to Exit.
void the_menu_marks_share_the_help_line() {
    namespace settings = oa::ui::settings;
    namespace game_switch = oa::ui::game_switch;
    game_switch::set_switch_hooks({{.both_installed = true}});
    settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    MenuInput menu(main_menu());
    const auto hover = [&](int x, int y) {
        (void)menu.handle(move(x, y));
        (void)overlay.hover(x, y);
        return overlay.help_text(menu.help_text());
    };
    OA_CHECK(hover(36, 444) == "Play Total Annihilation");
    OA_CHECK(hover(59, 419).empty());
    OA_CHECK(hover(544, 36) == "Library");
    OA_CHECK(hover(574, 36).empty());
    OA_CHECK(hover(604, 36) == "Open Annihilation settings");
    OA_CHECK(hover(87, 432) == "Exit to the system");
    game_switch::set_switch_hooks({});
}

void prompts_return_to_the_menu() {
    namespace settings = oa::ui::settings;
    namespace game_switch = oa::ui::game_switch;
    settings::Overlay overlay;
    overlay.open_menu("mainmenu1");
    overlay.notice("oa_box_found_install", "Game folder found", "Games", true);
    OA_CHECK(overlay.modal());
    OA_CHECK(!overlay.open_settings());
    OA_CHECK(overlay.screen().tone == oa::ui::kit::ToneSet::kingdoms);
    const auto& list = overlay.controls();
    OA_CHECK(list.controls.size() == 3);
    if (list.controls.size() == 3) {
        const auto& text = list.controls.back().text;
        OA_CHECK(
            text.find("Game folder found") != std::string::npos ||
            text.find("GAME FOLDER FOUND") != std::string::npos
        );
        OA_CHECK(text.find("Games") != std::string::npos);
    }
    OA_CHECK(overlay.key(settings::Key::escape));
    OA_CHECK(!overlay.take_folder_request());
    OA_CHECK(!overlay.modal());
    overlay.notice("oa_box_found_install", "Game folder found", "Games", true);
    OA_CHECK(overlay.pad(settings::PadButton::right));
    OA_CHECK(overlay.pad(settings::PadButton::accept));
    OA_CHECK(overlay.take_folder_request());
    OA_CHECK(!overlay.take_folder_request());
    OA_CHECK(!overlay.switching());
    game_switch::set_switch_hooks({{.both_installed = true}});
    overlay.open_menu("mainmenu1");
    overlay.notice("oa_box_found_install", "Game folder found", "Games", true);
    OA_CHECK(overlay.key(settings::Key::right));
    OA_CHECK(overlay.key(settings::Key::enter));
    overlay.open_menu("mainmenu1");
    OA_CHECK(!overlay.take_folder_request());
    overlay.notice(
        "oa_box_iron_plague_missing", "The Iron Plague is not installed", "Creon is unavailable."
    );
    OA_CHECK(overlay.key(settings::Key::enter));
    OA_CHECK(!overlay.modal());
    OA_CHECK(!overlay.take_folder_request());
    // The switch prompt following a notice must still be centred and
    // must not treat Play as another request to open a folder.
    OA_CHECK(overlay.touch(36, 444));
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_confirm_switch");
    const auto& prompt = overlay.controls();
    OA_CHECK(prompt.controls.size() == 3 && !prompt.items.empty());
    if (prompt.controls.size() == 3 && !prompt.items.empty()) {
        const auto face = prompt.items.front().rect;
        const auto play = prompt.controls[1].rect;
        const auto x = (640 - face.width) / 2 + play.x + play.width / 2;
        const auto y = (480 - face.height) / 2 + play.y + play.height / 2;
        OA_CHECK(overlay.touch(x, y));
        OA_CHECK(overlay.release(x, y));
        OA_CHECK(!overlay.modal());
        OA_CHECK(!overlay.take_folder_request());
    }
    game_switch::set_switch_hooks({});
    OA_CHECK(overlay.open_settings());
    OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
    OA_CHECK(overlay.key(settings::Key::escape));
    OA_CHECK(!overlay.modal());
}

void settings_sections_on_both_menus() {
    namespace stored = oa::ui::engine_settings::key;
    namespace languages = oa::data::languages;
    namespace settings = oa::ui::settings;
    namespace game_switch = oa::ui::game_switch;
    namespace prefs = oa::platform::preferences;
    const settings::Discovery automatic{.interactive = true, .found_kingdoms = true};
    OA_CHECK(automatic.start_kingdoms());
    for (auto member :
         {&settings::Discovery::interactive,
          &settings::Discovery::forced,
          &settings::Discovery::remembered,
          &settings::Discovery::explicit_folder,
          &settings::Discovery::has_ta,
          &settings::Discovery::found_kingdoms}) {
        auto other = automatic;
        other.*member = !(other.*member);
        OA_CHECK(!other.start_kingdoms());
    }
    const auto folder = oa::test::make_scratch_directory("kingdoms-settings");
    for (auto menu : {"mainmenu", "mainmenu1"}) {
        const auto profile = folder / menu;
        prefs::save(profile, {{"untouched", "kept"}});
        game_switch::SwitchHooks hooks;

        struct Host {
            const std::filesystem::path& profile;
            languages::InterfaceText catalogue{};
            std::vector<game_switch::GameShown> choices{};
            std::string picked{};
            std::string error{};
        } host{profile};

        OA_CHECK(host.catalogue.add("[Open Annihilation settings]{de=Einstellungen;}"));
        hooks.context = &host;
        hooks.accept_settings = [](void* p,
                                   const oa::ui::engine_settings::EngineSettings& chosen,
                                   bool restored) {
            auto& shell = *static_cast<Host*>(p);
            auto stored = settings::read_kingdoms_settings(prefs::load(shell.profile), {});
            (void)settings::accept_kingdoms_settings(shell.profile, stored, chosen, restored, {});
            languages::set_interface_language(
                &shell.catalogue, languages::chosen_language(chosen.language, languages::english())
            );
        };
        hooks.request.profile = &profile;
        hooks.request.playing = game_switch::GameShown::kingdoms;
        hooks.request.both_installed = true;
        game_switch::set_switch_hooks(hooks);
        settings::Overlay overlay;
        // What the host says of a window at the menu's own size.
        overlay.window = {{{640, 480}, {800, 600}}, {{640, 480}}};
        overlay.open_menu(menu);
        OA_CHECK(!overlay.escape_opens_menu());
        OA_CHECK(overlay.touch(604, 36));
        OA_CHECK(!overlay.escape_opens_menu());
        const auto control = [&](const std::string& name) {
            for (const auto& c : overlay.controls().controls)
                if (c.name == name)
                    return c;
            std::fprintf(stderr, "Missing control %s\n", name.c_str());
            OA_CHECK(false);
            return oa::ui::kit::Control{};
        };
        const oa::test::OverlayPointer pointer{overlay};
        const auto press = [&](const std::string& name) { OA_CHECK(pointer.press(name)); };
        const auto choose = [&](const char* row, const char* item) {
            OA_CHECK(pointer.choose(row, item));
        };
        // The sections both games share come first, then Kingdoms' own.
        OA_CHECK(control("settings.nav.controls").checked);
        for (auto page :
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
              "mods",
              "common"}) {
            const auto nav = std::string("settings.nav.") + page;
            press(nav);
            OA_CHECK(control(nav).checked);
            OA_CHECK(std::string_view(overlay.screen().id) == "oa_settings");
        }
        press("settings.nav.user-interface");
        OA_CHECK(!control("settings.escape-opens-menu").checked);
        press("settings.escape-opens-menu");
        OA_CHECK(control("settings.escape-opens-menu").checked);
        press("settings.ok");
        OA_CHECK(!overlay.modal());
        OA_CHECK(overlay.escape_opens_menu());
        settings::Overlay reopened;
        reopened.open_menu(menu);
        OA_CHECK(reopened.escape_opens_menu());
        const auto saved = prefs::load(profile);
        OA_CHECK(
            (saved ==
             prefs::Values{{"untouched", "kept"}, {std::string(stored::escape_opens_menu), "1"}})
        );
        OA_CHECK(overlay.open_settings());
        OA_CHECK(control("settings.nav.user-interface").checked);
        OA_CHECK(control("settings.escape-opens-menu").checked);
        press("settings.escape-opens-menu");
        OA_CHECK(overlay.key(settings::Key::escape));
        OA_CHECK(prefs::load(profile) == saved);
        OA_CHECK(overlay.open_settings());
        OA_CHECK(control("settings.escape-opens-menu").checked);
        press("settings.nav.mods");
        OA_CHECK(!control("settings.mods.profile").name.empty());
        press("settings.mods.open");
        OA_CHECK(overlay.take_folder_request() && overlay.folder_name() == "Mods");
        press("settings.nav.common");
        for (auto name : {"saves", "screenshots", "recordings", "mods"}) {
            press(std::string("settings.common.") + name);
            OA_CHECK(overlay.take_folder_request());
            OA_CHECK(oa::kingdoms::ui::screens_mainmenu::same_name(overlay.folder_name(), name));
        }
        // The shared page's buttons open the same folders.
        press("settings.nav.system");
        for (int part = 0; auto name : {"saves", "screenshots", "mods"}) {
            OA_CHECK(pointer.press("settings.user-folder", part++, 3));
            OA_CHECK(overlay.take_folder_request());
            OA_CHECK(oa::kingdoms::ui::screens_mainmenu::same_name(overlay.folder_name(), name));
        }
        const auto available = [&](std::string_view name) {
            return oa::test::overlay_control(overlay, name).has_value();
        };
        OA_CHECK(!available("settings.common.record"));
        // Both games record by the one setting on the shared page.
        press("settings.nav.replays");
        OA_CHECK(control("settings.record-games").checked);
        press("settings.record-games");
        press("settings.ok");
        OA_CHECK(!oa::app::replays_record_setting(prefs::load(profile)));
        OA_CHECK(overlay.open_settings());
        OA_CHECK(!control("settings.record-games").checked);
        using Key = settings::Key;
        press("settings.nav.graphics");
        for (auto [item, caption] :
             {std::pair{"hardware-2d", "Hardware 2D"}, {"software", "Software"}}) {
            choose("settings.renderer", item);
            OA_CHECK(control("settings.renderer").text == caption);
        }
        press("settings.native-density");
        press("settings.vertical-sync");
        // The middle of the slider's 30 to 120.
        press("settings.max-frame-rate");
        OA_CHECK(control("settings.max-frame-rate").text == "75 fps");
        // With no size stored, the slider shows the window's own.
        OA_CHECK(control("settings.screen-size").text == "640 x 480");
        OA_CHECK(!overlay.take_screen_size());
        press("settings.screen-size");
        for (int i = 0; i < 8; ++i)
            OA_CHECK(overlay.key(Key::left));
        OA_CHECK(control("settings.screen-size").text == "Desktop");
        press("settings.nav.user-interface");
        choose("settings.menu-scaling", "whole-steps");
        choose("settings.window-frame", "always-shown");
        press("settings.nav.language");
        choose("settings.language", "de");
        OA_CHECK(overlay.frame_wait_ms() == 8);
        OA_CHECK(!overlay.display().framed);
        press("settings.ok");
        OA_CHECK(overlay.take_language_change());
        OA_CHECK(overlay.frame_wait_ms() == 13);
        // The host takes the size the slider was moved to, once.
        OA_CHECK(overlay.take_screen_size() == oa::ui::engine_settings::desktop_screen_size);
        OA_CHECK(!overlay.take_screen_size());
        OA_CHECK(overlay.display().native_density);
        OA_CHECK(overlay.display().sync);
        OA_CHECK(overlay.display().framed);
        OA_CHECK(overlay.display().scaling == oa::ui::engine_settings::MenuScaling::whole_steps);
        (void)overlay.hover(604, 36);
        OA_CHECK(overlay.help_text() == "Einstellungen");
        languages::set_interface_language(nullptr, languages::english());
        const auto changed = prefs::load(profile);
        OA_CHECK(std::strcmp(oa::kingdoms::ui::language::active_word(), "english") == 0);
        OA_CHECK(
            std::strcmp(
                oa::kingdoms::ui::language::resolve_run(nullptr, "de", "english"), "german"
            ) == 0
        );
        // Each choice is under the one key both games read.
        OA_CHECK(
            (changed == prefs::Values{
                            {"untouched", "kept"},
                            {std::string(stored::escape_opens_menu), "1"},
                            {std::string(stored::language), "de"},
                            {std::string(stored::max_frame_rate), "75"},
                            {std::string(stored::menu_scaling), "whole-steps"},
                            {std::string(stored::native_density), "1"},
                            {std::string(stored::replays_record), "off"},
                            {std::string(stored::vertical_sync), "1"},
                            {std::string(stored::window_frame), "always-shown"},
                        })
        );
        OA_CHECK(overlay.open_settings());
        press("settings.nav.graphics");
        OA_CHECK(control("settings.vertical-sync").checked);
        press("settings.restore-defaults");
        OA_CHECK(!control("settings.vertical-sync").checked);
        press("settings.cancel");
        OA_CHECK(!overlay.modal());
        OA_CHECK(prefs::load(profile) == changed);
        OA_CHECK(overlay.open_settings());
        OA_CHECK(control("settings.vertical-sync").checked);
        press("settings.nav.games");
        press("settings.games.open");
        OA_CHECK(overlay.take_folder_request() && overlay.folder_name().empty());
        press("settings.games.play");
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_confirm_switch");
        OA_CHECK(overlay.key(settings::Key::escape));
        OA_CHECK(std::string_view(overlay.screen().id) == menu);
        overlay.details = {"Kingdoms", "TA", true, true};
        OA_CHECK(overlay.open_settings());
        press("settings.games.open");
        OA_CHECK(overlay.take_folder_request() && !overlay.other_folder());
        press("settings.games.atlas");
        OA_CHECK(overlay.take_atlas_request());
        OA_CHECK(!overlay.take_folder_request());
        // These links are below the fold of the smaller canvas.
        press("settings.games.ta-open");
        OA_CHECK(overlay.take_folder_request() && overlay.other_folder());
        press("settings.games.library");
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_library");
        if (std::string_view(menu) == "mainmenu1") {
            // A new folder notice points at Kingdoms even if the last
            // folder opened from Games belonged to Total Annihilation.
            overlay.notice("oa_box_found_install", "Game folder found", "Kingdoms", true);
            OA_CHECK(overlay.key(Key::right));
            OA_CHECK(overlay.key(Key::enter));
            OA_CHECK(overlay.take_folder_request() && overlay.folder_name().empty());
        } else {
            overlay.open_menu(menu);
        }
        OA_CHECK(!overlay.other_folder());
        hooks.choose_folder = [](void* p, game_switch::GameShown game, std::string& error) {
            auto& shell = *static_cast<Host*>(p);
            shell.choices.push_back(game);
            error = shell.error;
            return shell.picked;
        };
        // A lock removes the routes, including the locator for a missing game.
        hooks.request.both_installed = false;
        overlay.details.other.clear();
        for (const bool command : {false, true}) {
            hooks.request.command_line_chose = command;
            hooks.request.during_match = !command;
            game_switch::set_switch_hooks(hooks);
            overlay.open_menu(menu);
            OA_CHECK(overlay.open_settings());
            OA_CHECK(!available("settings.games.change"));
            OA_CHECK(!available("settings.games.locate"));
            OA_CHECK(!available("settings.games.play"));
            press("settings.cancel");
        }
        OA_CHECK(host.choices.empty());
        hooks.request.command_line_chose = false;
        hooks.request.during_match = false;
        hooks.request.phone = std::string_view(menu) == "mainmenu";
        game_switch::set_switch_hooks(hooks);
        overlay.open_menu(menu);
        OA_CHECK(overlay.open_settings());
        // First cancel both choices without touching either game.
        press("settings.games.change");
        OA_CHECK(overlay.modal() && !overlay.switching());
        OA_CHECK(overlay.details.folder == "Kingdoms");
        press("settings.games.locate");
        OA_CHECK(overlay.modal() && overlay.details.other.empty());
        OA_CHECK(host.choices.size() == 2);
        if (host.choices.size() == 2) {
            OA_CHECK(host.choices[0] == game_switch::GameShown::kingdoms);
            OA_CHECK(host.choices[1] == game_switch::GameShown::totala);
        }
        OA_CHECK(prefs::load(profile) == changed);
        host.error = "Not a game";
        press("settings.games.locate");
        OA_CHECK(std::string_view(overlay.screen().id) == "oa_box_folder_error");
        OA_CHECK(overlay.key(Key::enter));
        OA_CHECK(!overlay.modal() && overlay.details.other.empty());
        // A successful Locate exposes the switch and the other installation.
        host.error.clear();
        host.picked = "Found TA";
        OA_CHECK(overlay.open_settings());
        press("settings.games.locate");
        OA_CHECK(!overlay.modal() && !overlay.switching());
        OA_CHECK(overlay.details.other == "Found TA");
        OA_CHECK(overlay.screen().control_count == 3);
        OA_CHECK(overlay.open_settings());
        host.picked = "Other TA";
        press("settings.games.ta-change");
        OA_CHECK(!host.choices.empty() && host.choices.back() == game_switch::GameShown::totala);
        OA_CHECK(overlay.details.other == "Other TA" && !overlay.switching());
        OA_CHECK(overlay.open_settings());
        host.picked = "Other Kingdoms";
        press("settings.games.change");
        OA_CHECK(!host.choices.empty() && host.choices.back() == game_switch::GameShown::kingdoms);
        OA_CHECK(overlay.switching());
        game_switch::set_switch_hooks({});
    }
    std::filesystem::remove_all(folder);
}

void the_hit_boxes_take_their_far_edges() {
    MenuInput menu(main_menu());
    // PlayStory's box is 289,217 62x168.
    (void)menu.handle(move(289, 217));
    OA_CHECK(menu.hover_name() == "PlayStory");
    (void)menu.handle(move(351, 385));
    OA_CHECK(menu.hover_name() == "PlayStory");
    (void)menu.handle(move(352, 385));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(288, 217));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(289, 216));
    OA_CHECK(menu.hover_name() == "MainMenu");
    // PlayPlayer 487,216 63x157; Credits 124,42 71x130.
    (void)menu.handle(move(550, 373));
    OA_CHECK(menu.hover_name() == "PlayPlayer");
    (void)menu.handle(move(551, 373));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(124, 42));
    OA_CHECK(menu.hover_name() == "Credits");
    (void)menu.handle(move(123, 42));
    OA_CHECK(menu.hover_name() == "MainMenu");
    // Exit's rectangle is 68,407 39x51.
    (void)menu.handle(move(107, 458));
    OA_CHECK(menu.hover_name() == "Exit");
    (void)menu.handle(move(108, 458));
    OA_CHECK(menu.hover_name() == "MainMenu");
    (void)menu.handle(move(67, 407));
    OA_CHECK(menu.hover_name() == "MainMenu");
}

void exit_is_pressed_while_held_and_ends_the_game_when_let_go_over_it() {
    MenuInput menu(main_menu());
    (void)menu.handle(move(87, 432));
    OA_CHECK(menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 1);
    OA_CHECK(menu.sounds() == std::vector<std::string>{"previous.wav"});
    OA_CHECK(!menu.quit());
    // Dragged off, it shows itself resting; back over it, pressed again.
    OA_CHECK(menu.handle(move(300, 300)));
    OA_CHECK(menu.state(exit_button) == 2);
    OA_CHECK(menu.handle(move(70, 409)));
    OA_CHECK(menu.state(exit_button) == 1);
    // The help line stays while the button holds the pointer.
    OA_CHECK(menu.help_text() == "Exit to the system");
    OA_CHECK(menu.handle(release(70, 409)));
    OA_CHECK(menu.state(exit_button) == 2);
    OA_CHECK(menu.quit());
    OA_CHECK(menu.take_reports() == std::vector<std::string>{"Exit was clicked: the game ends."});
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK((menu.sounds() == std::vector<std::string>{"previous.wav", "Default"}));
}

/// Checks the disabled click, repeated presses, drag and release with unchanged faces.
void plain_buttons_repaint_only_when_the_face_or_help_changes() {
    gui::Widget root = main_menu();
    // A disabled click still uses the first sound when there are no faces.
    root.children[exit_button].state = 0;
    root.children[exit_button].state_count = 0;
    MenuInput menu(root);
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(!menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 0);
    OA_CHECK(menu.sounds() == std::vector<std::string>{"Default"});

    // A disabled press leaves the pointer free to hover Options while held.
    OA_CHECK(menu.handle(move(553, 434)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(!menu.handle(release(553, 434)));
    OA_CHECK(!menu.quit());

    OA_CHECK(menu.handle(press(553, 434)));
    OA_CHECK(!menu.handle(press(553, 434)));
    OA_CHECK(!menu.handle(move(554, 434)));
    OA_CHECK(menu.state(options) == 1);
    OA_CHECK((menu.sounds() == std::vector<std::string>{"Default", "menubutton.wav"}));

    // Dragging outside leaves the help alone until capture is released.
    OA_CHECK(menu.handle(move(87, 432)));
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(!menu.handle(move(88, 432)));
    OA_CHECK(menu.hover_name() == "Options");
    OA_CHECK(!menu.handle(release(88, 432)));
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(menu.handle(move(88, 432)));
    OA_CHECK(menu.hover_name() == "Exit");
    OA_CHECK(menu.sounds().size() == 2);
}

/// A short row cannot borrow the next control's data as a sound handle.
void missing_button_sounds_are_silent() {
    gui::Widget root = main_menu();
    root.children[exit_button].sounds.resize(1);
    MenuInput menu(root);
    OA_CHECK(menu.handle(press(87, 432)));
    OA_CHECK(menu.state(exit_button) == 1);
    OA_CHECK(menu.sounds().empty());
    OA_CHECK(menu.handle(release(87, 432)));
    OA_CHECK(menu.quit() && menu.sounds().empty());
}

void resume_returns_from_pause_only_on_release() {
    auto root = main_menu();
    for (auto name : {"Resume", "Ok", "Cancel", "MainMenu", "Previous"}) {
        root.children[options].name = span(name);
        MenuInput menu(root);
        (void)menu.handle(move(553, 434));
        OA_CHECK(menu.handle(press(553, 434)));
        OA_CHECK(menu.take_action() == MenuAction::none);
        OA_CHECK(menu.handle(release(553, 434)));
        OA_CHECK(menu.take_action() == MenuAction::previous);
        OA_CHECK(menu.take_action() == MenuAction::none);
        OA_CHECK(!menu.quit());
        OA_CHECK(menu.take_reports().empty());
    }
    root.name = span("F2Menu");
    root.children[options].name = span("Resume");
    MenuInput menu(root);
    (void)menu.handle(move(553, 434));
    OA_CHECK(menu.handle(press(553, 434)));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.handle(release(553, 434)));
    OA_CHECK(menu.take_action() == MenuAction::previous);
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.take_reports().empty());
}

void a_button_let_go_off_it_does_nothing() {
    MenuInput menu(main_menu());
    (void)menu.handle(move(553, 434));
    (void)menu.handle(press(553, 434));
    OA_CHECK(menu.state(options) == 1);
    (void)menu.handle(move(10, 10));
    OA_CHECK(menu.state(options) == 2);
    (void)menu.handle(release(10, 10));
    OA_CHECK(menu.state(options) == 2);
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.sounds() == std::vector<std::string>{"menubutton.wav"});
    // Exit let go off it does not end the game either.
    (void)menu.handle(press(87, 432));
    (void)menu.handle(release(200, 432));
    OA_CHECK(!menu.quit());
    OA_CHECK(menu.state(exit_button) == 2);
    // A release with nothing pressed does nothing.
    OA_CHECK(!menu.handle(release(87, 432)));
    OA_CHECK(!menu.quit());
}

void panel_constructors_and_movie_pauses() {
    using namespace oa::kingdoms::app;
    using stand_in::window;
    const auto folder = oa::test::make_scratch_directory("main-menu-panels");
    const auto data = folder / "gamedata";
    std::filesystem::create_directories(data);
    const auto files = folder / "guis";
    std::filesystem::create_directories(files);
    std::ofstream(files / "LoadScreen.gui")
        << stand_in::picture_menu_text(0, 0, 640, 480, 0, "Load.gaf", "Backdrop");
    std::filesystem::create_directories(folder / "anims");
    const auto image = [&](const char* name, const std::vector<uint8_t>& bytes) {
        std::ofstream(folder / "anims" / name, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
    };
    image("load.gaf", stand_in::gaf_file("Backdrop", {{1, 1, 0, 0, 0, {1}}}));
    image("load.pcx", stand_in::palette_picture({{1, 0, 0, 0}}));
    const auto check_sides = [&](const char* sides) {
        std::ofstream(data / "sidedata.tdf") << sides;
        std::ostringstream report;
        oa::AssetStore game(folder);
        oa::kingdoms::present::surface::Frame loading(640, 480);
        BattleKeyboard keyboard{};
        bool completed{};
        const oa::formats::ota::MapMarker second{};
        // A local skirmish names the match from the ground file. The stand-in
        // supplies a short stem so the side and movement checks still run.
        return check_match(
            keyboard,
            game,
            "Stand.tnt",
            {},
            {},
            {},
            {},
            &second,
            640,
            480,
            0,
            loading,
            nullptr,
            report,
            completed,
            {},
            {},
            nullptr,
            {}
        );
    };
    OA_CHECK(check_sides("[SIDE0]{name=ARAMON;}") == "The two skirmish sides are missing.");
    OA_CHECK(
        check_sides("[SIDE0]{name=ARAMON;}[SIDE1]{name=VERUNA;}") ==
        "Could not read the movement classes."
    );
    std::ofstream(files / "options.gui")
        << window("Options", 640, 480, 2) << ' '
        << stand_in::button_control("Interface", 0, 0, 40, 16, "Knobs.gaf", "Knob") << ' '
        << window("PlaceHolderForOptionPages", 300, 220, 0);
    const auto browser = [&](bool focused) {
        auto list = window("GameList", 240, 200, 0);
        if (focused)
            list.replace(list.find(" 1 1 0 0 3 "), 11, " 1 1 1 0 3 ");
        std::ofstream(files / "selectgame.gui")
            << window("SelectGame", 640, 480, 3) << ' ' << window("Name", 112, 16, 0) << ' ' << list
            << ' ' << window("GameInfoTemplate", 45, 15, 0);
    };
    browser(false);
    auto book_window = window("Book", 640, 480, 0);
    book_window.replace(book_window.find(" 1 1 0 0 3 "), 11, " 1 1 1 0 3 ");
    std::ofstream(files / "bod.gui") << book_window;
    std::ofstream(files / "playerdialogue.gui") << window("PlayerDialogue", 300, 240, 0);
    std::ofstream(files / "playercampaigndialogue.gui")
        << window("PlayerCampaignDialogue", 480, 320, 1) << ' '
        << window("PlayerEditName", 200, 16, 0);
    const auto battle = [&](bool reverse) {
        const auto button = window("Options", 60, 20, 0);
        const auto start = window("StartLocations", 20, 20, 0);
        auto room = window("Battle", 640, 480, 7);
        room.replace(0, 7, "0 2 9 17");
        std::ofstream(files / "battlemenusingle.gui")
            << room << ' ' << (reverse ? start : button) << ' ' << window("MaxUnits", 150, 10, 0)
            << ' ' << (reverse ? button : start) << ' ' << window("Mapping", 20, 20, 0) << ' '
            << window("ViewOptions", 60, 20, 0) << ' ' << window("LoadSkirmish", 60, 20, 0) << ' '
            << stand_in::static_control("NumberOfUnits", 0, 0, 80, 20, "Test", "0");
    };
    battle(false);
    oa::kingdoms::platform::Options options;
    options.restore({
        {"GameOptions\\FavoriteUser", "Ada"},
        {"GameOptions\\FavoriteCampaign", "Book of Darien"},
        {"Skirmish_GameOptions\\FavoriteUnitsPerPlayer", "318"},
        {"Skirmish_GameOptions\\RandomStartLocations", "1"},
    });
    {
        oa::AssetStore store(folder);
        MenuPanels panels(store, options);
        oa::kingdoms::KingdomsGame game{};
        Campaign campaign(store, game);
        Campaign::Progress accounts;
        accounts[{"Ada", "book of darien.tdf"}] = 1;
        const auto refresh = [&](bool multiple) {
            campaign.books.resize(multiple ? 2 : 1);
            campaign.books.front().title = "Book of Darien";
            if (multiple)
                campaign.books.back().title = "The Iron Plague";
            return panels.refresh_book(campaign, accounts);
        };
        OA_CHECK(refresh(false).empty());
        const auto root = main_menu();
        MenuInput input(root, nullptr, &panels);
        const auto choose = [&](int x, int y) {
            (void)input.handle(press(x, y));
            (void)input.handle(release(x, y));
            auto selection = input.take_selection();
            OA_CHECK(panels.problem.empty());
            return selection;
        };
        OA_CHECK(choose(553, 434).destination == menu::Destination::options);
        OA_CHECK(panels.root && panels.root->children.size() == 2);
        if (panels.root && panels.root->children.size() == 2) {
            const auto& controls = panels.root->children;
            OA_CHECK(controls[0].state == 1);
            OA_CHECK(controls[0].width == 40 && controls[0].height == 16);
            OA_CHECK(controls[1].state_count == 1 && controls[1].enabled == 1);
        }
        for (bool focused : {false, true}) {
            browser(focused);
            OA_CHECK(choose(518, 300).destination == menu::Destination::opponent);
            OA_CHECK(panels.root && panels.root->children.size() == 3);
            if (panels.root && panels.root->children.size() == 3) {
                const auto& controls = panels.root->children;
                OA_CHECK(controls[1].enabled == 1);
                OA_CHECK((controls[1].active != 0) == focused);
                const auto& tint = controls[1].selected_colour;
                OA_CHECK(tint.kind == 3);
                OA_CHECK(tint.component[0] == 100 && tint.component[1] == 190);
                OA_CHECK(tint.component[2] == 175 && tint.component[3] == 90);
                OA_CHECK(!controls[2].hittable && !controls[2].enabled);
            }
        }
        OA_CHECK(choose(121, 298).destination == menu::Destination::machine);
        OA_CHECK(panels.root && panels.root->name.text == "Battle");
        for (bool reverse : {false, true}) {
            battle(reverse);
            oa::kingdoms::netgame::lobby::BattleRoomMenu room{};
            panels.open(menu::Destination::machine, &room, 0, 0);
            OA_CHECK(panels.take().destination == menu::Destination::machine);
            OA_CHECK(room.panel.window.left == 9 && room.panel.window.top == 17);
            OA_CHECK(room.panel.window.width == 640 && room.panel.window.height == 480);
            OA_CHECK(room.options.live == 0 && room.options.held == 0);
            OA_CHECK(refresh(true).empty());
            OA_CHECK(room.options.picture[1] == (reverse ? 1u : 3u));
            OA_CHECK(room.options.picture[2] == 4 && room.options.picture[10] == 2);
            OA_CHECK(room.options.picture[11] == 7 && room.options.picture[0] == 0);
            // The help strings reuse the released file and stream storage.
            // Neither list sentinel may be reused by the screen loader.
            OA_CHECK(room.panel.enter.characters == room.lists.head + 1);
            OA_CHECK(room.panel.escape.characters == room.lists.head + 2);
            OA_CHECK(room.lists.head != room.lists.nil);
            OA_CHECK(panels.root && panels.root->children.size() == 7);
            if (panels.root && panels.root->children.size() == 7) {
                const auto& controls = panels.root->children;
                OA_CHECK(controls[reverse ? 0 : 2].state == 4);
                OA_CHECK(controls[3].state == 3);
                OA_CHECK(controls[1].maximum == 1480 && controls[1].value == 298);
                OA_CHECK(!controls[4].enabled && controls[5].enabled);
                OA_CHECK(controls[6].texts.at(1).text.text == "318");
            }
        }
        // A room can name its units field without supplying a caption.
        std::ofstream(files / "battlemenusingle.gui")
            << window("Battle", 640, 480, 1) << ' ' << window("NumberOfUnits", 80, 20, 0);
        OA_CHECK(choose(121, 298).destination == menu::Destination::machine);
        OA_CHECK(panels.root && panels.root->children.at(0).texts.empty());
        panels.story = 7;
        OA_CHECK(choose(320, 300).destination == menu::Destination::book);
        OA_CHECK(panels.root && panels.root->name.text == "Book");
        OA_CHECK(panels.story == 0 && panels.played == 0 && panels.paused);
        panels.finish_movie();
        OA_CHECK(!panels.paused && panels.played == 1);
        OA_CHECK(refresh(false) == "guis/playerdialogue.gui");
        OA_CHECK(campaign.chooser && campaign.chooser->name.text == "PlayerDialogue");
        OA_CHECK(campaign.player.empty());
        OA_CHECK(refresh(false).empty());
        OA_CHECK(choose(320, 300).movie.empty());
        OA_CHECK(refresh(true) == "guis/playercampaigndialogue.gui");
        OA_CHECK(campaign.chooser && campaign.chooser->name.text == "PlayerCampaignDialogue");
        OA_CHECK(campaign.player == "Ada" && campaign.choices.selection == 0);
        campaign.player = "Other";
        campaign.choices.selection = 1;
        OA_CHECK(refresh(true).empty());
        OA_CHECK(campaign.player == "Other" && campaign.choices.selection == 1);
        for (const int mode : {0, 1}) {
            oa::kingdoms::ui::frontend::BookScreen book{};
            book.pending = 27;
            book.mode = 42;
            panels.open(menu::Destination::book, &book, mode, 0);
            OA_CHECK(panels.take().destination == menu::Destination::book);
            OA_CHECK(book.window.active == 1);
            OA_CHECK(panels.story == 0 && book.pending == 1 && book.mode == mode);
            OA_CHECK(refresh(false) == "guis/playerdialogue.gui");
            OA_CHECK(book.pending == 0 && book.mode == mode);
            OA_CHECK(refresh(true).empty());
        }
        OA_CHECK(choose(159, 107).movie == "Movies\\Credits.bik");
        OA_CHECK(panels.paused);
        panels.finish_movie();
        OA_CHECK(!panels.paused && panels.played == 1);
        // The campaign chooser needs room for a terminator. Never offer a
        // truncated name that could select a different saved player.
        for (const auto length : {255u, 256u}) {
            const std::string name(length, 'A');
            accounts[{name, "book of darien.tdf"}] = 1;
            options.restore({{"GameOptions\\FavoriteUser", name}});
            OA_CHECK(choose(320, 300).movie.empty());
            OA_CHECK(refresh(true) == "guis/playercampaigndialogue.gui");
            OA_CHECK(campaign.chooser && campaign.chooser->children.size() == 1);
            OA_CHECK(campaign.player == (length == 255 ? name : ""));
            OA_CHECK(refresh(true).empty());
        }
        // A stale preference does not create a player or select an unrelated book.
        options.restore(
            {{"GameOptions\\FavoriteUser", "Absent"}, {"GameOptions\\FavoriteCampaign", "Lost"}}
        );
        campaign.player = "Ada";
        campaign.choices.selection = 1;
        OA_CHECK(choose(320, 300).movie.empty());
        OA_CHECK(refresh(true) == "guis/playercampaigndialogue.gui");
        OA_CHECK(campaign.player.empty() && campaign.choices.selection == 0);
        options.restore({{"GameOptions\\FavoriteCampaign", "The Iron Plague"}});
        OA_CHECK(choose(320, 300).movie.empty());
        OA_CHECK(refresh(true) == "guis/playercampaigndialogue.gui");
        OA_CHECK(campaign.player.empty() && campaign.choices.selection == 1);
        // A failed player dialog leaves the book in place. The request is
        // still consumed, so refreshing again cannot reopen it.
        std::ofstream(files / "playerdialogue.gui") << "invalid";
        OA_CHECK(choose(320, 300).movie.empty());
        OA_CHECK(refresh(false) == "guis/playerdialogue.gui");
        OA_CHECK(panels.problem == "Cannot read guis/playerdialogue.gui");
        OA_CHECK(panels.root && panels.root->name.text == "Book");
        OA_CHECK(refresh(false).empty());
        std::ofstream(files / "playerdialogue.gui").close();
        OA_CHECK(choose(320, 300).movie.empty());
        OA_CHECK(refresh(false) == "guis/playerdialogue.gui");
        OA_CHECK(panels.problem == "Cannot read guis/playerdialogue.gui");
        OA_CHECK(refresh(false).empty());
        // An empty screen file has no root for the incoming book.
        std::ofstream(files / "bod.gui").close();
        oa::kingdoms::ui::frontend::BookScreen empty{};
        panels.open(menu::Destination::book, &empty, 0, 0);
        OA_CHECK(panels.problem == "Cannot read guis/bod.gui");
        OA_CHECK(!panels.root && refresh(false).empty());
    }
    std::filesystem::remove_all(folder);
}

// Setup arrows and thumbs take capture on the down event. A neighbouring
// command button still waits for release.
void setup_buttons() {
    auto root = main_menu();
    root.children.clear();
    for (auto name : {"incbutton", "decbutton", "sbutton", "Cancel"}) {
        auto button = control(gui::Kind::button, name, 10, 10, 21, 22, 2, 3, {}, "");
        button.hittable = 1;
        root.children = {button};
        MenuInput menu(root, nullptr, nullptr, nullptr, false, {}, {}, true);
        (void)menu.handle(press(18, 18));
        const auto down = menu.take_setup_child();
        (void)menu.handle(release(18, 18));
        const auto up = menu.take_setup_child();
        if (std::string_view(name) == "Cancel")
            OA_CHECK(!down && up == 0);
        else
            OA_CHECK(down == 0 && !up);
    }
}

void the_screen_receives_the_other_controls() {
    MenuInput menu(main_menu());
    (void)menu.handle(press(553, 434));
    (void)menu.handle(release(553, 434));
    OA_CHECK(menu.take_choice() == "Options");
    // A movie button acts when pressed inside its hit box, before the release.
    (void)menu.handle(press(320, 300));
    OA_CHECK(menu.take_action() == MenuAction::story);
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(!menu.handle(release(320, 300)));
    // The press names PlayStory as well as opening the story. Taking it leaves nothing.
    OA_CHECK(menu.take_choice() == "PlayStory");
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.state(play_story) == 4);
    // Inside its rectangle but outside its box, a press reaches no button.
    (void)menu.handle(press(250, 210));
    (void)menu.handle(release(250, 210));
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(121, 298));
    OA_CHECK(menu.take_action() == MenuAction::setup);
    (void)menu.handle(release(121, 298));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(518, 300));
    OA_CHECK(menu.take_action() == MenuAction::multiplayer);
    (void)menu.handle(release(518, 300));
    OA_CHECK(menu.take_action() == MenuAction::none);
    OA_CHECK(menu.take_reports().empty());
    (void)menu.handle(press(159, 107));
    OA_CHECK(menu.take_choice() == "Credits");
    OA_CHECK(menu.take_choice().empty());
    (void)menu.handle(release(159, 107));
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(!menu.quit());
    OA_CHECK(
        (menu.sounds() ==
         std::vector<std::string>{
             "menubutton.wav", "single.wav", "skirmish.wav", "Default", "multi.wav", "Default"
         })
    );
}

/// Only an installed dialog can be requested, and a request is consumed once.
void information_request() {
    auto root = main_menu();
    root.children[options].name = span("GameInfo");
    MenuInput menu(root);
    (void)menu.handle(press(553, 434));
    (void)menu.handle(release(553, 434));
    OA_CHECK(!menu.take_information());
    menu.enable_options();
    (void)menu.handle(press(553, 434));
    OA_CHECK(!menu.take_information());
    (void)menu.handle(release(553, 434));
    OA_CHECK(!menu.take_options());
    OA_CHECK(menu.take_information());
    OA_CHECK(!menu.take_information());
    menu.point(150, 267);
    OA_CHECK(menu.pointer_x() == 150 && menu.pointer_y() == 267);
}

void each_choice_opens_its_screen() {
    oa::kingdoms::ui::screens_mainmenu::MenuSession owner;
    MenuInput menu(main_menu(), nullptr, &owner);
    (void)menu.handle(press(553, 434));
    (void)menu.handle(release(553, 434));
    OA_CHECK(menu.take_choice() == "Options");
    OA_CHECK(menu.take_selection().panel == "guis/options.gui");
    // Movie buttons act on the press, before release.
    (void)menu.handle(press(320, 300));
    OA_CHECK(menu.take_action() == MenuAction::story);
    OA_CHECK(menu.take_action() == MenuAction::none);
    const auto first = menu.take_selection();
    OA_CHECK(menu.take_choice() == "PlayStory");
    OA_CHECK(owner.paused);
    OA_CHECK(owner.played == 0);
    owner.finish_movie();
    OA_CHECK(!owner.paused);
    OA_CHECK(owner.played == 1);
    OA_CHECK(owner.story == 0);
    OA_CHECK(first.panel == "guis/bod.gui");
    OA_CHECK(first.movie == "Movies\\intro.bik");
    OA_CHECK(!menu.handle(release(320, 300)));
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.state(play_story) == 4);
    // Inside its rectangle but outside its box, a press reaches no button.
    (void)menu.handle(press(250, 210));
    (void)menu.handle(release(250, 210));
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(menu.take_selection().panel.empty());
    for (const auto& [x, y, panel, movie] : {
             std::tuple{121, 298, "guis/battlemenusingle.gui", ""},
             std::tuple{518, 300, "guis/selectgame.gui", ""},
             std::tuple{159, 107, "", "Movies\\Credits.bik"},
         }) {
        (void)menu.handle(press(x, y));
        const auto choice = menu.take_selection();
        OA_CHECK(
            menu.take_action() == (x == 121   ? MenuAction::setup
                                   : x == 518 ? MenuAction::multiplayer
                                              : MenuAction::none)
        );
        OA_CHECK(
            menu.take_choice() == (x == 121   ? "PlayComputer"
                                   : x == 518 ? "PlayPlayer"
                                              : "Credits")
        );
        OA_CHECK(owner.paused == !choice.movie.empty());
        owner.finish_movie();
        // The destination took the up event. On return, moving onto another
        // button must update help without pressing or activating that button.
        (void)menu.handle(move(87, 432));
        OA_CHECK(menu.hover_name() == "Exit");
        OA_CHECK(menu.help_text() == "Exit to the system");
        OA_CHECK(menu.state(exit_button) == 2 && !menu.quit());
        const auto next = menu.take_selection();
        OA_CHECK(next.panel.empty() && next.movie.empty());
        OA_CHECK(choice.panel == panel);
        OA_CHECK(choice.movie == movie);
        (void)menu.handle(release(x, y));
        OA_CHECK(menu.take_action() == MenuAction::none);
        OA_CHECK(menu.take_reports().empty());
    }
    OA_CHECK(menu.take_choice().empty());
    OA_CHECK(menu.take_reports().empty());
    OA_CHECK(!menu.quit());
    OA_CHECK(
        (menu.sounds() ==
         std::vector<std::string>{
             "menubutton.wav", "single.wav", "skirmish.wav", "Default", "multi.wav", "Default"
         })
    );
}

// Reference cases, generated: set zysmpnzrkz, 2 cases. Do not edit by hand.
enum StartRuleBuffer : int8_t {
    start_rule_controls,
    start_rule_owner,
    start_rule_game,
    start_rule_notice,
    start_rule_box,
    start_rule_rules
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRuleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartRuleCase {
    const char* name{};
    StartRuleRef self{};
    uint32_t panel{};
    StartRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_random{};
    StartRuleRef options{};
    StartRuleRef match{};
    uint32_t locked{};
    /// Index into start_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StartRuleCase start_rule_cases[] = {
    {"choose fixed",
     {start_rule_controls, 0},
     0u,
     {start_rule_notice, 0},
     3,
     1u,
     {start_rule_owner, 0},
     {start_rule_game, 0},
     0u,
     0,
     1},
    {"choose random",
     {start_rule_controls, 0},
     0u,
     {start_rule_notice, 0},
     4,
     0u,
     {start_rule_owner, 0},
     {start_rule_game, 0},
     0u,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartRuleChange start_rule_changes[] = {
    {start_rule_rules, 20, 0x00},
    {start_rule_rules, 20, 0x01},
};

// End of reference cases zysmpnzrkz.

void start_locations_change_only_on_release_over_the_box() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children.push_back(
        control(gui::Kind::check_box, "StartLocations", 556, 130, 16, 16, 4, 5, {}, "")
    );
    KingdomsMatchSettings rules{};
    rules.random_start_locations = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    (void)menu.handle(press(564, 138));
    OA_CHECK(menu.state(0) == 2);
    OA_CHECK(rules.random_start_locations == 1);
    (void)menu.handle(move(500, 138));
    OA_CHECK(menu.state(0) == 4);
    (void)menu.handle(release(500, 138));
    OA_CHECK(rules.random_start_locations == 1);

    for (const auto& choice : start_rule_cases) {
        OA_CHECK(rules.random_start_locations == choice.rules_random);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = start_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == start_rule_rules);
            OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, random_start_locations));
            expected.random_start_locations = change.value;
        }
        (void)menu.handle(press(564, 138));
        OA_CHECK(menu.state(0) == (choice.rules_random ? 2 : 1));
        OA_CHECK(rules.random_start_locations == choice.rules_random);
        (void)menu.handle(release(564, 138));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set mtqxghnxxr, 4 cases. Do not edit by hand.
enum VisibilityRuleBuffer : int8_t { visibility_rule_controls, visibility_rule_owner, visibility_rule_game, visibility_rule_notice, visibility_rule_box, visibility_rule_rules };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisibilityRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VisibilityRuleCase {
    const char* name{};
    VisibilityRuleRef self{};
    uint32_t panel{};
    VisibilityRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_sight{};
    uint8_t rules_mapping{};
    VisibilityRuleRef options{};
    VisibilityRuleRef match{};
    uint32_t locked{};
    /// Index into visibility_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr VisibilityRuleCase visibility_rule_cases[] = {
    {"LineOfSight", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 3, 1u, 1u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 0, 1},
    {"Mapping", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 4, 0u, 1u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 1, 1},
    {"LineOfSight", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 4, 0u, 0u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 2, 1},
    {"Mapping", {visibility_rule_controls, 0}, 0u, {visibility_rule_notice, 0}, 3, 1u, 0u, {visibility_rule_owner, 0}, {visibility_rule_game, 0}, 0u, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VisibilityRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VisibilityRuleChange visibility_rule_changes[] = {
    {visibility_rule_rules, 21, 0x00},
    {visibility_rule_rules, 22, 0x00},
    {visibility_rule_rules, 21, 0x01},
    {visibility_rule_rules, 22, 0x01},
};
// End of reference cases mtqxghnxxr.
// clang-format on

/// Checks that each visibility choice changes only its own rule.
void solo_visibility_choices() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "LineOfSight", 558, 65, 13, 13, 4, 5, {}, ""),
        control(gui::Kind::check_box, "Mapping", 558, 87, 13, 13, 3, 5, {}, ""),
        control(gui::Kind::check_box, "StartLocations", 558, 131, 13, 13, 4, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    rules.los_on = 1;
    rules.mapping_on = 1;
    rules.random_start_locations = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    (void)menu.handle(press(564, 71));
    (void)menu.handle(move(564, 93));
    (void)menu.handle(release(564, 93));
    OA_CHECK(menu.state(0) == 4 && menu.state(1) == 3);
    for (const auto& choice : visibility_rule_cases) {
        const bool sight = std::string_view(choice.name) == "LineOfSight";
        const int y = sight ? 71 : 93;
        OA_CHECK(rules.los_on == choice.rules_sight);
        OA_CHECK(rules.mapping_on == choice.rules_mapping);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = visibility_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == visibility_rule_rules);
            if (sight) {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, los_on));
                expected.los_on = change.value;
            } else {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, mapping_on));
                expected.mapping_on = change.value;
            }
        }
        OA_CHECK(menu.handle(press(564, y)));
        OA_CHECK(rules.los_on == choice.rules_sight);
        OA_CHECK(rules.mapping_on == choice.rules_mapping);
        OA_CHECK(menu.handle(release(564, y)));
        OA_CHECK(menu.state(sight ? 0 : 1) == choice.box_face);
        OA_CHECK(menu.state(2) == 4);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set wpjmyzhkzh, 2 cases. Do not edit by hand.
enum MonarchRuleBuffer : int8_t { monarch_rule_controls, monarch_rule_owner, monarch_rule_game, monarch_rule_notice, monarch_rule_box, monarch_rule_rules };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MonarchRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MonarchRuleCase {
    const char* name{};
    MonarchRuleRef self{};
    uint32_t panel{};
    MonarchRuleRef notification{};
    int32_t box_face{};
    int32_t rules_death{};
    MonarchRuleRef options{};
    MonarchRuleRef match{};
    uint32_t locked{};
    /// Index into monarch_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MonarchRuleCase monarch_rule_cases[] = {
    {"Monarch Expendable", {monarch_rule_controls, 0}, 0u, {monarch_rule_notice, 0}, 4, 1, {monarch_rule_owner, 0}, {monarch_rule_game, 0}, 0u, 0, 1},
    {"Monarch required", {monarch_rule_controls, 0}, 0u, {monarch_rule_notice, 0}, 3, 0, {monarch_rule_owner, 0}, {monarch_rule_game, 0}, 0u, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MonarchRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MonarchRuleChange monarch_rule_changes[] = {
    {monarch_rule_rules, 8, 0x00},
    {monarch_rule_rules, 8, 0x01},
};
// End of reference cases wpjmyzhkzh.
// clang-format on

/// Checks the inverse of the rule on the Monarch Expendable box.
void solo_monarch_choice() {
    using oa::kingdoms::KingdomsMatchSettings;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "MonarchDeath", 558, 109, 13, 13, 3, 5, {}, ""),
        control(gui::Kind::check_box, "CheatCodes", 558, 153, 13, 13, 3, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    rules.monarch_death = 1;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    for (const auto& choice : monarch_rule_cases) {
        OA_CHECK(rules.monarch_death == choice.rules_death);
        auto expected = rules;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = monarch_rule_changes[choice.first_change + i];
            OA_CHECK(change.buffer == monarch_rule_rules);
            OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, monarch_death));
            expected.monarch_death = change.value;
        }
        OA_CHECK(menu.handle(press(564, 115)));
        OA_CHECK(rules.monarch_death == choice.rules_death);
        OA_CHECK(menu.handle(release(564, 115)));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(menu.state(1) == 3);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
    }
}

// clang-format off
// Reference cases, generated: set smjmhwtyph, 2 cases. Do not edit by hand.
enum BalanceRuleBuffer : int8_t { balance_rule_controls, balance_rule_owner, balance_rule_game, balance_rule_notice, balance_rule_box, balance_rule_rules, balance_rule_info };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BalanceRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BalanceRuleCase {
    const char* name{};
    BalanceRuleRef self{};
    uint32_t panel{};
    BalanceRuleRef notification{};
    int32_t box_face{};
    uint8_t rules_balance{};
    uint8_t info_flags{};
    BalanceRuleRef options{};
    BalanceRuleRef match{};
    uint32_t locked{};
    /// Index into balance_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BalanceRuleCase balance_rule_cases[] = {
    {"Crusades Balance", {balance_rule_controls, 0}, 0u, {balance_rule_notice, 0}, 4, 0u, 130u, {balance_rule_owner, 0}, {balance_rule_game, 0}, 0u, 0, 2},
    {"Standard balance", {balance_rule_controls, 0}, 0u, {balance_rule_notice, 0}, 3, 1u, 146u, {balance_rule_owner, 0}, {balance_rule_game, 0}, 0u, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BalanceRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BalanceRuleChange balance_rule_changes[] = {
    {balance_rule_rules, 28, 0x01},
    {balance_rule_info, 155, 0x92},
    {balance_rule_rules, 28, 0x00},
    {balance_rule_info, 155, 0x82},
};
// End of reference cases smjmhwtyph.
// clang-format on

/// The solo room holds the choice until Play creates the local player's seat.
void solo_balance_choice() {
    using namespace oa::kingdoms;
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::check_box, "CrusadesBalance", 558, 175, 13, 13, 3, 5, {}, "")
    };
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo info{};
    info.flags_hi = balance_rule_cases[0].info_flags;
    MenuInput menu(root);
    menu.bind_skirmish(rules);
    for (const auto& choice : balance_rule_cases) {
        OA_CHECK(rules.crusades_balance == choice.rules_balance);
        OA_CHECK(info.flags_hi == choice.info_flags);
        auto expected_rules = rules;
        auto expected_info = info;
        for (uint32_t i = 0; i < choice.change_count; ++i) {
            const auto& change = balance_rule_changes[choice.first_change + i];
            if (change.buffer == balance_rule_rules) {
                OA_CHECK(change.offset == offsetof(KingdomsMatchSettings, crusades_balance));
                expected_rules.crusades_balance = change.value;
            } else {
                OA_CHECK(change.buffer == balance_rule_info);
                OA_CHECK(change.offset == offsetof(KingdomsPlayerInfo, flags_hi));
                expected_info.flags_hi = change.value;
            }
        }
        OA_CHECK(menu.handle(press(564, 181)));
        OA_CHECK(rules.crusades_balance == choice.rules_balance);
        OA_CHECK(menu.handle(release(564, 181)));
        OA_CHECK(menu.state(0) == choice.box_face);
        OA_CHECK(std::memcmp(&rules, &expected_rules, sizeof rules) == 0);
        app::set_solo_balance(info, rules);
        OA_CHECK(std::memcmp(&info, &expected_info, sizeof info) == 0);
    }
}

void play_accepts_enter_or_release_over_the_button() {
    auto root = control(gui::Kind::panel, "BattleMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.enter_key = "Play";
    root.children.push_back(
        control(gui::Kind::button, "Play", 544, 407, 39, 51, 2, 3, {"", "", ""}, "Start Game")
    );
    MenuInput menu(root);
    (void)menu.handle(key(oa::kingdoms::app::menu_keys::enter));
    OA_CHECK(menu.take_action() == MenuAction::play);
    (void)menu.handle(press(563, 432));
    OA_CHECK(menu.take_action() == MenuAction::none);
    (void)menu.handle(release(500, 432));
    OA_CHECK(menu.take_action() == MenuAction::none);
    (void)menu.handle(press(563, 432));
    (void)menu.handle(release(563, 432));
    OA_CHECK(menu.take_action() == MenuAction::play);
}

void escape_clicks_what_the_help_text_names() {
    {
        MenuInput menu(main_menu());
        (void)menu.handle(move(10, 300));
        for (const auto code : {27, 13, 32}) {
            (void)menu.handle(key(code));
            const auto choice = menu.take_selection();
            OA_CHECK(choice.panel.empty() && choice.movie.empty() && !menu.quit());
            OA_CHECK(menu.take_reports().empty());
            OA_CHECK(menu.sounds().empty());
        }
    }
    {
        // The main menu's help text names no control for Escape or Enter.
        MenuInput menu(main_menu());
        // A press on the panel gives it the keys.
        (void)menu.handle(press(1, 1));
        (void)menu.handle(release(1, 1));
        (void)menu.handle(move(87, 432));
        OA_CHECK(!menu.handle(key(oa::kingdoms::app::menu_keys::escape)));
        OA_CHECK(!menu.handle(key(oa::kingdoms::app::menu_keys::enter)));
        OA_CHECK(!menu.quit());
        OA_CHECK(menu.take_reports().empty());
        OA_CHECK(menu.state(exit_button) == 2);
    }
    {
        // A menu whose help text names Exit for Escape clicks it.
        MenuInput menu(main_menu("Exit"));
        (void)menu.handle(press(1, 1));
        OA_CHECK(!menu.quit());
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::escape));
        OA_CHECK(menu.quit());
        OA_CHECK(
            menu.take_reports() == std::vector<std::string>{"Exit was clicked: the game ends."}
        );
    }
    {
        // A key leaves the pointer where it is.
        MenuInput menu(main_menu("Exit"));
        (void)menu.handle(move(553, 434));
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::enter));
        OA_CHECK(menu.pointer_x() == 553 && menu.pointer_y() == 434);
        OA_CHECK(menu.help_text() == "Options");
    }
    {
        // A control that takes the focus passes a key it does not use to the
        // menu's panel, which clicks what Escape names.
        gui::Widget root = main_menu("Exit");
        root.children[options].hittable = 1;
        MenuInput menu(root);
        (void)menu.handle(press(553, 434));
        (void)menu.handle(release(10, 10));
        OA_CHECK(menu.take_reports().empty());
        (void)menu.handle(key(oa::kingdoms::app::menu_keys::escape));
        OA_CHECK(menu.quit());
    }
}

/// The name editor keeps the original case when revisiting the chooser.
void player_names_follow_the_edit_control() {
    auto root = control(gui::Kind::panel, "PlayerDialogue", 77, 68, 486, 344, 1, 2, {}, "");
    root.enter_key = "OK";
    root.children.push_back(
        control(gui::Kind::button, "OK", 482, 349, 39, 51, 0, 3, {"", "", ""}, "")
    );
    root.children.push_back(
        control(gui::Kind::single_edit, "PlayerEditName", 129, 126, 141, 24, 1, 2, {}, "")
    );
    MenuInput menu(root);
    OA_CHECK(menu.edit_text().empty());
    OA_CHECK(menu.state(0) == 0);
    (void)menu.handle(key(0x400000e1));
    (void)menu.handle(key('w'));
    (void)menu.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    for (char c : std::string_view("alk"))
        (void)menu.handle(key(c));
    OA_CHECK(menu.edit_text() == "Walk");
    OA_CHECK(menu.state(0) == 2);
    (void)menu.handle(key(13));
    OA_CHECK(menu.take_action() == MenuAction::accept);
    for (int i = 0; i < 4; ++i)
        (void)menu.handle(key(8));
    OA_CHECK(menu.edit_text().empty());
    OA_CHECK(menu.state(0) == 0);
    root.children.back().edit_text.text = "Walk";
    MenuInput again(root);
    OA_CHECK(again.edit_text() == "Walk");
    OA_CHECK(again.state(0) == 2);
    (void)again.handle(key(0x400000e5));
    (void)again.handle(key('z'));
    OA_CHECK(again.edit_text() == "WalkZ");
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e5});
    for (char c : std::string_view(" a09"))
        (void)again.handle(key(c));
    OA_CHECK(again.edit_text() == "WalkZ a09");

    // Correct a character without losing the suffix or accepting the dialog.
    (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x7f));
    OA_CHECK(again.edit_text() == "WalkZ a9");
    (void)again.handle(key('8'));
    OA_CHECK(again.edit_text() == "WalkZ a89");
    (void)again.handle(key(0x4000004f));
    (void)again.handle(key(0x7f));
    OA_CHECK(again.edit_text() == "WalkZ a89");
    (void)again.handle(key(8));
    OA_CHECK(again.edit_text() == "WalkZ a8");
    OA_CHECK(again.take_action() == MenuAction::none);

    (void)again.handle(key(0x400000e1));
    for (int i = 0; i < 4; ++i)
        (void)again.handle(key(0x40000050));
    (void)again.handle(key(0x4000004f));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    OA_CHECK(again.handle(key('!')));
    OA_CHECK(again.edit_text() == "WalkZ!");
    (void)again.handle(key(0x400000e5));
    (void)again.handle(key(0x40000050));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e5});
    OA_CHECK(again.handle(key('9')));
    OA_CHECK(again.edit_text() == "WalkZ9");

    // Replacing a selected line with a shorter saved value resets the selection
    // and terminates the new text before the old suffix.
    namespace widgets = oa::kingdoms::ui::gui;
    auto* edit = again.single_edit(1);
    const auto desk = again.desktop_records();
    const widgets::ToolkitAccess access(desk.store, desk.hooks, desk.desktop);
    OA_CHECK(access.is_class(&edit->window, "SingleEdit"));
    auto* panel = access.resolve<oa::kingdoms::KingdomsWindow>(edit->window.parent);
    OA_CHECK(!access.is_class(access.child_at(panel, 0), "SingleEdit"));
    (void)again.handle(key(0x400000e1));
    (void)again.handle(key(0x40000050));
    (void)again.handle({MenuEvent::Kind::key_up, 0, 0, 0x400000e1});
    OA_CHECK(edit->selection_start != edit->selection_end);
    widgets::set_edit_line(*edit, "Ada", desk.store);
    auto* bytes = access.resolve<char>(edit->text.characters);
    OA_CHECK(edit->selection_start == edit->selection_end);
    OA_CHECK(std::string_view(bytes, 4) == std::string_view("Ada\0", 4));
    OA_CHECK(edit->caret == 3 && edit->visible_end == 3);

    // An insertion at the caret leaves the unused part of the buffer untouched.
    bytes[5] = '!';
    (void)again.handle(key(0x40000050));
    (void)again.handle(key('r'));
    OA_CHECK(again.edit_text() == "Adra");
    OA_CHECK(bytes[4] == 0 && bytes[5] == '!');

    widgets::WindowMessage message{};
    bool dragging{};
    OA_CHECK(oa::kingdoms::app::chooser_message(key(0x40000050), dragging, message));
    OA_CHECK(message.key == widgets::toolkit_rules::keys().left);

    // A seat has 32 bytes, including the terminator. Backspace must still work at capacity.
    root.children.back().edit_text.text.clear();
    MenuInput full(root);
    const std::string name = "abcdefghijklmnopqrstuvwxyz01234";
    root.children.back().edit_text.text = name + "X";
    MenuInput clipped(root);
    OA_CHECK(clipped.edit_text() == name);
    root.children.back().name = span("AnotherEdit");
    MenuInput unbound(root);
    OA_CHECK(unbound.single_edit(1) == nullptr);
    OA_CHECK(unbound.edit_text().empty());
    for (char c : name)
        (void)full.handle(key(c));
    OA_CHECK(full.edit_text() == name);
    (void)full.handle(key('5'));
    OA_CHECK(full.edit_text() == name);
    (void)full.handle(key(8));
    (void)full.handle(key('6'));
    OA_CHECK(full.edit_text() == "abcdefghijklmnopqrstuvwxyz01236");
}

/// The battle room's chat line takes typing beside the panel's buttons.
void the_room_line_shares_the_keys_with_the_buttons() {
    constexpr int32_t left = 0x40000050;
    auto root = control(gui::Kind::panel, "BattleMenuMulti", 0, 0, 640, 480, 1, 2, {}, "");
    root.children.push_back(
        control(gui::Kind::button, "Play", 482, 349, 39, 51, 0, 3, {"", "", ""}, "Start the battle")
    );
    root.children.push_back(
        control(gui::Kind::single_edit, "Chat", 129, 126, 141, 24, 1, 2, {}, "")
    );
    MenuInput menu(root);
    OA_CHECK(menu.chatting());
    // No line is begun by the keys that press and move between the buttons.
    OA_CHECK(!menu.handle(key(13)) || menu.take_action() != MenuAction::chat);
    (void)menu.handle(key(' '));
    (void)menu.handle(key(left));
    OA_CHECK(menu.edit_text().empty());
    (void)menu.take_action();
    for (char c : std::string_view("gg b"))
        (void)menu.handle(key(c));
    (void)menu.handle(key(left));
    (void)menu.handle(key('m'));
    OA_CHECK(menu.edit_text() == "gg mb");
    OA_CHECK(menu.handle(key(13)));
    OA_CHECK(menu.take_action() == MenuAction::chat);
    OA_CHECK(menu.edit_text() == "gg mb");

    // The answer to a line takes the help line until the pointer moves.
    menu.set_chat("", "Recording as Sunday");
    OA_CHECK(menu.edit_text().empty());
    OA_CHECK(menu.help_text() == "Recording as Sunday");
    (void)menu.handle(key(left));
    OA_CHECK(menu.help_text() == "Recording as Sunday");
    (void)menu.handle({MenuEvent::Kind::move, 1, 1});
    OA_CHECK(menu.help_text().empty());

    // Another panel's lines are not the room's.
    root.children.back().name = span("PlayerEditName");
    MenuInput other(root);
    OA_CHECK(!other.chatting());
    other.set_chat("x", "y");
    OA_CHECK(other.edit_text().empty() && other.help_text().empty());
}

void captions_and_keys_are_translated() {
    using oa::kingdoms::app::cross_platform_caption;
    using oa::kingdoms::app::menu_key;
    OA_CHECK(cross_platform_caption("Exit to Windows") == "Exit to the system");
    OA_CHECK(
        cross_platform_caption("Back to Windows, to Windows") == "Back to Windows, to Windows"
    );
    OA_CHECK(cross_platform_caption("Zu Windows zurückkehren") == "Zum System zurückkehren");
    OA_CHECK(cross_platform_caption("Revenir à Windows") == "Revenir au système");
    OA_CHECK(
        cross_platform_caption(
            "Zu Windows zur\xfc"
            "ckkehren"
        ) == "Zum System zur\xfc"
             "ckkehren"
    );
    OA_CHECK(cross_platform_caption("Revenir \xe0 Windows") == "Revenir au syst\xe8me");
    OA_CHECK(cross_platform_caption("Esci a Windows") == "Torna al sistema");
    OA_CHECK(cross_platform_caption("Salir a Windows") == "Salir al sistema");
    OA_CHECK(
        cross_platform_caption("Surrender this battle and exit to Windows?") ==
        "Surrender this battle and exit to the system?"
    );
    OA_CHECK(
        cross_platform_caption("Surrender this battle and exit to the system?") ==
        "Surrender this battle and exit to the system?"
    );
    OA_CHECK(
        cross_platform_caption(
            "Dieses Gefecht aufgeben und zur Windowsoberfl\xe4"
            "che fl\xfc"
            "chten?"
        ) == "Dieses Gefecht aufgeben und zur Systemoberfl\xe4"
             "che fl\xfc"
             "chten?"
    );
    OA_CHECK(
        cross_platform_caption(
            "Serait-ce une capitulation ? Et un retour au bureau de Windows ?"
        ) == "Serait-ce une capitulation ? Et un retour au syst\xe8me ?"
    );
    OA_CHECK(
        cross_platform_caption("Vuoi arrenderti e uscire a Windows?") ==
        "Vuoi arrenderti e uscire al sistema?"
    );
    OA_CHECK(
        cross_platform_caption("\xbfQuieres dejar la batalla y salir a Windows?") ==
        "\xbfQuieres dejar la batalla y salir al sistema?"
    );
    OA_CHECK(cross_platform_caption("Play the Machine") == "Play the Machine");
    OA_CHECK(cross_platform_caption("") == "");
    OA_CHECK(menu_key(0x0d) == 0x0d);
    OA_CHECK(menu_key(0x1b) == 0x1b);
    OA_CHECK(menu_key('a') == 'a');
    OA_CHECK(menu_key('z') == 'z');
    OA_CHECK(menu_key('0') == '0');
    OA_CHECK(menu_key('9') == '9');
    OA_CHECK(menu_key(' ') == ' ');
    OA_CHECK(menu_key(',') == ',');
    OA_CHECK(menu_key('A') == 0);
    OA_CHECK(menu_key('{') == 0);
    OA_CHECK(menu_key(8) == 8);
    OA_CHECK(menu_key(0x400000e1) == 0x400000e1);
    OA_CHECK(menu_key(0x400000e5) == 0x400000e5);
    OA_CHECK(menu_key(9) == 9);
    OA_CHECK(menu_key(0x4000003b) == 0x4000003b);
    OA_CHECK(menu_key(0x4000004f) == 0x4000004f);
    OA_CHECK(menu_key(0x40000050) == 0x40000050);
    OA_CHECK(menu_key(0x40000051) == 0x40000051);
    OA_CHECK(menu_key(0x40000052) == 0x40000052);
    OA_CHECK(menu_key(0x40000053) == 0);
    OA_CHECK(menu_key(0x400000e0) == 0x400000e0);
    OA_CHECK(menu_key(0x400000e1) == 0x400000e1);
    OA_CHECK(menu_key(0x400000e4) == 0x400000e4);
    OA_CHECK(menu_key(0x400000e5) == 0x400000e5);
    oa::kingdoms::app::HitBox box;
    OA_CHECK(oa::kingdoms::app::movie_hit_box("playstory", box));
    OA_CHECK(box.x == 289 && box.y == 217 && box.width == 62 && box.height == 168);
    OA_CHECK(!oa::kingdoms::app::movie_hit_box("Options", box));
}

/// A result panel has no initial HelpText faces. Its owner takes the
/// notification once, after release, even over a former main menu button.
void result_help_and_activation_follow_the_pointer() {
    auto root = main_menu();
    auto& button = root.children[exit_button];
    button.name = span("Proceed");
    button.x = 533;
    button.help.text = span("Skirmish Battle Room");
    MenuInput menu(root);
    menu.install(root, menu.panel());
    // A dialog button follows the release rule even at a movie button's position.
    menu.handle(press(320, 300));
    OA_CHECK(!menu.take_activation());
    menu.handle(release(320, 300));
    OA_CHECK(menu.take_activation().has_value());
    const auto desk = menu.desktop_records();
    oa::kingdoms::ui::gui::WindowNotify other{-1, 0, 0};
    desk.hooks.notify(
        desk.hooks.context, desk.store.reference_of(desk.store.context, &menu.panel()), &other
    );
    OA_CHECK(!menu.take_activation());
    root.children[help_text].texts.resize(1);
    menu.move_pointer(487, 421);
    OA_CHECK(menu.pointer_x() == 487 && menu.pointer_y() == 421);
    menu.handle(move(552, 432));
    OA_CHECK(menu.hover_name() == "Proceed");
    menu.update(root, {});
    const auto& line = root.children.at(help_text);
    OA_CHECK(line.state == 1);
    OA_CHECK(line.texts.size() == 2);
    if (line.texts.size() == 2) {
        OA_CHECK(line.texts[0].text.text.empty());
        OA_CHECK(line.texts[1].text.text == "Skirmish Battle Room");
    }
    menu.handle(press(552, 432));
    OA_CHECK(!menu.take_activation());
    menu.handle(release(552, 432));
    const auto note = menu.take_activation();
    OA_CHECK(note && note->source != 0);
    OA_CHECK(!menu.take_activation());
}

/// The finish wait accepts two independently observed rows or no standings.
void skirmish_results_are_read_without_filling_in_statistics() {
    using oa::kingdoms::app::read_input_script;
    const std::string start =
        R"({"steps":[],"skirmish":{"side":"Ara","localUnits":0,"enemyUnits":1)";
    OA_CHECK(
        !read_input_script(R"({"steps":[],"skirmish":{"side":"","localUnits":0,"enemyUnits":1}})")
             .problem.empty()
    );
    const auto armies = [](std::string_view numbers) {
        return read_input_script(
            std::string(R"({"steps":[],"skirmish":{"side":"Ara",)") + std::string(numbers) + "}}"
        );
    };
    const auto enemy = armies(R"("localUnits":0,"enemyUnits":65535)");
    OA_CHECK(enemy.problem.empty() && enemy.skirmish && enemy.skirmish->enemy_units == 65535);
    const auto local = armies(R"("localUnits":65535,"enemyUnits":0)");
    OA_CHECK(local.problem.empty() && local.skirmish && local.skirmish->local_units == 65535);
    for (const auto* numbers :
         {R"("localUnits":0,"enemyUnits":65536)",
          R"("localUnits":65536,"enemyUnits":0)",
          R"("localUnits":0,"enemyUnits":-1)",
          R"("localUnits":-1,"enemyUnits":0)",
          R"("localUnits":0,"enemyUnits":0)",
          R"("localUnits":1,"enemyUnits":1)"})
        OA_CHECK(!armies(numbers).problem.empty());
    const auto last = read_input_script(start + R"(,"tick":4294967295}})");
    OA_CHECK(last.problem.empty() && last.skirmish && last.skirmish->tick == 4294967295u);
    const auto counts = read_input_script(start + "}}");
    OA_CHECK(counts.problem.empty() && counts.skirmish && !counts.skirmish->players);
    const auto zero = read_input_script(start + R"(,"tick":0}})");
    OA_CHECK(zero.problem.empty() && zero.skirmish && zero.skirmish->tick == 0);
    OA_CHECK(!read_input_script(start + R"(,"tick":-1}})").problem.empty());
    OA_CHECK(!read_input_script(start + R"(,"tick":4294967296}})").problem.empty());
    const std::string rows = start + R"(,"tick":1320,"players":[)";
    const std::string player =
        R"({"name":"Player","side":"Ara","colour":0,"built":1,"kills":0,"losses":1,"ticks":1170,"score":0})";
    const std::string other =
        R"({"name":"AI Stephen","side":"Tar","colour":1,"built":3,"kills":0,"losses":0,"ticks":1320,"score":0})";
    const std::string no_colour =
        R"({"name":"AI Stephen","side":"Tar","built":3,"kills":0,"losses":0,"ticks":1320,"score":0})";
    OA_CHECK(!read_input_script(rows + player + "," + no_colour + "]}}").problem.empty());
    const auto match = read_input_script(rows + player + "," + other + "]}}");
    OA_CHECK(match.problem.empty() && match.skirmish && match.skirmish->players);
    if (match.skirmish && match.skirmish->players) {
        const auto& seats = *match.skirmish->players;
        OA_CHECK(seats.size() == 2 && match.skirmish->tick == 1320);
        OA_CHECK(seats.at(0).name == "Player" && seats.at(0).ticks == 1170);
        OA_CHECK(seats.at(1).name == "AI Stephen" && seats.at(1).built == 3);
    }
    OA_CHECK(!read_input_script(rows + player + "]}}").problem.empty());
    OA_CHECK(
        !read_input_script(rows + player + "," + other + "," + player + "]}}").problem.empty()
    );
    OA_CHECK(!read_input_script(rows + player + R"(,{"name":"East"}]}})").problem.empty());
}

void the_input_file_is_read_step_by_step() {
    using oa::kingdoms::app::read_input_script;
    namespace automation = oa::app::automation;
    const auto script = read_input_script(
        R"({"steps": [{"frame": 2, "events": [{"kind": "pointer_move", "x": 1, "y": 1}]},)"
        R"( {"frame": 5, "events": [{"kind": "button_down", "x": 87, "y": 432},)"
        R"( {"kind": "button_up"}]}]})"
    );
    OA_CHECK(script.problem.empty());
    OA_CHECK(script.steps.size() == 2);
    if (script.steps.size() == 2) {
        OA_CHECK(script.steps[0].frame == 2);
        OA_CHECK(script.steps[0].events.size() == 1);
        OA_CHECK(script.steps[0].events[0].kind == automation::InputKind::pointer_move);
        OA_CHECK(script.steps[0].events[0].x == 1 && script.steps[0].events[0].y == 1);
        OA_CHECK(script.steps[1].frame == 5);
        OA_CHECK(script.steps[1].events.size() == 2);
        OA_CHECK(script.steps[1].events[1].kind == automation::InputKind::button_up);
        OA_CHECK(!script.steps[1].events[1].has_point);
    }
    const auto remove =
        read_input_script(R"({"steps":[],"moves":[{"tick":50,"slot":8,"self_destruct":true}]})");
    OA_CHECK(remove.problem.empty() && remove.moves.size() == 1 && remove.moves[0].self_destruct);
    const auto unit_orders = read_input_script(
        R"({"steps":[],"moves":[{"tick":2,"slot":8,"activate":true},{"tick":3,"slot":8,"cloak":true},)"
        R"({"tick":4,"slot":9,"target":31},{"tick":5,"slot":10,"x":6,"z":7,"unload":true}]})"
    );
    OA_CHECK(unit_orders.problem.empty() && unit_orders.moves.size() == 4);
    if (unit_orders.moves.size() == 4) {
        const auto& order = unit_orders.moves;
        OA_CHECK(order[0].activate && !order[0].cloak && order[0].target == 0);
        OA_CHECK(order[1].cloak && !order[1].activate);
        OA_CHECK(order[2].target == 31 && order[2].slot == 9 && !order[2].unload);
        OA_CHECK(order[3].unload && order[3].x == 6 && order[3].z == 7 && order[3].target == 0);
    }
    const auto moves = read_input_script(
        R"({"steps":[],"moves":[{"tick":1,"slot":5,"x":42,"z":18},{"tick":29,"slot":7,"x":0,"z":4,"build":"ARAWALL"}]})"
    );
    OA_CHECK(moves.problem.empty() && moves.moves.size() == 2);
    if (moves.moves.size() == 2) {
        OA_CHECK(moves.moves[0].tick == 1 && moves.moves[0].slot == 5);
        OA_CHECK(moves.moves[0].x == 42 && moves.moves[0].z == 18);
        OA_CHECK(moves.moves[0].build.empty() && moves.moves[1].build == "ARAWALL");
        OA_CHECK(moves.moves[1].tick == 29 && moves.moves[1].x == 0);
    }
    const auto fires =
        read_input_script(R"({"steps":[],"moves":[{"tick":10,"x":205,"z":268,"light":true}]})");
    OA_CHECK(fires.problem.empty() && fires.moves.size() == 1);
    if (fires.moves.size() == 1) {
        const auto& fire = fires.moves[0];
        OA_CHECK(fire.light && fire.tick == 10 && fire.x == 205 && fire.z == 268);
        OA_CHECK(fire.slot == 0);
    }
    OA_CHECK(moves.moves.size() == 2 && !moves.moves[0].light);
    for (const auto* bad :
         {R"({})",
          R"([{"tick":1,"slot":1,"self_destruct":1}])",
          R"([{"tick":1,"light":true}])",
          R"([{"tick":1,"x":4,"z":3,"light":false}])",
          R"([{"tick":1,"slot":1,"x":4,"z":3,"light":true}])",
          R"([{"tick":1,"x":4,"z":3,"light":true,"build":"ARAAT"}])",
          R"([{"tick":1,"x":4,"z":3,"light":true,"unload":true}])",
          R"([{"tick":1,"slot":1,"self_destruct":true,"build":"ARAAT"}])",
          R"([{"tick":1,"slot":1,"x":0,"z":1,"build":""}])",
          R"([{"tick":1,"slot":1,"x":0,"z":1,"build":12}])",
          R"([{"tick":1,"slot":0,"x":0,"z":1}])",
          R"([{"tick":2,"slot":1,"x":2,"z":3},{"tick":1,"slot":1,"x":2,"z":3}])",
          R"([{"tick":1,"slot":1,"x":-1,"z":3}])",
          R"([{"tick":1,"slot":1,"x":4}])",
          R"([{"tick":4294967296,"slot":1,"x":4,"z":3}])",
          R"([{"tick":1,"slot":1,"activate":true,"x":4,"z":3}])",
          R"([{"tick":1,"slot":1,"activate":true,"cloak":true}])",
          R"([{"tick":1,"slot":1,"cloak":false}])",
          R"([{"tick":1,"slot":1,"target":0}])",
          R"([{"tick":1,"slot":1,"target":5,"x":4,"z":3}])",
          R"([{"tick":1,"slot":1,"unload":true}])",
          R"([{"tick":1,"slot":1,"x":4,"z":3,"unload":true,"build":"VERAT"}])"})
        OA_CHECK(
            !read_input_script(std::string(R"({"steps":[],"moves":)") + bad + "}").problem.empty()
        );
    OA_CHECK(read_input_script(R"({"steps": []})").problem.empty());
    OA_CHECK(!read_input_script(R"({"steps":[]})").sides);
    const auto sides =
        read_input_script(R"({"steps":[],"sides":{"player":"Veruna","computer":"Zhon"}})");
    OA_CHECK(sides.problem.empty());
    OA_CHECK(sides.sides && sides.sides->player == "Veruna" && sides.sides->computer == "Zhon");
    for (const auto* bad :
         {"null",
          "[]",
          "{}",
          R"({"player":"Taros"})",
          R"({"player":true,"computer":"Zhon"})",
          R"({"player":"Zhon","computer":""})"})
        OA_CHECK(
            !read_input_script(std::string(R"({"steps":[],"sides":)") + bad + "}").problem.empty()
        );
    OA_CHECK(!read_input_script(R"({"steps":[]})").random_start_locations);
    const auto fixed = read_input_script(R"({"steps":[],"random_start_locations":false})");
    OA_CHECK(fixed.problem.empty() && fixed.random_start_locations == false);
    const auto shuffled = read_input_script(R"({"steps":[],"random_start_locations":true})");
    OA_CHECK(shuffled.problem.empty() && shuffled.random_start_locations == true);
    OA_CHECK(!read_input_script(R"({"steps":[],"random_start_locations":0})").problem.empty());
    const auto visible = read_input_script(R"({"select_visible":true,"steps":[]})");
    OA_CHECK(visible.problem.empty() && visible.select_visible);
    OA_CHECK(!read_input_script(R"({"select_visible":"yes","steps":[]})").problem.empty());
    const auto bars = read_input_script(R"({"show_damage":true,"steps":[]})");
    OA_CHECK(bars.problem.empty() && bars.show_damage);
    OA_CHECK(!read_input_script(R"({"show_damage":1,"steps":[]})").problem.empty());
    const auto edges = read_input_script(R"({"tile_edges":true,"steps":[]})");
    OA_CHECK(edges.problem.empty() && edges.tile_edges && !bars.tile_edges);
    OA_CHECK(!read_input_script(R"({"tile_edges":1,"steps":[]})").problem.empty());
    const auto camera = read_input_script(R"({"view_unit":235,"steps":[]})");
    OA_CHECK(camera.problem.empty() && camera.view_unit == 235);
    OA_CHECK(!read_input_script(R"({"view_unit":0,"steps":[]})").problem.empty());
    OA_CHECK(!read_input_script(R"({"view_unit":65536,"steps":[]})").problem.empty());
    OA_CHECK(!read_input_script(R"({"view_unit":"54","steps":[]})").problem.empty());
    OA_CHECK(!read_input_script("steps").problem.empty());
    OA_CHECK(
        read_input_script(
            R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":511,"keycode":44}]}]})"
        )
            .problem.empty()
    );
    OA_CHECK(
        !read_input_script(
             R"({"steps":[{"frame":1,"events":[{"kind":"key_down","scancode":512,"keycode":44}]}]})"
        )
             .problem.empty()
    );
    OA_CHECK(
        read_input_script(R"({"step": []})").problem == "The input file has no list of steps."
    );
    const std::string late =
        "Step 2 of the input file needs a frame from 1, after the step before it.";
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": 3, "events": []}, {"frame": 3, "events": []}]})")
            .problem == late
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": "two", "events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    OA_CHECK(
        read_input_script(R"({"steps": [{"frame": 0, "events": []}]})").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    const auto touch = read_input_script(
        R"({"menu":"mainmenu","steps":[{"frame":1,"events":[{"kind":"finger_down","x":1,"y":1}]}]})"
    );
    OA_CHECK(touch.problem.empty() && touch.earlier_menu);
    OA_CHECK(
        touch.steps.size() == 1 && touch.steps[0].events.size() == 1 &&
        touch.steps[0].events[0].kind == automation::InputKind::finger_down
    );
    OA_CHECK(!script.earlier_menu);
    const auto title = read_input_script(R"({"menu":"mainmenu1","steps":[]})");
    OA_CHECK(title.problem.empty() && !title.earlier_menu);
    const auto setup = read_input_script(R"({"menu":"choosemap","view_unit":7,"steps":[]})");
    OA_CHECK(setup.problem.empty() && setup.setup == "choosemap" && setup.view_unit == 7);
    OA_CHECK(
        read_input_script(R"({"menu":"other","steps":[]})").problem ==
        "The input file names an unavailable menu."
    );
    OA_CHECK(
        read_input_script(R"({"menu":1,"steps":[]})").problem ==
        "The input file's menu must be a name."
    );
    OA_CHECK(read_input_script(R"({"steps": [{"frame": 1, "events": [{"kind": "fly"}]}]})")
                 .problem.starts_with("Step 1 of the input file: "));
}

/// An ordinary menu replaces help that is already written. Setup menus keep a filled line.
void filled_help_is_replaced_on_an_ordinary_menu() {
    auto root = main_menu();
    auto& line = root.children[help_text];
    line.texts.resize(2);
    line.texts[1].text = span("Old help");
    MenuInput menu(root);
    menu.apply_help(root, "New help");
    OA_CHECK(root.children[help_text].texts[1].text.text == "New help");
    OA_CHECK(oa::kingdoms::app::menu_keys::right_command == 0x400000e7);
}

} // namespace

int main() {
    the_help_line_names_the_control_under_the_pointer();
    the_menu_marks_share_the_help_line();
    prompts_return_to_the_menu();
    settings_sections_on_both_menus();
    the_hit_boxes_take_their_far_edges();
    exit_is_pressed_while_held_and_ends_the_game_when_let_go_over_it();
    plain_buttons_repaint_only_when_the_face_or_help_changes();
    missing_button_sounds_are_silent();
    resume_returns_from_pause_only_on_release();
    a_button_let_go_off_it_does_nothing();
    panel_constructors_and_movie_pauses();
    each_choice_opens_its_screen();
    setup_buttons();
    the_screen_receives_the_other_controls();
    start_locations_change_only_on_release_over_the_box();
    solo_visibility_choices();
    solo_monarch_choice();
    solo_balance_choice();
    play_accepts_enter_or_release_over_the_button();
    information_request();
    escape_clicks_what_the_help_text_names();
    player_names_follow_the_edit_control();
    the_room_line_shares_the_keys_with_the_buttons();
    captions_and_keys_are_translated();
    the_input_file_is_read_step_by_step();
    result_help_and_activation_follow_the_pointer();
    skirmish_results_are_read_without_filling_in_statistics();
    filled_help_is_replaced_on_an_ordinary_menu();
    return oa::test::check_exit_status();
}

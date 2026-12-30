// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/game_switch/game_switch.hpp"

#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/engine_settings/menu_places.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace oa::ui::game_switch {

namespace {

void add_control(Screen& screen, const Control& control) {
    screen.controls.at(static_cast<std::size_t>(screen.control_count++)) = control;
}

void add_mark(
    Screen& screen, const char* id, int x, int y, int drawn, const char* label, Action action
) {
    const int size = std::max(minimum_target, drawn);
    const int inset = (size - drawn) / 2;
    Control control;
    control.id = id;
    control.x = x - inset;
    control.y = y - inset;
    control.width = size;
    control.height = size;
    control.drawn_width = drawn;
    control.drawn_height = drawn;
    control.label_key = label;
    control.action = action;
    add_control(screen, control);
}

/// Returns where a pause menu's Settings button sits: as far in from the
/// installed panel's left edge as Resume is from its right one, and level
/// with Resume.
constexpr kit::Point across_from_resume() noexcept {
    constexpr kit::Rect panel{31, 50, 486, 199};
    constexpr kit::Rect resume{436, 186, 37, 52};
    constexpr int side = engine_settings::menu_button_side;
    constexpr int mirrored = panel.x + (panel.x + panel.width) - (resume.x + resume.width);
    return {
        mirrored + (resume.width - side) / 2,
        resume.y + (resume.height - side) / 2,
    };
}

} // namespace

bool f2_menu(std::string_view menu) noexcept {
    return menu == "f2menusingleplayer" || menu == "f2menuskirmish" ||
           menu == "f2menumultiplayer" || menu == "oa_f2menu_replay";
}

SwitchRefusal OpenRequest::may_switch(platform::GameId target) const noexcept {
    if (during_match)
        return SwitchRefusal::during_match;
    if (command_line_chose)
        return SwitchRefusal::command_line;
    if (playing == target)
        return SwitchRefusal::already_there;
    if (!both_installed)
        return SwitchRefusal::missing_install;
    return SwitchRefusal::none;
}

library::Games requested_games(const OpenRequest& request) {
    library::Games games;
    for (const platform::GameId game : platform::all_games) {
        library::GameRow& row = games.rows[static_cast<size_t>(library::slot_of(game, false))];
        row.playing = game == request.playing;
        row.installed = row.playing || request.both_installed;
    }
    games.command_line_chose = request.command_line_chose;
    return games;
}

bool GameServices::press_game(library::GameSlot game, bool in_match, const library::Games& games) {
    if (in_match || request.during_match || request.command_line_chose)
        return false;
    const auto& row = games.rows.at(static_cast<size_t>(game));
    if (row.playing || (!row.installing &&
                        std::any_of(games.rows.begin(), games.rows.end(), [](const auto& other) {
                            return other.installing;
                        })))
        return false;
    return press(game);
}

Screen open_menu(const char* menu) {
    Screen screen;
    screen.id = menu;
    if (f2_menu(menu)) {
        const kit::Point at = across_from_resume();
        add_mark(
            screen,
            "settings",
            at.x,
            at.y,
            engine_settings::menu_button_side,
            "Open Annihilation settings",
            Action::open_settings
        );
        return screen;
    }
    if (std::string_view(menu) != "mainmenu" && std::string_view(menu) != "mainmenu1")
        return screen;
    screen.exit_caption = "Exit to the system";
    screen.kingdoms_main_menu = true;
    // The menu's own Options button stands in the bottom right corner.
    constexpr auto places = engine_settings::menu_places(true);
    constexpr int side = engine_settings::menu_button_side;
    add_mark(
        screen, "library", places.library.x, places.library.y, side, "Library", Action::open_library
    );
    add_mark(
        screen,
        "settings",
        places.settings.x,
        places.settings.y,
        side,
        "Settings",
        Action::open_settings
    );
    return screen;
}

} // namespace oa::ui::game_switch

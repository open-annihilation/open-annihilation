// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/settings.hpp"

#include <algorithm>
#include <string_view>

namespace oa::ui::settings {
namespace {

kit::ToneSet tone_of(GameShown game) noexcept {
    if (game == GameShown::kingdoms)
        return kit::ToneSet::kingdoms;
    return kit::ToneSet::total_annihilation;
}

SwitchHooks hooks;

void add_control(Screen& screen, const Control& control) {
    screen.controls.at(static_cast<std::size_t>(screen.control_count++)) = control;
}

void add_button(Screen& screen, const char* id, int x, int y, const char* label, Action action) {
    Control control;
    control.id = id;
    control.x = x;
    control.y = y;
    control.width = 160;
    control.height = minimum_target;
    control.label_key = label;
    control.action = action;
    add_control(screen, control);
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

GameShown other_game(GameShown game) noexcept {
    return game == GameShown::totala ? GameShown::kingdoms : GameShown::totala;
}

bool f2_menu(std::string_view menu) noexcept {
    return menu == "f2menusingleplayer" || menu == "f2menuskirmish" || menu == "f2menumultiplayer";
}

Action move_focus(Screen& screen, int step) {
    if (screen.control_count <= 0)
        return Action::none;
    int index = screen.focus + step;
    if (index < 0)
        index = screen.control_count - 1;
    if (index >= screen.control_count)
        index = 0;
    screen.focus = index;
    return Action::none;
}

Action activate(const Screen& screen) {
    if (screen.focus < 0 || screen.focus >= screen.control_count)
        return Action::none;
    return screen.controls[screen.focus].action;
}

} // namespace

void set_switch_hooks(const SwitchHooks& value) noexcept {
    hooks = value;
}

OpenRequest current_request() noexcept {
    return hooks.request;
}

SwitchRefusal OpenRequest::may_switch(GameShown target) const noexcept {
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

bool request_switch(Action action) {
    if (!hooks.switch_game)
        return false;
    const auto reason = hooks.request.may_switch(other_game(hooks.request.playing));
    switch (reason) {
    case SwitchRefusal::none:
        if (action != Action::confirm_switch)
            return false;
        break;
    case SwitchRefusal::missing_install:
        if (action != Action::locate)
            return false;
        break;
    default:
        return false;
    }
    hooks.switch_game(hooks.context);
    return true;
}

Screen open_choose_game(bool ta_ready, bool kingdoms_ready, bool phone) {
    kit::set_active_tone_set(kit::ToneSet::neutral);
    Screen screen;
    screen.id = "oa_choose_game";
    screen.tone = kit::ToneSet::neutral;
    screen.title = "Choose a game";
    const char* missing = phone ? "Set up…" : "Locate…";
    add_button(screen, "totala-play", 102, 260, ta_ready ? "Play" : missing, Action::choose_totala);
    add_button(
        screen,
        "kingdoms-play",
        378,
        260,
        kingdoms_ready ? "Play" : missing,
        Action::choose_kingdoms
    );
    return screen;
}

Screen open_switch_box(GameShown leaving) {
    const kit::ToneSet tone = tone_of(leaving);
    kit::set_active_tone_set(tone);
    Screen screen;
    screen.id = "oa_box_game_switch";
    screen.tone = tone;
    if (leaving == GameShown::kingdoms) {
        screen.title = "Switch to Total Annihilation?";
        screen.message = "Kingdoms closes. Total Annihilation starts at its main menu. Each "
                         "game keeps its own settings, saved games and recordings.";
    } else {
        screen.title = "Switch to Total Annihilation: Kingdoms?";
        screen.message = "Total Annihilation closes. Total Annihilation: Kingdoms starts at its "
                         "main menu. Each game keeps its own settings, saved games and recordings.";
    }
    add_button(screen, "cancel", 140, 270, "Cancel", Action::cancel);
    add_button(screen, "ok", 320, 270, "OK", Action::confirm_switch);
    return screen;
}

Screen open_games(const OpenRequest& request) {
    const kit::ToneSet tone = tone_of(request.playing);
    kit::set_active_tone_set(tone);
    Screen screen;
    screen.id = "oa_settings__games";
    screen.tone = tone;
    screen.title = "Games";
    screen.playing_badge = "Playing";
    const auto reason = request.may_switch(other_game(request.playing));
    if (reason == SwitchRefusal::during_match)
        screen.locked = "Locked during a game. Switch games from the main menu.";
    if (reason == SwitchRefusal::command_line)
        screen.locked = "The command line chose this run's game.";
    screen.playing = request.playing;
    // An explicit start bypasses discovery of the other game's files.
    const bool locate = reason == SwitchRefusal::missing_install;
    if (locate)
        screen.message = "Not set up";
    const bool ta = request.playing == GameShown::totala;
    const char* missing = request.phone ? "Set up…" : "Locate…";
    const auto action = locate ? Action::locate : Action::play_this_game;
    add_button(
        screen,
        ta ? "kingdoms-play" : "totala-play",
        360,
        210,
        locate ? missing : "Play this game",
        screen.locked ? Action::none : action
    );
    screen.controls[0].width = 196;
    add_button(screen, "cancel", 240, 330, "Cancel", Action::cancel);
    return screen;
}

Screen open_menu(const char* menu, const OpenRequest& request) {
    const bool kingdoms_menu = std::string_view(menu) != "oa_ta_main_menu";
    const auto shown = kingdoms_menu ? GameShown::kingdoms : GameShown::totala;
    const kit::ToneSet tone = tone_of(shown);
    kit::set_active_tone_set(tone);
    Screen screen;
    screen.id = menu;
    screen.tone = tone;
    const bool pause_menu = f2_menu(menu);
    auto state = request;
    state.playing = shown;
    state.during_match = pause_menu || request.during_match;
    const bool offer_switch = state.may_switch(other_game(shown)) == SwitchRefusal::none;
    if (!pause_menu)
        screen.exit_caption = "Exit to the system";
    if (offer_switch) {
        const char* label =
            kingdoms_menu ? "Play Total Annihilation" : "Play Total Annihilation: Kingdoms";
        add_mark(screen, "game-switch", 12, 384, 32, label, Action::ask_switch);
    }
    const int mark = pause_menu ? 24 : 32;
    const int x = pause_menu ? 402 : 596;
    const int y = pause_menu ? 214 : 384;
    add_mark(screen, "settings", x, y, mark, "Open Annihilation settings", Action::open_settings);
    return screen;
}

Action press_key(Screen& screen, Key key) {
    switch (key) {
    case Key::up:
    case Key::left:
        return move_focus(screen, -1);
    case Key::down:
    case Key::right:
    case Key::tab:
        return move_focus(screen, 1);
    case Key::enter:
        return activate(screen);
    case Key::escape:
        return Action::cancel;
    }
    return Action::none;
}

Action press_pad(Screen& screen, PadButton button) {
    switch (button) {
    case PadButton::up:
    case PadButton::left:
        return move_focus(screen, -1);
    case PadButton::down:
    case PadButton::right:
        return move_focus(screen, 1);
    case PadButton::accept:
        return activate(screen);
    case PadButton::cancel:
        return Action::cancel;
    }
    return Action::none;
}

Action press_touch(Screen& screen, int x, int y) {
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[index];
        const bool inside = x >= control.x && y >= control.y && x < control.x + control.width &&
                            y < control.y + control.height;
        if (!inside)
            continue;
        screen.focus = index;
        return control.action;
    }
    return Action::none;
}

bool targets_fit(const Screen& screen) noexcept {
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[index];
        if (control.width < minimum_target || control.height < minimum_target)
            return false;
    }
    return true;
}

void Overlay::open_menu(const char* name) {
    request_ = current_request();
    request_.during_match = f2_menu(name);
    page_ = Page::menu;
    switching_ = false;
    menu_ = settings::open_menu(name, request_);
    menu_.focus = -1;
    screen_ = menu_;
    if (!fonts_)
        fonts_ = oa::platform::text_font::FontStack::open(
            oa::platform::text_font::bundled_font_directory()
        );
}

bool Overlay::handle(Action action) {
    switch (action) {
    case Action::open_settings:
        page_ = Page::games;
        screen_ = open_games(request_);
        break;
    case Action::ask_switch:
    case Action::play_this_game:
        from_games_ = page_ == Page::games;
        screen_ = open_switch_box(request_.playing);
        page_ = Page::question;
        break;
    case Action::locate:
    case Action::confirm_switch:
        switching_ = request_switch(action);
        break;
    case Action::cancel:
        if (page_ == Page::question && from_games_) {
            screen_ = open_games(request_);
            page_ = Page::games;
        } else {
            page_ = Page::menu;
            screen_ = menu_;
        }
        break;
    default:
        return modal();
    }
    return true;
}

bool Overlay::key(Key key) {
    if (!modal() && screen_.focus < 0) {
        if (key != Key::left && key != Key::right)
            return false;
        screen_.focus = key == Key::left ? 0 : screen_.control_count - 1;
        return true;
    }
    return handle(press_key(screen_, key)) || screen_.focus >= 0;
}

bool Overlay::pad(PadButton button) {
    switch (button) {
    case PadButton::left:
        return key(Key::left);
    case PadButton::right:
        return key(Key::right);
    case PadButton::up:
        return key(Key::up);
    case PadButton::down:
        return key(Key::down);
    case PadButton::accept:
        return key(Key::enter);
    case PadButton::cancel:
        return key(Key::escape);
    }
    return false;
}

bool Overlay::hover(int x, int y) {
    const int before = screen_.focus;
    if (!modal())
        screen_.focus = -1;
    static_cast<void>(press_touch(screen_, x, y));
    return before != screen_.focus;
}

bool Overlay::touch(int x, int y) {
    return handle(press_touch(screen_, x, y));
}

} // namespace oa::ui::settings

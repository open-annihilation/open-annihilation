// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two cards, what each button does, and keys, a pad, a pointer and a finger.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/ui/game_picker/shared_input.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>

namespace oa::ui::game_picker {
namespace {

/// The Play buttons stay where the running choice check presses them.
constexpr int play_y = 260;
constexpr int play_width = 160;
constexpr int play_height = minimum_target;
constexpr int totala_x = 102;
constexpr int kingdoms_x = 378;
constexpr int demo_y = 312;

std::string_view state_english_of(Presence presence) noexcept {
    switch (presence) {
    case Presence::found:
        return "Found";
    case Presence::not_found:
        return "Not found";
    case Presence::demo_only:
        return "Demo only";
    }
    return "Not found";
}

std::string_view caption_english_of(ButtonCaption caption) noexcept {
    switch (caption) {
    case ButtonCaption::play:
        return "Play";
    case ButtonCaption::locate:
        return "Locate…";
    case ButtonCaption::set_up:
        return "Set up…";
    case ButtonCaption::play_demo:
        return "Play the Demo";
    }
    return "Play";
}

void add_control(
    Screen& screen, const char* id, int x, int y, ButtonCaption caption, Action action
) {
    Control control;
    control.id = id;
    control.x = x;
    control.y = y;
    control.width = play_width;
    control.height = play_height;
    control.caption = caption;
    control.action = action;
    screen.controls.at(static_cast<std::size_t>(screen.control_count++)) = control;
}

ButtonCaption main_caption(Presence presence, bool phone) noexcept {
    if (presence == Presence::not_found)
        return phone ? ButtonCaption::set_up : ButtonCaption::locate;
    return ButtonCaption::play;
}

Action main_action(Game game, Presence presence) noexcept {
    if (presence == Presence::found)
        return game == Game::total_annihilation ? Action::play_totala : Action::play_kingdoms;
    if (presence == Presence::demo_only)
        return game == Game::total_annihilation ? Action::play_totala_demo
                                                : Action::play_kingdoms_demo;
    return game == Game::total_annihilation ? Action::locate_totala : Action::locate_kingdoms;
}

Action demo_action(Game game, bool demo) noexcept {
    if (demo)
        return game == Game::total_annihilation ? Action::play_totala_demo
                                                : Action::play_kingdoms_demo;
    return game == Game::total_annihilation ? Action::installer_totala : Action::installer_kingdoms;
}

Card make_card(Game game, Presence presence) noexcept {
    Card card;
    card.game = game;
    card.presence = presence;
    card.name =
        game == Game::total_annihilation ? "Total Annihilation" : "Total Annihilation: Kingdoms";
    return card;
}

int outside(int point, int origin, int size) noexcept {
    if (point < origin)
        return origin - point;
    const int end = origin + size;
    if (point >= end)
        return point - (end - 1);
    return 0;
}

Action press_at(Screen& screen, int x, int y, int reach) {
    int chosen = -1;
    int best = reach + 1;
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[static_cast<std::size_t>(index)];
        const int distance =
            std::max(outside(x, control.x, control.width), outside(y, control.y, control.height));
        if (distance < best) {
            best = distance;
            chosen = index;
        }
    }
    if (chosen < 0)
        return Action::none;
    screen.focus = chosen;
    return screen.controls[static_cast<std::size_t>(chosen)].action;
}

} // namespace

std::string_view state_english(Presence presence) noexcept {
    return state_english_of(presence);
}

std::string_view caption_english(ButtonCaption caption) noexcept {
    return caption_english_of(caption);
}

Presence presence_of(bool full, bool demo) noexcept {
    if (full)
        return Presence::found;
    if (demo)
        return Presence::demo_only;
    return Presence::not_found;
}

Screen open(const Installs& installs) {
    Screen screen;
    screen.id = "oa_choose_game";
    screen.tone = kit::ToneSet::neutral;
    screen.title = "Choose a game";
    const Presence totala = presence_of(installs.totala_full, installs.totala_demo);
    const Presence kingdoms = presence_of(installs.kingdoms_full, installs.kingdoms_demo);
    screen.cards[0] = make_card(Game::total_annihilation, totala);
    screen.cards[1] = make_card(Game::kingdoms, kingdoms);
    // Play first, in the order the running choice check walks with Right.
    add_control(
        screen,
        "totala-play",
        totala_x,
        play_y,
        main_caption(totala, installs.phone),
        main_action(Game::total_annihilation, totala)
    );
    add_control(
        screen,
        "kingdoms-play",
        kingdoms_x,
        play_y,
        main_caption(kingdoms, installs.phone),
        main_action(Game::kingdoms, kingdoms)
    );
    add_control(
        screen,
        "totala-demo",
        totala_x,
        demo_y,
        ButtonCaption::play_demo,
        demo_action(Game::total_annihilation, installs.totala_demo)
    );
    add_control(
        screen,
        "kingdoms-demo",
        kingdoms_x,
        demo_y,
        ButtonCaption::play_demo,
        demo_action(Game::kingdoms, installs.kingdoms_demo)
    );
    return screen;
}

Place place_of(Action action) noexcept {
    switch (action) {
    case Action::play_totala:
        return Place::totala_first;
    case Action::play_kingdoms:
        return Place::kingdoms_first;
    case Action::play_totala_demo:
        return Place::totala_demo_first;
    case Action::play_kingdoms_demo:
        return Place::kingdoms_demo_first;
    case Action::locate_totala:
    case Action::locate_kingdoms:
        return Place::game_files;
    case Action::installer_totala:
    case Action::installer_kingdoms:
        return Place::installer_chooser;
    case Action::cancel:
        return Place::cancel;
    case Action::none:
        return Place::stay;
    }
    return Place::stay;
}

Action press_key(Screen& screen, Key key) {
    return shared::press_key(screen, key);
}

Action press_pad(Screen& screen, PadButton button) {
    return shared::press_pad(screen, button);
}

Action press_pointer(Screen& screen, int x, int y) {
    return press_at(screen, x, y, 0);
}

Action press_touch(Screen& screen, int x, int y) {
    return press_at(screen, x, y, finger_reach_points);
}

bool targets_fit(const Screen& screen) noexcept {
    return shared::controls_fit(screen, minimum_target);
}

} // namespace oa::ui::game_picker

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two cards in the setup's frame, laid out in points, what each button
// does, and keys, a pad, a pointer and a finger.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/game_picker/shared_input.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <string>

namespace oa::ui::game_picker {
namespace {

using oa::data::languages::interface_text;

constexpr int minimum_layout_width = 320;
constexpr int minimum_layout_height = 320;
constexpr int max_card_width = 450;
/// The width a card keeps, where the window has it, before its picture is cropped.
constexpr int least_card_width = 300;
/// The least height of a picture, in points.
constexpr int least_art_height = 48;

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
    case ButtonCaption::quit:
        return "Quit";
    }
    return "Play";
}

void add_control(Screen& screen, const char* id, ButtonCaption caption, Action action) {
    Control control;
    control.id = id;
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

Card make_card(Game game, Presence presence, std::string folder) {
    Card card;
    card.game = game;
    card.presence = presence;
    // The other game's name sits near the top of its menu; Total Annihilation's nearer the middle.
    const bool first = game == Game::total_annihilation;
    card.name = first ? "Total Annihilation" : "Total Annihilation: Kingdoms";
    card.menu_crop = first ? 36 : 10;
    if (presence == Presence::found)
        card.folder = std::move(folder);
    return card;
}

/// The game a card's button acts on.
Game game_of(Action action) noexcept {
    switch (action) {
    case Action::play_kingdoms:
    case Action::locate_kingdoms:
    case Action::play_kingdoms_demo:
    case Action::installer_kingdoms:
        return Game::kingdoms;
    case Action::play_totala:
    case Action::locate_totala:
    case Action::play_totala_demo:
    case Action::installer_totala:
    case Action::cancel:
    case Action::none:
        break;
    }
    return Game::total_annihilation;
}

int outside(int point, int origin, int size) noexcept {
    if (point < origin)
        return origin - point;
    const int end = origin + size;
    if (point >= end)
        return point - (end - 1);
    return 0;
}

int control_at(const Screen& screen, int x, int y, int reach) noexcept {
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
    return chosen;
}

Action press_at(Screen& screen, int x, int y, int reach) {
    const int chosen = control_at(screen, x, y, reach);
    if (chosen < 0)
        return Action::none;
    screen.focus = chosen;
    return screen.controls[static_cast<std::size_t>(chosen)].action;
}

} // namespace

std::string_view state_english(Presence presence) noexcept {
    return state_english_of(presence);
}

std::string state_description(Presence presence, std::string_view folder) {
    switch (presence) {
    case Presence::found: {
        if (folder.empty())
            return std::string(interface_text("Found"));
        std::string pattern(interface_text("Found at {folder}"));
        constexpr std::string_view placeholder = "{folder}";
        const std::size_t at = pattern.find(placeholder);
        if (at != std::string::npos)
            pattern.replace(at, placeholder.size(), folder);
        return pattern;
    }
    case Presence::demo_only:
        return std::string(interface_text("Demo only"));
    case Presence::not_found:
        return std::string(
            interface_text("Point at your installed game folder, or play the demo.")
        );
    }
    return std::string(interface_text("Not found"));
}

std::string_view caption_english(ButtonCaption caption) noexcept {
    return caption_english_of(caption);
}

kit::SetupChromeLook chrome_look(const Screen& screen) {
    kit::SetupChromeLook look;
    look.width = screen.width;
    look.height = screen.height;
    if (screen.step.count > 0)
        look.page = std::string(interface_text("Setup"));
    look.step_name = screen.step.name;
    look.step_pattern = screen.step.pattern;
    look.step_index = screen.step.index;
    look.step_count = screen.step.count;
    look.brand = !screen.windowed;
    look.skip = std::string(interface_text("Quit"));
    look.back.clear();
    look.next.clear();
    return look;
}

Presence presence_of(bool full, bool demo) noexcept {
    if (full)
        return Presence::found;
    if (demo)
        return Presence::demo_only;
    return Presence::not_found;
}

void layout(Screen& screen, int width, int height) {
    const int w = std::max(width, minimum_layout_width);
    const int h = std::max(height, minimum_layout_height);
    screen.width = w;
    screen.height = h;
    screen.size_class = kit::size_class_of(w, h);
    const kit::Metrics& metrics = kit::metrics_of(screen.size_class);

    // The room between the header and the footer's rule.
    const kit::Metrics& frame = kit::compact_metrics;
    const int top = frame.edge + frame.header_height + 1;
    const int bottom = h - frame.edge - frame.footer_height - 1;

    const int card_pad = metrics.padding;
    const int card_gap = metrics.space * 4;
    const int side_pad = std::max(metrics.window_padding, 20);
    const int available_w =
        std::max(w - 2 * side_pad, 2 * minimum_target + 4 * card_pad + card_gap);
    const int widest_card = std::max(
        std::min((available_w - card_gap) / 2, max_card_width), minimum_target + 2 * card_pad
    );

    const int title_h = metrics.title_size + 12;
    const int title_gap = metrics.row_gap;
    const int outer_pad = metrics.row_gap;

    kit::ArtCardLook probe;
    probe.padding = card_pad;
    probe.size_class = screen.size_class;
    const int button_h = minimum_target;
    const int button_gap = std::max(metrics.row_gap, 8);
    // Both cards are as tall as the one with the most buttons.
    const bool demo_row = std::ranges::any_of(screen.cards, [](const Card& card) {
        return card.presence != Presence::found;
    });
    const int buttons_h = demo_row ? button_h + button_gap + button_h : button_h;
    const int body_h = kit::art_card_body_height(probe, buttons_h);

    const int spare = bottom - top - 2 * outer_pad - title_h - title_gap - body_h;
    // A whole menu inside the card's border, four across by three down.
    const int card_w = std::min(widest_card, std::max(spare * 4 / 3 + 2, least_card_width));
    const int art_h = std::max(std::min((card_w - 2) * 3 / 4, spare), least_art_height);
    const int content_w = card_w * 2 + card_gap;
    const int content_x = (w - content_w) / 2;
    const int card_h = art_h + body_h;
    const int total_h = title_h + title_gap + card_h;
    const int title_y = std::max(top + (bottom - top - total_h) / 2, top);
    screen.title_bounds = {content_x, title_y, content_w, title_h};
    const int cards_y = title_y + title_h + title_gap;

    probe.art_height = art_h;
    const auto place = [](Control& control, const kit::Rect& rect) {
        control.x = rect.x;
        control.y = rect.y;
        control.width = rect.width;
        control.height = rect.height;
        control.face = rect;
    };
    for (int i = 0; i < 2; ++i) {
        const int card_x = content_x + i * (card_w + card_gap);
        Card& card = screen.cards[static_cast<std::size_t>(i)];
        card.bounds = {card_x, cards_y, card_w, card_h};
        const kit::ArtCardLayout laid = kit::art_card_layout(card.bounds, probe);
        card.art_bounds = laid.art;
        card.name_bounds = laid.title;
        card.state_bounds = laid.detail;

        const int button_w = std::max(laid.controls.width, minimum_target);
        const kit::Rect main_button{laid.controls.x, laid.controls.y, button_w, button_h};
        kit::Rect demo_button = main_button;
        demo_button.y += button_h + button_gap;
        for (int index = 0; index < screen.control_count; ++index) {
            Control& control = screen.controls[static_cast<std::size_t>(index)];
            if (control.caption != ButtonCaption::quit && game_of(control.action) == card.game)
                place(
                    control, control.caption == ButtonCaption::play_demo ? demo_button : main_button
                );
        }
    }

    // Quit is drawn as the setup draws it, and takes a press as far up as a
    // finger needs. The footer's note takes the room right of it.
    const kit::Rect quit = kit::setup_buttons(nullptr, chrome_look(screen)).skip;
    const int note_x = quit.x + quit.width + frame.padding;
    screen.footer_bounds = {
        note_x, quit.y, std::max(w - frame.edge - frame.padding - note_x, 0), quit.height
    };
    for (int index = 0; index < screen.control_count; ++index) {
        Control& control = screen.controls[static_cast<std::size_t>(index)];
        if (control.caption != ButtonCaption::quit)
            continue;
        place(
            control,
            {quit.x, h - minimum_target, std::max(quit.width, minimum_target), minimum_target}
        );
        control.face = quit;
    }
}

Screen open(const Installs& installs, int width, int height) {
    Screen screen;
    screen.id = "oa_choose_game";
    screen.title = "Choose a game";
    const Presence totala = presence_of(installs.totala_full, installs.totala_demo);
    const Presence kingdoms = presence_of(installs.kingdoms_full, installs.kingdoms_demo);
    screen.cards[0] = make_card(Game::total_annihilation, totala, installs.totala_folder);
    screen.cards[1] = make_card(Game::kingdoms, kingdoms, installs.kingdoms_folder);
    // Play first, in the order the running choice check walks with Right.
    add_control(
        screen,
        "totala-play",
        main_caption(totala, installs.phone),
        main_action(Game::total_annihilation, totala)
    );
    add_control(
        screen,
        "kingdoms-play",
        main_caption(kingdoms, installs.phone),
        main_action(Game::kingdoms, kingdoms)
    );
    // A full game has no demo button beside it. The Library starts its demo.
    if (totala != Presence::found)
        add_control(
            screen,
            "totala-demo",
            ButtonCaption::play_demo,
            demo_action(Game::total_annihilation, installs.totala_demo)
        );
    if (kingdoms != Presence::found)
        add_control(
            screen,
            "kingdoms-demo",
            ButtonCaption::play_demo,
            demo_action(Game::kingdoms, installs.kingdoms_demo)
        );
    add_control(screen, "quit", ButtonCaption::quit, Action::cancel);
    layout(screen, width, height);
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

bool hover_pointer(Screen& screen, int x, int y) noexcept {
    const int under = control_at(screen, x, y, 0);
    if (under == screen.hover)
        return false;
    screen.hover = under;
    return true;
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

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two cards, kit-aligned layout in points, what each button does, and
// keys, a pad, a pointer and a finger.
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
/// The logo's side above the title, in points, and the least it is drawn there.
constexpr int logo_side_most = 72;
constexpr int logo_side_least = 40;
/// The room between the logo and the title under it.
constexpr int logo_gap = 8;
/// The least a picture's height is cropped to for the logo, in percent of its width.
constexpr int cropped_art_percent = 56;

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
    card.name =
        game == Game::total_annihilation ? "Total Annihilation" : "Total Annihilation: Kingdoms";
    if (presence == Presence::found)
        card.folder = std::move(folder);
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

    const int card_pad = metrics.padding;
    const int card_gap = metrics.space * 4;
    const int side_pad = std::max(metrics.window_padding, 20);
    const int available_w =
        std::max(w - 2 * side_pad, 2 * minimum_target + 4 * card_pad + card_gap);
    const int content_cap = std::min(available_w, max_card_width * 2 + card_gap);
    const int card_w = std::max((content_cap - card_gap) / 2, minimum_target + 2 * card_pad);
    const int content_w = card_w * 2 + card_gap;
    const int content_x = (w - content_w) / 2;

    const int title_h = metrics.title_size + 12;
    const int title_gap = metrics.section_gap;
    const int footer_gap = metrics.section_gap;
    const int footer_h = metrics.small_size + 10;
    const int outer_pad = std::max(metrics.window_padding, 16);

    kit::ArtCardLook probe;
    probe.padding = card_pad;
    probe.size_class = screen.size_class;
    const int button_h = minimum_target;
    const int button_gap = std::max(metrics.row_gap, 8);
    const int buttons_h = button_h + button_gap + button_h;
    const int body_h = kit::art_card_body_height(probe, buttons_h);

    const int fixed_h = title_h + title_gap + body_h + footer_gap + footer_h;
    // Room for the pictures, and for the logo above the title.
    const int spare = h - 2 * outer_pad - fixed_h;
    const int logo_room = spare - logo_gap - card_w * cropped_art_percent / 100;
    const bool logo_above = logo_room >= logo_side_least;
    const int logo_side = logo_above ? std::min(logo_room, logo_side_most) : title_h;
    const int logo_h = logo_above ? logo_side + logo_gap : 0;
    // A whole menu inside the card's border, four across by three down.
    const int whole_art = (card_w - 2) * 3 / 4;
    const int art_h = std::max(std::min(whole_art, spare - logo_h), 48);
    const int card_h = art_h + body_h;
    const int total_h = logo_h + title_h + title_gap + card_h + footer_gap + footer_h;
    const int top_y = std::max(outer_pad / 2, (h - total_h) / 2);

    const int title_y = top_y + logo_h;
    screen.logo_bounds = {
        logo_above ? (w - logo_side) / 2 : content_x, top_y, logo_side, logo_side
    };
    screen.title_bounds = {content_x, title_y, content_w, title_h};
    const int cards_y = title_y + title_h + title_gap;
    screen.footer_bounds = {content_x, cards_y + card_h + footer_gap, content_w, footer_h};

    probe.art_height = art_h;

    for (int i = 0; i < 2; ++i) {
        const int card_x = content_x + i * (card_w + card_gap);
        Card& card = screen.cards[static_cast<std::size_t>(i)];
        card.bounds = {card_x, cards_y, card_w, card_h};
        const kit::ArtCardLayout laid = kit::art_card_layout(card.bounds, probe);
        card.art_bounds = laid.art;
        card.name_bounds = laid.title;
        card.state_bounds = laid.detail;

        const int button_x = laid.controls.x;
        const int button_w = std::max(laid.controls.width, minimum_target);
        const int play_y = laid.controls.y;
        const int demo_y = play_y + button_h + button_gap;
        // Each card's main button, then its demo button: controls i and i + 2.
        Control& main_ctrl = screen.controls[static_cast<std::size_t>(i)];
        main_ctrl.x = button_x;
        main_ctrl.y = play_y;
        main_ctrl.width = button_w;
        main_ctrl.height = button_h;
        Control& demo_ctrl = screen.controls[static_cast<std::size_t>(i + 2)];
        demo_ctrl.x = button_x;
        demo_ctrl.y = demo_y;
        demo_ctrl.width = button_w;
        demo_ctrl.height = button_h;
    }
}

Screen open(const Installs& installs, int width, int height) {
    Screen screen;
    screen.id = "oa_choose_game";
    screen.tone = kit::ToneSet::neutral;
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
    add_control(
        screen,
        "totala-demo",
        ButtonCaption::play_demo,
        demo_action(Game::total_annihilation, installs.totala_demo)
    );
    add_control(
        screen,
        "kingdoms-demo",
        ButtonCaption::play_demo,
        demo_action(Game::kingdoms, installs.kingdoms_demo)
    );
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

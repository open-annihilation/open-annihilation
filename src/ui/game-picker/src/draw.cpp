// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two cards, in the neutral tones.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

namespace oa::ui::game_picker {
namespace {

using oa::data::languages::interface_text;
using namespace kit;

constexpr int width = 640;
constexpr int height = 480;

void label(const Canvas& canvas, const Rect& area, std::string_view text, Colour colour) {
    box_text(canvas, FontRole::regular, text, area, Align::centre, colour);
}

void panel(const Canvas& canvas, const Rect& bounds) {
    constexpr int corner = 12;
    fill_corner_rect(canvas, bounds, corner, colour::panel);
    outline_corner_rect(canvas, bounds, corner, colour::accent);
}

std::string_view shown_state(Presence presence) {
    switch (presence) {
    case Presence::found:
        return interface_text("Found");
    case Presence::not_found:
        return interface_text("Not found");
    case Presence::demo_only:
        return interface_text("Demo only");
    }
    return interface_text("Not found");
}

std::string_view shown_caption(ButtonCaption caption) {
    switch (caption) {
    case ButtonCaption::play:
        return interface_text("Play");
    case ButtonCaption::locate:
        return interface_text("Locate…");
    case ButtonCaption::set_up:
        return interface_text("Set up…");
    case ButtonCaption::play_demo:
        return interface_text("Play the Demo");
    }
    return interface_text("Play");
}

std::string_view shown_name(Game game) {
    if (game == Game::kingdoms)
        return interface_text("Total Annihilation: Kingdoms");
    return interface_text("Total Annihilation");
}

} // namespace

void draw(const Screen& screen, const kit::Canvas& canvas) {
    if (!screen.id)
        return;
    if (!targets_fit(screen))
        throw std::logic_error("Game button smaller than 44 points");
    kit::set_active_tone_set(screen.tone);
    fill_rect(canvas, {0, 0, width, height}, colour::band);
    label(canvas, {0, 28, width, 36}, interface_text(screen.title), colour::text);
    for (int i = 0; i < 2; ++i) {
        const int left = 52 + 276 * i;
        panel(canvas, {left, 78, 260, 300});
        const Card& card = screen.cards[static_cast<std::size_t>(i)];
        label(canvas, {left, 96, 260, 32}, shown_name(card.game), colour::text);
        fill_rect(canvas, {left + 98, 136, 64, 2}, colour::accent);
        label(
            canvas,
            {left, 156, 260, kit::compact_metrics.control_height},
            shown_state(card.presence),
            colour::text_tertiary
        );
    }
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[static_cast<std::size_t>(index)];
        const Rect rect{control.x, control.y, control.width, control.height};
        const bool selected = index == screen.focus;
        ButtonLook look;
        look.caption = std::string(shown_caption(control.caption));
        look.style =
            control.caption == ButtonCaption::play_demo ? ButtonStyle::filled : ButtonStyle::accent;
        look.enabled = true;
        look.hovered = selected;
        draw_button(canvas, rect, look);
        if (selected)
            outline_rect(
                canvas,
                {control.x - 2, control.y - 2, control.width + 4, control.height + 4},
                colour::focus
            );
    }
    label(
        canvas,
        {32, 440, 576, 28},
        interface_text("Switch games any time from the main menu or from Settings."),
        colour::text_tertiary
    );
}

} // namespace oa::ui::game_picker

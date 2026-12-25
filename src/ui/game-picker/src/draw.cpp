// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, drawn entirely through the OA UI kit in the setup's frame.
#include "oa/ui/game_picker/picker.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

namespace oa::ui::game_picker {
namespace {

using oa::data::languages::interface_text;

/// Returns the translated caption for one picker button.
[[nodiscard]] std::string_view shown_caption(ButtonCaption caption) {
    switch (caption) {
    case ButtonCaption::play:
        return interface_text("Play");
    case ButtonCaption::locate:
        return interface_text("Locate…");
    case ButtonCaption::set_up:
        return interface_text("Set up…");
    case ButtonCaption::play_demo:
        return interface_text("Play the Demo");
    case ButtonCaption::quit:
        return interface_text("Quit");
    }
    return interface_text("Play");
}

/// Where a cropped menu is cut, from 0 (its top kept) to 100 (its bottom
/// kept), so that even the low banner of a phone's window shows the whole of
/// the game's name: Kingdoms' is near its menu's top, Total Annihilation's
/// nearer the middle.
[[nodiscard]] constexpr int menu_crop_percent(Game game) noexcept {
    return game == Game::kingdoms ? 10 : 36;
}

/// Returns the translated display name for one game.
[[nodiscard]] std::string_view shown_name(Game game) {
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
    if (!kit::can_draw(canvas))
        return;

    kit::Canvas chrome_canvas = canvas;
    if (screen.logo.valid())
        chrome_canvas.icon = {screen.logo.width, screen.logo.height, screen.logo.rgba};
    kit::SetupChromeLook chrome = chrome_look(screen);
    if (screen.hover >= 0 && screen.hover < screen.control_count)
        chrome.skip_hovered =
            screen.controls[static_cast<std::size_t>(screen.hover)].caption == ButtonCaption::quit;
    kit::draw_setup_chrome(chrome_canvas, chrome);
    kit::box_text(
        canvas,
        kit::TextLevel::title,
        interface_text(screen.title),
        screen.title_bounds,
        kit::Align::centre,
        kit::colour::text
    );

    const kit::Metrics& metrics = kit::metrics_of(screen.size_class);
    for (int i = 0; i < 2; ++i) {
        const Card& card = screen.cards[static_cast<std::size_t>(i)];
        kit::ArtCardLook look;
        if (card.art.valid())
            look.picture = {card.art.width, card.art.height, card.art.rgba};
        look.title = std::string(shown_name(card.game));
        if (card.presence == Presence::not_found) {
            // The short state, as on the other cards, then what to do: under
            // it, or in the well when there is no picture.
            look.detail = std::string(interface_text("Not found"));
            const std::string what_to_do = state_description(card.presence, card.folder);
            if (card.art.valid())
                look.detail += "\n" + what_to_do;
            else
                look.placeholder = what_to_do;
        } else {
            look.detail = state_description(card.presence, card.folder);
        }
        look.show_detail_dot = true;
        look.detail_dot_filled = card.presence != Presence::not_found;
        look.art_height = card.art_bounds.height;
        look.picture_bias_percent = menu_crop_percent(card.game);
        look.padding = metrics.padding;
        look.size_class = screen.size_class;
        kit::draw_art_card(canvas, card.bounds, look);
    }

    kit::DisplayList list;
    for (int index = 0; index < screen.control_count; ++index) {
        const Control& control = screen.controls[static_cast<std::size_t>(index)];
        if (control.caption == ButtonCaption::quit) {
            // The frame has drawn it.
            if (index == screen.focus)
                kit::add_focus_ring(list, control.face, true);
            continue;
        }
        kit::ButtonLook look;
        look.caption = std::string(shown_caption(control.caption));
        look.style = control.caption == ButtonCaption::play_demo ? kit::ButtonStyle::plain
                                                                 : kit::ButtonStyle::accent;
        look.font = kit::FontRole::regular;
        look.enabled = true;
        look.hovered = index == screen.hover;
        kit::add_button(list, control.face, look, index, control.id ? control.id : "");
        if (index == screen.focus)
            kit::add_focus_ring(list, control.face, true);
    }
    kit::paint(canvas, list);

    const std::string_view footer =
        interface_text("Switch games any time in the Library, under Games.");
    const kit::Measure footer_measure = [&canvas](std::string_view text) {
        return kit::measure_text(canvas, kit::TextLevel::small, text);
    };
    const std::string fitted_footer = kit::fit(footer, screen.footer_bounds.width, footer_measure);
    kit::box_text(
        canvas,
        kit::TextLevel::small,
        fitted_footer,
        screen.footer_bounds,
        kit::Align::right,
        kit::colour::hint
    );
}

} // namespace oa::ui::game_picker

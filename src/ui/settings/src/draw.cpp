// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The OA buttons over a menu, and the open dialog.
#include "oa/ui/settings/settings.hpp"

#include "settings_dialog.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace oa::ui::settings {
using game_switch::Action;
using game_switch::Control;
using game_switch::Screen;

namespace {

using oa::data::languages::interface_text;
using namespace kit;

constexpr int width = 640;
constexpr int height = 480;

/// Draws one OA button: the Library's or Settings' shipped picture, or the
/// disc that starts the other game.
///
/// @param canvas the menu's canvas
/// @param control the button
/// @param state how it looks
/// @param screen the menu it stands on
/// @param icons the shipped pictures
void draw_mark(
    const Canvas& canvas,
    const Control& control,
    OaButtonState state,
    const Screen& screen,
    const MarkIcons& icons
) {
    const int side = control.drawn_width;
    Canvas placed = placed_at(
        canvas, {control.x + (control.width - side) / 2, control.y + (control.height - side) / 2}
    );
    const std::string_view name(control.id);
    const bool library = name == "library";
    if (!library && name != "settings") {
        draw_game_switch(
            placed, {0, 0, side, side}, state, screen.kingdoms_main_menu ? "TA" : "TA:K"
        );
        return;
    }
    // The count's badge is 11 points high at every size, and the dialogs' fonts
    // would not fit it. Without them the smooth canvas draws the count in the
    // small size, as the other game's enlarged buttons do.
    if (placed.smooth.painter)
        placed.fonts = nullptr;
    if (icons.read)
        placed.icon = icons.read(icons.context, library, side);
    draw_menu_icon_button(
        placed, side, state, false, library ? screen.library_mark : OaButtonMark{}
    );
}

/// Gives a picture's pixels to a host, where it is not clear.
///
/// @param pixels the picture
/// @param at its top left on the host's picture
/// @param blended false gives every pixel as opaque
/// @param context given back to pixel
/// @param pixel takes one pixel, as Overlay::draw's
void give_pixels(
    const paint::Canvas& pixels,
    kit::Point at,
    bool blended,
    void* context,
    void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)
) {
    const auto& rgba = pixels.rgba;
    std::size_t offset = 0;
    for (int y = 0; y < pixels.height; ++y)
        for (int x = 0; x < pixels.width; ++x, offset += 4)
            if (const uint8_t alpha = rgba.at(offset + 3))
                pixel(
                    context,
                    at.x + x,
                    at.y + y,
                    rgba[offset],
                    rgba[offset + 1],
                    rgba[offset + 2],
                    blended ? alpha : uint8_t{255}
                );
}

/// Draws a menu's buttons.
///
/// @param screen the menu
/// @param faces the fonts of the count and the short names
/// @param icons the pictures of the Library and Settings buttons
/// @return a picture of the menu's size, or larger where a button lies past it
paint::Canvas marks_picture(
    const Screen& screen, oa::platform::text_font::FontStack* faces, const MarkIcons& icons
) {
    // A battle larger than the installed menus moves its panel past their edges.
    int right = width;
    int bottom = height;
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        right = std::max(right, control.x + control.width);
        bottom = std::max(bottom, control.y + control.height);
    }
    auto pixels = paint::make_canvas(right, bottom);
    paint::Painter painter(pixels);
    kit::Fonts fonts;
    fonts.modern = faces;
    fonts.size_class = kit::size_class_of(width, height);
    kit::Canvas canvas;
    canvas.fonts = &fonts;
    canvas.smooth.painter = &painter;
    canvas.smooth.fonts = fonts.modern;
    draw_screen(screen, canvas, icons);
    return pixels;
}
} // namespace

void draw_game_switch(
    const kit::Canvas& canvas,
    const kit::Rect& face,
    kit::OaButtonState state,
    std::string_view name
) {
    const auto fill = state == OaButtonState::pressed   ? colour::accent_held
                      : state == OaButtonState::hovered ? colour::accent_light
                                                        : colour::accent;
    fill_round_rect(canvas, face, face.width / 2, fill);
    if (!name.empty())
        box_text(canvas, FontRole::regular, name, face, Align::centre, colour::on_accent);
}

void draw_screen(const Screen& screen, const kit::Canvas& canvas, const MarkIcons& icons) {
    if (!screen.id)
        return;
    if (!targets_fit(screen))
        throw std::logic_error("Game button smaller than 44 points");
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        const Rect rect{control.x, control.y, control.width, control.height};
        const bool selected = index == screen.focus;
        if (control.drawn_width) {
            const auto state = !selected          ? OaButtonState::idle
                               : screen.mark_held ? OaButtonState::pressed
                                                  : OaButtonState::hovered;
            draw_mark(canvas, control, state, screen, icons);
            continue;
        }
        ButtonLook look;
        look.caption = interface_text(control.label_key);
        look.style = control.action == Action::cancel ? ButtonStyle::plain : ButtonStyle::accent;
        look.enabled = control.action != Action::none;
        look.hovered = selected;
        draw_button(canvas, rect, look);
        if (selected)
            outline_rect(
                canvas,
                {control.x - 2, control.y - 2, control.width + 4, control.height + 4},
                colour::focus
            );
    }
}

paint::Canvas Overlay::draw_dialog() const {
    auto pixels = paint::make_canvas(place_.width, place_.height);
    paint::Painter painter(pixels);
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    fonts.size_class = room_.size_class;
    kit::Canvas canvas;
    canvas.fonts = &fonts;
    canvas.smooth.painter = &painter;
    canvas.smooth.fonts = fonts.modern;
    canvas.smooth.scale_percent = canvas_.scale_percent;
    if (settings_open_)
        settings_->draw(canvas, list_);
    else if (question_)
        kit::draw_question(canvas, *question_);
    else if (iron_notice_)
        kit::draw_notice(canvas, *iron_notice_);
    else if (model_)
        library::draw_library(canvas, list_);
    else if (tour_)
        first_run::draw(canvas, tour_->scene, tour_->session);
    return pixels;
}

void Overlay::draw(
    void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)
) const {
    if (dialog_open())
        // The tour's dim is blended over the menu. Every other dialog covers it.
        give_pixels(draw_dialog(), {place_.x, place_.y}, tour_.has_value(), context, pixel);
    else
        give_pixels(marks_picture(screen_, fonts_.get(), icons), {}, true, context, pixel);
}

void Overlay::draw_marks(
    void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t, uint8_t)
) const {
    Screen marks = menu_;
    marks.focus = -1;
    give_pixels(marks_picture(marks, fonts_.get(), icons), {}, true, context, pixel);
}
} // namespace oa::ui::settings

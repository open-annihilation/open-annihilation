// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first choice and the Library over the menu.
#include "oa/ui/settings/settings.hpp"

#include "settings_dialog.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components.hpp"

#include <stdexcept>

namespace oa::ui::settings {
namespace {

using oa::data::languages::interface_text;
using namespace kit;

constexpr int width = 640;
constexpr int height = 480;

void label(const Canvas& canvas, const Rect& area, std::string_view text, Colour colour) {
    box_text(canvas, FontRole::regular, text, area, Align::centre, colour);
}

void panel(const Canvas& canvas, const Rect& bounds) {
    fill_corner_rect(canvas, bounds, 12, colour::panel);
    outline_corner_rect(canvas, bounds, 12, colour::accent);
}

/// Paints the parchment face, chased rim and ink of a menu medallion.
void medallion(const Canvas& canvas, const Control& control, bool selected) {
    constexpr int side = 32;
    constexpr paint::Rgba ink{53, 29, 10, 255};
    constexpr paint::Rgba gold{205, 145, 47, 255};
    constexpr paint::Rgba light{255, 234, 147, 255};
    constexpr paint::Rgba parchment{243, 210, 142, 255};
    constexpr paint::Spot centre{16, 16};
    constexpr float pen = 2;
    const int x = control.x + (control.width - side) / 2;
    const int y = control.y + (control.height - side) / 2;
    auto face = paint::make_canvas(side, side);
    paint::Painter painter(face);
    painter.fill_circle(centre, 16, ink);
    painter.fill_circle(centre, 15, gold);
    painter.fill_circle({15.5F, 15}, 14, light);
    painter.fill_circle(centre, 13.5F, ink);
    painter.fill_circle(centre, 12.5F, selected ? light : parchment);
    const auto stroke = [&](paint::Spot a, paint::Spot b) { painter.stroke_line(a, b, pen, ink); };
    if (control.action == Action::open_library) {
        // Two bound volumes and a third leaning against them.
        painter.outline_rect({8, 10, 5, 13}, 2, ink);
        painter.outline_rect({12, 8, 5, 15}, 2, ink);
        stroke({19, 10}, {23, 21});
        stroke({10, 14}, {11, 14});
        stroke({14, 18}, {15, 18});
    } else if (control.action == Action::open_settings) {
        constexpr std::array<paint::Spot, 8> teeth{
            {{16, 7},
             {22.4F, 9.6F},
             {25, 16},
             {22.4F, 22.4F},
             {16, 25},
             {9.6F, 22.4F},
             {7, 16},
             {9.6F, 9.6F}}
        };
        for (auto tip : teeth)
            painter.stroke_line(centre, tip, 3.5F, ink);
        painter.fill_circle(centre, 7.6F, ink);
        painter.fill_circle(centre, 5.4F, selected ? light : parchment);
        painter.outline_circle(centre, 3, pen, ink);
    } else {
        stroke({8, 12}, {23, 12});
        stroke({19, 8}, {23, 12});
        stroke({19, 16}, {23, 12});
        stroke({9, 20}, {24, 20});
        stroke({13, 16}, {9, 20});
        stroke({13, 24}, {9, 20});
    }
    if (selected) {
        constexpr int rim = 4;
        const Rect halo{x - rim, y - rim, side + 2 * rim, side + 2 * rim};
        fill_round_rect(canvas, halo, halo.width / 2, {255, 224, 89});
        outline_round_rect(canvas, halo, halo.width / 2, colour::text);
    }
    draw_picture(canvas, {x, y, side, side}, {side, side, face.rgba});
}

void mark(const Canvas& canvas, const Control& control, bool selected, bool held) {
    const int side = control.drawn_width;
    const bool settings = control.action == Action::open_settings;
    constexpr int pause_inset = 2;
    const int x = control.x + (control.width - side) / 2 + (settings ? pause_inset : 0);
    const int y = control.y + (control.height - side) / 2;
    if (settings || std::string_view(control.id) == "library")
        draw_oa_button(
            placed_at(canvas, {x, y}),
            side,
            !selected ? OaButtonState::idle
            : held    ? OaButtonState::pressed
                      : OaButtonState::hovered
        );
    else {
        fill_round_rect(canvas, {x, y, side, side}, side / 2, colour::accent);
        label(canvas, {x, y, side, side}, "TA", colour::on_accent);
    }
    if (selected && !settings) {
        fill_rect(canvas, {100, 434, 440, 32}, colour::band);
        label(canvas, {100, 434, 440, 32}, interface_text(control.label_key), colour::text);
    }
}
} // namespace

void draw_screen(const Screen& screen, const kit::Canvas& canvas) {
    if (!screen.id)
        return;
    if (!targets_fit(screen))
        throw std::logic_error("Game button smaller than 44 points");
    const std::string_view id = screen.id;
    if (id == "oa_choose_game") {
        fill_rect(canvas, {0, 0, width, height}, colour::band);
        label(canvas, {0, 94, width, 40}, interface_text(screen.title), colour::text);
        for (int i = 0; i < 2; ++i) {
            const int left = 52 + 276 * i;
            panel(canvas, {left, 158, 260, 180});
            label(
                canvas,
                {left, 182, 260, 36},
                i == 0 ? "Total Annihilation" : interface_text("Total Annihilation: Kingdoms"),
                colour::text
            );
            fill_rect(canvas, {left + 98, 230, 64, 2}, colour::accent);
        }
    }
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        const Rect rect{control.x, control.y, control.width, control.height};
        const bool selected = index == screen.focus;
        if (screen.kingdoms_main_menu) {
            medallion(canvas, control, selected);
            continue;
        }
        if (control.drawn_width)
            mark(canvas, control, selected, screen.mark_held);
        else {
            ButtonLook look;
            look.caption = interface_text(control.label_key);
            look.style =
                control.action == Action::cancel ? ButtonStyle::plain : ButtonStyle::accent;
            look.enabled = control.action != Action::none;
            look.hovered = selected;
            draw_button(canvas, rect, look);
        }
        if (selected && control.action != Action::open_settings)
            outline_rect(
                canvas,
                {control.x - 2, control.y - 2, control.width + 4, control.height + 4},
                colour::focus
            );
    }
}

void Overlay::draw(void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t)) const {
    const auto size = modal() ? viewport_ : kit::Point{width, height};
    auto pixels = paint::make_canvas(size.x, size.y);
    paint::Painter painter(pixels);
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    fonts.size_class = kit::size_class_of(size.x, size.y);
    kit::Canvas canvas;
    canvas.fonts = &fonts;
    canvas.smooth.painter = &painter;
    canvas.smooth.fonts = fonts.modern;
    if (settings_open_)
        settings_->draw(canvas, list_);
    else if (question_)
        kit::draw_question(kit::placed_at(canvas, origin_), *question_);
    else if (model_)
        library::draw_library(kit::placed_at(canvas, origin_), list_);
    else
        draw_screen(screen_, canvas);
    const auto& rgba = pixels.rgba;
    std::size_t offset = 0;
    for (int y = 0; y < size.y; ++y)
        for (int x = 0; x < size.x; ++x, offset += 4)
            if (rgba.at(offset + 3))
                pixel(context, x, y, rgba[offset], rgba[offset + 1], rgba[offset + 2]);
}
} // namespace oa::ui::settings

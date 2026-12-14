// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game chooser, Games and the question the player answers before switching.
#include "oa/ui/settings/settings.hpp"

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

void paragraph(const Canvas& canvas, int y, const char* words, int line_width) {
    const auto lines = wrap(interface_text(words), line_width, [&](std::string_view line) {
        return measure_text(canvas, FontRole::small, line);
    });
    for (const auto& line : lines) {
        box_text(
            canvas, FontRole::small, line, {0, y, width, 18}, Align::centre, colour::text_secondary
        );
        y += 18;
    }
}

void panel(const Canvas& canvas, const Rect& bounds) {
    fill_corner_rect(canvas, bounds, 12, colour::panel);
    outline_corner_rect(canvas, bounds, 12, colour::accent);
}

void mark(const Canvas& canvas, const Control& control, bool selected) {
    const int side = control.drawn_width;
    const int x = control.x + (control.width - side) / 2;
    const int y = control.y + (control.height - side) / 2;
    if (control.action == Action::open_settings)
        draw_oa_button(
            placed_at(canvas, {x, y}), side, selected ? OaButtonState::hovered : OaButtonState::idle
        );
    else {
        fill_round_rect(canvas, {x, y, side, side}, side / 2, colour::accent);
        label(canvas, {x, y, side, side}, "TA", colour::on_accent);
    }
    if (selected) {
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
    } else if (id == "oa_box_game_switch") {
        panel(canvas, {98, 114, 444, 220});
        label(canvas, {100, 128, 440, 36}, interface_text(screen.title), colour::text);
        paragraph(canvas, 174, screen.message, 396);
    } else if (id == "oa_settings__games") {
        panel(canvas, {56, 70, 528, 324});
        label(
            canvas, {60, 82, 520, 36}, interface_text("Open Annihilation settings"), colour::text
        );
        label(canvas, {60, 116, 520, 26}, interface_text(screen.title), colour::accent_light);
        fill_rect(canvas, {84, 147, 472, 1}, colour::accent);
        const bool ta = screen.playing == GameShown::totala;
        const std::string_view kingdoms = interface_text("Total Annihilation: Kingdoms");
        label(canvas, {80, 154, 228, 46}, ta ? "Total Annihilation" : kingdoms, colour::text);
        label(canvas, {344, 154, 228, 46}, ta ? kingdoms : "Total Annihilation", colour::text);
        label(
            canvas, {80, 210, 228, 44}, interface_text(screen.playing_badge), colour::accent_light
        );
        if (screen.message)
            label(
                canvas, {344, 258, 228, 24}, interface_text(screen.message), colour::text_secondary
            );
        if (screen.locked)
            paragraph(canvas, 286, screen.locked, 488);
    }
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        const Rect rect{control.x, control.y, control.width, control.height};
        const bool selected = index == screen.focus;
        if (control.drawn_width)
            mark(canvas, control, selected);
        else {
            ButtonLook look;
            look.caption = interface_text(control.label_key);
            look.style =
                control.action == Action::cancel ? ButtonStyle::plain : ButtonStyle::accent;
            look.enabled = control.action != Action::none;
            look.hovered = selected;
            draw_button(canvas, rect, look);
        }
        if (selected)
            outline_rect(
                canvas,
                {control.x - 2, control.y - 2, control.width + 4, control.height + 4},
                colour::focus
            );
    }
}

void Overlay::draw(void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t)) const {
    auto pixels = paint::make_canvas(width, height);
    paint::Painter painter(pixels);
    kit::Fonts fonts;
    fonts.modern = fonts_.get();
    kit::Canvas canvas;
    canvas.fonts = &fonts;
    canvas.smooth.painter = &painter;
    canvas.smooth.fonts = fonts.modern;
    draw_screen(screen_, canvas);
    const auto& rgba = pixels.rgba;
    std::size_t offset = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x, offset += 4)
            if (rgba.at(offset + 3))
                pixel(context, x, y, rgba[offset], rgba[offset + 1], rgba[offset + 2]);
}
} // namespace oa::ui::settings

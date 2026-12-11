// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mini windows: their parts, a collapsed window's strip, the title band's
// buttons and handle, a section header's caret, the kit's buttons, filter
// chips, field and switch at a tool's size, the scroll bar and a hover tip,
// each in the kit's colours, drawn on a black picture in a synthetic font.

#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/mini_window.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
namespace renderer = oa::ui::frontend_renderer;

renderer::Surface black(int32_t width, int32_t height) {
    renderer::Surface surface;
    surface.width = static_cast<uint32_t>(width);
    surface.height = static_cast<uint32_t>(height);
    surface.rgb.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3, 0);
    return surface;
}

/// A synthetic font: glyph b is 2 + b % 4 columns by 8 rows, every pixel set.
kit::Fonts block_fonts() {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 1);
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

const kit::Fonts& fonts() {
    static const kit::Fonts loaded = block_fonts();
    return loaded;
}

kit::Canvas canvas_on(renderer::Surface& surface) {
    return {&surface, {0, 0, 1, {}}, &fonts(), {}};
}

/// Returns a pixel's colour.
std::array<uint8_t, 3> pixel(const renderer::Surface& surface, int32_t x, int32_t y) {
    const std::size_t at =
        (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3;
    return {surface.rgb[at], surface.rgb[at + 1], surface.rgb[at + 2]};
}

/// Tells whether a pixel is a colour, each channel within one.
bool near(const renderer::Surface& surface, int32_t x, int32_t y, kit::Colour colour) {
    const std::array<uint8_t, 3> got = pixel(surface, x, y);
    const auto close = [](uint8_t one, uint8_t other) {
        return one + 1 >= other && other + 1 >= one;
    };
    const bool same = close(got[0], colour.r) && close(got[1], colour.g) && close(got[2], colour.b);
    if (!same)
        std::fprintf(
            stderr,
            "pixel %d,%d is %02x%02x%02x, not %02x%02x%02x\n",
            x,
            y,
            got[0],
            got[1],
            got[2],
            colour.r,
            colour.g,
            colour.b
        );
    return same;
}

/// Tells whether a pixel is still black, without a word when it is not.
bool untouched(const renderer::Surface& surface, int32_t x, int32_t y) {
    const std::array<uint8_t, 3> got = pixel(surface, x, y);
    return got[0] == 0 && got[1] == 0 && got[2] == 0;
}

/// Tells whether a pixel is a colour, each channel within one, without a word.
bool near_quietly(const renderer::Surface& surface, int32_t x, int32_t y, kit::Colour colour) {
    const std::array<uint8_t, 3> got = pixel(surface, x, y);
    const auto close = [](uint8_t one, uint8_t other) {
        return one + 1 >= other && other + 1 >= one;
    };
    return close(got[0], colour.r) && close(got[1], colour.g) && close(got[2], colour.b);
}

bool same_rect(const kit::Rect& one, const kit::Rect& other) {
    return one.x == other.x && one.y == other.y && one.width == other.width &&
           one.height == other.height;
}

void a_window_lays_its_parts_out() {
    const kit::Rect frame{10, 20, 200, 100};
    const kit::MiniWindowSpec every{true, true, true, true};
    kit::MiniWindowParts parts = kit::mini_window_parts(frame, every, false);
    OA_CHECK(same_rect(parts.frame, frame));
    OA_CHECK(same_rect(parts.title_bar, {10, 20, 200, kit::mini_title_height}));
    // The title band holds a text field, a hairline above and below.
    OA_CHECK(kit::mini_title_height == kit::compact_metrics.field_height + 2);
    // From the right, the dialogs' title inset in: the close mark, then the collapse button.
    OA_CHECK(same_rect(parts.close, {184, 22, 14, 14}));
    OA_CHECK(same_rect(parts.collapse, {166, 22, 14, 14}));
    // The handle stands at the title inset, a press taking it from the edge;
    // the title follows it after the header's gap.
    OA_CHECK(same_rect(parts.grip, {11, 20, kit::mini_title_inset - 1 + kit::grip_width, 18}));
    OA_CHECK(parts.title.x == 34 && parts.title.x + parts.title.width == 162);
    // The body inside the edge under the title band, over the foot.
    OA_CHECK(same_rect(parts.body, {11, 38, 198, 74}));
    OA_CHECK(same_rect(parts.foot, {11, 112, 198, kit::mini_foot_height}));
    OA_CHECK(same_rect(parts.resize, {202, 112, kit::mini_foot_height, kit::mini_foot_height}));

    // Collapsed: the title band alone, its buttons where they were.
    parts = kit::mini_window_parts(frame, every, true);
    OA_CHECK(same_rect(parts.frame, {10, 20, 200, kit::mini_title_height}));
    OA_CHECK(parts.body.width == 0 && parts.foot.width == 0 && parts.resize.width == 0);
    OA_CHECK(same_rect(parts.collapse, {166, 22, 14, 14}));

    // A docked window: no handle, no close mark, no foot; its title at the
    // dialogs' title inset, as Settings' title is from its window's edge.
    const kit::MiniWindowSpec docked{};
    parts = kit::mini_window_parts(frame, docked, false);
    OA_CHECK(parts.grip.width == 0 && parts.close.width == 0 && parts.foot.width == 0);
    OA_CHECK(same_rect(parts.collapse, {184, 22, 14, 14}));
    OA_CHECK(parts.title.x == 10 + kit::compact_metrics.padding);
    OA_CHECK(parts.title.x + parts.title.width == 180);
    OA_CHECK(same_rect(parts.body, {11, 38, 198, 81}));

    // A strip lower than a title band keeps its own height; nothing for no room.
    parts = kit::mini_window_parts({0, 0, 50, 6}, docked, false);
    OA_CHECK(parts.title_bar.height == 6 && parts.body.height == 0);
    parts = kit::mini_window_parts({0, 0, 0, 30}, docked, false);
    OA_CHECK(parts.title_bar.width == 0 && parts.collapse.width == 0);
}

/// Tells whether a pixel is brighter than a colour in every channel.
bool brighter(const renderer::Surface& surface, int32_t x, int32_t y, kit::Colour than) {
    const std::array<uint8_t, 3> got = pixel(surface, x, y);
    return got[0] > than.r && got[1] > than.g && got[2] > than.b;
}

void a_window_is_drawn() {
    renderer::Surface surface = black(240, 140);
    const kit::Canvas canvas = canvas_on(surface);
    const kit::MiniWindowParts parts =
        kit::mini_window_parts({10, 20, 200, 100}, {true, true, true, true}, false);
    kit::MiniWindowLook look;
    look.title = "console";
    look.floating = true;
    kit::draw_mini_window(canvas, parts, look);
    // The dialog's face over black, at the face's opacity.
    const kit::Colour face = kit::mixed(kit::colour::panel, {0, 0, 0}, kit::mini_face_opacity);
    OA_CHECK(near(surface, 100, 70, face));
    // The strong edge along the top, its corner rounded, the rule under the title band.
    OA_CHECK(near(surface, 60, 20, kit::colour::strong_edge));
    OA_CHECK(near(surface, 10, 20, {0, 0, 0}));
    OA_CHECK(near(surface, 10, 70, kit::colour::strong_edge));
    OA_CHECK(near(surface, 60, 37, kit::colour::rule));
    // The title band in the bars' colour beside the words.
    OA_CHECK(near(surface, 150, 24, kit::colour::band));
    // The collapse button: the control border, no face at rest, a minus in the text colour.
    OA_CHECK(near(surface, 173, 22, kit::colour::control_border));
    OA_CHECK(near(surface, 168, 25, kit::colour::band));
    OA_CHECK(near(surface, 172, 28, kit::colour::text));
    OA_CHECK(near(surface, 172, 26, kit::colour::band));
    // The close mark: the kit's, its cross in the text colour.
    OA_CHECK(near(surface, 191, 22, kit::colour::control_border));
    OA_CHECK(brighter(surface, 191, 29, kit::colour::band));
    // The handle's dots lie in their room, left of the title.
    bool dotted = false;
    for (int32_t y = 23; y < 35; ++y)
        for (int32_t x = 22; x < 28; ++x)
            dotted = dotted || !near_quietly(surface, x, y, kit::colour::band);
    OA_CHECK(dotted);
    // A floating window's shadow darkens what lies below it.
    renderer::Surface grey = black(240, 140);
    std::fill(grey.rgb.begin(), grey.rgb.end(), uint8_t{100});
    kit::draw_mini_window(canvas_on(grey), parts, look);
    const std::array<uint8_t, 3> shaded = pixel(grey, 100, 121);
    OA_CHECK(shaded[0] < 100 && shaded[0] > 0);
    OA_CHECK(pixel(grey, 100, 125)[0] == 100);
    // Moved, the edge takes the accent.
    renderer::Surface moved = black(240, 140);
    look.dragged = true;
    kit::draw_mini_window(canvas_on(moved), parts, look);
    OA_CHECK(near(moved, 60, 20, kit::colour::accent));
    look.dragged = false;

    // Collapsed, the button shows a plus and nothing is drawn under the band.
    renderer::Surface strip = black(240, 140);
    const kit::Canvas strip_canvas = canvas_on(strip);
    look.collapsed = true;
    look.floating = false;
    kit::draw_mini_window(
        strip_canvas,
        kit::mini_window_parts({10, 20, 200, 100}, {true, true, true, true}, true),
        look
    );
    OA_CHECK(near(strip, 172, 26, kit::colour::text));
    OA_CHECK(near(strip, 172, 28, kit::colour::text));
    OA_CHECK(near(strip, 100, 45, {0, 0, 0}));
    OA_CHECK(near(strip, 60, 37, kit::colour::strong_edge));
    OA_CHECK(near(strip, 150, 30, kit::colour::band));

    // The title's width: the regular font's tracked capitals, or as it is.
    OA_CHECK(kit::mini_title_width(nullptr, "Console", true) == 7 * 6 + 6);
    OA_CHECK(
        kit::mini_title_width(&fonts(), "ab", false) ==
        kit::text_width(fonts(), kit::FontRole::regular, "ab")
    );
    OA_CHECK(
        kit::mini_title_width(&fonts(), "ab", true) ==
        kit::tracked_width(fonts(), kit::FontRole::regular, "AB", kit::mini_title_tracking)
    );
}

void a_section_header_points_its_caret() {
    renderer::Surface surface = black(120, 40);
    const kit::Canvas canvas = canvas_on(surface);
    kit::MiniSectionLook look;
    look.title = "weapons";
    look.count = "3";
    kit::draw_mini_section(canvas, {0, 0, 100, kit::mini_section_height}, look);
    // Open: a caret pointing down in the accent at the title inset, its
    // widest row on top, under the rule.
    OA_CHECK(near(surface, 15, 5, kit::colour::accent));
    OA_CHECK(near(surface, 19, 5, kit::colour::accent));
    OA_CHECK(near(surface, 17, 7, kit::colour::accent));
    OA_CHECK(near(surface, 3, 5, {0, 0, 0}));
    OA_CHECK(near(surface, 50, 0, kit::colour::rule));
    kit::draw_mini_section(
        canvas, {0, 20, 100, kit::mini_section_height}, {"weapons", "3", true, false}
    );
    // Collapsed: pointing right, its tallest column at the left; no face at rest.
    OA_CHECK(near(surface, 16, 24, kit::colour::accent));
    OA_CHECK(near(surface, 16, 28, kit::colour::accent));
    OA_CHECK(near(surface, 18, 26, kit::colour::accent));
    OA_CHECK(near(surface, 15, 25, {0, 0, 0}));
    // Under the pointer: the hover surface.
    kit::draw_mini_section(
        canvas, {0, 0, 100, kit::mini_section_height}, {"weapons", "3", false, true}
    );
    OA_CHECK(near(surface, 1, 9, kit::colour::hover));

    renderer::Surface body = black(40, 20);
    kit::draw_mini_section_body(canvas_on(body), {0, 0, 40, 20});
    OA_CHECK(near(body, 20, 10, kit::colour::list));
    OA_CHECK(near(body, 0, 19, kit::colour::list));
}

void buttons_filters_fields_switches_and_the_scroll_bar() {
    renderer::Surface surface = black(200, 80);
    const kit::Canvas canvas = canvas_on(surface);
    // The action offered: the accent's face; a plain one raised in its
    // border; a disabled one no face in the control border; one that is on
    // pressed in to the hover surface.
    kit::draw_mini_button(canvas, {0, 0, 40, 16}, {"", false, false, true, true});
    OA_CHECK(near(surface, 20, 8, kit::colour::accent));
    kit::draw_mini_button(canvas, {50, 0, 40, 16}, {"", false, false, true, false});
    OA_CHECK(near(surface, 70, 8, kit::colour::raised));
    OA_CHECK(near(surface, 70, 0, kit::colour::raised_border));
    kit::draw_mini_button(canvas, {100, 0, 40, 16}, {"", false, false, false, true});
    OA_CHECK(near(surface, 120, 8, {0, 0, 0}));
    OA_CHECK(near(surface, 120, 0, kit::colour::control_border));
    kit::draw_mini_button(canvas, {150, 0, 40, 16}, {"", false, true, true, false});
    OA_CHECK(near(surface, 170, 8, kit::colour::raised_held));

    // A filter on: the selected surface inside the accent's edge; off: the
    // label's flat tint inside its border; a seat's swatch before its words.
    kit::draw_mini_filter(canvas, {0, 20, 40, 16}, {"", false, true, std::nullopt});
    OA_CHECK(near(surface, 20, 28, kit::colour::list_selected));
    OA_CHECK(near(surface, 20, 21, kit::colour::accent));
    kit::draw_mini_filter(canvas, {50, 20, 40, 16}, {"", false, false, std::nullopt});
    OA_CHECK(near(surface, 70, 28, kit::colour::chip_face));
    OA_CHECK(near(surface, 70, 21, kit::colour::chip_border));
    kit::draw_mini_filter(canvas, {100, 20, 30, 16}, {"", false, false, kit::Colour{255, 0, 0}});
    OA_CHECK(near(surface, 112, 27, {255, 0, 0}));
    OA_CHECK(kit::mini_filter_width(nullptr, "ab") == 12 + 2 * kit::compact_metrics.chip_padding);
    OA_CHECK(
        kit::mini_filter_width(nullptr, "ab", true) ==
        kit::mini_filter_width(nullptr, "ab") + kit::mini_filter_swatch_room
    );

    // A selected field: the accent's edge and its tint over the words; the well past them.
    kit::draw_mini_field(canvas, {0, 40, 60, 16}, "4040", true, true);
    OA_CHECK(near(surface, 30, 40, kit::colour::accent));
    OA_CHECK(near(surface, 55, 48, kit::colour::well));
    const std::array<uint8_t, 3> under_text = pixel(surface, 5, 45);
    const kit::Colour tinted_well = kit::mixed(kit::colour::accent, kit::colour::well, 64);
    const kit::Colour tinted_text = kit::mixed(kit::colour::accent, kit::colour::text, 64);
    OA_CHECK(under_text[1] + 1 >= tinted_well.g || under_text[1] + 1 >= tinted_text.g);
    OA_CHECK(under_text[1] != kit::colour::well.g);
    // A focused field: the accent's edge.
    kit::draw_mini_field(canvas, {70, 40, 60, 16}, "", true, false);
    OA_CHECK(near(surface, 100, 40, kit::colour::accent));
    kit::draw_mini_field(canvas, {140, 40, 50, 16}, "", false, false);
    OA_CHECK(near(surface, 160, 40, kit::colour::control_border));

    // A switch that is on: the accent's track, the dark knob at its right.
    kit::draw_mini_switch(canvas, {0, 60, 80, 16}, "on", true, false);
    const kit::Rect track = kit::mini_switch_track({0, 60, 80, 16});
    OA_CHECK(same_rect(track, {0, 62, kit::mini_switch_width, kit::mini_switch_height}));
    OA_CHECK(kit::mini_switch_width == 12 * 42 / 24);
    OA_CHECK(near(surface, 4, 68, kit::colour::accent));
    OA_CHECK(near(surface, 15, 68, kit::colour::on_accent));
    kit::draw_mini_switch(canvas, {100, 60, 80, 16}, "off", false, false);
    OA_CHECK(near(surface, 104, 68, kit::colour::text_secondary));

    // The thumb at the top for the first rows, at the bottom for the last, on its well.
    renderer::Surface list = black(20, 100);
    const kit::Canvas list_canvas = canvas_on(list);
    kit::draw_mini_scroll(list_canvas, {0, 0, 20, 100}, 0, 10, 40);
    OA_CHECK(near(list, 17, 5, kit::colour::control_hover));
    OA_CHECK(near(list, 17, 60, kit::colour::well));
    OA_CHECK(untouched(list, 10, 5));
    renderer::Surface last = black(20, 100);
    kit::draw_mini_scroll(canvas_on(last), {0, 0, 20, 100}, 30, 10, 40);
    OA_CHECK(near(last, 17, 90, kit::colour::control_hover));
    OA_CHECK(near(last, 17, 5, kit::colour::well));
    renderer::Surface whole = black(20, 100);
    kit::draw_mini_scroll(canvas_on(whole), {0, 0, 20, 100}, 0, 40, 40);
    OA_CHECK(untouched(whole, 17, 5));
}

void texts_fit_and_tips_wrap() {
    OA_CHECK(kit::mini_capitals("Orders given (2) \xC3\xA9") == "ORDERS GIVEN (2) \xC3\xA9");
    renderer::Surface surface = black(10, 10);
    const kit::Canvas canvas = canvas_on(surface);
    const std::string whole = "build #1 ARMCOM: ARMSOLAR @ 2080, 2144";
    OA_CHECK(kit::mini_fit(canvas, whole, 10000) == whole);
    const std::string cut = kit::mini_fit(canvas, whole, 60);
    OA_CHECK(cut.size() < whole.size() && cut.ends_with(kit::ellipsis));
    OA_CHECK(kit::measure_text(canvas, kit::FontRole::small, cut) <= 60);
    // Tracking counts a point after each character but the last.
    const int32_t plain = kit::measure_text(canvas, kit::FontRole::small, "ABCD");
    OA_CHECK(kit::mini_fit(canvas, "ABCD", plain + 3, 1) == "ABCD");
    OA_CHECK(kit::mini_fit(canvas, "ABCD", plain + 2, 1) != "ABCD");
    // In the regular font, as a title is measured.
    const int32_t regular = kit::measure_text(canvas, kit::FontRole::regular, "ABCD");
    OA_CHECK(kit::mini_fit(canvas, "ABCD", regular, 0, kit::FontRole::regular) == "ABCD");

    // A tip wraps at its widest line, keeps its new lines, and stops at its most lines.
    const kit::Measure six = [](std::string_view text) {
        return static_cast<int32_t>(text.size()) * 6;
    };
    std::vector<std::string> lines = kit::mini_tip_lines(six, "first line\nsecond");
    OA_CHECK(lines.size() == 2 && lines[0] == "first line" && lines[1] == "second");
    std::string long_words;
    for (int word = 0; word < 400; ++word)
        long_words += "word ";
    lines = kit::mini_tip_lines(six, long_words);
    OA_CHECK(lines.size() == kit::mini_tip_most_lines);
    for (const std::string& line : lines)
        OA_CHECK(six(line) <= kit::mini_tip_most_width);
    OA_CHECK(lines.back().ends_with(kit::ellipsis));
    OA_CHECK(kit::mini_tip_lines(six, "").empty());

    // A tip lies below and right of the pointer, flips at the room's edges and stays in it.
    const kit::Rect room{0, 0, 400, 300};
    const kit::Point size = kit::mini_tip_size(six, std::vector<std::string>{"abcd", "ab"}, 12);
    const int32_t padding = kit::compact_metrics.hover_card_padding;
    OA_CHECK(size.x == 24 + 2 * padding + 1 && size.y == 24 + 2 * padding);
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {100, 100}, {50, 30}), {110, 110, 50, 30}));
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {380, 290}, {50, 30}), {320, 250, 50, 30}));
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {5, 5}, {500, 30}), {0, 15, 500, 30}));
    // In the hover card's colours: the bars' surface inside the strong edge.
    renderer::Surface tip = black(80, 40);
    const std::vector<std::string> words{"ab"};
    kit::draw_mini_tip(canvas_on(tip), {2, 2, 40, 24}, words, 12);
    OA_CHECK(near(tip, 30, 14, kit::colour::band));
    OA_CHECK(near(tip, 20, 2, kit::colour::strong_edge));
}

} // namespace

int main() {
    a_window_lays_its_parts_out();
    a_window_is_drawn();
    a_section_header_points_its_caret();
    buttons_filters_fields_switches_and_the_scroll_bar();
    texts_fit_and_tips_wrap();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mini windows: their parts, a collapsed window's strip, the title bar's
// glyphs, a section header's caret, a button, a field, the scroll thumb and
// a hover tip, drawn on a black picture in a synthetic font.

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
    // From the right: the close button, then the collapse button.
    OA_CHECK(same_rect(parts.close, {199, 21, 9, 9}));
    OA_CHECK(same_rect(parts.collapse, {188, 21, 9, 9}));
    OA_CHECK(same_rect(parts.grip, {11, 20, kit::mini_grip_width, kit::mini_title_height}));
    OA_CHECK(parts.title.x == 19 && parts.title.x + parts.title.width == 186);
    // The body inside the edge under the title bar, over the foot.
    OA_CHECK(same_rect(parts.body, {11, 32, 198, 80}));
    OA_CHECK(same_rect(parts.foot, {11, 112, 198, kit::mini_foot_height}));
    OA_CHECK(same_rect(parts.resize, {202, 112, kit::mini_foot_height, kit::mini_foot_height}));

    // Collapsed: the title bar alone, its buttons where they were.
    parts = kit::mini_window_parts(frame, every, true);
    OA_CHECK(same_rect(parts.frame, {10, 20, 200, kit::mini_title_height}));
    OA_CHECK(parts.body.width == 0 && parts.foot.width == 0 && parts.resize.width == 0);
    OA_CHECK(same_rect(parts.collapse, {188, 21, 9, 9}));

    // A docked window: no grip, no close, no foot; its title starts inset.
    const kit::MiniWindowSpec docked{};
    parts = kit::mini_window_parts(frame, docked, false);
    OA_CHECK(parts.grip.width == 0 && parts.close.width == 0 && parts.foot.width == 0);
    OA_CHECK(same_rect(parts.collapse, {199, 21, 9, 9}));
    OA_CHECK(parts.title.x == 12 && parts.title.x + parts.title.width == 197);
    OA_CHECK(same_rect(parts.body, {11, 32, 198, 87}));

    // A strip lower than a title bar keeps its own height; nothing for no room.
    parts = kit::mini_window_parts({0, 0, 50, 6}, docked, false);
    OA_CHECK(parts.title_bar.height == 6 && parts.body.height == 0);
    parts = kit::mini_window_parts({0, 0, 0, 30}, docked, false);
    OA_CHECK(parts.title_bar.width == 0 && parts.collapse.width == 0);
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
    // The face over black, at its opacity.
    const kit::Colour face =
        kit::mixed(kit::mini_colour::face, {0, 0, 0}, kit::mini_colour::face_opacity);
    OA_CHECK(near(surface, 100, 70, face));
    // The edge along the top, its corner cut, the rule under the title bar.
    OA_CHECK(near(surface, 60, 20, kit::mini_colour::edge));
    OA_CHECK(near(surface, 10, 20, {0, 0, 0}));
    OA_CHECK(near(surface, 11, 21, kit::mini_colour::edge));
    OA_CHECK(near(surface, 60, 31, kit::mini_colour::edge));
    // The title bar's strip beside the words.
    OA_CHECK(near(surface, 150, 22, kit::mini_colour::strip));
    // The minus of the collapse button, and the cross of the close button.
    OA_CHECK(near(surface, 190, 25, kit::mini_colour::muted));
    OA_CHECK(near(surface, 192, 23, kit::mini_colour::strip));
    OA_CHECK(near(surface, 201, 23, kit::mini_colour::muted));
    OA_CHECK(near(surface, 205, 23, kit::mini_colour::muted));
    OA_CHECK(near(surface, 203, 25, kit::mini_colour::muted));
    // The grip's dots.
    OA_CHECK(near(surface, 13, 23, kit::mini_colour::muted));
    OA_CHECK(near(surface, 15, 27, kit::mini_colour::muted));
    OA_CHECK(near(surface, 14, 23, kit::mini_colour::strip));
    // A floating window's shadow darkens what lies below it.
    renderer::Surface grey = black(240, 140);
    std::fill(grey.rgb.begin(), grey.rgb.end(), uint8_t{100});
    kit::draw_mini_window(canvas_on(grey), parts, look);
    const std::array<uint8_t, 3> shaded = pixel(grey, 100, 121);
    OA_CHECK(shaded[0] < 100 && shaded[0] > 0);
    OA_CHECK(pixel(grey, 100, 125)[0] == 100);

    // Collapsed, the button shows a plus and nothing is drawn under the strip.
    renderer::Surface strip = black(240, 140);
    const kit::Canvas strip_canvas = canvas_on(strip);
    look.collapsed = true;
    look.floating = false;
    kit::draw_mini_window(
        strip_canvas,
        kit::mini_window_parts({10, 20, 200, 100}, {true, true, true, true}, true),
        look
    );
    OA_CHECK(near(strip, 192, 23, kit::mini_colour::muted));
    OA_CHECK(near(strip, 190, 25, kit::mini_colour::muted));
    OA_CHECK(near(strip, 100, 40, {0, 0, 0}));
    OA_CHECK(near(strip, 60, 31, kit::mini_colour::edge));
}

void a_section_header_points_its_caret() {
    renderer::Surface surface = black(120, 40);
    const kit::Canvas canvas = canvas_on(surface);
    kit::MiniSectionLook look;
    look.title = "weapons";
    look.count = "3";
    kit::draw_mini_section(canvas, {0, 0, 100, kit::mini_section_height}, look);
    // Open: a caret pointing down, its widest row on top.
    OA_CHECK(near(surface, 3, 4, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 7, 4, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 5, 6, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 50, 0, kit::mini_colour::edge));
    kit::draw_mini_section(
        canvas, {0, 20, 100, kit::mini_section_height}, {"weapons", "3", true, false}
    );
    // Collapsed: pointing right, its tallest column at the left.
    OA_CHECK(near(surface, 4, 23, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 4, 27, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 6, 25, kit::mini_colour::accent_light));
    OA_CHECK(near(surface, 3, 24, kit::mini_colour::strip));

    renderer::Surface body = black(40, 20);
    kit::draw_mini_section_body(canvas_on(body), {0, 0, 40, 20});
    OA_CHECK(near(body, 20, 10, kit::mini_colour::well));
    OA_CHECK(near(body, 0, 10, kit::mini_colour::edge));
    OA_CHECK(near(body, 20, 19, kit::mini_colour::edge));
    OA_CHECK(near(body, 20, 0, kit::mini_colour::well));
}

void buttons_fields_and_the_scroll_thumb() {
    renderer::Surface surface = black(200, 80);
    const kit::Canvas canvas = canvas_on(surface);
    kit::draw_mini_button(canvas, {0, 0, 40, 11}, {"", false, true, true, std::nullopt});
    OA_CHECK(near(surface, 20, 5, kit::mini_colour::accent_tint));
    OA_CHECK(near(surface, 20, 0, kit::mini_colour::accent_edge));
    kit::draw_mini_button(
        canvas, {50, 0, 40, 11}, {"", false, false, true, kit::Colour{255, 0, 0}}
    );
    OA_CHECK(near(surface, 70, 5, kit::mini_colour::raised));
    OA_CHECK(near(surface, 70, 9, {255, 0, 0}));
    kit::draw_mini_button(canvas, {100, 0, 40, 11}, {"", false, false, false, std::nullopt});
    OA_CHECK(near(surface, 120, 5, {0, 0, 0}));
    OA_CHECK(near(surface, 120, 0, kit::mini_colour::edge));

    // A selected field's text lies on the accent's tint; a focused one is edged in the accent.
    kit::draw_mini_field(canvas, {0, 20, 60, 12}, "4040", true, true);
    OA_CHECK(near(surface, 30, 20, kit::mini_colour::accent));
    OA_CHECK(near(surface, 50, 26, kit::mini_colour::well));
    const std::array<uint8_t, 3> under_text = pixel(surface, 3, 23);
    OA_CHECK(
        under_text[0] == kit::mini_colour::accent_tint.r ||
        under_text[0] == kit::mini_colour::text.r
    );

    // The thumb at the top for the first rows, at the bottom for the last.
    renderer::Surface list = black(20, 100);
    const kit::Canvas list_canvas = canvas_on(list);
    kit::draw_mini_scroll(list_canvas, {0, 0, 20, 100}, 0, 10, 40);
    OA_CHECK(!untouched(list, 19, 1) && untouched(list, 19, 30));
    OA_CHECK(untouched(list, 17, 1));
    renderer::Surface last = black(20, 100);
    kit::draw_mini_scroll(canvas_on(last), {0, 0, 20, 100}, 30, 10, 40);
    OA_CHECK(untouched(last, 19, 1) && !untouched(last, 19, 98));
    renderer::Surface whole = black(20, 100);
    kit::draw_mini_scroll(canvas_on(whole), {0, 0, 20, 100}, 0, 40, 40);
    OA_CHECK(untouched(whole, 19, 1));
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
    OA_CHECK(size.x == 24 + 2 * kit::mini_inset + 2 && size.y == 24 + 2 * kit::mini_inset);
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {100, 100}, {50, 30}), {110, 110, 50, 30}));
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {380, 290}, {50, 30}), {320, 250, 50, 30}));
    OA_CHECK(same_rect(kit::mini_tip_rect(room, {5, 5}, {500, 30}), {0, 15, 500, 30}));
    renderer::Surface tip = black(80, 40);
    const std::vector<std::string> words{"ab"};
    kit::draw_mini_tip(canvas_on(tip), {2, 2, 40, 16}, words, 12);
    OA_CHECK(near(tip, 30, 10, kit::mini_colour::strip));
    OA_CHECK(near(tip, 20, 2, kit::mini_colour::muted));
}

} // namespace

int main() {
    a_window_lays_its_parts_out();
    a_window_is_drawn();
    a_section_header_points_its_caret();
    buttons_fields_and_the_scroll_thumb();
    texts_fit_and_tips_wrap();
    return oa::test::check_exit_status();
}

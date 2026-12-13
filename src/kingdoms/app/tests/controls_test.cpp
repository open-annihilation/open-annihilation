// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A caption is placed in its rectangle by its style, measured with the
// font's tracking and the pair each character forms with the next byte,
// cut at the rectangle's width, and drawn glyph by glyph without the
// glyphs' transparent pixels. A run draws exactly the frames it is given.

#include "run_frames.hpp"
#include "menu_controls.hpp"

#include "oa/test/check.hpp"

#include "oa/formats/fnt.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>
#include <optional>
#include <string_view>

namespace {

using oa::kingdoms::app::draw_caption;
using oa::kingdoms::present::surface::Frame;
namespace style = oa::kingdoms::app::caption_style;

/// The sample a glyph pixel of colour 1 is drawn as: white, bit 15 set.
constexpr uint16_t kInk = 0xffff;

/// A font whose glyphs 'a', ' ' and 'b' are 2 by 2 with their origin at the
/// top left, colour 1 is white, and lines are 2 rows apart. 'b' has its
/// transparency index, 7, at its top right.
oa::formats::fnt::Font tiny_font() {
    oa::formats::fnt::Font font;
    font.nominal_height = 2;
    font.glyphs['a'] = oa::formats::fnt::Glyph{2, 2, 0, 0, {1, 1, 1, 1}, {1, 1, 1, 1}};
    font.glyphs[' '] = oa::formats::fnt::Glyph{2, 2, 0, 0, {1, 1, 1, 1}, {1, 1, 1, 1}};
    font.glyphs['b'] = oa::formats::fnt::Glyph{2, 2, 0, 0, {1, 7, 1, 1}, {1, 1, 1, 1}};
    font.transparency_indices['b'] = 7;
    oa::formats::palette_sets::Palette colours{};
    colours[4] = 248;
    colours[5] = 248;
    colours[6] = 248;
    font.palette = colours;
    return font;
}

uint16_t at(const Frame& frame, int32_t x, int32_t y) {
    return frame.pixels()[y * frame.stride() + x];
}

/// The columns of row `y` that hold ink, as a bit mask of the first 16.
uint32_t inked(const Frame& frame, int32_t y) {
    uint32_t mask = 0;
    for (int32_t x = 0; x < frame.width() && x < 16; ++x)
        if (at(frame, x, y) == kInk)
            mask |= 1U << static_cast<uint32_t>(x);
    return mask;
}

bool blank(const Frame& frame) {
    for (int32_t i = 0; i < frame.pixel_count(); ++i)
        if (frame.pixels()[i] != 0)
            return false;
    return true;
}

void a_caption_is_placed_by_its_style() {
    const auto font = tiny_font();
    {
        // Centred: "aa" is 4 wide in 16, so it starts at 6; 2 rows in 8
        // start at row 3.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "aa", 0));
        OA_CHECK(inked(frame, 2) == 0);
        OA_CHECK(inked(frame, 3) == 0x3c0U);
        OA_CHECK(inked(frame, 4) == 0x3c0U);
        OA_CHECK(inked(frame, 5) == 0);
    }
    {
        // An odd remainder rounds toward the left and the top: "a" in 5 by
        // 5 starts at column 1, row 1.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 5, 5, "a", 0));
        OA_CHECK(inked(frame, 0) == 0);
        OA_CHECK(inked(frame, 1) == 0x6U);
        OA_CHECK(inked(frame, 2) == 0x6U);
        OA_CHECK(inked(frame, 3) == 0);
    }
    {
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 3, 1, 10, 6, "a", style::left | style::top));
        OA_CHECK(inked(frame, 1) == 0x18U);
        OA_CHECK(inked(frame, 2) == 0x18U);
        OA_CHECK(inked(frame, 0) == 0 && inked(frame, 3) == 0);
    }
    {
        // Right and bottom: the glyph ends at the rectangle's far edges.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 3, 1, 10, 6, "a", style::right | style::bottom));
        OA_CHECK(inked(frame, 5) == 0x1800U);
        OA_CHECK(inked(frame, 6) == 0x1800U);
        OA_CHECK(inked(frame, 4) == 0 && inked(frame, 7) == 0);
    }
}

void a_caption_is_cut_and_broken() {
    const auto font = tiny_font();
    {
        // Three glyphs in a width of 3: the first fills the line, so only it
        // is drawn, from the left edge.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 4, 0, 3, 8, "aaa", style::top));
        OA_CHECK(inked(frame, 0) == 0x30U);
    }
    {
        // A line feed starts the next line two rows down; a space advances
        // and is not drawn.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "a\n a", style::left | style::top));
        OA_CHECK(inked(frame, 0) == 0x3U);
        OA_CHECK(inked(frame, 2) == 0xcU);
        OA_CHECK(inked(frame, 3) == 0xcU);
    }
    {
        // Lines stop once the next would end below the rectangle.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 3, "a\na", style::left | style::top));
        OA_CHECK(inked(frame, 0) == 0x3U);
        OA_CHECK(inked(frame, 2) == 0);
    }
    {
        // A line that would start above the rectangle is not drawn.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 4, 16, 1, "a", style::left | style::bottom));
        OA_CHECK(blank(frame));
    }
    {
        // A zero byte ends the caption.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(
            frame, font, 0, 0, 16, 8, std::string_view("a\0a", 3), style::left | style::top
        ));
        OA_CHECK(inked(frame, 0) == 0x3U);
    }
}

void a_caption_takes_its_tracking_and_pairs() {
    auto font = tiny_font();
    font.glyphs['1'] = font.glyphs['a'];
    font.kerning.present = true;
    font.kerning.tracking = 1;
    font.kerning.numeral_tracking = 3;
    {
        // 'a' advances 3, '1' advances 5.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "a1a", style::left | style::top));
        OA_CHECK(inked(frame, 0) == (0x3U | 0x18U | 0x300U));
    }
    {
        // The pair a glyph forms with the end of the caption counts: 'a'
        // with the zero byte adds 5, so "a" is 8 wide and starts at 4.
        font.kerning.pairs[static_cast<uint16_t>('a' << 8)] = 5;
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "a", style::top));
        OA_CHECK(inked(frame, 0) == 0x30U);
    }
    {
        // A glyph's x origin moves it left of the pen and widens its step.
        auto shifted = tiny_font();
        shifted.glyphs['a']->origin_x = -1;
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, shifted, 2, 0, 14, 8, "aa", style::left | style::top));
        OA_CHECK(inked(frame, 0) == (0x18U | 0xc0U));
    }
}

void a_pair_inside_a_line_moves_the_next_glyph() {
    auto font = tiny_font();
    font.kerning.present = true;
    font.kerning.pairs[static_cast<uint16_t>(('a' << 8) | 'b')] = 3;
    {
        // 'a' advances its width and the pair it forms with 'b': 'b' starts
        // at 5.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "ab", style::left | style::top));
        OA_CHECK(inked(frame, 1) == (0x3U | 0x60U));
    }
    {
        // The same pair widens the line: "ab" is 7 wide, so in 16 it starts
        // at 4.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "ab", style::top));
        OA_CHECK(inked(frame, 1) == (0x30U | 0x600U));
    }
}

void a_digit_takes_numeral_tracking_up_to_nine() {
    auto font = tiny_font();
    font.glyphs['9'] = font.glyphs['a'];
    font.kerning.present = true;
    font.kerning.tracking = 1;
    font.kerning.numeral_tracking = 3;
    Frame frame(16, 8);
    OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "9a", style::left | style::top));
    OA_CHECK(inked(frame, 0) == (0x3U | 0x60U));
}

void a_byte_without_a_glyph_does_not_advance() {
    // 'c' has no glyph: it adds nothing, so the second 'a' starts at 2.
    Frame frame(16, 8);
    OA_CHECK(draw_caption(frame, tiny_font(), 0, 0, 16, 8, "aca", style::left | style::top));
    OA_CHECK(inked(frame, 0) == 0xfU);
}

void a_caption_fills_its_rectangle_exactly() {
    const auto font = tiny_font();
    {
        // A glyph that brings the line to the width exactly is not drawn.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 4, 8, "aa", style::left | style::top));
        OA_CHECK(inked(frame, 0) == 0x3U);
    }
    {
        // A second line that ends on the rectangle's bottom edge is drawn.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 4, "a\na", style::left | style::top));
        OA_CHECK(inked(frame, 2) == 0x3U);
        OA_CHECK(inked(frame, 3) == 0x3U);
    }
}

void a_glyph_leaves_its_transparent_pixels() {
    const auto font = tiny_font();
    Frame frame(16, 8);
    OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "b", style::left | style::top));
    OA_CHECK(at(frame, 0, 0) == kInk);
    OA_CHECK(at(frame, 1, 0) == 0);
    OA_CHECK(inked(frame, 1) == 0x3U);
}

void a_wrapped_caption_breaks_at_its_last_space() {
    const auto font = tiny_font();
    {
        // "aa aa" in a width of 7: the second "aa" would end at 8, so the
        // space becomes a line break; two lines stand 3 rows apart.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(
            frame, font, 0, 0, 7, 8, "aa aa", style::wrapped | style::left | style::top
        ));
        OA_CHECK(inked(frame, 0) == 0xfU);
        OA_CHECK(inked(frame, 1) == 0xfU);
        OA_CHECK(inked(frame, 2) == 0);
        OA_CHECK(inked(frame, 3) == 0xfU);
        OA_CHECK(inked(frame, 4) == 0xfU);
        OA_CHECK(inked(frame, 5) == 0);
    }
    {
        // Centred both ways: two lines of 3 rows in 8 start at row 1, each
        // line 4 wide in 7 at column 1.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 7, 8, "aa aa", style::wrapped));
        OA_CHECK(inked(frame, 0) == 0);
        OA_CHECK(inked(frame, 1) == 0x1eU);
        OA_CHECK(inked(frame, 2) == 0x1eU);
        OA_CHECK(inked(frame, 3) == 0);
        OA_CHECK(inked(frame, 4) == 0x1eU);
        OA_CHECK(inked(frame, 5) == 0x1eU);
        OA_CHECK(inked(frame, 6) == 0);
    }
    {
        // A caption that fits is one line, placed as without wrapping.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 16, 8, "aa", style::wrapped));
        OA_CHECK(inked(frame, 3) == 0x3c0U);
        OA_CHECK(inked(frame, 4) == 0x3c0U);
        OA_CHECK(inked(frame, 2) == 0 && inked(frame, 5) == 0);
    }
    {
        // Exactly the width does not fit: "aaa" is 6 wide in 6 and breaks.
        Frame frame(16, 8);
        OA_CHECK(
            draw_caption(frame, font, 0, 0, 6, 8, "a aa", style::wrapped | style::left | style::top)
        );
        OA_CHECK(inked(frame, 0) == 0x3U);
        OA_CHECK(inked(frame, 3) == 0xfU);
    }
    {
        // A line with no space to break at draws nothing.
        Frame frame(16, 8);
        OA_CHECK(draw_caption(frame, font, 0, 0, 5, 8, "aaaa", style::wrapped));
        OA_CHECK(blank(frame));
        // Nor does a width below 1.
        OA_CHECK(draw_caption(frame, font, 0, 0, 0, 8, "a", style::wrapped));
        OA_CHECK(blank(frame));
    }
}

// The program's own line breaking, recorded: each case's glyph widths and
// extra steps for 'a', the space, 'b' and the line feed, the width, the
// result and the bytes it rewrote.
// Reference cases, generated: set vgkxhqkqjh, 12 cases. Do not edit by hand.
enum WrapCaptionBuffer : int8_t { wrap_caption_handler, wrap_caption_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WrapCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WrapCaptionCase {
    const char* name{};
    WrapCaptionRef font_handler{};
    int32_t width{};
    WrapCaptionRef caption{};
    int32_t slot{};
    uint32_t handler_loaded{};
    uint32_t handler_first{};
    uint32_t handler_kerning{};
    int32_t handler_width_a{};
    int32_t handler_extra_a{};
    int32_t handler_width_space{};
    int32_t handler_extra_space{};
    int32_t handler_width_b{};
    int32_t handler_extra_b{};
    int32_t handler_width_feed{};
    int32_t handler_extra_feed{};
    int32_t result{};
    /// Index into wrap_caption_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WrapCaptionCase wrap_caption_cases[] = {
    {"fits on one line",
     {wrap_caption_handler, 0},
     16,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     1,
     0,
     0},
    {"breaks at the last space that fits",
     {wrap_caption_handler, 0},
     7,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     2,
     0,
     1},
    {"exactly the width does not fit",
     {wrap_caption_handler, 0},
     6,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     2,
     1,
     1},
    {"no space to break at",
     {wrap_caption_handler, 0},
     5,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     0,
     2,
     0},
    {"a line feed ends a line",
     {wrap_caption_handler, 0},
     16,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     2,
     2,
     0},
    {"width below 1",
     {wrap_caption_handler, 0},
     0,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     0,
     2,
     0},
    {"empty text",
     {wrap_caption_handler, 0},
     16,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     1,
     2,
     0},
    {"three lines",
     {wrap_caption_handler, 0},
     5,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     3,
     2,
     2},
    {"space at the start",
     {wrap_caption_handler, 0},
     3,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     0,
     4,
     0},
    {"extra counts",
     {wrap_caption_handler, 0},
     8,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     0,
     4,
     0},
    {"empty text at width 1",
     {wrap_caption_handler, 0},
     1,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     1,
     4,
     0},
    {"one narrow line at width 3",
     {wrap_caption_handler, 0},
     3,
     {wrap_caption_text, 0},
     0,
     1u,
     0u,
     0u,
     2,
     0,
     2,
     0,
     2,
     1,
     0,
     0,
     1,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WrapCaptionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WrapCaptionChange wrap_caption_changes[] = {
    {wrap_caption_text, 2, 0x0a},
    {wrap_caption_text, 1, 0x0a},
    {wrap_caption_text, 1, 0x0a},
    {wrap_caption_text, 3, 0x0a},
};
// End of reference cases vgkxhqkqjh.

/// The caption each recorded case broke, by its name.
struct WrapCaptionText {
    std::string_view name;
    std::string_view text;
};

constexpr WrapCaptionText kWrapCaptionTexts[] = {
    {"fits on one line", "aa"},
    {"breaks at the last space that fits", "aa aa"},
    {"exactly the width does not fit", "a aa"},
    {"no space to break at", "aaaa"},
    {"a line feed ends a line", "a\na"},
    {"width below 1", "a"},
    {"empty text", ""},
    {"three lines", "a a a"},
    {"space at the start", "  aaa"},
    {"extra counts", "bb bb"},
    {"empty text at width 1", ""},
    {"one narrow line at width 3", "a"},
};

void a_caption_breaks_as_the_game_breaks_it() {
    using oa::kingdoms::app::wrap_caption;
    OA_CHECK(std::size(kWrapCaptionTexts) == std::size(wrap_caption_cases));
    for (const WrapCaptionCase& recorded : wrap_caption_cases) {
        const auto named = std::find_if(
            std::begin(kWrapCaptionTexts),
            std::end(kWrapCaptionTexts),
            [&](const WrapCaptionText& each) { return each.name == recorded.name; }
        );
        OA_CHECK(named != std::end(kWrapCaptionTexts));
        if (named == std::end(kWrapCaptionTexts))
            continue;
        oa::formats::fnt::Font font;
        font.nominal_height = 1;
        // The extra step is the size of the x origin when there is no
        // tracking.
        const auto glyph = [](int32_t width, int32_t extra) {
            const auto columns = static_cast<std::size_t>(width);
            return oa::formats::fnt::Glyph{
                static_cast<uint16_t>(width),
                1,
                static_cast<int16_t>(-extra),
                0,
                std::vector<uint8_t>(columns, 0),
                std::vector<uint8_t>(columns, 0)
            };
        };
        font.glyphs['a'] = glyph(recorded.handler_width_a, recorded.handler_extra_a);
        font.glyphs[' '] = glyph(recorded.handler_width_space, recorded.handler_extra_space);
        font.glyphs['b'] = glyph(recorded.handler_width_b, recorded.handler_extra_b);
        font.glyphs['\n'] = glyph(recorded.handler_width_feed, recorded.handler_extra_feed);
        OA_CHECK(recorded.handler_kerning == 0 && recorded.handler_first == 0);
        std::string text(named->text);
        std::string expected = text;
        for (uint32_t index = recorded.first_change;
             index < recorded.first_change + recorded.change_count;
             ++index) {
            const WrapCaptionChange& change = wrap_caption_changes[index];
            OA_CHECK(change.buffer == wrap_caption_text);
            if (change.offset < expected.size())
                expected[change.offset] = static_cast<char>(change.value);
        }
        OA_CHECK(wrap_caption(text, recorded.width, font) == recorded.result);
        OA_CHECK(text == expected);
    }
}

void a_caption_is_drawn_from_its_first_767_bytes() {
    const auto font = tiny_font();
    for (const std::size_t offset : {std::size_t{766}, std::size_t{767}}) {
        // Spaces advance 2 and draw nothing; the 'a' after them lands at
        // column 2 * offset.
        std::string text(offset, ' ');
        text += 'a';
        Frame frame(1600, 4);
        OA_CHECK(draw_caption(frame, font, 0, 0, 1600, 4, text, style::left | style::top));
        const int32_t column = static_cast<int32_t>(2 * offset);
        const bool drawn = at(frame, column, 0) == kInk;
        OA_CHECK(drawn == (offset < 767));
    }
}

void a_caption_it_cannot_draw_is_refused() {
    Frame frame(16, 8);
    auto pale = tiny_font();
    pale.palette.reset();
    OA_CHECK(!draw_caption(frame, pale, 0, 0, 16, 8, "a", 0));
    OA_CHECK(blank(frame));
    OA_CHECK(draw_caption(frame, tiny_font(), 0, 0, 16, 8, "", 0));
    OA_CHECK(blank(frame));
}

void a_run_draws_the_frames_it_is_given() {
    using oa::kingdoms::app::another_frame;
    const std::optional<std::size_t> none;
    for (const bool window : {false, true}) {
        OA_CHECK(another_frame(3, 0, window));
        OA_CHECK(another_frame(3, 2, window));
        OA_CHECK(!another_frame(3, 3, window));
        OA_CHECK(!another_frame(3, 4, window));
        OA_CHECK(another_frame(1, 0, window));
        OA_CHECK(!another_frame(1, 1, window));
    }
    // Without a limit, a run with no window draws one frame; a window's
    // events decide.
    OA_CHECK(another_frame(none, 0, false));
    OA_CHECK(!another_frame(none, 1, false));
    OA_CHECK(another_frame(none, 0, true));
    OA_CHECK(another_frame(none, 5, true));
}

void names_are_compared_ignoring_case() {
    using oa::kingdoms::app::same_name;
    OA_CHECK(same_name("PlayStory", "playstory"));
    OA_CHECK(same_name("", ""));
    OA_CHECK(same_name("AZ", "az"));
    OA_CHECK(!same_name("Z", "["));
    OA_CHECK(!same_name("PlayStory", "PlayStor"));
    OA_CHECK(!same_name("Exit", "Exiz"));
    OA_CHECK(!same_name("[", "{"));
}

} // namespace

int main() {
    a_caption_is_placed_by_its_style();
    a_caption_is_cut_and_broken();
    a_caption_takes_its_tracking_and_pairs();
    a_pair_inside_a_line_moves_the_next_glyph();
    a_digit_takes_numeral_tracking_up_to_nine();
    a_byte_without_a_glyph_does_not_advance();
    a_caption_fills_its_rectangle_exactly();
    a_glyph_leaves_its_transparent_pixels();
    a_wrapped_caption_breaks_at_its_last_space();
    a_caption_breaks_as_the_game_breaks_it();
    a_caption_is_drawn_from_its_first_767_bytes();
    a_caption_it_cannot_draw_is_refused();
    a_run_draws_the_frames_it_is_given();
    names_are_compared_ignoring_case();
    return oa::test::check_exit_status();
}

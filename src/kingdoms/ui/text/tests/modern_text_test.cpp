// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which texts the modern fonts draw, that a caption stays whole in its box, and where the
// characters and the caret of a typed text stand.
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/text/modern_text.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace drawing = oa::present::drawing;
namespace fonts = oa::kingdoms::ui::text::fonts;
namespace modern = oa::kingdoms::ui::text::modern;
namespace text_font = oa::platform::text_font;

constexpr modern::Font menu_font{2, 12, 16, true};
constexpr std::string_view victory = "Победа";
constexpr std::string_view long_words = "Победа золотого королевства";

/// The marks one drawn line leaves on the screen.
struct Ink {
    int32_t slot{};
    int32_t left{};
    int32_t right{};
    int32_t top{};
    int32_t bottom{};
};

/// The fonts, and what was drawn with them.
struct Screen {
    std::unique_ptr<text_font::FontStack> fonts{};
    std::vector<Ink> lines{};
    modern::Language language{};
    modern::Hooks hooks{};

    explicit Screen(const char* folder) : fonts(text_font::FontStack::open(folder)) {
        hooks.context = this;
        hooks.fonts = [](void* context) { return static_cast<Screen*>(context)->fonts.get(); };
        hooks.paint = [](void* context,
                         int32_t slot,
                         int32_t x,
                         int32_t baseline,
                         const text_font::Coverage& line) {
            Ink ink{slot, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN};
            for (int32_t row = 0; row < line.height; ++row) {
                for (int32_t column = 0; column < line.width; ++column) {
                    if (line.alpha[static_cast<std::size_t>(row * line.width + column)] < 128)
                        continue;
                    ink.left = std::min(ink.left, x - line.origin + column);
                    ink.right = std::max(ink.right, x - line.origin + column);
                    ink.top = std::min(ink.top, baseline - line.baseline + row);
                    ink.bottom = std::max(ink.bottom, baseline - line.baseline + row);
                }
            }
            static_cast<Screen*>(context)->lines.push_back(ink);
        };
    }

    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;
};

/// Prepares a text, and checks which fonts draw it and what they are given.
void expect_prepared(
    const modern::Hooks* hooks, std::string text, bool drawn, std::string_view expected
) {
    OA_CHECK(modern::prepare(hooks, text) == drawn);
    if (text != expected)
        std::fprintf(stderr, "prepared \"%s\"\n", text.c_str());
    OA_CHECK(text == expected);
}

void test_which_fonts_draw(Screen& screen) {
    const auto* hooks = &screen.hooks;
    // What the installed fonts hold stays theirs, in the code page.
    expect_prepared(hooks, "Mana 12", false, "Mana 12");
    expect_prepared(hooks, "Caf\xE9", false, "Caf\xE9");
    expect_prepared(hooks, "Caf\xC3\xA9", false, "Caf\xE9");
    expect_prepared(nullptr, std::string(victory), false, victory);
    // A player's name in another script is drawn while any language is shown.
    expect_prepared(hooks, std::string(victory), true, victory);
    expect_prepared(hooks, "Caf\xE9 Победа", true, "Caf\xC3\xA9 Победа");

    screen.language.whole = true;
    screen.hooks.language = &screen.language;
    expect_prepared(hooks, "Mana", true, "Mana");
    expect_prepared(hooks, "12/50 +3", false, "12/50 +3");
    screen.hooks.language = nullptr;

    // Without fonts each character the installed ones lack is one question mark.
    auto kept = std::move(screen.fonts);
    expect_prepared(hooks, std::string(victory), false, "??????");
    screen.fonts = std::move(kept);
}

/// A fixed buffer can end inside a character; the part is not drawn.
void test_cut_character(const Screen& screen) {
    const std::string text(victory);
    expect_prepared(&screen.hooks, text.substr(0, text.size() - 1), true, "Побед");
    expect_prepared(&screen.hooks, text.substr(0, 3) + " 12", true, "П 12");
    expect_prepared(&screen.hooks, "日本\xE8\xAA", true, "日本");
}

/// What is left of a cut character goes with the one before it, in either kind of font.
void test_places_in_a_cut_text(const Screen& screen) {
    alignas(fonts::FontHandlerWords) oa::kingdoms::KingdomsFontHandler handler{};
    fonts::FontHostStore store{};
    store.modern = &screen.hooks;
    auto& slot = fonts::font_words(handler).slots[0];
    slot.references = 1;
    slot.line_height = menu_font.line_height;
    slot.extra_spacing = menu_font.spacing;
    for (auto& glyph : slot.glyphs)
        glyph.width = 5;

    struct Case {
        std::string_view text;
        std::vector<std::size_t> bytes;
    };

    // The cut character ends the text, or other letters follow it.
    const std::vector<Case> cases{
        {"\xD0\x9F\xD0\xBE\xD0", {2, 3}},
        {"\xE6\x97\xA5\xE8\xAA z", {5, 1, 1}},
        {"\xC3\xA9\xC3 z", {3, 1, 1}},
    };
    for (const Case& c : cases) {
        const auto ends = fonts::character_ends(handler, store, 0, c.text);
        OA_CHECK(ends.size() == c.bytes.size());
        std::size_t at = 0;
        int32_t pen = 0;
        for (std::size_t i = 0; i < std::min(ends.size(), c.bytes.size()); ++i) {
            OA_CHECK(ends[i].offset == at && ends[i].bytes == c.bytes[i] && ends[i].end > pen);
            at += ends[i].bytes;
            pen = ends[i].end;
        }
        OA_CHECK(at == c.text.size());
        const auto caret = fonts::caret_place(handler, store, 400, c.text, c.text.size(), 0);
        OA_CHECK(caret.row == 0 && caret.column > 0);
        OA_CHECK(fonts::caret_place(handler, store, 400, c.text, 0, 0).column == 0);
    }
}

/// Draws a caption in a box and checks that every line's marks are in it.
std::size_t
expect_inside(Screen& screen, int32_t width, int32_t height, std::string_view text, bool wrap) {
    constexpr int32_t left = 40;
    constexpr int32_t top = 30;
    screen.lines.clear();
    modern::draw_box(
        screen.hooks,
        menu_font,
        left,
        top,
        width,
        height,
        text,
        {drawing::SpanAlign::centre, drawing::SpanAlign::centre, wrap}
    );
    OA_CHECK(!screen.lines.empty());
    int32_t bottom = INT32_MIN;
    for (const Ink& ink : screen.lines) {
        OA_CHECK(ink.slot == menu_font.slot);
        OA_CHECK(ink.left >= left - 1 && ink.right <= left + width);
        OA_CHECK(ink.top >= top - 1 && ink.bottom <= top + height);
        OA_CHECK(ink.top > bottom);
        bottom = ink.bottom;
    }
    return screen.lines.size();
}

void test_captions_stay_in_their_boxes(Screen& screen) {
    OA_CHECK(expect_inside(screen, 200, 20, victory, false) == 1);
    const auto nominal = modern::width(screen.hooks, menu_font, long_words);
    OA_CHECK(nominal > 180);
    // Smaller letters, then more rows, then an ellipsis.
    OA_CHECK(expect_inside(screen, nominal * 4 / 5, 18, long_words, false) == 1);
    OA_CHECK(expect_inside(screen, 100, 60, long_words, false) > 1);
    OA_CHECK(expect_inside(screen, 60, 14, long_words, false) == 1);
    OA_CHECK(expect_inside(screen, 120, 60, long_words, true) > 1);
}

void test_rows_keep_every_word(const Screen& screen) {
    constexpr int32_t room = 90;
    const auto rows = modern::rows(screen.hooks, menu_font, room, long_words);
    OA_CHECK(rows.size() > 1);
    std::string joined;
    for (const auto& row : rows) {
        const auto line = long_words.substr(row.offset, row.bytes);
        OA_CHECK(modern::width(screen.hooks, menu_font, line) < room);
        joined += joined.empty() ? "" : " ";
        joined += line;
    }
    OA_CHECK(joined == long_words);
    OA_CHECK(modern::row_spacing(menu_font) >= menu_font.spacing);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: oa-kingdoms-ui-text-modern-test FONTS\n");
        return 2;
    }
    Screen screen(argv[1]);
    OA_CHECK(screen.fonts != nullptr);
    if (screen.fonts == nullptr)
        return oa::test::check_exit_status();
    test_which_fonts_draw(screen);
    test_cut_character(screen);
    test_places_in_a_cut_text(screen);
    test_captions_stay_in_their_boxes(screen);
    test_rows_keep_every_word(screen);
    return oa::test::check_exit_status();
}

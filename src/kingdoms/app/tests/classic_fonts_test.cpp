// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game's two fonts in the interface's Classic look: a word
// stands in the middle of its box, the package count on the main menu's
// Library button is whole inside its badge, and mixed lines give punctuation from
// the bundled font its own space.
//
// The command line names the catalogue file.

#include "classic_fonts.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/present/game_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/classic_catalogue.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace kit = oa::ui::kit;

constexpr int32_t button_side = 48;
constexpr std::size_t colour_bytes = 3;

bool pixel_is(const kit::artless::Surface& surface, int32_t x, int32_t y, const kit::Colour& ink) {
    const oa::ui::paint::Rgba colour = ink.in(kit::olive_tones);
    const std::size_t at =
        (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * colour_bytes;
    return surface.rgb[at] == colour.r && surface.rgb[at + 1] == colour.g &&
           surface.rgb[at + 2] == colour.b;
}

/// Checks that a capital leaves as much of its box free above it as below.
void a_capital_stands_in_the_middle(const kit::Fonts& fonts, kit::FontRole role, const char* name) {
    constexpr int32_t width = 40;
    constexpr int32_t height = 31;
    kit::artless::Surface surface{
        width, height, std::vector<uint8_t>(colour_bytes * width * height)
    };
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}, &kit::olive_tones};
    kit::box_text(canvas, role, "H", {0, 0, width, height}, kit::Align::centre, kit::colour::text);
    int32_t first = height;
    int32_t last = -1;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x)
            if (!pixel_is(surface, x, y, {0, 0, 0})) {
                first = std::min(first, y);
                last = std::max(last, y);
            }
    OA_CHECK(last >= first);
    const int32_t below = height - 1 - last;
    if (std::abs(first - below) > 1) {
        std::fprintf(stderr, "%s font: %d rows above H, %d below\n", name, first, below);
        OA_CHECK(false);
    }
}

/// In the Library's German no-results message the game draws the S of
/// „See“. The opening quote takes its advance from the bundled face.
void the_letter_clears_the_quote(const kit::Fonts& fonts) {
    namespace paint = oa::ui::paint;
    namespace text = oa::platform::text_font;
    OA_CHECK(!oa::present::modern_text_advance("„", oa::present::TextFace::message, 1, 100));
    auto modern = text::FontStack::open(text::bundled_font_directory());
    OA_CHECK(modern != nullptr);
    if (!modern)
        return;
    for (const auto role : {kit::FontRole::regular, kit::FontRole::small}) {
        const bool small = role == kit::FontRole::small;
        const auto& face = small ? fonts.small : fonts.regular;
        const auto& letter = face.font.glyphs['S'];
        OA_CHECK(letter.has_value());
        if (!letter)
            continue;
        const int32_t pixels = paint::text_width(*modern, "„", small ? 15 : 18, !small);
        OA_CHECK(pixels > 0);
        const int32_t quote = (pixels * 2 + 2) / 3;
        const int32_t width = quote + letter->width;
        constexpr kit::Rect box{4, 4, 48, 24};
        const auto draw = [&](std::string_view line, kit::Align align, int32_t tracking) {
            auto image = paint::make_canvas(84, 48);
            paint::Painter painter(image);
            kit::Canvas canvas{.tones = &kit::olive_tones};
            canvas.fonts = &fonts;
            canvas.smooth.painter = &painter;
            canvas.smooth.fonts = modern.get();
            canvas.smooth.scale_percent = 150;
            OA_CHECK(kit::measure_text(canvas, role, "„S") == width);
            OA_CHECK(
                kit::measure_text(
                    canvas, small ? kit::TextLevel::small : kit::TextLevel::label, "„S"
                ) == width
            );
            kit::box_text(canvas, role, line, box, align, kit::colour::text, tracking);
            return image;
        };
        const auto isolated = draw("S", kit::Align::right, 0);
        for (const int32_t gap : {0, 2}) {
            const auto line = draw("„S", kit::Align::right, gap);
            const int32_t start = box.x + box.width - width - gap;
            const int32_t after = (start * 3 + 1) / 2 + pixels;
            int32_t punctuation = 0;
            int32_t letters = 0;
            bool matches = true;
            for (int y = 0; y < line.height; ++y)
                for (int x = 0; x < line.width; ++x) {
                    const auto actual = paint::pixel_at(line, x, y);
                    if (x < after)
                        punctuation += actual.a != 0;
                    else {
                        matches = matches && actual == paint::pixel_at(isolated, x, y);
                        letters += actual.a != 0;
                    }
                }
            OA_CHECK(punctuation > 0);
            OA_CHECK(letters > 0);
            OA_CHECK(matches);
        }
    }
}

/// Checks that a count is drawn inside its badge and leaves the outline whole.
void a_count_is_whole(const kit::Fonts& fonts, std::size_t count) {
    kit::artless::Surface surface{
        button_side, button_side, std::vector<uint8_t>(colour_bytes * button_side * button_side)
    };
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}, &kit::olive_tones};
    kit::OaButtonMark mark;
    mark.corner = kit::OaButtonCorner::count;
    mark.count = count;
    kit::draw_oa_button(canvas, button_side, kit::OaButtonState::idle, mark);
    const std::string text = kit::oa_button_count_text(count);
    const kit::Rect badge =
        kit::oa_button_badge(button_side, kit::measure_text(canvas, kit::FontRole::small, text));
    int covered = 0;
    int ink = 0;
    for (int32_t y = badge.y; y < badge.y + badge.height; ++y)
        for (int32_t x = badge.x; x < badge.x + badge.width; ++x) {
            const bool outline = y == badge.y || y == badge.y + badge.height - 1 || x == badge.x ||
                                 x == badge.x + badge.width - 1;
            if (outline)
                covered += pixel_is(surface, x, y, kit::colour::control_border) ? 0 : 1;
            else
                ink += pixel_is(surface, x, y, kit::colour::text) ? 1 : 0;
        }
    if (covered != 0 || ink == 0) {
        std::fprintf(
            stderr,
            "count %s: %d outline pixels under its digits, %d of its pixels inside\n",
            text.c_str(),
            covered,
            ink
        );
        OA_CHECK(false);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("classic fonts: name the catalogue file\n", stderr);
        return 2;
    }
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("Kingdoms' Classic look fonts"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto fonts = oa::kingdoms::app::load_classic_fonts(store);
    OA_CHECK(fonts.has_value());
    if (fonts) {
        a_capital_stands_in_the_middle(*fonts, kit::FontRole::regular, "regular");
        a_capital_stands_in_the_middle(*fonts, kit::FontRole::small, "small");
        for (const int count : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 345, 1000})
            a_count_is_whole(*fonts, static_cast<std::size_t>(count));
        oa::test::check_classic_catalogue(*fonts, argv[1]);
        oa::test::check_classic_accent(*fonts);
        the_letter_clears_the_quote(*fonts);
    }
    return oa::test::check_exit_status();
}

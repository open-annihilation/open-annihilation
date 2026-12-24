// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game's two fonts in the interface's Classic look: a word
// stands in the middle of its box, the package count on the main menu's
// Library button is whole inside its badge, and every line of the shipped
// catalogue is drawn whole in the game's font.
//
// The command line names the catalogue file.

#include "classic_fonts.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/classic_catalogue.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

namespace kit = oa::ui::kit;

constexpr int32_t button_side = 48;
constexpr std::size_t colour_bytes = 3;

bool pixel_is(const kit::artless::Surface& surface, int32_t x, int32_t y, kit::Colour colour) {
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
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}};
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

/// Checks that a count is drawn inside its badge and leaves the outline whole.
void a_count_is_whole(const kit::Fonts& fonts, std::size_t count) {
    kit::artless::Surface surface{
        button_side, button_side, std::vector<uint8_t>(colour_bytes * button_side * button_side)
    };
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &fonts, {}};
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
    }
    return oa::test::check_exit_status();
}

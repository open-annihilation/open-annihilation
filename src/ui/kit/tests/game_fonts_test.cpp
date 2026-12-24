// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game's two fonts as the Classic look draws the engine's own
// words in them: every line of the shipped catalogue is drawn whole in the
// game's font, in German, French, Spanish and Italian, a made capital is its
// letter under its mark, and the dots of the small font's umlauts stand on
// their letters.
//
// The command line names the catalogue file.

#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/test/classic_catalogue.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/ui/kit/text.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fnt = oa::formats::fnt;
namespace kit = oa::ui::kit;

/// Returns the glyph a font draws a character with.
///
/// @param fonts the fonts
/// @param role which of them
/// @param character the character
/// @return the glyph; null when the font draws none
const fnt::Glyph* glyph_of(const kit::Fonts& fonts, kit::FontRole role, char32_t character) {
    const bool small = role == kit::FontRole::small;
    const auto byte =
        (small ? fonts.small_characters : fonts.regular_characters).byte_for(character);
    if (!byte)
        return nullptr;
    const auto& glyph = (small ? fonts.small : fonts.regular).font.glyphs[*byte];
    return glyph ? &*glyph : nullptr;
}

/// Tells whether any pixel of a glyph's row is covered.
bool row_drawn(const fnt::Glyph& glyph, std::size_t row) {
    const auto first = glyph.coverage.begin() + static_cast<std::ptrdiff_t>(row * glyph.width);
    return std::any_of(first, first + glyph.width, [](uint8_t covered) { return covered != 0; });
}

/// Checks that a made letter is its own letter, unchanged, under a mark.
void a_made_letter_is_its_letter_under_a_mark(const kit::Fonts& fonts, kit::FontRole role) {
    struct Made {
        char32_t character;
        char32_t letter;
    };

    for (const Made made :
         {Made{U'À', U'A'},
          Made{U'Â', U'A'},
          Made{U'È', U'E'},
          Made{U'Ê', U'E'},
          Made{U'Ë', U'E'},
          Made{U'Ì', U'I'},
          Made{U'Î', U'I'},
          Made{U'Ò', U'O'},
          Made{U'Ô', U'O'},
          Made{U'Ù', U'U'},
          Made{U'Û', U'U'}}) {
        const fnt::Glyph* whole = glyph_of(fonts, role, made.character);
        const fnt::Glyph* letter = glyph_of(fonts, role, made.letter);
        OA_CHECK(whole != nullptr && letter != nullptr);
        if (whole == nullptr || letter == nullptr)
            continue;
        OA_CHECK(whole->height > letter->height && whole->width >= letter->width);
        if (whole->height <= letter->height || whole->width < letter->width)
            continue;
        const std::size_t above = static_cast<std::size_t>(whole->height) - letter->height;
        const std::size_t beside = (static_cast<std::size_t>(whole->width) - letter->width) / 2;
        // Its foot stands where the letter's does.
        OA_CHECK(whole->height - whole->origin_y == letter->height - letter->origin_y);
        OA_CHECK(row_drawn(*whole, 0));
        for (std::size_t row = 0; row < letter->height; ++row)
            for (std::size_t column = 0; column < letter->width; ++column) {
                const std::size_t at = (above + row) * whole->width + beside + column;
                const std::size_t from = row * letter->width + column;
                OA_CHECK(whole->coverage[at] == letter->coverage[from]);
                OA_CHECK(whole->pixels[at] == letter->pixels[from]);
            }
    }
}

/// Checks that a small letter's diaeresis is two dots, each one column wide,
/// close over the letter, and that the letter's foot stands where the bare
/// letter's does.
void small_dots_stand_on_their_letters(const kit::Fonts& fonts) {
    struct Dotted {
        char32_t character;
        char32_t letter;
    };

    for (const Dotted dotted :
         {Dotted{U'ä', U'a'},
          Dotted{U'ö', U'o'},
          Dotted{U'ü', U'u'},
          Dotted{U'Ä', U'A'},
          Dotted{U'Ö', U'O'},
          Dotted{U'Ü', U'U'},
          Dotted{U'ë', U'e'}}) {
        const fnt::Glyph* glyph = glyph_of(fonts, kit::FontRole::small, dotted.character);
        const fnt::Glyph* letter = glyph_of(fonts, kit::FontRole::small, dotted.letter);
        OA_CHECK(glyph != nullptr && letter != nullptr);
        if (glyph == nullptr || letter == nullptr)
            continue;
        OA_CHECK(glyph->height - glyph->origin_y == letter->height - letter->origin_y);
        const std::size_t dot_rows = 2;
        OA_CHECK(glyph->height > dot_rows);
        if (glyph->height <= dot_rows)
            continue;
        for (std::size_t row = 0; row <= dot_rows; ++row) {
            int inked = 0;
            int covered = 0;
            for (std::size_t column = 0; column < glyph->width; ++column) {
                const std::size_t at = row * glyph->width + column;
                if (glyph->coverage[at] == 0)
                    continue;
                ++covered;
                if (fonts.small.ink[glyph->pixels[at]] != 0)
                    ++inked;
            }
            OA_CHECK(row == dot_rows ? covered > 0 : inked == 2);
        }
    }
}

/// Checks the ligature's letters, and that a line in an alphabet the font
/// lacks keeps every character it has.
void a_ligature_is_drawn_as_its_two_letters(const kit::Fonts& fonts) {
    for (const kit::FontRole role : {kit::FontRole::regular, kit::FontRole::small}) {
        OA_CHECK(kit::with_stand_ins(fonts, role, "Mis en œuvre…") == "Mis en oeuvre...");
        OA_CHECK(kit::with_stand_ins(fonts, role, "ŒUVRE") == "OEUVRE");
        OA_CHECK(kit::with_stand_ins(fonts, role, "ж œ…") == "ж œ…");
        OA_CHECK(kit::text_width(fonts, role, "œuvre") == kit::text_width(fonts, role, "oeuvre"));
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("game fonts: name the catalogue file\n", stderr);
        return 2;
    }
    oa::AssetStore assets = oa::test::require_game_assets("the Classic look's fonts");
    const kit::Fonts fonts = kit::load_game_fonts(assets);
    oa::test::check_classic_catalogue(fonts, argv[1]);
    oa::test::check_classic_accent(fonts);
    a_made_letter_is_its_letter_under_a_mark(fonts, kit::FontRole::regular);
    a_made_letter_is_its_letter_under_a_mark(fonts, kit::FontRole::small);
    small_dots_stand_on_their_letters(fonts);
    a_ligature_is_drawn_as_its_two_letters(fonts);
    return oa::test::check_exit_status();
}

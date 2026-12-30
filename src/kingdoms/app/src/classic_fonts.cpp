// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "classic_fonts.hpp"

#include "oa/formats/fnt.hpp"
#include "oa/ui/decoded.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {

namespace fnt = oa::formats::fnt;
namespace kit = oa::ui::kit;

/// The menus' bold font, and the plain font of their smaller words.
constexpr std::string_view regular_font = "fonts/times new roman (100b).gaf";
constexpr std::string_view small_font = "fonts/times new roman (100).gaf";

/// The palette entry a font draws its letters in, which takes the text's colour.
constexpr std::size_t letter_entry = 255;

/// The capital a font's height is measured by.
constexpr std::size_t capital_letter = 'I';

/// Widens a glyph's picture to the whole room its letter takes. The game
/// moves the pen past a letter by more than its picture; the kit by the
/// picture alone.
///
/// @param glyph the glyph
/// @param room the columns the letter takes
void widen(fnt::Glyph& glyph, int32_t room) {
    const int32_t before = std::max(-int32_t{glyph.origin_x}, int32_t{0});
    const int32_t wide = std::max(room, before + int32_t{glyph.width});
    if (wide == glyph.width || glyph.height == 0)
        return;
    const auto columns = static_cast<std::size_t>(wide);
    std::vector<uint8_t> pixels(columns * glyph.height);
    std::vector<uint8_t> coverage(columns * glyph.height);
    for (std::size_t row = 0; row < glyph.height; ++row) {
        const auto from = static_cast<std::ptrdiff_t>(row * glyph.width);
        const auto to = static_cast<std::ptrdiff_t>(row * columns) + before;
        std::copy_n(glyph.pixels.begin() + from, glyph.width, pixels.begin() + to);
        std::copy_n(glyph.coverage.begin() + from, glyph.width, coverage.begin() + to);
    }
    glyph.pixels = std::move(pixels);
    glyph.coverage = std::move(coverage);
    glyph.width = static_cast<uint16_t>(wide);
    if (before != 0)
        glyph.origin_x = 0;
}

/// Counts the rows a capital is drawn in. Its picture is one row taller, for
/// the shadow under the letter, which text in one colour leaves out. The kit
/// centres a line in its box by these rows.
///
/// @param font the font
/// @return the rows down to the last with a pixel of the letter; the font's
///     own height where it has no such capital
uint16_t capital_rows(const fnt::Font& font) {
    const auto& capital = font.glyphs[capital_letter];
    if (!capital)
        return font.nominal_height;
    for (std::size_t at = capital->pixels.size(); at-- > 0;)
        if (capital->coverage[at] != 0 && capital->pixels[at] == letter_entry)
            return static_cast<uint16_t>(at / capital->width + 1);
    return font.nominal_height;
}

/// Reads one font for text in one colour.
///
/// @param store the mounted game files
/// @param file the font
/// @return the font
kit::artless::TextFont text_font(AssetStore& store, std::string_view file) {
    kit::artless::TextFont read;
    read.font = oa::ui::decoded::require(fnt::load_text_font(store, file), file);
    for (std::size_t byte = 0; byte < read.font.glyphs.size(); ++byte)
        if (auto& glyph = read.font.glyphs[byte]) {
            const char letter = static_cast<char>(byte);
            widen(*glyph, fnt::layout_width(read.font, {&letter, 1}));
        }
    read.font.nominal_height = capital_rows(read.font);
    // Its letters stand at their own bytes of the code page.
    read.font.gaf_backed = false;
    read.ink[letter_entry] = static_cast<uint16_t>(kit::artless::blend_opaque);
    return read;
}

} // namespace

std::optional<kit::Fonts> load_classic_fonts(AssetStore& store) {
    if (!store.read_if_present(regular_font) || !store.read_if_present(small_font))
        return std::nullopt;
    kit::Fonts fonts;
    fonts.regular = text_font(store, regular_font);
    fonts.small = text_font(store, small_font);
    fonts.regular_characters = kit::fnt_font_characters(fonts.regular.font);
    fonts.small_characters = kit::fnt_font_characters(fonts.small.font);
    return fonts;
}

} // namespace oa::kingdoms::app

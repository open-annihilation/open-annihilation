// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's two dialog fonts, the modern faces that draw what they lack,
// the characters drawn in place of the ones those fonts do not hold, and
// the modern look's lines in Barlow.

#include "oa/ui/kit/text.hpp"

#include "oa/base/text/line_break.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/ui/decoded.hpp"
#include "oa/ui/kit/artless.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::ui::kit {

namespace {

namespace renderer = artless;
namespace present = oa::present;
namespace text_font = oa::platform::text_font;

/// The most a percent scale is: a point drawn at 64 pixels.
constexpr int32_t most_scale_percent = 6400;

/// Returns a length in points at a scale in percent, to the nearest pixel.
///
/// @param points the length, in points
/// @param scale_percent pixels a point, in percent
/// @return the pixels
int32_t scaled_pixels(int32_t points, int32_t scale_percent) noexcept {
    const int64_t product = static_cast<int64_t>(points) * scale_percent;
    // A half away from zero, as the canvas rounds its points.
    return static_cast<int32_t>(product >= 0 ? (product + 50) / 100 : (product - 50) / 100);
}

/// Returns the style a modern type is drawn in at a scale.
///
/// @param type the type
/// @param scale_percent pixels a point, in percent
/// @return the style, antialiased
text_font::Style modern_style(const ModernType& type, int32_t scale_percent) {
    text_font::Style style;
    style.pixel_size = std::clamp(
        scaled_pixels(type.points, scale_percent), int32_t{1}, text_font::max_pixel_size
    );
    style.weight = type.weight;
    style.family = type.family;
    style.rendering = text_font::Rendering::antialiased;
    return style;
}

/// Places a line's characters in the modern look at a scale of 1, with every
/// space at least as wide as its font draws it. A character's advance is a
/// whole pixel, and the nearest one makes a small type's space narrower than
/// the font's own, so that two words read as one: a space rounds up.
///
/// @param fonts the modern look's stack
/// @param text the text, in UTF-8
/// @param type its type
/// @param[out] widened the pixels the spaces gained
/// @return the characters, in order; empty for text the stack refuses
std::vector<text_font::Placement> placed_line(
    text_font::FontStack& fonts, std::string_view text, const ModernType& type, int32_t& widened
) {
    widened = 0;
    text_font::Style style = modern_style(type, 100);
    auto placed = fonts.layout(text, style);
    if (!placed)
        return {};
    const auto is_space = [](const text_font::Placement& placement) {
        return placement.character == U' ' || placement.character == U'\u00a0';
    };
    if (std::none_of(placed->begin(), placed->end(), is_space))
        return std::move(*placed);
    // The space's own width, from the largest size the fonts draw.
    const int32_t points = style.pixel_size;
    style.family = fonts.line_family(text, style);
    style.pixel_size = text_font::max_pixel_size;
    const auto largest = fonts.layout(" ", style);
    if (!largest || largest->empty())
        return std::move(*placed);
    const int32_t whole = (largest->front().advance * points + text_font::max_pixel_size - 1) /
                          text_font::max_pixel_size;
    for (text_font::Placement& placement : *placed) {
        placement.pen += widened;
        if (!is_space(placement) || placement.advance >= whole)
            continue;
        widened += whole - placement.advance;
        placement.advance = whole;
    }
    return std::move(*placed);
}

/// Lays a modern line's characters into a surface at a whole scale, each
/// pixel blended with the colour by its coverage, within the placement's
/// clip.
///
/// @param[in,out] target the surface
/// @param placement where the picture lands, and its clip
/// @param line the line, drawn at the placement's scale
/// @param pen the pen's column, in the surface's pixels
/// @param baseline the baseline's row, in the surface's pixels
/// @param colour the text's colour
void lay_modern_line(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const ModernLine& line,
    int32_t pen,
    int32_t baseline,
    std::array<uint8_t, 3> colour
) {
    const auto width = static_cast<int32_t>(target.width);
    const auto height = static_cast<int32_t>(target.height);
    if (target.rgb.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U)
        return;
    int32_t clip_left = 0;
    int32_t clip_top = 0;
    int32_t clip_right = width;
    int32_t clip_bottom = height;
    const int32_t scale = std::max(placement.scale, 1);
    if (placement.clip.width > 0 && placement.clip.height > 0) {
        clip_left = std::max(clip_left, placement.x + placement.clip.x * scale);
        clip_top = std::max(clip_top, placement.y + placement.clip.y * scale);
        clip_right =
            std::min(clip_right, placement.x + (placement.clip.x + placement.clip.width) * scale);
        clip_bottom =
            std::min(clip_bottom, placement.y + (placement.clip.y + placement.clip.height) * scale);
    }
    for (const ModernGlyph& glyph : line.glyphs) {
        const text_font::Coverage& drawn = glyph.coverage;
        const int32_t left = pen + glyph.pen - drawn.origin;
        const int32_t top = baseline - drawn.baseline;
        for (int32_t row = 0; row < drawn.height; ++row) {
            const int32_t y = top + row;
            if (y < clip_top || y >= clip_bottom)
                continue;
            for (int32_t column = 0; column < drawn.width; ++column) {
                const int32_t x = left + column;
                if (x < clip_left || x >= clip_right)
                    continue;
                const uint32_t cover =
                    drawn.alpha[static_cast<std::size_t>(row * drawn.width + column)];
                if (cover == 0)
                    continue;
                const std::size_t at =
                    (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(x)) *
                    3U;
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    const uint32_t under = target.rgb[at + channel];
                    const uint32_t over = colour[channel];
                    target.rgb[at + channel] =
                        static_cast<uint8_t>((under * (255U - cover) + over * cover + 127U) / 255U);
                }
            }
        }
    }
}

/// A font with the characters it draws and the modern face that draws the others.
struct FaceFont {
    const renderer::TextFont& font;                     ///< the game font
    const present::FontCharacters& characters;          ///< what it draws
    present::TextFace face{present::TextFace::message}; ///< the modern face for the rest
    /// The game font holds no glyphs, as before the game's files are
    /// installed: the modern face draws every text.
    bool modern_only{};
};

/// Tells whether a font holds any glyph.
///
/// @param font the font
/// @return false for a font with no glyph at all
bool holds_glyphs(const oa::formats::fnt::Font& font) noexcept {
    return std::any_of(font.glyphs.begin(), font.glyphs.end(), [](const auto& glyph) {
        return glyph.has_value();
    });
}

/// Returns one of the two fonts.
///
/// @param fonts the fonts
/// @param role which of them
/// @return the font, the message face for the regular one and the status face for the small one
FaceFont face_of(const Fonts& fonts, FontRole role) noexcept {
    const bool small = role == FontRole::small;
    const renderer::TextFont& font = small ? fonts.small : fonts.regular;
    const present::FontCharacters& characters =
        small ? fonts.small_characters : fonts.regular_characters;
    return {font, characters, modern_face(role), !holds_glyphs(font.font)};
}

/// Tells whether a text is all ASCII, which a game font draws byte for byte.
///
/// @param text the text
/// @return true without a byte from 0x80 up
bool plain_ascii(std::string_view text) noexcept {
    return std::all_of(text.begin(), text.end(), [](char letter) {
        return static_cast<unsigned char>(letter) < 0x80;
    });
}

/// A character a game font may lack, and the characters it draws in its place.
struct StandIn {
    char32_t character{};        ///< the character
    std::string_view utf8{};     ///< the character in UTF-8
    std::string_view in_place{}; ///< what the game font draws instead
};

/// The ellipsis as three full stops, the mark between a location's folders
/// as a greater-than sign, and a no-break space as the font's own space, so
/// that it is drawn and measured as wide as a space. The wrap reads the text
/// before these stand in, so a line never breaks at a no-break space.
/// The two ligatures of French come first: a line they alone kept from the
/// game font is drawn in it with their two letters.
constexpr std::array<StandIn, 5> stand_ins{{
    {U'\u0153', "\xC5\x93", "oe"},
    {U'\u0152', "\xC5\x92", "OE"},
    {U'\u2026', "\xE2\x80\xA6", "..."},
    {U'\u203a', "\xE2\x80\xBA", ">"},
    {U'\u00a0', "\xC2\xA0", " "},
}};

/// The game's palette, which the GUI fonts' glyph pixels index.
constexpr std::string_view game_palette_path = "palettes/palette.pal";

/// Returns a UTF-8 text's width: the characters the font draws at its glyphs'
/// widths, the others as the modern fonts draw them.
///
/// @param font the font
/// @param shown the text, already stood in
/// @return the width, in points
int32_t width_of(const FaceFont& font, std::string_view shown) {
    if (font.modern_only) {
        return present::modern_text_advance(shown, font.face, 1, present::game_font_text_size)
            .value_or(0);
    }
    if (plain_ascii(shown))
        return renderer::text_width(font.font, shown);
    int32_t width = 0;
    for (const auto& run : present::split_text(shown, font.characters)) {
        if (!run.modern)
            width += renderer::text_width(font.font, run.text);
        else
            width += present::modern_text_advance(run.text, font.face, 1, run.size).value_or(0);
    }
    return width;
}

/// Tells whether two glyphs draw the same picture: the same size, hotspot
/// and coverage, and the same pixel wherever one is drawn.
bool same_picture(const formats::fnt::Glyph& glyph, const formats::fnt::Glyph& other) {
    if (glyph.width != other.width || glyph.height != other.height ||
        glyph.origin_x != other.origin_x || glyph.origin_y != other.origin_y ||
        glyph.coverage != other.coverage || glyph.pixels.size() != other.pixels.size())
        return false;
    const std::size_t drawn = std::min(glyph.coverage.size(), glyph.pixels.size());
    for (std::size_t at = 0; at < drawn; ++at)
        if (glyph.coverage[at] != 0 && glyph.pixels[at] != other.pixels[at])
            return false;
    return true;
}

/// Tells whether a row of a glyph draws nothing.
///
/// @param glyph the glyph
/// @param row the row
/// @return true when no pixel of it is covered
bool empty_row(const formats::fnt::Glyph& glyph, std::size_t row) {
    const auto first = glyph.coverage.begin() + static_cast<std::ptrdiff_t>(row * glyph.width);
    return std::all_of(first, first + glyph.width, [](uint8_t covered) { return covered == 0; });
}

/// The rows of an accented letter's picture over its letter's own first row.
///
/// @param accented the accented letter
/// @param letter the letter alone
/// @return the rows; none when it is no taller
std::size_t rows_above(const formats::fnt::Glyph& accented, const formats::fnt::Glyph& letter) {
    return accented.height > letter.height
               ? static_cast<std::size_t>(accented.height) - letter.height
               : 0U;
}

/// A letter with a mark over it, in the slots of a GUI font.
struct MarkedLetter {
    uint8_t slot{};     ///< the byte of the marked letter
    uint8_t letter{};   ///< the letter alone
    uint8_t marked{};   ///< a small letter the font holds with the same mark
    uint8_t unmarked{}; ///< that small letter alone
};

/// The letters of French, Italian, Spanish and their neighbours the GUI fonts
/// hold no picture for, by the game's code page. A mark comes from the small
/// letter that has it: a grave from è, a circumflex from ê, a
/// diaeresis from ö, a tilde from ñ and an acute from é.
constexpr std::array<MarkedLetter, 17> marked_letters{{
    {0xC0, 'A', 0xE8, 'e'},
    {0xC2, 'A', 0xEA, 'e'},
    {0xC3, 'A', 0xF1, 'n'},
    {0xC8, 'E', 0xE8, 'e'},
    {0xCA, 'E', 0xEA, 'e'},
    {0xCB, 'E', 0xF6, 'o'},
    {0xCC, 'I', 0xE8, 'e'},
    {0xCE, 'I', 0xEA, 'e'},
    {0xCF, 'I', 0xF6, 'o'},
    {0xD2, 'O', 0xE8, 'e'},
    {0xD4, 'O', 0xEA, 'e'},
    {0xD5, 'O', 0xF1, 'n'},
    {0xD9, 'U', 0xE8, 'e'},
    {0xDB, 'U', 0xEA, 'e'},
    {0xDD, 'Y', 0xE9, 'e'},
    {0xE3, 'a', 0xF1, 'n'},
    {0xF5, 'o', 0xF1, 'n'},
}};

/// The accented capital that shows how far a mark rises over a capital, and
/// that capital alone.
constexpr uint8_t accented_capital = 0xC9;
constexpr uint8_t bare_capital = 'E';

/// Lays a mark's rows over a letter, centred on it.
///
/// @param letter the letter alone
/// @param marked a letter that holds the mark in its first rows
/// @param rows the mark's rows
/// @return the marked letter
formats::fnt::Glyph
with_mark(const formats::fnt::Glyph& letter, const formats::fnt::Glyph& marked, std::size_t rows) {
    // The mark's own columns, without the clear ones beside it.
    std::size_t first = marked.width;
    std::size_t last = 0;
    for (std::size_t row = 0; row < rows; ++row)
        for (std::size_t column = 0; column < marked.width; ++column)
            if (marked.coverage[row * marked.width + column] != 0) {
                first = std::min(first, column);
                last = std::max(last, column + 1);
            }
    if (first >= last)
        return letter;
    const std::size_t mark_width = last - first;
    const std::size_t width = std::max<std::size_t>(letter.width, mark_width);
    const std::size_t height = rows + letter.height;
    formats::fnt::Glyph whole;
    whole.width = static_cast<uint16_t>(width);
    whole.height = static_cast<uint16_t>(height);
    whole.origin_x = letter.origin_x;
    whole.origin_y = static_cast<int16_t>(letter.origin_y + static_cast<int16_t>(rows));
    whole.pixels.resize(width * height);
    whole.coverage.resize(width * height);
    const auto lay = [&whole, width](
                         const formats::fnt::Glyph& from,
                         std::size_t from_column,
                         std::size_t columns,
                         std::size_t count,
                         std::size_t to_row,
                         std::size_t to_column
                     ) {
        for (std::size_t row = 0; row < count; ++row)
            for (std::size_t column = 0; column < columns; ++column) {
                const std::size_t at = row * from.width + from_column + column;
                const std::size_t to = (to_row + row) * width + to_column + column;
                whole.pixels[to] = from.pixels[at];
                whole.coverage[to] = from.coverage[at];
            }
    };
    lay(marked, first, mark_width, rows, 0, (width - mark_width) / 2);
    lay(letter, 0, letter.width, letter.height, rows, (width - letter.width) / 2);
    return whole;
}

/// Gives a GUI font the marked letters it has no picture for, each made of
/// its own letter and its own mark, so that a French or an Italian line is
/// drawn whole in the game's font. A slot with a picture keeps it, and a font
/// without the letters a mark is taken from is left as it is.
///
/// @param[in,out] font the font
void add_marked_letters(formats::fnt::Font& font) {
    const auto held = [&font](uint8_t byte) -> const formats::fnt::Glyph* {
        const auto& glyph = font.glyphs[byte];
        const auto& box = font.glyphs[0];
        if (!glyph || glyph->width == 0 || glyph->height == 0 ||
            (byte != 0 && box && same_picture(*glyph, *box)))
            return nullptr;
        return &*glyph;
    };
    const auto* capital = held(bare_capital);
    const auto* accented = held(accented_capital);
    if (capital == nullptr || accented == nullptr)
        return;
    const std::size_t rise = rows_above(*accented, *capital);
    for (const MarkedLetter& made : marked_letters) {
        const auto* letter = held(made.letter);
        const auto* marked = held(made.marked);
        const auto* unmarked = held(made.unmarked);
        if (held(made.slot) != nullptr || letter == nullptr || marked == nullptr ||
            unmarked == nullptr)
            continue;
        const std::size_t rows = std::min(rise, rows_above(*marked, *unmarked));
        if (rows != 0)
            font.glyphs[made.slot] = with_mark(*letter, *marked, rows);
    }
}

/// The small GUI font's letters with a diaeresis, in the DOS code page's slots
/// and in the game's.
constexpr std::array<uint8_t, 18> dotted_letters{
    0x81,
    0x84,
    0x89,
    0x8B,
    0x8E,
    0x94,
    0x98,
    0x99,
    0x9A,
    0xC4,
    0xCB,
    0xCF,
    0xD6,
    0xDC,
    0xE4,
    0xEB,
    0xF6,
    0xFC,
};

/// Sets the dots of the small GUI font's umlauts on their letters. The font
/// draws each dot as a cross three rows high, over a clear row, and at one
/// colour the two read as crosses on the line above. Each becomes its middle
/// column, without the row under it and the clear one.
///
/// @param[in,out] font the font, readied for text in one colour
void settle_dots(renderer::TextFont& font) {
    constexpr std::size_t cross_rows = 3;
    for (const uint8_t byte : dotted_letters) {
        auto& glyph = font.font.glyphs[byte];
        if (!glyph || glyph->height <= cross_rows + 1)
            continue;
        const std::size_t width = glyph->width;
        const auto ink = [&font, &glyph](std::size_t at) {
            return glyph->coverage[at] != 0 ? font.ink[glyph->pixels[at]] : uint16_t{0};
        };
        // A cross is alike above and below its middle row, which is brighter.
        uint16_t bright = 0;
        uint16_t beside = 0;
        bool alike = true;
        for (std::size_t column = 0; column < width; ++column) {
            alike = alike && ink(column) == ink(2 * width + column);
            beside = std::max(beside, ink(column));
            bright = std::max(bright, ink(width + column));
        }
        if (!alike || beside == 0 || bright <= beside)
            continue;
        for (std::size_t column = 0; column < width; ++column)
            if (ink(width + column) < bright)
                glyph->coverage[width + column] = 0;
        const std::size_t gone = empty_row(*glyph, cross_rows) ? 2 : 1;
        const auto first = static_cast<std::ptrdiff_t>((cross_rows - 1) * width);
        const auto end = first + static_cast<std::ptrdiff_t>(gone * width);
        glyph->pixels.erase(glyph->pixels.begin() + first, glyph->pixels.begin() + end);
        glyph->coverage.erase(glyph->coverage.begin() + first, glyph->coverage.begin() + end);
        glyph->height = static_cast<uint16_t>(glyph->height - gone);
        glyph->origin_y = static_cast<int16_t>(glyph->origin_y - static_cast<int16_t>(gone));
    }
}

} // namespace

std::size_t character_bytes(std::string_view text) noexcept {
    if (text.empty())
        return 0;
    const auto sequence = present::utf8_sequence(text);
    return sequence.bytes != 0 ? sequence.bytes : 1;
}

bool continuation_byte(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

std::size_t character_count(std::string_view text) noexcept {
    std::size_t count = 0;
    for (const char byte : text)
        if (!continuation_byte(byte))
            ++count;
    return count;
}

int32_t estimated_width(std::string_view text) {
    return static_cast<int32_t>(oa::base::text::text_columns(text)) * estimated_character_width;
}

std::string fit(std::string_view text, int32_t width, const Measure& measure) {
    if (measure(text) <= width)
        return std::string(text);
    if (measure(ellipsis) > width)
        return {};
    std::vector<std::size_t> ends;
    for (std::size_t at = 0; at < text.size();) {
        at += std::max<std::size_t>(character_bytes(text.substr(at)), 1);
        ends.push_back(std::min(at, text.size()));
    }
    std::size_t low = 0;
    std::size_t high = ends.size();
    std::string best(ellipsis);
    while (low < high) {
        const std::size_t middle = (low + high + 1) / 2;
        std::string candidate(text.substr(0, ends[middle - 1]));
        while (!candidate.empty() && candidate.back() == ' ')
            candidate.pop_back();
        candidate += ellipsis;
        if (measure(candidate) <= width) {
            best = std::move(candidate);
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return best;
}

int32_t measured_width(
    const TextMeasureHooks& hooks, std::string_view text, int32_t pixel_size, bool bold
) {
    if (text.empty())
        return 0;
    if (hooks.width != nullptr)
        return hooks.width(hooks.context, text, pixel_size, bold);
    return static_cast<int32_t>(
        std::ceil(0.55 * pixel_size * static_cast<double>(character_count(text)))
    );
}

int32_t measured_line(const TextMeasureHooks& hooks, int32_t pixel_size, bool bold) {
    if (hooks.line_height != nullptr)
        return std::max(1, hooks.line_height(hooks.context, pixel_size, bold));
    return static_cast<int32_t>(std::ceil(1.25 * pixel_size));
}

int32_t modern_width(
    text_font::FontStack& fonts, std::string_view text, const ModernType& type, int32_t tracking
) {
    if (text.empty())
        return 0;
    int32_t widened = 0;
    const auto placed = placed_line(fonts, text, type, widened);
    if (placed.empty())
        return 0;
    const auto gaps = static_cast<int32_t>(placed.size()) - 1;
    return placed.back().pen + placed.back().advance + tracking * gaps;
}

ModernLine modern_line(
    text_font::FontStack& fonts,
    std::string_view text,
    const ModernType& type,
    int32_t tracking,
    int32_t scale_percent
) {
    ModernLine line;
    if (text.empty())
        return line;
    const int32_t percent = std::clamp(scale_percent, int32_t{1}, most_scale_percent);
    const text_font::Style measured = modern_style(type, 100);
    int32_t widened = 0;
    const auto placed = placed_line(fonts, text, type, widened);
    if (placed.empty())
        return line;
    const auto gaps = static_cast<int32_t>(placed.size()) - 1;
    line.width = placed.back().pen + placed.back().advance + tracking * gaps;
    // At a scale of 1 without tracking the line's own pens are its glyphs',
    // unless a space was widened.
    if (percent == 100 && tracking == 0 && widened == 0) {
        if (auto whole = fonts.draw(text, measured))
            line.glyphs.push_back({std::move(*whole), 0});
        return line;
    }
    text_font::Style drawn = modern_style(type, percent);
    // Each character alone is drawn in the family the whole line takes.
    drawn.family = fonts.line_family(text, measured);
    line.glyphs.reserve(placed.size());
    for (std::size_t index = 0; index < placed.size();) {
        const text_font::Placement& placement = placed[index];
        // Letters that are shaped together are drawn together: apart, they
        // would neither join nor stand in their places.
        std::size_t next = index + 1;
        while (next < placed.size() && placed[next].joined)
            ++next;
        const std::size_t end = next < placed.size() ? placed[next].start : text.size();
        auto coverage = fonts.draw(text.substr(placement.start, end - placement.start), drawn);
        const int32_t pen = placement.pen + tracking * static_cast<int32_t>(index);
        index = next;
        if (!coverage)
            continue;
        line.glyphs.push_back({std::move(*coverage), scaled_pixels(pen, percent)});
    }
    return line;
}

int32_t
modern_capitals(text_font::FontStack& fonts, const ModernType& type, int32_t scale_percent) {
    const auto drawn = fonts.draw(
        "H", modern_style(type, std::clamp(scale_percent, int32_t{1}, most_scale_percent))
    );
    if (!drawn || drawn->width <= 0)
        return 0;
    constexpr uint8_t half_covered = 128;
    for (int32_t row = 0; row < drawn->height && row < drawn->baseline; ++row)
        for (int32_t column = 0; column < drawn->width; ++column)
            if (drawn->alpha[static_cast<std::size_t>(row * drawn->width + column)] >= half_covered)
                return drawn->baseline - row;
    return 0;
}

std::string with_stand_ins(const Fonts& fonts, FontRole role, std::string_view text) {
    // Barlow and the faces after it draw these characters themselves.
    if (modern_look(fonts))
        return std::string(text);
    const FaceFont font = face_of(fonts, role);
    std::string shown(text);
    if (font.modern_only)
        return shown;
    for (const StandIn& stand_in : stand_ins) {
        if (font.characters.byte_for(stand_in.character))
            continue;
        for (std::size_t at = shown.find(stand_in.utf8); at != std::string::npos;
             at = shown.find(stand_in.utf8, at + stand_in.in_place.size()))
            shown.replace(at, stand_in.utf8.size(), stand_in.in_place);
    }
    // A line the modern fonts draw whole draws these characters itself.
    if (present::drawn_whole_in_modern_fonts(shown, font.characters))
        return std::string(text);
    return shown;
}

int32_t text_width(const Fonts& fonts, FontRole role, std::string_view text) {
    if (modern_look(fonts))
        return modern_width(*fonts.modern, text, modern_type(role, false, fonts.size_class), 0);
    const std::string drawn = with_stand_ins(fonts, role, text);
    return width_of(face_of(fonts, role), drawn);
}

int32_t text_width(const Fonts& fonts, TextLevel level, std::string_view text) {
    if (modern_look(fonts))
        return modern_width(*fonts.modern, text, modern_type(level, fonts.size_class), 0);
    return text_width(fonts, classic_font(level), text);
}

int32_t tracked_width(const Fonts& fonts, FontRole role, std::string_view text, int32_t tracking) {
    if (text.empty())
        return 0;
    if (modern_look(fonts))
        return modern_width(
            *fonts.modern, text, modern_type(role, tracking > 0, fonts.size_class), tracking
        );
    int32_t characters = 0;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t bytes = character_bytes(text.substr(at));
        if (bytes == 0)
            break;
        ++characters;
        at += bytes;
    }
    return text_width(fonts, role, text) + tracking * (characters - 1);
}

int32_t modern_tracked_width(
    const Fonts& fonts, FontRole role, std::string_view text, int32_t tracking, int32_t scale
) {
    if (modern_look(fonts))
        return tracked_width(fonts, role, text, tracking);
    const FaceFont font = face_of(fonts, role);
    const int32_t used = std::max(scale, 1);
    int32_t width = 0;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t bytes = character_bytes(text.substr(at));
        if (bytes == 0)
            break;
        if (at > 0)
            width += tracking;
        if (const auto advance = present::modern_text_advance(
                text.substr(at, bytes), font.face, used, present::game_font_text_size
            ))
            width += (*advance + used - 1) / used;
        at += bytes;
    }
    return width;
}

int32_t capitals(const Fonts& fonts, FontRole role) {
    if (modern_look(fonts))
        return modern_capitals(*fonts.modern, modern_type(role, false, fonts.size_class), 100);
    const FaceFont font = face_of(fonts, role);
    if (!font.modern_only)
        return font.font.font.nominal_height;
    const auto layers =
        present::modern_text("H", font.face, 1, present::game_font_text_size, false);
    if (!layers || layers->width <= 0)
        return 0;
    for (int32_t row = 0; row < layers->height && row < layers->baseline; ++row)
        for (int32_t column = 0; column < layers->width; ++column)
            if (layers->fill[static_cast<std::size_t>(row * layers->width + column)] != 0)
                return layers->baseline - row;
    return 0;
}

int32_t draw_text(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const Fonts& fonts,
    FontRole role,
    std::string_view text,
    int32_t pen,
    int32_t pen_row,
    std::array<uint8_t, 3> colour
) {
    if (modern_look(fonts)) {
        const ModernType type = modern_type(role, false, fonts.size_class);
        const int32_t scale = placement.scale;
        const ModernLine line = modern_line(*fonts.modern, text, type, 0, std::max(scale, 1) * 100);
        if (scale >= 1) {
            // A game font's capitals stand on the row under its nominal
            // height; the modern line's stand there too.
            const int32_t baseline = pen_row + 1 + modern_capitals(*fonts.modern, type, 100);
            lay_modern_line(
                target,
                placement,
                line,
                placement.x + pen * scale,
                placement.y + baseline * scale,
                colour
            );
        }
        return pen + line.width;
    }
    const FaceFont font = face_of(fonts, role);
    if (!font.modern_only && plain_ascii(text))
        return renderer::draw_text(target, placement, font.font, text, pen, pen_row, colour);
    const int32_t scale = std::max(placement.scale, 1);
    // A font the modern face stands in for wholly draws the whole text in it.
    std::vector<present::TextRun> runs;
    if (font.modern_only)
        runs.push_back(present::TextRun{true, std::string(text), present::game_font_text_size});
    else
        runs = present::split_text(text, font.characters);
    const int32_t capital_rows = capitals(fonts, role);
    for (const auto& run : runs) {
        if (!run.modern) {
            pen = renderer::draw_text(target, placement, font.font, run.text, pen, pen_row, colour);
            continue;
        }
        auto layers = present::modern_text(run.text, font.face, scale, run.size, false);
        if (!layers || placement.scale < 1)
            continue;
        // Letters no lighter than their outline, as on the accent's light
        // face, are drawn bare: the outline and the shadow would only
        // thicken them into a blot there.
        if (std::equal(
                colour.begin(),
                colour.end(),
                present::text_outline_color.begin(),
                [](uint8_t letter, uint8_t outline) { return letter <= outline; }
            )) {
            std::fill(layers->outline.begin(), layers->outline.end(), uint8_t{0});
            std::fill(layers->shadow.begin(), layers->shadow.end(), uint8_t{0});
        }
        auto canvas = present::rgb_canvas(
            target.rgb, static_cast<int32_t>(target.width), static_cast<int32_t>(target.height), {}
        );
        if (placement.clip.width > 0 && placement.clip.height > 0) {
            canvas.clip_left = std::max(canvas.clip_left, placement.x + placement.clip.x * scale);
            canvas.clip_top = std::max(canvas.clip_top, placement.y + placement.clip.y * scale);
            canvas.clip_right = std::min(
                canvas.clip_right,
                placement.x + (placement.clip.x + placement.clip.width) * scale - 1
            );
            canvas.clip_bottom = std::min(
                canvas.clip_bottom,
                placement.y + (placement.clip.y + placement.clip.height) * scale - 1
            );
        }
        // A game font's capitals stand on the row under its nominal height.
        const int32_t baseline = pen_row + 1 + capital_rows;
        present::lay_text(
            canvas, *layers, placement.x + pen * scale, placement.y + baseline * scale, colour
        );
        pen += (layers->advance + scale - 1) / scale;
    }
    return pen;
}

namespace {

/// Where one line of text sits in its box: the pen's first column and the
/// row above its capitals' tops, in points.
struct BoxedPen {
    int32_t pen{};     ///< the first column of the line
    int32_t pen_row{}; ///< the row above the capitals
};

/// Places a line of the given width in a box by its alignment, centres its
/// capitals' band down the box, and records where the line's ink lands for
/// the text-fit checks.
BoxedPen place_boxed_text(
    const renderer::Placement& placement,
    std::string_view shown,
    int32_t width,
    int32_t capital_rows,
    const renderer::SourceRect& box,
    Align align
) {
    BoxedPen placed;
    placed.pen = box.x;
    if (align == Align::centre)
        placed.pen = box.x + (box.width - width) / 2;
    else if (align == Align::right)
        placed.pen = box.x + box.width - width;
    // A game font's capitals start one row under the pen row. The ink is that
    // band, not the whole line box: a title's box and the line under it share
    // two rows, and their glyphs meet at the edge.
    placed.pen_row = box.y + (box.height - capital_rows) / 2 - 1;
    int32_t ink_y = box.y;
    int32_t ink_height = box.height;
    if (capital_rows > 0) {
        ink_y = placed.pen_row + 1;
        ink_height = capital_rows;
    }
    // A canvas moved with placed_at draws in its own points. The record is in
    // the root canvas's points, so texts on different canvases can be compared.
    const int32_t origin_x = placement.scale > 0 ? placement.x / placement.scale : 0;
    const int32_t origin_y = placement.scale > 0 ? placement.y / placement.scale : 0;
    const int32_t note_x = box.x + origin_x;
    const int32_t note_y = ink_y + origin_y;
    const int32_t note_pen = placed.pen + origin_x;
    if (placement.scale == 0)
        note_text_fit(shown, width, note_x, note_y, box.width, ink_height, note_pen, 0, 0, -1, 0);
    else if (placement.clip.width > 0 && placement.clip.height > 0)
        note_text_fit(
            shown,
            width,
            note_x,
            note_y,
            box.width,
            ink_height,
            note_pen,
            placement.clip.x + origin_x,
            placement.clip.y + origin_y,
            placement.clip.width,
            placement.clip.height
        );
    else
        note_text_fit(shown, width, note_x, note_y, box.width, ink_height, note_pen);
    return placed;
}

/// Lays a placed line in the modern fonts at the placement's scale.
void lay_boxed_modern(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const Fonts& fonts,
    std::string_view shown,
    ModernType type,
    int32_t tracking,
    BoxedPen placed,
    int32_t capital_rows,
    std::array<uint8_t, 3> colour
) {
    const int32_t scale = placement.scale;
    if (scale < 1)
        return;
    const ModernLine line = modern_line(*fonts.modern, shown, type, tracking, scale * 100);
    lay_modern_line(
        target,
        placement,
        line,
        placement.x + placed.pen * scale,
        placement.y + (placed.pen_row + 1 + capital_rows) * scale,
        colour
    );
}

} // namespace

void draw_boxed_text(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const Fonts& fonts,
    FontRole role,
    std::string_view shown,
    const renderer::SourceRect& box,
    Align align,
    std::array<uint8_t, 3> colour,
    int32_t tracking
) {
    const std::string drawn = with_stand_ins(fonts, role, shown);
    shown = drawn;
    const int32_t width = tracked_width(fonts, role, shown, tracking);
    // The modern look's line takes the tracked type when it has tracking.
    const ModernType type = modern_type(role, tracking > 0, fonts.size_class);
    const int32_t capital_rows =
        modern_look(fonts) ? modern_capitals(*fonts.modern, type, 100) : capitals(fonts, role);
    const BoxedPen placed = place_boxed_text(placement, shown, width, capital_rows, box, align);
    if (modern_look(fonts)) {
        lay_boxed_modern(
            target, placement, fonts, shown, type, tracking, placed, capital_rows, colour
        );
        return;
    }
    int32_t pen = placed.pen;
    const int32_t pen_row = placed.pen_row;
    if (tracking == 0) {
        draw_text(target, placement, fonts, role, shown, pen, pen_row, colour);
        return;
    }
    for (std::size_t at = 0; at < shown.size();) {
        const std::size_t bytes = character_bytes(shown.substr(at));
        if (bytes == 0)
            break;
        pen = draw_text(
                  target, placement, fonts, role, shown.substr(at, bytes), pen, pen_row, colour
              ) +
              tracking;
        at += bytes;
    }
}

void draw_boxed_text(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const Fonts& fonts,
    TextLevel level,
    std::string_view shown,
    const renderer::SourceRect& box,
    Align align,
    std::array<uint8_t, 3> colour,
    int32_t tracking
) {
    if (!modern_look(fonts)) {
        draw_boxed_text(
            target, placement, fonts, classic_font(level), shown, box, align, colour, tracking
        );
        return;
    }
    draw_boxed_text(
        target,
        placement,
        fonts,
        modern_type(level, fonts.size_class),
        shown,
        box,
        align,
        colour,
        tracking
    );
}

void draw_boxed_text(
    renderer::Surface& target,
    const renderer::Placement& placement,
    const Fonts& fonts,
    const ModernType& type,
    std::string_view shown,
    const renderer::SourceRect& box,
    Align align,
    std::array<uint8_t, 3> colour,
    int32_t tracking
) {
    const int32_t width = modern_width(*fonts.modern, shown, type, tracking);
    const int32_t capital_rows = modern_capitals(*fonts.modern, type, 100);
    const BoxedPen placed = place_boxed_text(placement, shown, width, capital_rows, box, align);
    lay_boxed_modern(target, placement, fonts, shown, type, tracking, placed, capital_rows, colour);
}

present::FontCharacters fnt_font_characters(const formats::fnt::Font& font) {
    if (font.gaf_backed) {
        const auto& box = font.glyphs[0];
        return present::FontCharacters::gui_font([&font, &box](uint8_t byte) {
            const auto& glyph = font.glyphs[byte];
            return glyph && glyph->width != 0 && glyph->height != 0 &&
                   !(box && same_picture(*glyph, *box));
        });
    }
    return present::FontCharacters::fnt_font([&font](uint8_t byte) {
        return font.glyphs[byte].has_value() && font.glyphs[byte]->width != 0;
    });
}

Fonts load_game_fonts(oa::AssetStore& assets) {
    const std::vector<uint8_t> bytes = assets.read(game_palette_path).bytes;
    oa::PaletteBytes palette{};
    if (bytes.size() < palette.size())
        throw std::runtime_error("the game's palette is short: " + std::string(game_palette_path));
    std::copy_n(bytes.begin(), palette.size(), palette.begin());
    Fonts fonts;
    constexpr std::string_view regular_font = "anims/hattfont12.gaf";
    constexpr std::string_view small_font = "anims/hattfont11.gaf";
    fonts.regular = renderer::text_font(
        oa::ui::decoded::require(oa::formats::fnt::load_gaf(assets, regular_font), regular_font),
        palette
    );
    fonts.small = renderer::text_font(
        oa::ui::decoded::require(oa::formats::fnt::load_gaf(assets, small_font), small_font),
        palette
    );
    settle_dots(fonts.small);
    add_marked_letters(fonts.regular.font);
    add_marked_letters(fonts.small.font);
    fonts.regular_characters = fnt_font_characters(fonts.regular.font);
    fonts.small_characters = fnt_font_characters(fonts.small.font);
    return fonts;
}

#if !defined(NDEBUG)

namespace {

/// One text's ink in the units of the draw that made it.
struct FitInk {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// The records and the ink of the paint in progress.
struct FitState {
    std::string screen{};
    std::vector<TextFitRecord> records{};
    /// What each record holds (record_key), so that a text redrawn every
    /// frame of a long match is recorded once, not once a frame.
    std::unordered_set<std::string> recorded{};
    std::vector<FitInk> ink{};
    /// Notes drawn into a buffer that is copied onto the screen, shifted so
    /// they are not compared with the screen's own text.
    int32_t space{};
};

FitState& fit_state() {
    static FitState state;
    return state;
}

/// Tells whether two inks cross, edges that only meet counting as clear.
bool ink_crosses(const FitInk& left, const FitInk& right) noexcept {
    return left.x < right.x + right.width && right.x < left.x + left.width &&
           left.y < right.y + right.height && right.y < left.y + left.height;
}

/// The fields of a record, as one key.
///
/// @param record the record
/// @return the key
std::string record_key(const TextFitRecord& record) {
    std::string key = record.screen;
    key += '\0';
    key += record.text;
    key += '\0';
    key += std::to_string(record.text_width) + ',' + std::to_string(record.box_x) + ',' +
           std::to_string(record.box_y) + ',' + std::to_string(record.box_width) + ',';
    key += record.wider ? 'w' : '-';
    key += record.across ? 'a' : '-';
    return key;
}

/// Keeps a piece of ink that still has area.
void keep_ink(std::vector<FitInk>& kept, int32_t x, int32_t y, int32_t width, int32_t height) {
    if (width > 0 && height > 0)
        kept.push_back(FitInk{x, y, width, height});
}

} // namespace

void set_text_fit_screen(std::string_view screen) {
    fit_state().screen = std::string(screen);
}

void begin_text_fit_frame() {
    FitState& state = fit_state();
    state.records.clear();
    state.recorded.clear();
    state.ink.clear();
    state.space = 0;
}

void begin_text_fit_space() {
    fit_state().space += 100000;
}

void end_text_fit_space() {
    FitState& state = fit_state();
    state.space = std::max(state.space - 100000, int32_t{0});
}

void text_fit_begin_paint() {
    fit_state().ink.clear();
}

void note_text_fit(
    std::string_view text,
    int32_t text_width,
    int32_t box_x,
    int32_t box_y,
    int32_t box_width,
    int32_t box_height,
    int32_t ink_x,
    int32_t clip_x,
    int32_t clip_y,
    int32_t clip_width,
    int32_t clip_height
) {
    if (text.empty())
        return;
    FitState& state = fit_state();
    const int32_t space = state.space;
    FitInk ink{
        ink_x + space, box_y, std::max(text_width, int32_t{0}), std::max(box_height, int32_t{0})
    };
    // A negative clip hides the ink. A positive one keeps the part inside it.
    if (clip_width < 0 || clip_height < 0) {
        ink.width = 0;
        ink.height = 0;
    } else if (clip_width > 0 && clip_height > 0 && ink.width > 0 && ink.height > 0) {
        const int32_t left = std::max(ink.x, clip_x + space);
        const int32_t top = std::max(ink.y, clip_y);
        const int32_t right = std::min(ink.x + ink.width, clip_x + space + clip_width);
        const int32_t bottom = std::min(ink.y + ink.height, clip_y + clip_height);
        ink.x = left;
        ink.y = top;
        ink.width = std::max(right - left, int32_t{0});
        ink.height = std::max(bottom - top, int32_t{0});
    }
    bool across = false;
    if (ink.width > 0 && ink.height > 0) {
        for (const FitInk& earlier : state.ink) {
            if (ink_crosses(ink, earlier)) {
                across = true;
                break;
            }
        }
        state.ink.push_back(ink);
    }
    const bool wider = box_width < text_width;
    if (!wider && !across)
        return;
    TextFitRecord record;
    record.screen = state.screen;
    record.text = std::string(text);
    record.text_width = text_width;
    record.box_x = box_x;
    record.box_y = box_y;
    record.box_width = box_width;
    record.wider = wider;
    record.across = across;
    if (!state.recorded.insert(record_key(record)).second)
        return;
    state.records.push_back(std::move(record));
}

void cover_text_fit(int32_t x, int32_t y, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0)
        return;
    x += fit_state().space;
    const int32_t cover_right = x + width;
    const int32_t cover_bottom = y + height;
    FitState& state = fit_state();
    std::vector<FitInk> kept;
    kept.reserve(state.ink.size());
    for (const FitInk& ink : state.ink) {
        const int32_t ink_right = ink.x + ink.width;
        const int32_t ink_bottom = ink.y + ink.height;
        if (ink.x >= cover_right || x >= ink_right || ink.y >= cover_bottom || y >= ink_bottom) {
            kept.push_back(ink);
            continue;
        }
        keep_ink(kept, ink.x, ink.y, ink.width, y - ink.y);
        keep_ink(kept, ink.x, cover_bottom, ink.width, ink_bottom - cover_bottom);
        const int32_t band_top = std::max(ink.y, y);
        const int32_t band_bottom = std::min(ink_bottom, cover_bottom);
        const int32_t band_height = band_bottom - band_top;
        keep_ink(kept, ink.x, band_top, x - ink.x, band_height);
        keep_ink(kept, cover_right, band_top, ink_right - cover_right, band_height);
    }
    state.ink = std::move(kept);
}

const std::vector<TextFitRecord>& text_fit_records() {
    return fit_state().records;
}

#else

void set_text_fit_screen(std::string_view) {
}

void begin_text_fit_frame() {
}

void begin_text_fit_space() {
}

void end_text_fit_space() {
}

void text_fit_begin_paint() {
}

void note_text_fit(
    std::string_view,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t
) {
}

void cover_text_fit(int32_t, int32_t, int32_t, int32_t) {
}

const std::vector<TextFitRecord>& text_fit_records() {
    static const std::vector<TextFitRecord> none;
    return none;
}

#endif

} // namespace oa::ui::kit

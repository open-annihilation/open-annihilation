// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/palette_sets.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::formats::fnt {
namespace limit {
inline constexpr std::size_t input_bytes = 4U * 1024U * 1024U;
inline constexpr uint16_t glyph_height = 128;
inline constexpr uint8_t glyph_width = 128;
// A Kingdoms font picture may be a full screen. font48's tallest glyph is
// 183 rows and bywarconsole.gaf is 640 by 480.
inline constexpr uint16_t text_glyph_side = 2048;
inline constexpr std::size_t glyph_count = 256;
} // namespace limit

// FNT header: height, a second word, then 256 little-endian offsets. 516 bytes.
inline constexpr std::size_t file_header_bytes = 4;
inline constexpr std::size_t offset_table_bytes = limit::glyph_count * sizeof(uint16_t);
inline constexpr std::size_t file_preamble_bytes = file_header_bytes + offset_table_bytes;
inline constexpr uint8_t foreground_index = 255;
inline constexpr uint8_t bits_per_pixel = 1;

struct Glyph {
    uint16_t width = 0, height = 0;
    int16_t origin_x = 0, origin_y = 0;
    std::vector<uint8_t> pixels, coverage;
};

/// One font's kerning table: tracking, numeral tracking and letter pairs.
///
/// `present` is set when the table's section was in the file. A missing
/// section leaves tracking at 0 and records no pairs. A pair's key is the
/// two characters, after the section's case, packed as first then second.
struct KerningTable {
    bool present = false;
    int32_t tracking = 0;
    int32_t numeral_tracking = 0;
    std::map<uint16_t, int32_t> pairs;
};

struct Font {
    // The FNT header's second word, kept as read. Its low byte, signed, is
    // the rows every glyph starts above the pen row (see row_lift); shipped
    // fonts hold 1, 2 or 3 in it. Zero for a GAF-backed font.
    uint16_t word_after_height = 0;
    uint16_t nominal_height = 0;
    // True for a GUI font parse_gaf read. Its glyphs sit in the GUI fonts'
    // slots, not an FNT font's, and a slot whose character it lacks holds
    // the picture of glyph 0, its box.
    bool gaf_backed = false;
    // Set by load_text_font from the font picture's sibling palette, or from
    // palettes/guipal.pal when the font has no sibling palette.
    std::optional<palette_sets::Palette> palette;
    KerningTable kerning;
    std::array<std::optional<Glyph>, limit::glyph_count> glyphs;
    // Set by parse_gaf: each glyph frame's transparency index, the index its
    // picture names for the pixels it leaves unwritten. Zero for an FNT font.
    std::array<uint8_t, limit::glyph_count> transparency_indices{};
};

/// Parses a 1-bit FNT bitmap font.
///
/// Each present glyph becomes foreground_index pixels plus a coverage mask.
///
/// @param bytes the whole file
/// @return the font with nominal_height and word_after_height from the
///         header; or the first error at its file offset: an input over the
///         size limit, a short header, a height, width or glyph offset out
///         of range, or a truncated glyph bitmap
[[nodiscard]] base::bytes::Decoded<Font> parse_fnt(std::span<const uint8_t> bytes);
/// Parses a GAF-backed GUI font: the first sequence's frames are glyphs 0..255.
///
/// When glyph 0x49 exists its height becomes the nominal height and is
/// subtracted from every glyph's origin_y, as the game does when it loads a
/// GUI font.
///
/// @param bytes the whole GAF file
/// @param side_limit widest and tallest glyph accepted, in pixels. The 3.1c
///        GUI fonts use limit::glyph_width. A Kingdoms text font uses
///        limit::text_glyph_side.
/// @param game which picture-archive formats the glyphs use. A 3.1c GUI font
///        uses Total Annihilation's. A Kingdoms text font uses Kingdoms'.
/// @return the font, marked gaf_backed; or an input over the size limit, an
///         unparsable GAF (its own error code in detail), no sequence, more
///         than 256 frames, a frame or layer past side_limit, refused before
///         it is decoded, or a glyph that cannot be rendered or is past
///         side_limit (the glyph number in detail)
[[nodiscard]] base::bytes::Decoded<Font> parse_gaf(
    std::span<const uint8_t> bytes,
    uint16_t side_limit = limit::glyph_width,
    formats::gaf::Game game = formats::gaf::Game::totala
);
/// Reads and parses an FNT font from the game's assets.
///
/// The asset store's own errors, such as a missing file, propagate as it
/// reports them.
///
/// @param assets asset store searched
/// @param resource virtual path of the FNT file
/// @return the font, or parse_fnt's error
[[nodiscard]] base::bytes::Decoded<Font> load_fnt(AssetStore& assets, std::string_view resource);
/// Reads and parses a GUI font GAF from the game's assets (see parse_gaf).
///
/// The asset store's own errors, such as a missing file, propagate as it
/// reports them.
///
/// @param assets asset store searched
/// @param resource virtual path of the GAF file
/// @return the font, with every glyph lowered by the height of glyph 0x49;
///         or parse_gaf's error
[[nodiscard]] base::bytes::Decoded<Font> load_gaf(AssetStore& assets, std::string_view resource);
/// Reads a kerning table from its text.
///
/// The section is `Kerning Table`. `Tracking` and `NumeralTracking` are the
/// two named amounts, each 0 when that key is absent. Every other key under
/// the four pair sections is a letter pair: the section's case is applied to
/// its first two characters and the value is the adjustment. A later copy of
/// the same pair replaces the earlier one. A file with no such section
/// returns an empty table whose `present` is false.
///
/// @param text the whole table file
/// @return the table, or the text's parse error
[[nodiscard]] base::bytes::Decoded<KerningTable> parse_kerning_table(std::string_view text);
/// Reads a GAF font together with the kerning table and palette beside it.
///
/// The table is the same path with the extension `tdf`. A missing table
/// leaves kerning empty. The palette is the sibling `pcx` when that picture
/// carries a colour map, otherwise a sibling `pal` of 1024 bytes, otherwise
/// `palettes/guipal.pal` when that file is 1024 bytes.
///
/// @param assets asset store searched
/// @param resource virtual path of the GAF file
/// The picture is read with Kingdoms' frame formats.
///
/// @return the font from parse_gaf, with kerning and palette filled; or
///         parse_gaf's error, or a table file that does not parse
[[nodiscard]] base::bytes::Decoded<Font>
load_text_font(const AssetStore& assets, std::string_view resource);
/// Returns the colours a Kingdoms text font or interface picture draws with.
///
/// The colours are the colour map of the picture's sibling `pcx`; when that
/// file is absent or carries none, a sibling `pal` of 1024 bytes; otherwise
/// `palettes/guipal.pal` when that file is 1024 bytes.
///
/// @param assets asset store searched
/// @param resource virtual path of the GAF file
/// @return the 256 colours, four bytes each, or none when no file supplies them
[[nodiscard]] std::optional<palette_sets::Palette>
picture_palette(const AssetStore& assets, std::string_view resource);
/// Returns the pair adjustment for two characters, or 0 when the table has none.
///
/// The pair is the first character in the high eight bits and the second in
/// the low eight bits, the same key the table stores. A table that is not
/// present has no pairs, so the adjustment is 0.
///
/// @param table kerning table to read
/// @param first first character of the pair
/// @param second second character of the pair
/// @return the stored adjustment, or 0
[[nodiscard]] int32_t
kerning_adjustment(const KerningTable& table, unsigned char first, unsigned char second) noexcept;
/// Returns the width a Kingdoms caption takes, in pixels.
///
/// Each character that has a glyph adds that glyph's width, the size of its
/// x origin, and the table's tracking, or its numeral tracking when the
/// character is a digit. The pair of that character and the next then adds
/// its adjustment. A table that is not present adds neither. The walk stops
/// at a zero byte.
///
/// @param font font measured; its kerning table supplies the adjustments
/// @param text bytes of the caption
/// @return width in pixels; a negative pair can make the result negative
[[nodiscard]] int32_t layout_width(const Font& font, std::string_view text) noexcept;
/// Loads fonts\\<name>.FNT, trying a language directory first.
///
/// The last dotted suffix is dropped before ".FNT" is appended, including a
/// dot in the language directory. A missing or empty file ends the search:
/// no other path is tried, and the game treats it as fatal.
///
/// @param assets asset store searched
/// @param name font name, e.g. "smlfont"
/// @param language language string; when nonempty fonts-<language>\\<name>.FNT
///        is used if that file opens
/// @return the font; or not_found for a missing or empty file,
///         limit_exceeded for a path over 255 bytes, or parse_fnt's error
[[nodiscard]] base::bytes::Decoded<Font>
load_named_fnt(AssetStore& assets, std::string_view name, std::string_view language);
/// Returns the width of a text in pixels: the sum of its glyph widths.
///
/// Control bytes below 0x20 and missing glyphs add nothing; the sum saturates.
///
/// @param font font measured
/// @param text bytes of the text
/// @return width in pixels
[[nodiscard]] uint32_t measure_text(const Font& font, std::string_view text) noexcept;
/// Returns the longest start of a text that fits a width, as measure_text
/// measures it: the text less the last characters that would take it past
/// the width, as the game trims a label that is too wide.
///
/// Characters that add nothing to the width stay, after the last that fits
/// as anywhere else; a width too narrow for the first character keeps none.
///
/// @param font font measured
/// @param text bytes of the text
/// @param width widest the start may be, in pixels
/// @return the start of `text` that fits
[[nodiscard]] std::string_view
fit_text(const Font& font, std::string_view text, uint32_t width) noexcept;
/// Returns the line height: the height of glyph 'I' (0x49) plus two pixels.
///
/// @param font font measured; its nominal height stands in when glyph 'I' is missing
/// @return height in pixels
[[nodiscard]] uint16_t line_height(const Font& font) noexcept;
/// Returns the rows the game draws a glyph above its pen row.
///
/// The game draws every FNT glyph from the pen row less the low byte of the
/// header's second word, read signed: one row up for COMIX, CONSOLE and
/// SMLFONT, two for the briefing fonts. raster_text applies it, so a caller
/// passes the pen row the game passes.
///
/// @param font font drawn with
/// @return rows above the pen row; negative moves the glyphs down
[[nodiscard]] int32_t row_lift(const Font& font) noexcept;

struct IndexedSurface {
    uint32_t width = 0, height = 0;
    std::size_t stride = 0;
    std::span<uint8_t> pixels;
    // Optional buffer with the same stride and bounds. A set byte records an
    // actual glyph write even when its palette index equals the clear value.
    std::span<uint8_t> coverage;
};

/// Draws text as palette indices with origin offsets and clipping.
///
/// Each glyph's rows start the font's row_lift above the pen row, as the
/// game places every FNT glyph. Control bytes and missing glyphs are
/// skipped; a space advances without drawing. Throws std::runtime_error when
/// the surface or a glyph has inconsistent buffers.
///
/// @param surface destination pixels and optional coverage mask
/// @param font font drawn with
/// @param text bytes of the text
/// @param x pen column in surface pixels
/// @param y pen row in surface pixels; glyph origins and the font's
///        row_lift are subtracted
/// @return the final pen x
[[nodiscard]] int32_t
raster_text(IndexedSurface surface, const Font& font, std::string_view text, int32_t x, int32_t y);
} // namespace oa::formats::fnt

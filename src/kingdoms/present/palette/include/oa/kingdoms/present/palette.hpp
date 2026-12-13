// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Index-space blends for one Kingdoms picture, and the expansion of that
// picture onto a 16-bit frame.
#pragma once

#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::kingdoms::present::palette {

/// Colours in one palette.
inline constexpr int32_t colour_count = 256;
/// First index of the darkening and brightening rows. A source index below this
/// addresses memory before the 32-row table; the caller keeps indices in range.
inline constexpr int32_t shade_row_origin = 0x4F;
/// Rows in a darkening or brightening table.
inline constexpr int32_t shade_row_count = 32;
/// Bytes from one colour to the next in a pair table, and from one row to the next.
inline constexpr int32_t index_stride = 256;
/// Sample stored for a keyed index on an interface picture. Bit 15 is clear.
inline constexpr uint16_t transparent_sample = 0x7C1F;
/// Low bits kept from a build-noise sum. The stored index is this mask plus the base.
inline constexpr int32_t build_index_mask = 0x7F;
/// Added after the build-noise mask, so a rewritten index is 0x20 through 0x9F.
inline constexpr int32_t build_index_base = 0x20;

/// Which picture is being drawn. The choice selects its ramp and which tables apply.
enum class Asset : int32_t {
    display, ///< the shared picture set: its ramp and all five tables
    unit,    ///< a unit: the side ramp, blend, darkening and underwater tables
    shadow,  ///< a shadow: its ramp, no tables
    logo,    ///< a side logo: its ramp, no tables
    feature, ///< a map sprite: its ramp, no tables
    cursor,  ///< a cursor: its ramp, no tables
    effect,  ///< a named effect: its ramp, no tables
    map,     ///< a map picture: the kingdom ramp and the kingdom gray table
    gui,     ///< an interface picture: opaque samples, no tables
    font,    ///< a glyph: the interface expand, with one entry replaced
};

/// How two indices combine. Brightening uses `shade` with the brightening table.
/// Underwater uses `remap` with the underwater table.
enum class BlendKind : int32_t {
    alpha, ///< destination = table[source * 256 + destination]
    shade, ///< destination = table[(source - origin) * 256 + destination]
    remap, ///< destination = table[destination]
};

/// 256 software samples. Bit 15 is clear in every sample.
struct Ramp {
    std::array<uint16_t, colour_count> samples{};
};

/// The ramp and tables of one loaded palette. A null table is one the palette does not use.
struct Set {
    const uint16_t* ramp{};   ///< 256 software samples, or null
    const uint8_t* colours{}; ///< 1024 bytes, four per colour, or null
    const uint8_t* alpha{};   ///< 65536 pair bytes, or null
    const uint8_t* shade{};   ///< 8192 darkening bytes, or null
    const uint8_t* light{};   ///< 8192 brightening bytes, or null
    const uint8_t* gray{};    ///< 256 gray bytes, or null
    const uint8_t* blue{};    ///< 256 underwater bytes, or null
    bool opaque{};            ///< interface expand, with bit 15 set
};

/// The palettes a draw may choose from. A null set is a palette that is not loaded.
struct Sources {
    const Set* gameart{};  ///< display pictures
    const Set* side{};     ///< the drawing side
    const Set* kingdom{};  ///< the map's kingdom
    const Set* features{}; ///< the map's feature pictures
    const Set* effects{};  ///< shadows and named effects
    const Set* logos{};    ///< side logos
    const Set* cursors{};  ///< cursors
    const Set* window{};   ///< interface pictures and fonts
};

/// One 8-bit picture. Rows are `pitch` bytes apart. A pitch of 0 means `width`.
struct IndexedPicture {
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    uint8_t key{};
    uint8_t* indices{};
};

/// An 8-bit surface the blend walks. Rows are `pitch` bytes apart.
struct IndexPlane {
    int32_t pitch{};
    uint8_t* indices{};
};

/// An inclusive rectangle. The right and bottom edges are drawn.
struct IndexWindow {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// One palette entry replaced before an interface expand. Fonts replace entry 255.
struct EntryColour {
    uint8_t index{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

/// Packs one colour as 5 red, 5 green and 5 blue bits. Bit 15 is clear.
///
/// The fourth byte of a palette entry is ignored. Bits below the top five of
/// each channel are ignored.
///
/// @param red red channel
/// @param green green channel
/// @param blue blue channel
/// @return the software sample
[[nodiscard]] uint16_t pack_sample(uint8_t red, uint8_t green, uint8_t blue) noexcept;

/// Packs one colour the way an interface picture does. Bit 15 is set.
///
/// @param red red channel
/// @param green green channel
/// @param blue blue channel
/// @return the opaque sample
[[nodiscard]] uint16_t pack_opaque(uint8_t red, uint8_t green, uint8_t blue) noexcept;

/// Packs 256 colours into a software ramp. Bit 15 is clear in every sample.
///
/// `colours` is 1024 bytes. Any other size ends the program.
///
/// @param colours 256 colours, four bytes each
/// @param ramp receives the samples
void pack_ramp(std::span<const uint8_t> colours, Ramp& ramp);

/// Points `set` at a loaded palette and packs its software ramp.
///
/// A table whose file was empty stays null. This does not build a missing table.
///
/// @param colours the 256 colours
/// @param tables the files loaded for those colours
/// @param ramp storage for the software samples; `set.ramp` points here
/// @param set receives the pointers
void bind(
    const formats::palette_sets::Palette& colours,
    const formats::palette_sets::TableSet& tables,
    Ramp& ramp,
    Set& set
);

/// Selects the ramp and tables for one kind of picture.
///
/// A unit takes the side's blend, darkening and underwater tables, and the
/// display's brightening and gray tables. A map takes the kingdom ramp and
/// the kingdom gray table. Shadows and named effects share the effect ramp.
/// Interface pictures and fonts take the window colours and no tables, and
/// expand with bit 15 set. A feature that follows a side is a unit; the caller
/// passes that kind. A null source leaves the corresponding pointers null.
///
/// @param asset which picture is drawn
/// @param sources the loaded palettes
/// @return the pointers that draw uses
[[nodiscard]] Set tables_for(Asset asset, const Sources& sources) noexcept;

/// Blends a rectangle of indices through one table.
///
/// A source index equal to `key` is left unwritten. The window is inclusive.
/// A window with no area is not drawn. The destination uses only its top-left
/// corner; the size is the source window. Nothing is clipped: the caller keeps
/// the write inside the destination. A darkening or brightening source index
/// outside 0x4F through 0x6E addresses memory outside the 32-row table. A null
/// table ends the program.
///
/// @param kind which lookup to use
/// @param destination indices already in the frame's index layer
/// @param source indices being drawn
/// @param window inclusive source rectangle
/// @param dest_x left edge in the destination
/// @param dest_y top edge in the destination
/// @param key source index that is not drawn
/// @param table the asset's table for `kind`
void blend(
    BlendKind kind,
    IndexPlane& destination,
    const IndexPlane& source,
    IndexWindow window,
    int32_t dest_x,
    int32_t dest_y,
    uint8_t key,
    const uint8_t* table
);

/// Replaces every index in a rectangle with `table[index]`.
///
/// Rows run from the right. A width or height that is not positive is not
/// walked. When the first index is 4-byte aligned and the width is a multiple
/// of 4, each group of four is read before it is written. A null table ends
/// the program.
///
/// @param indices first index of the first row
/// @param pitch bytes from one row to the next
/// @param width indices in one row
/// @param height rows
/// @param table 256 bytes
void remap(uint8_t* indices, int32_t pitch, int32_t width, int32_t height, const uint8_t* table);

/// Rewrites a picture's indices for a unit that is still being built.
///
/// An index equal to the key is left as it is. Every other index becomes a
/// value from 0x20 through 0x9F. Only the low eight bits of each of the 256
/// noise entries are read. `parameter` is mixed into the choice. The caller
/// passes 256 entries; any other count ends the program.
///
/// @param picture indices rewritten in place
/// @param noise 256 entries
/// @param parameter value mixed into each rewritten index
void rewrite_build(IndexedPicture& picture, std::span<const int32_t> noise, int32_t parameter);

/// Expands an indexed picture through a software ramp onto a frame.
///
/// An index equal to the key is left unwritten. Samples have bit 15 clear.
/// Nothing is clipped. A null ramp ends the program. A picture with no area
/// is not drawn.
///
/// @param picture indexed source
/// @param ramp 256 software samples
/// @param frame destination
/// @param x left edge in the frame
/// @param y top edge in the frame
void expand(
    const IndexedPicture& picture, const uint16_t* ramp, surface::Frame& frame, int32_t x, int32_t y
);

/// Expands an indexed picture the way an interface picture is expanded.
///
/// An index equal to the key is stored as the transparent sample, with bit 15
/// clear. Every other sample has bit 15 set. When `replacement` is set, that
/// one palette entry is packed from its red, green and blue instead of the
/// palette. The palette itself is not modified. A palette that is not 1024
/// bytes ends the program.
///
/// @param picture indexed source
/// @param colours 256 colours, four bytes each
/// @param frame destination
/// @param x left edge in the frame
/// @param y top edge in the frame
/// @param replacement one entry to recolour, or null
void expand_interface(
    const IndexedPicture& picture,
    std::span<const uint8_t> colours,
    surface::Frame& frame,
    int32_t x,
    int32_t y,
    const EntryColour* replacement
);

} // namespace oa::kingdoms::present::palette

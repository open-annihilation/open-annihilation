// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette selection and interface pictures.
//
// The frame is 1-5-5-5 for both software drawers: five red, five green and
// five blue bits, and bit 15. Bit 15 is the interface mark. A software sample
// leaves it clear. An interface sample sets it, except the keyed sample
// 0x7C1F, which leaves it clear. Presentation ignores bit 15. A 5-5-5 display
// receives the frame as stored. A 5-6-5 display is converted when the frame
// is presented: red and green move up one bit, the low green bit stays zero,
// and bit 15 is dropped. That conversion belongs to the presenter.
//
// The Software drawer's fill packs 5-6-5 into this same frame (`surface::Frame::fill`).
// Those samples are not ramp samples: the fill keeps six green bits, and bit 15
// is not the interface mark. The Software MMX fill packs 5-5-5. A caller must
// not mix a 5-6-5 fill with samples from these routines.
#pragma once

#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::kingdoms::present::palette {

/// Sample stored for a keyed index on an interface picture. Bit 15 is clear.
inline constexpr uint16_t transparent_sample = 0x7C1F;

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

/// 256 software samples. Bit 15 is clear in every sample.
struct Ramp {
    std::array<uint16_t, formats::palette_sets::color_count> samples{};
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
///
/// `bytes` is how many bytes `indices` points at. Zero means the picture
/// itself, when that many bytes fit in a signed integer: `height` rows of the
/// resolved pitch. A negative count refuses the walk.
struct IndexedPicture {
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    uint8_t key{};
    uint8_t* indices{};
    int32_t bytes{};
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
/// This is the 1-5-5-5 sample the software drawers store. The fourth byte of
/// a palette entry is ignored. Bits below the top five of each channel are
/// ignored.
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
/// Shipped tables are kept as loaded.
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

/// Expands an indexed picture the way an interface picture is expanded.
///
/// Only the part inside the frame is drawn. A keyed index stores the transparent
/// sample and every other sample has bit 15 set.
///
/// When `replacement` is set, that one palette entry is packed from its red,
/// green and blue instead of the palette. The palette itself is not modified.
/// A palette that is not 1024 bytes ends the program when a pixel would be drawn.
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

/// The palette entry a picture index takes in a team's ramp, or -1 where the
/// index has no colour.
///
/// Index 9 and an index at or past 32 have no colour. An index from 16 to 31
/// moves by 16 entries for each team. Where `direct` is set, an entry past
/// the palette has no colour; otherwise that entry is returned as it is.
///
/// @param index picture index
/// @param team team whose ramp the index selects
/// @param direct whether an entry past the palette has no colour
/// @return the palette entry, or -1
[[nodiscard]] int32_t team_colour_index(uint32_t index, uint32_t team, bool direct) noexcept;

} // namespace oa::kingdoms::present::palette

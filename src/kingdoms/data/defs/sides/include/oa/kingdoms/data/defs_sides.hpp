// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Side definitions: names, commanders, gods, music, fog and the pictures each
// side names.
#pragma once

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::data::defs_sides {

/// Bytes of a picture or palette name, its terminating NUL included.
inline constexpr std::size_t side_asset_name_capacity = 0x100;

/// Which picture or palette a side record's reference names.
///
/// A reference of 0 means that side did not store one. Any other reference is
/// `(side index + 1) << 4` with this value in the low four bits, so the side
/// and the kind can be read back from the record.
enum class SideAsset : uint8_t {
    palette = 1,
    build_palette = 2,
    shade = 3,
    blue = 4,
    alpha = 5,
    logo = 6,
    stone = 7,
    frozen = 8,
    build_sparkle = 9,
    resurrect = 10,
    nimbus = 11,
};

/// Builds the reference stored for one of a side's pictures or palettes.
///
/// @param side_index side number, from 0
/// @param asset which picture or palette
/// @return the reference stored in the side record
[[nodiscard]] constexpr uint32_t side_asset_ref(uint32_t side_index, SideAsset asset) noexcept {
    return ((side_index + 1u) << 4) | static_cast<uint32_t>(asset);
}

/// One picture a side names by a file and a frame. Both are empty when the
/// side did not name the picture.
struct SidePicture {
    char file[side_asset_name_capacity]{};
    char frame[side_asset_name_capacity]{};
};

/// The palette and picture names that belong with one side record.
///
/// The shade, blue and alpha tables are opened from the palette name, so they
/// have no names of their own. The side record's references say which of
/// these were stored.
struct SideAssets {
    char palette[side_asset_name_capacity]{};
    char build_palette[side_asset_name_capacity]{};
    SidePicture logo;
    SidePicture stone;
    SidePicture frozen;
    SidePicture build_sparkle;
    SidePicture resurrect;
    char nimbus[side_asset_name_capacity]{};
};

/// The sides a definition file produced, and the picture names beside them.
///
/// count is how many leading SIDE0, SIDE1, … sections were present. The first
/// missing number ends the load, so a later section is left unread. The slot
/// at that number has its side_index set to the number and its other fields
/// clear. Slots after it stay clear.
struct SideTable {
    oa::kingdoms::KingdomsSide sides[OA_KINGDOMS_SIDE_SLOT_COUNT]{};
    SideAssets assets[OA_KINGDOMS_SIDE_SLOT_COUNT]{};
    int32_t count{};
};

/// Clears every side, every picture name and the count.
///
/// @param[out] table table to clear
void reset(SideTable* table) noexcept;

/// Replaces the table with the leading SIDE0, SIDE1, … sections of a parsed file.
///
/// At most the sixteen inline slots are read. Strings that are absent stay
/// empty. A name is kept up to 31 characters, a prefix up to 3. Music tracks
/// are the track numbers in the list, one byte each, ended by a zero byte.
/// The list is split on spaces, commas, semicolons, tabs and line feeds. Each
/// number skips leading white space, takes one sign, then decimal digits,
/// wraps at 32 bits and keeps the low byte. The
/// under-attack delay is 30 seconds when the key is absent. Fog is white when
/// the key is absent, and otherwise the three colour numbers packed with red
/// in the high byte. The palette, and the shade, blue and alpha tables taken
/// from its name, are always requested. A build palette is requested only when
/// its name is not empty. A picture is requested only when both of its keys
/// are present, and the nimbus only when its key is present.
///
/// @param[out] table table to replace
/// @param document parsed side file; null leaves the table clear
void load_table(SideTable* table, const formats::tdf::Document* document) noexcept;

/// Clears the table and loads sides from definition text.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text; 0 fails and leaves the table clear
/// @param[out] table table to fill; cleared even when loading fails
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
[[nodiscard]] bool load_text(
    const char* text, uint32_t length, SideTable* table, formats::tdf::ParseError* error
) noexcept;

/// Copies the loaded sides into a match.
///
/// The match's side count and its sixteen side records are replaced. Picture
/// names stay in the table; the references in the records name them.
///
/// @param[in,out] game match that receives the sides
/// @param table loaded sides
void store(oa::kingdoms::KingdomsGame* game, const SideTable* table) noexcept;

} // namespace oa::kingdoms::data::defs_sides

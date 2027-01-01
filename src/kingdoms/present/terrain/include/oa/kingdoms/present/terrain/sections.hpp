// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed pictures for the ground and their texture sections.
#pragma once

#include "oa/formats/tnt.hpp"
#include "oa/base/threads/parts.hpp"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::sim::scenario::mission_state {
struct Mission;
}

namespace oa::kingdoms::present::terrain {

/// Width and height in pixels of one indexed ground section.
inline constexpr int32_t section_pixels = 256;
/// Palette indices of one ground section.
inline constexpr std::size_t section_bytes = std::size_t{section_pixels} * section_pixels;

/// The kingdom's 256 RGB triples for indexed JPEG pictures.
using GroundPalette = std::array<uint8_t, 768>;

/// Names a ground picture's file, without its extension.
///
/// @param name the picture's number in the map's squares
/// @return the path in the game's files, ended by a zero
[[nodiscard]] std::array<char, sizeof("terrain/00000000")> picture_stem(uint32_t name);

/// Packs the colours of a kingdom picture for the ground cache and the section loader.
///
/// @param picture bytes of the kingdom PCX
/// @return the RGB triples, or no palette for an invalid picture
[[nodiscard]] std::optional<GroundPalette> ground_palette(std::span<const uint8_t> picture);

/// Holds the resolved arrays for one map load. The owner reserves space for
/// the section list. A texel can address 65536 sections by its 16-bit index.
struct SectionStorage {
    std::span<const KingdomsGraphicCell> cells{}; ///< load.graphic_cells
    KingdomsTerrainTileSet& set;                  ///< game.terrain_tile_set
    std::span<KingdomsTerrainTile> sections{};    ///< set.count entries in use
    oa_ref32 section_ref{};                       ///< published as set.sections on append
    std::span<KingdomsTerrainTexel> texels{};     ///< game.terrain_texels
};

/// Supplies texture operations on the acquired backend. Missing operations
/// end the program when needed. The backend borrows pixels only during a call.
struct TerrainHooks {
    void* context{};
    /// Selects one drawing state on the backend.
    void (*state)(void*, oa_ref32 backend, int32_t selector, int32_t value){};
    /// Uploads packed indices with the tile set's palette and returns the full texture handle.
    oa_ref32 (*upload)(
        void*,
        oa_ref32 backend,
        int32_t format,
        int32_t width,
        int32_t height,
        std::span<const uint8_t> indices,
        uint32_t flags,
        oa_ref32 palette
    ){};
    /// Returns the texture handle and writes both pixel periods on success.
    /// A zero handle can leave the previous periods unchanged.
    oa_ref32 (*dds)(
        void*, oa_ref32 backend, std::span<const uint8_t> file, uint16_t& width, uint16_t& height
    ){};
    /// Decodes the ground pictures, several at the same time and ahead of
    /// their turn; empty hooks decode each at its turn. The sections, their
    /// order and every other call are the same either way.
    base::threads::PartsHooks parts{};
};

/// Most ground pictures decoded ahead of their turn, and so held at once.
inline constexpr std::size_t pictures_ahead = 16;
/// Stored bytes of ground pictures after which no more are read ahead.
inline constexpr std::size_t picture_bytes_ahead = std::size_t{4} << 20;

/// Loads each ground picture once and maps the graphic cells to its sections.
///
/// @param[in,out] game match whose terrain progress advances after each resolved cell
/// @param load normalized map dimensions in 16-pixel cells
/// @param mission active mission selecting the kingdom colours
/// @param[in,out] storage resolved grids and section space, with a nonzero section reference
/// @param assets mounted game files
/// @param[in,out] images temporary indexed surface storage
/// @param access pixel references for those surfaces
/// @param draw renderer holder, acquire, query and leave operations, required for new pictures
/// @param hooks device operations for the selected picture type
/// @quirk A missing picture leaves the texel and progress unchanged. A missing
///        section in a loaded picture clears the texel and advances progress.
void render_load_terrain_section(
    KingdomsGame& game,
    const KingdomsTerrainLoad& load,
    const sim::scenario::mission_state::Mission& mission,
    SectionStorage storage,
    const AssetStore& assets,
    core::ImageBuffers& images,
    const core::PictureAccess& access,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks
);

/// Pads an owned indexed picture to whole sections, placing its hotspot at the origin.
///
/// @param surface live block holding the picture header and rows
/// @param[in,out] images owner of both the input and the result
/// @param access maps picture references to their pixel planes
/// @return the same block if aligned, otherwise a new block after releasing the old one
[[nodiscard]] oa_ref32 render_note_terrain_gap(
    oa_ref32 surface, core::ImageBuffers& images, const core::PictureAccess& access
);

/// One decoded ground picture, kept while its sections are read.
struct GroundSheet {
    uint32_t name{};                ///< the picture's name, once `indices` holds it
    uint32_t width{};               ///< pixels across
    uint32_t height{};              ///< pixels down
    std::vector<uint8_t> indices{}; ///< palette indices, row by row; empty for no picture
};

/// Joins the three grids that name a map's ground, a cell for each 32-pixel square.
///
/// @param map a map file's Kingdoms part
/// @return the cells, row by row
[[nodiscard]] std::vector<KingdomsGraphicCell> graphic_cells(const formats::tnt::KingdomsMap& map);

/// Lists the sections a map's squares lie in, without reading a picture.
///
/// @param cells the map's 32-pixel squares
/// @param[out] texels each square's section and its place there, one per cell
/// @return the sections in order of picture, row and column, with no texture
[[nodiscard]] std::vector<KingdomsTerrainTile>
place_sections(std::span<const KingdomsGraphicCell> cells, std::span<KingdomsTerrainTexel> texels);

/// Reads one section's palette indices.
///
/// @param assets mounted game files
/// @param section its picture, row and column
/// @param palette the kingdom's colours, which a JPEG is dithered to
/// @param[in,out] held the last picture read, which the next section may share
/// @param[out] indices 256 rows of 256; the part past the picture's edge is 0
/// @return false when the picture or the section is missing
[[nodiscard]] bool read_section(
    const AssetStore& assets,
    const KingdomsTerrainTile& section,
    const GroundPalette& palette,
    GroundSheet& held,
    std::span<uint8_t, section_bytes> indices
);

/// Uploads one section of a ground picture.
///
/// @param assets mounted game files
/// @param section its picture, row and column
/// @param palette the kingdom's colours, which a JPEG is dithered to
/// @param[in,out] held the last picture read, which the next section may share
/// @param draw renderer holder, acquire, query and leave operations
/// @param hooks device operations for the indexed picture
/// @param palette_handle device palette stored with the texture
/// @return the texture handle, or zero when the picture or the section is missing
[[nodiscard]] oa_ref32 upload_ground_section(
    const AssetStore& assets,
    const KingdomsTerrainTile& section,
    const GroundPalette& palette,
    GroundSheet& held,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks,
    oa_ref32 palette_handle
);

} // namespace oa::kingdoms::present::terrain

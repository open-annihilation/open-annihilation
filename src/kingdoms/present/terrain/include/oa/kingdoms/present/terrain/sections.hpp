// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed pictures for the ground and their texture sections.
#pragma once

#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::sim::scenario::mission_state {
struct Mission;
}

namespace oa::kingdoms::present::terrain {

/// Width and height in pixels of one indexed ground section.
inline constexpr int32_t section_pixels = 256;

/// The kingdom's 256 RGB triples for indexed JPEG pictures.
using GroundPalette = std::array<uint8_t, 768>;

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
};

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

/// One decoded ground picture kept while its sections are uploaded.
struct GroundSheet {
    uint32_t name{};  ///< texture name of the open picture, meaningful when open
    oa_ref32 block{}; ///< indexed surface in the caller's image store, or zero
    bool open{};      ///< a picture is held
};

/// Finds the section and the square inside it for one graphic cell.
///
/// Walks the sections from the newest to the oldest. A section whose period is 512 halves the
/// opposite coordinate before the name is compared.
///
/// @param tiles sections already recorded, newest last
/// @param cell graphic square to find
/// @return the section index and the square inside it, or an empty texel when none matches
[[nodiscard]] KingdomsTerrainTexel
terrain_texel(std::span<const KingdomsTerrainTile> tiles, KingdomsGraphicCell cell);

/// Uploads one 256-pixel section of a ground picture.
///
/// Decodes the picture named by the texture when `held` does not already have it, then uploads
/// that one section and leaves the decoded picture in `held`.
///
/// @param assets mounted game files
/// @param texture_name picture stem `terrain/%08x`
/// @param palette kingdom colours for an indexed JPEG
/// @param section_row section row inside the picture
/// @param section_column section column inside the picture
/// @param[in,out] images temporary indexed surface storage
/// @param[in,out] held the picture kept between sections of the same texture
/// @param access pixel references for those surfaces
/// @param draw renderer holder, acquire, query and leave operations
/// @param hooks device operations for the indexed picture
/// @param palette_handle device palette stored with the texture
/// @return the texture handle, or zero when the picture or the section is missing
[[nodiscard]] oa_ref32 upload_ground_section(
    const AssetStore& assets,
    uint32_t texture_name,
    const GroundPalette& palette,
    uint16_t section_row,
    uint16_t section_column,
    core::ImageBuffers& images,
    GroundSheet& held,
    const core::PictureAccess& access,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks,
    oa_ref32 palette_handle
);

/// Lists the terrain routines that are not implemented.
/// @return names in loading order
[[nodiscard]] std::span<const std::string_view> sections_not_implemented() noexcept;

} // namespace oa::kingdoms::present::terrain

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Pictures, effect palettes and the renderer's frame statistics.
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <map>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the outstanding picture and effect routines.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_03() noexcept;

using PictureCache = std::map<std::string, oa_ref32>;
using MarkerVertex = sim::map::TerrainVertex;

#pragma pack(push, 1)

/// One colour or an inclusive ramp in an effect palette.
struct PaletteEdit {
    uint32_t ramp{};
    int32_t first{};
    int32_t last{};
    uint32_t start{};
    uint32_t end{};
};

/// The four parts of a picture, across first, then down.
struct PictureEdges {
    uint8_t before_shift[8]{};
    int32_t right_shift{}; ///< extra destination samples on the right
    int32_t split_x{};
    int32_t width{};
    int32_t split_y{};
    int32_t height{};
    oa_ref32 pixels[4]{};
    oa_ref32 surfaces[4]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PaletteEdit, 20);
OA_ASSERT_OFFSET(PaletteEdit, ramp, 0);
OA_ASSERT_OFFSET(PaletteEdit, first, 4);
OA_ASSERT_OFFSET(PaletteEdit, last, 8);
OA_ASSERT_OFFSET(PaletteEdit, start, 12);
OA_ASSERT_OFFSET(PaletteEdit, end, 16);
OA_ASSERT_SIZE(PictureEdges, 60);
OA_ASSERT_OFFSET(PictureEdges, before_shift, 0);
OA_ASSERT_OFFSET(PictureEdges, right_shift, 8);
OA_ASSERT_OFFSET(PictureEdges, split_x, 12);
OA_ASSERT_OFFSET(PictureEdges, width, 16);
OA_ASSERT_OFFSET(PictureEdges, split_y, 20);
OA_ASSERT_OFFSET(PictureEdges, height, 24);
OA_ASSERT_OFFSET(PictureEdges, pixels, 28);
OA_ASSERT_OFFSET(PictureEdges, surfaces, 44);

/// Operations on the active renderer. Each missing operation ends the program when needed.
struct PictureHooks {
    /// Renderer owner passed to every operation.
    void* context{};
    /// Acquires the renderer for the calls through unlock.
    void (*lock)(void*){};
    /// Releases the renderer.
    void (*unlock)(void*){};
    /// Creates a picture from dense samples and returns its handle, possibly zero.
    oa_ref32 (*upload)(
        void*,
        int32_t kind,
        int32_t width,
        int32_t height,
        const uint16_t* samples,
        uint32_t flags,
        oa_ref32 palette
    ){};
    /// Releases the picture named by the supplied handle slot.
    void (*release)(void*, oa_ref32& handle){};
    /// Creates a handle from all 256 colours of the effect.
    oa_ref32 (*create_palette)(void*, const KingdomsEffect& effect){};
    /// Releases the effect's previous palette before its replacement.
    void (*release_palette)(void*, KingdomsEffect& effect){};
    /// Refreshes one texture after its samples have been written.
    void (*refresh)(void*, oa_ref32 handle){};
    /// Returns the full capability value for the requested selector.
    int32_t (*query)(void*, int32_t selector){};
    /// Selects the blending mode for textured quads.
    void (*mode)(void*, int32_t mode){};
    /// Draws four vertices with the marker texture.
    void (*quad)(void*, oa_ref32 texture, std::span<const MarkerVertex, 4> vertices){};
    /// Sets one drawing state for the fan.
    void (*state)(void*, int32_t selector, int32_t value){};
    /// Draws the marker as a closed triangle fan.
    void (*fan)(void*, int32_t primitive, std::span<const MarkerVertex> vertices){};
};

/// Supplies the surface space and display tables used by a frame draw.
struct SpriteWorkspace {
    /// Owner of the drawing operations.
    void* context{};
    /// Writes the renderer's rounded width and height. Required.
    void (*extent)(void*, int32_t width, int32_t height, int32_t& columns, int32_t& rows){};
    PictureAccess access{};
    std::span<uint8_t> scratch{}; ///< registered with access for the duration of the call
    const CursorDisplay& display; ///< supplies the blend table for composite frames
    CursorHooks hooks{};          ///< runs returns the full backing span of each encoded picture
};

/// Tracks polygon dimensions in pixels and texture storage in bytes.
struct TextureCounts {
    int32_t min_x{};
    int32_t min_y{};
    int32_t max_x{};
    int32_t max_y{};
    int32_t polys{};
    int32_t shadows{};
    int32_t total_x{};
    int32_t total_y{};
    int32_t most_polys{};
    int32_t most_shadows{};
    int32_t textures{};
    int32_t most_textures{};
    int32_t bytes{};
    int32_t most_bytes{};
    int32_t changed{};
    int32_t most_changed{};
    int32_t changed_bytes{};
    int32_t most_changed_bytes{};
};

/// Font operations. Missing operations end the program when used.
struct CountFontHooks {
    /// Owner of the display font.
    void* context{};
    /// Locks the font and supplies its drawing object.
    void* (*lock)(void*){};
    /// Draws a line on the locked object.
    void (*line)(
        void*, void* font, int32_t x, int32_t y, const char* text, int32_t colour, uint32_t flags
    ){};
    /// Releases the font.
    void (*unlock)(void*){};
};

/// File operations. Missing operations end the program when used.
struct PictureFileHooks {
    /// Owner of the mounted files.
    void* context{};
    /// Returns the active variant path when present, otherwise the ordinary path.
    std::string (*path)(void*, const char* directory, const char* name, const char* extension){};
    /// Loads an indexed surface and optionally fills 256 colours. Null result means failure.
    PictureSurface* (*load_pcx)(void*, const char* path, ImageColour* palette){};
};

/// Frees the name map at shutdown without releasing renderer handles.
/// @param[in,out] cache picture names and handles
void render_free_picture_cache(PictureCache& cache);

/// Loads a JPEG into a dense opaque texture, reusing a named handle when enabled.
/// @param[in,out] cache name map for this renderer
/// @param assets mounted game files
/// @param path file name with its original spelling
/// @param flag low byte enables lookup and insertion
/// @param hooks renderer operations
/// @return the handle, or zero on failure
/// @quirk A zero handle returned by the renderer is cached too.
[[nodiscard]] oa_ref32 render_upload_cached_image(
    PictureCache& cache,
    const AssetStore& assets,
    std::string_view path,
    uint32_t flag,
    const PictureHooks& hooks
);

/// Releases every handle in key order under one renderer lock.
/// @param[in,out] cache name map left empty for reuse
/// @param hooks renderer operations
void render_release_cached_pictures(PictureCache& cache, const PictureHooks& hooks);

/// Draws the six statistics lines and starts a new frame when enabled.
/// @param[in,out] counts running statistics
/// @param enabled whether to show the overlay
/// @param font font operations
void render_log_texture_counts(TextureCounts& counts, bool enabled, const CountFontHooks& font);

/// Draws the selected frame into four textures in reading order.
/// @param source selected frame and palette references
/// @param team colour ramp number
/// @param edges texture references and split positions in pixels
/// @param clip inclusive destination bounds or null
/// @param bias rows to subtract from the destination origin
/// @param workspace temporary pixels and frame access
/// @param hooks renderer operations
/// @return one after refreshing all four textures
uint8_t render_pack_tmpsurf_edges(
    const KingdomsGafFile& source,
    uint32_t team,
    const PictureEdges& edges,
    const PictureRect* clip,
    int32_t bias,
    const SpriteWorkspace& workspace,
    const PictureHooks& hooks
);

/// Averages each two-by-two block over its visible colours before packing.
/// @param source selected frame and palette references
/// @param team colour ramp number
/// @param edges texture references and split positions in pixels
/// @param clip inclusive bounds that must contain the entire block, or null
/// @param workspace temporary pixels and frame access
/// @param hooks renderer operations
/// @return one after refreshing all four textures
uint8_t render_average_tmpsurf_block(
    const KingdomsGafFile& source,
    uint32_t team,
    const PictureEdges& edges,
    const PictureRect* clip,
    const SpriteWorkspace& workspace,
    const PictureHooks& hooks
);

/// Draws the selected frame directly into a 32 by 34 sample area.
/// @param source selected frame and palette references
/// @param team colour ramp number
/// @param[in,out] destination origin with room for negative offsets
/// @param stride samples between rows
/// @param clip inclusive destination bounds or null
/// @param bias rows to subtract from the destination origin
/// @param workspace temporary pixels and frame access
/// @return one after drawing
/// @quirk Samples are opaque 1-5-5-5. Only the right and bottom edges limit the copy.
uint8_t render_blit_sprite_rgb565(
    const KingdomsGafFile& source,
    uint32_t team,
    uint16_t* destination,
    int32_t stride,
    const PictureRect* clip,
    int32_t bias,
    const SpriteWorkspace& workspace
);

/// Draws a white marker that fades from the centre to the edge.
/// @param x centre column
/// @param y centre row
/// @param width horizontal radius in pixels
/// @param height vertical radius in pixels
/// @param alpha centre opacity in the low byte
/// @param texture marker texture for the four quadrants
/// @param hooks renderer operations
void render_draw_alpha_marker(
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint32_t alpha,
    oa_ref32 texture,
    const PictureHooks& hooks
);

/// Applies the transparent colour only when the render section is present.
/// @param assets mounted game files
/// @param[in,out] transparent_colour display palette index
/// @param files variant path operations
void render_read_renderinfo(
    const AssetStore& assets, int32_t& transparent_colour, const PictureFileHooks& files
);

/// Loads a required bitmap, ending the program on failure.
/// @param name bitmap name
/// @param[out] palette optional destination for 256 colours
/// @param files path and picture operations
/// @return the loaded surface
[[nodiscard]] PictureSurface*
render_bitmap_path(const char* name, ImageColour* palette, const PictureFileHooks& files);

/// Unlinks a piece from the object cache and releases its texture.
/// @param[in,out] piece surface whose cache user, resource and state are cleared
/// @param[in,out] cache resolved object cache or null
/// @param slot name of the piece's cache user slot
/// @param hooks renderer operations
void render_release_surface(
    sim::script::calls::PieceSurface& piece,
    sim::core::cache::ObjectCache* cache,
    oa_ref32 slot,
    const PictureHooks& hooks
);

/// Clears all 256 colours and installs the palette on the renderer.
/// @param[in,out] effect owner of the palette
/// @param hooks renderer operations
/// @return the same owner
KingdomsEffect& render_clear_palette(KingdomsEffect& effect, const PictureHooks& hooks);

/// Copies all 256 colours and installs the palette on the renderer.
/// @param[in,out] effect owner of the palette
/// @param source colours in index order
/// @param hooks renderer operations
/// @return the same owner
KingdomsEffect& render_copy_palette_256(
    KingdomsEffect& effect, std::span<const uint32_t, 256> source, const PictureHooks& hooks
);

/// Writes a colour or interpolates the three low channels with signed steps.
/// @param[in,out] effect owner of the palette
/// @param edit colour indices and endpoints
/// @param refresh whether to replace the renderer handle
/// @param hooks renderer operations
/// @quirk Intermediate entries retain the starting high byte. The last entry is exact.
void render_write_palette_ramp(
    KingdomsEffect& effect, const PaletteEdit& edit, uint8_t refresh, const PictureHooks& hooks
);

} // namespace oa::kingdoms::present::core

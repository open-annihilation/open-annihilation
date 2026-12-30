// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Effect palettes, marker draws and the renderer's frame statistics.
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <map>
#include <span>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::present::core {

using PictureCache = std::map<std::string, oa_ref32>;
using MarkerVertex = sim::map::TerrainVertex;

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

/// Draws the six statistics lines and starts a new frame when enabled.
/// @param[in,out] counts running statistics
/// @param enabled whether to show the overlay
/// @param font font operations
void render_log_texture_counts(TextureCounts& counts, bool enabled, const CountFontHooks& font);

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

/// Copies all 256 colours and installs the palette on the renderer.
/// @param[in,out] effect owner of the palette
/// @param source colours in index order
/// @param hooks renderer operations
/// @return the same owner
KingdomsEffect& render_copy_palette_256(
    KingdomsEffect& effect, std::span<const uint32_t, 256> source, const PictureHooks& hooks
);

} // namespace oa::kingdoms::present::core

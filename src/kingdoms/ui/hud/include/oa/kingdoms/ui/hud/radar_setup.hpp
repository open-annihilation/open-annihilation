// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"

#include <span>

namespace oa::kingdoms::ui::hud {

/// Prepares the indexed plane beneath a chapter's keyed terrain picture.
/// @param[out] pixels cleared small map before the terrain copy
/// @param last_picture file of the ground picture the map loads last, empty for none
void prime_chapter_minimap(
    std::span<uint8_t> pixels, std::span<const uint8_t> last_picture
) noexcept;

/// Sizes the frame, active panel, texture tiles and camera marker.
/// @param game match with nonzero visible map spans
/// @param[in,out] radar uses the current map fit for the camera marker
/// @param window_width client width in pixels
/// @param window_height client height in pixels
/// @param draw active renderer and texture dimension queries
void render_radar_rectangles(
    const KingdomsGame& game,
    Radar& radar,
    int32_t window_width,
    int32_t window_height,
    const present::core::HandlerDrawHooks& draw
);

/// Operations needed to refit the battle map on a display change.
/// All callbacks share load.context.
struct RadarLayout {
    const RadarLoad& load;
    void (*cancel_drag)(void*){};
    void (*mapped)(void*, sim::core::tick::EffectSlot&){};
    void (*markers)(void*, sim::core::tick::EffectSlot&){};
};

/// Changes the active panel and rebuilds its mapped terrain and markers.
/// @param game camera to project after fitting the map
/// @param[in,out] radar panel and images of the active widget
/// @param expanded requested layout byte
/// @param layout operations required when the layout changes
void set_radar_expanded(
    const KingdomsGame& game, Radar& radar, uint8_t expanded, const RadarLayout& layout
);

/// Refreshes the compact frame or rebuilds the expanded map on resize.
/// @param game match with the current camera position and visible extent
/// @param[in,out] radar active widget
/// @param layout display and sight operations
void render_set_radar_view_mode(const KingdomsGame& game, Radar& radar, const RadarLayout& layout);

/// Storage and display operations for the three owned radar images.
/// Extra operations use display.context. PictureAccess names both headers and pixels.
struct RadarSetup {
    RadarDisplay display{};
    present::core::HandlerDrawHooks draw{};
    present::core::SurfaceAllocator allocate{};
    /// Resolves the minimap or full-screen picture.
    const present::core::Picture& (*picture)(void*, oa_ref32){};
    /// The map as ui.megamap redraws it, in place of the game's own picture.
    /// Null shows the game's.
    const present::core::Picture* redrawn{};
    /// Resolves the tile set carrying the terrain palette.
    const KingdomsTerrainTileSet& (*tiles)(void*, oa_ref32){};
    /// Draws an opaque picture or its children at the specified scale.
    void (*blit)(
        void*,
        present::core::PictureSurface&,
        const present::core::Picture&,
        int32_t x,
        int32_t y,
        double sx,
        double sy,
        const present::core::PictureAccess&
    ){};
    /// Selects the colour key before the blend rule.
    void (*set_key)(void*, oa_ref32 backend, int32_t key){};
    /// Binds indexed pixels and their palette to a new texture.
    oa_ref32 (*texture)(
        void*,
        oa_ref32 backend,
        int32_t format,
        int32_t width,
        int32_t height,
        oa_ref32 pixels,
        oa_ref32 palette
    ){};
};

/// Releases the two textures and the three surface allocations.
/// @param[in,out] radar owned slots are cleared on release
/// @param setup active renderer and live surface lookup
void release_radar_pictures(Radar& radar, const RadarSetup& setup);

/// Rebuilds the terrain picture, sight layer and contact layer.
/// @param game map spans, terrain pictures and texture sources
/// @param[in,out] radar sized panel, receives the fitted map and the new image slots
/// @param setup picture and texture services, required on use
void render_size_radar_pictures(const KingdomsGame& game, Radar& radar, const RadarSetup& setup);

} // namespace oa::kingdoms::ui::hud

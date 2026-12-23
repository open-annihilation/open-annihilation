// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA's own rasteriser of the battlefield, in horizontal bands: the pixel
// routines, and the band that draws a frame's whole list (world_draws.hpp)
// with its own rows of the frame alone. It reads the list and the models and
// writes only its rows of the frame and of the model bridge, so that the
// bands give the frame drawn whole byte for byte, one after another or at
// the same time. A projectile's lens reads the frame around it, rows of
// other bands among them, so a frame with one is drawn as a single band.
#pragma once

#include "world_draws.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace oa::app {

/// The frame a draw of the battlefield writes, and what it may write: the
/// RGB battlefield, the visible world rectangle every draw clips to, and the
/// rows of the band being drawn.
struct WorldTarget {
    uint8_t* rgb{};        ///< packed RGB rows of `width` pixels
    int32_t width{};       ///< pixels in a row
    int32_t height{};      ///< rows
    int32_t clip_x{};      ///< the visible world rectangle's left column
    int32_t clip_y{};      ///< its top row
    int32_t clip_width{};  ///< its columns
    int32_t clip_height{}; ///< its rows
    /// The first row the draw may change. A line or sprite over the band's
    /// edge works out its pixels as over the whole frame and writes only
    /// those in the band.
    int32_t first_row{};
    int32_t end_row{}; ///< the row after the last one the draw may change
    /// How far into its map pixel the frame's first column starts, in 16.16
    /// parts of the scene's step (oa/present/scene_grid.hpp's phase), which
    /// the sprites are laid on the scene grid with, as the terrain is.
    uint32_t phase_x{};
    uint32_t phase_y{}; ///< the same for the frame's first row
};

/// Writes one pixel of the battlefield frame, clipped to the visible world
/// rectangle, the frame and the band.
///
/// @param target the frame and what may be written
/// @param x frame column
/// @param y frame row
/// @param color RGB colour
void put_world_pixel(
    const WorldTarget& target, int x, int y, const std::array<uint8_t, 3>& color
) noexcept;

/// Draws a line on the battlefield frame, clipped to the visible world
/// rectangle first; only its pixels in the band are written.
///
/// Clipping before stepping keeps off-map endpoints (a build ghost under an
/// off-map cursor, say) from walking billions of steps or overflowing.
///
/// @param target the frame and what may be written
/// @param x0 first endpoint column
/// @param y0 first endpoint row
/// @param x1 second endpoint column
/// @param y1 second endpoint row
/// @param color RGB colour
void draw_world_line(
    const WorldTarget& target, int x0, int y0, int x1, int y1, const std::array<uint8_t, 3>& color
) noexcept;

/// Draws one band of a queued building's box on the battlefield frame: the
/// inner line of one of its sides, or the outer line beside it, `width`
/// pixels thick, clipped like draw_world_line.
///
/// A side of the box is an inner line and an outer line one pixel beyond it,
/// away from the box's middle in the game, a pixel longer at each end.
/// Given the inner line alone, the two bands lie against each other at any
/// thickness: the inner band is the `width` pixels that end at the inner
/// line, counted away from the outer one, and the outer band the `width`
/// after it, reaching `width` pixels past each end of the inner line. At
/// width 1 and a vertical or horizontal line the bands are the two lines
/// the game draws, pixel for pixel. A band is the pixels whose centres lie
/// in a rectangle laid on the line, so that a diagonal side of a turned
/// camera's view is solid and its two bands share no pixel and leave none
/// between them.
///
/// @param target the frame and what may be written
/// @param x0 first endpoint column of the side's inner line
/// @param y0 first endpoint row
/// @param x1 second endpoint column
/// @param y1 second endpoint row
/// @param outward_x the unit vector from the inner line toward the outer
///     one; only its direction across the line is used
/// @param outward_y the same, down the frame
/// @param outer true draws the outer band, false the inner one
/// @param width the pixels each band is thick; under 1 is 1
/// @param color RGB colour
void draw_world_site_band(
    const WorldTarget& target,
    int x0,
    int y0,
    int x1,
    int y1,
    float outward_x,
    float outward_y,
    bool outer,
    int width,
    const std::array<uint8_t, 3>& color
) noexcept;

/// Returns how many pixels each band of a queued building's box is thick
/// when the graphics card draws the battlefield.
///
/// The card draws at the window's size, where the game's one-pixel lines
/// would be hairlines on a tall window. A band is as thick as a build
/// ghost's outline at the zoom, and at least as many pixels as the window's
/// rows are of the game's 480: a window of 1080 rows draws two.
///
/// @param outline_width pixels each outline of a build ghost is at the
///     zoom (Runtime::build_site_outline_width); at least 1
/// @param screen_height rows of the window's frame
/// @return the band's thickness in pixels, at least 1
[[nodiscard]] int full_site_band_width(int outline_width, int screen_height) noexcept;

/// Blits the covered pixels of a rendered GAF frame onto the battlefield frame, scaled nearest-pixel.
///
/// @param target the frame and what may be written
/// @param frame rendered frame
/// @param destination_x frame column of the frame's left edge
/// @param destination_y frame row of the frame's top edge
/// @param palette 4 bytes per colour
/// @param scale size factor; 0 or less draws at 1
/// @param shadow_level how much of the frame's colour each covered pixel
///     takes, in steps of 1 / oa::present::model::shadow_full_level
///     (oa::present::model::fade_shadow_channel): the frame's colour
///     alone at shadow_full_level, as every frame but a faded shadow draws
void blit_world_frame(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    int destination_x,
    int destination_y,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level = oa::present::model::shadow_full_level
) noexcept;

/// Blits a rendered GAF frame onto the battlefield frame with its origin at a screen point.
///
/// @param target the frame and what may be written
/// @param frame rendered frame
/// @param screen frame point the GAF origin lands on
/// @param palette 4 bytes per colour
/// @param scale size factor; 0 or less draws at 1
/// @param shadow_level as blit_world_frame's
void blit_world_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& screen,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level = oa::present::model::shadow_full_level
) noexcept;

/// Blits a rendered GAF frame standing on the battlefield onto the scene,
/// its origin at a place on the map, laid on the scene grid.
///
/// The frame's pixel (i, j) lies on the map pixel `place - origin + (i, j)`
/// from the scene's first, and covers the scene pixels the grid gives that
/// map pixel at the scale (oa/present/scene_grid.hpp), the pixels the
/// terrain of that map pixel fills: what the frame shows stays over the
/// same ground at every scale and from every camera. At a scale of 1 the
/// frame is copied with its origin at the place.
///
/// @param target the frame and what may be written
/// @param frame rendered frame
/// @param place where the GAF origin lies, in map pixels from the scene's
///     first, raised by its height (place_world_point)
/// @param palette 4 bytes per colour
/// @param scale scene pixels per map pixel; 0 or less draws at 1
/// @param shadow_level as blit_world_frame's
void blit_world_sprite(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level = oa::present::model::shadow_full_level
) noexcept;

/// Blends a rendered GAF frame's covered pixels into the battlefield frame
/// through the display's alpha table, its origin at a place on the map,
/// laid on the scene grid as blit_world_sprite lays it.
///
/// Each covered pixel takes table[source * 256 + destination], the
/// destination's palette index read back from the frame through the model
/// bridge's colour lookup, mixed with the frame's colour under it by a
/// shadow level. Nothing is drawn without an alpha table.
///
/// @param target the frame and what may be written
/// @param frame rendered frame
/// @param place where the GAF origin lies, in map pixels from the scene's first
/// @param scale scene pixels per map pixel; 0 or less draws at 1
/// @param display the models' display: its alpha table and palette
/// @param[in,out] bridge the frame's model bridge, whose colour lookup remembers nearest entries
/// @param[in,out] band the band being drawn, whose own colour memory is used
///     when it has one; null for the bridge's
/// @param shadow_level how much of the blend each covered pixel takes, as
///     blit_world_frame's: the blend alone at shadow_full_level
void blit_world_blended_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    float scale,
    const oa::present::model::ModelDisplay& display,
    oa::present::model::RgbBridge& bridge,
    oa::present::model::BridgeBand* band,
    uint32_t shadow_level = oa::present::model::shadow_full_level
);

/// Lights the pixels under a rendered explosion flash frame through the
/// light table, its origin at a place on the map, laid on the scene grid as
/// blit_world_sprite lays it.
///
/// Each covered pixel of the frame but its transparent index names a row of
/// the table: its value less oa::present::shade_ramp_base, halved at
/// FlashStrength::reduced. The pixel under it, its palette index read back
/// from the frame through the model bridge's colour lookup, becomes
/// table[row * 256 + under], so a flash drawn over another lights what that
/// one lit. A value whose row lies outside the table's
/// oa::present::ramp_table_rows draws nothing.
///
/// @param target the frame and what may be written
/// @param frame rendered flash frame
/// @param place where the frame's origin lies, in map pixels from the scene's first
/// @param scale scene pixels per map pixel; 0 or less draws at 1
/// @param light_table oa::present::ramp_table_rows rows of 256 palette
///     indices; null draws nothing
/// @param display the models' display: its palette
/// @param[in,out] bridge the frame's model bridge, whose colour lookup remembers nearest entries
/// @param[in,out] band the band being drawn, whose own colour memory is used
///     when it has one; null for the bridge's
/// @param strength how strongly the flash lights
void blit_world_lit_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    float scale,
    const uint8_t* light_table,
    const oa::present::model::ModelDisplay& display,
    oa::present::model::RgbBridge& bridge,
    oa::present::model::BridgeBand* band,
    FlashStrength strength
);

/// Side of the square a projectile of render type 2 draws its lens over, in
/// map pixels; its centre is the square's middle.
inline constexpr int32_t projectile_lens_side = 22;
/// How strongly that lens magnifies: oa::present::build_lens_frame's scale.
inline constexpr int32_t projectile_lens_strength = 8;

/// Draws a projectile's lens on the battlefield frame, its centre at a
/// screen point.
///
/// The lens covers a square of projectile_lens_side map pixels, placed as a
/// GAF frame of that side whose origin is its middle would be. Only the
/// five by five map pixels at its middle change: each takes the pixel the
/// lens table names (oa::present::build_lens_frame), one step nearer the
/// centre in each direction it lies off it, read from the frame as it
/// stood before the lens. The centre pixel grows to a block of three by
/// three, and the eight around it move out by one to frame it, those beside
/// it stretched to three. A lens drawn over another reads what that one
/// drew. At a scale each map pixel is a block of the frame, found as a GAF
/// frame's pixels are, and moves by its step times the scale, rounded.
///
/// The lens reads rows outside the band being drawn, so a frame with a lens
/// is drawn as one band (draw_world_bands).
///
/// @param target the frame and what may be written
/// @param screen frame point the lens's centre lands on
/// @param scale size factor; 0 or less draws at 1
void draw_world_lens(
    const WorldTarget& target, const oa::present::world_renderer::ScreenPoint& screen, float scale
);

/// A rectangle of scene pixels: the columns from `left` up to `right` and
/// the rows from `top` up to `bottom`.
struct SceneRect {
    int64_t left{};
    int64_t top{};
    int64_t right{};
    int64_t bottom{};
};

/// Returns the scene pixels a sprite's frame covers at a scale, laid on the
/// scene grid as blit_world_sprite lays it; unclipped.
///
/// @param sprite the sprite; its frame must be set
/// @param scale scene pixels per map pixel; 0 or less is 1
/// @param phase_x the scene's phase across (WorldTarget::phase_x)
/// @param phase_y the scene's phase down
/// @return the rectangle
[[nodiscard]] SceneRect sprite_scene_rect(
    const SpriteDraw& sprite, float scale, uint32_t phase_x = 0, uint32_t phase_y = 0
) noexcept;

/// What every band of one frame draws with besides the list.
struct BandInputs {
    uint8_t* rgb{}; ///< the frame's pixels: packed RGB rows, as many and as long as its view's
    const oa::PaletteBytes* palette{}; ///< the match's palette, 4 bytes a colour
    oa::present::model::RgbBridge* bridge{};
    /// The models' display: each band binds it on the thread drawing it.
    oa::present::model::ModelDisplay* display{};
    /// The match's light table, oa::present::ramp_table_rows rows of 256
    /// palette indices, that the flashes light through; null draws none.
    const uint8_t* light_table{};
    const oa::Sprite* projectile_shadow{}; ///< FX.GAF "shadow" frame 0; no data for none
    alignas(4) oa::Rect32 debris_view{};   ///< the rectangle debris origins are culled to
    /// Pixels across and down a selection line is drawn thick in the model
    /// bridge, at one pixel per map pixel; 1 draws it as the game always has.
    int32_t bridge_line_thickness{1};
};

/// The buffers one band draws with, apart from the bridge band.
struct WorldBandScratch {
    oa::present::model::ModelRenderer
        renderer{}; ///< the frame's renderer settings, its own composite
    oa::present::model::SupersampleScratch supersample{};
    std::vector<oa::formats::objects3d::FixedVector3> debris_points;
};

/// Draws one band of a frame's battlefield draws.
///
/// Every draw of the list is drawn in order, each changing only the band's
/// rows of the frame and of the model bridge: the band's own bridge rows are
/// captured, drawn and written back, sprites, squares and lines write their
/// pixels in the band. Builds nothing and changes nothing but the band's
/// rows, the bridge's tiles and capture copy in them, the band and the
/// scratch. The models' display is bound on the calling thread while the
/// band draws.
///
/// @param list the frame's draws and its view
/// @param inputs what every band draws with
/// @param[in,out] band the band of the frame's bridge (bridge_split)
/// @param[in,out] renderer the renderer the band draws with: the frame's
///     settings, its composite the band's own
/// @param[in,out] supersample the band's buffers for units drawn finer
/// @param[in,out] debris_points the band's buffer for turned debris points
void draw_world_band(
    const WorldDrawList& list,
    const BandInputs& inputs,
    oa::present::model::BridgeBand& band,
    oa::present::model::ModelRenderer& renderer,
    oa::present::model::SupersampleScratch& supersample,
    std::vector<oa::formats::objects3d::FixedVector3>& debris_points
);

} // namespace oa::app

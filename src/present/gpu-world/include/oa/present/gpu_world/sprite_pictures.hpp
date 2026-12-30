// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A feature, an explosion or another sprite animation drawn from a
// truecolour picture in place of the palette frame the animation is
// showing. The picture's alpha is its own. The animation's durations still
// decide which frame is current. This writes into the canvas the caller
// already holds. No built-in renderer draws into a canvas so: Full 3D asks
// sprite_picture for the picture and draws it on the card.

#include "oa/formats/gaf.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/surface.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::present::gpu_world {

/// Longest edge of a canvas draw_sprite_frame will fill, in pixels.
/// A canvas past this, or past max_sprite_frame_pixels, is not drawn.
inline constexpr uint32_t max_sprite_frame_edge = 4096;

/// Most pixels one sprite canvas holds. The drawn result is at most this
/// many pixels, 16 MiB of packed bytes. A larger canvas is left unwritten.
inline constexpr uint64_t max_sprite_frame_pixels = 4ull * 1024ull * 1024ull;

/// Most canvas pixels per original pixel. This holds the 4. It is the range
/// truecolour terrain uses for texels per map pixel. A scale of 0 or past
/// this draws nothing.
inline constexpr uint32_t max_sprite_frame_scale = 4;

/// The animation frame a picture may replace, and the palette frame it
/// stands in for.
///
/// `name` is the sequence name, with no extension. `frame` is the frame the
/// original animation is showing. `palette_frame` supplies that frame's
/// size and hotspot. A frame of palette indices also supplies the pixels
/// drawn when no picture applies. A frame of 16-bit samples has no palette
/// indices: the caller passes the size and the hotspot and leaves the
/// samples empty. The fall-back does not draw that frame. A replacement
/// still uses the size and the hotspot.
struct SpriteSource {
    std::string_view name{};
    /// The animation's current frame, or -1 to ask only for an unframed picture.
    int32_t frame{0};
    const formats::gaf::RenderedFrame* palette_frame{};
};

/// Where the frame's hotspot lies on the canvas, in canvas pixels.
struct SpritePlace {
    int32_t x{};
    int32_t y{};
};

/// The picture under the sprite, packed red, green, blue, alpha, row by
/// row from the top, `width * height * 4` bytes. The draw writes into
/// these bytes and does not copy them.
struct SpriteCanvas {
    uint32_t width{};
    uint32_t height{};
    std::span<uint8_t> pixels{};
};

/// The picture installed for one frame of a sprite sequence, or an empty
/// picture when none applies.
///
/// `replacements` is true only when the picture that is drawing claims
/// programmable materials. Otherwise the lookup is not read. A name matches
/// with ASCII case and `\\` against `/` folded. An exact frame beats an
/// unframed picture. An unframed picture still matches when no exact frame
/// is installed. The query asks for no team, so a team picture does not
/// match. The result's bytes stay the lookup's until that picture is
/// replaced, removed or the lookup is cleared.
///
/// @param name the sequence name
/// @param frame the animation's current frame, or -1 for an unframed picture
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null reads nothing
/// @return the enhanced picture, or an empty picture when none applies
[[nodiscard]] materials::ResolvedTexture sprite_picture(
    std::string_view name, int32_t frame, bool replacements, const materials::Lookup* lookup
);

/// Draws one frame of a feature, an explosion or another sprite animation
/// into a canvas the caller already holds.
///
/// Only the sprite's pixels are written. The canvas is not copied. A whole
/// scale is canvas pixels per original pixel, from 1 to 4, the range
/// truecolour terrain uses for texels per map pixel. A scale of 0 or more
/// than 4 draws nothing. The sprite's box on the canvas is the palette
/// frame's width and height times the scale. The place is the hotspot in
/// canvas pixels, and the box's top-left is that place minus the origin
/// times the scale, so the hotspot stays on the same point of the picture
/// at every scale. Canvas pixel x of the box reads texel
/// x * (source width - 1) / (frame width * scale - 1), truncating, and the
/// same down. A one-pixel edge reads texel 0, and the last pixel reads the
/// last texel. A picture exactly the frame's size times the scale is drawn
/// texel for pixel, and at scale 1 nothing changes. The useful sizes are
/// the frame's size times 1, 2, 3 or 4. The picture's bytes are its own,
/// with no palette and no gamma.
///
/// The picture's alpha is how much of it covers the canvas pixel. Alpha 0
/// is left unwritten. Otherwise one denominator,
/// den = source alpha * 255 + canvas alpha * (255 - source alpha), gives
/// both results: the alpha is den / 255 and each colour channel is
/// (source * source alpha * 255 + canvas * canvas alpha * (255 - source
/// alpha)) / den. Every division truncates. Neither result can pass 255.
/// An opaque canvas pixel under an opaque texel becomes that texel.
///
/// When `replacements` is false, `lookup` is null, the lookup has no usable
/// rgba8 picture, or that picture's bytes are not its width times its height
/// times four, the palette frame is drawn instead. The palette fall-back
/// draws each palette pixel as a scale by scale block. A covered pixel is
/// the palette entry with `gamma` applied, opaque. An uncovered pixel is
/// left. The original art is the fallback. A frame of 16-bit samples is
/// not drawn by that fall-back: with no usable picture the canvas is left
/// unwritten.
///
/// The canvas is left unwritten, and the return is false, when `scale` is
/// 0 or greater than max_sprite_frame_scale; when the canvas has a zero
/// edge, an edge past max_sprite_frame_edge, more pixels than
/// max_sprite_frame_pixels, or a byte count other than its size times four;
/// when `palette_frame` is null or has a zero edge; or when no picture
/// applies and the palette frame's pixel or coverage count differs from
/// its size.
///
/// @param source the sequence, the animation's frame and the palette frame
/// @param place where the hotspot lies on the canvas
/// @param canvas the picture under the sprite, written in place
/// @param palette game palette, read only for a palette frame
/// @param gamma display gamma; 1 leaves a palette entry unchanged
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null reads the palette frame
/// @param scale canvas pixels per original pixel, from 1 to max_sprite_frame_scale
/// @return true when the frame was drawn into `canvas`
[[nodiscard]] bool draw_sprite_frame(
    const SpriteSource& source,
    SpritePlace place,
    SpriteCanvas canvas,
    const Palette& palette,
    float gamma,
    bool replacements,
    const materials::Lookup* lookup,
    uint32_t scale
);

} // namespace oa::present::gpu_world

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The effect draws both games share: a puff, a wake pixel, an explosion
// picture or a flash, appended to a frame in the order the caller hands
// them over. A ring, a bolt and a beam are records of the frame; the
// corners of a beam and the five lines of a bolt are worked out here so
// both backends draw the same shape.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/picture_use.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>

namespace oa::present::effects {

/// What one shared effect is. A fragment is not one of these: the caller
/// draws a fragment itself, in the same visit, so that it stays where the
/// visit put it.
enum class EffectKind : uint8_t {
    pixel,  ///< a square of one colour, and its place in the world
    sprite, ///< a picture
    flash,  ///< a picture that lights what is under it
};

/// A size and an opacity a caller applies to one picture. A picture that fades
/// with its age has the faded opacity here.
struct EffectStyle {
    float scale{1.F};
    float opacity{1.F};
    bool soft{};
};

/// EffectItem::style when the item has no row of EffectTables::styles.
inline constexpr uint32_t no_effect_style = ~uint32_t{0};

/// One effect a caller has already placed. A pixel's square is the caller's,
/// already clipped. A picture is `picture` or `packed`, whichever its file
/// holds. The members from `packed` on describe a picture of a game that
/// mixes its effects on a 16-bit device; left alone, the picture is copied
/// where `world` says, as Total Annihilation draws it.
struct EffectItem {
    EffectKind kind{};
    scene::FramePoint place{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    scene::FixedPoint world{};
    scene::Rgb color{};
    uint8_t palette_index{};
    const oa::formats::gaf::RenderedFrame* picture{};
    uint64_t key{};
    uint32_t style{no_effect_style};
    bool emissive{};
    bool surface_effect{};
    bool explosion{};
    /// The picture of a file that holds colours; `picture` is then null.
    const scene::PackedPicture* packed{};
    /// Which of the game's palettes an indexed picture takes its colours from.
    PictureUse use{PictureUse::feature};
    /// How strongly a fading picture covers what is under it, 255 the most.
    /// None copies the picture.
    std::optional<uint8_t> opacity{};
    /// The picture is mixed half and half with what is under it. A flash
    /// stays a flash.
    bool half{};
    /// The picture lies on the ground when the camera turns.
    bool terrain_decal{};
    /// Nothing of the picture shows past the map's edges.
    bool ends_with_map{};
    /// `world` is the picture's place in the world. A picture without one
    /// has only its `place` in the frame.
    bool in_world{true};
    /// The picture's name, as scene::SpriteDraw::name has it. It outlives the frame.
    const scene::PictureName* name{};
};

/// Where the two games' effect tables differ. A null palette means
/// EffectItem::color is already the colour to draw. `marked` is the mark a
/// game's 16-bit colour carries beside its colour.
struct EffectTables {
    const uint8_t* palette{};
    bool marked{};
    std::span<const EffectStyle> styles{};
};

/// Appends each item, in order, as a pixel square, a sprite, a blended sprite
/// or a lit sprite. A pixel also appends one ParticleDraw, in the same order
/// as the squares, so the two lists stay paired. A sprite or a flash appends
/// no particle; one with neither `picture` nor `packed` appends nothing.
/// A flash the caller does not want is left out of `items`.
///
/// @param frame the frame the draws are appended to
/// @param items the effects, already placed and clipped by the caller
/// @param tables the palette, the mark and the styles
void dispatch_effects(
    scene::Frame& frame, std::span<const EffectItem> items, const EffectTables& tables
);

/// One corner of a beam's quad, in frame pixels, with its place in the picture.
struct BeamCorner {
    float x{};
    float y{};
    float u{};
    float v{};
};

/// The four corners of a beam's quad, wound from the start's negative
/// half-height. The picture is sampled across its whole width and height.
///
/// @param from the segment's start, in frame pixels
/// @param to the segment's end
/// @param height the picture's height; half of it is the quad's half-width
/// @return the corners; a height below 2 leaves them on the segment
[[nodiscard]] std::array<BeamCorner, 4>
beam_corners(scene::FramePoint from, scene::FramePoint to, int32_t height);

/// The channels of a 4-4-4-4 texel, a byte each. Alpha is the highest nibble,
/// then red, green and blue. A colour is its nibble in the high half of the
/// byte; alpha runs from 0 to 255, so that a full nibble hides what is under it.
struct Widened4444 {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
};

/// Widens one 4-4-4-4 texel.
///
/// @param word the texel, alpha in the highest nibble
/// @return its channels
[[nodiscard]] inline Widened4444 widen_4444(uint16_t word) noexcept {
    return {
        static_cast<uint8_t>(((word >> 8) & 0x0fU) << 4),
        static_cast<uint8_t>(((word >> 4) & 0x0fU) << 4),
        static_cast<uint8_t>((word & 0x0fU) << 4),
        static_cast<uint8_t>(((word >> 12) & 0x0fU) * 17U)
    };
}

/// Draws one step of a bolt as five lines, through `stroke`. The offsets are
/// 0, then +1, -1, +2 and -2, on x when the step is steeper in y and on y
/// otherwise. The colours are the inner, the middle twice, then the outer twice.
///
/// @param a the step's start
/// @param b the step's end
/// @param inner the centre line's colour
/// @param middle the colour one pixel out
/// @param outer the colour two pixels out
/// @param stroke called as stroke(from, to, colour) for each of the five lines
template <class Stroke>
void draw_bolt_lines(
    scene::FramePoint a,
    scene::FramePoint b,
    scene::Rgb inner,
    scene::Rgb middle,
    scene::Rgb outer,
    Stroke&& stroke
) {
    const int64_t dx = int64_t{b.x} - a.x;
    const int64_t dy = int64_t{b.y} - a.y;
    const bool steep = std::abs(dx) < std::abs(dy);
    const scene::Rgb colours[]{inner, middle, middle, outer, outer};
    constexpr int offsets[]{0, 1, -1, 2, -2};
    for (int index = 0; index < 5; ++index) {
        scene::FramePoint from = a;
        scene::FramePoint to = b;
        if (steep) {
            from.x += offsets[index];
            to.x += offsets[index];
        } else {
            from.y += offsets[index];
            to.y += offsets[index];
        }
        stroke(from, to, colours[index]);
    }
}

/// Draws every step of a bolt. A span of fewer than two points draws nothing.
///
/// @param points the polyline, in frame pixels
/// @param inner the centre line's colour
/// @param middle the colour one pixel out
/// @param outer the colour two pixels out
/// @param stroke called as stroke(from, to, colour) for each line of each step
template <class Stroke>
void draw_bolt(
    std::span<const scene::PathPoint> points,
    scene::Rgb inner,
    scene::Rgb middle,
    scene::Rgb outer,
    Stroke&& stroke
) {
    for (std::size_t index = 1; index < points.size(); ++index) {
        draw_bolt_lines(points[index - 1].place, points[index].place, inner, middle, outer, stroke);
    }
}

} // namespace oa::present::effects

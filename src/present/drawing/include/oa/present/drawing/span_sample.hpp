// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Textured span sampling, written once for every game's software model
// draw. The pixel type is the caller's, and so is the way a texel is found
// and shaded: the caller passes those as small callable objects, which lets
// each game keep its own texture bounds, transparent index, shade rule and
// depth rule while the walk itself stays shared.
#pragma once

#include "oa/present/drawing/polygon.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::present::drawing {

/// Writes texels from a 64 KiB texture along a 16.16 (u, v) walk, with the
/// row of the texture held to its height by masking.
///
/// `RowShift` is 16 less the base-two logarithm of the texels in one row:
/// 9 for 128 texels per row, 10 for 64, 11 for 32 and 12 for 16, each over
/// the matching power-of-two height that fills 64 KiB.
///
/// @param[out] out `count` output pixels
/// @param texture 64 KiB texture
/// @param count number of texels; 0 writes nothing
/// @param u start column in 16.16
/// @param v start row in 16.16
/// @param du column step per texel in 16.16
/// @param dv row step per texel in 16.16
template <unsigned RowShift, typename Pixel>
void sample_texture_row_shifted(
    Pixel* out,
    const Pixel* texture,
    uint32_t count,
    uint32_t u,
    uint32_t v,
    uint32_t du,
    uint32_t dv
) noexcept {
    constexpr unsigned fixed_shift = 16;
    // Row index bits of v land at bit 16 + (16 - RowShift) of the offset.
    constexpr uint32_t row_mask = ~0u << (fixed_shift + 16 - RowShift);
    for (; count != 0; --count) {
        const uint32_t offset = (((v << (16 - RowShift)) & row_mask) + u) >> fixed_shift;
        v += dv;
        u += du;
        *out++ = texture[offset];
    }
}

/// Writes texels along a 16.16 (u, v) walk, finding each texel through
/// `address`, which is called as `address(u, v)` and returns one pixel.
///
/// @param[out] out `count` output pixels
/// @param address finds the texel at a 16.16 (u, v)
/// @param count number of texels; 0 writes nothing
/// @param u start column in 16.16
/// @param v start row in 16.16
/// @param du column step per texel in 16.16
/// @param dv row step per texel in 16.16
template <typename Pixel, typename Address>
void sample_texture_row_by_address(
    Pixel* out, Address address, uint32_t count, uint32_t u, uint32_t v, uint32_t du, uint32_t dv
) {
    for (; count != 0; --count) {
        *out++ = address(u, v);
        v += dv;
        u += du;
    }
}

/// The shade row a 16.16 shade value names: its whole part, in one byte.
constexpr uint8_t span_shade_level(uint32_t shade) noexcept {
    return static_cast<uint8_t>(shade >> 16);
}

/// Writes texels along a 16.16 (u, v) walk over a texture of `width` texels
/// per row, choosing the masked sampler for widths 16, 32, 64 and 128 and
/// finding every other width's texels through `address`, as
/// sample_texture_row_by_address does. With `repeat_narrower`, a 128-wide
/// texture is sampled again at 64 wide over the same pixels.
///
/// @param[out] out `count` output pixels
/// @param texture texture the masked samplers read, 64 KiB for those widths
/// @param width texels per row of the texture
/// @param address finds one texel of a texture of any other width
/// @param count number of texels; 0 writes nothing
/// @param u start column in 16.16
/// @param v start row in 16.16
/// @param du column step per texel in 16.16
/// @param dv row step per texel in 16.16
/// @param repeat_narrower sample a 128-wide texture again at 64 wide
template <typename Pixel, typename Address>
void sample_texture_row_for_width(
    Pixel* out,
    const Pixel* texture,
    int32_t width,
    Address address,
    uint32_t count,
    uint32_t u,
    uint32_t v,
    uint32_t du,
    uint32_t dv,
    bool repeat_narrower
) {
    switch (width) {
    case 16:
        sample_texture_row_shifted<12>(out, texture, count, u, v, du, dv);
        return;
    case 32:
        sample_texture_row_shifted<11>(out, texture, count, u, v, du, dv);
        return;
    case 64:
        sample_texture_row_shifted<10>(out, texture, count, u, v, du, dv);
        return;
    case 128:
        sample_texture_row_shifted<9>(out, texture, count, u, v, du, dv);
        if (repeat_narrower)
            sample_texture_row_shifted<10>(out, texture, count, u, v, du, dv);
        return;
    default:
        sample_texture_row_by_address(out, address, count, u, v, du, dv);
        return;
    }
}

/// How one textured span finds and shades its texels.
///
/// `Address` is called as `address(u, v)` with 16.16 coordinates and returns
/// the texel there; it may refuse a coordinate outside its texture in its
/// own way. `Shade` is called as `shade(texel, shade)` with the span's
/// current 16.16 shade value and returns the pixel to store.
template <typename Pixel, typename Address, typename Shade>
struct TexturedSpanSource {
    Address address{};         ///< finds one texel from 16.16 (u, v)
    Shade shade{};             ///< gives the pixel to store for a texel and shade value
    Pixel key{};               ///< transparent texel, when `skip_key` is set
    bool skip_key{};           ///< leave texels equal to `key` undrawn
    bool interpolate_shade{};  ///< step the shade across the span; without it the
                               ///< shade value stays at the left crossing
    bool refuse_equal_depth{}; ///< refuse a texel whose depth byte equals the stored
                               ///< one, instead of replacing it
};

/// Per-column steps of one textured span, in 16.16.
struct TexturedSpanSteps {
    uint32_t u{}, v{}, depth{}, shade{};
};

/// Works out a textured span's steps over its full width and clips it once.
///
/// `step` is called as `step(extent)` and returns the caller's rule for
/// turning a left-to-right difference into a per-column step, as the edge
/// walk's step rule does. When `clip` is set and the left crossing lies
/// before `clip_left`, the texture, depth and shade starts advance by the
/// skipped columns and the left crossing moves to `clip_left`; the right
/// crossing is then held to `clip_right`. A span with no width keeps its
/// crossings and gets zero steps.
///
/// @param[in,out] row span crossings, clipped in place when `clip` is set
/// @param clip_left first allowed column when clipping
/// @param clip_right first excluded column when clipping
/// @param clip whether to clip the span to those columns
/// @param step the caller's step rule for this span
/// @param interpolate_shade step the shade across the span; without it the
///     shade step is zero and the shade value stays at the left crossing
/// @return the span's per-column steps
template <typename Step>
TexturedSpanSteps step_and_clip_textured_span(
    PolygonSpanRow& row,
    int32_t clip_left,
    int32_t clip_right,
    bool clip,
    Step step,
    bool interpolate_shade
) {
    const auto extent = static_cast<int32_t>(uint32_t(row.right) - uint32_t(row.left));
    if (extent <= 0)
        return {};
    const auto divide = step(extent);
    const auto delta_step = [&](int32_t from, int32_t to) {
        return static_cast<uint32_t>(divide(static_cast<int32_t>(uint32_t(to) - uint32_t(from))));
    };
    TexturedSpanSteps steps{
        delta_step(row.left_u, row.right_u),
        delta_step(row.left_v, row.right_v),
        delta_step(row.left_depth, row.right_depth),
        interpolate_shade ? delta_step(row.left_shade, row.right_shade) : 0u
    };
    if (clip) {
        if (row.left < clip_left) {
            const auto skip = uint32_t(clip_left) - uint32_t(row.left);
            const auto advance = [skip](int32_t start, uint32_t delta) {
                return static_cast<int32_t>(uint32_t(start) + skip * delta);
            };
            row.left_u = advance(row.left_u, steps.u);
            row.left_v = advance(row.left_v, steps.v);
            row.left_depth = advance(row.left_depth, steps.depth);
            row.left_shade = advance(row.left_shade, steps.shade);
            row.left = clip_left;
        }
        row.right = std::min(row.right, clip_right);
    }
    return steps;
}

/// Samples one textured span of a projected face into a picture row.
///
/// The span's steps are worked out over its full width before clipping, as
/// the edge walk laid it out. When `clip` is set and the left crossing lies
/// before `clip_left`, the texture, depth and shade starts advance by the
/// skipped columns and the left crossing moves to `clip_left`; the right
/// crossing is then held to `clip_right`. With no depth plane every texel
/// that is not the transparent index lands.
///
/// @param[in,out] row span crossings, clipped in place when `clip` is set
/// @param[in,out] pixels row of the picture, indexed by picture column
/// @param[in,out] depth depth row of the picture, or null for no depth test
/// @param clip_left first allowed column when clipping
/// @param clip_right first excluded column when clipping
/// @param clip whether to clip the span to those columns
/// @param source how texels are found and shaded
/// @param step the caller's step rule for this span, as in
///     step_and_clip_textured_span
template <typename Pixel, typename Address, typename Shade, typename Step>
void sample_textured_span(
    PolygonSpanRow& row,
    Pixel* pixels,
    uint8_t* depth,
    int32_t clip_left,
    int32_t clip_right,
    bool clip,
    const TexturedSpanSource<Pixel, Address, Shade>& source,
    Step step
) {
    const auto steps = step_and_clip_textured_span(
        row, clip_left, clip_right, clip, step, source.interpolate_shade
    );
    const auto du = steps.u, dv = steps.v, dz = steps.depth, ds = steps.shade;
    uint32_t u = static_cast<uint32_t>(row.left_u), v = static_cast<uint32_t>(row.left_v),
             z = static_cast<uint32_t>(row.left_depth), s = static_cast<uint32_t>(row.left_shade);
    for (auto x = row.left; x < row.right; ++x, u += du, v += dv, z += dz, s += ds) {
        const auto d = static_cast<uint8_t>(z >> 16);
        if (depth && (depth[x] > d || (source.refuse_equal_depth && depth[x] == d)))
            continue;
        const auto sample = source.address(u, v);
        if (source.skip_key && sample == source.key)
            continue;
        pixels[x] = source.shade(sample, s);
        if (depth)
            depth[x] = d;
    }
}

} // namespace oa::present::drawing

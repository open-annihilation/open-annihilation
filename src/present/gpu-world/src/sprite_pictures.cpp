// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sprite animations sampled from a truecolour picture, or from the palette
// frame the animation is showing when no picture applies.
#include "oa/present/gpu_world/sprite_pictures.hpp"

#include "oa/present/gpu_world/texel.hpp"
#include "oa/present/surface/palette.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::present::gpu_world {
namespace {

/// Alpha of a covered palette pixel.
constexpr uint8_t covered_alpha = 255;

/// Reports whether a canvas is a size the drawer will fill.
///
/// @param canvas the picture under the sprite
/// @return true when its edges and byte count are within the limits
bool canvas_accepted(const SpriteCanvas& canvas) noexcept {
    if (canvas.width == 0 || canvas.height == 0 || canvas.width > max_sprite_frame_edge ||
        canvas.height > max_sprite_frame_edge)
        return false;
    if (static_cast<uint64_t>(canvas.width) > max_sprite_frame_pixels / canvas.height)
        return false;
    const uint64_t count = static_cast<uint64_t>(canvas.width) * canvas.height;
    if (count > max_sprite_frame_pixels)
        return false;
    return canvas.pixels.size() == count * texel_bytes;
}

/// Reports whether a lookup picture is rgba8 of the size it names.
///
/// @param picture the resolved picture
/// @return true when its bytes are width times height times four
bool usable_picture(const materials::Picture& picture) noexcept {
    if (picture.format != materials::PixelFormat::rgba8 || picture.width == 0 ||
        picture.height == 0)
        return false;
    constexpr uint64_t limit = std::numeric_limits<uint64_t>::max();
    if (picture.width > (limit / texel_bytes) / picture.height)
        return false;
    const uint64_t need = static_cast<uint64_t>(picture.width) * picture.height * texel_bytes;
    return picture.pixels.size() == need;
}

/// Reports whether a palette frame's samples match its size.
///
/// @param frame the animation's palette frame
/// @return true when both buffers hold width times height bytes
bool palette_readable(const formats::gaf::RenderedFrame& frame) noexcept {
    const uint64_t count = static_cast<uint64_t>(frame.width) * frame.height;
    return frame.pixels.size() == count && frame.coverage.size() == count;
}

/// The source texel a frame pixel samples, truncating.
///
/// Pixel `pos` of an edge of `dest` reads texel pos * (src - 1) / (dest - 1).
/// A one-pixel edge reads texel 0. The last pixel reads the last texel.
///
/// @param pos pixel along the box, below `dest`
/// @param dest box edge, at least 1
/// @param src picture edge, at least 1
/// @return the source texel
uint32_t source_texel(uint32_t pos, uint32_t dest, uint32_t src) noexcept {
    if (src <= 1 || dest <= 1)
        return 0;
    return static_cast<uint32_t>((static_cast<uint64_t>(pos) * (src - 1u)) / (dest - 1u));
}

/// Covers one canvas pixel with a straight-alpha texel.
///
/// Alpha 0 is left unwritten. One denominator,
/// den = source alpha * 255 + canvas alpha * (255 - source alpha), gives
/// the result alpha as den / 255 and each colour as
/// (source * source alpha * 255 + canvas * canvas alpha * (255 - source
/// alpha)) / den. Division truncates. Both are weighted means, so neither
/// passes 255.
///
/// @param dst the canvas pixel, four bytes
/// @param red source red
/// @param green source green
/// @param blue source blue
/// @param alpha source alpha
void composite(uint8_t* dst, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) noexcept {
    if (alpha == 0)
        return;
    const uint32_t under = dst[3];
    const uint32_t inverse = 255u - alpha;
    const uint32_t den = static_cast<uint32_t>(alpha) * 255u + under * inverse;
    const uint8_t source[3] = {red, green, blue};
    for (int channel = 0; channel < 3; ++channel) {
        const uint32_t mixed = static_cast<uint32_t>(source[channel]) * alpha * 255u +
                               static_cast<uint32_t>(dst[channel]) * under * inverse;
        dst[channel] = static_cast<uint8_t>(mixed / den);
    }
    dst[3] = static_cast<uint8_t>(den / 255u);
}

} // namespace

materials::ResolvedTexture sprite_picture(
    std::string_view name, int32_t frame, bool replacements, const materials::Lookup* lookup
) {
    if (!replacements || lookup == nullptr)
        return {};
    return lookup->texture(name, {}, frame, -1);
}

bool draw_sprite_frame(
    const SpriteSource& source,
    SpritePlace place,
    SpriteCanvas canvas,
    const Palette& palette,
    float gamma,
    bool replacements,
    const materials::Lookup* lookup,
    uint32_t scale
) {
    const formats::gaf::RenderedFrame* palette_frame = source.palette_frame;
    if (scale == 0 || scale > max_sprite_frame_scale || !canvas_accepted(canvas) ||
        palette_frame == nullptr || palette_frame->width == 0 || palette_frame->height == 0)
        return false;

    const materials::ResolvedTexture resolved =
        sprite_picture(source.name, source.frame, replacements, lookup);
    const bool replaced = resolved.enhanced && usable_picture(resolved.picture);
    if (!replaced && !palette_readable(*palette_frame))
        return false;

    const int64_t span = static_cast<int64_t>(scale);
    const int64_t left =
        static_cast<int64_t>(place.x) - static_cast<int64_t>(palette_frame->origin_x) * span;
    const int64_t top =
        static_cast<int64_t>(place.y) - static_cast<int64_t>(palette_frame->origin_y) * span;
    const uint32_t dest_width = static_cast<uint32_t>(palette_frame->width) * scale;
    const uint32_t dest_height = static_cast<uint32_t>(palette_frame->height) * scale;
    for (uint32_t y = 0; y < dest_height; ++y) {
        const int64_t row = top + static_cast<int64_t>(y);
        if (row < 0 || row >= static_cast<int64_t>(canvas.height))
            continue;
        for (uint32_t x = 0; x < dest_width; ++x) {
            const int64_t column = left + static_cast<int64_t>(x);
            if (column < 0 || column >= static_cast<int64_t>(canvas.width))
                continue;
            uint8_t* dst = canvas.pixels.data() + (static_cast<uint64_t>(row) * canvas.width +
                                                   static_cast<uint64_t>(column)) *
                                                      texel_bytes;
            if (replaced) {
                const uint32_t source_x = source_texel(x, dest_width, resolved.picture.width);
                const uint32_t source_y = source_texel(y, dest_height, resolved.picture.height);
                const uint8_t* texel =
                    resolved.picture.pixels.data() +
                    (static_cast<uint64_t>(source_y) * resolved.picture.width + source_x) *
                        texel_bytes;
                composite(dst, texel[0], texel[1], texel[2], texel[3]);
                continue;
            }
            const uint32_t palette_x = x / scale;
            const uint32_t palette_y = y / scale;
            const size_t offset = static_cast<size_t>(palette_y) * palette_frame->width + palette_x;
            if (palette_frame->coverage[offset] == 0)
                continue;
            const PaletteEntry& entry = palette.entries[palette_frame->pixels[offset]];
            composite(
                dst,
                gamma_channel(entry.r, gamma),
                gamma_channel(entry.g, gamma),
                gamma_channel(entry.b, gamma),
                covered_alpha
            );
        }
    }
    return true;
}

} // namespace oa::present::gpu_world

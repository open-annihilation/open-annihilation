// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/surface.hpp"

#include "oa/present/drawing/picture_plane.hpp"
#include "oa/present/drawing/surface.hpp"
#include "oa/present/surface/drawing_access.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace oa::present {

void init_surface(
    Surface& surface, int32_t width, int32_t height, int32_t pitch, uint8_t* pixels
) noexcept {
    drawing::init_surface(surface_drawing, surface, width, height, pitch, pixels);
}

void reset_clip(Surface& surface) noexcept {
    drawing::reset_clip(surface_drawing, surface);
}

Rect32 surface_clip(const Surface& surface) noexcept {
    return drawing::surface_clip(surface_drawing, surface);
}

void set_surface_clip(Surface& surface, const Rect32& clip) noexcept {
    drawing::set_surface_clip(surface_drawing, surface, clip);
}

SurfaceRows surface_band(const Surface& surface) noexcept {
    if ((surface.flags & OA_SURFACE_FLAG_BANDED) == 0)
        return {std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max()};
    return {surface.band_first_row, surface.band_end_row};
}

void set_surface_band(Surface& surface, int32_t first_row, int32_t end_row) noexcept {
    surface.band_first_row = first_row;
    surface.band_end_row = end_row;
    surface.flags |= OA_SURFACE_FLAG_BANDED;
}

void clear_surface_band(Surface& surface) noexcept {
    surface.flags &= ~OA_SURFACE_FLAG_BANDED;
}

void surface_from_sprite(Surface& surface, const Sprite& sprite) noexcept {
    drawing::surface_from_sprite(surface_drawing, surface, sprite);
}

SurfaceBuffer create_surface(int32_t width, int32_t height) {
    SurfaceBuffer buffer;
    (void)drawing::create_surface(surface_drawing, width, height, [&](std::size_t count) {
        buffer.pixels.assign(count, 0);
        buffer.surface.flags = 0;
        return std::pair{&buffer.surface, buffer.pixels.data()};
    });
    return buffer;
}

SpriteBuffer create_sprite(uint16_t width, uint16_t height) {
    SpriteBuffer buffer;
    (void)drawing::create_picture_plane(width, height, [&](std::size_t count) {
        buffer.pixels.assign(count, 0);
        return std::pair{&buffer.sprite, buffer.pixels.data()};
    });
    return buffer;
}

Palette palette_from_bytes(std::span<const uint8_t> bytes) noexcept {
    Palette palette{};
    const std::size_t count = std::min<std::size_t>(bytes.size() / 4, OA_PALETTE_COLORS);
    for (std::size_t i = 0; i < count; ++i) {
        palette.entries[i] =
            PaletteEntry{bytes[i * 4], bytes[i * 4 + 1], bytes[i * 4 + 2], bytes[i * 4 + 3]};
    }
    return palette;
}

void expand_to_rgb(
    const Surface& surface, const Palette& palette, uint8_t* rgb, std::size_t rgb_stride
) noexcept {
    if (surface.pixels == nullptr || rgb == nullptr) {
        return;
    }
    for (int32_t y = 0; y < surface.height; ++y) {
        const uint8_t* row = surface.pixels + static_cast<std::ptrdiff_t>(y) * surface.pitch;
        uint8_t* out = rgb + static_cast<std::size_t>(y) * rgb_stride;
        for (int32_t x = 0; x < surface.width; ++x) {
            const PaletteEntry& entry = palette.entries[row[x]];
            out[x * 3] = entry.r;
            out[x * 3 + 1] = entry.g;
            out[x * 3 + 2] = entry.b;
        }
    }
}

std::vector<uint8_t> to_rgb(const Surface& surface, const Palette& palette) {
    const auto w = static_cast<std::size_t>(std::max(surface.width, 0));
    const auto h = static_cast<std::size_t>(std::max(surface.height, 0));
    std::vector<uint8_t> rgb(w * h * 3);
    expand_to_rgb(surface, palette, rgb.data(), w * 3);
    return rgb;
}

} // namespace oa::present

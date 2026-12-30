// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software textures and the values a software renderer reports.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/base/bytes.hpp"

#include <array>
#include <cstring>
#include <limits>
#include <memory>

namespace oa::kingdoms::present::core {

namespace {

enum class TextureEncoding : uint32_t { rgb565 = 1, argb1555 = 2, argb4444 = 3, rgb332 = 4 };

/// Packs a direct colour sample into the software renderer's 1-5-5-5 layout.
uint16_t texture_colour(TextureEncoding encoding, uint32_t sample) {
    constexpr uint32_t alpha = 0x8000;
    constexpr uint32_t red_green_555 = 0x7fe0;
    constexpr uint32_t blue_555 = 0x1f;
    constexpr uint32_t red_444 = 0xf00;
    constexpr uint32_t green_444 = 0xf0;
    constexpr uint32_t blue_444 = 0xf;
    constexpr uint32_t red_332 = 0xe0;
    constexpr uint32_t green_332 = 0x1c;
    constexpr uint32_t blue_332 = 3;
    if (encoding == TextureEncoding::rgb565)
        return static_cast<uint16_t>(((sample >> 1) & red_green_555) | (sample & blue_555));
    if (encoding == TextureEncoding::argb4444)
        return static_cast<uint16_t>(
            (sample & alpha) | ((sample & red_444) << 3) | ((sample & green_444) << 2) |
            ((sample & blue_444) << 1)
        );
    return static_cast<uint16_t>(
        alpha | ((sample & red_332) << 7) | ((sample & green_332) << 5) | ((sample & blue_332) << 3)
    );
}

} // namespace

SoftwareTexture& render_build_texture(
    SoftwareTexture& texture,
    const PictureAccess& access,
    oa_ref32 source,
    uint32_t format,
    uint32_t width,
    uint32_t height,
    oa_ref32 palette,
    uint8_t copy_pixels
) {
    texture.width = width;
    texture.height = height;
    texture.format = format;
    texture.owns_pixels = copy_pixels != 0;
    if (!copy_pixels) {
        texture.samples = palette ? 0 : source;
        texture.indices = palette ? source : 0;
        texture.palette = palette;
        return texture;
    }

    constexpr uint32_t sample_bytes = sizeof(uint16_t);
    const uint32_t count = width * height;
    const uint32_t bytes = palette ? count : count * sample_bytes;
    auto pixels = std::make_unique<uint8_t[]>(bytes);
    const auto refer = require_hook(access.refer, "refer_texture_pixels", not_implemented);
    const auto resolve = require_hook(access.resolve, "resolve_texture_source", not_implemented);
    if (palette) {
        texture.samples = 0;
        texture.indices = refer(access.context, pixels.get());
        std::memcpy(pixels.get(), resolve(access.context, source), count);
        texture.palette = palette;
    } else {
        texture.indices = 0;
        texture.palette = 0;
        texture.samples = refer(access.context, pixels.get());
        const auto encoding = static_cast<TextureEncoding>(format);
        switch (encoding) {
        case TextureEncoding::argb1555:
            std::memcpy(pixels.get(), resolve(access.context, source), bytes);
            break;
        case TextureEncoding::rgb565:
        case TextureEncoding::argb4444:
        case TextureEncoding::rgb332: {
            const uint8_t* input = resolve(access.context, source);
            for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
                const auto offset = static_cast<uint32_t>(i) * sample_bytes;
                const uint32_t sample = encoding == TextureEncoding::rgb332
                                            ? input[i]
                                            : oa::base::bytes::load_le16(input + offset);
                oa::base::bytes::store_le16(
                    pixels.get() + offset, texture_colour(encoding, sample)
                );
            }
            break;
        }
        }
    }
    pixels.release();
    return texture;
}

void render_release_flagged_pair(const SoftwareTexture& texture, const PictureAccess& access) {
    if (texture.owns_pixels) {
        if (texture.indices)
            delete[] require_hook(access.resolve, "resolve_texture_indices", not_implemented)(
                access.context, texture.indices
            );
        if (texture.samples)
            delete[] require_hook(access.resolve, "resolve_texture_samples", not_implemented)(
                access.context, texture.samples
            );
    }
}

void render_set_texture_palette(SoftwareTexture& texture, oa_ref32 palette) noexcept {
    texture.palette = palette;
}

int32_t SoftwareBackend::query_value(int32_t selector) noexcept {
    constexpr int32_t maximum_width = 7;
    constexpr int32_t maximum_height = 8;
    constexpr int32_t minimum_width = 9;
    constexpr int32_t minimum_height = 10;
    constexpr int32_t maximum_aspect = 11;
    switch (selector) {
    case 3:
    case 5:
    case 6:
    case minimum_width:
    case minimum_height:
        return 1;
    case maximum_width:
    case maximum_height:
    case maximum_aspect:
        return std::numeric_limits<int32_t>::max();
    default:
        return 0;
    }
}

} // namespace oa::kingdoms::present::core

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fixed whole-picture effects. Each one is integer arithmetic on the
// picture's own bytes. Sharpen reads a copy of the picture it is about to
// change. That copy is kept for the process and resized only when the
// picture's byte count changes.

#include "oa/present/materials/picture_effects.hpp"

#include "oa/present/materials/lighting.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace oa::present::materials {
namespace {

uint8_t at(std::span<const uint8_t> pixels, uint32_t pitch, uint32_t x, uint32_t y, int channel) {
    const std::size_t offset = static_cast<std::size_t>(y) * pitch +
                               static_cast<std::size_t>(x) * bytes_per_pixel +
                               static_cast<std::size_t>(channel);
    return pixels[offset];
}

void put(
    std::span<uint8_t> pixels, uint32_t pitch, uint32_t x, uint32_t y, int channel, int value
) {
    const std::size_t offset = static_cast<std::size_t>(y) * pitch +
                               static_cast<std::size_t>(x) * bytes_per_pixel +
                               static_cast<std::size_t>(channel);
    pixels[offset] = static_cast<uint8_t>(std::clamp(value, 0, 255));
}

void apply_vignette(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch, int strength
) {
    const int64_t max_x = static_cast<int64_t>(width) - 1;
    const int64_t max_y = static_cast<int64_t>(height) - 1;
    const int64_t max2 = max_x * max_x + max_y * max_y;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            int keep = 255;
            if (max2 != 0) {
                const int64_t dx = static_cast<int64_t>(x) * 2 - max_x;
                const int64_t dy = static_cast<int64_t>(y) * 2 - max_y;
                const int64_t dist2 = dx * dx + dy * dy;
                // put clamps a negative product, so a keep below zero needs no separate floor.
                keep = static_cast<int>(255 - (static_cast<int64_t>(strength) * dist2) / max2);
            }
            for (int channel = 0; channel < 3; ++channel) {
                const int sample = at(pixels, pitch, x, y, channel);
                put(pixels, pitch, x, y, channel, sample * keep / 255);
            }
        }
    }
}

void apply_warm(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    int strength,
    bool cool
) {
    const int shift = strength * 40 / 255;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const int red = at(pixels, pitch, x, y, 0);
            const int blue = at(pixels, pitch, x, y, 2);
            if (cool) {
                put(pixels, pitch, x, y, 0, red - shift);
                put(pixels, pitch, x, y, 2, blue + shift);
            } else {
                put(pixels, pitch, x, y, 0, red + shift);
                put(pixels, pitch, x, y, 2, blue - shift);
            }
        }
    }
}

void apply_mono(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch, int strength
) {
    for (uint32_t y = 0; y != height; ++y) {
        for (uint32_t x = 0; x != width; ++x) {
            const int red = at(pixels, pitch, x, y, 0);
            const int green = at(pixels, pitch, x, y, 1);
            const int blue = at(pixels, pitch, x, y, 2);
            const int grey = (red * 77 + green * 150 + blue * 29) / 256;
            put(pixels, pitch, x, y, 0, red + (grey - red) * strength / 255);
            put(pixels, pitch, x, y, 1, green + (grey - green) * strength / 255);
            put(pixels, pitch, x, y, 2, blue + (grey - blue) * strength / 255);
        }
    }
}

void apply_sharpen(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    int strength,
    const std::vector<uint8_t>& original
) {
    const std::span<const uint8_t> source(original.data(), original.size());
    for (uint32_t y = 0; y != height; ++y) {
        for (uint32_t x = 0; x != width; ++x) {
            for (int channel = 0; channel != 3; ++channel) {
                const int centre = at(source, pitch, x, y, channel);
                const int left = x > 0 ? at(source, pitch, x - 1, y, channel) : centre;
                const int right = x + 1 < width ? at(source, pitch, x + 1, y, channel) : centre;
                const int up = y > 0 ? at(source, pitch, x, y - 1, channel) : centre;
                const int down = y + 1 < height ? at(source, pitch, x, y + 1, channel) : centre;
                const int average = (left + right + up + down) / 4;
                put(pixels, pitch, x, y, channel, centre + (centre - average) * strength / 255);
            }
        }
    }
}

bool picture_fits(
    std::span<const uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch
) {
    if (width == 0)
        return false;
    if (height == 0)
        return false;
    if (pitch < width * bytes_per_pixel)
        return false;
    const uint64_t rows = height;
    if (pitch != 0 && rows > pixels.size() / pitch)
        return false;
    return true;
}

} // namespace

void apply_picture_effects(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    const PictureEffectList& list
) {
    if (!list.present || list.count == 0)
        return;
    if (!picture_fits(pixels, width, height, pitch))
        return;
    const uint8_t count = std::min<uint8_t>(list.count, static_cast<uint8_t>(list.choices.size()));
    for (uint8_t index = 0; index < count; ++index) {
        const PictureEffectChoice& choice = list.choices[index];
        if (choice.strength == 0)
            continue;
        const int strength = choice.strength;
        switch (choice.effect) {
        case PictureEffect::vignette:
            apply_vignette(pixels, width, height, pitch, strength);
            break;
        case PictureEffect::warm:
            apply_warm(pixels, width, height, pitch, strength, false);
            break;
        case PictureEffect::cool:
            apply_warm(pixels, width, height, pitch, strength, true);
            break;
        case PictureEffect::mono:
            apply_mono(pixels, width, height, pitch, strength);
            break;
        case PictureEffect::sharpen: {
            const std::size_t bytes = static_cast<std::size_t>(height) * pitch;
            // One buffer for every sharpen. A later sharpen in the same list
            // copies the picture as the previous effect left it.
            static std::vector<uint8_t> original;
            if (original.size() != bytes)
                original.resize(bytes);
            std::memcpy(original.data(), pixels.data(), bytes);
            apply_sharpen(pixels, width, height, pitch, strength, original);
            break;
        }
        }
    }
}

bool rgba_has_colour(std::span<const uint8_t> bytes) noexcept {
    for (std::size_t index = 0; index + 4 <= bytes.size(); index += 4) {
        if ((bytes[index] | bytes[index + 1] | bytes[index + 2]) != 0)
            return true;
    }
    return false;
}

bool bound_picture_effects() noexcept {
    const Lookup* lookup = card_lookup();
    if (lookup == nullptr)
        return false;
    return lookup->picture_effects().present;
}

void apply_bound_picture_effects(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch
) {
    const Lookup* lookup = card_lookup();
    if (lookup == nullptr)
        return;
    const PictureEffectList list = lookup->picture_effects();
    apply_picture_effects(pixels, width, height, pitch, list);
}

void apply_asked_pack_effects(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch, bool asked
) {
    if (!asked)
        return;
    apply_bound_picture_effects(pixels, width, height, pitch);
}

} // namespace oa::present::materials

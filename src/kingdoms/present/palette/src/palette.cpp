// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Index-space blends for one Kingdoms picture, and the expansion of that
// picture onto a 16-bit frame.

#include "oa/kingdoms/present/palette.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::present::palette {
namespace {

constexpr uint8_t channel_mask = 0xF8;
constexpr int32_t red_shift = 7;
constexpr int32_t green_shift = 2;
constexpr int32_t blue_shift = 3;
constexpr uint16_t opaque_bit = 0x8000;
constexpr int32_t low_byte = 0xFF;
constexpr int32_t align_mask = 3;
constexpr int32_t align_step = 4;
constexpr int32_t build_x_shift = 1;
constexpr int32_t build_parameter_shift = 2;

void missing(const char* what) noexcept {
    std::fprintf(stderr, "palette %s\n", what);
    std::fflush(stderr);
    std::abort();
}

int32_t row_pitch(const IndexedPicture& picture) noexcept {
    return picture.pitch == 0 ? picture.width : picture.pitch;
}

const uint8_t* sized(const std::vector<uint8_t>& bytes, std::size_t size) noexcept {
    return bytes.size() == size ? bytes.data() : nullptr;
}

Set ramp_only(const Set* set) noexcept {
    Set out;
    if (set == nullptr)
        return out;
    out.ramp = set->ramp;
    out.colours = set->colours;
    return out;
}

uint8_t mix_build(const int32_t* noise, int32_t x, int32_t y, int32_t parameter) noexcept {
    const auto low = [](int32_t entry) noexcept { return entry & low_byte; };
    const int32_t from_y = low(noise[y & low_byte] + x);
    const int32_t from_x = low(noise[((parameter + x) >> build_x_shift) & low_byte] + y);
    const int32_t mixed =
        (low(noise[from_x]) + low(noise[from_y]) + (parameter >> build_parameter_shift)) & low_byte;
    return static_cast<uint8_t>((mixed & build_index_mask) + build_index_base);
}

void blend_row(
    BlendKind kind,
    uint8_t* destination,
    const uint8_t* source,
    int32_t width,
    uint8_t key,
    const uint8_t* table
) noexcept {
    for (int32_t x = 0; x < width; ++x) {
        const uint8_t sample = source[x];
        if (sample == key)
            continue;
        if (kind == BlendKind::alpha)
            destination[x] = table[static_cast<int32_t>(sample) * index_stride + destination[x]];
        else if (kind == BlendKind::shade)
            destination[x] = table
                [(static_cast<int32_t>(sample) - shade_row_origin) * index_stride + destination[x]];
        else
            destination[x] = table[destination[x]];
    }
}

} // namespace

uint16_t pack_sample(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    return static_cast<uint16_t>(
        ((red & channel_mask) << red_shift) | ((green & channel_mask) << green_shift) |
        (blue >> blue_shift)
    );
}

uint16_t pack_opaque(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    return static_cast<uint16_t>(opaque_bit | pack_sample(red, green, blue));
}

void pack_ramp(std::span<const uint8_t> colours, Ramp& ramp) {
    if (colours.size() != static_cast<std::size_t>(colour_count * 4))
        missing("ramp was given a palette that is not 256 colours");
    for (int32_t index = 0; index < colour_count; ++index) {
        const std::size_t at = static_cast<std::size_t>(index) * 4;
        ramp.samples[static_cast<std::size_t>(index)] =
            pack_sample(colours[at], colours[at + 1], colours[at + 2]);
    }
}

void bind(
    const formats::palette_sets::Palette& colours,
    const formats::palette_sets::TableSet& tables,
    Ramp& ramp,
    Set& set
) {
    pack_ramp(colours, ramp);
    set = {};
    set.ramp = ramp.samples.data();
    set.colours = colours.data();
    set.alpha = sized(tables.alpha, formats::palette_sets::alpha_bytes);
    set.shade = sized(tables.shade, formats::palette_sets::shade_bytes);
    set.light = sized(tables.light, formats::palette_sets::light_bytes);
    set.gray = sized(tables.gray, formats::palette_sets::gray_bytes);
    set.blue = sized(tables.blue, formats::palette_sets::blue_bytes);
}

Set tables_for(Asset asset, const Sources& sources) noexcept {
    switch (asset) {
    case Asset::display:
        if (sources.gameart == nullptr)
            return {};
        {
            Set out = *sources.gameart;
            out.opaque = false;
            return out;
        }
    case Asset::unit: {
        Set out = ramp_only(sources.side);
        if (sources.side != nullptr) {
            out.alpha = sources.side->alpha;
            out.shade = sources.side->shade;
            out.blue = sources.side->blue;
        }
        if (sources.gameart != nullptr) {
            out.light = sources.gameart->light;
            out.gray = sources.gameart->gray;
        }
        return out;
    }
    case Asset::map: {
        Set out = ramp_only(sources.kingdom);
        if (sources.kingdom != nullptr)
            out.gray = sources.kingdom->gray;
        return out;
    }
    case Asset::feature:
        return ramp_only(sources.features);
    case Asset::shadow:
    case Asset::effect:
        return ramp_only(sources.effects);
    case Asset::logo:
        return ramp_only(sources.logos);
    case Asset::cursor:
        return ramp_only(sources.cursors);
    case Asset::gui:
    case Asset::font: {
        Set out;
        if (sources.window != nullptr)
            out.colours = sources.window->colours;
        out.opaque = true;
        return out;
    }
    }
    return {};
}

void blend(
    BlendKind kind,
    IndexPlane& destination,
    const IndexPlane& source,
    IndexWindow window,
    int32_t dest_x,
    int32_t dest_y,
    uint8_t key,
    const uint8_t* table
) {
    const int32_t width = window.right - window.left + 1;
    const int32_t height = window.bottom - window.top + 1;
    if (width <= 0 || height <= 0)
        return;
    if (table == nullptr || destination.indices == nullptr || source.indices == nullptr)
        missing("blend has no table");
    const uint8_t* src = source.indices + window.top * source.pitch + window.left;
    uint8_t* dst = destination.indices + dest_y * destination.pitch + dest_x;
    for (int32_t y = 0; y < height; ++y) {
        blend_row(kind, dst, src, width, key, table);
        src += source.pitch;
        dst += destination.pitch;
    }
}

void remap(uint8_t* indices, int32_t pitch, int32_t width, int32_t height, const uint8_t* table) {
    if (width <= 0 || height <= 0)
        return;
    if (table == nullptr || indices == nullptr)
        missing("remap has no table");
    const bool grouped =
        (reinterpret_cast<uintptr_t>(indices) & static_cast<uintptr_t>(align_mask)) == 0 &&
        (width & align_mask) == 0;
    for (int32_t y = 0; y < height; ++y) {
        if (grouped) {
            for (int32_t x = width; x >= align_step; x -= align_step) {
                uint8_t* group = indices + (x - align_step);
                uint32_t word = 0;
                std::memcpy(&word, group, sizeof word);
                const uint8_t bytes[4] = {
                    table[word & low_byte],
                    table[(word >> 8) & low_byte],
                    table[(word >> 16) & low_byte],
                    table[(word >> 24) & low_byte],
                };
                std::memcpy(group, bytes, sizeof bytes);
            }
        } else {
            for (int32_t x = width; x > 0; --x)
                indices[x - 1] = table[indices[x - 1]];
        }
        indices += pitch;
    }
}

void rewrite_build(IndexedPicture& picture, std::span<const int32_t> noise, int32_t parameter) {
    if (picture.width <= 0 || picture.height <= 0)
        return;
    if (noise.size() != static_cast<std::size_t>(colour_count) || picture.indices == nullptr)
        missing("build rewrite was given a noise table that is not 256 entries");
    const int32_t pitch = row_pitch(picture);
    for (int32_t y = 0; y < picture.height; ++y) {
        uint8_t* row = picture.indices + y * pitch;
        for (int32_t x = 0; x < picture.width; ++x) {
            if (row[x] == picture.key)
                continue;
            row[x] = mix_build(noise.data(), x, y, parameter);
        }
    }
}

void expand(
    const IndexedPicture& picture, const uint16_t* ramp, surface::Frame& frame, int32_t x, int32_t y
) {
    if (picture.width <= 0 || picture.height <= 0)
        return;
    if (ramp == nullptr || picture.indices == nullptr)
        missing("expand has no ramp");
    const int32_t pitch = row_pitch(picture);
    for (int32_t row = 0; row < picture.height; ++row) {
        const uint8_t* indices = picture.indices + row * pitch;
        uint16_t* samples = frame.pixels() + (y + row) * frame.stride() + x;
        for (int32_t column = 0; column < picture.width; ++column) {
            if (indices[column] == picture.key)
                continue;
            samples[column] = ramp[indices[column]];
        }
    }
}

void expand_interface(
    const IndexedPicture& picture,
    std::span<const uint8_t> colours,
    surface::Frame& frame,
    int32_t x,
    int32_t y,
    const EntryColour* replacement
) {
    if (picture.width <= 0 || picture.height <= 0)
        return;
    if (colours.size() != static_cast<std::size_t>(colour_count * 4) || picture.indices == nullptr)
        missing("interface expand was given a palette that is not 256 colours");
    const int32_t pitch = row_pitch(picture);
    for (int32_t row = 0; row < picture.height; ++row) {
        const uint8_t* indices = picture.indices + row * pitch;
        uint16_t* samples = frame.pixels() + (y + row) * frame.stride() + x;
        for (int32_t column = 0; column < picture.width; ++column) {
            const uint8_t index = indices[column];
            if (index == picture.key) {
                samples[column] = transparent_sample;
                continue;
            }
            uint8_t red = colours[static_cast<std::size_t>(index) * 4];
            uint8_t green = colours[static_cast<std::size_t>(index) * 4 + 1];
            uint8_t blue = colours[static_cast<std::size_t>(index) * 4 + 2];
            if (replacement != nullptr && index == replacement->index) {
                red = replacement->red;
                green = replacement->green;
                blue = replacement->blue;
            }
            samples[column] = pack_opaque(red, green, blue);
        }
    }
}

} // namespace oa::kingdoms::present::palette

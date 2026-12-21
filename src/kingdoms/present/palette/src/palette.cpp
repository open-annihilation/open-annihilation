// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Index-space blends for one Kingdoms picture, and the expansion of that
// picture onto a 16-bit frame.

#include "oa/kingdoms/present/palette.hpp"

#include "oa/kingdoms/present/blit.hpp"

#include <climits>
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

// `limit` is the exclusive end of the bytes the surface owns.
bool storage_limit(
    int32_t bytes, int32_t width, int32_t height, int32_t pitch, int64_t& limit
) noexcept {
    if (bytes < 0 || pitch < 0 || width < 0 || height < 0)
        return false;
    if (bytes > 0) {
        limit = bytes;
        return true;
    }
    if (width == 0 || height == 0) {
        limit = 0;
        return true;
    }
    const int64_t rows_before = int64_t(height) - 1;
    if (pitch != 0 && rows_before > (INT64_MAX - width) / pitch)
        return false;
    limit = rows_before * pitch + width;
    return true;
}

bool box_inside(
    int32_t origin_x,
    int32_t origin_y,
    int32_t width,
    int32_t height,
    int32_t plane_width,
    int32_t plane_height
) noexcept {
    if (origin_x < 0 || origin_y < 0 || width <= 0 || height <= 0 || plane_width < 0 ||
        plane_height < 0)
        return false;
    const int64_t right = int64_t(origin_x) + width;
    const int64_t bottom = int64_t(origin_y) + height;
    return right <= plane_width && bottom <= plane_height;
}

bool walk_inside(
    int32_t pitch, int32_t origin_x, int32_t origin_y, int32_t width, int32_t height, int64_t limit
) noexcept {
    if (pitch < 0 || origin_x < 0 || origin_y < 0 || width <= 0 || height <= 0)
        return false;
    const int64_t last_x = int64_t(origin_x) + width - 1;
    const int64_t last_y = int64_t(origin_y) + height - 1;
    if (pitch != 0 && last_y > (INT64_MAX - last_x) / pitch)
        return false;
    const int64_t last = last_y * pitch + last_x;
    return last >= 0 && last < limit;
}

bool span_fits(
    int32_t pitch, int32_t x, int32_t y, int32_t columns, int32_t rows, int64_t limit
) noexcept {
    return walk_inside(pitch, x, y, columns, rows, limit);
}

uint8_t mapped(uint8_t sample, std::span<const uint8_t> table) noexcept {
    if (std::size_t(sample) >= table.size())
        return sample;
    return table[sample];
}

void blend_row(
    BlendKind kind,
    uint8_t* destination,
    const uint8_t* source,
    int32_t width,
    uint8_t key,
    std::span<const uint8_t> table
) noexcept {
    for (int32_t x = 0; x < width; ++x) {
        const uint8_t sample = source[x];
        if (sample == key)
            continue;
        if (kind == BlendKind::alpha) {
            const int64_t index = int64_t(sample) * index_stride + destination[x];
            if (index < 0 || uint64_t(index) >= table.size())
                continue;
            destination[x] = table[static_cast<std::size_t>(index)];
        } else if (kind == BlendKind::shade) {
            const int32_t row = int32_t(sample) - shade_row_origin;
            if (row < 0 || row >= static_cast<int32_t>(formats::palette_sets::ramp_rows))
                continue;
            const int64_t index = int64_t(row) * index_stride + destination[x];
            if (index < 0 || uint64_t(index) >= table.size())
                continue;
            destination[x] = table[static_cast<std::size_t>(index)];
        } else if (std::size_t(destination[x]) < table.size()) {
            destination[x] = table[destination[x]];
        }
    }
}

struct Visible {
    int32_t dest_x{};
    int32_t dest_y{};
    int32_t columns{};
    int32_t rows{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t pitch{};
};

// Shrinks `columns` so the first source row lies inside `limit`.
bool fit_columns(
    int32_t pitch, int32_t source_x, int32_t source_y, int32_t& columns, int64_t limit
) noexcept {
    if (pitch < 0 || source_x < 0 || source_y < 0 || columns <= 0)
        return false;
    if (pitch != 0 && int64_t(source_y) > INT64_MAX / pitch)
        return false;
    const int64_t row_base = int64_t(source_y) * pitch;
    if (row_base > limit - source_x)
        return false;
    const int64_t room = limit - row_base - source_x;
    if (room < columns)
        columns = static_cast<int32_t>(room);
    return columns > 0;
}

// Shrinks `rows` so the last column of the last row lies inside `limit`.
bool fit_rows(
    int32_t pitch, int32_t source_x, int32_t source_y, int32_t columns, int32_t& rows, int64_t limit
) noexcept {
    if (rows <= 0 || columns <= 0)
        return false;
    if (pitch == 0)
        return true;
    const int64_t last_x = int64_t(source_x) + columns - 1;
    if (last_x >= limit)
        return false;
    const int64_t room = limit - last_x;
    const int64_t max_row = (room - 1) / pitch;
    if (max_row < source_y)
        return false;
    const int64_t fit = max_row - source_y + 1;
    if (fit < rows)
        rows = static_cast<int32_t>(fit);
    return rows > 0;
}

bool frame_holds(
    const surface::Frame& frame, int32_t x, int32_t y, int32_t columns, int32_t rows
) noexcept {
    if (frame.stride() < 0 || x < 0 || y < 0 || columns <= 0 || rows <= 0)
        return false;
    const int64_t stride = frame.stride();
    const int64_t last_y = int64_t(y) + rows - 1;
    const int64_t last_x = int64_t(x) + columns - 1;
    if (stride != 0 && last_y > (INT64_MAX - last_x) / stride)
        return false;
    const int64_t first = int64_t(y) * stride + x;
    const int64_t last = last_y * stride + last_x;
    return first >= 0 && last >= first && last < frame.pixel_count();
}

bool clip_picture(
    const IndexedPicture& picture, const surface::Frame& frame, int32_t x, int32_t y, Visible& out
) noexcept {
    if (picture.width <= 0 || picture.height <= 0)
        return false;
    if (frame.width() <= 0 || frame.height() <= 0 || frame.pixel_count() <= 0 ||
        frame.pixels() == nullptr)
        return false;
    const int64_t origin_x = x;
    const int64_t origin_y = y;
    const int64_t picture_right = origin_x + picture.width;
    const int64_t picture_bottom = origin_y + picture.height;
    const int64_t left = origin_x > 0 ? origin_x : 0;
    const int64_t top = origin_y > 0 ? origin_y : 0;
    const int64_t right = picture_right < frame.width() ? picture_right : int64_t(frame.width());
    const int64_t bottom =
        picture_bottom < frame.height() ? picture_bottom : int64_t(frame.height());
    if (left >= right || top >= bottom)
        return false;
    const int32_t pitch = row_pitch(picture);
    if (pitch < 0)
        return false;
    int64_t limit = 0;
    if (!storage_limit(picture.bytes, picture.width, picture.height, pitch, limit))
        return false;
    const int32_t source_x = static_cast<int32_t>(left - origin_x);
    const int32_t source_y = static_cast<int32_t>(top - origin_y);
    int32_t columns = static_cast<int32_t>(right - left);
    int32_t rows = static_cast<int32_t>(bottom - top);
    if (!fit_columns(pitch, source_x, source_y, columns, limit))
        return false;
    if (!fit_rows(pitch, source_x, source_y, columns, rows, limit))
        return false;
    if (!frame_holds(frame, static_cast<int32_t>(left), static_cast<int32_t>(top), columns, rows))
        return false;
    out.dest_x = static_cast<int32_t>(left);
    out.dest_y = static_cast<int32_t>(top);
    out.columns = columns;
    out.rows = rows;
    out.source_x = source_x;
    out.source_y = source_y;
    out.pitch = pitch;
    return true;
}

bool offsets_fit_i32(const surface::Frame& frame, const Visible& visible) noexcept {
    const int64_t last_dest_y = int64_t(visible.dest_y) + visible.rows - 1;
    const int64_t stride = frame.stride();
    if (stride != 0 && last_dest_y > INT32_MAX / stride)
        return false;
    const int64_t dest_product = last_dest_y * stride;
    if (dest_product < INT32_MIN || dest_product > INT32_MAX)
        return false;
    const int64_t last_source_y = int64_t(visible.source_y) + visible.rows - 1;
    if (visible.pitch != 0 && last_source_y > (INT32_MAX - visible.source_x) / visible.pitch)
        return false;
    const int64_t source_product = last_source_y * visible.pitch + visible.source_x;
    return source_product >= INT32_MIN && source_product <= INT32_MAX;
}

void draw_software(
    const IndexedPicture& picture,
    const uint16_t* ramp,
    surface::Frame& frame,
    const Visible& visible
) {
    blit::Picture sprite;
    sprite.width = visible.pitch;
    sprite.height = picture.height;
    sprite.indices = picture.indices;
    sprite.ramp = ramp;
    blit::Draw draw;
    draw.dest_x = visible.dest_x;
    draw.dest_y = visible.dest_y;
    draw.dest_right = visible.dest_x + visible.columns;
    draw.dest_bottom = visible.dest_y + visible.rows;
    draw.source_x = visible.source_x;
    draw.source_y = visible.source_y;
    draw.source_right = visible.source_x + visible.columns;
    draw.keyed = true;
    draw.key = picture.key;
    draw.blend = blit::Blend::copy;
    if (offsets_fit_i32(frame, visible))
        blit::copy_picture(frame, sprite, draw);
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

int32_t team_colour_index(uint32_t index, uint32_t team, bool direct) noexcept {
    constexpr uint32_t clear_index = 9;
    constexpr uint32_t ramp_first = 16;
    constexpr uint32_t ramp_past = 32;
    if (index == clear_index || index >= ramp_past)
        return -1;
    uint32_t entry = index;
    if (index >= ramp_first) {
        entry = index + team * ramp_first;
        if (direct && entry >= formats::palette_sets::color_count)
            return -1;
    }
    return static_cast<int32_t>(entry);
}

void pack_ramp(std::span<const uint8_t> colours, Ramp& ramp) {
    if (colours.size() != formats::palette_sets::palette_bytes)
        missing("ramp was given a palette that is not 256 colours");
    for (int32_t index = 0; index < static_cast<int32_t>(formats::palette_sets::color_count);
         ++index) {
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
    std::span<const uint8_t> table
) {
    if (window.right < window.left || window.bottom < window.top)
        return;
    const int64_t width64 = int64_t(window.right) - int64_t(window.left) + 1;
    const int64_t height64 = int64_t(window.bottom) - int64_t(window.top) + 1;
    if (width64 <= 0 || height64 <= 0 || width64 > INT32_MAX || height64 > INT32_MAX)
        return;
    const int32_t width = static_cast<int32_t>(width64);
    const int32_t height = static_cast<int32_t>(height64);
    if (source.pitch < 0 || destination.pitch < 0)
        return;
    if (!box_inside(window.left, window.top, width, height, source.width, source.height))
        return;
    if (!box_inside(dest_x, dest_y, width, height, destination.width, destination.height))
        return;
    int64_t source_limit = 0;
    int64_t destination_limit = 0;
    if (!storage_limit(source.bytes, source.width, source.height, source.pitch, source_limit))
        return;
    if (!storage_limit(
            destination.bytes,
            destination.width,
            destination.height,
            destination.pitch,
            destination_limit
        ))
        return;
    if (!span_fits(source.pitch, window.left, window.top, width, height, source_limit))
        return;
    if (!span_fits(destination.pitch, dest_x, dest_y, width, height, destination_limit))
        return;
    if (table.empty() || destination.indices == nullptr || source.indices == nullptr)
        missing("blend has no table");
    const int64_t source_at = int64_t(window.top) * source.pitch + window.left;
    const int64_t destination_at = int64_t(dest_y) * destination.pitch + dest_x;
    const uint8_t* src = source.indices + source_at;
    uint8_t* dst = destination.indices + destination_at;
    for (int32_t y = 0; y < height; ++y) {
        blend_row(kind, dst, src, width, key, table);
        src += source.pitch;
        dst += destination.pitch;
    }
}

void remap(IndexPlane& plane, int32_t width, int32_t height, std::span<const uint8_t> table) {
    if (width <= 0 || height <= 0)
        return;
    if (plane.pitch < 0)
        return;
    if (!box_inside(0, 0, width, height, plane.width, plane.height))
        return;
    int64_t limit = 0;
    if (!storage_limit(plane.bytes, plane.width, plane.height, plane.pitch, limit))
        return;
    if (!span_fits(plane.pitch, 0, 0, width, height, limit))
        return;
    if (table.empty() || plane.indices == nullptr)
        missing("remap has no table");
    uint8_t* indices = plane.indices;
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
                    mapped(static_cast<uint8_t>(word & low_byte), table),
                    mapped(static_cast<uint8_t>((word >> 8) & low_byte), table),
                    mapped(static_cast<uint8_t>((word >> 16) & low_byte), table),
                    mapped(static_cast<uint8_t>((word >> 24) & low_byte), table),
                };
                std::memcpy(group, bytes, sizeof bytes);
            }
        } else {
            for (int32_t x = width; x > 0; --x)
                indices[x - 1] = mapped(indices[x - 1], table);
        }
        indices += plane.pitch;
    }
}

void rewrite_build(IndexedPicture& picture, std::span<const int32_t> noise, int32_t parameter) {
    if (picture.width <= 0 || picture.height <= 0)
        return;
    const int32_t pitch = row_pitch(picture);
    if (pitch < 0)
        return;
    int64_t limit = 0;
    if (!storage_limit(picture.bytes, picture.width, picture.height, pitch, limit))
        return;
    if (!span_fits(pitch, 0, 0, picture.width, picture.height, limit))
        return;
    if (noise.size() != formats::palette_sets::color_count || picture.indices == nullptr)
        missing("build rewrite was given a noise table that is not 256 entries");
    for (int32_t y = 0; y < picture.height; ++y) {
        uint8_t* row = picture.indices + int64_t(y) * pitch;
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
    Visible visible;
    if (!clip_picture(picture, frame, x, y, visible))
        return;
    if (ramp == nullptr || picture.indices == nullptr)
        missing("expand has no ramp");
    draw_software(picture, ramp, frame, visible);
}

void expand_interface(
    const IndexedPicture& picture,
    std::span<const uint8_t> colours,
    surface::Frame& frame,
    int32_t x,
    int32_t y,
    const EntryColour* replacement
) {
    Visible visible;
    if (!clip_picture(picture, frame, x, y, visible))
        return;
    if (colours.size() != formats::palette_sets::palette_bytes || picture.indices == nullptr)
        missing("interface expand was given a palette that is not 256 colours");
    uint16_t* pixels = frame.pixels();
    const int32_t stride = frame.stride();
    for (int32_t row = 0; row < visible.rows; ++row) {
        const int64_t source_at =
            (int64_t(visible.source_y) + row) * visible.pitch + visible.source_x;
        const int64_t dest_at = (int64_t(visible.dest_y) + row) * stride + visible.dest_x;
        const uint8_t* indices = picture.indices + source_at;
        uint16_t* samples = pixels + dest_at;
        for (int32_t column = 0; column < visible.columns; ++column) {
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

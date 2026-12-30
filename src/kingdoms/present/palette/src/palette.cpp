// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette selection and interface pictures.

#include "oa/kingdoms/present/palette.hpp"

#include <climits>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::present::palette {
namespace {

constexpr uint8_t channel_mask = 0xF8;
constexpr int32_t red_shift = 7;
constexpr int32_t green_shift = 2;
constexpr int32_t blue_shift = 3;
constexpr uint16_t opaque_bit = 0x8000;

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

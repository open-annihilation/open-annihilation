// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies and row commands.

#include "oa/kingdoms/present/core/render_core_02.hpp"

#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/present/drawing/rle.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace oa::kingdoms::present::core {
namespace {

namespace drawing = oa::present::drawing;

constexpr size_t pair_pixels = 2;
constexpr size_t group_pixels = 4;
constexpr int32_t tile_side = 32;

// Each transfer reads the whole group before writing it. An overlapping
// destination can change the input for the next group.
void copy_groups(uint8_t* out, const uint8_t* in, size_t width, size_t group) noexcept {
    std::span<const uint8_t> pixels(in, width);
    while (!pixels.empty()) {
        const size_t step = std::min(group, pixels.size());
        std::memmove(out, pixels.data(), step);
        pixels = pixels.subspan(step);
        out += step;
    }
}

void copy_rows(
    uint8_t* out,
    int32_t dst_pitch,
    const uint8_t* in,
    int32_t src_pitch,
    size_t width,
    int64_t rows,
    size_t group
) noexcept {
    for (int64_t y = 0; y < rows; ++y) {
        copy_groups(out + y * dst_pitch, in + y * src_pitch, width, group);
    }
}

// The length locates the next row. A nonempty row keeps supplying commands
// until the right edge, even when the next length lies inside a literal.
template <typename Draw>
bool expand_rows(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    Draw draw
) noexcept {
    if (area.y1 < 0) {
        return false;
    }
    size_t at = 0;
    for (int64_t y = 0; y <= area.y2; ++y) {
        drawing::detail::RowCommands row;
        if (!drawing::detail::find_row(stream, at, row)) {
            return false;
        }
        at = row.end;
        if (y < area.y1 || row.at == row.end) {
            continue;
        }
        auto bytes = stream.subspan(row.at);
        auto* out = drawing::pixel_at(dst, pitch, pos.x1, pos.y1) + (y - area.y1) * pitch;
        int64_t lead = std::max(area.x1, 0);
        int64_t left = static_cast<int64_t>(area.x2) - area.x1 + 1;
        while (left > 0) {
            if (bytes.empty()) {
                return false;
            }
            const uint8_t command = bytes.front();
            bytes = bytes.subspan(1);
            const bool skip = (command & drawing::detail::command_skip) != 0;
            const int64_t count = skip ? command >> drawing::detail::skip_count_shift
                                       : (command >> drawing::detail::run_count_shift) + 1;
            const auto hidden = std::min(lead, count);
            const auto shown = std::min(left, count - hidden);
            lead -= hidden;
            if (!skip) {
                const bool fill = (command & drawing::detail::command_fill) != 0;
                const size_t needed = fill ? 1 : static_cast<size_t>(hidden + shown);
                if (bytes.size() < needed) {
                    return false;
                }
                if (shown != 0) {
                    const auto* in = fill ? bytes.data() : bytes.data() + hidden;
                    draw(out, in, static_cast<size_t>(shown), fill);
                }
                bytes = bytes.subspan(needed);
            }
            out += shown;
            left -= shown;
        }
    }
    return true;
}

// A fill selects its source colour once. Blends still sample each destination.
template <typename Map>
auto mapped_run(Map map) noexcept {
    return [map](uint8_t* out, const uint8_t* in, size_t count, bool fill) {
        const uint8_t color = *in;
        for (size_t x = 0; x < count; ++x) {
            out[x] = map(fill ? color : in[x], out[x]);
        }
    };
}

} // namespace

void render_copy_rect_clipped(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept {
    const int32_t dx = std::max(x, 0);
    const int32_t dy = std::max(y, 0);
    const int64_t width = std::min<int64_t>(dst.width, static_cast<int64_t>(x) + src.width) - dx;
    const int64_t rows = std::min<int64_t>(dst.height, static_cast<int64_t>(y) + src.height) - dy;
    if (width <= 0 || rows <= 0) {
        return;
    }
    auto* out = drawing::pixel_at(access.pixels(dst), dst.pitch, dx, dy);
    const auto* in = drawing::pixel_at(access.pixels(src), src.pitch, dx - x, dy - y);
    const auto pixels = static_cast<size_t>(width);
    const bool aligned =
        reinterpret_cast<uintptr_t>(out) % group_pixels == 0 && pixels % group_pixels == 0;
    copy_rows(out, dst.pitch, in, src.pitch, pixels, rows, aligned ? group_pixels : 1);
}

void render_copy_rect_keyed(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y,
    uint8_t key
) noexcept {
    drawing::copy_surface_keyed(access, dst, src, x, y, key);
}

void render_copy_rect_region(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos
) noexcept {
    if (area.x2 < area.x1) {
        return;
    }
    const auto width = static_cast<size_t>(static_cast<int64_t>(area.x2) - area.x1 + 1);
    const auto rows = static_cast<int64_t>(area.y2) - area.y1 + 1;
    const size_t group = width % group_pixels == 0  ? group_pixels
                         : width % pair_pixels == 0 ? pair_pixels
                                                    : 1;
    auto* out = drawing::pixel_at(access.pixels(dst), dst.pitch, pos.x1, pos.y1);
    const auto* in = drawing::pixel_at(access.pixels(src), src.pitch, area.x1, area.y1);
    copy_rows(out, dst.pitch, in, src.pitch, width, rows, group);
}

void gui_blit_color_keyed_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key
) noexcept {
    drawing::copy_rect_keyed(access, dst, src, area, pos, key);
}

void render_copy_tile_block(
    const PictureAccess& access, PictureSurface& dst, int32_t x, int32_t y, const uint8_t* tile
) noexcept {
    auto* out = drawing::pixel_at(access.pixels(dst), dst.pitch, x, y);
    copy_rows(out, dst.pitch, tile, tile_side, tile_side, tile_side, group_pixels);
}

void render_copy_rect_region_lut(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::copy_rect_blended(access, dst, src, area, pos, key, table);
}

void render_process_block_ac464(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::remap_under_mask(access, dst, src, area, pos, key, table);
}

void render_process_block_ac7d2(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& pos,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::copy_rect_shaded(access, dst, src, area, pos, key, table, picture_light_ramp_base);
}

bool gui_blit_encoded_row_data(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area
) noexcept {
    return expand_rows(
        dst,
        pitch,
        pos,
        stream,
        area,
        [](uint8_t* out, const uint8_t* in, size_t count, bool fill) {
            if (fill) {
                std::memset(out, *in, count);
            } else {
                copy_groups(out, in, count, pair_pixels);
            }
        }
    );
}

bool render_expand_row_table(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept {
    return expand_rows(dst, pitch, pos, stream, area, mapped_run([table](uint8_t source, uint8_t) {
                           return table[source];
                       }));
}

bool render_expand_row_runs(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept {
    return expand_rows(
        dst, pitch, pos, stream, area, mapped_run([table](uint8_t source, uint8_t color) {
            return table[source * drawing::table_row_bytes + color];
        })
    );
}

bool render_process_block_ac65f(
    uint8_t* dst,
    int32_t pitch,
    const PictureRect& pos,
    std::span<const uint8_t> stream,
    const PictureRect& area,
    const uint8_t* table
) noexcept {
    return expand_rows(
        dst, pitch, pos, stream, area, mapped_run([table](uint8_t source, uint8_t color) {
            return table[(source - picture_light_ramp_base) * drawing::table_row_bytes + color];
        })
    );
}

namespace {

drawing::Plane<uint8_t> plane_of(const PictureAccess& access, const PictureSurface& surface) {
    return {access.pixels(surface), surface.pitch, surface.width, surface.height};
}

} // namespace

int32_t render_clip_line_bounds(
    int32_t width, int32_t height, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1
) noexcept {
    return drawing::clip_line_to_extent(width, height, x0, y0, x1, y1);
}

void render_draw_line_span(
    const PictureAccess& access,
    PictureSurface& surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t colour
) noexcept {
    drawing::fill_line(plane_of(access, surface), drawing::every_row(), x0, y0, x1, y1, colour);
}

void render_draw_line_span_lut(
    const PictureAccess& access,
    PictureSurface& surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    int32_t row,
    const uint8_t* table
) noexcept {
    drawing::remap_line(plane_of(access, surface), x0, y0, x1, y1, drawing::TableRow{table, row});
}

void render_xor_line_span(
    const PictureAccess& access,
    const PictureBitmap& bitmap,
    int32_t width,
    int32_t height,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t value
) noexcept {
    const drawing::Plane<uint8_t> plane{access.pixels(bitmap), bitmap.pitch, width, height};
    drawing::xor_line(plane, width, height, x0, y0, x1, y1, value);
}

int32_t util_clip_rect(uint16_t width, uint16_t height, PictureRect& segment) noexcept {
    return drawing::clip_segment_to_extent(width, height, segment);
}

void render_draw_rect_outline(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint8_t colour
) noexcept {
    drawing::outline_rect(plane_of(access, surface), drawing::every_row(), rect, colour);
}

void render_xor_rect_outline(
    const PictureAccess& access,
    const PictureBitmap& bitmap,
    int32_t width,
    int32_t height,
    const PictureRect& rect,
    uint8_t value
) noexcept {
    const drawing::Plane<uint8_t> plane{access.pixels(bitmap), bitmap.pitch, width, height};
    drawing::xor_rect_outline(plane, width, height, rect, value);
}

void render_fill_rect(
    const PictureAccess& access, PictureSurface& surface, const PictureRect& rect, uint8_t colour
) noexcept {
    drawing::fill_rect(plane_of(access, surface), rect, colour);
}

void render_xor_rect(
    const PictureAccess& access, const PictureBitmap& bitmap, const PictureRect& rect, uint8_t value
) noexcept {
    drawing::xor_rect(access.pixels(bitmap), bitmap.pitch, rect, value);
}

void render_apply_lut_rows(
    uint8_t* first, int32_t pitch, int32_t width, int32_t height, const uint8_t* table
) noexcept {
    drawing::remap_rows(first, pitch, width, height, drawing::TableRow{table, 0});
}

std::span<const std::string_view> pending_render_core_02() noexcept {
    static constexpr std::string_view pending[] = {
        "video_get_palette_field", // Read the display's text skip colour.
    };
    return pending;
}

} // namespace oa::kingdoms::present::core

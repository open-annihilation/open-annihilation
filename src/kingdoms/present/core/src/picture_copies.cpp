// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies and row commands.

#include "oa/kingdoms/present/core/picture_copies.hpp"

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

} // namespace oa::kingdoms::present::core

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/present/drawing/lines.hpp"

#include <span>

namespace oa::present::drawing {

inline constexpr int32_t shade_level_darkest = -32;
inline constexpr int32_t light_level_brightest = 31;

/// Clips a line before resolving its plane and applying the table row.
/// @param clip inclusive pixel bounds
/// @param line first and last pixels
/// @param row table row for unsigned palette indices
/// @param plane resolves the writable plane
/// @return 1 if visible, 0 otherwise
template <class Rect, class Resolve>
int32_t remap_clipped_line(const Rect& clip, Rect line, TableRow row, Resolve plane) noexcept {
    if (!clip_line_to_rect(clip, line.x1, line.y1, line.x2, line.y2))
        return 0;
    remap_line(plane(), line.x1, line.y1, line.x2, line.y2, row);
    return 1;
}

/// Visits the top, right, bottom and left edges, including both ends of each.
/// @param r inclusive pixel rectangle
/// @param draw receives the two endpoints of each edge in pixels
template <class Rect, class Draw>
void for_each_edge(const Rect& r, Draw draw) noexcept {
    draw(r.x1, r.y1, r.x2, r.y1);
    draw(r.x2, r.y1, r.x2, r.y2);
    draw(r.x1, r.y2, r.x2, r.y2);
    draw(r.x1, r.y1, r.x1, r.y2);
}

/// Remaps an indexed rectangle from right to left in each row.
/// @param plane writable destination
/// @param rect clipped inclusive pixel rectangle
/// @param table one entry per palette index
template <class Rect>
void remap_rect(const Plane<uint8_t>& plane, const Rect& rect, const uint8_t* table) noexcept {
    remap_rows(
        pixel_at(plane.pixels, plane.pitch, rect.x1, rect.y1),
        plane.pitch,
        rect.x2 - rect.x1 + 1,
        rect.y2 - rect.y1 + 1,
        TableRow{table, 0}
    );
}

/// Applies a level of shade or light using signed palette indices.
/// @param plane writable destination with the row spacing for this draw
/// @param rect clipped inclusive pixel rectangle
/// @param level negative for shade, otherwise light
/// @param shade darkening rows
/// @param light brightening rows
/// @param prefix bytes immediately before the selected table, if available
/// @return 0 if the table is absent, 1 otherwise
/// @quirk Negative indices read the previous row. With no prefix, those
///     pixels in row zero keep their old colour.
template <class Rect>
int32_t shade_rect(
    const Plane<uint8_t>& plane,
    const Rect& rect,
    int32_t level,
    const uint8_t* shade,
    const uint8_t* light,
    std::span<const uint8_t> prefix
) noexcept {
    const auto* table = level < 0 ? shade : light;
    if (!table)
        return 0;
    const int32_t row = level < 0 ? std::max(level, shade_level_darkest) - shade_level_darkest
                                  : std::min(level, light_level_brightest);
    const auto* lut = table + row * table_row_bytes;
    for (int32_t y = rect.y1; y <= rect.y2; ++y) {
        auto* p = pixel_at(plane.pixels, plane.pitch, rect.x1, y);
        for (int32_t x = rect.x1; x <= rect.x2; ++x, ++p) {
            const int32_t index = static_cast<int8_t>(*p);
            if (row != 0 || index >= 0)
                *p = lut[index];
            else if (static_cast<size_t>(-index) <= prefix.size())
                *p = prefix[prefix.size() - static_cast<size_t>(-index)];
        }
    }
    return 1;
}

/// Clears alternating bytes of each row within the backing storage.
/// @param plane writable destination
/// @param rect clipped inclusive pixel rectangle
/// @param phase even clears even sums of column and row
/// @param bytes available storage from the first pixel, including padding
/// @quirk A partial four-byte group at the right is completed unless the
///     final column itself starts a group.
template <class Rect>
void clear_checker(
    const Plane<uint8_t>& plane, const Rect& rect, int32_t phase, int64_t bytes
) noexcept {
    constexpr int64_t group = 4;
    const int64_t aligned = (int64_t(rect.x2) + group - 1) & -group;
    const int64_t end = std::max(aligned, int64_t(rect.x2) + 1);
    for (int64_t y = rect.y1; y <= rect.y2; ++y) {
        const int64_t row = y * plane.pitch;
        const int64_t first = rect.x1 + ((rect.x1 + y + phase) & 1);
        for (int64_t x = first; x < end; x += 2) {
            if (row + x >= 0 && row + x < bytes)
                plane.pixels[row + x] = 0;
        }
    }
}

} // namespace oa::present::drawing

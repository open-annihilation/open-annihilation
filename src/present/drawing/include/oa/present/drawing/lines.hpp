// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines, points, polylines, XOR rectangles and clipped fills over the
// caller's plane (copy.hpp). The pixel type is the plane's; a table draw
// reads its table through the policy the caller passes, so one walk serves
// palette pixels and wider samples alike. Rectangles are inclusive.
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/base/geometry.hpp"
#include "oa/present/drawing/access.hpp"
#include "oa/present/drawing/copy.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace oa::present::drawing {

namespace detail {

/// Signed 32-bit product (wrapping) and quotient.
/// @param a first factor
/// @param b second factor
/// @param divisor divisor; never zero on a path that reaches this
/// @return the wrapped product divided by `divisor`
[[nodiscard]] inline int32_t mul_div32(int32_t a, int32_t b, int32_t divisor) noexcept {
    const auto product = static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
    return product / divisor;
}

/// Subtracts screen coordinates with 32-bit wrap.
/// @param a first coordinate
/// @param b second coordinate
/// @return `a - b` wrapped to 32 bits
[[nodiscard]] inline int32_t wrapped_difference(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Whether a coordinate lies in the extent [0, limit).
/// @param value coordinate
/// @param limit extent size
/// @return true when `value` is a pixel of the extent
[[nodiscard]] inline bool in_extent(int32_t value, int32_t limit) noexcept {
    return 0 <= value && value < limit;
}

/// The Bresenham terms of an ordered segment: major and minor lengths and
/// the error steps.
struct LineSteps {
    int32_t major{};        ///< steps along the longer axis
    int32_t error{};        ///< starting error term
    int32_t minor_add{};    ///< 2*minor
    int32_t diagonal_add{}; ///< 2*minor - 2*major
    bool y_major{};         ///< whether the row axis is the longer one
};

/// Builds the Bresenham terms for non-negative axis lengths.
/// @param dx column length
/// @param dy row length
/// @return the terms
[[nodiscard]] inline LineSteps line_steps(int32_t dx, int32_t dy) noexcept {
    LineSteps s;
    int32_t major = dx;
    int32_t minor = dy;
    if (dy > dx) {
        s.y_major = true;
        major = dy;
        minor = dx;
    }
    s.major = major;
    s.minor_add = minor * 2;
    s.error = minor * 2 - major;
    s.diagonal_add = minor * 2 - major * 2;
    return s;
}

} // namespace detail

/// Clips a segment to the extent [0, width) x [0, height).
///
/// Endpoints outside are moved along the segment onto the nearest edge,
/// with the offsets computed from 64-bit products.
///
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param[in,out] x0 start column
/// @param[in,out] y0 start row
/// @param[in,out] x1 end column
/// @param[in,out] y1 end row
/// @return 0 when nothing remains, non-zero otherwise
[[nodiscard]] inline int32_t clip_line_to_extent(
    int32_t width, int32_t height, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1
) noexcept {
    int32_t result = 1;
    for (;;) {
        if (detail::in_extent(x0, width) && detail::in_extent(x1, width) &&
            detail::in_extent(y0, height) && detail::in_extent(y1, height)) {
            return result;
        }
        const int32_t dx = x1 - x0;
        if (dx < 0) {
            if (x0 < 0 || x1 >= width) {
                return 0;
            }
        } else if (x0 >= width || x1 < 0) {
            return 0;
        }
        const int32_t dy = y1 - y0;
        if (dy < 0) {
            if (y0 < 0 || y1 >= height) {
                return 0;
            }
        } else if (y0 >= height || y1 < 0) {
            return 0;
        }

        // Each end is moved onto the nearest edge in turn; only the far
        // end's move onto the last row raises the result.
        struct End {
            int32_t* x;
            int32_t* y;
            bool counts;
        };

        const End ends[] = {{&x0, &y0, false}, {&x1, &y1, true}};
        for (const End end : ends) {
            if (*end.x < 0) {
                *end.y += oa::base::geometry::mul_div(-*end.x, dy, dx);
                *end.x = 0;
            } else if (*end.x - width >= 0) {
                *end.y += oa::base::geometry::mul_div(-(*end.x - width + 1), dy, dx);
                *end.x = width - 1;
            }
            if (*end.y < 0) {
                *end.x += oa::base::geometry::mul_div(-*end.y, dx, dy);
                *end.y = 0;
            } else if (*end.y - height >= 0) {
                *end.x += oa::base::geometry::mul_div(-(*end.y - height + 1), dx, dy);
                *end.y = height - 1;
                if (end.counts) {
                    ++result;
                }
            }
        }
    }
}

/// Clips a segment held as a rectangle {x1, y1, x2, y2} to a 16-bit extent.
///
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param[in,out] segment start (x1, y1) and end (x2, y2)
/// @return 0 when nothing remains, non-zero otherwise
/// @quirk With y growing, the "entirely above" test reads only the low 16
///     bits of the end row (y2).
template <typename Rect>
[[nodiscard]] int32_t
clip_segment_to_extent(uint16_t width, uint16_t height, Rect& segment) noexcept {
    const int32_t w = width;
    const int32_t h = height;
    int32_t result = 1;
    auto scaled = [](int32_t a, int32_t b, int32_t divisor) {
        return divisor == 0 ? 0 : oa::base::geometry::mul_div(a, b, divisor);
    };
    for (;;) {
        if (detail::in_extent(segment.x1, w) && detail::in_extent(segment.x2, w) &&
            detail::in_extent(segment.y1, h) && detail::in_extent(segment.y2, h)) {
            return result;
        }
        const int32_t dx = segment.x2 - segment.x1;
        if (dx < 0) {
            if (segment.x1 < 0 || segment.x2 >= w) {
                return 0;
            }
        } else if (segment.x1 >= w || segment.x2 < 0) {
            return 0;
        }
        const int32_t dy = segment.y2 - segment.y1;
        if (dy < 0) {
            if (segment.y1 < 0 || segment.y2 >= h) {
                return 0;
            }
        } else if (segment.y1 >= h || static_cast<int16_t>(segment.y2) < 0) {
            return 0;
        }

        // Each end is moved onto the nearest edge in turn; only the far
        // end's move onto the last row raises the result.
        struct End {
            int32_t* x;
            int32_t* y;
            bool counts;
        };

        const End ends[] = {{&segment.x1, &segment.y1, false}, {&segment.x2, &segment.y2, true}};
        for (const End end : ends) {
            if (*end.x < 0) {
                *end.y += scaled(-*end.x, dy, dx);
                *end.x = 0;
            } else if (*end.x >= w) {
                *end.y += scaled(-(*end.x - w + 1), dy, dx);
                *end.x = w - 1;
            }
            if (*end.y < 0) {
                *end.x += scaled(-*end.y, dx, dy);
                *end.y = 0;
            } else if (*end.y >= h) {
                *end.x += scaled(-(*end.y - h + 1), dx, dy);
                *end.y = h - 1;
                if (end.counts) {
                    ++result;
                }
            }
        }
    }
}

/// Clips a segment to an inclusive clip rectangle.
///
/// Offsets come from 32-bit products that wrap.
///
/// @param clip inclusive clip rectangle
/// @param[in,out] x0 start column
/// @param[in,out] y0 start row
/// @param[in,out] x1 end column
/// @param[in,out] y1 end row
/// @return 1 when the segment is drawable, 0 when it lies outside
template <typename Rect>
[[nodiscard]] int32_t
clip_line_to_rect(const Rect& clip, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1) noexcept {
    const bool x_grows = x0 <= x1;
    const bool y_grows = y0 <= y1;
    const int32_t dx = x1 - x0;
    const int32_t dy = y1 - y0;
    if (x0 < clip.x1) {
        if (!x_grows || dx == 0) {
            return 0;
        }
        y0 += detail::mul_div32(clip.x1 - x0, dy, dx);
        x0 = clip.x1;
    }
    if (y0 < clip.y1) {
        if (!y_grows || dy == 0) {
            return 0;
        }
        x0 += detail::mul_div32(clip.y1 - y0, dx, dy);
        y0 = clip.y1;
    }
    if (clip.x2 < x0) {
        if (x_grows || dx == 0) {
            return 0;
        }
        y0 += detail::mul_div32(clip.x2 - x0, dy, dx);
        x0 = clip.x2;
    }
    if (clip.y2 < y0) {
        if (y_grows || dy == 0) {
            return 0;
        }
        x0 += detail::mul_div32(clip.y2 - y0, dx, dy);
        y0 = clip.y2;
    }
    if (x1 < clip.x1) {
        if (x_grows || dx == 0) {
            return 0;
        }
        y1 += detail::mul_div32(clip.x1 - x1, dy, dx);
        x1 = clip.x1;
    }
    if (y1 < clip.y1) {
        if (y_grows || dy == 0) {
            return 0;
        }
        x1 += detail::mul_div32(clip.y1 - y1, dx, dy);
        y1 = clip.y1;
    }
    if (clip.x2 < x1) {
        if (!x_grows || dx == 0) {
            return 0;
        }
        y1 += detail::mul_div32(clip.x2 - x1, dy, dx);
        x1 = clip.x2;
    }
    if (clip.y2 < y1) {
        if (!y_grows || dy == 0) {
            return 0;
        }
        x1 += detail::mul_div32(clip.y2 - y1, dx, dy);
        y1 = clip.y2;
    }
    return 1;
}

/// Clamps an inclusive rectangle to an inclusive clip rectangle.
///
/// @param clip inclusive clip rectangle
/// @param[in,out] rect rectangle to clamp; unchanged when wholly outside
/// @param reject_absent_right when true, a right edge of -1 is rejected
/// @return true when a non-empty rectangle remains
template <typename Rect>
[[nodiscard]] bool
clip_rect(const Rect& clip, Rect& rect, bool reject_absent_right = false) noexcept {
    if (reject_absent_right && rect.x2 == -1) {
        return false;
    }
    if (clip.x1 > rect.x2 || rect.x1 > clip.x2 || clip.y1 > rect.y2 || rect.y1 > clip.y2) {
        return false;
    }
    rect.x1 = std::max(rect.x1, clip.x1);
    rect.y1 = std::max(rect.y1, clip.y1);
    rect.x2 = std::min(rect.x2, clip.x2);
    rect.y2 = std::min(rect.y2, clip.y2);
    return rect.x1 <= rect.x2 && rect.y1 <= rect.y2;
}

/// The sides of an exclusive clip rectangle a point lies outside.
inline constexpr uint32_t clip_left_side = 1;   ///< left of the clip
inline constexpr uint32_t clip_right_side = 2;  ///< at or right of the clip
inline constexpr uint32_t clip_top_side = 4;    ///< above the clip
inline constexpr uint32_t clip_bottom_side = 8; ///< at or below the clip

/// Returns the sides of the exclusive clip outside which a point lies.
/// For inclusive 32-bit maxima, widen before adding one to each maximum
/// so the exclusive edges can reach INT32_MAX + 1.
///
/// @param left clip left edge; points on it are inside
/// @param top clip top edge; points on it are inside
/// @param right clip right edge; points on it are outside
/// @param bottom clip bottom edge; points on it are outside
/// @param x column in pixels
/// @param y row in pixels
/// @return the clip_*_side bits
[[nodiscard]] inline uint32_t clip_outcode(
    int32_t left, int32_t top, int64_t right, int64_t bottom, int32_t x, int32_t y
) noexcept {
    uint32_t code = 0;
    if (x < left)
        code = clip_left_side;
    else if (x >= right)
        code = clip_right_side;
    if (y < top)
        code |= clip_top_side;
    else if (y >= bottom)
        code |= clip_bottom_side;
    return code;
}

namespace detail {

/// Rounds the ratio, product and sum separately to double, then truncates.
///
/// @param edge clip edge coordinate
/// @param x segment start on the moving axis
/// @param u segment end on the moving axis
/// @param y segment start on the other axis
/// @param v segment end on the other axis
/// @return the other axis coordinate where the segment crosses the edge
[[nodiscard]] inline int32_t
clip_intersection(int32_t edge, int32_t x, int32_t u, int32_t y, int32_t v) noexcept {
    const double ratio = double(wrapped_difference(edge, x)) / wrapped_difference(u, x);
    const volatile double offset = ratio * wrapped_difference(v, y);
    return oa::base::game_math::truncate_low32(offset + y);
}

} // namespace detail

/// Clips a segment to an exclusive clip rectangle, moving the first
/// outside endpoint first.
///
/// @param left clip left edge; points on it are inside
/// @param top clip top edge; points on it are inside
/// @param right clip right edge; points on it are outside
/// @param bottom clip bottom edge; points on it are outside
/// @param[in,out] x first column in pixels
/// @param[in,out] y first row in pixels
/// @param[in,out] u last column in pixels
/// @param[in,out] v last row in pixels
/// @return true if the segment is rejected, possibly after moving an endpoint
[[nodiscard]] inline bool clip_segment_outcode(
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    int32_t& x,
    int32_t& y,
    int32_t& u,
    int32_t& v
) noexcept {
    auto first = clip_outcode(left, top, right, bottom, x, y);
    auto last = clip_outcode(left, top, right, bottom, u, v);
    while (first || last) {
        if (first & last)
            return true;
        const auto side = first ? first : last;
        int32_t column, row;
        if (side & (clip_left_side | clip_right_side)) {
            column = (side & clip_left_side) ? left : detail::wrapped_difference(right, 1);
            row = detail::clip_intersection(column, x, u, y, v);
        } else {
            row = (side & clip_top_side) ? top : detail::wrapped_difference(bottom, 1);
            column = detail::clip_intersection(row, y, v, x, u);
        }
        if (first) {
            x = column;
            y = row;
            first = clip_outcode(left, top, right, bottom, x, y);
        } else {
            u = column;
            v = row;
            last = clip_outcode(left, top, right, bottom, u, v);
        }
    }
    return false;
}

/// Clips a segment to the plane extent, then fills it (both ends included).
///
/// Rows outside `band` are stepped over without a write.
///
/// @param plane destination plane
/// @param band rows the draw may change
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param colour line colour
template <typename Pixel>
void fill_line(
    const Plane<Pixel>& plane,
    Rows band,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    Pixel colour
) noexcept {
    if (clip_line_to_extent(plane.width, plane.height, x0, y0, x1, y1) == 0) {
        return;
    }
    const auto in_band = [&band](int32_t y) { return y >= band.first && y < band.end; };
    const int32_t pitch = plane.pitch;
    int32_t dx = x1 - x0;
    if (dx == 0) {
        int32_t top = y0;
        int32_t count = y1 - y0;
        if (count < 0) {
            count = -count;
            top = y1;
        }
        const int32_t first = std::max(top, band.first);
        const int32_t last = std::min(top + count, band.end - 1);
        if (first > last) {
            return;
        }
        Pixel* p = pixel_at(plane.pixels, pitch, x0, first);
        for (int32_t y = first; y <= last; ++y, p = step_bytes(p, pitch)) {
            *p = colour;
        }
        return;
    }
    if (dx < 0) {
        dx = -dx;
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    int32_t dy = y1 - y0;
    if (dy == 0) {
        if (!in_band(y0)) {
            return;
        }
        Pixel* p = pixel_at(plane.pixels, pitch, x0, y0);
        for (int32_t i = 0; i <= dx; ++i) {
            p[i] = colour;
        }
        return;
    }
    int32_t step = pitch;
    int32_t row_step = 1;
    if (dy < 0) {
        dy = -dy;
        step = -pitch;
        row_step = -1;
    }
    const detail::LineSteps s = detail::line_steps(dx, dy);
    int32_t error = s.error;
    Pixel* p = pixel_at(plane.pixels, pitch, x0, y0);
    int32_t y = y0;
    for (int32_t i = 0; i <= s.major; ++i) {
        if (in_band(y)) {
            *p = colour;
        }
        if (s.y_major) {
            p = step_bytes(p, step);
            y += row_step;
            if (error >= 0) {
                error += s.diagonal_add;
                ++p;
            } else {
                error += s.minor_add;
            }
        } else {
            ++p;
            if (error >= 0) {
                error += s.diagonal_add;
                p = step_bytes(p, step);
                y += row_step;
            } else {
                error += s.minor_add;
            }
        }
    }
}

/// The table policy of a table line: one row of a 256-wide table.
struct TableRow {
    const uint8_t* table{}; ///< the table
    int32_t row{};          ///< row the line reads

    /// Maps one pixel through the row.
    /// @param pixel pixel before the remap
    /// @return the remapped pixel
    [[nodiscard]] uint8_t apply(uint8_t pixel) const noexcept {
        return table[static_cast<std::ptrdiff_t>(row) * table_row_bytes + pixel];
    }
};

/// Remaps the pixels along an unclipped segment through a table policy.
///
/// The policy maps one destination pixel to its new value; TableRow is
/// the policy for a 256-wide table.
///
/// @param plane destination plane
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param policy the table policy
/// @quirk The vertical case addresses rows by width rather than pitch, and
///     the sloped cases never advance x the way fill_line does (x-major
///     lines stay in one column; y-major lines drift left).
template <typename Policy>
void remap_line(
    const Plane<uint8_t>& plane, int32_t x0, int32_t y0, int32_t x1, int32_t y1, Policy policy
) noexcept {
    const int32_t pitch = plane.pitch;
    int32_t dx = x1 - x0;
    if (dx == 0) {
        int32_t top = y0;
        int32_t count = y1 - y0;
        if (count < 0) {
            count = -count;
            top = y1;
        }
        uint8_t* p = pixel_at(plane.pixels, plane.width, x0, top);
        for (int32_t i = 0; i <= count; ++i, p += pitch) {
            *p = policy.apply(*p);
        }
        return;
    }
    if (dx < 0) {
        dx = -dx;
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    int32_t dy = y1 - y0;
    if (dy == 0) {
        uint8_t* p = pixel_at(plane.pixels, pitch, x0, y0);
        for (int32_t i = 0; i <= dx; ++i) {
            p[i] = policy.apply(p[i]);
        }
        return;
    }
    int32_t step = pitch;
    if (dy < 0) {
        dy = -dy;
        step = -pitch;
    }
    const detail::LineSteps s = detail::line_steps(dx, dy);
    int32_t error = s.error;
    uint8_t* p = pixel_at(plane.pixels, pitch, x0, y0);
    for (int32_t i = 0; i <= s.major; ++i) {
        *p = policy.apply(*p);
        if (s.y_major) {
            p += step;
            if (error >= 0) {
                error += s.diagonal_add;
            } else {
                error += s.minor_add;
                --p;
            }
        } else if (error >= 0) {
            error += s.diagonal_add;
            p += step;
        } else {
            error += s.minor_add;
        }
    }
}

/// XORs a value along a segment of a plane, clipped to an extent.
///
/// @param plane destination plane
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param x0 start column
/// @param y0 start row
/// @param x1 end column
/// @param y1 end row
/// @param value XOR mask
template <typename Pixel>
void xor_line(
    const Plane<Pixel>& plane,
    int32_t width,
    int32_t height,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    Pixel value
) noexcept {
    if (clip_line_to_extent(width, height, x0, y0, x1, y1) == 0) {
        return;
    }
    const int32_t pitch = plane.pitch;
    int32_t dx = x1 - x0;
    if (dx == 0) {
        int32_t top = y0;
        int32_t count = y1 - y0;
        if (count < 0) {
            count = -count;
            top = y1;
        }
        Pixel* p = pixel_at(plane.pixels, pitch, x0, top);
        for (int32_t i = 0; i <= count; ++i, p = step_bytes(p, pitch)) {
            *p ^= value;
        }
        return;
    }
    if (dx < 0) {
        dx = -dx;
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    int32_t dy = y1 - y0;
    if (dy == 0) {
        Pixel* p = pixel_at(plane.pixels, pitch, x0, y0);
        for (int32_t i = 0; i <= dx; ++i) {
            p[i] ^= value;
        }
        return;
    }
    int32_t step = pitch;
    if (dy < 0) {
        dy = -dy;
        step = -pitch;
    }
    const detail::LineSteps s = detail::line_steps(dx, dy);
    int32_t error = s.error;
    Pixel* p = pixel_at(plane.pixels, pitch, x0, y0);
    for (int32_t i = 0; i <= s.major; ++i) {
        *p ^= value;
        if (s.y_major) {
            p = step_bytes(p, step + static_cast<int32_t>(sizeof(Pixel)));
            if (error >= 0) {
                error += s.diagonal_add;
            } else {
                error += s.minor_add;
                --p;
            }
        } else {
            ++p;
            if (error >= 0) {
                error += s.diagonal_add;
                p = step_bytes(p, step);
            } else {
                error += s.minor_add;
            }
        }
    }
}

/// Fills an inclusive, already clipped rectangle of a plane.
///
/// A non-positive width draws nothing.
///
/// @param plane destination plane
/// @param rect inclusive rectangle inside the plane
/// @param colour fill colour
/// @quirk Rows run as a do-while over y2 - y1, so an inverted rectangle
///     still fills its first row.
template <typename Pixel, typename Rect>
void fill_rect(const Plane<Pixel>& plane, const Rect& rect, Pixel colour) noexcept {
    const int32_t width = rect.x2 - rect.x1 + 1;
    if (width <= 0) {
        return;
    }
    Pixel* p = pixel_at(plane.pixels, plane.pitch, rect.x1, rect.y1);
    int32_t rows = rect.y2 - rect.y1;
    do {
        for (int32_t i = 0; i < width; ++i) {
            p[i] = colour;
        }
        p = step_bytes(p, plane.pitch);
        --rows;
    } while (rows >= 0);
}

/// XORs every pixel of an inclusive rectangle of a byte plane.
///
/// @param pixels first pixel of the plane
/// @param pitch bytes from one row to the next; the bitmap pitch
/// @param rect inclusive rectangle; not clipped
/// @param value XOR mask
/// @quirk The row offset is a 16-bit multiply that keeps the high half of
///     y, and an inverted rectangle still XORs its first row.
template <typename Rect>
void xor_rect(uint8_t* pixels, int32_t pitch, const Rect& rect, uint8_t value) noexcept {
    const auto y = static_cast<uint32_t>(rect.y1);
    const uint32_t low = (y * static_cast<uint32_t>(pitch)) & 0xFFFFu;
    const uint32_t offset = (y & 0xFFFF0000u) | low;
    uint8_t* p = pixels + offset + rect.x1;
    const int32_t width = rect.x2 - rect.x1 + 1;
    int32_t rows = rect.y2 - rect.y1;
    do {
        for (int32_t i = 0; i < width; ++i) {
            p[i] ^= value;
        }
        p += pitch;
        --rows;
    } while (rows >= 0);
}

/// Draws the four edges of an inclusive rectangle, each clipped to the
/// plane extent.
///
/// @param plane destination plane
/// @param band rows the draw may change
/// @param rect inclusive rectangle
/// @param colour edge colour
template <typename Pixel, typename Rect>
void outline_rect(const Plane<Pixel>& plane, Rows band, const Rect& rect, Pixel colour) noexcept {
    fill_line(plane, band, rect.x1, rect.y1, rect.x2, rect.y1, colour);
    fill_line(plane, band, rect.x1, rect.y2, rect.x2, rect.y2, colour);
    fill_line(plane, band, rect.x1, rect.y1, rect.x1, rect.y2, colour);
    fill_line(plane, band, rect.x2, rect.y1, rect.x2, rect.y2, colour);
}

/// XORs the edges of an inclusive rectangle, visiting each corner once.
///
/// @param plane destination plane
/// @param width extent width in pixels
/// @param height extent height in rows
/// @param rect inclusive rectangle
/// @param value XOR mask
template <typename Pixel, typename Rect>
void xor_rect_outline(
    const Plane<Pixel>& plane, int32_t width, int32_t height, const Rect& rect, Pixel value
) noexcept {
    xor_line(plane, width, height, rect.x1, rect.y1, rect.x2, rect.y1, value);
    xor_line(plane, width, height, rect.x1, rect.y2, rect.x2, rect.y2, value);
    xor_line(plane, width, height, rect.x1, rect.y1 + 1, rect.x1, rect.y2 - 1, value);
    xor_line(plane, width, height, rect.x2, rect.y1 + 1, rect.x2, rect.y2 - 1, value);
}

/// Remaps a block of rows through a table policy, right to left.
///
/// @param[in,out] first first pixel of the block
/// @param pitch bytes between rows
/// @param width row width in pixels; non-positive does nothing
/// @param height number of rows; non-positive does nothing
/// @param policy the table policy
template <typename Policy>
void remap_rows(
    uint8_t* first, int32_t pitch, int32_t width, int32_t height, Policy policy
) noexcept {
    uint8_t* row = first;
    for (int32_t y = 0; y < height; ++y, row += pitch) {
        for (int32_t x = width - 1; x >= 0; --x) {
            row[x] = policy.apply(row[x]);
        }
    }
}

/// Draws a segment clipped to an exclusive clip rectangle, in samples.
///
/// The walk starts at the first pixel and steps the longer axis, taking
/// the diagonal when its error term reaches zero.
///
/// @param pixels first sample of the frame
/// @param stride samples from one row to the next
/// @param left clip left edge; points on it are inside
/// @param top clip top edge; points on it are inside
/// @param right clip right edge; points on it are outside
/// @param bottom clip bottom edge; points on it are outside
/// @param x first column in pixels
/// @param y first row in pixels
/// @param u last column in pixels
/// @param v last row in pixels
/// @param colour sample value
template <typename Pixel>
void draw_line_outcode(
    Pixel* pixels,
    int32_t stride,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    int32_t x,
    int32_t y,
    int32_t u,
    int32_t v,
    Pixel colour
) noexcept {
    if (clip_segment_outcode(left, top, right, bottom, x, y, u, v))
        return;
    int32_t position = y * stride + x;
    const int32_t end = v * stride + u;
    int32_t major_step = u > x ? 1 : -1;
    int32_t minor_step = v > y ? stride : -stride;
    int32_t major = static_cast<int32_t>(2u * static_cast<uint32_t>(std::abs(u - x)));
    int32_t minor = static_cast<int32_t>(2u * static_cast<uint32_t>(std::abs(v - y)));
    if (major <= minor) {
        std::swap(major, minor);
        std::swap(major_step, minor_step);
    }
    int32_t error = -(major >> 1);
    pixels[position] = colour;
    while (position != end) {
        error = static_cast<int32_t>(static_cast<uint32_t>(error) + static_cast<uint32_t>(minor));
        if (error >= 0) {
            error = detail::wrapped_difference(error, major);
            position += minor_step;
        }
        position += major_step;
        pixels[position] = colour;
    }
}

/// Draws each edge of an open path in order through a draw callable.
///
/// @param points consecutive vertices; each has x and y fields
/// @param count number of vertices
/// @param draw called with two consecutive vertices for each edge
/// @return the number of edges drawn
/// @quirk The edge count is the wrapping vertex count minus one, so a
///     count of zero or one draws nothing.
template <typename Point, typename Draw>
int32_t draw_polyline(const Point* points, int32_t count, Draw draw) noexcept {
    const int32_t edges = static_cast<int32_t>(static_cast<uint32_t>(count) - 1u);
    int32_t drawn = 0;
    for (int32_t left = edges; left > 0; --left) {
        draw(points[0], points[1]);
        ++points;
        ++drawn;
    }
    return drawn;
}

} // namespace oa::present::drawing

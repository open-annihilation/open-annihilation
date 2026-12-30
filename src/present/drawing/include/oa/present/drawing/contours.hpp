// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace oa::present::drawing {

inline constexpr int32_t contour_height_scale = 256;

/// Strokes levels above the lowest vertex, starting at the highest matching level.
/// @param a first vertex in screen pixels and scaled height
/// @param b second vertex
/// @param c third vertex
/// @param step positive spacing in scaled heights
/// @param phase level offset in the same units
/// @param sea sea level in whole heights
/// @param pixel selects the screen point from a vertex
/// @param line draws two directed endpoints with the ink for their band
template <class Vertex, class Pixel, class Line>
void contour_triangle(
    Vertex a, Vertex b, Vertex c, int32_t step, int32_t phase, int32_t sea, Pixel pixel, Line line
) {
    if (c.height < b.height)
        std::swap(b, c);
    if (b.height < a.height)
        std::swap(a, b);
    if (c.height < b.height)
        std::swap(b, c);

    int32_t level = static_cast<int32_t>(
        static_cast<uint32_t>(c.height / step * step) + static_cast<uint32_t>(phase)
    );
    auto crossing = [&](const Vertex& low, const Vertex& high) {
        const auto left = static_cast<uint32_t>(high.height - level);
        const auto right = static_cast<uint32_t>(level - low.height);
        // Wrap the weighted sum before the signed division.
        auto coordinate = [&](int32_t x, int32_t y) {
            return static_cast<int32_t>(
                       left * static_cast<uint32_t>(x) + right * static_cast<uint32_t>(y)
                   ) /
                   (high.height - low.height);
        };
        auto p = pixel(low);
        const auto q = pixel(high);
        p.x = coordinate(p.x, q.x);
        p.y = coordinate(p.y, q.y);
        return p;
    };
    while (level > c.height)
        level -= step;
    constexpr int32_t band_width = 16;
    while (level > a.height) {
        const auto band = (level / contour_height_scale - sea + contour_height_scale) / band_width;
        line(crossing(a, c), level > b.height ? crossing(b, c) : crossing(a, b), band);
        level -= step;
    }
}

/// Fans four triangles around the rounded screen centre, retaining fractional height.
/// @param point reads a corner's screen coordinates by index
/// @param heights four whole heights in corner order
/// @param triangle traces two consecutive corners and the centre with scaled heights
template <class Point, class Heights, class Triangle>
void contour_quad(Point point, const Heights& heights, Triangle triangle) {
    constexpr int32_t corners = 4;
    constexpr uint32_t rounding = 2;
    uint32_t x = rounding, y = rounding;
    int32_t sum = 0;
    for (std::size_t i = 0; i < corners; ++i) {
        const auto p = point(i);
        x += static_cast<uint32_t>(p.x);
        y += static_cast<uint32_t>(p.y);
        sum += heights[i];
    }
    auto centre = point(0);
    centre.x = static_cast<int32_t>(x) / corners;
    centre.y = static_cast<int32_t>(y) / corners;
    for (std::size_t i = 0; i < corners; ++i) {
        const auto next = (i + 1) % corners;
        triangle(
            point(i),
            heights[i] * contour_height_scale,
            point(next),
            heights[next] * contour_height_scale,
            centre,
            sum * (contour_height_scale / corners)
        );
    }
}

} // namespace oa::present::drawing

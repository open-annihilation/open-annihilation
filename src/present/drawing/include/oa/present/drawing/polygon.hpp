// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <span>

namespace oa::present::drawing {

/// Projected point with whole-pixel position and integer depth.
struct DepthVertex {
    int32_t x{}, y{}, depth{};
};

/// One line of a convex face. Horizontal coordinates are whole pixels,
/// right exclusive. Texture, depth and shade are 16.16 at each crossing.
struct PolygonSpanRow {
    int32_t left{}, right{};
    int32_t left_u{}, left_v{}, right_u{}, right_v{};
    int32_t left_depth{}, right_depth{};
    int32_t left_shade{}, right_shade{};
};

static_assert(sizeof(PolygonSpanRow) == 40);

/// First top and bottom vertices and the extremes of the outline.
struct PolygonBounds {
    int32_t min_x{}, max_x{}, min_y{}, max_y{};
    int32_t top{}, bottom{};
};

/// Finds the extremes without changing which vertex wins a tie.
/// @param vertices outline in winding order
/// @param count length of the outline
/// @param bounds initial extremes
/// @return enclosing box and first vertices on its horizontal edges
template <class Vertex>
PolygonBounds polygon_bounds(const Vertex* vertices, int32_t count, PolygonBounds bounds) noexcept {
    for (int32_t i = 0; i < count; ++i) {
        const auto& v = vertices[i];
        if (v.y < bounds.min_y) {
            bounds.min_y = v.y;
            bounds.top = i;
        }
        if (v.y > bounds.max_y) {
            bounds.max_y = v.y;
            bounds.bottom = i;
        }
        bounds.min_x = std::min(bounds.min_x, v.x);
        bounds.max_x = std::max(bounds.max_x, v.x);
    }
    return bounds;
}

namespace polygon {

/// A fixed-point crossing and its increment down one row.
struct Crossing {
    uint32_t value{}, step{};

    /// Moves down whole rows, retaining the low word of the fraction.
    void advance(uint32_t rows = 1) noexcept { value += rows * step; }
};

/// Converts a whole coordinate to the low 32 bits of its 16.16 value.
constexpr uint32_t fixed(int32_t value) noexcept {
    return static_cast<uint32_t>(value) << 16;
}

} // namespace polygon

/// The dividing step rule for edges and spans: each difference is divided by
/// the extent, truncated toward zero.
/// @param extent rows or columns the difference is spread over, above zero
/// @return the rule turning a difference into its per-row or per-column step
constexpr auto divide_steps(int32_t extent) noexcept {
    return [extent](int32_t delta) noexcept { return delta / extent; };
}

/// Walks backwards for the left crossings and forwards for the right ones.
/// Each side starts in the first output row, even on a vertically clipped face.
/// @param[out] rows span table starting at the first visible line
/// @param vertices outline in winding order
/// @param count length of the outline
/// @param bounds first vertices on the top and bottom edges
/// @param top first allowed scanline
/// @param bottom first excluded scanline
/// @param step builds the per-edge rule for rounding a fixed-point increment
/// @param uv fixed-point texture coordinates for a vertex, or null for solid faces
/// @param advance_depth whether clipping above the picture also advances depth
template <class Vertex, class Step, class UV = std::nullptr_t>
void scan_polygon(
    std::span<PolygonSpanRow> rows,
    const Vertex* vertices,
    int32_t count,
    const PolygonBounds& bounds,
    int32_t top,
    int32_t bottom,
    Step step,
    UV uv = nullptr,
    bool advance_depth = true
) noexcept {
    using polygon::fixed;
    const auto side = [&](bool right) {
        std::size_t cursor = 0;
        int32_t next = bounds.top;
        do {
            const auto i = next;
            next = right ? (i + 1 == count ? 0 : i + 1) : (i == 0 ? count - 1 : i - 1);
            const auto& a = vertices[i];
            const auto& b = vertices[next];
            if (b.y <= top || b.y <= a.y)
                continue;
            const auto divide = step(static_cast<int32_t>(uint32_t(b.y) - uint32_t(a.y)));
            const auto skipped = a.y < top ? uint32_t(top) - uint32_t(a.y) : 0u;
            const auto crossing = [&](uint32_t start, uint32_t end, bool advance = true) {
                polygon::Crossing c{
                    start, static_cast<uint32_t>(divide(static_cast<int32_t>(end - start)))
                };
                if (advance)
                    c.advance(skipped);
                return c;
            };
            auto x = crossing(fixed(a.x), fixed(b.x));
            x.value += 0xffffu;
            polygon::Crossing z{}, shade{}, u{}, v{};
            if constexpr (requires { a.depth; })
                z = crossing(fixed(a.depth), fixed(b.depth), advance_depth);
            if constexpr (requires { a.shade; })
                shade = crossing(
                    fixed(static_cast<int32_t>(a.shade)), fixed(static_cast<int32_t>(b.shade))
                );
            if constexpr (!std::is_same_v<UV, std::nullptr_t>) {
                u = crossing(uv(i).u, uv(next).u);
                v = crossing(uv(i).v, uv(next).v);
            }
            const auto end = std::min(bottom, b.y);
            for (auto y = std::max(top, a.y); y < end && cursor < rows.size(); ++y) {
                auto& row = rows[cursor++];
                (right ? row.right : row.left) = static_cast<int32_t>(x.value) >> 16;
                (right ? row.right_depth : row.left_depth) = static_cast<int32_t>(z.value);
                (right ? row.right_shade : row.left_shade) = static_cast<int32_t>(shade.value);
                (right ? row.right_u : row.left_u) = static_cast<int32_t>(u.value);
                (right ? row.right_v : row.left_v) = static_cast<int32_t>(v.value);
                x.advance();
                z.advance();
                shade.advance();
                u.advance();
                v.advance();
            }
        } while (next != bounds.bottom);
    };
    side(false);
    side(true);
}

/// Fills a solid span, clipping the ends after computing the depth increment.
/// @param[in,out] row projected edge crossings and depth values
/// @param pixels destination colour row
/// @param depth optional depth row, with larger bytes nearer the viewer
/// @param right first excluded column
/// @param colour palette index to store
inline void fill_depth_span(
    PolygonSpanRow& row, uint8_t* pixels, uint8_t* depth, int32_t right, uint8_t colour
) noexcept {
    const auto width = static_cast<int32_t>(uint32_t(row.right) - uint32_t(row.left));
    if (width <= 0)
        return;
    const auto step =
        static_cast<int32_t>(uint32_t(row.right_depth) - uint32_t(row.left_depth)) / width;
    if (row.left < 0) {
        row.left_depth =
            static_cast<int32_t>(uint32_t(row.left_depth) - uint32_t(row.left) * uint32_t(step));
        row.left = 0;
    }
    row.right = std::min(row.right, right);
    uint32_t z = static_cast<uint32_t>(row.left_depth);
    for (auto x = row.left; x < row.right; ++x) {
        const auto d = static_cast<uint8_t>(z >> 16);
        if (!depth || depth[x] <= d) {
            pixels[x] = colour;
            if (depth)
                depth[x] = d;
        }
        z += static_cast<uint32_t>(step);
    }
}

} // namespace oa::present::drawing

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/card_scene/renderer_model_shading.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace {

namespace shading = oa::app::renderer_model_shading;

struct Corner {
    float x{}, y{}, u{}, v{}, row{};
};

/// Interpolates geometry and texture coordinates by the same fraction.
Corner mix(const Corner& a, const Corner& b, float t) {
    return {
        a.x + t * (b.x - a.x),
        a.y + t * (b.y - a.y),
        a.u + t * (b.u - a.u),
        a.v + t * (b.v - a.v),
        a.row + t * (b.row - a.row)
    };
}

float row_of(const Corner& corner) {
    return corner.row;
}

/// Computes the area of a convex polygon in draw order.
float area(std::span<const Corner> polygon) {
    float result = 0;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        result += a.x * b.y - b.x * a.y;
    }
    return std::abs(result) / 2;
}

bool same_bits(const Corner& a, const Corner& b) {
    return std::memcmp(&a, &b, sizeof(Corner)) == 0;
}

using Triangle = std::array<Corner, 3>;

/// Cuts triangles into their bands and fans each band into triangles, as
/// the renderers draw them.
std::vector<Triangle> banded(std::span<const Triangle> triangles) {
    std::vector<Triangle> result;
    for (const auto& triangle : triangles)
        OA_CHECK(
            shading::for_shade_bands<Corner>(
                triangle, row_of, mix, [&](uint8_t row, std::span<const Corner> band) {
                    for (const auto& corner : band)
                        OA_CHECK(corner.row >= row - 0.001F && corner.row <= row + 1.001F);
                    for (std::size_t k = 1; k + 1 < band.size(); ++k)
                        result.push_back({band[0], band[k], band[k + 1]});
                }
            )
        );
    return result;
}

/// Counts how many triangles cover each pixel centre of a grid, by the
/// edge rule a graphics card follows: a centre on an edge belongs to the
/// triangle the edge leaves on its right going down or leftward, so that of
/// two triangles sharing the edge exactly one takes it. The sides are
/// compared as exact products of the corners' coordinates.
std::vector<int> coverage(std::span<const Triangle> triangles, int size) {
    std::vector<int> counts(static_cast<std::size_t>(size * size), 0);
    for (auto triangle : triangles) {
        const auto cross = [](const Corner& a, const Corner& b, double x, double y) {
            const double left = (double(b.x) - a.x) * (y - a.y);
            const double right = (double(b.y) - a.y) * (x - a.x);
            return left < right ? -1 : left > right ? 1 : 0;
        };
        const int orientation = cross(triangle[0], triangle[1], triangle[2].x, triangle[2].y);
        if (orientation == 0)
            continue;
        if (orientation < 0)
            std::swap(triangle[1], triangle[2]);
        for (int py = 0; py < size; ++py)
            for (int px = 0; px < size; ++px) {
                const double x = px + 0.5;
                const double y = py + 0.5;
                bool inside = true;
                for (int edge = 0; edge < 3 && inside; ++edge) {
                    const Corner& a = triangle[edge];
                    const Corner& b = triangle[(edge + 1) % 3];
                    const int side = cross(a, b, x, y);
                    const bool owner = b.y > a.y || (b.y == a.y && b.x < a.x);
                    inside = side > 0 || (side == 0 && owner);
                }
                if (inside)
                    ++counts[static_cast<std::size_t>(py * size + px)];
            }
    }
    return counts;
}

/// The bands of a triangle hold its area, row by row, with its texture
/// coordinates carried along; one row's polygon is handed on whole.
void test_band_areas() {
    std::array<Corner, 3> triangle{{{0, 0, 0, 0, 0}, {4, 0, 1, 0, 4}, {0, 4, 0, 1, 0}}};
    std::array<float, 32> areas{};
    OA_CHECK(
        shading::for_shade_bands<Corner>(
            triangle, row_of, mix, [&](uint8_t row, std::span<const Corner> polygon) {
                areas[row] += area(polygon);
                for (const auto& vertex : polygon) {
                    OA_CHECK(vertex.row >= row && vertex.row <= row + 1);
                    OA_CHECK(std::abs(vertex.u - vertex.x / 4) < 0.00001F);
                    OA_CHECK(std::abs(vertex.v - vertex.y / 4) < 0.00001F);
                }
            }
        )
    );
    OA_CHECK(areas[0] == 3.5F && areas[1] == 2.5F && areas[2] == 1.5F && areas[3] == 0.5F);
    // The corner at row 4 begins no band of its own.
    OA_CHECK(areas[4] == 0);
    for (auto& vertex : triangle)
        vertex.row = 31;
    int count = 0;
    OA_CHECK(
        shading::for_shade_bands<Corner>(
            triangle, row_of, mix, [&](uint8_t row, std::span<const Corner> polygon) {
                OA_CHECK(row == 31 && area(polygon) == 8);
                ++count;
            }
        )
    );
    OA_CHECK(count == 1);
    const auto rows = shading::band_rows(2.5F, 7);
    OA_CHECK(rows.first == 2 && rows.last == 6);
    OA_CHECK(shading::band_rows(7, 7).first == 7 && shading::band_rows(7, 7).last == 7);
    OA_CHECK(shading::band_rows(3, 3.5F).last == 3);
}

/// A row that is not one of the table's, or too many corners, refuses the
/// polygon before any band is emitted, so the caller can draw it whole.
void test_refusals() {
    const auto refused = [](std::span<const Corner> polygon) {
        int emitted = 0;
        const bool cut = shading::for_shade_bands<Corner>(
            polygon, row_of, mix, [&](uint8_t, std::span<const Corner>) { ++emitted; }
        );
        return !cut && emitted == 0;
    };
    std::array<Corner, 3> triangle{{{0, 0, 0, 0, 0}, {4, 0, 1, 0, 4}, {0, 4, 0, 1, 9}}};
    for (const float row :
         {std::numeric_limits<float>::quiet_NaN(),
          std::numeric_limits<float>::infinity(),
          -1.0F,
          32.0F}) {
        auto bad = triangle;
        bad[2].row = row;
        OA_CHECK(refused(bad));
    }
    std::array<Corner, shading::maximum_corners + 1> many{};
    for (std::size_t k = 0; k < many.size(); ++k) {
        const float angle = 6.2831853F * static_cast<float>(k) / static_cast<float>(many.size());
        many[k] = {std::cos(angle), std::sin(angle), 0, 0, static_cast<float>(k)};
    }
    OA_CHECK(refused(many));
    OA_CHECK(refused(std::span<const Corner>(triangle.data(), 2)));
    OA_CHECK(!shading::valid_shade_row(31.5F) && shading::valid_shade_row(31));
}

/// Two triangles sharing an edge, walked in opposite directions, cut it at
/// the same points, bit for bit, and so do the bands either side of a line.
void test_shared_cuts() {
    const Corner a{3.25F, 1.75F, 0.1F, 0.2F, 2};
    const Corner b{40.5F, 27.125F, 0.9F, 0.7F, 29};
    const Corner c{1.5F, 33.0F, 0.3F, 0.8F, 11};
    const Corner d{45.75F, 3.5F, 0.6F, 0.1F, 5};
    // The cut points on a-b, as each triangle lists them.
    const auto cuts_on_ab = [&](std::span<const Corner> triangle) {
        std::vector<Corner> found;
        OA_CHECK(
            shading::for_shade_bands<Corner>(
                triangle, row_of, mix, [&](uint8_t, std::span<const Corner> band) {
                    for (const auto& corner : band) {
                        // A point on a-b: the same fraction along it in x and y.
                        const float t = (corner.row - a.row) / (b.row - a.row);
                        if (std::abs(corner.x - (a.x + t * (b.x - a.x))) < 0.01F &&
                            std::abs(corner.y - (a.y + t * (b.y - a.y))) < 0.01F)
                            found.push_back(corner);
                    }
                }
            )
        );
        return found;
    };
    const std::array first{a, b, c};
    const std::array second{b, a, d};
    const auto from_first = cuts_on_ab(first);
    const auto from_second = cuts_on_ab(second);
    std::size_t matched = 0;
    for (const auto& cut : from_first) {
        bool found = false;
        for (const auto& other : from_second)
            found = found || (cut.x == other.x && cut.y == other.y && cut.row == other.row);
        OA_CHECK(found);
        matched += found ? 1 : 0;
    }
    // 26 lines cross a-b strictly between its corners, each listed by the
    // bands on both sides of it, and the two corners by theirs.
    OA_CHECK(matched >= 26);
    // The bands of one triangle meet: each cut a band lists, the band on
    // the other side of its line lists too.
    std::vector<std::vector<Corner>> bands;
    OA_CHECK(
        shading::for_shade_bands<Corner>(
            first, row_of, mix, [&](uint8_t, std::span<const Corner> band) {
                bands.emplace_back(band.begin(), band.end());
            }
        )
    );
    for (std::size_t k = 0; k + 1 < bands.size(); ++k) {
        std::size_t shared = 0;
        for (const auto& corner : bands[k])
            for (const auto& other : bands[k + 1])
                shared += same_bits(corner, other) ? 1 : 0;
        OA_CHECK(shared >= 2);
    }
}

/// The distance from a point to a segment.
double distance_to(const Corner& a, const Corner& b, double x, double y) {
    const double dx = double(b.x) - a.x;
    const double dy = double(b.y) - a.y;
    const double length = dx * dx + dy * dy;
    const double t =
        length == 0 ? 0 : std::clamp(((x - a.x) * dx + (y - a.y) * dy) / length, 0.0, 1.0);
    return std::hypot(x - (a.x + t * dx), y - (a.y + t * dy));
}

/// The bands of a lit mesh cover every pixel centre the mesh covers,
/// exactly once, under the graphics card's edge rule: no pinhole between
/// two bands, nor along an edge two triangles share, and no pixel drawn
/// twice.
void test_seams() {
    constexpr int size = 64;
    // Rows that run one a pixel across the faces, so that every band line
    // passes through a column of pixel centres, at fractions a float holds
    // exactly: the cuts lie exactly on the edges, and the bands cover
    // exactly what the triangles cover.
    const std::vector<Triangle> exact{
        {{{0.5F, 0.5F, 0, 0, 0}, {16.5F, 0.5F, 1, 0, 16}, {0.5F, 30.5F, 0, 1, 0}}},
        {{{16.5F, 0.5F, 1, 0, 16}, {16.5F, 30.5F, 1, 1, 16}, {0.5F, 30.5F, 0, 1, 0}}},
        {{{16.5F, 0.5F, 0, 0, 16}, {48.5F, 0.5F, 1, 0, 0}, {16.5F, 30.5F, 0, 1, 16}}},
    };
    const auto exact_whole = coverage(exact, size);
    OA_CHECK(exact_whole == coverage(banded(exact), size));
    std::size_t covered = 0;
    for (const int count : exact_whole) {
        OA_CHECK(count <= 1);
        covered += static_cast<std::size_t>(count);
    }
    // The square's 16 by 30 centres and the triangle's.
    OA_CHECK(covered > 16 * 30 + 200);

    // Quads drawn as fans of two triangles beside a triangle sharing one of
    // their edges, at whole rows, as the light gives corners. The cuts on
    // a mesh's outer edges may lie a rounding off them; inside, every band
    // and every triangle meets its neighbour exactly.
    uint32_t seed = 12345;
    const auto next = [&seed](uint32_t below) {
        seed = seed * 1664525U + 1013904223U;
        return (seed >> 8) % below;
    };
    std::size_t centres = 0;
    for (int trial = 0; trial < 60; ++trial) {
        std::array<Corner, 5> points{};
        for (auto& point : points) {
            point.x = static_cast<float>(next(6400)) / 100.0F;
            point.y = static_cast<float>(next(6400)) / 100.0F;
            point.u = static_cast<float>(next(100)) / 100.0F;
            point.row = static_cast<float>(next(32));
        }
        // 0-1-2-3 a quad wound one way, 2-1-4 beside its edge 1-2.
        const std::vector<Triangle> mesh{
            {points[0], points[1], points[2]},
            {points[0], points[2], points[3]},
            {points[2], points[1], points[4]},
        };
        const std::array<std::array<int, 2>, 5> outer{{{0, 1}, {2, 3}, {3, 0}, {1, 4}, {4, 2}}};
        const auto whole = coverage(mesh, size);
        const auto cut = coverage(banded(mesh), size);
        for (int py = 0; py < size; ++py)
            for (int px = 0; px < size; ++px) {
                const auto at = static_cast<std::size_t>(py * size + px);
                centres += static_cast<std::size_t>(whole[at]);
                if (whole[at] == cut[at])
                    continue;
                double nearest = std::numeric_limits<double>::infinity();
                for (const auto& [from, to] : outer)
                    nearest = std::min(
                        nearest, distance_to(points[from], points[to], px + 0.5, py + 0.5)
                    );
                OA_CHECK(nearest < 0.001);
            }
    }
    OA_CHECK(centres > 10'000);
}

} // namespace

int main() {
    test_band_areas();
    test_refusals();
    test_shared_cuts();
    test_seams();
    return oa::test::check_exit_status();
}

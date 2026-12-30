// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Triangles cut into the runs of pixels a renderer that keeps fractions
// fills, for one that drops them.
#include "pixel_runs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace oa::present::card {

namespace {

/// Where a pixel is sampled, across and down.
constexpr double centre = 0.5;

/// Steps of a corner's place in a pixel: graphics cards place corners on
/// this grid, so that the rounding of a place worked out a hair off a
/// pixel's centre moves no pixel.
constexpr float corner_steps = 256.0F;

/// Returns a corner on the grid.
[[nodiscard]] Vertex placed(Vertex corner) noexcept {
    corner.x = std::round(corner.x * corner_steps) / corner_steps;
    corner.y = std::round(corner.y * corner_steps) / corner_steps;
    return corner;
}

/// A value over a triangle: how much each corner of it counts at a place.
struct Weights {
    double second{};
    double third{};

    [[nodiscard]] double of(float a, float b, float c) const noexcept {
        return a + second * (double{b} - a) + third * (double{c} - a);
    }
};

/// What one pixel of a run shows.
struct Shown {
    int32_t across{};
    int32_t down{};
    Colour colour{};

    [[nodiscard]] bool same(const Shown& other) const noexcept {
        return across == other.across && down == other.down && colour.red == other.colour.red &&
               colour.green == other.colour.green && colour.blue == other.colour.blue &&
               colour.alpha == other.colour.alpha;
    }
};

/// Returns the first pixel at or past a place whose centre is not before it.
[[nodiscard]] int32_t first_centre(double place) noexcept {
    return static_cast<int32_t>(std::ceil(place - centre));
}

/// Returns the texel a share of a page's edge lies in.
[[nodiscard]] int32_t texel_of(double share, uint32_t edge) noexcept {
    const auto last = static_cast<double>(edge) - 1.0;
    return static_cast<int32_t>(std::clamp(std::floor(share * edge), 0.0, last));
}

} // namespace

void append_pixel_runs(
    std::span<const Vertex> vertices,
    std::span<const Index> indices,
    RunPage page,
    const Rect& within,
    uint32_t samples,
    std::vector<Vertex>& runs,
    std::vector<Index>& run_indices
) {
    const bool paged = page.width != 0 && page.height != 0;
    // The triangle is cut on the target's own grid: a sample is a pixel there.
    const auto fine = static_cast<float>(samples);
    const double left_edge = double{fine} * within.x;
    const double top_edge = double{fine} * within.y;
    const double right_edge = left_edge + double{fine} * within.width;
    const double bottom_edge = top_edge + double{fine} * within.height;
    const auto sampled = [&](Vertex corner) {
        corner = placed(corner);
        corner.x *= fine;
        corner.y *= fine;
        return corner;
    };
    const auto put = [&](int32_t from, int32_t to, int32_t row, const Shown& shown) {
        const auto base = static_cast<Index>(runs.size());
        for (const auto& [right, below] :
             {std::pair{0, 0}, std::pair{1, 0}, std::pair{1, 1}, std::pair{0, 1}}) {
            Vertex vertex;
            vertex.x = static_cast<float>(right != 0 ? to : from) / fine;
            vertex.y = static_cast<float>(row + below) / fine;
            vertex.colour = shown.colour;
            if (paged) {
                vertex.u =
                    static_cast<float>(shown.across + right) / static_cast<float>(page.width);
                vertex.v = static_cast<float>(shown.down + below) / static_cast<float>(page.height);
            }
            runs.push_back(vertex);
        }
        for (const Index corner : {0U, 1U, 2U, 0U, 2U, 3U})
            run_indices.push_back(base + corner);
    };
    for (std::size_t at = 0; at + 2 < indices.size(); at += 3) {
        const Vertex a = sampled(vertices[indices[at]]);
        const Vertex b = sampled(vertices[indices[at + 1]]);
        const Vertex c = sampled(vertices[indices[at + 2]]);
        const double bx = double{b.x} - a.x;
        const double by = double{b.y} - a.y;
        const double cx = double{c.x} - a.x;
        const double cy = double{c.y} - a.y;
        const double area = bx * cy - cx * by;
        if (!(area != 0.0) || !std::isfinite(area))
            continue;
        const auto shown_at = [&](int32_t column, int32_t row) {
            const double x = column + centre - a.x;
            const double y = row + centre - a.y;
            const Weights weights{(x * cy - cx * y) / area, (bx * y - x * by) / area};
            Shown shown;
            if (paged) {
                shown.across = texel_of(weights.of(a.u, b.u, c.u), page.width);
                shown.down = texel_of(weights.of(a.v, b.v, c.v), page.height);
            }
            const auto channel = [&](float first, float second, float third) {
                return static_cast<float>(weights.of(first, second, third));
            };
            shown.colour = {
                channel(a.colour.red, b.colour.red, c.colour.red),
                channel(a.colour.green, b.colour.green, c.colour.green),
                channel(a.colour.blue, b.colour.blue, c.colour.blue),
                channel(a.colour.alpha, b.colour.alpha, c.colour.alpha)
            };
            return shown;
        };
        const std::array corners{&a, &b, &c};
        const auto [low, high] = std::minmax({a.y, b.y, c.y});
        const int32_t first_row = first_centre(std::max(double{low}, top_edge));
        const int32_t end_row = first_centre(std::min(double{high}, bottom_edge));
        for (int32_t row = first_row; row < end_row; ++row) {
            // The row's centre line crosses two of the edges, one to each
            // side; an edge takes the rows from its upper corner on to its
            // lower one, so that two that meet share no row.
            const double y = row + centre;
            std::optional<double> left{};
            std::optional<double> right{};
            for (std::size_t k = 0; k < corners.size(); ++k) {
                const Vertex* upper = corners[k];
                const Vertex* lower = corners[(k + 1) % corners.size()];
                if (upper->y > lower->y)
                    std::swap(upper, lower);
                if (!(upper->y <= y && y < lower->y))
                    continue;
                const double x = upper->x + (y - upper->y) * (double{lower->x} - upper->x) /
                                                (double{lower->y} - upper->y);
                left = left ? std::min(*left, x) : x;
                right = right ? std::max(*right, x) : x;
            }
            if (!left || !right)
                continue;
            const int32_t end = first_centre(std::min(*right, right_edge));
            int32_t from = first_centre(std::max(*left, left_edge));
            if (from >= end)
                continue;
            Shown run = shown_at(from, row);
            for (int32_t column = from + 1; column < end; ++column) {
                const Shown next = shown_at(column, row);
                if (next.same(run))
                    continue;
                put(from, column, row, run);
                from = column;
                run = next;
            }
            put(from, end, row, run);
        }
    }
}

} // namespace oa::present::card

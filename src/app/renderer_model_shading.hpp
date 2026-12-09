// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shade table's rows across a lit model's polygon: the processor
// carries a row along each span of a polygon and reads every texel through
// the row's whole part. A drawing that cannot read a table per pixel cuts
// the polygon into bands, one for each whole row it spans, and draws each
// band from its row's colours. The bands of a polygon, and of polygons that
// share an edge, meet at the same points, bit for bit, so that nothing
// shows between them.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::app::renderer_model_shading {

inline constexpr uint8_t shade_rows = 32;
/// The most corners a polygon that is cut into bands may have.
inline constexpr std::size_t maximum_corners = 16;
/// The most corners a band of a convex polygon may have: the polygon's,
/// and a cut on each of its two lines.
inline constexpr std::size_t maximum_band_corners = maximum_corners + 2;

/// The whole rows a polygon's bands take, first to last.
struct BandRows {
    uint8_t first{};
    uint8_t last{};
};

/// Whether a corner's row is one of the table's: finite, 0 to 31.
///
/// @param row the corner's row
/// @return true for a row of the table
[[nodiscard]] inline bool valid_shade_row(float row) noexcept {
    return std::isfinite(row) && row >= 0 && row <= static_cast<float>(shade_rows - 1);
}

/// The rows of the bands between a polygon's least and greatest corner
/// rows: each whole row from the least, up to the greatest; the greatest
/// itself only where it is the least too, since a band that begins at the
/// polygon's highest corner covers nothing.
///
/// @param low the least corner row, a valid_shade_row
/// @param high the greatest, a valid_shade_row
/// @return the first and the last band's row
[[nodiscard]] inline BandRows band_rows(float low, float high) noexcept {
    BandRows rows{static_cast<uint8_t>(std::floor(low)), static_cast<uint8_t>(std::floor(high))};
    if (rows.last > rows.first && static_cast<float>(rows.last) == high)
        --rows.last;
    return rows;
}

/// Cuts a convex polygon into the bands of the whole rows of its indexed
/// shading, the row taken as linear across it.
///
/// A corner on a band's line belongs to both bands. Where an edge crosses a
/// line between its corners, the cut is found from the edge's corner of the
/// lower row toward its other, so that two polygons sharing the edge, and
/// the two bands either side of the line, cut it at the same point. A
/// polygon of one row is handed on whole. Nothing is emitted unless every
/// corner's row is valid, so a false return leaves the polygon to be drawn
/// another way.
///
/// @param polygon convex corners, in their draw order
/// @param shade returns a corner's row
/// @param mix interpolates two corners at a fraction from zero to one, the
///     same corners and fraction giving the same corner every time
/// @param emit receives each band's row and its corners, in the polygon's
///     order, borrowed for the call; bands with fewer than three corners
///     are left out
/// @param scratch where the bands are built, kept by the caller from call
///     to call: at least two corners more than the polygon has
/// @return false, with nothing emitted, for fewer than three corners, more
///     than maximum_corners, a row that is not a valid_shade_row, or too
///     little scratch
template <class Vertex, class Shade, class Mix, class Emit>
bool for_shade_bands(
    std::span<const Vertex> polygon, Shade shade, Mix mix, Emit emit, std::span<Vertex> scratch
) {
    const std::size_t count = polygon.size();
    if (count < 3 || count > maximum_corners || scratch.size() < count + 2)
        return false;
    std::array<float, maximum_corners> rows{};
    float low = static_cast<float>(shade_rows - 1);
    float high = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const float row = shade(polygon[index]);
        if (!valid_shade_row(row))
            return false;
        rows[index] = row;
        low = std::min(low, row);
        high = std::max(high, row);
    }
    const BandRows bands = band_rows(low, high);
    if (bands.first == bands.last) {
        emit(bands.first, polygon);
        return true;
    }
    // Where an edge's row reaches a line strictly between its corners'.
    const auto cut = [&](std::size_t from, std::size_t to, float line) {
        if (rows[to] < rows[from])
            std::swap(from, to);
        return mix(polygon[from], polygon[to], (line - rows[from]) / (rows[to] - rows[from]));
    };
    std::span<Vertex> band = scratch;
    for (unsigned row = bands.first; row <= bands.last; ++row) {
        const auto bottom = static_cast<float>(row);
        const auto top = static_cast<float>(row + 1);
        std::size_t corners = 0;
        // A convex polygon's band has at most two corners more than the
        // polygon; one that is not convex may have more, which are left out.
        const auto keep = [&](const Vertex& corner) {
            if (corners < band.size())
                band[corners++] = corner;
        };
        for (std::size_t from = 0; from < count; ++from) {
            const std::size_t to = (from + 1) % count;
            const float a = rows[from];
            const float b = rows[to];
            if (a >= bottom && a <= top)
                keep(polygon[from]);
            // The lines the edge crosses, in its own direction.
            if (a < b) {
                if (a < bottom && bottom < b)
                    keep(cut(from, to, bottom));
                if (a < top && top < b)
                    keep(cut(from, to, top));
            } else if (b < a) {
                if (b < top && top < a)
                    keep(cut(from, to, top));
                if (b < bottom && bottom < a)
                    keep(cut(from, to, bottom));
            }
        }
        if (corners >= 3)
            emit(static_cast<uint8_t>(row), std::span<const Vertex>(band.data(), corners));
    }
    return true;
}

/// for_shade_bands with scratch of its own, for a polygon of at most
/// maximum_corners corners.
template <class Vertex, class Shade, class Mix, class Emit>
bool for_shade_bands(std::span<const Vertex> polygon, Shade shade, Mix mix, Emit emit) {
    std::array<Vertex, maximum_band_corners> scratch{};
    return for_shade_bands<Vertex>(polygon, shade, mix, emit, std::span<Vertex>(scratch));
}

} // namespace oa::app::renderer_model_shading

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The debug views over the map's cells: one walk of the cells on screen and
// the marks the views share. A game supplies its table of views, what each
// reads of a cell, and its own line, box and polygon draws and colours.
#pragma once

#include "oa/present/drawing/rings.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace oa::present::drawing {

/// Width and height of a map cell on the ground, in pixels.
inline constexpr int32_t grid_cell_pixels = 16;
/// Pixels the inset mark stands in from the middle of each edge.
inline constexpr int32_t cell_inset_depth = 2;
/// Length of a step arrow's shaft along each axis, in pixels.
inline constexpr int32_t step_arrow_shaft = 14;
/// Length of each of its barbs along each axis.
inline constexpr int32_t step_arrow_barb = 4;
/// Half the side of the sight mark, less its centre pixel.
inline constexpr int32_t sight_box_reach = 5;
/// A cell's feature number when it holds none.
inline constexpr uint16_t cell_no_feature = 0xffff;
/// What a feature number loses to give its fill's palette index.
inline constexpr int32_t feature_fill_bias = 56;

/// The cells a walk covers and where they fall on the screen.
struct CellWindow {
    int32_t first_column{};
    int32_t first_row{};
    int32_t end_column{}; ///< one past the last column
    int32_t end_row{};    ///< one past the last row
    int32_t camera_x{};   ///< map pixel shown at the origin
    int32_t camera_y{};
    int32_t origin_x{}; ///< screen pixel of the view's upper left corner
    int32_t origin_y{};
    /// Screen row the view ends above. The walk stops after the first row of
    /// cells that starts at or below it; without one it covers every row.
    std::optional<int32_t> bottom{};
};

/// Draws one view's marks in a cell.
///
/// The quad holds the cell's corners in screen pixels, clockwise from the
/// upper left; a draw may move them.
template <class Quad, class Context>
using CellView = void (*)(Context& context, Quad& quad, int32_t column, int32_t row);

/// Walks the window's cells row by row, drawing a view's marks and then the cell's contours.
///
/// A cell's corners stand at the cell's place less the camera, each raised by
/// half its height. `place` then has the corners and may move them.
///
/// @param window cells to cover, camera, screen origin and the row to stop at
/// @param views the game's views by mode; an empty entry draws no marks
/// @param mode view to draw; one past the table draws no marks
/// @param[in,out] context what the views read and keep from cell to cell
/// @param heights reads the four corner heights of the cell at a column and row,
///        clockwise from the upper left
/// @param place receives column, row, heights and the corners; returns false to leave the cell out
/// @param contour receives the corners and heights of each cell kept, after its view
/// @quirk The first row that lies wholly at or below the bottom is drawn before the walk stops.
template <class Quad, class Context, std::size_t Views, class Heights, class Place, class Contour>
void walk_cells(
    const CellWindow& window,
    const CellView<Quad, Context> (&views)[Views],
    std::size_t mode,
    Context& context,
    Heights heights,
    Place place,
    Contour contour
) {
    if (window.first_column >= window.end_column)
        return;
    const CellView<Quad, Context> view = mode < Views ? views[mode] : nullptr;
    for (int32_t row = window.first_row; row < window.end_row; ++row) {
        bool below = true;
        const int32_t top = row * grid_cell_pixels - window.camera_y + window.origin_y;
        for (int32_t column = window.first_column; column < window.end_column; ++column) {
            const auto corner_heights = heights(column, row);
            const int32_t left = column * grid_cell_pixels - window.camera_x + window.origin_x;
            Quad quad{};
            quad[0] = {left, top - corner_heights[0] / 2};
            quad[1] = {left + grid_cell_pixels, top - corner_heights[1] / 2};
            quad[2] = {left + grid_cell_pixels, top + grid_cell_pixels - corner_heights[2] / 2};
            quad[3] = {left, top + grid_cell_pixels - corner_heights[3] / 2};
            if (!place(column, row, corner_heights, quad))
                continue;
            if (window.bottom && quad[0].y < *window.bottom)
                below = false;
            if (view != nullptr)
                view(context, quad, column, row);
            contour(quad, corner_heights);
        }
        if (window.bottom && below)
            return;
    }
}

/// Strokes a cell's upper edge, then its left edge, both from the upper left corner.
///
/// @param quad corners clockwise from the upper left
/// @param line draws from its first point to its second
template <class Quad, class Line>
void cell_edges(const Quad& quad, Line line) {
    line(quad[0], quad[1]);
    line(quad[0], quad[3]);
}

/// Strokes both diagonals of a cell, the one from the upper left first.
///
/// @param quad corners clockwise from the upper left
/// @param line draws from its first point to its second
template <class Quad, class Line>
void cell_cross(const Quad& quad, Line line) {
    line(quad[0], quad[2]);
    line(quad[1], quad[3]);
}

/// Strokes the diamond through the middle of each edge, drawn in by the inset.
///
/// Starts at the upper edge and goes clockwise. Each middle is half the
/// wrapped sum of two corners, rounded toward zero.
///
/// @param quad corners clockwise from the upper left
/// @param line draws from its first point to its second
template <class Quad, class Line>
void cell_inset(const Quad& quad, Line line) {
    const auto middle = [](auto from, const auto& to, int32_t dx, int32_t dy) {
        from.x = wrap_add(from.x, to.x) / 2 + dx;
        from.y = wrap_add(from.y, to.y) / 2 + dy;
        return from;
    };
    const auto upper = middle(quad[0], quad[1], 0, cell_inset_depth);
    const auto right = middle(quad[1], quad[2], -cell_inset_depth, 0);
    const auto lower = middle(quad[2], quad[3], 0, -cell_inset_depth);
    const auto left = middle(quad[3], quad[0], cell_inset_depth, 0);
    line(upper, right);
    line(right, lower);
    line(lower, left);
    line(left, upper);
}

/// Strokes an arrow that ends at a point: its shaft, then a barb either side.
///
/// Direction 0 is a step up the screen and each next one turns an eighth to
/// the left. The shaft starts that many steps back from the point; the barbs
/// start back along the next direction and then the one before.
///
/// @param head where the arrow ends, in pixels
/// @param direction step the arrow shows, 0 to 7
/// @param line draws from its first point to its second
template <class Point, class Line>
void step_arrow(Point head, uint32_t direction, Line line) {
    constexpr uint32_t directions = 8;
    constexpr int8_t step_x[directions] = {0, -1, -1, -1, 0, 1, 1, 1};
    constexpr int8_t step_y[directions] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const auto stroke = [&](uint32_t from, int32_t length) {
        Point tail = head;
        tail.x = head.x - step_x[from] * length;
        tail.y = head.y - step_y[from] * length;
        line(tail, head);
    };
    stroke(direction, step_arrow_shaft);
    stroke((direction + 1) % directions, step_arrow_barb);
    stroke((direction + directions - 1) % directions, step_arrow_barb);
}

/// Fills the sight mark, a square about a cell's upper left corner.
///
/// @param quad corners clockwise from the upper left
/// @param box fills between two opposite corners, both inside the square
template <class Quad, class Box>
void sight_box(const Quad& quad, Box box) {
    auto low = quad[0];
    auto high = quad[0];
    low.x -= sight_box_reach;
    low.y -= sight_box_reach;
    high.x += sight_box_reach;
    high.y += sight_box_reach;
    box(low, high);
}

/// Fills a cell for what stands on it: a ground unit, else a feature.
///
/// The fill's palette index is the low byte of the unit's number, or of the
/// feature's number less feature_fill_bias. An empty cell is not filled.
///
/// @param[in,out] quad corners clockwise from the upper left; the fill may move them
/// @param ground_unit number of the unit on the cell's ground, 0 for none
/// @param feature the cell's feature number, cell_no_feature for none
/// @param polygon fills the corners with a palette index
template <class Quad, class Polygon>
void occupant_fill(Quad& quad, uint16_t ground_unit, uint16_t feature, Polygon polygon) {
    if (ground_unit != 0)
        polygon(quad, static_cast<uint8_t>(ground_unit));
    else if (feature != cell_no_feature)
        polygon(quad, static_cast<uint8_t>(feature - feature_fill_bias));
}

} // namespace oa::present::drawing

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/present/drawing/poster.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::present::drawing {

/// Pixels between the views a poster is drawn from.
struct PosterStep {
    int32_t width{};   ///< columns from one tile to the next
    int32_t rows{};    ///< rows one strip of tiles covers
    int32_t overlap{}; ///< rows of a strip that the next strip covers again
};

/// World pixel at the top left of a drawn view.
struct PosterPoint {
    int32_t x{};
    int32_t y{};
};

/// One drawn view, in poster pixels from the poster's top left.
struct PosterTile {
    PosterRegion area{}; ///< the tile, cut off at the poster's right and bottom edges
    int32_t view_left{}; ///< column the view's first column stands at
    int32_t view_top{};  ///< row the view's first row stands at
};

/// Draws a poster as view-sized tiles, strip by strip from the top, and puts the scene back.
///
/// The scene is the game's side of the poster:
/// - `enter()` hides what a poster leaves out;
/// - `view(x, y)` asks for the camera at a world pixel, draws the view and returns where the
///   camera stands, which the map's edge can hold back;
/// - `tile(tile)` keeps the pixels of that view that belong to the tile;
/// - `strip(row)` ends the strip that starts at a poster row, and returns false to stop;
/// - `leave()` restores what `enter()` hid, also after a stop.
///
/// The walk ends with the first strip that reaches the poster's last row. The strip after any
/// other starts `overlap` rows before that strip's end.
///
/// @param region poster in world pixels; its right and bottom ends are 32-bit sums that wrap
/// @param step tile and strip sizes; `width` and `rows - overlap` are positive
/// @param[in,out] scene the game's camera, drawing and picture file
template <class Scene>
void poster_tiles(PosterRegion region, PosterStep step, Scene& scene) {
    const auto end_x = static_cast<int32_t>(int64_t{region.left} + region.width);
    const auto end_y = static_cast<int32_t>(int64_t{region.top} + region.height);
    scene.enter();
    for (int64_t y = region.top; y < end_y; y += step.rows - step.overlap) {
        for (int64_t x = region.left; x < end_x; x += step.width) {
            const PosterPoint camera = scene.view(static_cast<int32_t>(x), static_cast<int32_t>(y));
            scene.tile(
                PosterTile{
                    {static_cast<int32_t>(x - region.left),
                     static_cast<int32_t>(y - region.top),
                     static_cast<int32_t>(std::min<int64_t>(end_x - x, step.width)),
                     static_cast<int32_t>(std::min<int64_t>(end_y - y, step.rows))},
                    static_cast<int32_t>(int64_t{camera.x} - region.left),
                    static_cast<int32_t>(int64_t{camera.y} - region.top)
                }
            );
        }
        if (!scene.strip(static_cast<int32_t>(y - region.top)) || y + step.rows >= end_y)
            break;
    }
    scene.leave();
}
} // namespace oa::present::drawing

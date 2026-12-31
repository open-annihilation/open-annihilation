// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/frame.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <array>

namespace oa::kingdoms::present::scene {
namespace {

using oa::base::game_math::truncate_low32;
using oa::present::scene::FogTile;

constexpr int32_t edge = oa::present::scene::fog_tile_pixels;
constexpr int32_t half_cell = edge / 2;
constexpr uint32_t unseen_alpha = 0xff; ///< a corner's alpha over ground never seen

/// Rounds a division down.
constexpr int32_t floor_divided(int32_t value, int32_t by) noexcept {
    return value / by - (value % by < 0 ? 1 : 0);
}

/// Lays an empty grid over the view and the cells past its edges
/// (KingdomsFrame::fog_beyond), its tiles in step with the frame's first
/// rectangle.
void lay_grid(KingdomsFrame& frame, int32_t left, int32_t top) {
    auto& fog = frame.fog;
    fog = {};
    const int32_t beyond = frame.fog_beyond * edge;
    // The first tile starts on the view's first pixel or before it.
    fog.offset_x = left - (floor_divided(left - 1, edge) + 1) * edge - beyond;
    fog.offset_z = top - (floor_divided(top - 1, edge) + 1) * edge - beyond;
    // Zoomed out, the view shows more of the map than the frame has pixels. Its
    // size is rounded to whole map pixels, and part of the next one can show.
    const auto& view = frame.view;
    const int32_t right = std::max(view.width, view.clip.right) + 1 + beyond;
    const int32_t bottom = std::max(view.height, view.clip.bottom) + 1 + beyond;
    fog.width = (right - fog.offset_x + edge - 1) / edge;
    fog.height = (bottom - fog.offset_z + edge - 1) / edge;
    fog.camera_x = frame.view.camera_x;
    fog.camera_y = frame.view.camera_y;
    fog.first_cell_x = floor_divided(fog.camera_x + fog.offset_x - half_cell, edge);
    fog.first_cell_z = floor_divided(fog.camera_y + fog.offset_z - half_cell, edge);
    frame.fog_tiles.assign(
        static_cast<std::size_t>(fog.width) * static_cast<std::size_t>(fog.height), FogTile{}
    );
    fog.tiles = frame.fog_tiles;
}

/// Drops the grid's columns before the map's first cell, whose ground that
/// cell's column reaches over.
void widen_left(KingdomsFrame& frame, int32_t dropped) {
    auto& fog = frame.fog;
    auto kept = frame.fog_tiles.begin();
    for (int32_t row = 0; row < fog.height; ++row) {
        const auto first = frame.fog_tiles.begin() + static_cast<std::ptrdiff_t>(row) * fog.width;
        kept = std::copy(first + dropped, first + fog.width, kept);
    }
    frame.fog_tiles.erase(kept, frame.fog_tiles.end());
    fog.width -= dropped;
    fog.offset_x += dropped * edge;
    fog.first_cell_x += dropped;
    fog.wide_left = true;
    fog.tiles = frame.fog_tiles;
}

/// Drops the grid's rows before the map's first cell likewise.
void widen_top(KingdomsFrame& frame, int32_t dropped) {
    auto& fog = frame.fog;
    frame.fog_tiles.erase(
        frame.fog_tiles.begin(),
        frame.fog_tiles.begin() + static_cast<std::ptrdiff_t>(dropped) * fog.width
    );
    fog.height -= dropped;
    fog.offset_z += dropped * edge;
    fog.first_cell_z += dropped;
    fog.wide_top = true;
    fog.tiles = frame.fog_tiles;
}

} // namespace

void record_shroud(
    KingdomsFrame& frame, const core::HandlerQuad& quad, const KingdomsSoftwareBackend& record
) {
    if (frame.shroud.empty())
        frame.fog_start = frame.draws.size();
    record_quad(frame, QuadList::shroud, 0, quad, record);

    const int32_t left = truncate_low32(quad[0].x);
    const int32_t top = truncate_low32(quad[0].y);
    const int32_t right = truncate_low32(quad[2].x);
    const int32_t bottom = truncate_low32(quad[2].y);
    auto& fog = frame.fog;
    if (frame.fog_tiles.empty())
        lay_grid(frame, left, top);

    // Clockwise from the top left, as the rectangle's corners go.
    using namespace oa::present::scene;
    constexpr std::array<uint8_t, 4> corners{
        fog_corner_top_left, fog_corner_top_right, fog_corner_bottom_right, fog_corner_bottom_left
    };
    FogTile tile{};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const uint32_t alpha = quad[corner].colour >> 24;
        if (alpha == unseen_alpha)
            tile.unmapped |= corners[corner];
        else if (alpha != 0)
            tile.unseen |= corners[corner];
    }
    // The tiles at the map's edge reach over a tile more. Tiles alike make one
    // rectangle however many there are, so only one that fades tells its width.
    const bool alike = tile.unmapped == fog_mask_full || tile.unseen == fog_mask_full;
    if (!fog.wide_top && bottom - top > edge)
        widen_top(frame, floor_divided(bottom - 1 - fog.offset_z, edge));
    if (!fog.wide_left && !alike && right - left > edge)
        widen_left(frame, floor_divided(right - 1 - fog.offset_x, edge));
    const int32_t row = floor_divided(bottom - 1 - fog.offset_z, edge);
    const int32_t end = floor_divided(right - 1 - fog.offset_x, edge) + 1;
    if (row < 0 || row >= fog.height)
        return;
    const int32_t first =
        alike ? std::max(floor_divided(left - fog.offset_x, edge), 0) : std::max(end - 1, 0);
    for (int32_t column = first; column < std::min(end, fog.width); ++column)
        frame.fog_tiles
            [static_cast<std::size_t>(row) * static_cast<std::size_t>(fog.width) +
             static_cast<std::size_t>(column)] = tile;
}

} // namespace oa::kingdoms::present::scene

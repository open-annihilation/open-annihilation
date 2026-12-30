// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What one game's map provides to the card's terrain and to a software
// rasteriser: the pictures a 32-pixel cell is drawn from, the height at a
// map pixel, and the map's light. The atlas copies each cell's indices
// before it asks again. A null light, or a light that is off, means no sun
// and no sun shadow.
#pragma once

#include <atomic>
#include <cstdint>
#include <string_view>

namespace oa::present::materials {
struct MapLight;
}

namespace oa::present::scene {

/// Edge of one terrain cell, in map pixels. Every game's cell is this size.
inline constexpr int32_t terrain_cell_edge = 32;

/// One 32-pixel cell: which picture it is taken from, and where in that
/// picture its origin lies.
struct TerrainCell {
    uint32_t picture{}; ///< the picture; at or past TerrainSource::pictures, the cell has none
    uint16_t u{};       ///< column of the cell's origin in the picture
    uint16_t v{};       ///< row of the cell's origin in the picture
};

/// Gives a map just loaded, or changed, its number (TerrainSource::revision).
///
/// @return a number above 0 that no other map of the run has
[[nodiscard]] inline uint64_t new_terrain_revision() noexcept {
    static std::atomic<uint64_t> last{0};
    return last.fetch_add(1, std::memory_order_relaxed) + 1;
}

/// One game's terrain pictures, heights and map light.
struct TerrainSource {
    void* context{}; ///< handed to `cell`, `indices` and `height`
    /// Changes whenever a cell, a picture or a height may differ from what the
    /// source gave before, so that a drawer keeps its own copy of the map
    /// until then (new_terrain_revision).
    uint64_t revision{};

    int32_t cells_x{};      ///< cells across the map
    int32_t cells_y{};      ///< cells down the map
    uint32_t pictures{};    ///< pictures `indices` can be asked for
    int32_t picture_side{}; ///< pixels along one edge of every picture

    /// Gives the cell at a map column and row. Required.
    ///
    /// @param context TerrainSource::context
    /// @param x the cell's column
    /// @param y the cell's row
    /// @return the cell; a picture at or past `pictures` is one the map lacks
    TerrainCell (*cell)(void* context, int32_t x, int32_t y){};

    /// Gives one picture's palette indices, row by row, `picture_side` bytes
    /// a row. Required. The pointer stays valid until the source is next
    /// asked, so a caller copies a cell before it asks again. Null: the
    /// picture is not there, or it is shorter than a cell.
    ///
    /// @param context TerrainSource::context
    /// @param picture the picture, below `pictures`
    /// @return the indices, or null
    const uint8_t* (*indices)(void* context, uint32_t picture){};

    /// Gives the height at a map pixel. Required.
    ///
    /// @param context TerrainSource::context
    /// @param x the map pixel's column
    /// @param z the map pixel's row
    /// @return the height; 0 where the map has none
    int32_t (*height)(void* context, int32_t x, int32_t z){};

    /// The name a graphics pack may give the map's ground another picture by,
    /// which covers every cell. It outlives the source. Empty: the cells'
    /// pictures are always the game's own.
    std::string_view name{};

    /// The map's sun. Null, or a light that is off: no sun and no sun shadow.
    const materials::MapLight* light{};
};

} // namespace oa::present::scene

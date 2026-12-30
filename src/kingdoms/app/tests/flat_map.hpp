// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A flat map of one tile picture. Scene tests stand a frame on it when they
// do not need a height field. The source's callbacks keep the address of
// this object, so it is not copied.
#pragma once

#include "oa/present/scene/terrain_source.hpp"

#include <cstdint>
#include <vector>

namespace oa::kingdoms::app::test {

/// One picture, every height 0.
struct FlatMap {
    std::vector<uint8_t> picture;
    oa::present::scene::TerrainSource source{};

    /// @param across cells across the map
    /// @param down cells down the map
    /// @param tile the index every texel of the one picture holds
    FlatMap(int32_t across, int32_t down, uint8_t tile)
        : picture(
              std::size_t{oa::present::scene::terrain_cell_edge} *
                  oa::present::scene::terrain_cell_edge,
              tile
          ) {
        source.context = this;
        source.revision = oa::present::scene::new_terrain_revision();
        source.cells_x = across;
        source.cells_y = down;
        source.pictures = 1;
        source.picture_side = oa::present::scene::terrain_cell_edge;
        source.cell = [](void*, int32_t, int32_t) { return oa::present::scene::TerrainCell{}; };
        source.indices = [](void* owner, uint32_t) -> const uint8_t* {
            return static_cast<const FlatMap*>(owner)->picture.data();
        };
        source.height = [](void*, int32_t, int32_t) -> int32_t { return 0; };
    }

    FlatMap(const FlatMap&) = delete;
    FlatMap& operator=(const FlatMap&) = delete;
    FlatMap(FlatMap&&) = delete;
    FlatMap& operator=(FlatMap&&) = delete;
};

} // namespace oa::kingdoms::app::test

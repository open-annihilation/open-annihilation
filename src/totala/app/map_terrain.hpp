// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A tile map as a terrain source of its own, for a scene drawn beside the
// match's: a check's own water, or a test's few tiles.
#pragma once

#include "oa/formats/tnt.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <cstddef>

namespace oa::app {

/// A map bound as a terrain source, which borrows the map and stays where it
/// was made.
class MapTerrain {
  public:

    /// Binds a map as it stands. A map changed later is bound again (bind).
    ///
    /// @param map the map; one with fewer heights than its size asks for is a
    ///     source without cells
    explicit MapTerrain(const oa::formats::tnt::Map& map) noexcept { bind(map); }

    /// Binds a map again, after a change to it.
    ///
    /// @param map the map as it stands now
    void bind(const oa::formats::tnt::Map& map) noexcept {
        const auto cells = std::size_t{map.attribute_width} * map.attribute_height;
        binding_.map = map.attributes.size() < cells ? nullptr : &map;
        binding_.revision = oa::present::scene::new_terrain_revision();
        oa::present::gpu_world::bind_tile_source(source_, binding_);
    }

    MapTerrain(const MapTerrain&) = delete;
    MapTerrain& operator=(const MapTerrain&) = delete;
    ~MapTerrain() = default;

    /// Returns the source.
    ///
    /// @return the source, valid while this object and the map are
    [[nodiscard]] const oa::present::scene::TerrainSource& source() const noexcept {
        return source_;
    }

  private:

    oa::present::gpu_world::TileSourceBinding binding_{};
    oa::present::scene::TerrainSource source_{};
};

} // namespace oa::app

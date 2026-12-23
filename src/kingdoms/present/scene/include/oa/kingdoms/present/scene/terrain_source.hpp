// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms map as the shared terrain source
// (oa/present/scene/terrain_source.hpp): its 256-pixel ground sections are the
// source's pictures, and each 32-pixel square of the map lies in one of them.
#pragma once

#include "oa/kingdoms/core/game/terrain.h"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace oa::kingdoms::present::scene {

/// What a map's owner lends its terrain source. The arrays outlive the source.
struct TerrainBinding {
    /// The section and the place in it of each 32-pixel square, row by row.
    std::span<const KingdomsTerrainTexel> squares{};
    int32_t columns{};   ///< squares across the map
    int32_t rows{};      ///< squares down the map
    uint32_t sections{}; ///< ground sections the squares can name
    void* context{};     ///< handed to `section`
    /// Gives a section's palette indices, 256 rows of 256. Required. They stay
    /// valid until the next call. Null: the game has no such picture.
    const uint8_t* (*section)(void* context, uint32_t section){};
    /// The height of the map's first 16-pixel cell. Null: the ground is flat.
    const uint8_t* heights{};
    std::size_t height_stride{1}; ///< bytes from one cell's height to the next
    uint64_t revision{};          ///< TerrainSource::revision of the map as it stands
    /// The map file's name in the archives (map_archive_name), which a pack
    /// may give the ground another picture by; empty for none.
    std::string name{};
    /// The sun an installed pack gives the map, off for none.
    oa::present::materials::MapLight light{};
};

/// Fills a terrain source from a map.
///
/// The height at a map pixel is that of the 16-pixel cell it lies in, two
/// cells to a square's edge; a pixel outside the map takes the nearest cell's.
///
/// @param[out] source the source, which keeps the binding's address
/// @param binding the map, which outlives the source
void bind_terrain_source(
    oa::present::scene::TerrainSource& source, TerrainBinding& binding
) noexcept;

} // namespace oa::kingdoms::present::scene

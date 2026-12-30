// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/terrain_source.hpp"

#include <algorithm>

namespace oa::kingdoms::present::scene {
namespace {

using oa::present::scene::terrain_cell_edge;
using oa::present::scene::TerrainCell;

constexpr int32_t section_edge = 256;
constexpr int32_t height_cell_edge = 16;
constexpr int32_t height_cells_per_square = terrain_cell_edge / height_cell_edge;

TerrainCell square_at(void* context, int32_t x, int32_t y) {
    const auto& map = *static_cast<const TerrainBinding*>(context);
    TerrainCell cell{map.sections, 0, 0};
    if (x < 0 || y < 0 || x >= map.columns || y >= map.rows)
        return cell;
    const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(map.columns) +
                       static_cast<std::size_t>(x);
    if (index >= map.squares.size())
        return cell;
    const KingdomsTerrainTexel square = map.squares[index];
    cell.picture = square.tile;
    cell.u = static_cast<uint16_t>(square.u * terrain_cell_edge);
    cell.v = static_cast<uint16_t>(square.v * terrain_cell_edge);
    return cell;
}

const uint8_t* section_indices(void* context, uint32_t section) {
    const auto& map = *static_cast<const TerrainBinding*>(context);
    return section < map.sections ? map.section(map.context, section) : nullptr;
}

int32_t height_at(void* context, int32_t x, int32_t z) {
    const auto& map = *static_cast<const TerrainBinding*>(context);
    const int32_t columns = map.columns * height_cells_per_square;
    const int32_t rows = map.rows * height_cells_per_square;
    if (!map.heights || columns <= 0 || rows <= 0)
        return 0;
    const auto column = static_cast<std::size_t>(std::clamp(x / height_cell_edge, 0, columns - 1));
    const auto row = static_cast<std::size_t>(std::clamp(z / height_cell_edge, 0, rows - 1));
    return map.heights[(row * static_cast<std::size_t>(columns) + column) * map.height_stride];
}

} // namespace

void bind_terrain_source(
    oa::present::scene::TerrainSource& source, TerrainBinding& binding
) noexcept {
    source.context = &binding;
    source.revision = binding.revision;
    source.cells_x = binding.columns;
    source.cells_y = binding.rows;
    source.pictures = binding.sections;
    source.picture_side = section_edge;
    source.cell = square_at;
    source.indices = section_indices;
    source.height = height_at;
    source.name = binding.name;
    source.light = binding.light.enabled ? &binding.light : nullptr;
}

} // namespace oa::kingdoms::present::scene

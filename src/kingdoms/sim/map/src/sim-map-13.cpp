// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature words, packed path costs, path rectangles, structure placement and
// road footprints.

#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::map {
namespace {

using MoveClass = data::defs_movement::MovementClass;

/// Rows packed into one grid word.
constexpr uint32_t path_cost_rows_per_word = 8;

/// Arithmetic shift from a row to its group of eight.
constexpr int32_t path_cost_group_shift = 3;

/// Low bits of a row, selecting its slot in the word.
constexpr uint32_t path_cost_row_mask = path_cost_rows_per_word - 1;

/// Bits from one row's slot to the next.
constexpr uint32_t path_cost_bits_per_row = 4;

/// Bits replaced when a cost is stored. The top bit of the slot stays.
constexpr uint32_t path_cost_written_mask = 7;

/// Shift from a 16.16 position down to a cell index.
constexpr int32_t cell_index_shift = 20;

/// Half a cell, in 16.16 world units.
constexpr int32_t half_cell = OA_KINGDOMS_CELL / 2;

/// Half-cells across one cell. A rebuilt position counts the footprint plus twice the cell.
constexpr int32_t half_cells_per_cell = 2;

/// Shift that places a height byte in the integer half of a 16.16 height.
constexpr int32_t height_world_shift = 16;

/// Shift from the x cell to the z cell inside a packed cell.
constexpr int32_t packed_cell_z_shift = 16;

/// Added to an inclusive extent so the walk stops one cell past it.
constexpr int32_t inclusive_extent_end = 1;

static_assert(OA_KINGDOMS_CELL == (1 << cell_index_shift));
static_assert(half_cell * half_cells_per_cell == OA_KINGDOMS_CELL);
static_assert(path_cost_rows_per_word == (1u << path_cost_group_shift));
static_assert(sizeof(MoveClass::kept) >= sizeof(uint32_t) * 2);

/// Reads the first word of a class's kept bytes as a signed column count.
[[nodiscard]] int32_t grid_columns(const MoveClass& move_class) noexcept {
    int32_t columns = 0;
    std::memcpy(&columns, move_class.kept, sizeof columns);
    return columns;
}

/// Reads the grid width and height from the first two words of kept bytes.
void grid_size(const MoveClass& move_class, uint32_t& width, uint32_t& height) noexcept {
    std::memcpy(&width, move_class.kept, sizeof width);
    std::memcpy(&height, move_class.kept + sizeof width, sizeof height);
}

/// Cell index of a 16.16 position pulled onto the footprint grid.
[[nodiscard]] int16_t cell_on_footprint(int32_t position, int16_t footprint) noexcept {
    const uint32_t pulled = static_cast<uint32_t>(static_cast<int32_t>(footprint)) *
                            static_cast<uint32_t>(static_cast<int32_t>(-half_cell));
    const uint32_t sum =
        static_cast<uint32_t>(position) + pulled + static_cast<uint32_t>(half_cell);
    return static_cast<int16_t>(static_cast<int32_t>(sum) >> cell_index_shift);
}

/// 16.16 position rebuilt from a footprint and a cell index.
[[nodiscard]] int32_t position_on_footprint(int16_t footprint, int16_t cell) noexcept {
    const int32_t steps =
        static_cast<int32_t>(footprint) + static_cast<int32_t>(cell) * half_cells_per_cell;
    return static_cast<int32_t>(static_cast<uint32_t>(steps) * static_cast<uint32_t>(half_cell));
}

/// Sign-extended x cell from a packed cell.
[[nodiscard]] int32_t packed_x(uint32_t packed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(packed));
}

/// Sign-extended z cell from a packed cell.
[[nodiscard]] int32_t packed_z(uint32_t packed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(packed >> packed_cell_z_shift));
}

} // namespace

uint16_t feature_index(const KingdomsGame& game, const MapPlot& plot) noexcept {
    const uint16_t word = plot.feature;
    if (word < feature_index_limit) {
        return word;
    }
    if (word != feature_continuation) {
        return feature_none;
    }
    const uint32_t steps =
        static_cast<uint32_t>(plot.back_z) * static_cast<uint32_t>(game.map_tiles_x) +
        static_cast<uint32_t>(plot.back_x);
    const MapPlot* const anchor = &plot - static_cast<std::ptrdiff_t>(steps);
    return anchor->feature;
}

void store_path_cost(
    const MoveClass& move_class, uint32_t* cells, int32_t column, int32_t row, uint32_t cost
) noexcept {
    const int32_t group = row >> path_cost_group_shift;
    const uint32_t index =
        static_cast<uint32_t>(grid_columns(move_class)) * static_cast<uint32_t>(group) +
        static_cast<uint32_t>(column);
    uint32_t* const slot = cells + static_cast<std::ptrdiff_t>(static_cast<int32_t>(index));
    const uint32_t shift =
        (static_cast<uint32_t>(row) & path_cost_row_mask) * path_cost_bits_per_row;
    const uint32_t clear = ~(path_cost_written_mask << shift);
    *slot = (*slot & clear) | (cost << shift);
}

void visit_path_rectangle(
    MoveClass& move_class, uint32_t origin, uint32_t extent, const PathScoreHooks& hooks
) {
    const int32_t origin_x = packed_x(origin);
    const int32_t origin_z = packed_z(origin);
    const int32_t extent_x = packed_x(extent);
    const int32_t extent_z = packed_z(extent);
    int32_t x0 = origin_x - static_cast<int32_t>(move_class.footprint_x);
    int32_t z0 = origin_z - static_cast<int32_t>(move_class.footprint_z);
    if (x0 < 0) {
        x0 = 0;
    }
    if (z0 < 0) {
        z0 = 0;
    }
    uint32_t x_end = static_cast<uint32_t>(extent_x + inclusive_extent_end + origin_x);
    uint32_t z_end = static_cast<uint32_t>(extent_z + inclusive_extent_end + origin_z);
    uint32_t grid_x = 0;
    uint32_t grid_z = 0;
    grid_size(move_class, grid_x, grid_z);
    if (grid_x < x_end) {
        x_end = grid_x;
    }
    if (grid_z < z_end) {
        z_end = grid_z;
    }
    const int32_t x_limit = static_cast<int32_t>(x_end);
    const int32_t z_limit = static_cast<int32_t>(z_end);
    if (x0 >= x_limit || z0 >= z_limit) {
        return;
    }
    for (int32_t z = z0; z < z_limit; ++z) {
        for (int32_t x = x0; x < x_limit; ++x) {
            if (hooks.score_cell == nullptr) {
                continue;
            }
            hooks.score_cell(hooks.context, &move_class, x, z);
            hooks.score_cell(hooks.context, &move_class, x, z);
        }
    }
}

void snap_structure_position(
    const KingdomsUnitDef& def,
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const CellHeightHooks& hooks
) {
    if (def.bmcode != 0) {
        return;
    }
    const int16_t cell_x = cell_on_footprint(pos_x, def.footprint_x);
    const int16_t cell_z = cell_on_footprint(pos_z, def.footprint_z);
    pos_x = position_on_footprint(def.footprint_x, cell_x);
    pos_z = position_on_footprint(def.footprint_z, cell_z);
    uint8_t height = 0;
    if (hooks.footprint_height != nullptr) {
        const uint32_t packed =
            static_cast<uint32_t>(static_cast<uint16_t>(cell_x)) |
            (static_cast<uint32_t>(static_cast<uint16_t>(cell_z)) << packed_cell_z_shift);
        height = hooks.footprint_height(hooks.context, &def, packed);
    }
    pos_y = static_cast<int32_t>(static_cast<uint32_t>(height) << height_world_shift);
}

int32_t footprint_on_road(const KingdomsUnit& unit, const PlotAtHooks& hooks) {
    if (unit.motion == 0 || (unit.flags & occupy_mask) != occupy_ground) {
        return 0;
    }
    int32_t z = unit.cell[1];
    if (z > static_cast<int32_t>(unit.footprint_z) - 1 + z) {
        return 1;
    }
    do {
        int32_t x = unit.cell[0];
        if (x <= static_cast<int32_t>(unit.footprint_x) - 1 + x) {
            do {
                const MapPlot* plot = nullptr;
                if (hooks.plot_at != nullptr) {
                    plot = hooks.plot_at(hooks.context, x, z);
                }
                if (plot == nullptr || (plot->marks & plot_mark_road) == 0) {
                    return 0;
                }
                x += 1;
            } while (x <= static_cast<int32_t>(unit.footprint_x) - 1 +
                              static_cast<int32_t>(unit.cell[0]));
        }
        z += 1;
    } while (z <= static_cast<int32_t>(unit.footprint_z) - 1 + static_cast<int32_t>(unit.cell[1]));
    return 1;
}

std::span<const std::string_view> map_cell_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::map

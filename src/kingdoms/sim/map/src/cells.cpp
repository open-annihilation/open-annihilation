// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature words, packed path costs, structure placement and road footprints.

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/sim/build_site.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

/// Shift from the x cell to the z cell inside a packed cell.
constexpr int32_t packed_cell_z_shift = 16;

static_assert(path_cost_rows_per_word == (1u << path_cost_group_shift));
static_assert(sizeof(MoveClass::kept) >= sizeof(uint32_t) * 2);

/// Names `name` and ends the program.
[[noreturn]] void end_not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Reads the first word of a class's kept bytes as a signed column count.
[[nodiscard]] int32_t grid_columns(const MoveClass& move_class) noexcept {
    int32_t columns = 0;
    std::memcpy(&columns, move_class.kept, sizeof columns);
    return columns;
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

void map_store_packed_3bit(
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

void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def,
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const CellHeightHooks& hooks
) {
    oa::sim::build_site::snap_to_build_grid(
        def,
        def.bmcode,
        pos_x,
        pos_y,
        pos_z,
        hooks,
        [](const CellHeightHooks& map,
           const KingdomsUnitDef& unit,
           oa::sim::build_site::Origin origin) {
            if (map.footprint_height == nullptr) {
                end_not_implemented("footprint_height");
            }
            const auto packed = static_cast<uint16_t>(origin.x) |
                                (static_cast<uint32_t>(origin.z) << packed_cell_z_shift);
            return map.footprint_height(map.context, &unit, packed);
        }
    );
}

int32_t map_footprint_cells_marked(const KingdomsUnit& unit, const PlotAtHooks& hooks) {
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
                if (hooks.plot_at == nullptr) {
                    end_not_implemented("plot_at");
                }
                const MapPlot* plot = hooks.plot_at(hooks.context, x, z);
                if (!plot || (plot->marks & plot_mark_road) == 0) {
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

} // namespace oa::kingdoms::sim::map

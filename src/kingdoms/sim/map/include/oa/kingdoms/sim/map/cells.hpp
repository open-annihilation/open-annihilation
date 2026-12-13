// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature words, packed path costs, path rectangles, structure placement and
// road footprints.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// Bytes of one terrain cell.
inline constexpr std::size_t map_plot_bytes = 14;

/// A feature word below this is a feature index.
inline constexpr uint16_t feature_index_limit = 0xfffa;

/// The cell points back at the feature's anchor.
inline constexpr uint16_t feature_continuation = 0xfffe;

/// No feature on the cell.
inline constexpr uint16_t feature_none = 0xffff;

/// Set on a plot whose cell is a road.
inline constexpr uint16_t plot_mark_road = 0x8000;

/// Low two bits of a unit's flags: none, ground or air.
inline constexpr uint32_t occupy_mask = 3;

/// The unit stands on the ground.
inline constexpr uint32_t occupy_ground = 1;

/// One terrain cell.
///
/// Cells sit in one array, row by row. A continuation steps toward the start
/// of that array to the feature's anchor.
struct MapPlot {
    uint16_t ground_unit{};
    uint16_t air_unit{};
    uint8_t height{};
    uint8_t high_height{}; ///< highest corner of this cell
    uint8_t low_height{};  ///< lowest corner of this cell
    uint8_t metal{};
    uint16_t feature{};
    /// Rows back to the feature's anchor cell.
    uint8_t back_z{};
    /// Columns back to the feature's anchor cell.
    uint8_t back_x{};
    /// Cell marks. plot_mark_road is set on a road.
    uint16_t marks{};
};

OA_ASSERT_SIZE(MapPlot, map_plot_bytes);
OA_ASSERT_OFFSET(MapPlot, ground_unit, 0x0);
OA_ASSERT_OFFSET(MapPlot, air_unit, 0x2);
OA_ASSERT_OFFSET(MapPlot, height, 0x4);
OA_ASSERT_OFFSET(MapPlot, high_height, 0x5);
OA_ASSERT_OFFSET(MapPlot, low_height, 0x6);
OA_ASSERT_OFFSET(MapPlot, metal, 0x7);
OA_ASSERT_OFFSET(MapPlot, feature, 0x8);
OA_ASSERT_OFFSET(MapPlot, back_z, 0xa);
OA_ASSERT_OFFSET(MapPlot, back_x, 0xb);
OA_ASSERT_OFFSET(MapPlot, marks, 0xc);

/// Height of a structure footprint.
///
/// A null function pointer stores a height of 0. The horizontal position is
/// still snapped.
struct CellHeightHooks {
    void* context{};

    /// Height byte at one footprint cell.
    ///
    /// The low half of `packed_cell` is the x cell and the high half is the z
    /// cell, both signed.
    uint8_t (*footprint_height)(void* context, const KingdomsUnitDef* def, uint32_t packed_cell){};
};

/// Scores cells of a path rectangle.
struct PathScoreHooks {
    void* context{};

    /// Scores one cell. Called twice for each cell that remains after the clamp.
    ///
    /// Null walks the rectangle and scores nothing.
    void (*score_cell)(
        void* context, data::defs_movement::MovementClass* move_class, int32_t x, int32_t z
    ){};
};

/// Looks up the plot under a footprint cell.
struct PlotAtHooks {
    void* context{};

    /// Plot at cell `x`, `z`, or null when that cell is off the map.
    ///
    /// A null function pointer is an off-map cell.
    const MapPlot* (*plot_at)(void* context, int32_t x, int32_t z){};
};

/// Returns the feature index stored on a plot.
///
/// A word below feature_index_limit is that index. feature_continuation steps
/// back to the anchor, `back_z` rows times the map width plus `back_x`
/// columns, and returns the anchor's feature word as stored. Every other word
/// at or above the limit is feature_none.
///
/// @param game match whose map width counts the rows stepped back
/// @param plot cell whose feature word is read
/// @return the feature index, or feature_none when the cell has none
/// @quirk A continuation returns the anchor word even when that word is itself
///        a sentinel, and it does not step back a second time.
/// @quirk A continuation whose step is zero returns its own word.
[[nodiscard]] uint16_t feature_index(const KingdomsGame& game, const MapPlot& plot) noexcept;

/// Stores one path cost in a packed grid.
///
/// Eight rows share one word, and each row occupies four bits. The column
/// count is the first word of the class's kept bytes. The word index is that
/// count times the row's group of eight, plus the column. The row group of a
/// negative row lies before `cells`.
///
/// @param move_class class whose kept bytes supply the column count
/// @param[in,out] cells packed grid words
/// @param column column in the grid
/// @param row row in the grid, negative when the word lies before `cells`
/// @param cost cost written into the row's slot
/// @quirk Only three bits of the slot are cleared. A cost wider than three
///        bits spills into the next slot, and the top bit of the slot is left
///        as it was.
void store_path_cost(
    const data::defs_movement::MovementClass& move_class,
    uint32_t* cells,
    int32_t column,
    int32_t row,
    uint32_t cost
) noexcept;

/// Scores every cell of a path rectangle that lies on the grid.
///
/// The low half of `origin` and `extent` is the x cell and the high half is
/// the z cell, both signed. The start is the origin minus the class footprint.
/// The end is one past the origin plus the extent. A start west or north of
/// the grid is pulled to the origin. An end past the grid is pulled back to
/// the grid size, which is the first two words of the class's kept bytes
/// (width, then height), read as unsigned counts. x runs inside z.
///
/// @param[in,out] move_class class whose footprint and grid size are read
/// @param origin packed cell where the rectangle starts
/// @param extent packed size added to the origin
/// @param hooks cell score, called twice on each cell that remains
/// @quirk Each remaining cell is scored twice.
/// @quirk An end that steps back past zero is treated as a huge count, so the
///        clamp pulls that side out to the grid size.
void visit_path_rectangle(
    data::defs_movement::MovementClass& move_class,
    uint32_t origin,
    uint32_t extent,
    const PathScoreHooks& hooks
);

/// Places a structure on its footprint cells and stores the footprint height.
///
/// A definition whose movement code is not 0 is left where it stands, and its
/// height is not read. Otherwise each horizontal 16.16 position is pulled back
/// by the footprint times half a cell, pushed forward by half a cell, and
/// shifted down by one cell. The low sixteen bits of that cell index are kept.
/// The stored position is the footprint plus twice the cell, times half a
/// cell. The vertical position becomes the footprint height, with the height
/// byte in the integer half.
///
/// @param def unit definition whose footprint and movement code are read
/// @param[in,out] pos_x horizontal position, in 16.16 world units
/// @param[in,out] pos_y vertical position, in 16.16 world units
/// @param[in,out] pos_z depth position, in 16.16 world units
/// @param hooks footprint height; a null height stores 0
/// @quirk The cell index is truncated to sixteen bits before the position is
///        rebuilt, and the multiply wraps after thirty-two bits.
/// @quirk A null height hook still moves the horizontal position.
void snap_structure_position(
    const KingdomsUnitDef& def,
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const CellHeightHooks& hooks
);

/// Reports whether a moving ground unit's footprint lies on road cells.
///
/// The unit must have motion, and the low two bits of its flags must be
/// occupy_ground. Each cell from the unit's cell through the last footprint
/// cell is looked up. A missing plot, or a plot whose marks lack
/// plot_mark_road, rejects the footprint.
///
/// @param unit unit whose motion, flags, cell and footprint are read
/// @param hooks plot lookup; a null lookup is an off-map cell
/// @return 1 when every footprint cell is a road, otherwise 0
/// @quirk A footprint whose width or height is not positive counts as on a
///        road once the unit is moving on the ground.
/// @quirk Flag bits above the low two do not change the answer.
[[nodiscard]] int32_t footprint_on_road(const KingdomsUnit& unit, const PlotAtHooks& hooks);

/// Names of the cell routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> map_cell_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map

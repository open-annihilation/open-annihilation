// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints on the plot grid, cell grades, shore steps, aim points and spray.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// Set while a unit's footprint still has to be written onto the plots.
inline constexpr uint32_t unit_footprint_pending = 0x00800000u;

/// Set when a footprint write met a live unit that did not give up its cells.
inline constexpr uint32_t unit_overlap_noticed = 0x00400000u;

/// A yard cell blocks movement and sets the solid plot mark.
inline constexpr uint8_t yard_solid = 0x01;

/// Low bit of the two-bit yard occupancy mask.
inline constexpr uint8_t yard_occupy_low = 0x02;

/// High bit of the two-bit yard occupancy mask. Chosen when the script bit is clear.
inline constexpr uint8_t yard_occupy_high = 0x04;

/// Yard bits that claim a cell for a unit.
inline constexpr uint8_t yard_occupy = 0x06;

/// The yard cell contributes its corner heights.
inline constexpr uint8_t yard_sample_height = 0x08;

/// The yard cell raises the extra high corner.
inline constexpr uint8_t yard_extra_height = 0x10;

/// The yard cell rejects a blocking feature.
inline constexpr uint8_t yard_blocking_feature = 0x20;

/// The yard cell rejects an indestructible feature.
inline constexpr uint8_t yard_indestructible_feature = 0x40;

/// The yard cell counts a sacred-site feature.
inline constexpr uint8_t yard_sacred_site = 0x80;

/// Script bit that selects the low occupancy yard bit instead of the high one.
inline constexpr uint8_t script_bit_yard_low = 0x04;

/// Seat status that, with an occupied seat, lets another unit take the cell.
inline constexpr uint8_t seat_status_yield = 3;

/// Plot mark set on a yard cell a gate closes.
inline constexpr uint16_t plot_mark_gate = 0x2000;

/// Plot mark set on a solid yard cell.
inline constexpr uint16_t plot_mark_solid = 0x1000;

/// Both solid and gate marks. Clearing a solid yard cell drops this pair.
inline constexpr uint16_t plot_mark_solid_and_gate = plot_mark_solid | plot_mark_gate;

/// Aim flag: follow the carried unit. aim_force_plain wins when both are set.
inline constexpr uint16_t aim_use_carried = 0x0001;

/// Aim flag: add the carried unit's heading offset to the aim point.
inline constexpr uint16_t aim_add_heading = 0x0002;

/// Aim flag: leave the stored height in place.
inline constexpr uint16_t aim_keep_height = 0x0008;

/// Aim flag: add the heading bias before the heading offset.
inline constexpr uint16_t aim_add_bias = 0x0040;

/// Aim flag: use the plain height even when aim_use_carried is set.
inline constexpr uint16_t aim_force_plain = 0x0080;

/// Grades stored for one search. Seventeen cells on a side.
inline constexpr int32_t grade_window_side = 17;

/// Words in a grade window: the side squared.
inline constexpr int32_t grade_window_cells = grade_window_side * grade_window_side;

/// Empty link in a spray pool. A live spray uses an index into the pool.
inline constexpr uint32_t spray_link_none = 0xffffffffu;

#pragma pack(push, 1)

/// One cell of the unit grid. The first unit sits after the leading bytes.
struct UnitGridCell {
    uint8_t leading[6]{};
    /// 0 when the cell is empty, otherwise one plus the unit's slot.
    uint32_t first{};
};

OA_ASSERT_SIZE(UnitGridCell, 10);
OA_ASSERT_OFFSET(UnitGridCell, first, 6);

#pragma pack(pop)

/// Grades remembered for a seventeen-by-seventeen patch of cells.
///
/// A stored grade is one more than the grade returned to the caller. Zero in
/// a slot means the cell has not been graded. The window belongs to the caller.
struct CellGradeWindow {
    int32_t origin_x{};
    int32_t origin_z{};
    int32_t cells[grade_window_cells]{};
};

/// Limits used while grading one unit's move.
///
/// The ignored unit is one plus a slot, or 0 to ignore nobody. The two tick
/// limits are compared unsigned with the occupant's motion tick.
struct CellGrader {
    uint8_t before[4]{};
    int16_t span_x{};
    int16_t span_z{};
    int16_t below_limit{};
    int16_t above_limit{};
    int16_t band_low{};
    int16_t band_high{};
    uint8_t slope_above_hard{};
    uint8_t slope_above_soft{};
    uint8_t slope_below_hard{};
    uint8_t slope_below_soft{};
    uint8_t gap[0x328]{};
    uint32_t ignore_unit{};
    uint8_t gap_after_ignore[0xc]{};
    uint32_t tick_soft{};
    uint32_t tick_hard{};
};

OA_ASSERT_SIZE(CellGrader, 0x354);
OA_ASSERT_OFFSET(CellGrader, span_x, 0x4);
OA_ASSERT_OFFSET(CellGrader, span_z, 0x6);
OA_ASSERT_OFFSET(CellGrader, below_limit, 0x8);
OA_ASSERT_OFFSET(CellGrader, above_limit, 0xa);
OA_ASSERT_OFFSET(CellGrader, band_low, 0xc);
OA_ASSERT_OFFSET(CellGrader, band_high, 0xe);
OA_ASSERT_OFFSET(CellGrader, slope_above_hard, 0x10);
OA_ASSERT_OFFSET(CellGrader, slope_above_soft, 0x11);
OA_ASSERT_OFFSET(CellGrader, slope_below_hard, 0x12);
OA_ASSERT_OFFSET(CellGrader, slope_below_soft, 0x13);
OA_ASSERT_OFFSET(CellGrader, ignore_unit, 0x33c);
OA_ASSERT_OFFSET(CellGrader, tick_soft, 0x34c);
OA_ASSERT_OFFSET(CellGrader, tick_hard, 0x350);

/// One spray droplet. Links are indexes into the caller's pool.
struct WaterSpray {
    uint32_t next{};
    uint32_t prev{};
    uint8_t gap[4]{};
    uint32_t phase_value{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t dx{};
    int32_t dy{};
    int32_t dz{};
    int32_t phase{};
    int32_t phase_delay{};
    int32_t countdown{};
};

OA_ASSERT_SIZE(WaterSpray, 0x34);
OA_ASSERT_OFFSET(WaterSpray, phase_value, 0xc);
OA_ASSERT_OFFSET(WaterSpray, x, 0x10);
OA_ASSERT_OFFSET(WaterSpray, y, 0x14);
OA_ASSERT_OFFSET(WaterSpray, z, 0x18);
OA_ASSERT_OFFSET(WaterSpray, dx, 0x1c);
OA_ASSERT_OFFSET(WaterSpray, dy, 0x20);
OA_ASSERT_OFFSET(WaterSpray, dz, 0x24);
OA_ASSERT_OFFSET(WaterSpray, phase, 0x28);
OA_ASSERT_OFFSET(WaterSpray, phase_delay, 0x2c);
OA_ASSERT_OFFSET(WaterSpray, countdown, 0x30);

/// A ring of spray droplets. The sentinel is an index into the pool.
struct SprayList {
    uint8_t gap[8]{};
    uint32_t sentinel{};
    int32_t count{};
};

OA_ASSERT_SIZE(SprayList, 0x10);
OA_ASSERT_OFFSET(SprayList, sentinel, 8);
OA_ASSERT_OFFSET(SprayList, count, 0xc);

/// A sample that asks whether a point is at or above the sea.
struct SeaProbe {
    uint8_t gap[4]{};
    int32_t point[3]{};
    uint8_t gap_after_point[0x30]{};
    int32_t limit{};
};

OA_ASSERT_SIZE(SeaProbe, 0x44);
OA_ASSERT_OFFSET(SeaProbe, point, 4);
OA_ASSERT_OFFSET(SeaProbe, limit, 0x40);

#pragma pack(push, 1)

/// Aim request. Unit fields are one plus a slot, or 0 when absent.
struct AimPosition {
    uint8_t before[8]{};
    uint16_t flags{};
    uint8_t gap_after_flags[2]{};
    int16_t rise{};
    int16_t heading_bias{};
    int16_t piece{};
    uint32_t plain_unit{};
    uint8_t gap_after_plain[4]{};
    uint32_t carried_unit{};
    uint8_t gap_after_carried[8]{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t magnitude{};
};

OA_ASSERT_SIZE(AimPosition, 0x36);
OA_ASSERT_OFFSET(AimPosition, flags, 0x8);
OA_ASSERT_OFFSET(AimPosition, rise, 0xc);
OA_ASSERT_OFFSET(AimPosition, heading_bias, 0xe);
OA_ASSERT_OFFSET(AimPosition, piece, 0x10);
OA_ASSERT_OFFSET(AimPosition, plain_unit, 0x12);
OA_ASSERT_OFFSET(AimPosition, carried_unit, 0x1a);
OA_ASSERT_OFFSET(AimPosition, x, 0x26);
OA_ASSERT_OFFSET(AimPosition, y, 0x2a);
OA_ASSERT_OFFSET(AimPosition, z, 0x2e);
OA_ASSERT_OFFSET(AimPosition, magnitude, 0x32);

#pragma pack(pop)

/// Match tables the plot walks read. The match record stores these as
/// references, so the caller passes the arrays beside the match.
struct MapWorld {
    KingdomsGame* game{};
    MapPlot* plots{};
    KingdomsUnit* units{};
    /// Last unit the slot check accepts. The end is inclusive.
    KingdomsUnit* units_end{};
    const KingdomsUnitDef* definitions{};
    int32_t definition_count{};
    const KingdomsFeature* features{};
    UnitGridCell* unit_grid{};
    const uint16_t* sight_words{};
    /// Generator the flying-footprint restore draws from. No draw leaves it unread.
    uint32_t* random_state{};
};

/// Calls this unit does not make itself.
///
/// A null function the routine reaches ends the program and names the call.
/// The grid-bucket word is not a field of the unit: grid_link returns the
/// word kept beside that unit. Off the map the word equals the match altitude
/// limit. Zero means the unit is not in the grid.
struct FootprintHooks {
    void* context{};

    /// Height byte of one cell. Zero when the cell is off the map.
    uint8_t (*cell_height)(void* context, int16_t x, int16_t z){};

    /// Ground height at a world point, in the low 32 bits. Below the sea is negative
    /// relative to the sea byte when the point is over water.
    int32_t (*ground_height)(void* context, int32_t x, int32_t y, int32_t z){};

    /// Tick stored for a motion reference. The reference is the unit's motion field.
    uint32_t (*motion_tick)(void* context, oa_ref32 motion){};

    /// Stores the match tick on a motion reference.
    void (*note_motion_tick)(void* context, oa_ref32 motion, uint32_t tick){};

    /// Points the unit at a grid cell. The word is the altitude limit when the
    /// footprint is off the map, and otherwise the byte offset of the cell in
    /// the unit grid.
    void (*retarget_grid_link)(void* context, KingdomsUnit& unit, uint32_t link_word){};

    /// Takes the unit out of the unit grid.
    void (*unlink_grid_unit)(void* context, KingdomsUnit& unit){};

    /// Writes the unit onto the movement-class grids.
    void (*stamp_class_grids)(void* context, KingdomsUnit& unit){};

    /// Refreshes the window that covers a packed origin and a packed extent.
    void (*refresh_window)(void* context, uint32_t packed_origin, uint32_t packed_extent){};

    /// Grows the blocked footprint. The origin is one cell before the unit and
    /// the extent is the footprint plus two cells, both packed.
    void (*grow_footprint)(void* context, uint32_t packed_origin, uint32_t packed_extent){};

    /// Writes the three world coordinates of a piece on a carried unit.
    void (*aim_piece_point)(void* context, int32_t out[3], KingdomsUnit& unit, int16_t piece){};

    /// Byte added to a plain cruise altitude. It is the byte after the object
    /// the unit's grid link addresses.
    uint8_t (*cruise_extra)(void* context, const KingdomsUnit& unit){};

    /// The grid-bucket word kept beside the unit. The returned pointer is the word.
    uint32_t* (*grid_link)(void* context, KingdomsUnit& unit){};

    /// Yard bytes of a unit's definition. One byte per footprint cell, row by row.
    const uint8_t* (*yard_bytes)(void* context, const KingdomsUnit& unit){};

    /// Appends one slot on a flying unit's track list. The flying footprint binds this.
    void (*append_track)(void* context, KingdomsUnit& unit, uint16_t slot){};

    /// Removes one slot from a flying unit's track list. The flying footprint binds this.
    void (*remove_track)(void* context, KingdomsUnit& unit, uint16_t slot){};
};

/// Names of the footprint routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> footprint_not_implemented() noexcept;

/// Walks from a cell along a heading until the shore changes or the map ends.
///
/// The heading is scaled and both steps are subtracted from the cell centre,
/// so the walk runs back along the heading. The shore is the comparison of
/// the cell height plus ten with the sea. The walk stops on the first cell
/// whose comparison differs, or on the first cell off the map.
///
/// @param cell starting cell, x then z
/// @param heading direction, low 16 bits used
/// @param[out] out_cell cell where the walk stopped
/// @param game match whose size and sea level are read
/// @param hooks cell height
/// @return 1 when the stopping cell is on the map, otherwise 0
/// @quirk A start that is already off the map returns 0 and does not read a height.
///        The low byte of that result is what a caller tests.
int32_t map_walk_until_shore_change(
    const int16_t cell[2],
    int32_t heading,
    int16_t out_cell[2],
    const KingdomsGame& game,
    const FootprintHooks& hooks
);

/// Resolves an aim point into three world coordinates.
///
/// The carried path copies the piece point, optionally adds the heading
/// offset, then adds the rise. The plain path writes the cruise height unless
/// aim_keep_height is set. A height above the aim limit is pulled down to it.
///
/// @param[in,out] aim request and its working point
/// @param[out] out_xyz three coordinates copied from the aim point
/// @param world units and definitions the aim names
/// @param hooks piece point, grid link and cruise byte
/// @return 0 when the carried unit is missing or its grid link is the altitude
///         limit, otherwise 1
int32_t map_resolve_aim_position(
    AimPosition& aim, int32_t out_xyz[3], const MapWorld& world, const FootprintHooks& hooks
);

/// Advances one spray droplet and reports whether it is still in the water.
///
/// The low byte is 0 when the droplet has hit the sea surface or finished its
/// phases, and 1 while it continues. The high bits are the height, the new
/// countdown, or the phase value that was just stored.
///
/// @param[in,out] spray droplet
/// @param game match whose sea level is read
/// @param hooks ground height
/// @return the mixed result above
int32_t
map_step_water_spray(WaterSpray& spray, const KingdomsGame& game, const FootprintHooks& hooks);

/// Steps every droplet in a ring and returns finished ones to the free list.
///
/// The free list is one chain the caller owns, linked through next. An empty
/// free list is spray_link_none. The low byte of the result is 1 when the ring
/// still holds a droplet.
///
/// @param[in,out] list ring
/// @param nodes pool the indexes name
/// @param node_count entries in the pool
/// @param[in,out] free_head first free droplet, or spray_link_none
/// @param game match passed to each droplet
/// @param hooks ground height
/// @return the count in the high bits and 1 in the low byte when the count is not 0
int32_t map_step_spray_list(
    SprayList& list,
    WaterSpray* nodes,
    int32_t node_count,
    uint32_t& free_head,
    const KingdomsGame& game,
    const FootprintHooks& hooks
);

/// Reports whether a sample is at or above the sea.
///
/// A sample above the probe limit returns 1 without reading the ground.
/// Otherwise the ground height is compared with the sea.
///
/// @param probe point and limit
/// @param sample value compared with the limit
/// @param game match whose sea level is read
/// @param hooks ground height
/// @return 0 when the ground is below the sea, otherwise 1
[[nodiscard]] int32_t map_sample_above_sea(
    const SeaProbe& probe, int32_t sample, const KingdomsGame& game, const FootprintHooks& hooks
);

/// Writes a unit's footprint onto the plots when the pending flag is set.
///
/// The pending flag is cleared first. A structure reads its yard. Any other
/// unit writes only when it occupies the ground. A live neighbour that does
/// not yield keeps its cell and both units record the overlap.
///
/// @param[in,out] unit unit being written
/// @param world plots, units and the match
/// @param hooks yard bytes
void map_stamp_footprint(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks);

/// Stamps every unit whose footprint meets a packed rectangle.
///
/// @param packed_origin low half x, high half z
/// @param packed_extent footprint added to the origin
/// @param world unit grid and units
/// @param hooks yard bytes used while stamping
void map_visit_footprint_units(
    uint32_t packed_origin,
    uint32_t packed_extent,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Clears a unit's plot ids, restores a flying footprint, and leaves the grid.
///
/// A unit that can fly restores the footprint it last wrote. The clear flag
/// is off. The restore reads the plot span, the unit window, the definitions,
/// the generator and the track-list calls. A saved cell off the map only
/// clears the track count. A carried unit stays in the grid, and the link
/// word is still cleared.
///
/// @param[in,out] unit unit being removed
/// @param world plots, units, definitions, the generator and the match
/// @param hooks grid link, class grids, yard bytes and the track list
void map_unlink_unit_plot(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks);

/// Puts a unit on the grid and writes its footprint when the cell is on the map.
///
/// A footprint that leaves the map is retargeted at the altitude limit and is
/// not written. A structure then grows the blocked area and refreshes the window.
///
/// @param[in,out] unit unit being linked
/// @param world plots, the grid and the match
/// @param hooks motion tick, grid retarget, yard, grow and refresh
void map_link_unit_plot(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks);

/// Clears the plot ids this unit wrote, then visits overlaps and the class grids.
///
/// The walk is skipped when the grid link equals the altitude limit. The pending
/// flag is always cleared. An overlap flag also clears itself and stamps every
/// unit in the footprint.
///
/// @param[in,out] unit unit whose ids are cleared
/// @param world plots and the match
/// @param hooks grid link, yard, grow, class grids
void map_clear_footprint_ids(
    KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks
);

/// Tests a structure yard and stores the accepted base height.
///
/// The height is cleared on entry and set only when the yard is accepted.
/// A null seat skips the sight test and still applies the solid and occupancy
/// rejects. The sight byte, when requested, can turn those rejects off without
/// rejecting the yard.
///
/// @param def definition whose footprint, slopes and water limits are read
/// @param yard one byte per cell; required when the footprint is not empty
/// @param packed_cell origin, low half x and high half z
/// @param allowed_slot slot that may already occupy a cell
/// @param seat seat whose sight is tested, or null
/// @param los_bytes per-cell sight bytes, used when los_uses_bytes is set
/// @param los_uses_bytes true to read los_bytes after the sight word matches
/// @param allow_moving nonzero to allow a live occupant that has motion
/// @param[out] accepted_height base height, or 0 when the yard is rejected
/// @param world plots, features, units and sight words
/// @param hooks cell height
/// @return 1 when the yard is accepted, otherwise 0
int32_t map_test_yard_cells(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t packed_cell,
    uint16_t allowed_slot,
    const KingdomsPlayer* seat,
    const uint8_t* los_bytes,
    bool los_uses_bytes,
    int32_t allow_moving,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Lowest corner of a footprint, or the sea minus the waterline.
///
/// The origin cell must be past the map edge. An empty sample returns the sea
/// minus the waterline. A footprint that does not fit returns 0.
///
/// @param def definition whose yard and waterline are read
/// @param yard one byte per cell
/// @param packed_cell origin
/// @param world plots and the match
/// @return the base height byte
[[nodiscard]] uint8_t map_footprint_base_height(
    const KingdomsUnitDef& def, const uint8_t* yard, uint32_t packed_cell, const MapWorld& world
);

/// Reports whether any other live unit stands on the selected yard cells.
///
/// A zero select reads the high occupancy bit. Any other select reads the low
/// one. The origin must be past the map edge and the footprint must fit.
///
/// @param unit unit whose cell, footprint and definition are read
/// @param select_tight zero for the high occupancy bit, nonzero for the low one
/// @param world plots and units
/// @param hooks yard bytes
/// @return 1 when no other live unit holds a selected cell, otherwise 0
[[nodiscard]] int32_t map_footprint_clear_of_units(
    const KingdomsUnit& unit,
    int32_t select_tight,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Marks the footprint pending, stamps the units on it, and refreshes the window.
///
/// @param[in,out] unit unit whose footprint is refreshed
/// @param world plots and the unit grid
/// @param hooks yard, refresh and the calls the stamp makes
void map_refresh_footprint(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks);

/// Tests whether a definition can occupy a packed cell.
///
/// Off the map, only mode 2 is accepted. A definition with no movement code
/// uses the yard test and passes an allowed slot of 0. Any other mode than 1
/// accepts the cell. Mode 1 walks the footprint for features, occupants, water
/// and slope.
///
/// @param def definition
/// @param yard yard bytes used when the movement code is 0
/// @param allowed_slot slot that may already occupy a cell
/// @param packed_cell origin
/// @param mode 2 accepts an off-map cell; 1 walks the cells
/// @param allow_moving nonzero to allow a live occupant that has motion
/// @param[out] accepted_height set by the yard test when the movement code is 0
/// @param world plots, features and units
/// @param hooks yard and cell height used by the yard test
/// @return 1 when the cell is accepted, otherwise 0
int32_t map_test_move_cells(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint16_t allowed_slot,
    uint32_t packed_cell,
    int32_t mode,
    int32_t allow_moving,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Clears the grade window and stores the two origins.
///
/// @param[out] window window to clear
/// @param origin_x cell x of the window's first column
/// @param origin_z cell z of the window's first row
void map_clear_cell_window(CellGradeWindow& window, int32_t origin_x, int32_t origin_z);

/// Grades a rectangle and, when the grade is high, the four edges around it.
///
/// The spans are the grader's. An edge whose grade is below 6 pulls the result
/// down to 4. An edge off the map grades as 0 and pulls the result down.
///
/// @param grader spans and the limits passed to each cell
/// @param origin_x left cell
/// @param origin_z top cell
/// @param[in,out] window grade memory
/// @param world plots and the match
/// @param hooks motion tick used when a cell is occupied
/// @return the grade, or 0 when a cell is blocked
[[nodiscard]] int32_t map_grade_rect_with_edges(
    CellGrader& grader,
    int32_t origin_x,
    int32_t origin_z,
    CellGradeWindow& window,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Returns the lowest grade in a rectangle, or 0 when any cell is blocked.
///
/// A rectangle that leaves the map returns 0. An empty rectangle that still
/// sits on the map returns the best grade.
///
/// @param grader limits passed to each cell
/// @param origin_x left cell
/// @param origin_z top cell
/// @param width cells across
/// @param height cells down
/// @param[in,out] window grade memory
/// @param world plots and the match
/// @param hooks motion tick
/// @return the lowest grade, or 0
[[nodiscard]] int32_t map_grade_rect(
    CellGrader& grader,
    int32_t origin_x,
    int32_t origin_z,
    int32_t width,
    int32_t height,
    CellGradeWindow& window,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Grades one plot and remembers the grade in the window.
///
/// A remembered grade is returned without reading the plot again. A blocking
/// feature that does not decay rejects the cell. A blocking feature that decays
/// starts the grade at 1. A gate on the cell pulls a higher grade down to 3.
///
/// @param[in] grader limits and the unit to ignore
/// @param plot cell being graded
/// @param x cell column, stored in the window
/// @param z cell row, stored in the window
/// @param[in,out] window grade memory
/// @param world features, units and the match
/// @param hooks motion tick
/// @return the grade, or 0 when the cell is rejected
int32_t map_grade_cell(
    const CellGrader& grader,
    const MapPlot& plot,
    int32_t x,
    int32_t z,
    CellGradeWindow& window,
    const MapWorld& world,
    const FootprintHooks& hooks
);

/// Stores one plus the grade at the window slot for a cell.
///
/// @param[in,out] window grade memory
/// @param x cell column
/// @param z cell row
/// @param grade grade to remember
void map_store_window_grade(CellGradeWindow& window, int32_t x, int32_t z, int32_t grade);

/// Returns the raw window slot for a cell, including the added one.
///
/// @param window grade memory
/// @param x cell column
/// @param z cell row
/// @return the stored word, or 0 when the cell has not been graded
[[nodiscard]] int32_t map_load_window_grade(const CellGradeWindow& window, int32_t x, int32_t z);

/// Calls visit for each unit whose cell footprint meets a packed rectangle.
///
/// Buckets run from one before the origin's bucket through one past the far
/// bucket. A unit is visited, then each unit on its chain. The rectangle is
/// half-open.
///
/// @param packed_origin low half x, high half z
/// @param packed_extent size added to the origin
/// @param world unit grid and units
/// @param visit called with each overlapping unit
/// @param context passed to visit
void map_visit_units_in_rect(
    uint32_t packed_origin,
    uint32_t packed_extent,
    const MapWorld& world,
    void (*visit)(void* context, KingdomsUnit& unit),
    void* context
);

/// Calls visit for each unit whose world position lies in an inclusive rectangle.
///
/// Each edge is shifted down to a grid bucket and clamped into the grid.
///
/// @param x0 left world coordinate
/// @param z0 top world coordinate
/// @param x1 right world coordinate
/// @param z1 bottom world coordinate
/// @param world unit grid and units
/// @param visit called with each unit inside the rectangle
/// @param context passed to visit
void map_visit_units_in_world_rect(
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1,
    const MapWorld& world,
    void (*visit)(void* context, KingdomsUnit& unit),
    void* context
);

/// Returns the packed cell, or the nearest cell a move test accepts.
///
/// The search walks square rings out to the ring limit. Horizontal rows are
/// tested before the vertical sides of the same ring. When none is accepted
/// the original cell is returned.
///
/// @param def definition passed to the move test
/// @param yard yard bytes passed to the move test
/// @param packed_cell cell to try first
/// @param[out] accepted_height set when a yard test runs
/// @param world plots and the match
/// @param hooks hooks the move test reaches
/// @return the packed cell that was accepted, or packed_cell
[[nodiscard]] uint32_t map_find_passable_cell(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t packed_cell,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
);

} // namespace oa::kingdoms::sim::map

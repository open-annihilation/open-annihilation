// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints on the plot grid, cell grades, shore steps, aim points and spray.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {
struct FlyerWorld;
}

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

/// Footprint searches use the same bucket records as map grades and aim heights.
using UnitGridCell = GridCell;

/// Grades remembered for a seventeen-by-seventeen patch of cells.
///
/// A stored grade is one more than the grade returned to the caller. A
/// rejected cell stores 1. Zero in a slot means the cell has not been graded.
/// The window belongs to the caller. The origin column is stored before the
/// origin row.
struct CellGradeWindow {
    int32_t origin_x{};
    int32_t origin_z{};
    int32_t cells[grade_window_cells]{};
};

/// Wake colours, from the first tick to the last fade stage.
inline constexpr int32_t spray_phase_limit = 6;
inline constexpr uint32_t spray_phase_value[spray_phase_limit] = {
    0xff29dedeu,
    0xff25c2c2u,
    0xff1f9d9du,
    0xff186d6du,
    0xff134c4cu,
    0xff0f2f2fu,
};

/// One spray droplet. The first twelve bytes are not list links.
///
/// The links sit on SprayNode, and this record begins at byte 8 of that node.
struct WaterDroplet {
    int32_t screen_x{};
    int32_t screen_y{};
    int32_t depth{};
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

OA_ASSERT_SIZE(WaterDroplet, 0x34);
OA_ASSERT_OFFSET(WaterDroplet, screen_x, 0);
OA_ASSERT_OFFSET(WaterDroplet, screen_y, 4);
OA_ASSERT_OFFSET(WaterDroplet, depth, 8);
OA_ASSERT_OFFSET(WaterDroplet, phase_value, 0xc);
OA_ASSERT_OFFSET(WaterDroplet, x, 0x10);
OA_ASSERT_OFFSET(WaterDroplet, y, 0x14);
OA_ASSERT_OFFSET(WaterDroplet, z, 0x18);
OA_ASSERT_OFFSET(WaterDroplet, dx, 0x1c);
OA_ASSERT_OFFSET(WaterDroplet, dy, 0x20);
OA_ASSERT_OFFSET(WaterDroplet, dz, 0x24);
OA_ASSERT_OFFSET(WaterDroplet, phase, 0x28);
OA_ASSERT_OFFSET(WaterDroplet, phase_delay, 0x2c);
OA_ASSERT_OFFSET(WaterDroplet, countdown, 0x30);

/// List node in front of one droplet. next and prev are indexes into the pool.
struct SprayNode {
    uint32_t next{};
    uint32_t prev{};
    WaterDroplet drop{};
};

OA_ASSERT_SIZE(SprayNode, 0x3c);
OA_ASSERT_OFFSET(SprayNode, next, 0);
OA_ASSERT_OFFSET(SprayNode, prev, 4);
OA_ASSERT_OFFSET(SprayNode, drop, 8);

/// A ring of spray nodes. The sentinel is an index into the pool.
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
    CellPoint point{};
    uint8_t gap_before_limit[0x30]{};
    int32_t limit{};
};

OA_ASSERT_SIZE(SeaProbe, 0x44);
OA_ASSERT_OFFSET(SeaProbe, point, 4);
OA_ASSERT_OFFSET(SeaProbe, limit, 0x40);

/// The target goal supplies the aim point and linked unit.
using AimPosition = FlyingGoal;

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
    /// Grid cells. A head of 0 is an empty list. Any other head is a unit slot.
    GridCell* world_grid{};
    /// Motion clocks. A unit motion of 0 is no motion. Any other value is one
    /// past the index in this list.
    const MotionClock* motions{};
    int32_t motion_count{};
    /// Grid cell used when a footprint leaves the map. A carried aim whose
    /// grid cell is this one returns 0.
    GridCell* off_map_cell{};

    /// Shares the map tables used to remove and stamp flying footprints.
    /// @param count number of live plots
    /// @return a view borrowing the map's records and generator
    [[nodiscard]] movement::FlyerWorld flyer_world(std::size_t count) const noexcept;
};

/// Calls this unit does not make itself.
///
/// A null function the routine reaches ends the program and names the call.
struct FootprintHooks {
    void* context{};

    /// Height byte of one cell. Zero when the cell is off the map.
    uint8_t (*cell_height)(void* context, int16_t x, int16_t z){};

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

    /// Refreshes the terrain heights under and around the footprint. The origin is one cell before the unit and
    /// the extent is the footprint plus two cells, both packed.
    void (*grow_footprint)(void* context, uint32_t packed_origin, uint32_t packed_extent){};

    /// Optional external grid link. Without one the packed unit stores its cell.
    uint32_t* (*grid_link)(void* context, KingdomsUnit& unit){};

    /// Yard bytes of a unit's definition. One byte per footprint cell, row by row.
    const uint8_t* (*yard_bytes)(void* context, const KingdomsUnit& unit){};

    /// Writes the three world coordinates of a piece on a carried unit.
    ///
    /// Match::piece_world_position is the shared body, and it is not declared
    /// over a Kingdoms unit, so the aim keeps this hook.
    void (*aim_piece_point)(void* context, CellPoint& out, KingdomsUnit& unit, int16_t piece){};

    /// Grid cell addressed from the unit. Null ends the program and names the
    /// grid cell. The plain aim height is byte 1 of the cell.
    GridCell* (*unit_grid_cell)(void* context, KingdomsUnit& unit){};

    /// Whether a definition can occupy a packed cell.
    ///
    /// This is map_test_move_cells. An unset function ends the program and
    /// names map_test_move_cells. The finder passes an allowed slot of 0, mode 1
    /// and allow_moving 0.
    int32_t (*test_move_cells)(
        void* context,
        const KingdomsUnitDef& def,
        const uint8_t* yard,
        uint16_t allowed_slot,
        uint32_t packed_cell,
        int32_t mode,
        int32_t allow_moving,
        int32_t& accepted_height,
        const MapWorld& world
    ){};
};

/// Names of the footprint routines declared here that have no body yet.
///
/// @return an empty list while all footprint routines have bodies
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
/// @param world match whose size, sea level and plots are read
/// @return 1 when the stopping cell is on the map, otherwise 0
/// @quirk A start that is already off the map returns 0 and does not read a height.
int32_t map_walk_until_shore_change(
    const CellIndex& cell, int32_t heading, CellIndex& out_cell, const MapWorld& world
);

/// Resolves an aim point into three world coordinates.
///
/// The carried path copies the piece point, optionally adds the heading
/// offset, then adds the rise. The plain path writes the cruise height unless
/// aim_keep_height is set. A height above the aim limit is pulled down to it.
///
/// @param[in,out] aim request and its working point
/// @param[out] out three coordinates copied from the aim point
/// @param world units, definitions and the off-map grid cell
/// @param hooks piece point and the unit's grid cell
/// @return 0 when the carried unit is missing or its grid cell is the off-map
///         cell, otherwise 1
int32_t map_resolve_aim_position(
    AimPosition& aim, CellPoint& out, const MapWorld& world, const FootprintHooks& hooks
);

/// Advances one spray droplet and reports whether it is still in the water.
///
/// The low byte is 0 when the ground under the droplet is not below the sea,
/// or when the phases are finished, and 1 while it continues. The high bits
/// are the height, the new countdown, or the phase value that was just stored.
/// A phase below 0 ends the program and names that phase.
///
/// @param[in,out] spray droplet, not the list node in front of it
/// @param world match whose sea level and plots are read
/// @return the mixed result above
int32_t map_step_water_spray(WaterDroplet& spray, const MapWorld& world);

/// Steps every droplet in a ring and returns finished ones to the free list.
///
/// The free list is one chain the caller owns, linked through next. An empty
/// free list is spray_link_none. The low byte of the result is 1 when the ring
/// still holds a droplet.
///
/// @param[in,out] list ring
/// @param nodes pool the indexes name. Each entry is a node, then its droplet.
/// @param node_count entries in the pool
/// @param[in,out] free_head first free node, or spray_link_none
/// @param world match passed to each droplet
/// @return the count in the high bits and 1 in the low byte when the count is not 0
int32_t map_step_spray_list(
    SprayList& list,
    SprayNode* nodes,
    int32_t node_count,
    uint32_t& free_head,
    const MapWorld& world
);

/// Reports whether a sample is at or above the sea.
///
/// A sample above the probe limit returns 1 without reading the ground.
/// Otherwise the ground height is compared with the sea.
///
/// @param probe point and limit
/// @param sample value compared with the limit
/// @param world match whose sea level and plots are read
/// @return 0 when the ground is below the sea, otherwise 1
[[nodiscard]] int32_t
map_sample_above_sea(const SeaProbe& probe, int32_t sample, const MapWorld& world);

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

/// Updates the four-corner height range of each plot inside a rectangle.
/// @param origin packed signed x and z of the first plot
/// @param extent packed signed column and row counts
/// @param world match and writable plot grid
/// @quirk The last row and column keep their previous values.
void map_refresh_plot_heights(uint32_t origin, uint32_t extent, const MapWorld& world);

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
/// The spans are the class footprint. An edge whose grade is below 6 pulls
/// the result down to 4. An edge off the map grades as 0 and pulls the result
/// down.
///
/// @param grader class whose footprint and limits are read
/// @param origin_x left cell
/// @param origin_z top cell
/// @param[in,out] window grade memory, or null to grade every cell afresh
/// @param world plots, units, motions and the match
/// @return the grade, or 0 when a cell is blocked
[[nodiscard]] int32_t map_grade_rect_with_edges(
    const data::defs_movement::MovementClass& grader,
    int32_t origin_x,
    int32_t origin_z,
    CellGradeWindow* window,
    const MapWorld& world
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
/// @param[in,out] window grade memory, or null to grade every cell afresh
/// @param world plots, units, motions and the match
/// @return the lowest grade, or 0
[[nodiscard]] int32_t map_grade_rect(
    const data::defs_movement::MovementClass& grader,
    int32_t origin_x,
    int32_t origin_z,
    int32_t width,
    int32_t height,
    CellGradeWindow* window,
    const MapWorld& world
);

/// Grades one plot and remembers the grade when there is a window.
///
/// A remembered grade is returned without reading the plot again. The stored
/// word is the grade plus one, so a rejected cell stores 1 and 0 is the empty
/// slot. A blocking feature that does not decay rejects the cell. A blocking
/// feature that decays starts the grade at 1. A gate on the cell pulls a
/// higher grade down to 3. A continuation whose anchor holds no feature leaves
/// the grade alone; one whose anchor names a feature past the table ends the
/// program. The ground is graded last, by map_grade_terrain.
///
/// @param grader class limits and the unit noted for this class
/// @param plot cell being graded
/// @param x cell column, stored in the window
/// @param z cell row, stored in the window
/// @param[in,out] window grade memory, or null to grade every cell afresh
/// @param world features, units, motions and the match
/// @return the grade, or 0 when the cell is rejected
int32_t map_grade_cell(
    const data::defs_movement::MovementClass& grader,
    const MapPlot& plot,
    int32_t x,
    int32_t z,
    CellGradeWindow* window,
    const MapWorld& world
);

/// Finds the grade a cell starts with over a feature.
///
/// @param flags the feature definition's flags
/// @return 0 for a blocking feature, 1 for a blocking feature that decays, otherwise 7
[[nodiscard]] int32_t map_grade_feature(uint32_t flags) noexcept;

/// Lowers a grade for the ground under a cell.
///
/// Ground outside the class's water depths is rejected. The slope is compared
/// with the soft limit first, and only a slope above it with the hard limit,
/// which rejects the cell. A slope between the two lowers the grade to 4
/// unless the cell is a road. Water past the preferred depths lowers it to 4,
/// and any cell without a road to 6.
///
/// @param grade grade before the ground is read
/// @param plot heights and road mark of the cell
/// @param move_class depth and slope limits
/// @param sea_level sea level in height units
/// @return the grade, or 0 when the ground rejects the cell
[[nodiscard]] int32_t map_grade_terrain(
    int32_t grade,
    const MapPlot& plot,
    const data::defs_movement::MovementClass& move_class,
    uint8_t sea_level
) noexcept;

/// Stores one plus the grade at the window slot for a cell.
///
/// An index outside 0..288 ends the program and names cell_window.
///
/// @param[in,out] window grade memory
/// @param x cell column
/// @param z cell row
/// @param grade grade to remember
void map_store_window_grade(CellGradeWindow& window, int32_t x, int32_t z, int32_t grade);

/// Returns the raw window slot for a cell, including the added one.
///
/// An index outside 0..288 ends the program and names cell_window.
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
/// A grid link is a unit slot. Slot 0 is the end of the list.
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

/// Calls visit in bucket and chain order within a 16.16 horizontal radius.
/// The squared deltas lose their low words separately before addition.
/// @param point centre of the disk
/// @param radius fixed-point radius
/// @param world unit grid and pool
/// @param visit receives each unit inside or on the edge
/// @param context passed to visit
void sim_visit_area(
    const CellPoint& point,
    int32_t radius,
    const MapWorld& world,
    void (*visit)(void*, KingdomsUnit&),
    void* context
);

/// Returns the packed cell, or the nearest cell the move test accepts.
///
/// The search walks square rings out to the ring limit. Horizontal rows are
/// tested before the vertical sides of the same ring. The ring counter is a
/// sign-extended 16-bit value compared with the full sum of the cell and the
/// radius. When none is accepted the original cell is returned.
///
/// The move test is the hook, map_test_move_cells. An unset hook ends the
/// program and names it.
///
/// @param def definition passed to the move test
/// @param yard yard bytes passed to the move test
/// @param packed_cell cell to try first
/// @param[out] accepted_height set when a yard test runs
/// @param world plots and the match
/// @param hooks move test
/// @return the packed cell that was accepted, or packed_cell
[[nodiscard]] uint32_t map_find_passable_cell(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t packed_cell,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
);

struct SeatSearch;

/// Tries up to thirty cells on the seat's land or water building grid.
/// @param seat grid spacing and offsets of the builder's owner
/// @param def type being placed
/// @param yard footprint bytes, or null for a mobile unit
/// @param spell first weapon of an armed structure
/// @param origin search centre in world coordinates
/// @param radius maximum distance in map pixels
/// @param[out] cell packed coordinates on success, or null to test only
/// @param world terrain and synchronized generator
/// @param hooks map footprint services
/// @return whether a legal footprint free of sacred sites was found
[[nodiscard]] bool map_find_build_cell(
    const SeatSearch& seat,
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    const KingdomsWeapon* spell,
    const CellPoint& origin,
    int32_t radius,
    uint32_t* cell,
    const MapWorld& world,
    const FootprintHooks& hooks
);

} // namespace oa::kingdoms::sim::map

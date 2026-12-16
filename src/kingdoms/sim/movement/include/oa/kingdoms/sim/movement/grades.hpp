// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement grades, footprint clearance, grid-cell links and navigator goals.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Plot mark read with the gate capability. A gate on this mark lowers the grade.
inline constexpr uint16_t plot_mark_gate_open = 0x2000;

/// Plot mark that rejects a footprint cell.
inline constexpr uint16_t plot_mark_blocked = 0x1000;

/// Navigator built for a unit that is not a flyer.
inline constexpr uint32_t navigator_kind_base = 0;

/// Navigator built for a flyer steered on this machine.
inline constexpr uint32_t navigator_kind_local_vtol = 1;

/// Navigator built for a flyer steered by the peer.
inline constexpr uint32_t navigator_kind_remote_vtol = 2;

/// The waypoint builder replaces the base kind when it clears the count and stamp.
inline constexpr uint32_t navigator_kind_waypoint_path = 3;

/// The remote ground path has three points and its own count after the navigator prefix.
inline constexpr uint32_t navigator_kind_remote_path = 4;

/// Both flyer builders replace this kind after the common build, even without a unit.
inline constexpr uint32_t navigator_kind_vtol_base = 5;

/// Bytes of a navigator.
inline constexpr std::size_t navigator_bytes = 0x115;

/// Highest point index whose word still lies inside the navigator.
inline constexpr int32_t navigator_point_limit = 66;

#pragma pack(push, 1)

/// One navigator.
///
/// The kind tells the three navigators apart. The goal and the unit are slots
/// in the caller's tables: 0 is none. Point index 0 is the anchor pair, index
/// 1 is the goal pair, and index 3 upward reads the point bytes. The count and
/// the stamp follow those bytes. The flag byte is last.
///
/// A point index whose word would fall past this record ends the program and
/// names the navigator points. Index 65 reads the count. Index 66 reads the
/// stamp. That is the range the record holds.
struct Navigator {
    uint32_t kind{};
    oa_ref32 goal{};
    oa_ref32 unit{};
    int16_t anchor_x{};
    int16_t anchor_z{};
    int16_t goal_cell_x{};
    int16_t goal_cell_z{};
    /// Point pairs from index 3.
    uint8_t points[0xf8]{};
    int32_t point_count{};
    uint32_t stamp{};
    uint8_t flags{};
};

OA_ASSERT_SIZE(Navigator, navigator_bytes);
OA_ASSERT_OFFSET(Navigator, kind, 0x0);
OA_ASSERT_OFFSET(Navigator, goal, 0x4);
OA_ASSERT_OFFSET(Navigator, unit, 0x8);
OA_ASSERT_OFFSET(Navigator, anchor_x, 0xc);
OA_ASSERT_OFFSET(Navigator, anchor_z, 0xe);
OA_ASSERT_OFFSET(Navigator, goal_cell_x, 0x10);
OA_ASSERT_OFFSET(Navigator, goal_cell_z, 0x12);
OA_ASSERT_OFFSET(Navigator, points, 0x14);
OA_ASSERT_OFFSET(Navigator, point_count, 0x10c);
OA_ASSERT_OFFSET(Navigator, stamp, 0x110);
OA_ASSERT_OFFSET(Navigator, flags, 0x114);

/// The first 0x26 bytes of a flyer. The same fields as the flying navigator.
///
/// That record is declared in the path header, and the path header includes
/// this one, so the prefix is repeated here. The flyer routines copy it from
/// the flying navigator after the shared build.
struct FlyerPrefix {
    uint32_t kind{};
    oa_ref32 goal{};
    oa_ref32 unit{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int32_t next_x{};
    int32_t next_y{};
    int32_t next_z{};
    uint16_t heading{};
};

OA_ASSERT_SIZE(FlyerPrefix, 0x26);
OA_ASSERT_OFFSET(FlyerPrefix, pos_x, 0xc);
OA_ASSERT_OFFSET(FlyerPrefix, next_x, 0x18);
OA_ASSERT_OFFSET(FlyerPrefix, heading, 0x24);

/// A flyer steered by the peer. One carried byte follows the flying navigator.
struct RemoteFlyer {
    FlyerPrefix prefix{};
    uint8_t carried{};
};

OA_ASSERT_SIZE(RemoteFlyer, 0x27);
OA_ASSERT_OFFSET(RemoteFlyer, carried, 0x26);

/// A flyer steered on this machine. The flag byte follows the carried byte.
///
/// The low bit is set when the flyer is built or its goal changes. The build
/// also clears the two bits above that one.
struct LocalFlyer {
    FlyerPrefix prefix{};
    uint8_t carried{};
    uint8_t flag{};
};

OA_ASSERT_SIZE(LocalFlyer, 0x28);
OA_ASSERT_OFFSET(LocalFlyer, carried, 0x26);
OA_ASSERT_OFFSET(LocalFlyer, flag, 0x27);

/// Stack temporary of a remote flyer goal read.
///
/// The second goal starts at byte 8. The unit link released after the first
/// goal starts at byte 0x16. The two kinds of read use one of those fields.
struct RemoteGoalTemporary {
    uint8_t leading[8]{};
    uint8_t second_goal[14]{};
    uint32_t link_unit{};
    uint32_t link_next{};
    uint32_t link_extra{};
    uint8_t rest[0x16]{};
};

OA_ASSERT_SIZE(RemoteGoalTemporary, 0x38);
OA_ASSERT_OFFSET(RemoteGoalTemporary, second_goal, 8);
OA_ASSERT_OFFSET(RemoteGoalTemporary, link_unit, 0x16);

using GridCell = oa::kingdoms::sim::map::GridCell;
using MotionClock = oa::kingdoms::sim::map::MotionClock;

/// Twelve-byte sample a goal writes: x, height, then z.
using NavigatorSample = oa::kingdoms::sim::map::CellPoint;

OA_ASSERT_SIZE(NavigatorSample, 12);
OA_ASSERT_OFFSET(NavigatorSample, x, 0);
OA_ASSERT_OFFSET(NavigatorSample, y, 4);
OA_ASSERT_OFFSET(NavigatorSample, z, 8);

#pragma pack(pop)

/// Units addressed by a slot.
///
/// `end` is the last unit, included. Slot 0 is never a unit: a plot word of 0
/// is an empty cell, and a grid link of 0 is the end of the list. Slot N is
/// `begin + N`. The unit at `begin` itself has slot 0 and cannot be named.
using UnitWindow = oa::kingdoms::sim::map::UnitWindow;

/// Plots, features, units and clocks a grade or a footprint test reads.
///
/// The match supplies the tile counts, the sea level, the feature-definition
/// count and the search slot. The arrays are the records those match fields
/// name. A plot word names a unit by the slot in `units`. A definition index
/// of 0 is not a definition.
struct MoveMap {
    const KingdomsGame* game{};
    map::MapPlot* plots{};
    int32_t plot_count{};
    const KingdomsFeature* features{};
    UnitWindow units{};
    const KingdomsUnitDef* definitions{};
    int32_t definition_count{};
    const MotionClock* motions{};
    int32_t motion_count{};
    const uint16_t* sight{};
    int32_t sight_count{};
};

/// Calls the navigator routines make.
///
/// Each function that a routine reaches must be set. An unset one ends the
/// program and names the call. A routine that does not reach a call leaves
/// that function unset.
struct NavigatorHooks {
    void* context{};

    /// Marks the goal the navigator is leaving. Must be set when the navigator
    /// already has a goal.
    ///
    /// Called on that goal. `bits` is the whole stack argument; this caller
    /// passes 0x400. When the goal's own link at byte 4 is nonzero, that call
    /// ORs `bits` into the dword at 0x6a of the record that link names.
    void (*mark_goal)(void* context, oa_ref32 goal, uint32_t bits){};

    /// Drops the search that was following this navigator. Must be set.
    ///
    /// Called on `search`, which is the match's search slot. A missing search
    /// object faults. The stack argument is the navigator. When the navigator
    /// is the one stored at byte 0x64 of the search, the dwords at 0x58, 0x64,
    /// 0x68 and 0x6c are cleared, whatever the word at 0x58 holds. When that
    /// word is nonzero the call also counts one release and, when byte 0x6c
    /// is nonzero, notifies that record.
    void (*release_search)(void* context, oa_ref32 search, Navigator* navigator){};

    /// Turns the navigator's search on or off. Must be set when a goal is bound.
    ///
    /// Called on the navigator. `active` is the whole stack argument, 0 or 1
    /// from this caller, and that call tests that whole value.
    void (*set_navigator_active)(void* context, Navigator* navigator, int32_t active){};

    /// Asks the goal for a sample. Must be set when the new goal is present.
    ///
    /// Called on the goal. Writes x, height and z into `sample` when it can.
    /// Any nonzero return means those words were written. The caller then
    /// reads x at byte 0 and z at byte 8.
    int32_t (*sample_goal)(void* context, oa_ref32 goal, NavigatorSample* sample){};

    /// Marks stored on the unit's order node. Must be set when the node slot
    /// is nonzero and the bind reads it.
    ///
    /// The node sits on the unit. The return is the dword at byte 0x5a of that
    /// node, the whole register. Called once for each load.
    uint32_t (*order_marks)(void* context, const KingdomsUnit* unit){};

    /// Reads `count` bits from the stream. Must be set.
    ///
    /// Called on the stream. The return is the whole register. A short read
    /// keeps `count` bits; a long read can return a whole word. This caller
    /// compares the return with 1 and with 2. The stream's first three words
    /// are the word table, the word index and the bit offset.
    int32_t (*read_bits)(void* context, void* stream, int32_t count){};

    /// Releases the unit link the temporary goal holds. Must be set when the
    /// two-bit type is 1.
    ///
    /// Called on that link. The call takes the link out of the list on its
    /// unit and clears the link's unit and next words.
    void (*release_goal_link)(void* context, void* link){};

    /// Reads the other goal record. Must be set when the two-bit type is 2.
    ///
    /// Called on the second goal, the field at byte 8 of the temporary. The
    /// stack argument is the stream.
    void (*read_goal_b)(void* context, void* stream, void* second_goal){};
};

/// Cell under a world position.
///
/// `unused_y` is the height word beside x and z. It is not read. The footprint
/// shorts are widened, shifted, and applied to x and z. The return packs the
/// x cell in the low half and the z cell in the high half, each kept as sixteen
/// bits.
///
/// @param x world x, in 16.16
/// @param unused_y world height, in 16.16, not read
/// @param z world z, in 16.16
/// @param footprint_x footprint width in cells
/// @param footprint_z footprint height in cells
/// @return packed cell
[[nodiscard]] uint32_t path_cell_from_world(
    int32_t x, int32_t unused_y, int32_t z, int16_t footprint_x, int16_t footprint_z
) noexcept;

/// Adds `src` onto `dest`, three words, and returns `dest`.
///
/// The third word of `dest` is loaded before the second word is stored, and
/// the third word of `src` is loaded after that store. The two ranges may overlap.
///
/// @param dest three words that receive the sum
/// @param src three words that are added
/// @return `dest`
int32_t* util_add_vec3(int32_t dest[3], const int32_t src[3]) noexcept;

/// Stores the base kind, the unit slot, and no goal.
///
/// @param navigator navigator to fill
/// @param unit unit the navigator follows, or null
/// @param units window that gives the unit its slot
/// @return the same navigator
Navigator& path_init_navigator(
    Navigator& navigator, const KingdomsUnit* unit, const UnitWindow& units
) noexcept;

/// Replaces the goal.
///
/// When a goal is already stored, that goal is marked before the new slot is
/// written. A navigator with no goal stores the slot and marks nothing.
///
/// @param navigator navigator whose goal changes
/// @param goal new goal slot, or 0 for none
/// @param hooks mark of the goal being left
template <class Path>
void path_set_goal(Path& navigator, oa_ref32 goal, const NavigatorHooks& hooks) noexcept;

/// Binds a goal and may rewrite the first points.
///
/// Both the new goal and the stored goal being 0 leaves the navigator as it
/// was. Otherwise the search is released, the goal is stored, and the low flag
/// bit is cleared. A goal then asks for a sample. When the point count is at
/// least 3, the distance from the unit to the goal is compared with the
/// distance from that point to the goal, and a point at least twice as close
/// sets the low flag bit again. The order marks can still rewrite the anchor
/// from the unit and the high halves of the sample. The stamp is cleared when
/// it is not newer than the match tick minus 6, and flag bit 3 is set.
///
/// @param navigator navigator being bound
/// @param goal new goal slot, or 0 for none
/// @param units window that resolves the navigator's unit
/// @param game match whose search slot and tick are read
/// @param hooks search, goal sample and order marks
void path_bind_goal(
    Navigator& navigator,
    oa_ref32 goal,
    const UnitWindow& units,
    const KingdomsGame& game,
    const NavigatorHooks& hooks
) noexcept;

/// Returns without reading or writing the cell.
///
/// A retarget calls this on the new cell before the link changes and again
/// after it. A null cell is still a call, and it still changes nothing.
///
/// @param cell cell being visited, or null
void sim_visit_grid_cell(const GridCell* cell) noexcept;

/// Takes `unit` out of the cell's list and clears the unit's link.
///
/// The list is walked from the head until the unit is found. A link that does
/// not name a unit ends the program and names the grid link. The previous
/// link then takes the unit's old successor.
///
/// @param cell cell whose list holds the unit
/// @param unit unit to remove
/// @param units window that resolves each link
void sim_unlink_grid_unit(GridCell& cell, KingdomsUnit& unit, const UnitWindow& units) noexcept;

/// Inserts `unit` at the head of the cell's list.
///
/// The unit's link takes the old head, then the head takes the unit. The unit
/// at the start of the window has no slot and ends the program.
///
/// @param cell cell that gains the unit
/// @param unit unit to insert
/// @param units window that names the unit
void sim_link_grid_head(GridCell& cell, KingdomsUnit& unit, const UnitWindow& units) noexcept;

/// Points the unit at a new grid cell.
///
/// The new cell is visited, then the link moves when the cell changed and the
/// unit is not carried. A carried unit still stores the new cell and does not
/// walk either list. The new cell is visited again. A null new cell is visited.
/// Linking a null cell ends the program and names the grid cell.
///
/// `linked` stands in for the unit's grid cell. That cell is still an unnamed
/// block on the unit; the unit's owner should name it.
///
/// @param unit unit whose cell changes
/// @param cell new cell, or null
/// @param linked slot that holds the unit's current cell
/// @param units window used when the lists change
void sim_retarget_grid_link(
    KingdomsUnit& unit, GridCell* cell, GridCell*& linked, const UnitWindow& units
) noexcept;

/// Scores a terrain plot before units are placed.
///
/// @param move_class depth and slope limits
/// @param game map width, water level and feature count
/// @param plots map plots in row order
/// @param features backing records including any continuation targets
/// @param index plot being classified
/// @return a grade of zero, one, four, six or seven
/// @quirk A continuation follows its anchor without applying the match's feature count.
[[nodiscard]] uint8_t map_classify_plot_cell(
    const data::defs_movement::MovementClass& move_class,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    int32_t index
) noexcept;

/// Grades one rectangle of the map for a movement class.
///
/// A rectangle that starts west or north of the map, or that reaches the far
/// edge, grades 0. An empty rectangle on the map grades 7. Otherwise the grade
/// starts at 7 and each cell can lower it or reject the rectangle. A blocking
/// feature that does not decay rejects it. A blocking feature that decays
/// lowers the grade to 1. An open cell with no road is capped at 6. Water,
/// slope, a gate and an occupant can lower it further or reject it.
///
/// x runs inside z. The far edge is not part of the rectangle.
///
/// @param move_class class whose footprint limits are not used; its depths,
///        slopes, noted unit and ticks are
/// @param x western cell
/// @param z northern cell
/// @param width cells east, empty when not positive
/// @param height cells south, empty when not positive
/// @param map plots, features, units and clocks
/// @return the grade, or 0 when the rectangle is rejected
[[nodiscard]] int32_t map_score_move_rect(
    const data::defs_movement::MovementClass& move_class,
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    const MoveMap& map
) noexcept;

/// Grades a class footprint, then the four edges when that grade is above 4.
///
/// The footprint grade is returned as it stands when it is 4 or below. Above
/// that, each edge is graded and any edge below 6 returns 4. All four edges
/// at 6 or above return the footprint grade. The edges are the row above, the
/// column to the east, the row below, and the column to the west, each one
/// cell past the footprint.
///
/// @param move_class class whose footprint sizes the rectangle
/// @param x western cell of the footprint
/// @param z northern cell of the footprint
/// @param map plots the footprint grade reads
/// @return the footprint grade, or 4 when an edge is worse
[[nodiscard]] int32_t map_score_rect_edges(
    const data::defs_movement::MovementClass& move_class, int32_t x, int32_t z, const MoveMap& map
) noexcept;

/// Stores one grade for each cell of a rectangle.
///
/// The window is cleared at the cell one west and one north of the origin,
/// including when that cell is negative and when the rectangle has no row.
/// Each origin scores its class footprint and four edges in row order, x inside z. The one
/// caller of this routine limits the rectangle to 11 by 11. A span shorter
/// than the cells that would be stored ends the program and names the grade
/// window.
///
/// @param grader limits passed to each cell
/// @param x western cell
/// @param z northern cell
/// @param width cells east
/// @param height cells south
/// @param grades words that receive the grades
/// @param window grade memory cleared at the decremented origin
/// @param world match, plots, occupants and their motion clocks
void map_fill_grade_window(
    const data::defs_movement::MovementClass& grader,
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    std::span<int32_t> grades,
    map::CellGradeWindow& window,
    const map::MapWorld& world
) noexcept;

/// Whether a unit's footprint can stand on the cells under `position`.
///
/// The cell is taken from the position and the unit's footprint. Off the map
/// returns 0. When the unit's seat bit is clear in the sight word, the
/// footprint is open and the cells are not read. When the bit is set, a
/// blocking feature, the blocked mark, another living unit, water outside the
/// definition, or a slope past the definition rejects it. A flyer that is not
/// amphibious is held at sea level. The height word of `position` is not read.
///
/// @param unit unit whose footprint and definition are tested
/// @param position x, height and z in 16.16
/// @param map sight words, plots, features and units
/// @return 1 when the footprint is open, 0 when it is not
[[nodiscard]] int32_t map_footprint_is_open(
    const KingdomsUnit& unit, const NavigatorSample& position, const MoveMap& map
) noexcept;

/// Builds a local flyer.
///
/// The shared flyer build runs first and fills the prefix. The kind is then
/// the local flyer, and the flag keeps only its low bit among the low three.
/// The flag is read after that build.
///
/// @param flyer flyer to build
/// @param unit unit being steered, or null
/// @param units window that names the unit
/// @return the same flyer
LocalFlyer&
path_init_local_vtol(LocalFlyer& flyer, const KingdomsUnit* unit, const UnitWindow& units) noexcept;

/// Stores a local flyer goal, then sets the low flag bit.
///
/// The carried byte before the flag is left as it was.
///
/// @param flyer flyer whose goal changes
/// @param goal new goal slot
/// @param hooks mark of the goal being left
void path_set_local_vtol_goal(
    LocalFlyer& flyer, oa_ref32 goal, const NavigatorHooks& hooks
) noexcept;

/// Checks whether the flyer has a goal to follow.
/// @param prefix common flying navigator fields
/// @return 1 for a stored goal, 0 otherwise
[[nodiscard]] uint32_t path_flyer_has_goal(const FlyerPrefix& prefix) noexcept;

/// Updates the pose shared by the local and remote flying navigators.
/// @param[in,out] p navigator holding the tracked goal and the previous pose
/// @param game match supplying sea level
/// @param unit unit being steered
/// @param def flight characteristics of the unit
/// @param cruise_byte terrain height used for relative cruise
/// @param hooks operations on the current goal
void path_refresh_vtol(
    FlyerPrefix& p,
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint8_t cruise_byte,
    const map::TrackHooks& hooks
);

/// Marks a change of flight mode and samples the current goal.
/// @param[in,out] flyer local navigator and its last sampled point
/// @param motion steering state of the flying unit
/// @param game match supplying sea level
/// @param unit unit being steered
/// @param def flight characteristics of the unit
/// @param cruise_byte terrain height used for relative cruise
/// @param hooks operations on the current goal
void path_step_local_vtol(
    LocalFlyer& flyer,
    const Motion& motion,
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint8_t cruise_byte,
    const map::TrackHooks& hooks
);

/// Builds a remote flyer.
///
/// The shared flyer build runs first, on `unit`, and fills the prefix. The
/// kind is then the remote flyer. The carried byte is left as it was.
///
/// @param flyer flyer to build
/// @param unit unit being steered, or null
/// @param units window that names the unit
/// @return the same flyer
RemoteFlyer& path_init_remote_vtol(
    RemoteFlyer& flyer, const KingdomsUnit* unit, const UnitWindow& units
) noexcept;

/// Builds a remote flyer and reads its goal from a bit stream.
///
/// The shared build is passed no unit. A two-bit type of 1 reads one airborne
/// goal, releases the link at byte 0x16 of the temporary, then reads two more
/// bits. A type of 2 reads the other goal into the field at byte 8, then reads
/// two more bits. Any other type only reads those two more bits.
///
/// @param flyer flyer to build
/// @param stream bit stream the goal is read from
/// @param hooks bit reads, the link release and the second goal
/// @param goal_hooks reader used for the first goal
/// @return the same flyer
RemoteFlyer& path_read_remote_vtol(
    RemoteFlyer& flyer, void* stream, const NavigatorHooks& hooks, const GoalHooks& goal_hooks
) noexcept;

/// Whether two footprints overlap.
///
/// `unused` is not read. When the low two flag bits of `unit_b` are 2, they
/// do not overlap. Otherwise each axis takes the footprint-adjusted position,
/// and both axes must come out closer than half a cell. The height is not read.
///
/// @param unit_a first footprint
/// @param unit_b second footprint; its low flag bits can reject the test
/// @param unused not read
/// @return 1 when the footprints overlap, 0 when they do not
[[nodiscard]] int32_t sim_footprints_overlap(
    const KingdomsUnit& unit_a, const KingdomsUnit& unit_b, int32_t unused
) noexcept;

} // namespace oa::kingdoms::sim::movement

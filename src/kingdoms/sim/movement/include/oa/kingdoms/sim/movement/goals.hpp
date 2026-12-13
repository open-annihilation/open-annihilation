// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circle, ring, rectangle and airborne movement goals.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Flag bit on KingdomsUnit::flags that keeps a unit out of an airborne link.
///
/// KingdomsUnit::flags has no name for this bit. The unit record's owner should name it.
inline constexpr uint32_t airborne_excluded = 0x1000u;

/// The navigator a goal steers.
///
/// The bytes ahead of the unit are not read here. The navigator's owner should name them.
#pragma pack(push, 1)

struct GoalNavigator {
    uint8_t prefix[0x0e]{};
    KingdomsUnit* unit{};
};

OA_ASSERT_OFFSET(GoalNavigator, unit, 0x0e);

/// One map cell, column then row.
struct GoalCell {
    int16_t x{};
    int16_t z{};
};

OA_ASSERT_SIZE(GoalCell, 4);
OA_ASSERT_OFFSET(GoalCell, x, 0);
OA_ASSERT_OFFSET(GoalCell, z, 2);

/// A circle goal as stored. The first word is written as zero and is not a field.
struct CircleGoalRecord {
    uint32_t unused{};
    GoalCell cell{};
    int32_t radius{};
    int32_t radius_squared{};
};

OA_ASSERT_SIZE(CircleGoalRecord, 16);
OA_ASSERT_OFFSET(CircleGoalRecord, unused, 0);
OA_ASSERT_OFFSET(CircleGoalRecord, cell, 4);
OA_ASSERT_OFFSET(CircleGoalRecord, radius, 8);
OA_ASSERT_OFFSET(CircleGoalRecord, radius_squared, 12);

/// A ring goal as stored. The first word is written as zero and is not a field.
struct RingGoalRecord {
    uint32_t unused{};
    GoalCell cell{};
    int32_t inner{};
    int32_t outer{};
    int32_t outer_squared{};
};

OA_ASSERT_SIZE(RingGoalRecord, 0x14);
OA_ASSERT_OFFSET(RingGoalRecord, unused, 0);
OA_ASSERT_OFFSET(RingGoalRecord, cell, 4);
OA_ASSERT_OFFSET(RingGoalRecord, inner, 8);
OA_ASSERT_OFFSET(RingGoalRecord, outer, 12);
OA_ASSERT_OFFSET(RingGoalRecord, outer_squared, 16);

/// A rectangle goal as stored. The first word is written as zero and is not a field.
struct RectGoalRecord {
    uint32_t unused{};
    int32_t left{};
    int32_t right{};
    int32_t bottom{};
    int32_t top{};
};

OA_ASSERT_SIZE(RectGoalRecord, 0x14);
OA_ASSERT_OFFSET(RectGoalRecord, unused, 0);
OA_ASSERT_OFFSET(RectGoalRecord, left, 4);
OA_ASSERT_OFFSET(RectGoalRecord, right, 8);
OA_ASSERT_OFFSET(RectGoalRecord, bottom, 12);
OA_ASSERT_OFFSET(RectGoalRecord, top, 16);

/// An airborne goal as stored. Fifty-four bytes.
///
/// The first eight bytes are written as zero. The sixteen bytes after the held slot
/// are written as zero: a saved goal carries no link marker there. The 32-bit word
/// that begins at the held slot, and the 32-bit word that begins at the bound slot,
/// are what the unit resolver receives. Each word also contains the two bytes after
/// that slot.
struct AirborneGoalRecord {
    uint8_t prefix[8]{};
    uint16_t held_slot{};
    uint8_t link_bytes[16]{};
    uint16_t bound_slot{};
    uint16_t flags{};
    int16_t along{};
    int16_t across{};
    int16_t spare{};
    int16_t range{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t tail{};
};

OA_ASSERT_SIZE(AirborneGoalRecord, 0x36);
OA_ASSERT_OFFSET(AirborneGoalRecord, held_slot, 8);
OA_ASSERT_OFFSET(AirborneGoalRecord, link_bytes, 0x0a);
OA_ASSERT_OFFSET(AirborneGoalRecord, bound_slot, 0x1a);
OA_ASSERT_OFFSET(AirborneGoalRecord, flags, 0x1c);
OA_ASSERT_OFFSET(AirborneGoalRecord, along, 0x1e);
OA_ASSERT_OFFSET(AirborneGoalRecord, across, 0x20);
OA_ASSERT_OFFSET(AirborneGoalRecord, spare, 0x22);
OA_ASSERT_OFFSET(AirborneGoalRecord, range, 0x24);
OA_ASSERT_OFFSET(AirborneGoalRecord, x, 0x26);
OA_ASSERT_OFFSET(AirborneGoalRecord, y, 0x2a);
OA_ASSERT_OFFSET(AirborneGoalRecord, z, 0x2e);
OA_ASSERT_OFFSET(AirborneGoalRecord, tail, 0x32);

#pragma pack(pop)

/// A point in the world: x, height, then z.
using NavPoint = oa::kingdoms::sim::map::CellPoint;

/// Cells a goal contributes.
///
/// The owner provides the storage. A circle writes one cell. A ring writes sixteen.
/// A rectangle writes two cells for every column from the left edge through the right,
/// then two cells for every row strictly between the bottom and the top. A write into
/// a full store names the list and ends the program.
struct GoalCellList {
    std::span<GoalCell> storage{};
    int32_t count{};
};

/// A circle the unit is steered into.
struct CircleGoal {
    GoalNavigator* navigator{};
    GoalCell cell{};
    int32_t radius{};
    int32_t radius_squared{};
};

/// A ring the unit is steered into. The outer radius is the one that was stored,
/// after a radius that is not outside the inner radius has been widened.
struct RingGoal {
    GoalNavigator* navigator{};
    GoalCell cell{};
    int32_t inner{};
    int32_t outer{};
    int32_t outer_squared{};
};

/// A rectangle. The edges are inclusive.
struct RectGoal {
    GoalNavigator* navigator{};
    int32_t left{};
    int32_t right{};
    int32_t bottom{};
    int32_t top{};
};

/// The link an airborne goal keeps on a unit.
struct AirborneLink {
    KingdomsUnit* unit{};
    AirborneLink* next{};
    uint32_t extra{};
};

/// An airborne goal.
///
/// `held` is the navigator's unit. `link` is the unit the goal is bound to.
/// `along` is selected by flag bit 0x10, `across` by bit 0x08, `spare` by bit 0x40
/// and `range` by bit 0x01. Bit 0x20 selects the position. Constructors do not
/// write `spare` or `tail`.
struct AirborneGoal {
    GoalNavigator* navigator{};
    uint16_t flags{};
    int16_t along{};
    int16_t across{};
    int16_t spare{};
    int16_t range{};
    KingdomsUnit* held{};
    AirborneLink link{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t tail{};
};

/// Calls these goals make into the rest of the match.
///
/// Each function that a path reaches must be set. A call through an unset one
/// ends the program and names the hook. The match has no path that skips the call.
struct GoalHooks {
    void* context{};

    /// Binds `stream` to `source`. Must be set when a goal is loaded or saved.
    ///
    /// Called on the stream, with the source as the only argument. No return is used.
    /// The save cursor binds this. No ticket covers that cursor yet.
    void (*stream_bind)(void* context, void* stream, void* source){};

    /// Moves the stream to `offset` from the start. Must be set when a goal is loaded or saved.
    ///
    /// Called on the stream. No return is used. The save cursor binds this.
    void (*stream_seek)(void* context, void* stream, int32_t offset){};

    /// Reads `size` bytes into `dest`. Must be set when a goal is loaded.
    ///
    /// Called on the stream. The whole return is the number of bytes stored.
    /// A goal copies fields only when that count is the record size. The save cursor binds this.
    int32_t (*stream_read)(void* context, void* stream, void* dest, int32_t size){};

    /// Writes `size` bytes from `src`. Must be set when a goal is saved.
    ///
    /// Called on the stream. No return is used. The save cursor binds this.
    void (*stream_write)(void* context, void* stream, const void* src, int32_t size){};

    /// Writes the low `width` bits of `value`. Must be set when an airborne goal is packed.
    ///
    /// Called on the writer. `value` is the whole register: a sign-extended short, a
    /// zero-extended slot, or a position word. No return is used. The bit packer binds this.
    /// The network session does not cover the packer.
    void (*write_bits)(void* context, void* writer, int32_t value, int32_t width){};

    /// Reads a field of `width` bits. Must be set when an airborne goal is unpacked.
    ///
    /// Called on the reader. The whole return is the field, and bits above `width` are clear,
    /// so an 8-bit or 16-bit field is the low half of the register. The bit packer binds this.
    uint32_t (*read_bits)(void* context, void* reader, int32_t width){};

    /// Builds `link` for `unit` with `extra`. Must be set when an airborne goal is built or loaded.
    ///
    /// A null unit, a unit that is not alive, or a unit with airborne_excluded set, stores no unit.
    /// Otherwise the link names that unit. The unit-link list binds this.
    void (*link_make)(void* context, AirborneLink* link, KingdomsUnit* unit, uint32_t extra){};

    /// Points `link` at `unit`, after dropping the unit it named. Must be set when a goal binds a unit.
    ///
    /// The same alive and airborne_excluded rule as link_make decides whether the unit is stored.
    /// The unit-link list binds this.
    void (*link_rebind)(void* context, AirborneLink* link, KingdomsUnit* unit){};

    /// Drops the unit `link` names. Must be set when an airborne goal is loaded or saved.
    ///
    /// A link with no unit changes nothing. The unit-link list binds this.
    void (*link_unlink)(void* context, AirborneLink* link){};

    /// Resolves one stored unit word. Must be set when an airborne goal is loaded.
    ///
    /// `word` is the 32-bit value at the slot, including the two bytes after the slot.
    /// The whole return is the unit pointer, or null when the word names none.
    /// The second argument is the stream the goal was read from. The order evaluator binds this.
    KingdomsUnit* (*unit_from_word)(void* context, uint32_t word, void* stream){};
};

/// Builds a circle goal from a world point and a radius.
///
/// The cell is the point shifted onto the map grid with the unit's footprint.
/// The stored square is the radius squared, scaled down by 256 when the radius
/// is at most 30000, and by 16 before the multiply when it is wider.
///
/// @param goal receives the circle
/// @param navigator the navigator being steered. Its unit supplies the footprint.
/// @param world_x world x of the centre
/// @param world_z world z of the centre
/// @param radius radius in world units
/// @return `goal`
[[nodiscard]] CircleGoal& path_init_circle_goal(
    CircleGoal& goal, GoalNavigator* navigator, int32_t world_x, int32_t world_z, int32_t radius
);

/// Builds a circle goal and, when the navigator, the stream and the source are all present,
/// copies the cell, the radius and the square from a 16-byte record.
///
/// A short read leaves those three fields as they were.
///
/// @param goal receives the circle
/// @param navigator stored on the goal. A null navigator skips the read.
/// @param stream the save stream. A null stream skips the read.
/// @param source the bind source. A null source skips the read.
/// @param hooks the save cursor
/// @return `goal`
[[nodiscard]] CircleGoal& path_load_circle_goal(
    CircleGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
);

/// Writes the circle as a 16-byte record and returns 1.
///
/// The first word of the record is zero. `ignored` is not read.
///
/// @param goal the circle
/// @param ignored not read
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor
/// @return 1
[[nodiscard]] int32_t path_save_circle_goal(
    const CircleGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
);

/// Replaces `cells` with the circle's cell.
///
/// @param goal the circle
/// @param cells storage for one cell. A full store names `circle_cells` and ends the program.
void path_push_circle_cell(const CircleGoal& goal, GoalCellList& cells);

/// Says whether the cell is inside the stored square.
///
/// The distance is the wrapping 32-bit sum of the two squared gaps. A negative sum counts
/// as inside a square that is greater than or equal to that bit pattern.
///
/// @param goal the circle
/// @param x cell column
/// @param z cell row
/// @return 1 when the sum is within the stored square, otherwise 0
[[nodiscard]] int32_t path_cell_in_circle(const CircleGoal& goal, int32_t x, int32_t z);

/// Writes the circle's cell as a world point and returns 1.
///
/// Height is left as it was. X and z are the footprint plus twice the cell, shifted up by 19.
///
/// @param goal the circle
/// @param out receives x and z
/// @return 1
[[nodiscard]] int32_t path_circle_world_point(const CircleGoal& goal, NavPoint& out);

/// Says whether the unit's cell is inside the circle.
///
/// @param goal the circle
/// @param unit the unit whose cell is tested
/// @return the circle test of that cell
[[nodiscard]] int32_t path_unit_in_circle(const CircleGoal& goal, const KingdomsUnit& unit);

/// Weighted cell distance past the radius, or 0 when the weight is inside the radius.
///
/// The longer gap is weighted 18 and the shorter 7. Equal gaps weight the row by 18.
/// The comparison uses the stored radius, not the stored square.
///
/// @param goal the circle
/// @param x cell column
/// @param z cell row
/// @return 0 when the weight is below the radius, otherwise the weight minus the radius
/// @quirk A weight equal to the radius returns 0.
[[nodiscard]] int32_t path_circle_distance(const CircleGoal& goal, int32_t x, int32_t z);

/// Builds a ring goal from a world point and two radii.
///
/// When the inner radius is not strictly inside the outer radius, the stored outer radius
/// becomes twice the inner radius plus 100. The stored square is that outer radius, scaled
/// the same way a circle scales its radius.
///
/// @param goal receives the ring
/// @param navigator the navigator being steered
/// @param world_x world x of the centre
/// @param world_z world z of the centre
/// @param outer outer radius, before the widening above
/// @param inner inner radius
/// @return `goal`
[[nodiscard]] RingGoal& path_init_ring_goal(
    RingGoal& goal,
    GoalNavigator* navigator,
    int32_t world_x,
    int32_t world_z,
    int32_t outer,
    int32_t inner
);

/// Builds a ring goal and, when the navigator, the stream and the source are all present,
/// copies the cell and the three radius words from a 20-byte record.
///
/// A short read leaves those fields as they were.
///
/// @param goal receives the ring
/// @param navigator stored on the goal. A null navigator skips the read.
/// @param stream the save stream. A null stream skips the read.
/// @param source the bind source. A null source skips the read.
/// @param hooks the save cursor
/// @return `goal`
[[nodiscard]] RingGoal& path_load_ring_goal(
    RingGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
);

/// Writes the ring as a 20-byte record and returns 1.
///
/// The first word of the record is zero. `ignored` is not read.
///
/// @param goal the ring
/// @param ignored not read
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor
/// @return 1
[[nodiscard]] int32_t path_save_ring_goal(
    const RingGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
);

/// Replaces `cells` with sixteen cells around the ring.
///
/// The radius is the average of the two stored radii, shifted up by 16. The first four
/// cells are the axis points. The other twelve are headings 0x1000, 0x2000, 0x3000,
/// 0x5000, 0x6000, 0x7000, 0x9000, 0xa000, 0xb000, 0xd000, 0xe000 and 0xf000. Each of
/// those steps the centre by the negated sine on x and the negated cosine on z.
///
/// @param goal the ring
/// @param cells storage for sixteen cells. A full store names `ring_samples` and ends the program.
void path_push_ring_samples(const RingGoal& goal, GoalCellList& cells);

/// Writes the ring's world point and returns 1.
///
/// The cell becomes a world point, then that point steps toward the unit's position by the
/// average of the two radii. The heading is `sim_heading_between_points` from the unit to
/// the cell. The step adds the sine of that heading on x and the cosine on z.
/// Height is written back unchanged.
///
/// @param goal the ring
/// @param out receives x and z. Height is preserved.
/// @return 1
[[nodiscard]] int32_t path_ring_world_point(const RingGoal& goal, NavPoint& out);

/// Says whether the cell is inside the ring.
///
/// Outside the stored outer square, the result is 0. The outer test is the wrapping 32-bit
/// sum of the unshifted gaps. Inside that square, the result is 1 when the inner radius is
/// not greater than the square root of the gaps each shifted up by 4.
///
/// @param goal the ring
/// @param x cell column
/// @param z cell row
/// @return 1 when the cell is in the ring, otherwise 0
/// @quirk A negative inner radius passes the inner test whenever the outer test passes.
[[nodiscard]] int32_t path_cell_in_ring(const RingGoal& goal, int32_t x, int32_t z);

/// Weighted distance outside the ring, the gap inside the hole, or 0 when the cell is in the ring.
///
/// Past the outer radius, the longer gap is weighted 18 and the shorter 7, and the result is
/// that weight minus the outer radius. Otherwise the gaps are shifted up by 4, taken positive
/// again, and the square root of their squared sum is truncated toward zero. A root below the
/// inner radius returns the inner radius minus that root.
///
/// @param goal the ring
/// @param x cell column
/// @param z cell row
/// @return the distance described above
[[nodiscard]] int32_t path_ring_distance(const RingGoal& goal, int32_t x, int32_t z);

/// Builds a rectangle from an origin cell and an extent, both packed as a column and a row.
///
/// The left and bottom edges are the origin minus the footprint. The right and top edges
/// are the origin plus the extent.
///
/// @param goal receives the rectangle
/// @param navigator the navigator being steered
/// @param origin packed origin cell
/// @param extent packed width and height, in cells
/// @return `goal`
[[nodiscard]] RectGoal&
path_init_rect_goal(RectGoal& goal, GoalNavigator* navigator, uint32_t origin, uint32_t extent);

/// Builds a rectangle and copies its four edges when a 20-byte read returns 20 bytes.
///
/// The navigator is not tested. A short read leaves the edges as they were.
///
/// @param goal receives the rectangle
/// @param navigator stored on the goal
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor
/// @return `goal`
[[nodiscard]] RectGoal& path_load_rect_goal(
    RectGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
);

/// Writes the rectangle as a 20-byte record and returns 1.
///
/// The first word of the record is zero. `ignored` is not read.
///
/// @param goal the rectangle
/// @param ignored not read
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor
/// @return 1
[[nodiscard]] int32_t path_save_rect_goal(
    const RectGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
);

/// Replaces `cells` with the cells on the four edges.
///
/// Columns run from the left edge through the right edge, and each column contributes the
/// bottom cell and then the top cell. Rows strictly between those edges then contribute the
/// left cell and then the right cell.
///
/// @param goal the rectangle
/// @param cells storage for the border. A full store names `rect_edges` and ends the program.
void path_push_rect_edges(const RectGoal& goal, GoalCellList& cells);

/// Clamps the unit's cell onto the rectangle border and writes that cell as a world point.
///
/// Height is left as it was. A cell already outside one side snaps to that side. A cell
/// inside the rectangle moves to the nearest edge. Ties prefer the left edge, then the
/// right edge, then the top edge, then the bottom edge.
///
/// @param goal the rectangle
/// @param out receives x and z
/// @return 1
/// @quirk An edge that does not fit in sixteen bits contributes only its low sixteen bits
///        to the snapped cell.
[[nodiscard]] int32_t path_rect_world_point(const RectGoal& goal, NavPoint& out);

/// Says whether the cell lies on the rectangle border.
///
/// @param goal the rectangle
/// @param x cell column
/// @param z cell row
/// @return 1 on the border, otherwise 0
[[nodiscard]] int32_t path_cell_on_rect(const RectGoal& goal, int32_t x, int32_t z);

/// Distance from the cell to the rectangle, in the weighted border metric.
///
/// Inside, the result is the smaller gap to an edge, shifted up by 4. Outside one axis,
/// that gap is shifted up by 4. Outside both, the longer gap is weighted 16 and the shorter 6.
///
/// @param goal the rectangle
/// @param x cell column
/// @param z cell row
/// @return the weighted distance
[[nodiscard]] int32_t path_rect_distance(const RectGoal& goal, int32_t x, int32_t z);

/// Packs the airborne goal into `writer`.
///
/// The low eight flag bits are written first. Bit 0x01 then writes the range and the slot of
/// the bound unit, or 0 when that unit is missing or not alive. Bits 0x10, 0x08 and 0x40 write
/// the three shorts. Bit 0x20 writes the three position words.
///
/// @param goal the airborne goal
/// @param writer the bit writer
/// @param hooks the bit writer hook
void path_write_vtol_goal(const AirborneGoal& goal, void* writer, const GoalHooks& hooks);

/// Builds an airborne goal and, when a 54-byte read returns 54 bytes, resolves both stored
/// unit words and copies the flags, the shorts, the position and the tail word.
///
/// @param goal receives the airborne goal
/// @param navigator stored on the goal
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor, the unit resolver and the unit link
/// @return `goal`
[[nodiscard]] AirborneGoal& path_load_vtol_goal(
    AirborneGoal& goal, GoalNavigator* navigator, void* stream, void* source, const GoalHooks& hooks
);

/// Writes the airborne goal as a 54-byte record and returns 1.
///
/// Each stored unit contributes its slot when it is alive, and 0 otherwise. The first eight
/// bytes and the sixteen link bytes are zero. `ignored` is not read.
///
/// @param goal the airborne goal
/// @param ignored not read
/// @param stream the save stream
/// @param source the bind source
/// @param hooks the save cursor and the unit link
/// @return 1
[[nodiscard]] int32_t path_save_vtol_goal(
    const AirborneGoal& goal, void* ignored, void* stream, void* source, const GoalHooks& hooks
);

/// Builds an airborne goal from packed fields and binds a unit chosen from `units`.
///
/// `held` is stored as the held unit before any field is read. A zero index binds no unit.
/// Any other index names `units` at that index when the index is inside the span, the unit
/// is alive, and airborne_excluded is clear.
///
/// @param goal receives the airborne goal
/// @param held stored as the held unit. This is a unit pointer, not an index.
/// @param reader the bit reader
/// @param units the unit pool. Index 0 does not name the first unit.
/// @param hooks the bit reader and the unit link
/// @return `goal`
/// @quirk An index of 0 never selects the unit at the start of `units`.
[[nodiscard]] AirborneGoal& path_read_vtol_goal(
    AirborneGoal& goal,
    KingdomsUnit* held,
    void* reader,
    std::span<KingdomsUnit> units,
    const GoalHooks& hooks
);

/// Builds an airborne goal from the same packed fields and discards the unit index.
///
/// The held unit is not written. The link is built empty and is not bound.
///
/// @param goal receives the airborne goal
/// @param reader the bit reader
/// @param hooks the bit reader and the unit link
/// @return `goal`
[[nodiscard]] AirborneGoal&
path_read_vtol_goal_loose(AirborneGoal& goal, void* reader, const GoalHooks& hooks);

/// Builds an airborne goal with flag 5, copies the navigator unit's position, stores `heading`
/// as the range, and binds `unit`.
///
/// @param goal receives the airborne goal
/// @param navigator the navigator being steered. Its unit is held, and its position is copied.
/// @param unit the unit the link is bound to
/// @param heading stored as the range. Only the low sixteen bits are kept.
/// @param hooks the unit link
/// @return `goal`
[[nodiscard]] AirborneGoal& path_init_vtol_goal_at_unit(
    AirborneGoal& goal,
    GoalNavigator* navigator,
    KingdomsUnit* unit,
    int32_t heading,
    const GoalHooks& hooks
);

/// Builds an airborne goal with flag 0x20, copies `point`, and stores a range of 0xffff.
///
/// The link is built empty. The held unit is the navigator's unit.
///
/// @param goal receives the airborne goal
/// @param navigator the navigator being steered
/// @param point three position words
/// @param hooks the unit link
/// @return `goal`
[[nodiscard]] AirborneGoal& path_init_vtol_goal_at_point(
    AirborneGoal& goal, GoalNavigator* navigator, const NavPoint& point, const GoalHooks& hooks
);

/// Builds an airborne goal with flag 0xa3, binds `unit`, then copies `point`.
///
/// The range is 0xffff. The held unit is the navigator's unit.
///
/// @param goal receives the airborne goal
/// @param navigator the navigator being steered
/// @param unit the unit the link is bound to
/// @param point three position words
/// @param hooks the unit link
/// @return `goal`
[[nodiscard]] AirborneGoal& path_init_vtol_goal_bound(
    AirborneGoal& goal,
    GoalNavigator* navigator,
    KingdomsUnit* unit,
    const NavPoint& point,
    const GoalHooks& hooks
);

} // namespace oa::kingdoms::sim::movement

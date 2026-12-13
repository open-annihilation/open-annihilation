// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Class grids, motion flags, and one step of a unit that is carried or on the ground.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

#pragma pack(push, 1)

/// Motion of one unit. The unit names it. A navigator word of 0 is no navigator.
///
/// The damped triple is scaled and then banked. The stamp is the tick this
/// motion last met a class window. The due word is the tick an order may run.
/// Bits 0 and 1 of the flags are the move mode. Bit 2 is blocked. Bit 3 is the
/// first block. Bit 11 is on a road. Bit 12 is under the sea.
struct Motion {
    uint32_t navigator{};
    uint32_t movement_class{};
    int32_t along{};
    int32_t cross{};
    int32_t lateral{};
    int32_t damped_x{};
    int32_t damped_y{};
    int32_t damped_z{};
    int32_t speed{};
    int16_t turn{};
    /// Degree count last given to a turn script.
    int16_t started_degrees{};
    uint32_t stamp{};
    uint32_t moved_tick{};
    uint32_t due{};
    /// Heading to take once the unit has stopped and the stop bit is set.
    int16_t rest_heading{};
    uint16_t flags{};
};

OA_ASSERT_SIZE(Motion, 0x38);
OA_ASSERT_OFFSET(Motion, navigator, 0x00);
OA_ASSERT_OFFSET(Motion, movement_class, 0x04);
OA_ASSERT_OFFSET(Motion, along, 0x08);
OA_ASSERT_OFFSET(Motion, cross, 0x0c);
OA_ASSERT_OFFSET(Motion, lateral, 0x10);
OA_ASSERT_OFFSET(Motion, damped_x, 0x14);
OA_ASSERT_OFFSET(Motion, damped_y, 0x18);
OA_ASSERT_OFFSET(Motion, damped_z, 0x1c);
OA_ASSERT_OFFSET(Motion, speed, 0x20);
OA_ASSERT_OFFSET(Motion, turn, 0x24);
OA_ASSERT_OFFSET(Motion, started_degrees, 0x26);
OA_ASSERT_OFFSET(Motion, stamp, 0x28);
OA_ASSERT_OFFSET(Motion, moved_tick, 0x2c);
OA_ASSERT_OFFSET(Motion, due, 0x30);
OA_ASSERT_OFFSET(Motion, rest_heading, 0x34);
OA_ASSERT_OFFSET(Motion, flags, 0x36);

/// Six bytes a carried piece writes over the unit's bank, heading and pitch.
struct PiecePose {
    uint32_t bank_heading{};
    uint16_t pitch{};
};

OA_ASSERT_SIZE(PiecePose, 6);
OA_ASSERT_OFFSET(PiecePose, bank_heading, 0);
OA_ASSERT_OFFSET(PiecePose, pitch, 4);

#pragma pack(pop)

/// Records a motion step reads through the unit. A null record the step would
/// follow ends the program and names it.
///
/// `motion` is the motion the unit names. It can differ from the motion the
/// call is made on: a speed reads the components here and the flag bits there.
/// `carrier_motion` is the carrier's motion when the carrier has one.
struct UnitLinks {
    const KingdomsUnitDef* definition{};
    const KingdomsPlayer* seat{};
    const KingdomsUnit* carrier{};
    const Motion* motion{};
    const Motion* carrier_motion{};
};

/// Storage for the one navigator a motion is given.
///
/// A null pointer for the kind that is built is a failed allocation: the
/// navigator word stays 0 and the constructor is not called. The local ground
/// navigator is `path`. The remote ground navigator is `remote`. Both flyers
/// use `vtol`, because this module has one flying navigator. The unit window
/// gives that navigator the unit's slot.
struct NavigatorOffer {
    Navigator* path{};
    RemotePath* remote{};
    VtolNavigator* vtol{};
};

/// The navigator a later step calls. `object` is set when the motion's
/// navigator word is set. A word of 0, or a word set with no object, ends
/// the program when a step calls through it.
struct LiveNavigator {
    void* object{};
};

/// Packed grid words for one movement class.
///
/// The class's kept bytes hold the width, the height and a marker. The marker
/// is 0 when there are no words and 1 when `cells` holds them. A 64-bit pointer
/// does not fit in the marker. The owner should split `kept` into those three
/// words. The word count is the width times the height rounded up to a group of
/// eight. A read or a write past `cells` ends the program and names `class_grid`.
struct ClassGrid {
    std::span<uint32_t> cells{};
};

/// Calls these routines make that are not declared yet.
///
/// An unset call ends the program and names itself on the path that reaches it.
/// A path that does not reach a call leaves that function unset.
struct ClassMotionHooks {
    void* context{};

    /// Sends an activity change. The orders module binds this.
    ///
    /// Called on the unit. `kind` is 1. `active` is 0 when the new mode is 1,
    /// and 1 for every other mode. The whole values are passed.
    void (*send_activity)(void* context, KingdomsUnit& unit, int32_t kind, int32_t active){};

    /// Starts the move-rate script. The script module binds this.
    ///
    /// Called on `script`, which is the unit's script word and may be 0.
    /// The eight arguments are the name "MoveRate", 0, 1, 1, `band`, 0, 0, 0.
    /// `band` is the new band, 0 through 3.
    void (*move_rate)(void* context, uint32_t script, int32_t band){};

    /// Samples one phase. The simulation core binds this.
    ///
    /// Called on the match. `phase` is the whole id.
    void (*accumulate_phase)(void* context, KingdomsGame& game, int32_t phase){};

    /// Steps the navigator. The navigator's step binds this.
    ///
    /// Called on the navigator with no further argument. The return is ignored.
    void (*navigator_step)(void* context, void* navigator){};

    /// Asks the navigator whether an order is due. The navigator's query binds this.
    ///
    /// The whole return is tested. Zero skips the order.
    uint32_t (*navigator_query)(void* context, void* navigator){};

    /// Runs the order when the query is nonzero and the tick is due.
    ///
    /// Called on the motion, with the unit. The orders module binds this.
    /// The routine is not declared yet.
    void (*orders_when_due)(void* context, Motion& motion, KingdomsUnit& unit){};

    /// Steers a unit that is not flying. This module's steer binds this.
    ///
    /// Called on the motion, with the unit. It is not declared yet.
    void (*steer_toward_goal)(void* context, Motion& motion, KingdomsUnit& unit){};

    /// Updates the occupy sound. The script module binds this.
    ///
    /// Called with the unit. It is not declared yet.
    void (*update_sfx_occupy)(void* context, KingdomsUnit& unit){};

    /// Samples passability for one class. The map module binds this.
    ///
    /// Called on the class. `cell` and `footprint` are each a packed pair,
    /// low half x and high half z. The routine is not declared yet.
    void (*sample_passability)(
        void* context,
        data::defs_movement::MovementClass& move_class,
        uint32_t cell,
        uint32_t footprint
    ){};

    /// Releases one block a class holds. The block owner binds this.
    ///
    /// A zero reference is released in the routine and does not call this.
    /// A nonzero reference is the whole word stored in the class.
    void (*release_block)(void* context, uint32_t ref){};

    /// Writes the goal, the desired velocity and a heading. The navigator's aim binds this.
    ///
    /// Called on the navigator. `goal` is x, height, z. `desired` is along,
    /// an unused middle word, and lateral. `heading` receives one word.
    void (*navigator_aim)(
        void* context, void* navigator, int32_t goal[3], int32_t desired[3], uint16_t* heading
    ){};

    /// Turns the unit toward `delta`. The script module binds this.
    ///
    /// Called on the motion. `delta` is the low sixteen bits of the heading
    /// difference. The last argument is 0. The return is ignored.
    void (*turn_direction)(
        void* context, Motion& motion, KingdomsUnit& unit, uint32_t delta, int32_t zero
    ){};

    /// Writes a carried piece's world position. The script module binds this.
    ///
    /// Called as (out, carrier, piece). Writes three words and returns the
    /// pointer it wrote. A null return ends the program.
    int32_t* (*piece_world_position)(
        void* context, int32_t* out, const KingdomsUnit& carrier, int32_t piece
    ){};

    /// Writes a carried piece's bank, heading and pitch. The script module binds this.
    ///
    /// Called as (out, carrier, piece). Writes six bytes and returns that pointer.
    PiecePose* (*piece_orientation)(
        void* context, PiecePose* out, const KingdomsUnit& carrier, int32_t piece
    ){};

    /// Tests a move onto a packed cell. The map module binds this.
    ///
    /// Called as (definition, slot, cell, mode, 0). Any nonzero return clears
    /// the block bits. Zero sets them. `slot` is the unit's slot word.
    int32_t (*test_move_cells)(
        void* context,
        const KingdomsUnitDef& def,
        uint32_t slot,
        uint32_t cell,
        int32_t mode,
        int32_t zero
    ){};

    /// Clears the ids this unit wrote on the plots. The map module binds this.
    void (*clear_footprint_ids)(void* context, KingdomsUnit& unit){};

    /// Links the unit onto its new cell. The map module binds this.
    void (*link_unit_plot)(void* context, KingdomsUnit& unit){};
};

/// Scales the damped triple by 62259/65536, adds `delta`, and banks from it.
///
/// The added triple is rotated by the unit heading for the bank and the pitch
/// only. That rotated pair is not stored. Both angles use the negated rotated
/// x, the definition's bank scale or pitch scale, and the match gravity.
///
/// @param[in,out] motion motion whose damped triple changes
/// @param[in,out] unit unit whose bank and pitch are stored
/// @param game match whose gravity scales the angles
/// @param links definition the scales are read from
/// @param delta along, cross and lateral added after the scale
void sim_damp_and_bank(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const int32_t delta[3]
);

/// Sets the low two motion-flag bits when they differ from `mode`.
///
/// Mode 1 also clears along, speed, cross and lateral, then damps with a zero
/// added triple. The activity send is (1, 0) for mode 1 and (1, 1) otherwise.
/// The low two bits are taken from the low byte of `mode`.
///
/// @param[in,out] motion motion whose flags change
/// @param[in,out] unit unit the activity is sent for
/// @param game match passed to the damp
/// @param links definition the damp reads
/// @param mode new mode; only its low two bits are stored
/// @param hooks activity send, reached only when the bits change
void sim_set_motion_mode(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    int32_t mode,
    const ClassMotionHooks& hooks
);

/// Advances a flying unit's velocity when its mode bits are 2.
///
/// Any other mode clears along, speed, the turn word, cross and lateral, and
/// returns. The flying path aims, scales acceleration and braking, clamps the
/// vertical speed when the unit's altitude word differs from the match limit,
/// steers toward the goal, stores the speed, and damps the change.
/// Squares are taken at 53-bit precision.
///
/// The four bytes after the sight record are compared with the altitude limit.
/// The unit owner should name that word.
///
/// @param[in,out] motion flying motion
/// @param[in,out] unit flying unit
/// @param game match
/// @param links definition and the motion the unit names
/// @param navigator navigator the aim is called on
/// @param hooks aim and the turn
void sim_step_flyer_velocity(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks
);

/// Moves a carried unit onto its piece, or a free unit by its velocity.
///
/// A carrier asks for the piece position, lifts a floater to the water, and
/// moves the cell. A finished live unit with the height mark clear copies the
/// piece pose. The carrier's speed is copied, or cleared when the carrier has
/// no motion. The position-written flag and the road and water motion bits are
/// cleared.
///
/// A free unit whose position and mode are unchanged returns. Otherwise the
/// moved tick is stored. The same cell and mode write the position and the
/// position-written flag. A seat in use with status 1 or 2 tests the new cell.
/// A clear cell drops the old footprint, writes the cell and links the unit.
/// A blocked cell clamps x and z into the old cell and may cut the speed.
///
/// @param[in,out] motion motion being stepped
/// @param[in,out] unit unit being moved
/// @param game match whose tick and sea level are read
/// @param links definition, seat, carrier and motions
/// @param hooks piece, cell test, footprint and link
/// @param world plots and the match the footprint routines read when a carried unit changes cell
/// @param footprint calls the footprint routines make
void sim_step_carried_or_ground(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const ClassMotionHooks& hooks,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
);

/// Stores a move-rate band in the unit flags and starts the script when it changes.
///
/// Band 0 is a blocked motion, a carried unit, or no speed and no turn. A flyer
/// bands the length of along and lateral. Any other unit bands the speed word.
/// The first rate is band 1, including a length equal to that rate. Above it,
/// the second rate is band 2, and above that band 3. The rates scale by the
/// road or water multiplier on the motion the unit names.
///
/// @param motion motion whose speed is read
/// @param[in,out] unit unit whose flag band is stored
/// @param links definition and the motion the unit names
/// @param hooks script start, reached only when the band changes
void sim_set_move_rate(
    const Motion& motion, KingdomsUnit& unit, const UnitLinks& links, const ClassMotionHooks& hooks
);

/// Percent of the speed limit, from 0 through 100.
///
/// Zero when the motion is blocked or the unit is carried. Otherwise the
/// truncated length of this motion's along and lateral, over the speed limit,
/// times 100, plus one half, truncated. A road or water bit on the motion the
/// unit names scales the limit. The length is at 53-bit precision.
///
/// @param motion motion whose along and lateral are measured
/// @param unit unit whose carrier, limit and named motion are read
/// @param links definition and the motion the unit names
/// @return the percent, clamped
[[nodiscard]] int32_t
sim_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links);

/// Signed percent of a speed, from -100 through 100.
///
/// Zero when this motion is blocked or the unit is carried. A flyer whose
/// scaled limit is below 262144 divides by 131072. A larger flyer limit divides
/// by that limit with its low two bits cleared, then halved. Any other unit
/// divides by the scaled limit. The numerator is this
/// motion's cross. One half is added, or subtracted when the high half of that
/// cross is negative.
///
/// @param motion motion whose cross is measured
/// @param unit unit whose carrier, limit and named motion are read
/// @param links definition and the motion the unit names
/// @return the signed percent, clamped
[[nodiscard]] int32_t
sim_signed_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links);

/// Signed percent of a turn rate, from -100 through 100.
///
/// Zero when the unit is carried. The larger of the turn rate and the standing
/// turn rate is the divisor, and a tie takes the standing rate. The comparison
/// is the low sixteen bits. A road or water bit on the motion the unit names
/// scales the rate that wins. The numerator is this motion's turn word.
///
/// @param motion motion whose turn word is measured
/// @param unit unit whose carrier and named motion are read
/// @param links definition and the motion the unit names
/// @return the signed percent, clamped
[[nodiscard]] int32_t
sim_turn_rate_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links);

/// Clears a motion and builds its navigator.
///
/// Along, speed, both turn words, cross, the stamp, the due word, lateral and
/// the damped triple become zero. The moved tick and the rest heading stay.
/// The flags keep bits 13, 14 and 15 and set bit 0. The movement class is
/// copied from the definition. A flyer builds the flying navigator, including
/// a flyer whose seat is remote. Any other remote seat builds the remote
/// ground path. Anyone else builds the ground path. A null offer for that
/// kind stores no navigator.
///
/// @param[in,out] motion motion to clear and attach
/// @param unit unit the navigator stores. Its slot comes from `units`
/// @param links definition and seat
/// @param offer storage for the one navigator
/// @param units window that gives the unit its slot
/// @return the same motion
Motion& sim_init_motion(
    Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const NavigatorOffer& offer,
    const UnitWindow& units
);

/// One step of a unit's motion.
///
/// The road bit follows the footprint. The water bit follows the high half of
/// the height against the sea. While phase marks are set, phases 38, 41, 25,
/// 39 or 40 are sampled around the navigator, the order and the steer. A query
/// that is due runs the order. A flyer steps its velocity. Anyone else is steered.
/// The carried or ground move and the move-rate band run either way, then the
/// occupy sound.
///
/// @param[in,out] motion motion being stepped
/// @param[in,out] unit unit being stepped
/// @param[in,out] game match
/// @param links definition, seat, carrier and motions
/// @param navigator navigator the virtual calls use
/// @param hooks calls this step reaches
/// @param plots road lookup
/// @param world plots and the match the footprint routines read when a carried unit changes cell
/// @param footprint calls the footprint routines make
void sim_step_motion(
    Motion& motion,
    KingdomsUnit& unit,
    KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const map::PlotAtHooks& plots,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
);

/// Clears the carried bytes of a class and gives it the open limits.
///
/// The clear runs on the carried bytes, 0x14 bytes into the class. Two limit
/// pairs become -10000 and 10000. The four slopes become 255. The name,
/// footprints, grid words, noted unit and both ticks become zero.
///
/// @param[in,out] move_class class to open
/// @return the same class
data::defs_movement::MovementClass&
sim_init_movement_class(data::defs_movement::MovementClass& move_class);

/// Releases the blocks a class holds.
///
/// The name word and the grid marker are released and left as they were.
/// Twenty-four slot triples walking back from the kept bytes are released and
/// zeroed, then twenty-four more from the middle of the carried bytes, then
/// the triple at carried byte 0x18 and the triple at carried byte 0x8.
/// The carried owner should name those slot groups.
///
/// @param[in,out] move_class class whose blocks are released
/// @param hooks release of a nonzero reference
void sim_free_movement_class(
    data::defs_movement::MovementClass& move_class, const ClassMotionHooks& hooks
);

/// Finds a named class, ignoring ASCII case.
///
/// A class whose name word is zero is skipped. The text is the table's name
/// for that slot. The first match is returned. A miss returns null. The locale
/// compare is not used; the startup flag that selects it is clear.
///
/// @param table classes and their names
/// @param name name to find
/// @return the class, or null
[[nodiscard]] data::defs_movement::MovementClass*
sim_find_movement_class(data::defs_movement::MovementTable& table, const char* name);

/// Replaces a class grid and clears its window.
///
/// The width and the height are stored. The old grid marker is released.
/// A word count of zero stores a zero marker. Any other count requires that
/// many words in `grid` and stores marker 1. The words are not cleared. The
/// near tick, the far tick and the noted unit become zero.
///
/// @param[in,out] move_class class whose grid changes
/// @param width column count
/// @param height row count
/// @param grid words the caller owns
/// @param hooks release of the previous marker
void sim_alloc_class_grid(
    data::defs_movement::MovementClass& move_class,
    int32_t width,
    int32_t height,
    ClassGrid& grid,
    const ClassMotionHooks& hooks
);

/// Lowers the path cost of a rectangle on one class grid.
///
/// The start is the packed origin minus the class footprint. The end is one
/// past the origin plus the packed extent. An empty rectangle returns before
/// either side is clamped. A start before zero is pulled to zero. An end past
/// the grid, compared as unsigned, is pulled to the grid size. The border
/// becomes 4 where its low three bits are above 4. When the low byte of
/// `clear_interior` is set, an interior cell whose low three bits are nonzero
/// becomes 0. Otherwise an interior cell whose low three bits are above 2
/// becomes 2.
///
/// @param[in,out] move_class class whose footprint and grid size are read
/// @param grid packed words
/// @param origin packed cell, low half x and high half z
/// @param extent packed size added to the origin
/// @param clear_interior low byte selects the interior write
void sim_lower_class_rect(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t origin,
    uint32_t extent,
    uint32_t clear_interior
);

/// Clears one shoreline sample.
///
/// The live byte becomes zero. Every sixteen-bit word after it becomes all-ones,
/// through the twenty-fourth shore tile.
///
/// @param[out] sample sample to clear
void sim_clear_sample_24(PathShoreSample& sample);

/// Clears the carried region of a class.
///
/// Three bytes the clear leaves unspecified are stored as zero. Bytes the clear
/// does not write stay, including the three bytes after each stored byte and
/// bytes 1 through 3 of each slot.
/// Twenty-four slots start at carried byte 0x28 and twenty-four more at 0x1a8.
///
/// @param[in,out] move_class class whose carried bytes are cleared
void sim_clear_movement_class(data::defs_movement::MovementClass& move_class);

/// Releases every live class name and every class grid.
///
/// A nonzero name is released, then the name word becomes zero, then the grid
/// is replaced with an empty one. That clears the grid marker, the noted unit
/// and both ticks. Empty names are not released.
///
/// @param[in,out] table classes to release
/// @param hooks release of a nonzero name or grid
void sim_free_movement_classes(
    data::defs_movement::MovementTable& table, const ClassMotionHooks& hooks
);

/// Stamps one unit onto the class grids.
///
/// A unit with no motion samples every live class. A unit with motion stores
/// the match tick on the stamp. When its low two flag bits are 1, each live
/// class whose near tick is above the previous stamp, and whose noted unit is
/// not this one, is sampled. The noted unit is the unit's slot plus one.
///
/// @param classes the thirty-two classes
/// @param unit unit being stamped
/// @param motion motion the unit names, or null when the word is zero
/// @param game match whose tick is stored
/// @param hooks passability sample
void sim_stamp_unit_on_class_grids(
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    KingdomsUnit& unit,
    Motion* motion,
    const KingdomsGame& game,
    const ClassMotionHooks& hooks
);

/// Slides one class's near and far ticks and restamps units that fell out.
///
/// The near tick is the match tick minus 10, or zero while the tick is 10 or
/// below. The far tick is the match tick minus 150, or zero while the tick is
/// 150 or below. The noted unit becomes this unit's slot plus one.
/// `restamp_every` of zero samples the cursor only when its stamp is below the
/// old near tick, and then lowers units that left a window when the near tick
/// changed. Any other value samples the cursor and every later alive unit that
/// has motion. The walk starts at the second unit and includes the last.
///
/// @param[in,out] move_class class whose window moves
/// @param grid words a fall-out lowers into
/// @param unit cursor unit
/// @param motion cursor motion
/// @param units units from the first through the last, inclusive
/// @param motions motion of each unit, or null when that unit has none
/// @param game match whose tick and pool are read
/// @param restamp_every nonzero samples every alive unit that has motion
/// @param hooks passability sample
void sim_advance_class_windows(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit& unit,
    Motion& motion,
    std::span<KingdomsUnit> units,
    std::span<Motion*> motions,
    const KingdomsGame& game,
    int32_t restamp_every,
    const ClassMotionHooks& hooks
);

/// Clears the noted unit, and lowers a live unit whose stamp fell behind.
///
/// A null unit returns after the clear. A unit that is not alive returns.
/// A stamp at or after the near tick returns. Otherwise the rectangle is
/// lowered, and the third argument is whether the stamp is below the far tick.
///
/// @param[in,out] move_class class whose noted unit is cleared
/// @param grid words a fall-out lowers into
/// @param unit unit to test, or null
/// @param motion motion the unit names
void sim_restamp_stale_unit(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit* unit,
    Motion* motion
);

} // namespace oa::kingdoms::sim::movement

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Class grids, motion flags, and one step of a unit that is carried or on the ground.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit/motion.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::script::calls {
struct ScriptCallHooks;
}

namespace oa::kingdoms::sim::movement {

struct GroundHooks;

#pragma pack(push, 1)

/// Scales the turn rate for a road or water, with roads taking priority.
/// @param definition unit type and fixed-point multipliers
/// @param motion movement flags
/// @return turn rate in turns of 65536 per tick, truncated toward zero
[[nodiscard]] uint16_t turn_rate_now(const KingdomsUnitDef& definition, const Motion& motion);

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
/// navigator is `path`. The remote ground navigator is `remote`. A flyer
/// steered here is `local_flyer`. A flyer steered by the peer is
/// `remote_flyer`. The two flyers are different kinds. The unit window gives
/// that navigator the unit's slot.
struct NavigatorOffer {
    Navigator* path{};
    RemotePath* remote{};
    LocalFlyer* local_flyer{};
    RemoteFlyer* remote_flyer{};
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

/// Match views used to refresh movement costs after an obstacle changes.
///
/// Each live class has its own packed words. Small updates share the grade
/// window, which is reset on the first cell of each new rectangle.
struct ClassPassability {
    map::MapWorld world{};
    std::array<ClassGrid, data::defs_movement::move_class_count> grids{};
    map::CellGradeWindow window{};
};

/// Calls these routines make that no header declares.
///
/// An unset call ends the program and names itself on the path that reaches it.
/// A path that does not reach a call leaves that function unset.
///
/// `send_activity` stays here: it is the orders send, and this module does not
/// link the orders module. The navigator calls, the order, the passability
/// sample and the carried piece are not declared either. The steer, the occupy
/// sound, the move-rate start, the footprint clear and the plot link are
/// declared and are not held here.
struct ClassMotionHooks {
    void* context{};

    /// Sends an activity change. The orders module would bind this.
    ///
    /// This module does not link the orders module, so the send stays here.
    /// Called on the unit. `kind` is 1. `active` is 0 when the new mode is 1,
    /// and 1 for every other mode. The whole values are passed.
    void (*send_activity)(void* context, KingdomsUnit& unit, int32_t kind, int32_t active){};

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

    /// Writes the goal, the desired velocity and a heading. The navigator's aim binds this.
    ///
    /// Called on the navigator. `goal` is x, height, z. `desired` is along,
    /// an unused middle word, and lateral. `heading` receives one word.
    /// The return is ignored. The flying step requires this call in mode 2.
    void (*navigator_aim)(
        void* context,
        void* navigator,
        map::CellPoint* goal,
        map::CellPoint* desired,
        uint16_t* heading
    ){};

    /// Writes a carried piece's world position. The script module binds this.
    ///
    /// Called as (out, carrier, piece). Writes the point and returns the
    /// pointer it wrote. A null return ends the program.
    map::CellPoint* (*piece_world_position)(
        void* context, map::CellPoint* out, const KingdomsUnit& carrier, int32_t piece
    ){};

    /// Writes a carried piece's bank, heading and pitch. The script module binds this.
    ///
    /// Called as (out, carrier, piece). Writes six bytes and returns that pointer.
    PiecePose* (*piece_orientation)(
        void* context, PiecePose* out, const KingdomsUnit& carrier, int32_t piece
    ){};
};

/// Damps the change in velocity and banks and pitches about the current heading.
///
/// @param[in,out] motion stores the filtered vector
/// @param[in,out] unit receives bank and pitch
/// @param game match supplying gravity
/// @param links definition supplying both angle scales
/// @param delta along, cross and lateral changes in 16.16
void sim_damp_and_bank(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const int32_t delta[3]
);

/// Sets the low two motion-flag bits when they differ from `mode`.
///
/// Mode 1 clears along, speed, cross and lateral, eases the bank and
/// sends activity (1, 0). Any other mode sends activity
/// (1, 1). The flag word is read again after that send. The stored word is
/// `((flags ^ mode) & 3) ^ flags` from that second read. The low two bits come
/// from the low byte of `mode`.
///
/// @param[in,out] motion motion whose flags change
/// @param[in,out] unit unit the activity is sent for
/// @param game match passed to the attitude step
/// @param links definition supplying both angle scales
/// @param mode new mode; only its low two bits are stored
/// @param hooks activity send, reached only when the mode changes
void sim_set_motion_mode(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    int32_t mode,
    const ClassMotionHooks& hooks
);

/// Steers towards the navigator's point, velocity and heading in the air.
/// Other modes stop the motion without querying the navigator.
///
/// @param[in,out] motion velocity, turn, speed and damped change
/// @param[in,out] unit flying unit
/// @param game match supplying gravity and the off-map link
/// @param links definition and the motion the unit names
/// @param navigator navigator supplying the aim
/// @param hooks navigator calls
/// @param scripts starts TurnDirection on a change of turn direction
void sim_step_flyer_velocity(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const script::calls::ScriptCallHooks& scripts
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
/// moved tick is stored. The same cell and the same mode write the position
/// and the position-written flag. A first block limits the unit to half
/// speed. Further blocks limit it to a fifth until a cell test succeeds.
///
/// @param[in,out] motion motion being stepped
/// @param[in,out] unit unit being moved
/// @param game match whose tick and sea level are read
/// @param links definition, seat, carrier and motions
/// @param hooks piece position and piece pose
/// @param world plots and match used for a cell move
/// @param footprint calls that cell move makes
/// @quirk `build_remaining` compared with zero takes the equal bit. An
///        unordered compare sets that bit, so a not-a-number counts as
///        finished. A plain equality with zero does not.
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
/// @param scripts start of MoveRate, reached only when the band changes
void sim_set_move_rate(
    const Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const script::calls::ScriptCallHooks& scripts
);

/// Percent of the unit's speed limit, from 0 through 100.
///
/// Zero when the motion is blocked or the unit is carried. Otherwise the
/// truncated length of this motion's along and lateral, over the unit's speed
/// limit, times 100, plus one half, truncated. A road or water bit on the
/// motion the unit names scales that limit. The length is at 53-bit precision.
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
/// divides by the scaled limit. The limit is the unit's speed limit. The
/// numerator is this motion's cross. One half is added, or subtracted when the
/// high half of that cross is negative.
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
/// copied from the definition. A remote flyer builds `path_init_remote_vtol`.
/// A local flyer builds `path_init_local_vtol`. Any other remote seat builds
/// the remote ground path. Anyone else builds the ground path. A null offer
/// for that kind stores no navigator. The two flyers store different kinds.
///
/// @param[in,out] motion motion to clear and attach
/// @param unit unit the navigator stores. Its slot comes from `units`
/// @param links definition and seat
/// @param offer storage for the one navigator
/// @param units window that gives the unit its slot
/// @param navigator_hooks shared flyer build the flyer constructors call
/// @return the same motion
Motion& sim_init_motion(
    Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const NavigatorOffer& offer,
    const UnitWindow& units,
    const NavigatorHooks& navigator_hooks
);

/// One step of a unit's motion.
///
/// The road bit follows the footprint. The water bit follows the high half of
/// the height against the sea. While phase marks are set, phases 38, 41, 25,
/// 39 or 40 are sampled around the navigator, the order and the steer. A query
/// that is due runs the order. A flyer steers toward its aim. Anyone
/// else is steered by `sim_steer_toward_goal`, which receives this navigator
/// for the motion and again for the motion the unit names. The walk names
/// this motion, so both are the object the caller resolved. The carried or
/// ground move and the move-rate band run either way, then `update_sfx_occupy`.
///
/// @param[in,out] motion motion being stepped
/// @param[in,out] unit unit being stepped
/// @param[in,out] game match
/// @param links definition, seat, carrier and motions
/// @param navigator navigator the virtual calls use
/// @param hooks calls this step reaches that no header declares
/// @param ground goal and terrain the steer reads
/// @param scripts MoveRate and the occupy sound
/// @param plots road lookup
/// @param world plots and match used for a cell move
/// @param footprint calls that cell move makes
void sim_step_motion(
    Motion& motion,
    KingdomsUnit& unit,
    KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const GroundHooks& ground,
    const script::calls::ScriptCallHooks& scripts,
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

/// Clears the slot triples a class holds.
///
/// The caller owns the name slot and the grid span. Those words are left as
/// they were. Twenty-four slot triples walking back from the kept bytes are
/// zeroed, then twenty-four more from the middle of the carried bytes, then
/// the triple at carried byte 0x18 and the triple at carried byte 0x8.
/// The carried owner should name those slot groups. The two releases are the
/// runtime: a name slot and the caller's grid span are not written here.
///
/// @param[in,out] move_class class whose slot triples are cleared
void sim_free_movement_class(data::defs_movement::MovementClass& move_class);

/// Finds a named class, ignoring ASCII case.
///
/// The search is `defs_movement::find`, which calls the search both games
/// share. A class whose name word is zero is skipped. The first match is
/// returned. A miss returns null.
///
/// @param table classes and their names
/// @param name name to find
/// @return the class, or null
[[nodiscard]] data::defs_movement::MovementClass*
sim_find_movement_class(data::defs_movement::MovementTable& table, const char* name);

/// Replaces a class grid and clears its window.
///
/// The caller owns the grid span. The old marker is left as it was. The width
/// and the height are stored. A word count of zero stores a zero marker. Any
/// other count requires that many words in `grid` and stores marker 1. The
/// words are not cleared. The near tick, the far tick and the noted unit
/// become zero.
///
/// @param[in,out] move_class class whose grid changes
/// @param width column count
/// @param height row count
/// @param grid words the caller owns
void sim_alloc_class_grid(
    data::defs_movement::MovementClass& move_class, int32_t width, int32_t height, ClassGrid& grid
);

/// Number of packed words needed to open a class grid.
///
/// @param width columns
/// @param height rows
/// @return one word per column for each group of eight rows
[[nodiscard]] std::size_t sim_class_grid_words(int32_t width, int32_t height);

/// Scratch bytes for the two passes over an allocated grid.
///
/// @param move_class class with its dimensions and footprint
/// @return space for the longer padded line
[[nodiscard]] std::size_t
sim_class_grid_line_size(const data::defs_movement::MovementClass& move_class);

/// Stores the blocked bit while keeping the cost in the lower three bits.
///
/// @param move_class class supplying the column stride
/// @param[in,out] grid packed words
/// @param x column
/// @param z row
/// @param blocked low byte determines the new bit
void sim_set_class_flag(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t x,
    uint32_t z,
    uint32_t blocked
);

/// Builds the initial movement grid from plot costs, first across and then down.
///
/// @param move_class movement constraints and dimensions
/// @param[in,out] grid one nibble per origin
/// @param game water level, map width and definition count
/// @param plots terrain in row order
/// @param features backing records for direct and continued features
/// @param[in,out] line scratch of at least sim_class_grid_line_size bytes
void sim_fill_class_grid(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    std::span<uint8_t> line
);

/// Recomputes the class costs affected by a change to a footprint.
///
/// @param move_class class whose own footprint widens the area to the west and north
/// @param[in,out] grid words holding eight costs per column and group of rows
/// @param cell packed origin, low half x and high half z
/// @param footprint packed extent from the origin
/// @param[in,out] samples plots, occupants and the shared grade window
/// @quirk The east and south ends are compared as unsigned words. A negative
/// end therefore expands to the grid limit.
void sim_sample_passability(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t cell,
    uint32_t footprint,
    ClassPassability& samples
);

/// Refreshes the affected rectangle in each named class.
///
/// @param classes the thirty-two movement classes in slot order
/// @param cell packed origin, low half x and high half z
/// @param footprint packed extent from the origin
/// @param[in,out] samples match views, grid words and grade window
void sim_stamp_class_grids(
    std::span<const data::defs_movement::MovementClass, data::defs_movement::move_class_count>
        classes,
    uint32_t cell,
    uint32_t footprint,
    ClassPassability& samples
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
/// `live` becomes zero. `tile` and each of the twenty-four `shores` become
/// all-ones in both words.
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

/// Clears every live class name and replaces every class grid.
///
/// A nonzero name is the caller's slot. It is set to zero and is not released
/// here. The grid is then replaced with an empty one, which stores a zero
/// marker and clears the noted unit and both ticks.
///
/// @param[in,out] table classes to clear
void sim_free_movement_classes(data::defs_movement::MovementTable& table);

/// Stamps one unit onto the class grids.
///
/// A unit with no motion samples every live class. A unit with motion stores
/// the match tick on the stamp. When its low two flag bits are 1, each live
/// class whose near tick is above the previous stamp, and whose noted unit is
/// not this one, is sampled. The noted unit is the unit's slot in `units`,
/// the same index `slot_of` stores.
///
/// @param classes the thirty-two classes
/// @param unit unit being stamped
/// @param motion motion the unit names, or null when the word is zero
/// @param game match whose tick is stored
/// @param units window the noted slot is taken from
/// @param[in,out] samples match views, grid words and grade window
void sim_stamp_unit_on_class_grids(
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    KingdomsUnit& unit,
    Motion* motion,
    const KingdomsGame& game,
    const UnitWindow& units,
    ClassPassability& samples
);

/// Slides one class's near and far ticks and restamps units that fell out.
///
/// The near tick is the match tick minus 10, or zero while the tick is 10 or
/// below. The far tick is the match tick minus 150, or zero while the tick is
/// 150 or below. The noted unit becomes this unit's slot in `window`.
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
/// @param window window the noted slot is taken from
/// @param[in,out] samples match views, grid words and grade window
void sim_advance_class_windows(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit& unit,
    Motion& motion,
    std::span<KingdomsUnit> units,
    std::span<Motion*> motions,
    const KingdomsGame& game,
    int32_t restamp_every,
    const UnitWindow& window,
    ClassPassability& samples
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

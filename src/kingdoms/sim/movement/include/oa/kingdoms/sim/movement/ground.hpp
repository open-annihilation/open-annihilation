// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The start of a flight, a pitched speed limit, and steering.
#pragma once

#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <span>
#include <cstdint>

namespace oa::kingdoms::sim::script::calls {
struct ScriptCallHooks;
}

namespace oa::kingdoms::sim::movement {

/// One straight span of a route: the point left, the point aimed at and
/// the point after that.
///
/// y is the height. Steering reads x and z. `after` is the point the
/// stopping test measures to; a span asked for only two points leaves it
/// where `to` is.
struct RouteSpan {
    WorldPoint from{};
    WorldPoint to{};
    WorldPoint after{};
};

OA_ASSERT_SIZE(RouteSpan, 36);
OA_ASSERT_OFFSET(RouteSpan, from, 0);
OA_ASSERT_OFFSET(RouteSpan, to, 12);
OA_ASSERT_OFFSET(RouteSpan, after, 24);

/// Low two flag bits select the motion mode. Mode 1 is the one a flight leaves.
inline constexpr uint16_t motion_mode_mask = 0x3;

/// Stop, then face `rest_heading`, once the speed is zero.
inline constexpr uint16_t motion_stop_and_face = 0x10;

/// Lookahead field, bits 5 through 7 of the flag word. Zero keeps five cells.
inline constexpr uint16_t motion_lookahead_shift = 5;

/// Calls a flight, a speed limit and a steer make.
///
/// Each function that a path calls must be set. A call through an unset one
/// ends the program and names the hook. The program has no path that skips
/// the call. A missing motion, seat or navigator ends the program and names
/// the routine and that record at the read that uses it.
struct GroundHooks {
    void* context{};

    /// Clears weapon busy slots. Called on the unit with the slot count.
    ///
    /// The whole return is ignored. The combat clear binds this.
    void (*clear_weapon_busy)(void* context, KingdomsUnit* unit, int32_t slots){};

    /// A carried flyer detaches before the first activity change.
    CarryLinks carry{};
    decltype(&net_send_carry_link) send_carry_link{net_send_carry_link};

    /// Toggles one activity. Called on the unit with the two activity words.
    ///
    /// The whole return is ignored. The activity toggle binds this.
    void (*toggle_activity)(void* context, KingdomsUnit* unit, int32_t kind, int32_t value){};

    /// Plays a named script and posts it. Called on the script slot.
    ///
    /// The name is the first argument after the script slot. The whole return
    /// is ignored. The script player's play-and-post binds this.
    void (*play_and_post)(
        void* context, uint32_t script, const char* name, int32_t arg0, int32_t arg1
    ){};

    /// Posts a script event for the unit. The name is the event.
    ///
    /// The whole return is ignored. The script-event post binds this.
    void (*post_script_event)(void* context, KingdomsUnit* unit, const char* name){};

    /// Reports whether terrain adjusts this motion. Called on the navigator the caller hands in.
    ///
    /// The whole return is tested. Zero skips the terrain adjustment. The
    /// movement class binds this.
    int32_t (*terrain_enabled)(void* context, const LiveNavigator& navigator){};

    /// Reports whether the seat has terrain for the unit's squad.
    ///
    /// The whole return is tested. Zero skips the ground and water samples.
    /// The terrain query binds this. `squad_index` is `KingdomsUnit::squad_index`.
    int32_t (*terrain_present)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Ground speed factor for the seat and the unit's squad. The whole return is the factor.
    int32_t (*terrain_ground)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Water speed factor for the seat and the unit's squad. The whole return is the factor.
    int32_t (*terrain_water)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Writes one speed factor through `out` and returns that pointer.
    ///
    /// Called on the unit motion's navigator, with one out pointer. The factor is
    /// the word written through the returned pointer. The movement class binds this.
    int32_t* (*terrain_factor)(void* context, const LiveNavigator& navigator, int32_t* out){};

    /// Reports whether the motion has a goal. Called on this motion's navigator.
    ///
    /// The whole return is tested. Zero means there is no goal. The goal driver binds this.
    int32_t (*goal_present)(void* context, const LiveNavigator& navigator){};

    /// Writes route span `index` through `out`. Called on this motion's navigator.
    ///
    /// The whole return is ignored. Index 2 is the first aim and index 3 is the
    /// aim after that, with the point after that aim in `after`. The goal
    /// driver binds this.
    void (*read_route)(
        void* context, const LiveNavigator& navigator, RouteSpan* out, int32_t index
    ){};

    /// Writes the road-or-water scaled speed limit through `out` and returns that pointer.
    ///
    /// Called on the unit. The caller reads the word through the returned pointer.
    /// Each site calls this once, then reads the motion flags again. The orders
    /// speed limit binds this.
    int32_t* (*scaled_speed_limit)(void* context, KingdomsUnit* unit, int32_t* out){};
};

/// Borrowed lists filled by the map grader for one probe.
struct RouteOccupants {
    int32_t grade{};
    std::span<const uint16_t> ordinary{};
    std::span<const uint16_t> gates{};
};

/// Live match records and the order calls needed by the forward probe.
struct GroundProbe {
    void* context{};
    std::span<const KingdomsUnit> units{};
    std::span<const Motion> motions{};
    const GroundHooks* ground{};
    RouteOccupants (*grade)(void*, const KingdomsUnit&, int32_t cell, int32_t mode){};
    uint8_t (*can_open)(void*, oa_ref32 group){};
};

/// Grades the proposed footprint and checks the direction and speed of its occupants.
[[nodiscard]] int32_t movement_probe_occupied_cell(
    KingdomsUnit& unit,
    const KingdomsPlayer& seat,
    const WorldPoint& point,
    const GroundProbe& probe
);

/// The periodic seat chooses the bit of the sight grid used by floating units.
struct RouteSurvey {
    void* context{};
    uint8_t disabled{};
    std::span<const uint16_t> sight{};
    int32_t (*probe)(void*, KingdomsUnit&, const KingdomsPlayer&, const WorldPoint&){};
};

/// Checks the cells ahead and around a moving unit and advances past close
/// waypoints. Each advance repeats the probes on the shortened route.
/// A flyer only updates the probe flags and due tick and has no ground route.
/// @tparam Path local waypoint navigator or remote ground path
template <class Path>
void movement_step_around_cells(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsGame& game,
    Path* path,
    const RouteSurvey& survey
);

/// Squared horizontal distance to the line through the two route points.
/// The projection can lie outside the segment. Coincident points add the
/// high halves of the two squared offsets independently.
[[nodiscard]] int32_t
movement_segment_offset(const RouteSpan& line, const WorldPoint& point) noexcept;

/// Starts a flight: clears weapons, drops a carry, marks the activity, and may
/// play BeginFlight and leave motion mode 1.
///
/// The calls run first. A carrier slot that is not zero sends a link with parent
/// 0, piece -1, mode 2 and flag 1. A suppress of zero plays BeginFlight on the
/// unit's script slot and posts that name. The motion flags are read after those
/// calls. When their low two bits are 1, `sim_set_motion_mode` stores mode 2 on
/// this motion. That call also sends activity (1, 1). A missing motion ends the
/// program at that read and names `sim_begin_flight: unit.motion`.
///
/// @param unit unit that is taking off
/// @param kept_second not read
/// @param kept_third not read
/// @param suppress nonzero skips BeginFlight and the posted name
/// @param motion motion whose flags select the mode change. May differ from the
///        slot stored on the unit; the slot itself is only a reference.
/// @param game match forwarded to the mode change. Mode 2 does not read it.
/// @param links definition and motions forwarded to the mode change. Mode 2
///        does not read them.
/// @param class_hooks activity send the mode change uses
/// @param hooks weapon clear, carry link, activity, play and post
/// @quirk The two arguments between the unit and `suppress` are not read.
/// @quirk BeginFlight is skipped for any nonzero suppress, and the mode changes
///        only when the low two flag bits are already 1.
void sim_begin_flight(
    KingdomsUnit& unit,
    int32_t kept_second,
    int32_t kept_third,
    int32_t suppress,
    Motion* motion,
    const KingdomsGame& game,
    const UnitLinks& links,
    const ClassMotionHooks& class_hooks,
    const GroundHooks& hooks
);

/// Adds `speed_delta` to the speed, caps it by pitch, and writes the velocity.
///
/// A negative sum is stored as zero. The road and water bits are read from
/// `unit_motion`, which may be a different motion from the one being updated.
/// Road wins over water. Both the speed limit and the definition's top speed are
/// scaled. Flag bits in 0x700 then scale both again: 0x100 by 0xaac0 and 0x200
/// by 0x553f, the product shifted 16 bits toward minus infinity. That second
/// scale is not applied again when terrain later replaces the limit.
///
/// When this motion's navigator word is not zero and that navigator reports
/// terrain, an occupied seat whose status is 1 or 2 samples the ground, or the
/// water when the definition floats and its minimum water depth is above zero.
/// The sample is `unit.squad_index`. Any other seat asks the unit motion's
/// navigator for one factor. A positive factor below a quarter of the surfaced
/// top speed is raised to that quarter. While the factor stays under the already
/// scaled top speed, and that top speed is above zero, the limit becomes the
/// limit-to-top ratio times the factor.
///
/// The pitch word, read as signed and shifted 11 bits, is clamped to -5..5 and
/// selects 25, 55, 70, 85, 100, 100, 75, 50, 25, 20 or 15. That percent, times
/// the limit, caps the speed. The velocity is the heading at the capped speed:
/// x is the negated sine, y is zero and z is the negated cosine.
///
/// @param[in,out] motion motion whose speed and velocity are written
/// @param[in,out] unit unit whose limit, pitch, heading and squad are read
/// @param unit_motion motion whose road and water bits are read. Null ends the
///        program and names `sim_limit_speed_by_pitch: unit.motion`.
/// @param definition top speed, road and water multipliers, floater trait and
///        minimum water depth
/// @param seat seat sampled for terrain. Null ends the program and names
///        `sim_limit_speed_by_pitch: unit.seat` only on the path that reads the seat.
/// @param speed_delta added to the speed before the cap. Negative slows the unit.
/// @param navigator navigator of the motion being updated. Used when its navigator
///        word is not zero.
/// @param unit_navigator navigator of `unit_motion`, used for the terrain factor.
/// @param hooks terrain queries and the terrain factor
/// @quirk A navigator word of 0 skips terrain. The mode scale runs before terrain
///        and is not applied to a limit that terrain replaces.
/// @quirk A pitch index below -5 uses the -5 percent, and one above 5 uses the
///        5 percent.
void sim_limit_speed_by_pitch(
    Motion& motion,
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t speed_delta,
    const LiveNavigator& navigator,
    const LiveNavigator& unit_navigator,
    const GroundHooks& hooks
);

/// Steers toward the current goal, or brakes and may face the rest heading.
///
/// With no goal, the unit turns by a zero step, then slows by the surfaced brake
/// rate. Once the stop bit is set and the speed is zero, it faces `rest_heading`
/// in place. The brake bits, and the road and water bits of a nonzero turn, come
/// from `unit_motion`. The stop bit and the rest heading come from `motion`.
///
/// With a goal, the first route span is index 2. A lookahead field of zero uses
/// five cells and any other value uses one. The radius is that count shifted 20
/// bits. When the aim is outside the radius and the segment is at least one
/// world unit long, the aim is pulled back along the segment by the smaller of
/// the segment and the distance past the radius. The unit then turns toward that
/// aim. A nonzero step reads the road and water bits from `unit_motion`. The
/// next span is index 3. Its distance is taken before it is pulled, and a
/// distance above 0x500000 is the far choice. The far pull uses that same
/// distance as its radius. The squares that choose braking use the aim after
/// any pull and the point after that aim, which that span carries in its
/// third point. The high halves of the two squares are added with no carry
/// from the low halves.
///
/// The near choice and the far choice each read the scaled speed limit once per
/// site and then read the road and water bits again. The turn rate is the
/// definition's rate, or that rate times the road or water multiplier when those
/// bits are set, truncated toward zero. The unit speeds up only when the aim
/// square is above four times the high half of the squared turn quotient and
/// the square of the point after the aim is above the high half of the
/// squared brake ratio. Otherwise it brakes.
///
/// @param[in,out] motion motion being steered. Its navigator word selects the goal.
/// @param[in,out] unit unit whose position, heading and speed limit change
/// @param unit_motion motion whose road and water bits scale the brake, the
///        acceleration and a nonzero turn
/// @param definition brake, acceleration, multipliers and turn rate
/// @param seat seat passed on to the speed cap
/// @param navigator navigator of the motion being steered
/// @param unit_navigator navigator of `unit_motion`, passed on to the speed cap
/// @param hooks goal, routes, the scaled limit and the speed cap's terrain
/// @param scripts named-script start used when a turn starts one
/// @quirk Any nonzero lookahead field selects one cell. The field is not itself
///        the cell count.
/// @quirk The far choice is decided from the second aim's distance before that
///        aim is pulled back.
/// @quirk The facing step is the wrapped 16-bit difference of the headings. The
///        turn-rate quotient uses the absolute value of the 32-bit difference of
///        those same headings widened with zeros.
/// @quirk A short aim brakes. Its square's high half is zero, and that fails the
///        speed-up test.
/// @quirk A zero turn step does not read the road and water bits.
void sim_steer_toward_goal(
    Motion& motion,
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    const LiveNavigator& navigator,
    const LiveNavigator& unit_navigator,
    const GroundHooks& hooks,
    const script::calls::ScriptCallHooks& scripts
);

} // namespace oa::kingdoms::sim::movement

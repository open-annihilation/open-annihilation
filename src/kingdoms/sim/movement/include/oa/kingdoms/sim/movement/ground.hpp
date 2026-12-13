// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path-node heap, the start of a flight, a pitched speed limit, and steering.
#pragma once

#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::script::calls {
struct ScriptCallHooks;
}

namespace oa::kingdoms::sim::movement {

/// Nodes a path heap can hold.
///
/// A node index is stored in a 16-bit cell and read back widened with zeros,
/// so the last index that fits is 65535 and the store holds 65536 nodes.
inline constexpr int32_t path_node_limit = 65536;

/// Bytes in one path node. The heap walks nodes by this stride.
inline constexpr int32_t path_node_bytes = 0x14;

/// One node in a path heap. The key orders the heap. The slot is the node's index.
#pragma pack(push, 1)

struct PathNode {
    /// Index of this node in the heap order. A sift writes the index it lands on.
    int32_t heap_slot{};
    int32_t payload_a{};
    int32_t payload_b{};
    /// Signed key. A smaller key is nearer the root.
    int32_t key{};
    int32_t payload_c{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PathNode, 0x14);
OA_ASSERT_OFFSET(PathNode, heap_slot, 0x0);
OA_ASSERT_OFFSET(PathNode, payload_a, 0x4);
OA_ASSERT_OFFSET(PathNode, payload_b, 0x8);
OA_ASSERT_OFFSET(PathNode, key, 0xc);
OA_ASSERT_OFFSET(PathNode, payload_c, 0x10);

/// The path-node store and the heap that orders it.
///
/// `nodes` and `order` are the bases of the spans the owner passes to a grow.
/// The free head, the live node count and the heap count are left as stored
/// when the store grows. The capacity is the number of nodes the store can hold.
struct PathNodeHeap {
    PathNode* nodes{};
    PathNode** order{};
    int32_t free_head{};
    int32_t node_count{};
    int32_t capacity{};
    int32_t heap_count{};
};

/// One straight span of a route: the point left and the point aimed at.
///
/// y is the height. Steering reads x and z.
struct RouteSpan {
    WorldPoint from{};
    WorldPoint to{};
};

OA_ASSERT_SIZE(RouteSpan, 24);
OA_ASSERT_OFFSET(RouteSpan, from, 0);
OA_ASSERT_OFFSET(RouteSpan, to, 12);

/// Motion of one ground unit: velocity, speed, the turn step and the facing flags.
///
/// The first 0x28 bytes are the turn step a script turn reads. The link is the
/// movement object that answers goals, routes and terrain. Bytes that sit after
/// that link are not read, so they are not a separate field. The gap after the
/// velocity and the gap after the turn step are not read here.
#pragma pack(push, 1)

struct GroundMotion {
    /// Movement object. Null when this motion has no terrain and no goal.
    void* link{};
    int32_t vel_x{};
    int32_t vel_y{};
    int32_t vel_z{};
    uint8_t gap_after_velocity[0x0c]{};
    /// Speed, 16.16. Never stored negative.
    int32_t speed{};
    /// Step last applied to the heading.
    int16_t clamped_step{};
    /// Degree count last given to a turn script.
    int16_t started_degrees{};
    uint8_t gap_after_turn[0x0c]{};
    /// Heading to take once the unit has stopped and the stop bit is set.
    int16_t rest_heading{};
    /// Road, water, stop, lookahead and the speed mode. See the flag constants.
    uint16_t flags{};
};

#pragma pack(pop)

static_assert(sizeof(void*) == 8);
OA_ASSERT_SIZE(GroundMotion, 0x38);
OA_ASSERT_OFFSET(GroundMotion, link, 0x0);
OA_ASSERT_OFFSET(GroundMotion, vel_x, 0x8);
OA_ASSERT_OFFSET(GroundMotion, vel_y, 0xc);
OA_ASSERT_OFFSET(GroundMotion, vel_z, 0x10);
OA_ASSERT_OFFSET(GroundMotion, speed, 0x20);
OA_ASSERT_OFFSET(GroundMotion, clamped_step, 0x24);
OA_ASSERT_OFFSET(GroundMotion, started_degrees, 0x26);
OA_ASSERT_OFFSET(GroundMotion, rest_heading, 0x34);
OA_ASSERT_OFFSET(GroundMotion, flags, 0x36);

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
/// the call. A missing motion, seat or link ends the program and names that
/// record at the read that uses it.
struct GroundHooks {
    void* context{};

    /// Clears weapon busy slots. Called on the unit with the slot count.
    ///
    /// The whole return is ignored. The combat clear binds this.
    void (*clear_weapon_busy)(void* context, KingdomsUnit* unit, int32_t slots){};

    /// Sends a carry link. Called as (unit, parent, piece, mode, flag).
    ///
    /// The whole return is ignored. The carry-link send binds this once carry
    /// links are usable by both games. They are not, so this module does not
    /// call that send.
    void (*send_carry_link)(
        void* context, KingdomsUnit* unit, int32_t parent, int32_t piece, int32_t mode, int32_t flag
    ){};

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

    /// Reports whether terrain adjusts this motion. Called on this motion's link.
    ///
    /// The whole return is tested. Zero skips the terrain adjustment. The
    /// movement class binds this.
    int32_t (*terrain_enabled)(void* context, void* link){};

    /// Reports whether the seat has terrain for `class_index`.
    ///
    /// The whole return is tested. Zero skips the ground and water samples.
    /// The terrain query binds this.
    int32_t (*terrain_present)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Ground speed factor for the seat and `class_index`. The whole return is the factor.
    int32_t (*terrain_ground)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Water speed factor for the seat and `class_index`. The whole return is the factor.
    int32_t (*terrain_water)(void* context, KingdomsPlayer* seat, int32_t squad_index){};

    /// Writes one speed factor through `out` and returns that pointer.
    ///
    /// Called on the unit motion's link, with one out pointer. The factor is
    /// the word written through the returned pointer. The movement class binds this.
    int32_t* (*terrain_factor)(void* context, void* link, int32_t* out){};

    /// Reports whether the motion has a goal. Called on this motion's link.
    ///
    /// The whole return is tested. Zero means there is no goal. The goal driver binds this.
    int32_t (*goal_present)(void* context, void* link){};

    /// Writes route span `index` through `out`. Called on this motion's link.
    ///
    /// The whole return is ignored. Index 2 is the first aim and index 3 is the
    /// aim after that. The goal driver binds this.
    void (*read_route)(void* context, void* link, RouteSpan* out, int32_t index){};

    /// Writes the road-or-water scaled speed limit through `out` and returns that pointer.
    ///
    /// Called on the unit. The caller reads the word through the returned pointer.
    /// Each site calls this once, then reads the motion flags again. The orders
    /// speed limit binds this.
    int32_t* (*scaled_speed_limit)(void* context, KingdomsUnit* unit, int32_t* out){};
};

/// Restores the heap under the node at `index`.
///
/// The smaller child replaces the node, and the walk follows that child. When
/// the keys are equal the left child is the candidate. The walk stops when the
/// candidate is not smaller than the node being placed. A node with only a left
/// child uses that child. The node is stored at the index where the walk stops,
/// and that index is written into the node.
///
/// @param[in,out] heap heap whose order and node slots change
/// @param index index to sift from
/// @quirk Equal keys do not swap. The left child is still the candidate, and a
///        candidate that is not smaller stops the walk.
void path_sift_heap_down(PathNodeHeap& heap, int32_t index);

/// Grows the path-node store to at least `requested` nodes.
///
/// A request below the capacity becomes the capacity plus half the capacity
/// plus 16. A request at or above the capacity becomes the capacity. The live
/// nodes are copied and each heap pointer is moved by whole nodes of
/// `path_node_bytes`. The free head, the live count and the heap count stay.
/// The node and order pointers stay at the span bases: this store does not
/// move. A capacity below zero, above `path_node_limit`, or past either span
/// ends the program and names `path_nodes`.
///
/// @param[in,out] heap heap whose capacity is written
/// @param node_store owner storage for the nodes. `heap.nodes` is its base.
/// @param order_store owner storage for the heap order. `heap.order` is its base.
/// @param requested count asked for. A negative request is below any capacity.
/// @quirk A request equal to the capacity leaves the capacity as it is. Only a
///        smaller request adds half the capacity and 16.
void path_grow_node_heap(
    PathNodeHeap& heap,
    std::span<PathNode> node_store,
    std::span<PathNode*> order_store,
    int32_t requested
);

struct Motion;
struct UnitLinks;
struct ClassMotionHooks;

/// Starts a flight: clears weapons, drops a carry, marks the activity, and may
/// play BeginFlight and leave motion mode 1.
///
/// The calls run first. A carrier slot that is not zero sends a link with parent
/// 0, piece -1, mode 2 and flag 1. A suppress of zero plays BeginFlight on the
/// unit's script slot and posts that name. The motion flags are read after those
/// calls. When their low two bits are 1, `sim_set_motion_mode` stores mode 2 on
/// this motion. That call also sends activity (1, 1). A missing motion ends the
/// program at that read and names `unit.motion`.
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
/// by 0x553f, the product shifted 16 bits toward zero. That second scale is not
/// applied again when terrain later replaces the limit.
///
/// When this motion's link reports terrain, an occupied seat whose status is 1
/// or 2 samples the ground, or the water when the definition floats and its
/// minimum water depth is above zero. The sample is `class_index`, which the
/// caller passes because the unit record does not name that word yet. Any
/// other seat asks the unit motion's link for one factor. A positive factor
/// below a quarter of the surfaced top speed is raised to that quarter. While
/// the factor stays under the already scaled top speed, and that top speed is
/// above zero, the limit becomes the limit-to-top ratio times the factor.
///
/// The pitch word, read as signed and shifted 11 bits, is clamped to -5..5 and
/// selects 25, 55, 70, 85, 100, 100, 75, 50, 25, 20 or 15. That percent, times
/// the limit, caps the speed. The velocity is the heading at the capped speed:
/// x is the negated sine, y is zero and z is the negated cosine.
///
/// @param[in,out] motion motion whose speed and velocity are written
/// @param[in,out] unit unit whose limit, pitch and heading are read
/// @param unit_motion motion whose road and water bits are read. Null ends the
///        program and names `unit.motion`.
/// @param definition top speed, road and water multipliers, floater trait and
///        minimum water depth
/// @param seat seat sampled for terrain. Null ends the program and names
///        `unit.seat` only on the path that reads the seat.
/// @param speed_delta added to the speed before the cap. Negative slows the unit.
/// @param class_index movement class passed to the terrain samples
/// @param hooks terrain queries and the terrain factor
/// @quirk The mode scale runs before terrain and is not applied to a limit that
///        terrain replaces.
/// @quirk A pitch index below -5 uses the -5 percent, and one above 5 uses the
///        5 percent.
void sim_limit_speed_by_pitch(
    GroundMotion& motion,
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t speed_delta,
    int32_t class_index,
    const GroundHooks& hooks
);

/// Steers toward the current goal, or brakes and may face the rest heading.
///
/// With no goal, the unit turns by a zero step, then slows by the surfaced brake
/// rate. Once the stop bit is set and the speed is zero, it faces `rest_heading`
/// in place. The brake bits come from `unit_motion`. The stop bit and the rest
/// heading come from `motion`.
///
/// With a goal, the first route span is index 2. A lookahead field of zero uses
/// five cells and any other value uses one. The radius is that count shifted 20
/// bits. When the aim is outside the radius and the segment is at least one
/// world unit long, the aim is pulled back along the segment by the smaller of
/// the segment and the distance past the radius. The unit then turns toward that
/// aim. The next span is index 3. Its distance is taken before it is pulled, and
/// a distance above 0x500000 is the far choice. The far pull uses that same
/// distance as its radius. The squares that choose braking use the points after
/// any pull. The high halves of the two squares are added with no carry from the
/// low halves.
///
/// The near choice and the far choice each read the scaled speed limit once per
/// site and then read the road and water bits again. The turn rate is the
/// definition's rate, or that rate times the road or water multiplier when those
/// bits are set, truncated toward zero. The unit speeds up only when the goal
/// square is above four times the high half of the squared turn quotient and the
/// first aim's square is above the high half of the squared brake ratio.
/// Otherwise it brakes.
///
/// @param[in,out] motion motion being steered. Its link answers the goal and the routes.
/// @param[in,out] unit unit whose position, heading and speed limit change
/// @param unit_motion motion whose road and water bits scale the brake, the
///        acceleration and the turn rate
/// @param definition brake, acceleration, multipliers and turn rate
/// @param seat seat passed on to the speed cap
/// @param class_index movement class passed on to the speed cap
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
void sim_steer_toward_goal(
    GroundMotion& motion,
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t class_index,
    const GroundHooks& hooks,
    const script::calls::ScriptCallHooks& scripts
);

} // namespace oa::kingdoms::sim::movement

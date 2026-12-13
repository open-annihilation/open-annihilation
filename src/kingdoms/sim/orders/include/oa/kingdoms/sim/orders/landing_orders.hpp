// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL follow, landing, pickup, and the landing pad. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> landing_orders_not_implemented{};

/// One world position, three 16.16 coordinates.
using LandingPos = oa::kingdoms::sim::map::CellPoint;

/// Pieces one step can still be holding when the next step starts.
/// A step installs at most one piece and may build one it then drops.
inline constexpr int landing_piece_slots = 8;

/// Goals left attached after a step. These routines do not release a goal.
inline constexpr int landing_goal_slots = 8;

/// Units a landing step may collect from one seat. A longer window ends the program.
inline constexpr int landing_candidate_slots = 64;

/// Units a follow step may visit. A longer visit ends the program.
inline constexpr int landing_visit_slots = 64;

/// How far a seat's unit window steps. One unit record.
inline constexpr uint32_t landing_unit_stride = 0x138;

/// One flying goal. The flag word and the arrival radius are the bytes a step writes.
/// Movement keeps the rest of a flying goal; this store only has to hold those two.
#pragma pack(push, 1)

struct AirGoal {
    uint8_t carried_prefix[8]{};
    uint16_t flags{};
    int16_t arrive_radius{};
    uint8_t carried_tail[0x2a]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(AirGoal, 0x36);
OA_ASSERT_OFFSET(AirGoal, flags, 8);
OA_ASSERT_OFFSET(AirGoal, arrive_radius, 10);

/// One queued order piece. 0x72 bytes, the size the order store hands out.
///
/// `subject_ref` is the unit a rebind reads. `carried_ref` is the unit being
/// landed or picked up. The formation order names the same piece; the bytes
/// between its target and its goal are these two references.
#pragma pack(push, 1)

struct LandingOrder {
    uint32_t method_table{};
    uint8_t script_id{};
    /// Step inside the order. A step above the order's last one finishes it.
    uint8_t phase{};
    /// Order flags. Bits 8, 9 and 10 mark a move the order is holding.
    uint32_t flags{};
    /// Simulation tick the order may run again, written by the wait.
    uint32_t ready_at{};
    uint32_t target_ref{};
    /// Unit a rebind reads. The pickup step passes the carried chain with it.
    uint32_t subject_ref{};
    /// Unit the landing or pickup is aimed at.
    uint32_t carried_ref{};
    /// Callback list stored by the rebind. The step does not read it.
    uint32_t link_back{};
    uint8_t carried_after_link[4]{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int16_t mark_x{};
    int16_t mark_z{};
    uint8_t carried_after_mark[4]{};
    int32_t area_a_x{};
    int32_t area_a_y{};
    int32_t area_a_z{};
    int32_t area_b_x{};
    int32_t area_b_y{};
    int32_t area_b_z{};
    /// Approach count. The constructor stores the heading seed here.
    int32_t approach{};
    /// Hover count. The constructor stores the tag here.
    int32_t hover{};
    int32_t span{};
    /// Script flags. Bit 0x08000000 marks a follow that has already been far from its slot.
    uint32_t script_flags{};
    uint32_t issued_tick{};
    uint32_t carried_62{};
    uint32_t blocked{};
    /// Move word. Follow clears bits 8, 9 and 10 after flight starts.
    uint32_t move_state{};
    uint32_t move_ref{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(LandingOrder, 0x72);
OA_ASSERT_OFFSET(LandingOrder, script_id, 0x04);
OA_ASSERT_OFFSET(LandingOrder, phase, 0x05);
OA_ASSERT_OFFSET(LandingOrder, flags, 0x06);
OA_ASSERT_OFFSET(LandingOrder, ready_at, 0x0a);
OA_ASSERT_OFFSET(LandingOrder, target_ref, 0x0e);
OA_ASSERT_OFFSET(LandingOrder, subject_ref, 0x12);
OA_ASSERT_OFFSET(LandingOrder, carried_ref, 0x16);
OA_ASSERT_OFFSET(LandingOrder, link_back, 0x1a);
OA_ASSERT_OFFSET(LandingOrder, goal_x, 0x22);
OA_ASSERT_OFFSET(LandingOrder, goal_y, 0x26);
OA_ASSERT_OFFSET(LandingOrder, goal_z, 0x2a);
OA_ASSERT_OFFSET(LandingOrder, mark_x, 0x2e);
OA_ASSERT_OFFSET(LandingOrder, mark_z, 0x30);
OA_ASSERT_OFFSET(LandingOrder, area_a_x, 0x36);
OA_ASSERT_OFFSET(LandingOrder, approach, 0x4e);
OA_ASSERT_OFFSET(LandingOrder, hover, 0x52);
OA_ASSERT_OFFSET(LandingOrder, span, 0x56);
OA_ASSERT_OFFSET(LandingOrder, script_flags, 0x5a);
OA_ASSERT_OFFSET(LandingOrder, move_state, 0x6a);
OA_ASSERT_OFFSET(LandingOrder, move_ref, 0x6e);

/// Arguments of one new order, in the order the constructor stores them.
struct LandingDraft {
    /// Low eight bits of the looked-up script. Zero means the name was absent.
    uint8_t script_id{};
    /// Unit stored with the order, or zero.
    uint32_t subject{};
    /// Goal. Null stores a zero goal.
    const LandingPos* goal{};
    int32_t approach{};
    int32_t hover{};
    int32_t span{};
    LandingPos area_a{};
    LandingPos area_b{};
};

/// Arguments of the park order a pickup builds when it sets a unit down.
struct ParkDraft {
    uint8_t script_id{};
    int32_t marker{};
    uint32_t carried{};
    int32_t approach{};
    int32_t hover{};
    int32_t delay{};
    int32_t span{};
    /// 1 when the transport is not ready to set the unit down, otherwise 0.
    uint32_t ready_mark{};
    int32_t area_flag{};
    int32_t area_a{};
    int32_t area_b{};
};

/// Node a landing reads on the target. The script byte and the owner are the
/// fields the step compares. The bytes around them are carried.
#pragma pack(push, 1)

struct LandingNode {
    uint8_t carried_prefix[4]{};
    uint8_t script_id{};
    uint8_t carried_after_script[0x11]{};
    uint32_t owner_ref{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(LandingNode, script_id, 4);
OA_ASSERT_OFFSET(LandingNode, owner_ref, 0x16);

/// Pieces and goals that outlive the step. The caller owns the store.
/// A full store ends the program and names the list.
struct LandingStores {
    LandingOrder pieces[landing_piece_slots]{};
    bool piece_live[landing_piece_slots]{};
    AirGoal goals[landing_goal_slots]{};
    bool goal_live[landing_goal_slots]{};
};

/// Calls these steps make into units that are not declared yet.
///
/// An unset call ends the program and names the call. The program has no path
/// that skips the call.
///
/// `sim-orders-15` binds the order build, the queue, the drop, the wait and
/// the piece prepare. `sim-orders-17` binds the chosen order and the script
/// choice. `sim-orders-21` binds the two span calls. Movement binds the
/// heading, the flight start and the two goal builders. The map binds the
/// visit and the cell test. Combat binds the weapon signal. The network
/// session binds the position send and the carry link. The script module
/// binds the pad query, the carry check and the cob signal.
/// Scaled sine and cosine are `oa::base::game_math`.
/// Counting carried children is still the other game's `attached_child_count`.
/// No accepted ticket binds it for these records, so `count_children` stays a
/// call until that lands.
struct LandingHooks {
    /// Heading from `from` to `to`. The low 16 bits are the heading. The whole
    /// register is returned. Must be set. Movement binds this.
    uint32_t (*heading_between)(const LandingPos& from, const LandingPos& to) = nullptr;
    /// Script id of `name`, written into the byte the caller passed. Zero when
    /// the name is absent. Must be set. The order table binds this.
    uint8_t (*script_id_of)(const char* name) = nullptr;
    /// Fills `piece` from `draft` and returns it. The script byte is the
    /// draft's low eight bits. Must be set. `sim-orders-15` binds this.
    LandingOrder* (*build_order)(LandingOrder& piece, const LandingDraft& draft) = nullptr;
    /// Queues `piece` on `unit`. Must be set. `sim-orders-15` binds this.
    void (*queue_order)(KingdomsUnit& unit, LandingOrder& piece) = nullptr;
    /// Drops `piece` before its slot is released. Must be set when a piece is
    /// rejected. `sim-orders-15` binds this.
    void (*drop_piece)(LandingOrder& piece) = nullptr;
    /// Sets the order's low flag bit and stores the tick it may run again.
    /// `delay` is added to the simulation tick. Must be set. `sim-orders-15` binds this.
    void (*wait_order)(LandingOrder& order, int32_t delay) = nullptr;
    /// Builds a goal at `position` for `order` and returns it. Must be set.
    /// Movement binds this.
    AirGoal* (*init_goal_at_point)(AirGoal& goal, LandingOrder& order, const LandingPos& position) =
        nullptr;
    /// Builds a goal that seeks `target`. Must be set on the far landing path.
    /// Movement binds this.
    AirGoal* (*init_goal_seek)(AirGoal& goal, LandingOrder& order, uint32_t target) = nullptr;
    /// Sets the goal's own-radius bit and stores the low 16 bits of `radius`.
    /// A null goal is still passed through: the program calls this on the
    /// pointer the builder returned. Must be set. Movement binds this.
    void (*set_arrival)(AirGoal* goal, int32_t radius) = nullptr;
    /// Attaches `goal` to `order`. A null goal is still passed through.
    /// Must be set. `sim-orders-15` binds this.
    void (*replace_goal)(LandingOrder& order, AirGoal* goal) = nullptr;
    /// Nonzero when `unit` is inside the span. `mode` is 3 or 4 and `flag` is
    /// 1 or 0. Must be set. `sim-orders-21` binds this.
    int32_t (*within_span)(int32_t mode, int32_t flag, KingdomsUnit& unit) = nullptr;
    /// Writes a span point and returns it. The two small integers are 1 and 0
    /// at the only call. Must be set. `sim-orders-21` binds this.
    LandingPos* (*span_point)(LandingPos& out, int32_t first, int32_t second, KingdomsUnit& unit) =
        nullptr;
    /// Value in `0 .. bound - 1`. The whole register is used. Must be set.
    /// The generator is not a field of the match record.
    int32_t (*minstd)(int32_t bound) = nullptr;
    /// Drops the formation the unit is holding. One argument, the unit.
    /// Must be set on the far-slot path.
    void (*release_formation)(KingdomsUnit& unit) = nullptr;
    /// Clears order pieces. The value is 0 at the only call. Must be set on
    /// the far-slot path. `sim-orders-15` binds this.
    void (*drop_order_pieces)(KingdomsUnit& unit, int32_t value) = nullptr;
    /// Binds the order to the unit before flight starts. Arguments are the
    /// unit, then the order. Must be set on follow phase 0.
    void (*prepare_piece)(KingdomsUnit& unit, LandingOrder& order) = nullptr;
    /// Starts flight. The last two values are 0 at every call. Must be set.
    /// Movement binds this.
    void (*begin_flight)(KingdomsUnit& unit, LandingOrder& order, int32_t third, int32_t fourth) =
        nullptr;
    /// Signals the unit's weapons. The code is 3 at the only call. Must be set.
    /// Combat binds this.
    void (*signal_weapons)(KingdomsUnit& unit, int32_t code) = nullptr;
    /// Subject for a follow-on order, or zero. One argument, the unit.
    /// Must be set on follow phase 2.
    uint32_t (*chosen_subject)(KingdomsUnit& unit) = nullptr;
    /// Queues the chosen order. Nonzero means it was queued. The values after
    /// the subject are 0, 0, 1, 1. Must be set on follow phase 2.
    /// `sim-orders-17` binds this.
    int32_t (*queue_chosen)(
        KingdomsUnit& unit,
        uint32_t subject,
        int32_t third,
        int32_t fourth,
        int32_t fifth,
        int32_t sixth
    ) = nullptr;
    /// Visits units near `position` within `sight` (16.16). Each accepted unit
    /// reference is passed to `sink`. Must be set on follow phase 2. The map
    /// binds this.
    void (*visit_area)(
        KingdomsUnit& unit,
        KingdomsPlayer& seat,
        const LandingPos& position,
        int32_t sight,
        uint8_t mark,
        void (*sink)(void* context, uint32_t unit_ref),
        void* context
    ) = nullptr;
    /// Script name for the visited unit. The first byte of the returned text is
    /// the script id. A zero first byte abandons the visit. A null return ends
    /// the program. Command is 8. The two trailing values are 0. Must be set.
    /// `sim-orders-17` binds this.
    const char* (*choose_script)(
        char* buffer,
        int32_t command,
        KingdomsUnit& self,
        KingdomsUnit& picked,
        int32_t trailing_a,
        int32_t trailing_b
    ) = nullptr;
    /// Unit for a 32-bit reference, or null. Must be set when a reference is read.
    KingdomsUnit* (*unit_at)(uint32_t ref) = nullptr;
    /// Definition for a unit, or null. A null definition ends the program.
    /// Must be set. The definition table binds this.
    const KingdomsUnitDef* (*definition_of)(const KingdomsUnit& unit) = nullptr;
    /// Seat for a 32-bit reference, or null. Must be set when a seat is read.
    KingdomsPlayer* (*player_at)(uint32_t ref) = nullptr;
    /// Node for a 32-bit reference, or null. Must be set when a node is read.
    const LandingNode* (*node_at)(uint32_t ref) = nullptr;
    /// Reference of a unit, so a stored reference can be compared with it.
    /// Must be set when a unit is compared with a reference.
    uint32_t (*ref_of)(const KingdomsUnit& unit) = nullptr;
    /// The motion word the landing step reads. The program reads it whenever
    /// the motion reference is used, including when that reference is zero.
    /// Must be set on landing phase 2.
    int32_t (*motion_word)(uint32_t motion_ref) = nullptr;
    /// Nonzero when `transport` can carry `cargo`. The transport is the
    /// receiver. Must be set on the landing step. The script module binds this.
    int32_t (*can_carry)(KingdomsUnit& transport, KingdomsUnit& cargo) = nullptr;
    /// Local chatter. The name is the chatter key. Must be set when a landing
    /// or pickup refuses its target.
    void (*send_chat)(KingdomsUnit& unit, const char* name) = nullptr;
    /// Rebinds `order.subject_ref` against `chain_ref`.
    ///
    /// A chain that is zero, not alive, or withheld clears `carried_ref` and
    /// `link_back`. Otherwise `carried_ref` becomes the chain, `link_back`
    /// becomes that unit's callback list, and the chain's callback list points
    /// back at the subject. Must be set on pickup phase 1.
    void (*rebind_subject)(LandingOrder& order, uint32_t chain_ref) = nullptr;
    /// Nonzero when the cells are blocked. `packed` holds the goal cell x in
    /// the low word and the goal cell z in the high word. The two flags are
    /// (1, 0) and then (1, 1). Must be set on pickup phase 2. The map binds this.
    int32_t (*test_cells)(
        uint32_t def_ref, uint16_t slot, uint32_t packed, int32_t flag_a, int32_t flag_b
    ) = nullptr;
    /// Cob event. The name is "load" or "unload" and the code is 4. The position
    /// is the last argument. Must be set. Sound binds this.
    void (*signal_cob)(const char* name, int32_t code, const LandingPos& position) = nullptr;
    /// Effect at `position`. The reference is the match's mind-spin or swirl.
    /// Must be set.
    void (*spawn_effect)(const LandingPos& position, uint32_t effect_ref) = nullptr;
    /// Sends `unit` to `position`. Must be set on pickup phase 4. The network
    /// session binds this.
    void (*send_position)(uint32_t unit_ref, const LandingPos& position) = nullptr;
    /// Carry link. Landing passes the cargo, the transport, -1, 0, 1.
    /// Pickup passes the cargo, 0, -1, 1, 1. Must be set. The network session
    /// binds this.
    void (*send_carry_link)(
        uint32_t cargo, uint32_t transport, int32_t third, int32_t fourth, int32_t fifth
    ) = nullptr;
    /// Carried children of `unit`. The whole register is used. Called twice
    /// when the first result is 6 or less; the second result is the one kept.
    /// A first result above 6 is clamped to 6 and not read again.
    /// Must be set on pickup phase 4. Still the other game's child count.
    int32_t (*count_children)(KingdomsUnit& unit) = nullptr;
    /// Builds the park order. A zero script id builds nothing. Must be set on
    /// pickup phase 4. `sim-orders-15` binds this.
    void (*build_park)(const ParkDraft& draft) = nullptr;
    /// Nonzero when `piece` is free on `unit`. Must be set for the pad query.
    int32_t (*chain_misses_mark)(KingdomsUnit& unit, int32_t piece) = nullptr;
    /// Writes `count` pad pieces, each -1 when that slot has none. The name is
    /// "QueryLandingPad" and `count` is 4. The receiver is the unit's script.
    /// Must be set for the pad query. The script module binds this.
    void (*query_pads)(uint32_t script_ref, const char* name, int32_t* pads, int32_t count) =
        nullptr;
};

/// Follow order for a flying unit.
///
/// An altitude already at the match limit turns the unit back inside the map
/// and returns 2. Once the phase is past 0, a stage of 5 or more queues
/// VTOL_StepOut, waits one tick, and returns 2, or 8 when that script is missing.
///
/// Inside the first span the order compares the slot with the unit and may
/// drop the formation and return 2. It otherwise queues VTOL_Move_Formation
/// and returns 0, or 7 when that script is missing. The second span queues
/// the same order with a different span.
///
/// Phase 0 of a flying unit with motion starts flight and returns 1. Phase 1
/// orbits the goal and returns 1. Phase 2 returns 6 while caller bits 0x700
/// are set, returns 3 when a follow-on order is queued, and otherwise visits
/// or waits and returns 2, 3 or 8. Any other phase returns 7.
///
/// @param unit unit carrying the order
/// @param order order being stepped
/// @param events caller bits. 0x700 on phase 2 sets the phase back to 1
/// @param game match record, for the map edge and the altitude limit
/// @param stores pieces and goals that outlive the step
/// @param hooks calls into units that are not declared yet
/// @return order result: 0, 1, 2, 3, 6, 7 or 8
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk The slot test adds the high halves of the squared deltas. It does
///        not add the squares first.
/// @quirk A build fraction that is not a number compares equal to zero.
int32_t sim_order_vtol_follow(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
);

/// Landing order that brings a target onto this transport.
///
/// A missing, dead, or withheld target, caller bit 8, or a target at or under
/// the sea, returns 8 after the transport-failed chatter. An altitude at the
/// match limit returns 2. A target already on this transport returns 5. A
/// target on some other unit returns 8 with no chatter.
///
/// The target's node must name Move_Seek_Pickup and this transport, and the
/// transport must be able to carry it. Phase 0 starts flight and returns 1
/// when the transport distance is at least 16. Phase 1 steps out, closes, or
/// seeks and returns 0, 1, 2 or 8. Phase 2 waits on the load and returns 1, 2
/// or 8. Phase 3 links the carry and returns 5. Any other phase returns 7.
///
/// @param events bit 8 refuses the landing before the phase runs
/// @return order result: 0, 1, 2, 5, 7 or 8
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk The range test adds the high halves of the two squared horizontal
///        deltas and compares that sum with the square of the transport distance.
int32_t sim_order_vtol_landing(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
);

/// Pickup order that sets a carried unit down.
///
/// An altitude at the match limit returns 2. Without the transport capability
/// the order returns 7. With no carried chain it returns 5.
///
/// Phase 0 starts flight and returns 1. Phase 1 steps out, closes on the
/// goal, or seeks the goal and returns 0, 1, 2, 5 or 8. Phase 2 tests the
/// goal cells and returns 0, 1, 2, 4 or 8. Phase 3 returns 9 once six
/// approaches have passed, otherwise waits and returns 4. Phase 4 detaches
/// the unit and returns 0, or 7 when the unit is still carried. Any other
/// phase returns 7.
///
/// @param events accepted and ignored
/// @return order result: 0, 1, 2, 4, 5, 7, 8 or 9
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk A build fraction that is not a number compares equal to zero.
/// @quirk The child count is read twice when the first result is 6 or less,
///        and the second result is the one that scales the wait.
int32_t sim_order_vtol_pickup(
    KingdomsUnit& unit,
    LandingOrder& order,
    uint32_t events,
    const KingdomsGame& game,
    LandingStores& stores,
    const LandingHooks& hooks
);

/// First free landing-pad piece on `unit`.
///
/// When `piece` is not -1 and the chain does not already use it, that piece
/// is the answer. Otherwise the unit's script is asked for four pieces, and
/// the first of those that the chain does not use is the answer. None free
/// returns -1.
///
/// @param unit unit whose pads are queried
/// @param piece piece to try first, or -1 to skip that try
/// @param hooks chain test and the script query
/// @return a free piece, or -1
int32_t sim_query_landing_pad(KingdomsUnit& unit, int32_t piece, const LandingHooks& hooks);

} // namespace oa::kingdoms::sim::orders

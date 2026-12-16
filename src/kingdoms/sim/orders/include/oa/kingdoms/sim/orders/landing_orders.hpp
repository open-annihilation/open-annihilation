// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

using AirGoal = map::FlyingGoal;

/// VTOL follow, landing, pickup, and the landing pad. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> landing_orders_not_implemented{};

/// Calls these steps make into units that are not declared yet.
///
/// An unset call ends the program and names the call. The program has no path
/// that skips the call. The order, the order store, the goal store, and the
/// queue routines are the order queue's, reached through the `OrderQueueEnv`
/// the caller passes. The piece drop is `sim_drop_order_pieces`. The sleep is
/// `sim_sleep_piece`. The script choice is `sim_choose_order_script`. The pad
/// chain test is `sim_chain_misses_mark`. Draws are `random_bounded` on the
/// state the caller passes.
///
/// `set_arrival` and the two goal builders are this module's unit 18. The span
/// calls are unit 21. Releasing a formation is unit 19. Movement binds the
/// heading and the flight start. Combat binds the weapon signal. The map binds
/// the visit and the cell test. The script module binds the pad query, the
/// carry check, and the name-to-kind byte on the queue's own hooks. The network
/// session binds the position send. Movement sends the carry link.
///
/// `held_altitude` is the dword at byte 0xa4. The unit record does not name it
/// yet, so it stays a call until that record's owner splits it out.
///
/// Each hook's arguments after `context` are the program's, first argument first.
struct LandingHooks {
    void* context{};

    /// Altitude the unit is holding, compared with the match limit.
    int32_t (*held_altitude)(void* context, const KingdomsUnit& unit) = nullptr;

    /// Heading from `from` to `to`. The whole register is returned. The sine
    /// uses the low 16 bits.
    uint32_t (*heading_between)(
        void* context, const map::CellPoint& from, const map::CellPoint& to
    ) = nullptr;

    /// Builds a goal at `position` in `goal`, a slot of the goal store.
    /// A null goal is still passed through.
    void (*goal_at_point)(
        void* context, AirGoal* goal, KingdomsOrder& order, const map::CellPoint& position
    ) = nullptr;

    /// Builds a goal that seeks `target` in `goal`. A null goal is still passed.
    void (*goal_seek)(void* context, AirGoal* goal, KingdomsOrder& order, uint32_t target) =
        nullptr;

    /// Sets the goal's arrival radius. A null goal is still passed through.
    /// Called before the order's hold bits are written and before the goal is attached.
    void (*set_arrival)(void* context, AirGoal* goal, int32_t radius) = nullptr;

    /// Nonzero when `unit` is inside the span. The follow calls are
    /// `(unit, 1, 3)` and `(unit, 0, 4)`.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t flag, int32_t mode) = nullptr;

    /// Writes one span point and returns it. The follow call is `(out, unit, 0, 1)`.
    /// A null return ends the program.
    map::CellPoint* (*span_point)(
        void* context, map::CellPoint& out, KingdomsUnit& unit, int32_t second, int32_t first
    ) = nullptr;

    /// Drops the formation the unit is holding. One argument, the unit.
    void (*release_formation)(void* context, KingdomsUnit& unit) = nullptr;

    /// Starts flight. The last two values are 0 at every call.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ) = nullptr;

    /// Signals the unit's weapons. The code is 3 at the only call.
    void (*signal_weapons)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;

    /// Visits units near `position` within `sight`. The program's arguments are
    /// the position, the sight, and the visitor. Each accepted unit reference is
    /// passed to `sink`.
    void (*visit_area)(
        void* context,
        const map::CellPoint& position,
        int32_t sight,
        KingdomsUnit& unit,
        KingdomsPlayer& seat,
        void (*sink)(void* sink_context, uint32_t unit_ref),
        void* sink_context
    ) = nullptr;

    /// Inclusive seat window when the match uses slot numbers. Null uses unit references.
    map::UnitWindow (*seat_units)(void* context, const KingdomsPlayer& seat){};

    /// Nonzero when `transport` can carry `cargo`. The transport is the receiver.
    int32_t (*can_carry)(void* context, KingdomsUnit& transport, KingdomsUnit& cargo) = nullptr;

    /// Local chatter. The name is the chatter key.
    void (*send_chat)(void* context, KingdomsUnit& unit, const char* name) = nullptr;

    /// Rebinds `order`'s callback against `chain_ref`.
    ///
    /// A chain that is zero, not alive, or withheld clears the callback target
    /// and the following link. Otherwise the target becomes the chain.
    void (*rebind_subject)(void* context, KingdomsOrder& order, uint32_t chain_ref) = nullptr;

    /// Nonzero when the cells are blocked. The definition is the object at the
    /// cargo's definition word. `packed` holds the goal cell x in the low word
    /// and the goal cell z in the high word. The calls are
    /// `(def, slot, packed, 1, 0)` and then `(def, slot, packed, 1, 1)`.
    int32_t (*test_cells)(
        void* context,
        const KingdomsUnitDef* definition,
        uint16_t slot,
        uint32_t packed,
        int32_t flag_a,
        int32_t flag_b
    ) = nullptr;

    /// Cob event. The name is "load" or "unload", the code is 4, and the
    /// position is last.
    void (*signal_cob)(
        void* context, const char* name, int32_t code, const map::CellPoint& position
    ) = nullptr;

    /// Effect at `position`. The reference is the match's mind-spin or swirl.
    void (*spawn_effect)(void* context, const map::CellPoint& position, uint32_t effect_ref) =
        nullptr;

    /// Sends `unit` to `position`.
    void (*send_position)(void* context, uint32_t unit_ref, const map::CellPoint& position) =
        nullptr;

    /// Carry link. Landing passes the cargo, the transport, -1, 0, 1.
    /// Pickup passes the cargo, 0, -1, 1, 1.
    movement::CarryLinks carry{};
    decltype(&movement::net_send_carry_link) send_carry_link{movement::net_send_carry_link};

    /// Current signed speed of the passenger's motion.
    int32_t (*motion_word)(void* context, uint32_t motion_ref) = nullptr;

    /// Writes four pad pieces through the four pointers. Each is -1 when that
    /// slot has none. The name is "QueryLandingPad". The receiver is the unit's script.
    void (*query_pads)(
        void* context,
        uint32_t script_ref,
        const char* name,
        int32_t* pad_0,
        int32_t* pad_1,
        int32_t* pad_2,
        int32_t* pad_3
    ) = nullptr;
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
/// the same order with a different limit.
///
/// Phase 0 of a flying unit with motion starts flight and returns 1. Phase 1
/// orbits the goal and returns 1. Phase 2 returns 6 while caller bits 0x700
/// are set, returns 3 when a follow-on order is queued, and otherwise visits
/// or waits and returns 2, 3 or 8. Any other phase returns 7.
///
/// Orders and goals come from `env`. A full order store or goal store ends the
/// program. The binder of `replace_goal` gives the previous goal's slot back.
/// A visit can name any unit of the pool.
///
/// @param unit unit carrying the order
/// @param order order being stepped
/// @param events caller bits. 0x700 on phase 2 sets the phase back to 1
/// @param random_state generator state. The caller owns it
/// @param env match, stores, units, and the queue's calls
/// @param pieces piece store for the formation drop
/// @param hooks calls into units that are not declared yet
/// @return order result: 0, 1, 2, 3, 6, 7 or 8
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk The slot test adds the high halves of the squared deltas. It does
///        not add the squares first.
/// @quirk A build fraction that is not a number compares equal to zero.
int32_t sim_order_vtol_follow(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    OrderPieceEnv& pieces,
    const LandingHooks& hooks
) noexcept;

/// How a carrier approaches a passenger or a drop point.
enum class DropApproach { flight, surface };

/// Landing order that brings a target onto this transport.
///
/// A missing, dead, or withheld target or caller bit 8 returns 8 after the
/// transport-failed chatter. Aircraft also refuse submerged targets and
/// turn back at the altitude limit. A target already aboard returns 5. A
/// target on some other unit returns 8 with no chatter.
///
/// The target's node must name Move_Seek_Pickup and this transport, and the
/// transport must be able to carry it. Candidates are one seat's unit window.
/// Phase 0 starts flight and returns 1
/// when the transport distance is at least 16. Phase 1 steps out, closes, or
/// seeks and returns 0, 1, 2 or 8. Phase 2 waits on the load and returns 1, 2
/// or 8. Phase 3 links the carry and returns 5. Any other phase returns 7.
///
/// @param events bit 8 refuses the landing before the phase runs
/// @param approach surface carriers need a distance above 50 to start and
///        wait up to ten times for the passenger to stop moving
/// @return order result: 0, 1, 2, 5, 7 or 8
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk The range test adds the high halves of the two squared horizontal
///        deltas and compares that sum with the square of the transport distance.
int32_t sim_order_vtol_landing(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const LandingHooks& hooks,
    DropApproach approach = DropApproach::flight
) noexcept;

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
/// @param events a failed surface approach prevents retrying the same destination
/// @param approach surface carriers use a circle goal and can unload while stationary
/// @return order result: 0, 1, 2, 4, 5, 7, 8 or 9
/// @quirk A stage above 127 is negative and is not the high stage.
/// @quirk A build fraction that is not a number compares equal to zero.
/// @quirk The child count is read twice when the first result is 6 or less,
///        and the second result is the one that scales the wait.
int32_t sim_order_vtol_pickup(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const LandingHooks& hooks,
    DropApproach approach = DropApproach::flight
) noexcept;

/// First free landing-pad piece on `unit`.
///
/// When `piece` is not -1 and the chain does not already use it, that piece
/// is the answer. Otherwise the unit's script is asked for four pieces, and
/// the first of those that the chain does not use is the answer. None free
/// returns -1.
///
/// @param unit unit whose pads are queried
/// @param piece piece to try first, or -1 to skip that try
/// @param env unit table the chain walk indexes
/// @param hooks the script query
/// @return a free piece, or -1
int32_t sim_query_landing_pad(
    KingdomsUnit& unit, int32_t piece, const OrderQueueEnv& env, const LandingHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders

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

#include <cstdint>

namespace oa::kingdoms::sim::orders {

using AirGoal = map::FlyingGoal;

/// Calls the landing orders make into the rest of the match. An unset call ends
/// the program and names the call.
///
/// Orders, goals and scripts by name come from the `OrderQueueEnv` the caller
/// passes, and draws use the state the caller passes.
struct LandingHooks {
    void* context{};

    /// Whether a flyer on Hold Position that follows a unit leaves nearby enemies
    /// alone (air.guard-respects-hold-position).
    bool guard_holds_position{};

    /// Altitude the unit is holding, compared with the match's altitude limit.
    int32_t (*held_altitude)(void* context, const KingdomsUnit& unit) = nullptr;

    /// Heading from `from` to `to`, 65536 for a full turn. The low 16 bits
    /// count.
    uint32_t (*heading_between)(
        void* context, const map::CellPoint& from, const map::CellPoint& to
    ) = nullptr;

    /// Builds a goal at `position` in `goal`, a slot of the goal store.
    /// A null goal is still passed through.
    void (*goal_at_point)(
        void* context, AirGoal* goal, KingdomsOrder& order, const map::CellPoint& position
    ) = nullptr;

    /// Builds a goal in `goal` that follows the unit `target` names. A null goal
    /// is still passed through.
    void (*goal_seek)(void* context, AirGoal* goal, KingdomsOrder& order, uint32_t target) =
        nullptr;

    /// Sets the goal's arrival radius. A null goal is still passed through.
    /// Called before the order's hold bits are written and before the goal is attached.
    void (*set_arrival)(void* context, AirGoal* goal, int32_t radius) = nullptr;

    /// Nonzero when `unit` is outside its formation's span. A nonzero `flag`
    /// measures from the listed units. `mode` is the span, from 1, the
    /// tightest, to 5. The follow order asks with 1 and 3, then with 0 and 4.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t flag, int32_t mode) = nullptr;

    /// Writes the centre of the unit's formation and returns it. The follow order
    /// passes `second` 0 and `first` 1, the centre of the listed units without this
    /// one. A null return ends the program.
    map::CellPoint* (*span_point)(
        void* context, map::CellPoint& out, KingdomsUnit& unit, int32_t second, int32_t first
    ) = nullptr;

    /// Takes the unit out of the listed members of its squad.
    void (*release_formation)(void* context, KingdomsUnit& unit) = nullptr;

    /// Starts flight. `third` is not read. A nonzero `fourth` skips the
    /// BeginFlight script. Both are 0 at every call.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ) = nullptr;

    /// Marks a weapon slot busy. `code` is 3, all three slots, at the only
    /// call.
    void (*signal_weapons)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;

    /// Passes the reference of each unit near `position`, within `sight` world
    /// units, to `sink`.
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

    /// Nonzero when `transport` can carry `cargo`.
    int32_t (*can_carry)(void* context, KingdomsUnit& transport, KingdomsUnit& cargo) = nullptr;

    /// Shows the unit's chatter line `name` to its player.
    void (*send_chat)(void* context, KingdomsUnit& unit, const char* name) = nullptr;

    /// Makes the unit `chain_ref` names the order's target.
    ///
    /// Zero, or a unit that is not alive or is withheld, clears the target.
    void (*rebind_subject)(void* context, KingdomsOrder& order, uint32_t chain_ref) = nullptr;

    /// Nonzero when a unit of `definition` can stand on the cells. `slot` is
    /// the cargo's slot, which may already hold them. `packed` holds the goal
    /// cell's x in the low half and z in the high half. `flag_a` is 1, which
    /// walks the cells. A nonzero `flag_b` accepts a cell held by a unit that
    /// can move.
    int32_t (*test_cells)(
        void* context,
        const KingdomsUnitDef* definition,
        uint16_t slot,
        uint32_t packed,
        int32_t flag_a,
        int32_t flag_b
    ) = nullptr;

    /// Plays the sound `name` at `position`. The name is "load" or "unload",
    /// and `code` is 4, the sound's priority.
    void (*signal_cob)(
        void* context, const char* name, int32_t code, const map::CellPoint& position
    ) = nullptr;

    /// Plays an effect at `position`. The reference is the match's mind-spin or
    /// swirl.
    void (*spawn_effect)(void* context, const map::CellPoint& position, uint32_t effect_ref) =
        nullptr;

    /// Places the unit at `position` and tells the other players.
    void (*send_position)(void* context, uint32_t unit_ref, const map::CellPoint& position) =
        nullptr;

    /// Carry link. Landing passes the cargo, the transport, -1, 0, 1.
    /// Pickup passes the cargo, 0, -1, 1, 1.
    movement::CarryLinks carry{};
    decltype(&movement::net_send_carry_link) send_carry_link{movement::net_send_carry_link};

    /// Current speed of the passenger, 16.16.
    int32_t (*motion_word)(void* context, uint32_t motion_ref) = nullptr;

    /// Asks the unit's script `name`, "QueryLandingPad", for its four pads. Each result
    /// is a piece index, or -1 when there is no such pad.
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
/// @param hooks calls into the rest of the match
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

} // namespace oa::kingdoms::sim::orders

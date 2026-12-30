// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL repair, air-step, and formation move orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {

/// One world position, three 16.16 coordinates.
using WorldPos = oa::kingdoms::sim::map::CellPoint;

/// Values of one new order.
struct OrderDraft {
    /// Script id.
    uint8_t script_id{};
    /// Unit stored with the order, or null.
    KingdomsUnit* subject{};
    /// Goal. Null stores a zero goal.
    const WorldPos* goal{};
    /// Stored at `count`.
    int32_t heading_seed{};
    /// Stored at `extra`.
    int32_t tag{};
    /// Stored at `limit`.
    int32_t span{};
    WorldPos area_a{};
    WorldPos area_b{};
};

/// Calls these orders make into the rest of the match.
///
/// An unset call ends the program and names the call. A set call that returns a
/// null order also ends the program. The repair retreat and a landing search
/// that found a cell attach a null move and continue. Every other new move is
/// written before the order returns, and a null move there ends the program.
/// The caller passes the generator state.
struct VtolFormationHooks {
    /// Owning match, shared by all calls for this order.
    void* context{};
    /// Heading from `from` to `to`, on a circle of 65536. The low 16 bits
    /// count.
    uint32_t (*heading_between)(void* context, const WorldPos& from, const WorldPos& to) = nullptr;
    /// Script id of `name`, or zero when the name is absent.
    uint8_t (*script_id_of)(void* context, const char* name) = nullptr;
    /// Builds an order from `draft` and returns it. Null ends the program. The
    /// returned order's `kind` is the draft's script id.
    KingdomsOrder* (*make_order)(void* context, const OrderDraft& draft) = nullptr;
    /// Queues `order` on `unit`.
    void (*queue_order)(void* context, KingdomsUnit& unit, KingdomsOrder& order) = nullptr;
    /// Drops `order` and releases its store.
    void (*destroy_order)(void* context, KingdomsOrder& order) = nullptr;
    /// Puts the order to sleep for `delay` ticks.
    void (*wait_order)(void* context, KingdomsOrder& order, int32_t delay) = nullptr;
    /// Builds a move at `position` for `order`. Null is the failed store.
    map::FlyingGoal* (*make_move)(void* context, const WorldPos& position, KingdomsOrder& order) =
        nullptr;
    /// Sets the move's arrival radius to `hold` world units.
    void (*mark_move_hold)(void* context, map::FlyingGoal& move, uint16_t hold) = nullptr;
    /// Sets the move's height above the ground.
    void (*mark_move_height)(void* context, map::FlyingGoal& move, int32_t height_delta) = nullptr;
    /// Attaches `move` to `order`. A null move clears the attachment.
    void (*apply_move)(void* context, KingdomsOrder& order, map::FlyingGoal* move) = nullptr;
    /// Unit for a 32-bit reference, or null.
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref) = nullptr;
    /// Combat records the last attacker as a one-based slot.
    KingdomsUnit* (*credit_at)(void* context, oa_ref32 credit) = nullptr;
    /// Definition for a unit, or null.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit) = nullptr;
    /// Seat for a 32-bit reference, or null.
    KingdomsPlayer* (*player_from_ref)(void* context, uint32_t ref) = nullptr;
    /// Weapon for a 32-bit reference, or null.
    const KingdomsWeapon* (*weapon_from_ref)(void* context, uint32_t ref) = nullptr;
    /// Weapon reference at `slot`. Slots 0, 1 and 2 are the three weapons.
    /// A later slot is the reference stored that many words after them.
    uint32_t (*weapon_ref_at)(void* context, const KingdomsUnitDef& def, uint8_t slot) = nullptr;
    /// Category table at `slot`. Slots 0, 1 and 2 are the three bad-target
    /// tables. A later slot is the word stored that many words after them.
    uint32_t (*bad_target_table)(void* context, const KingdomsUnitDef& def, uint8_t slot) = nullptr;
    /// Nonzero when bit `key & 31` is set in word `key >> 5` of `table`.
    int32_t (*category_bit)(void* context, uint32_t table, uint16_t key) = nullptr;
    /// Selected weapon. The low byte is the slot, and the upper bytes can hold
    /// other data. `engage` takes the same value.
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit) = nullptr;
    /// Nonzero when the selected weapon does damage to `credit` and has it in
    /// range.
    int32_t (*engage)(void* context, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t selected) =
        nullptr;
    /// Nonzero for a melee weapon, whose range is not added. Its target's low
    /// two flag bits must be 1.
    uint8_t (*behavior_range)(void* context, const KingdomsWeapon& weapon) = nullptr;
    /// Nonzero for a weapon that turns to stone. It refuses a unit that cannot
    /// be turned to stone.
    uint8_t (*behavior_stone)(void* context, const KingdomsWeapon& weapon) = nullptr;
    /// Nonzero for a weapon that freezes. It refuses a unit that cannot be
    /// frozen.
    uint8_t (*behavior_freeze)(void* context, const KingdomsWeapon& weapon) = nullptr;
    /// Damage of the weapon against `target`. Zero means the weapon does not
    /// accept it.
    int32_t (*weapon_accepts)(void* context, const KingdomsWeapon& weapon, KingdomsUnit& target) =
        nullptr;
    /// Nonzero when the cell at `position` is clear to land on.
    int32_t (*landing_clear)(void* context, KingdomsUnit& unit, const WorldPos& position) = nullptr;
    /// Terrain height at `position`.
    int32_t (*terrain_height)(void* context, const WorldPos& position) = nullptr;
    /// Speed of the unit in percent of its limit, compared with 10. At or below
    /// 10 the repair order waits.
    int32_t (*motion_state)(void* context, KingdomsUnit& unit) = nullptr;
    /// Sets the mode of the unit's motion. `code` is 1 or 2.
    void (*motion_command)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;
    /// Marks the unit's weapon slots ready. A `code` of 3 is every slot.
    void (*signal_weapons)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;
    /// Marks the unit's weapon slots busy. `code` 3 is every slot.
    void (*busy_weapons)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;
    /// Starts the named script on the unit's script. The two numbers are 0
    /// and 1 at every call made here.
    void (*start_script)(
        void* context, uint32_t script, const char* name, int32_t second, int32_t third
    ) = nullptr;
    /// Tells the unit a script name, after the script itself was started.
    void (*notify_script)(void* context, KingdomsUnit& unit, const char* name) = nullptr;
    /// Reports one activity. The two numbers are 1 and 0 at the only call.
    void (*report_activity)(void* context, KingdomsUnit& unit, int32_t first, int32_t second) =
        nullptr;
    /// Starts flight. `third` is not read. `fourth` is 1 when the BeginFlight
    /// script is skipped and 0 when it runs.
    void (*prepare_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ) = nullptr;
    /// Nonzero when `unit` is outside its formation's span. A `mode` of 1
    /// measures from the listed units. No motion, no squad or a span outside 1
    /// to 5 gives zero.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t span) = nullptr;
    /// Writes the centre of the unit's formation and returns it. A nonzero
    /// `third` counts the unit in the average of the listed units. A nonzero
    /// `fourth` prefers the listed units to the whole squad.
    WorldPos* (*span_point)(
        void* context, WorldPos& out, KingdomsUnit& unit, int32_t third, int32_t fourth
    ) = nullptr;
    /// Builder slot near the unit, or null.
    KingdomsUnit* (*pick_builder)(void* context, KingdomsUnit& unit) = nullptr;
    /// Queues the chosen order. Nonzero means it was queued.
    /// The six values are the unit, the builder, then 0, 0, 1, 0.
    int32_t (*queue_chosen)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit& builder,
        int32_t third,
        int32_t fourth,
        int32_t fifth,
        int32_t sixth
    ) = nullptr;
    /// Script id for a follow-on order, or zero.
    ///
    /// Command 3 passes the chosen unit and a null position. Command 2 passes
    /// a null unit and the world point. `trailing` is zero at both calls.
    /// The word between the unit and the point on command 2 is zero.
    uint8_t (*choose_script)(
        void* context,
        int32_t command,
        KingdomsUnit& unit,
        KingdomsUnit* subject,
        const WorldPos* position,
        int32_t trailing
    ) = nullptr;
    /// Nonzero while the squad is in use. `seat` is a player reference.
    ///
    /// `squad_second`, `squad_third` and `squad_fourth` count the squad's
    /// listed flying, floating and ground units. The first read must be
    /// nonzero, and one nonzero count is enough.
    int32_t (*squad_first)(void* context, uint32_t seat, uint32_t squad_index) = nullptr;
    int32_t (*squad_second)(void* context, uint32_t seat, uint32_t squad_index) = nullptr;
    int32_t (*squad_third)(void* context, uint32_t seat, uint32_t squad_index) = nullptr;
    int32_t (*squad_fourth)(void* context, uint32_t seat, uint32_t squad_index) = nullptr;
    /// Takes the unit out of the listed members of its squad.
    void (*release_formation)(void* context, KingdomsUnit& unit) = nullptr;
    /// Drops the unit's queued orders. A `value` of zero, the only one passed,
    /// keeps those with the keep mark.
    void (*clear_hold)(void* context, KingdomsUnit& unit, int32_t value) = nullptr;
};

/// Turn back from the edge or choose a short move away from tracked units.
///
/// @param[in,out] unit flying unit whose heading and tracked slots set the scores
/// @param[in,out] order stores the chosen goal and move flags
/// @param game map limits and altitude limit
/// @param units match slots through the last valid slot, including slot zero
/// @param[in,out] draw_state match generator state
/// @param hooks definition, heading and move calls
/// @return 1 after choosing a move, 5 after turning inward or reaching phase one,
///         7 for any other phase or a unit that cannot fly
/// @quirk An inward turn retains the old flags. A scored move replaces them
///        only after attaching the move.
int32_t sim_order_vtol_step_out(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
);

/// Repair order for a flying unit.
///
/// A blocked order or caller bit 0x200 returns 5. An altitude already at the
/// match limit turns the unit back inside the map and returns 2. A stage byte
/// of 5 or more queues VTOL_StepOut and returns 0, or 8 when that script is
/// missing. Beyond the formation span the order queues
/// VTOL_Move_FormationStandby and returns 5, or 7 when that script is missing.
///
/// Phase 0 copies a zero goal from the unit, draws a heading, and returns 1.
/// Phase 1 waits while the motion answer is 10 or less, otherwise steps back
/// along the heading and returns 1. Phase 2 lands on a clear cell, searching
/// outward when the current cell is blocked, and returns 1 or 2. Phase 3
/// returns 5 when caller bit 0x100 is set, and 8 when it is clear. Any other
/// phase returns 7.
///
/// @param[in,out] unit unit carrying the order
/// @param[in,out] order order being stepped
/// @param caller_flags bits from the caller. 0x200 cancels, 0x100 finishes
///        phase 3, and 0x700 steps the heading when the landing search fails
/// @param game match record, for the map edge, the sea and the altitude limit
/// @param[in,out] draw_state generator state. The caller keeps it
/// @param hooks calls into the rest of the match
/// @return order result: 0, 1, 2, 5, 7 or 8
/// @quirk A stage byte above 127 is negative and is not the high stage.
/// @quirk A repair retreat with no move store still returns 1. A landing
///        move that is then given a height ends the program when the store
///        is empty.
int32_t sim_order_vtol_get_repaired(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
);

/// One step of an air order that is not yet a formation move.
///
/// The altitude limit returns 2, as the repair order does. A stage byte of 5
/// or more queues VTOL_StepOutStandby, waits one tick, and returns 0, or 8
/// when that script is missing. Beyond the formation span the order queues
/// VTOL_Move_FormationStandby and returns 0, or 7 when that script is missing.
///
/// Phase 0 of a flying unit with motion signals weapons, waits one tick, and
/// copies the target's cell. Phase 1 queues a builder order and returns 3,
/// or 1 when none is queued. Phase 2 of a flying unit whose low two flag bits
/// are 2 queues VTOL_LANDIFCAN and returns 5 when that script exists. It then
/// waits and returns 2. Any other phase returns 7.
///
/// @param[in,out] unit unit carrying the order
/// @param[in,out] order order being stepped
/// @param caller_flags accepted and ignored
/// @param game match record for the map edge and altitude limit
/// @param[in,out] draw_state generator state kept by the caller
/// @param hooks calls into other units
/// @return order result: 0, 1, 2, 3, 5, 7 or 8
int32_t sim_step_vtol_air_order(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
);

/// Standby that becomes a formation move.
///
/// The altitude limit returns 2. Once the phase is past 0, a stage byte of 5
/// or more queues VTOL_StepOutStandby when script flag 0x4000000 is set and
/// VTOL_StepOut otherwise, then waits one tick and returns 0, or 8 when the
/// script is missing.
///
/// Beyond the span, phase 0 of a flying unit takes a span point and returns 1.
/// Phase 1 snaps the goal onto the footprint and returns 0. Within the span,
/// a squad that can spare a builder returns 3, a random step returns 0, and
/// a squad that cannot returns 5. Any other phase returns 7.
///
/// @param[in,out] unit unit carrying the order
/// @param[in,out] order order being stepped
/// @param caller_flags accepted and ignored
/// @param game match record for the map edge and altitude limit
/// @param[in,out] draw_state generator state kept by the caller
/// @param hooks calls into other units
/// @return order result: 0, 1, 2, 3, 5, 7 or 8
int32_t sim_order_vtol_standby_and_vtol_move_formation(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
);

/// Formation move that holds a cell and then engages.
///
/// The altitude limit returns 2. Once the phase is past 0, a stage byte of 5
/// or more queues VTOL_StepOut and returns 0, or 8 when that script is missing.
/// Beyond the first span, the order compares the goal with the span point.
/// It may yield and return 2, otherwise it queues VTOL_Move_Formation with
/// span -2. Within the first span and beyond the second, it queues the same
/// order with span 4. Queuing returns 0, or 7 when the script is missing.
///
/// Phase 0 of a flying unit returns 1. Phase 1 snaps the goal and returns 1.
/// Phase 2 returns 1 while caller bits 0x700 are set, otherwise engages or
/// waits and returns 2 or 4. Phase 3 returns 5 while the order is blocked,
/// otherwise snaps the goal and returns 1. Phase 4 returns 5. Phase 5 returns
/// 4 when the unit is close to its mark and 7 when the follow-on script is
/// missing. Any other phase returns 7.
///
/// @param[in,out] unit unit carrying the order
/// @param[in,out] order order being stepped
/// @param caller_flags any bit in 0x700 makes phase 2 return 1
/// @param game match record for the map edge and altitude limit
/// @param[in,out] draw_state generator state kept by the caller
/// @param hooks calls into other units
/// @return order result: 0, 1, 2, 4, 5, 7 or 8
/// @quirk The distance test adds the high halves of the three squared deltas.
///        It does not add the squares first.
/// @quirk A build fraction that is not a number compares equal to zero.
int32_t sim_order_vtol_move_formation_standby(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t caller_flags,
    const KingdomsGame& game,
    uint32_t& draw_state,
    const VtolFormationHooks& hooks
);

} // namespace oa::kingdoms::sim::orders

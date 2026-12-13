// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Suppress, chase, and follow orders.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::map {
struct MapPlot;
}

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> chase_orders_not_implemented = {};

/// One suppress, chase, or follow order. 0x72 bytes, the size the store hands out.
///
/// A unit or parent stored here is a 32-bit slot. Zero is none. A nonzero slot
/// is a 1-based index into the window the caller passes. The four bytes at
/// `bind_head` are the start of the bind the rebind call uses.
#pragma pack(push, 1)

struct ChaseOrder {
    uint32_t method{};
    /// Script chosen for a replacement order. Zero means the name was absent.
    uint8_t script{};
    /// Step of the order. A step past the last one finishes it.
    uint8_t phase{};
    /// Events the order is waiting on.
    uint32_t wait_mask{};
    int32_t wake{};
    uint32_t holder{};
    uint32_t bind_head{};
    /// Unit the order is aimed at, or zero.
    uint32_t target{};
    uint32_t bind_mid{};
    uint32_t self_ref{};
    int32_t aim_x{};
    int32_t aim_y{};
    int32_t aim_z{};
    /// Map cell the leash is measured from.
    int16_t origin_x{};
    int16_t origin_z{};
    uint8_t carried[0x1c]{};
    /// Weapon slot. Zero asks the selected-weapon call which slot to use.
    int32_t weapon_slot{};
    /// Approach counter. A value of 100 or more may hand the order to a neighbour.
    int32_t approach{};
    /// How far the target may be from the origin, in whole cells. Zero skips the test.
    int32_t leash{};
    uint32_t marks{};
    uint32_t opened{};
    uint32_t link_pad{};
    /// Parent order, or zero. Its marks decide whether a squad slot is dropped.
    uint32_t parent{};
    uint32_t tail_a{};
    uint32_t tail_b{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ChaseOrder, 0x72);
OA_ASSERT_OFFSET(ChaseOrder, script, 0x04);
OA_ASSERT_OFFSET(ChaseOrder, phase, 0x05);
OA_ASSERT_OFFSET(ChaseOrder, wait_mask, 0x06);
OA_ASSERT_OFFSET(ChaseOrder, wake, 0x0a);
OA_ASSERT_OFFSET(ChaseOrder, holder, 0x0e);
OA_ASSERT_OFFSET(ChaseOrder, bind_head, 0x12);
OA_ASSERT_OFFSET(ChaseOrder, target, 0x16);
OA_ASSERT_OFFSET(ChaseOrder, bind_mid, 0x1a);
OA_ASSERT_OFFSET(ChaseOrder, self_ref, 0x1e);
OA_ASSERT_OFFSET(ChaseOrder, aim_x, 0x22);
OA_ASSERT_OFFSET(ChaseOrder, aim_y, 0x26);
OA_ASSERT_OFFSET(ChaseOrder, aim_z, 0x2a);
OA_ASSERT_OFFSET(ChaseOrder, origin_x, 0x2e);
OA_ASSERT_OFFSET(ChaseOrder, origin_z, 0x30);
OA_ASSERT_OFFSET(ChaseOrder, carried, 0x32);
OA_ASSERT_OFFSET(ChaseOrder, weapon_slot, 0x4e);
OA_ASSERT_OFFSET(ChaseOrder, approach, 0x52);
OA_ASSERT_OFFSET(ChaseOrder, leash, 0x56);
OA_ASSERT_OFFSET(ChaseOrder, marks, 0x5a);
OA_ASSERT_OFFSET(ChaseOrder, opened, 0x5e);
OA_ASSERT_OFFSET(ChaseOrder, link_pad, 0x62);
OA_ASSERT_OFFSET(ChaseOrder, parent, 0x66);
OA_ASSERT_OFFSET(ChaseOrder, tail_a, 0x6a);
OA_ASSERT_OFFSET(ChaseOrder, tail_b, 0x6e);

/// Arguments of one formation order queued while the unit is off its span.
struct FormationDraft {
    uint8_t script{};
    int32_t counter{};
    int32_t leash{};
};

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. It never skips.
///
/// The order-queue unit binds the order store, the queue, the wait, the
/// circle, the ring, the rectangle, the script byte, the bound replacement
/// and the nearby builder. The formation-span unit binds the span test. The
/// squad-slots unit binds the squad drop. Combat binds the weapon calls.
/// The map binds the two plot lookups. Features binds the cell under a point.
/// Movement binds the motion probe: the two dwords it reads are not named on
/// the motion record, and the movement owner is asked to name them.
///
/// A behavior query is the low byte of the call. The object is the behavior
/// on the weapon. Method 0x14, 0x1c or 0x20 is the slot in that behavior's
/// table. The whole register is not the result.
struct ChaseHooks {
    /// Writes the script index of `name` into `slot`, or zero when the name
    /// is absent. The object is the byte. The return is unused.
    void (*script_id_of)(uint8_t* slot, const char* name){};
    /// Stores `script` on the order and keeps flag bits 0x600 of the old word.
    void (*apply_script)(ChaseOrder& order, uint8_t script){};
    /// Fills `slot` from `draft` and returns it. The script byte is the draft's.
    ChaseOrder* (*make_order)(ChaseOrder& slot, const FormationDraft& draft){};
    /// Queues `order` at the head of `unit`.
    void (*queue_order)(KingdomsUnit& unit, ChaseOrder& order){};
    /// Drops the order's attachments. The store stays with the caller.
    void (*destroy_order)(ChaseOrder& order){};
    /// Sets the order's low flag bit and stores the tick it may run again.
    void (*sleep_order)(ChaseOrder& order, int32_t ticks){};
    /// Replaces the bound object. The stack argument is the value passed.
    void (*replace_bound)(ChaseOrder& order, int32_t value){};
    /// Attaches a circle at `point` with `radius`.
    void (*circle_goal)(ChaseOrder& order, const WorldPoint& point, int32_t radius){};
    /// Attaches a ring at `point`. `outer` was pushed after `inner`.
    void (*ring_goal)(
        ChaseOrder& order, const WorldPoint& point, int32_t outer, int32_t inner
    ){};
    /// Attaches a rectangle. `cell` is x in the low half and z in the high half.
    /// `footprint` is the width in the low half and the height in the high half.
    void (*rect_goal)(ChaseOrder& order, uint32_t cell, uint32_t footprint){};
    /// Low byte of the selected weapon slot. The object is the unit.
    uint8_t (*selected_weapon)(KingdomsUnit& unit){};
    /// Low byte of behavior method `method` on `weapon`. Methods are 0x14, 0x1c
    /// and 0x20. The object is the behavior record, not the weapon.
    uint8_t (*behavior_query)(const KingdomsWeapon& weapon, uint32_t method){};
    /// Nonzero when the weapon's damage category accepts `target`. The object
    /// is the weapon. The whole register is the result.
    int32_t (*damage_accepts)(const KingdomsWeapon& weapon, KingdomsUnit& target){};
    /// Nonzero when `unit` is outside the span. `mode` then `limit` were pushed
    /// before the unit. The whole register is the result.
    int32_t (*within_span)(KingdomsUnit& unit, int32_t mode, int32_t limit){};
    /// Takes `unit` out of its squad slot.
    void (*leave_squad)(KingdomsUnit& unit){};
    /// Weapon range for `slot`. The whole register is the result.
    int32_t (*weapon_range)(KingdomsUnit& unit, int32_t slot){};
    /// Weapon minimum range for `slot`. The whole register is the result.
    int32_t (*weapon_min_range)(KingdomsUnit& unit, int32_t slot){};
    /// Nonzero when the slot can hit `target`. Zero when the damage lookup is
    /// not positive. The whole register is the result.
    int32_t (*can_hit)(KingdomsUnit& unit, KingdomsUnit& target, int32_t slot){};
    /// Nonzero when the slot is inside its minimum range, or 1 when the slot
    /// is empty. The whole register is the result.
    int32_t (*inside_min_range)(KingdomsUnit& unit, KingdomsUnit& target, int32_t slot){};
    /// Nonzero when the slot's behavior accepts `point`. Zero when the slot
    /// has no weapon. The whole register is the result.
    int32_t (*accepts_point)(KingdomsUnit& unit, const WorldPoint& point, int32_t slot){};
    /// Aims `slot` at the ground `point`.
    void (*aim_ground)(KingdomsUnit& unit, const WorldPoint& point, int32_t slot){};
    /// Stores `target` on `slot`. Does nothing when that slot is not selected.
    void (*assign_target)(KingdomsUnit& unit, KingdomsUnit& target, int32_t slot){};
    /// Live unit named by the slot's aim, or null.
    KingdomsUnit* (*weapon_target)(KingdomsUnit& unit, int32_t slot){};
    /// Sets the busy bit. An argument of 3 covers all three slots.
    void (*set_busy)(KingdomsUnit& unit, int32_t which){};
    /// Clears the busy bit. An argument of 3 covers all three slots.
    void (*clear_busy)(KingdomsUnit& unit, int32_t which){};
    /// Nearby builder, or null. The argument is the unit.
    KingdomsUnit* (*nearby_builder)(KingdomsUnit& unit){};
    /// Links `unit` into the bind at `order.bind_head` when the unit is alive
    /// and its not-a-target bit is clear, and otherwise links null. The object
    /// is that bind, not the order. The return is unused.
    void (*rebind)(ChaseOrder& order, KingdomsUnit* unit){};
    /// Larger absolute axis plus a quarter of the smaller. Both arguments are
    /// whole cells. The whole register is the result.
    int32_t (*reach)(int32_t dx, int32_t dz){};
    /// Plot under a world point, or null when the cell is off the map.
    const map::MapPlot* (*plot_at_world)(const WorldPoint& point){};
    /// Plot at cell `x`, `z`, or null. `z` was pushed before `x`.
    const map::MapPlot* (*plot_at_cell)(int32_t x, int32_t z){};
    /// Cell and footprint of the feature under `point`. Writes `cell` (x in
    /// the low half, z in the high half) and `footprint` (the feature's width
    /// and height). A continuation steps the cell back by the plot's back
    /// bytes before the write. Returns the feature word, or 0xffff when the
    /// cell has none, and then writes nothing.
    int32_t (*feature_cell)(const WorldPoint& point, uint32_t& cell, uint32_t& footprint){};
    /// True when the unit's motion record is set and the dword at offset 4 of
    /// the record it points at is set. Movement binds this.
    bool (*movement_open)(const KingdomsUnit& unit){};
};

/// What a suppress, chase, or follow order reads besides the unit and the order.
///
/// `random_state` is the generator the caller owns. A missing state ends the
/// program and names the generator. `units_begin` is unit 0 of the array the
/// plot index walks, and `units_end` is the last unit, included. A target slot
/// of n is `units[n - 1]`. A parent slot of n is `orders[n - 1]`. `formation`
/// is the one order the caller provides for a queued formation move. A missing
/// formation order ends the program and names the store.
struct ChaseEnv {
    ChaseHooks hooks{};
    uint32_t* random_state{};
    KingdomsUnit* units{};
    uint32_t unit_count{};
    KingdomsUnit* units_begin{};
    KingdomsUnit* units_end{};
    const KingdomsUnitDef* definitions{};
    uint32_t definition_count{};
    const KingdomsWeapon* weapons{};
    uint32_t weapon_count{};
    const KingdomsFeature* features{};
    uint32_t feature_count{};
    const KingdomsGame* game{};
    ChaseOrder* orders{};
    uint32_t order_count{};
    ChaseOrder* formation{};
};

/// Closes on a target that a melee weapon should not chase, or keeps the
/// range while the weapon can still hit.
///
/// A melee behavior replaces the order with Attack_Melee. A unit off its
/// span queues Move_Ground_Formation. The leash is the whole-cell distance
/// from the unit to the order's origin, truncated toward zero.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that is suppressing
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued, 1 while the approach waits, 2
///         after a short wait, 4 when the phase changes, 5 when the target
///         is no longer valid, 7 when the order cannot run, 8 when the
///         formation is given up
int32_t sim_order_suppress(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept;

/// Chases a target, or replaces the order when the weapon is not a chase weapon.
///
/// A behavior query of zero replaces the order with Attack_Chase. A unit off
/// its span queues Move_Ground_Formation. The leash uses the same truncated
/// distance as suppress, and an equal distance gives the order up.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that is chasing
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued, 1 after the first step or a far
///         wait, 4 when the phase changes, 5 when the target is no longer
///         valid, 7 when the order cannot run, 8 when the formation is given up
int32_t sim_order_attack_chase(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept;

/// Follows a ground point, stepping toward it or aiming the weapons at it.
///
/// A unit off its span queues Move_Ground_Formation. A point on a blocking
/// feature that decays is kept. The step walks at most 100 cells.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that is following
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued or a step event is consumed, 1
///         while a phase repeats, 4 when the phase changes, 5 when the point
///         is rejected, 6 when a held leash is released, 7 when the phase is
///         unused, 8 when the unit can fly or the step limit is spent, 9
///         when the unit has no motion or the approach is not ready
int32_t sim_order_follow_ground(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept;

} // namespace oa::kingdoms::sim::orders

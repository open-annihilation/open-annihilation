// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Attack_Chase, Attack_Melee, and Suppress orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> chase_orders_not_implemented = {};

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
/// Features binds the cell under a point. Movement binds the motion probe:
/// the two dwords it reads are not named on the motion record, and the
/// movement owner is asked to name them.
///
/// A behavior query is the low byte of the call. The object is the behavior
/// on the weapon. Method 0x14, 0x1c or 0x20 is the slot in that behavior's
/// table. The whole register is not the result. A nonzero method 0x14 is a
/// melee weapon.
struct ChaseHooks {
    /// Match that owns the orders, paths, units and scripts.
    void* context{};
    /// Resolves a packed unit link. Without this call targets use one-based slots.
    KingdomsUnit* (*target_unit)(void* context, oa_ref32 link){};
    /// Writes the script index of `name` into `slot`, or zero when the name
    /// is absent. The object is the byte. The return is unused.
    void (*script_id_of)(void* context, uint8_t* slot, const char* name){};
    /// Stores `script` on the order and keeps flag bits 0x600 of the old word.
    void (*apply_script)(void* context, KingdomsOrder& order, uint8_t script){};
    /// Allocates one order of `bytes`. Null means the store had none.
    /// No disposition names this yet, so it stays a call.
    KingdomsOrder* (*allocate_order)(void* context, uint32_t bytes){};
    /// Returns one order to the store. No disposition names this yet, so it
    /// stays a call.
    void (*release_order)(void* context, KingdomsOrder* order){};
    /// Fills `slot` from `draft` and returns it. The script byte is the draft's.
    KingdomsOrder* (*make_order)(void* context, KingdomsOrder& slot, const FormationDraft& draft){};
    /// Queues `order` at the head of `unit`.
    void (*queue_order)(void* context, KingdomsUnit& unit, KingdomsOrder& order){};
    /// Drops the order's attachments. The store stays with the caller.
    void (*destroy_order)(void* context, KingdomsOrder& order){};
    /// Sets the order's low flag bit and stores the tick it may run again.
    /// The piece sleep and this order are the same 0x72 bytes under two
    /// records, so this stays a call until those records are one.
    void (*sleep_order)(void* context, KingdomsOrder& order, int32_t ticks){};
    /// Replaces the bound object. The stack argument is the value passed.
    void (*replace_bound)(void* context, KingdomsOrder& order, int32_t value){};
    /// Attaches a circle at `point` with `radius`.
    void (*circle_goal)(
        void* context, KingdomsOrder& order, const map::CellPoint& point, int32_t radius
    ){};
    /// Attaches a ring at `point`. `outer` was pushed after `inner`.
    void (*ring_goal)(
        void* context,
        KingdomsOrder& order,
        const map::CellPoint& point,
        int32_t outer,
        int32_t inner
    ){};
    /// Attaches a rectangle. `cell` is x in the low half and z in the high half.
    /// `footprint` is the width in the low half and the height in the high half.
    void (*rect_goal)(void* context, KingdomsOrder& order, uint32_t cell, uint32_t footprint){};
    /// Active spell slot. Automatic selection uses the first equipped spell,
    /// or slot zero when none is equipped.
    uint8_t (*selected_weapon)(void* context, KingdomsUnit& unit){};
    /// Low byte of behavior method `method` on `weapon`. Methods are 0x14, 0x1c
    /// and 0x20. The object is the behavior record, not the weapon.
    uint8_t (*behavior_query)(void* context, const KingdomsWeapon& weapon, uint32_t method){};
    /// Nonzero when the weapon's damage category accepts `target`. The object
    /// is the weapon. The whole register is the result.
    int32_t (*damage_accepts)(void* context, const KingdomsWeapon& weapon, KingdomsUnit& target){};
    /// Nonzero when `unit` is outside the span. `mode` then `limit` were pushed
    /// before the unit. The whole register is the result.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t limit){};
    /// Takes `unit` out of its squad slot.
    void (*leave_squad)(void* context, KingdomsUnit& unit){};
    /// Weapon range for `slot`. The whole register is the result.
    int32_t (*weapon_range)(void* context, KingdomsUnit& unit, int32_t slot){};
    /// Weapon minimum range for `slot`. The whole register is the result.
    int32_t (*weapon_min_range)(void* context, KingdomsUnit& unit, int32_t slot){};
    /// Nonzero when the slot can hit `target`. Zero when the damage lookup is
    /// not positive. The whole register is the result.
    int32_t (*can_hit)(void* context, KingdomsUnit& unit, KingdomsUnit& target, int32_t slot){};
    /// Nonzero when the slot is inside its minimum range, or 1 when the slot
    /// is empty. The whole register is the result.
    int32_t (*inside_min_range)(
        void* context, KingdomsUnit& unit, KingdomsUnit& target, int32_t slot
    ){};
    /// Nonzero when the slot's behavior accepts `point`. Zero when the slot
    /// has no weapon. The whole register is the result.
    int32_t (*accepts_point)(
        void* context, KingdomsUnit& unit, const map::CellPoint& point, int32_t slot
    ){};
    /// Aims `slot` at the ground `point`.
    void (*aim_ground)(
        void* context, KingdomsUnit& unit, const map::CellPoint& point, int32_t slot
    ){};
    /// Stores `target` on `slot`. Does nothing when that slot is not selected.
    void (*assign_target)(void* context, KingdomsUnit& unit, KingdomsUnit& target, int32_t slot){};
    /// Live unit named by the slot's aim, or null.
    KingdomsUnit* (*weapon_target)(void* context, KingdomsUnit& unit, int32_t slot){};
    /// Sets the busy bit. An argument of 3 covers all three slots.
    void (*set_busy)(void* context, KingdomsUnit& unit, int32_t which){};
    /// Clears the busy bit. An argument of 3 covers all three slots.
    void (*clear_busy)(void* context, KingdomsUnit& unit, int32_t which){};
    /// Nearby builder, or null. The argument is the unit.
    KingdomsUnit* (*nearby_builder)(void* context, KingdomsUnit& unit){};
    /// Links `unit` into the bind at `order.callback_method` when the unit is
    /// alive and its not-a-target bit is clear, and otherwise links null. The
    /// object is that bind, not the order. The return is unused.
    void (*rebind)(void* context, KingdomsOrder& order, KingdomsUnit* unit){};
    /// Cell and footprint of the feature under `point`. Writes `cell` (x in
    /// the low half, z in the high half) and `footprint` (the feature's width
    /// and height). A continuation steps the cell back by the plot's back
    /// bytes before the write. Returns the feature word, or 0xffff when the
    /// cell has none, and then writes nothing.
    int32_t (*feature_cell)(
        void* context, const map::CellPoint& point, uint32_t& cell, uint32_t& footprint
    ){};
    /// True when the unit's motion record is set and the dword at offset 4 of
    /// the record it points at is set. Movement binds this.
    bool (*movement_open)(void* context, const KingdomsUnit& unit){};
};

/// What one of these orders reads besides the unit and the order.
///
/// On the order, `count` is the weapon slot, `extra` is the approach, `limit`
/// is the leash, and `next` is the parent. `kind` is the script byte and
/// `state` is the phase. `pieces` is the wait mask. `pos_x`, `pos_y` and
/// `pos_z` are the aim. `mark_x` and `mark_z` are the origin cell.
/// `callback_method` is the bind the rebind call uses.
///
/// `random_state` is the generator the caller owns. A missing state ends the
/// program and names the generator. `units_begin` is unit 0 of the array the
/// plot index walks, and `units_end` is the last unit, included. Without target_unit a target slot
/// of n is `units[n - 1]`. A parent slot of n is `orders[n - 1]`. A queued
/// formation move asks `allocate_order` for the record. A null block ends the
/// program and names the store. `plots` is the map the two plot lookups read.
/// A missing game on that path ends the program and names the map.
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
    std::span<const map::MapPlot> plots{};
    KingdomsOrder* orders{};
    uint32_t order_count{};
    /// Slot `allocate_order` may return. The routine reads the hook, not this.
    KingdomsOrder* formation{};
};

/// Attack_Chase. Closes on a target a melee weapon should not chase, or keeps
/// the range while the weapon can still hit.
///
/// A melee behavior replaces the order with Attack_Melee. A unit off its
/// span queues Move_Ground_Formation. The leash is the whole-cell distance
/// from the unit to the order's origin, truncated toward zero.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that holds the order
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued, 1 while the approach waits, 2
///         after a short wait, 4 when the phase changes, 5 when the target
///         is no longer valid, 7 when the order cannot run, 8 when the
///         formation is given up
int32_t sim_order_suppress(
    ChaseEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t events
) noexcept;

/// Attack_Melee. Chases a target, or replaces the order when the weapon is
/// not a melee weapon.
///
/// A behavior query of zero replaces the order with Attack_Chase. A unit off
/// its span queues Move_Ground_Formation. The leash uses the same truncated
/// distance as Attack_Chase, and an equal distance gives the order up.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that holds the order
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued, 1 after the first step or a far
///         wait, 4 when the phase changes, 5 when the target is no longer
///         valid, 7 when the order cannot run, 8 when the formation is given up
int32_t sim_order_attack_chase(
    ChaseEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t events
) noexcept;

/// Suppress. Fires at a ground point or a feature.
///
/// A unit off its span queues Move_Ground_Formation. A nonzero method 0x14
/// is a melee weapon, and a point on a blocking feature that decays is kept.
/// The step walks at most 100 cells.
///
/// @param env calls, the generator, and the tables
/// @param unit unit that holds the order
/// @param order order whose phase, approach, leash, and aim are used
/// @param events events delivered this tick
/// @return 0 when a replacement is queued or a step event is consumed, 1
///         while a phase repeats, 4 when the phase changes, 5 when the point
///         is rejected, 6 when a held leash is released, 7 when the phase is
///         unused, 8 when the unit can fly or the step limit is spent, 9
///         when the unit has no motion or the approach is not ready
int32_t sim_order_follow_ground(
    ChaseEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t events
) noexcept;

} // namespace oa::kingdoms::sim::orders

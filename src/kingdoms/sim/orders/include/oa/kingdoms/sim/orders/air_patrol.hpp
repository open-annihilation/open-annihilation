// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL patrol and air-to-air orders. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> air_patrol_not_implemented = {};

using AirPatrolGoal = map::FlyingGoal;
OA_ASSERT_SIZE(AirPatrolGoal, 0x36);

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. The program has no path
/// that skips the call. A null weapon, definition or goal, where the call was
/// given a slot that must name one, also ends the program and names the call.
///
/// The order record, its stores and the routines that build, queue and drop
/// orders are the order queue's, reached through the `OrderQueueEnv` the caller
/// passes: units, orders and definitions are looked up there, scripts are found
/// by name there, and the nearby builder and the chosen order are picked there.
/// `sim-orders-21` binds the span. `sim-core` binds the flight start and the
/// heading between two points. Combat binds the weapon slot, the busy and
/// target clears, and both aim calls. The unit owner binds the pace word and the
/// held altitude: those bytes are not named on the unit record yet. The order
/// piece owner binds the sleep: it takes the order record under another name.
///
/// `selected_weapon` returns the whole register. The low byte is the slot
/// when a later call masks it. `clear_weapon_busy` is given the register
/// unmasked. `within_span` returns nonzero when the unit is outside the span.
/// `heading_between` returns the whole register; the sine uses the low 16
/// bits. `goal_at_point` and `goal_at_target` return the goal they built,
/// which may differ from the slot they were given.
struct AirPatrolHooks {
    void* context{};
    /// Whole register. The low byte is the weapon slot.
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit) = nullptr;
    /// Definition weapon at `slot`. Slots 0, 1 and 2 are the three weapons.
    const KingdomsWeapon* (*definition_weapon)(
        void* context, const KingdomsUnitDef& def, int32_t slot
    ) = nullptr;
    /// Weapon carried in the unit's slot. The low byte of the selection is `slot`.
    const KingdomsWeapon* (*carried_weapon)(void* context, const KingdomsUnit& unit, int32_t slot) =
        nullptr;
    /// Sets the order aside for `delay` ticks: sets bit 0 of its pieces word and
    /// stores the match's tick plus `delay` as its wake tick.
    void (*sleep_order)(void* context, KingdomsOrder& order, int32_t delay) = nullptr;
    /// Nonzero when `unit` is outside the span. `mode` is 1 and `span` is 5
    /// at every call made here.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t span) = nullptr;
    /// Rewrites the squad the unit is holding. The result is ignored.
    void (*rewrite_squad)(void* context, KingdomsUnit& unit) = nullptr;
    /// Starts flight. The last two numbers are 0 at every call made here.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ) = nullptr;
    /// Marks weapon `which` busy. `which` is 3 at every call made here.
    void (*set_weapon_busy)(void* context, KingdomsUnit& unit, uint32_t which) = nullptr;
    /// Clears the busy mark. `which` is the whole selection register.
    void (*clear_weapon_busy)(void* context, KingdomsUnit& unit, uint32_t which) = nullptr;
    /// Clears the weapon's target. `slot` is the low byte of the selection.
    void (*clear_weapon_target)(void* context, KingdomsUnit& unit, uint8_t slot) = nullptr;
    /// Aims the weapon at a unit. `slot` is the low byte of the selection.
    void (*aim_unit)(void* context, KingdomsUnit& unit, KingdomsUnit* target, uint32_t slot) =
        nullptr;
    /// Aims the weapon at a point. `slot` is the low byte of the selection.
    void (*aim_point)(
        void* context, KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
    ) = nullptr;
    /// Heading from `from` to `to`. The whole register is returned.
    uint32_t (*heading_between)(
        void* context, const map::CellPoint& from, const map::CellPoint& to
    ) = nullptr;
    /// Builds a goal at `point` and returns it. Null ends the program.
    AirPatrolGoal* (*goal_at_point)(
        void* context, AirPatrolGoal& goal, KingdomsOrder& order, const map::CellPoint& point
    ) = nullptr;
    /// Builds a goal on `target` and returns it. Null ends the program.
    AirPatrolGoal* (*goal_at_target)(
        void* context, AirPatrolGoal& goal, KingdomsOrder& order, KingdomsUnit& target
    ) = nullptr;
    /// Holds the goal for `hold` ticks.
    void (*hold_goal)(void* context, AirPatrolGoal& goal, int32_t hold) = nullptr;
    /// Attaches `goal` to `order`.
    void (*replace_bound)(void* context, KingdomsOrder& order, AirPatrolGoal* goal) = nullptr;
    /// Signed pace word of the unit's motion. The motion slot is nonzero.
    int16_t (*motion_pace)(void* context, const KingdomsUnit& unit) = nullptr;
    /// Altitude the unit is holding, compared with the match limit.
    int32_t (*held_altitude)(void* context, const KingdomsUnit& unit) = nullptr;
};

/// Patrol order for an armed flying unit.
///
/// Returns 0 when a formation move was queued, 1 when the order continues,
/// 2 when it is waiting on a move, 4 when a step-out was queued, 5 when it
/// is finished, 7 when it cannot run, and 8 when the squad rewrite ran or
/// the step-out script is missing.
///
/// The weapon the patrol needs has bit 0x20 set; the order leaves when it is
/// clear. An order, a goal and a script come from the stores and calls of `env`.
///
/// @quirk State 3 returns "keep going" with no flight. This can happen.
/// @quirk A full order store or goal store ends the program. A missing order
///        was then read at its kind byte, or the step continued with a null move.
/// @quirk A stage byte from 128 through 255 is negative and takes the low stage.
/// @quirk The cruise hold of a negative quotient under the square root is the
///        attack run length plus one: the root is not a number and its low word is 0.
///
/// @param unit unit carrying out the order.
/// @param definition definition of `unit`.
/// @param order order being carried out.
/// @param events event word. The low byte is tested first; bits 8 to 10 are
///        tested again on the altitude step.
/// @param random_state generator state. The caller owns it.
/// @param env match, order and goal stores, units and queue calls; its game
///        record supplies the gravity.
/// @param hooks calls into units that are not declared yet.
/// @return the order result above.
int32_t sim_order_vtol_patrol(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) noexcept;

/// Air-to-air order for an armed flying unit that is not a hover attacker.
///
/// Returns the same codes as the patrol order. A stage below 5 waits and
/// returns 4. The altitude-limit step returns 2.
///
/// The weapon the order needs has bit 0x20 clear, and the target must not
/// fly; the order leaves otherwise.
///
/// @quirk A full order store or goal store ends the program.
/// @quirk A stage byte from 128 through 255 is negative and takes the low stage.
///
/// @param unit unit carrying out the order.
/// @param definition definition of `unit`.
/// @param order order being carried out.
/// @param events event word. The low byte is tested first; bits 8 to 10 are
///        tested again on the altitude step.
/// @param random_state generator state. The caller owns it.
/// @param env match, order and goal stores, units and queue calls; its game
///        record supplies the altitude limit and the screen divisors.
/// @param hooks calls into units that are not declared yet.
/// @return the order result above.
int32_t sim_order_air_to_air(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirPatrolHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders

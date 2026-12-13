// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL patrol and air-to-air orders. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> air_patrol_not_implemented = {};

/// One world position, three 16.16 coordinates.
struct AirPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// One queued patrol or air-to-air order. 0x72 bytes, the size the order store hands out.
///
/// References to other records are 32-bit slots. The caller resolves a slot
/// before a routine follows it. The six span words are stored as the order
/// was built; both orders here leave them zero.
#pragma pack(push, 1)

struct AirOrder {
    uint32_t method{};
    uint8_t kind{};
    uint8_t state{};
    uint32_t pieces{};
    int32_t wake_tick{};
    uint32_t bound{};
    uint8_t gap_after_bound[4]{};
    uint32_t target{};
    uint8_t gap_after_target[4]{};
    uint32_t self{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int16_t mark_x{};
    int16_t mark_z{};
    uint32_t carried_pair{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    uint32_t marks{};
    uint32_t opened_tick{};
    uint32_t link_pad{};
    uint32_t next{};
    uint32_t tail_a{};
    uint32_t tail_b{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(AirOrder, 0x72);
OA_ASSERT_OFFSET(AirOrder, method, 0x0);
OA_ASSERT_OFFSET(AirOrder, kind, 0x4);
OA_ASSERT_OFFSET(AirOrder, state, 0x5);
OA_ASSERT_OFFSET(AirOrder, pieces, 0x6);
OA_ASSERT_OFFSET(AirOrder, wake_tick, 0x0a);
OA_ASSERT_OFFSET(AirOrder, bound, 0x0e);
OA_ASSERT_OFFSET(AirOrder, gap_after_bound, 0x12);
OA_ASSERT_OFFSET(AirOrder, target, 0x16);
OA_ASSERT_OFFSET(AirOrder, gap_after_target, 0x1a);
OA_ASSERT_OFFSET(AirOrder, self, 0x1e);
OA_ASSERT_OFFSET(AirOrder, pos_x, 0x22);
OA_ASSERT_OFFSET(AirOrder, pos_y, 0x26);
OA_ASSERT_OFFSET(AirOrder, pos_z, 0x2a);
OA_ASSERT_OFFSET(AirOrder, mark_x, 0x2e);
OA_ASSERT_OFFSET(AirOrder, mark_z, 0x30);
OA_ASSERT_OFFSET(AirOrder, carried_pair, 0x32);
OA_ASSERT_OFFSET(AirOrder, span_a, 0x36);
OA_ASSERT_OFFSET(AirOrder, span_b, 0x3a);
OA_ASSERT_OFFSET(AirOrder, span_c, 0x3e);
OA_ASSERT_OFFSET(AirOrder, span_d, 0x42);
OA_ASSERT_OFFSET(AirOrder, span_e, 0x46);
OA_ASSERT_OFFSET(AirOrder, span_f, 0x4a);
OA_ASSERT_OFFSET(AirOrder, count, 0x4e);
OA_ASSERT_OFFSET(AirOrder, extra, 0x52);
OA_ASSERT_OFFSET(AirOrder, limit, 0x56);
OA_ASSERT_OFFSET(AirOrder, marks, 0x5a);
OA_ASSERT_OFFSET(AirOrder, opened_tick, 0x5e);
OA_ASSERT_OFFSET(AirOrder, link_pad, 0x62);
OA_ASSERT_OFFSET(AirOrder, next, 0x66);
OA_ASSERT_OFFSET(AirOrder, tail_a, 0x6a);
OA_ASSERT_OFFSET(AirOrder, tail_b, 0x6e);

/// One flying goal. Movement keeps the bytes. This order only passes the record on.
struct AirPatrolGoal {
    uint8_t bytes[0x36]{};
};

OA_ASSERT_SIZE(AirPatrolGoal, 0x36);

/// One order slot. The caller owns the array. A full store ends the program.
///
/// The allocator had no cap. The caller chooses the capacity for the match.
/// This step does not invent a global cap.
struct AirOrderSlot {
    uint8_t live{};
    AirOrder order{};
};

/// Orders that outlive the step. `slots` is null only when `capacity` is zero.
struct AirOrderStore {
    AirOrderSlot* slots{};
    int32_t capacity{};
};

/// One goal slot. The caller owns the array. A full store ends the program.
struct AirGoalSlot {
    uint8_t live{};
    AirPatrolGoal goal{};
};

/// Goals that outlive the step. The caller chooses the capacity.
struct AirGoalStore {
    AirGoalSlot* slots{};
    int32_t capacity{};
};

/// Arguments of one new order, in the order the constructor stores them.
struct AirDraft {
    /// Low eight bits of the looked-up script. Zero means the name was absent.
    uint8_t kind{};
    /// Unit stored with the order, or null.
    KingdomsUnit* subject{};
    /// Goal. Null stores a zero goal.
    const AirPoint* position{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    AirPoint span_a{};
    AirPoint span_b{};
};

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. The program has no path
/// that skips the call. A null unit, weapon, definition, linked order, or
/// goal, where the call was given a slot that must name one, also ends the
/// program and names the call.
///
/// `sim-orders-15` binds the script id, the order build, the queue, the wait,
/// the builder pick and the chosen-order queue. `sim-orders-21` binds the
/// span. `sim-core` binds the flight start and the heading between two
/// points. Combat binds the weapon slot, the busy and target clears, and both
/// aim calls. The unit owner binds the pace word, the stage byte and the held
/// altitude: those bytes are not named on the unit record yet.
///
/// `selected_weapon` returns the whole register. The low byte is the slot
/// when a later call masks it. `clear_weapon_busy` is given the register
/// unmasked. `within_span` returns nonzero when the unit is outside the span.
/// `script_id_of` returns the low byte. The constructor writes that byte into
/// `kind`, and the caller then reads `kind`, not the byte it passed in.
/// `heading_between` returns the whole register; the sine uses the low 16
/// bits. `goal_at_point` and `goal_at_target` return the goal they built,
/// which may differ from the slot they were given.
struct AirPatrolHooks {
    /// Whole register. The low byte is the weapon slot.
    uint32_t (*selected_weapon)(KingdomsUnit& unit) = nullptr;
    /// Definition weapon at `slot`. Slots 0, 1 and 2 are the three weapons.
    const KingdomsWeapon* (*definition_weapon)(const KingdomsUnitDef& def, uint8_t slot) = nullptr;
    /// Weapon carried in the unit's slot. The low byte of the selection is `slot`.
    const KingdomsWeapon* (*carried_weapon)(const KingdomsUnit& unit, uint8_t slot) = nullptr;
    /// Unit for a 32-bit slot, or null when the slot is empty. A nonzero slot
    /// that resolves to null ends the program.
    KingdomsUnit* (*unit_from_ref)(uint32_t ref) = nullptr;
    /// Definition of a unit, or null.
    const KingdomsUnitDef* (*definition_of)(const KingdomsUnit& unit) = nullptr;
    /// Linked order for a 32-bit slot, or null.
    AirOrder* (*order_from_ref)(uint32_t ref) = nullptr;
    /// Script id of `name`, or zero when the name is absent.
    uint8_t (*script_id_of)(const char* name) = nullptr;
    /// Fills `order` from `draft`. Writes `draft.kind` into the order's kind byte.
    void (*construct_order)(AirOrder& order, const AirDraft& draft) = nullptr;
    /// Drops `order`. The caller then releases its store slot.
    void (*destroy_order)(AirOrder& order) = nullptr;
    /// Queues `order` at the head of `unit`.
    void (*queue_at_head)(KingdomsUnit& unit, AirOrder& order) = nullptr;
    /// Queues `order` in front of `unit`. The result is ignored.
    void (*queue_front)(KingdomsUnit& unit, AirOrder& order) = nullptr;
    /// Sets the order aside for `delay` ticks.
    void (*sleep_order)(AirOrder& order, int32_t delay) = nullptr;
    /// Nonzero when `unit` is outside the span. `mode` is 1 and `span` is 5
    /// at every call made here.
    int32_t (*within_span)(KingdomsUnit& unit, int32_t mode, int32_t span) = nullptr;
    /// Rewrites the squad the unit is holding. The result is ignored.
    void (*rewrite_squad)(KingdomsUnit& unit) = nullptr;
    /// Starts flight. The last two numbers are 0 at every call made here.
    void (*begin_flight)(KingdomsUnit& unit, AirOrder& order, int32_t third, int32_t fourth) =
        nullptr;
    /// Marks weapon `which` busy. `which` is 3 at every call made here.
    void (*set_weapon_busy)(KingdomsUnit& unit, int32_t which) = nullptr;
    /// Clears the busy mark. `which` is the whole selection register.
    void (*clear_weapon_busy)(KingdomsUnit& unit, uint32_t which) = nullptr;
    /// Clears the weapon's target. `slot` is the low byte of the selection.
    void (*clear_weapon_target)(KingdomsUnit& unit, uint8_t slot) = nullptr;
    /// Aims the weapon at a unit. `slot` is the low byte of the selection.
    void (*aim_unit)(KingdomsUnit& unit, KingdomsUnit& target, uint8_t slot) = nullptr;
    /// Aims the weapon at a point. `slot` is the low byte of the selection.
    void (*aim_point)(KingdomsUnit& unit, const AirPoint& point, uint8_t slot) = nullptr;
    /// Heading from `from` to `to`. The whole register is returned.
    uint32_t (*heading_between)(const AirPoint& from, const AirPoint& to) = nullptr;
    /// Builds a goal at `point` and returns it. Null ends the program.
    AirPatrolGoal* (*goal_at_point)(AirPatrolGoal& goal, AirOrder& order, const AirPoint& point) =
        nullptr;
    /// Builds a goal on `target` and returns it. Null ends the program.
    AirPatrolGoal* (*goal_at_target)(AirPatrolGoal& goal, AirOrder& order, KingdomsUnit& target) =
        nullptr;
    /// Holds the goal for `hold` ticks.
    void (*hold_goal)(AirPatrolGoal& goal, int32_t hold) = nullptr;
    /// Attaches `goal` to `order`.
    void (*replace_bound)(AirOrder& order, AirPatrolGoal& goal) = nullptr;
    /// Builder near the unit, or null.
    KingdomsUnit* (*pick_builder)(KingdomsUnit& unit) = nullptr;
    /// Queues the chosen order. Nonzero means it was queued.
    /// The six values are the unit, the builder, then 0, 0, 1, 0.
    int32_t (*queue_chosen)(
        KingdomsUnit& unit,
        KingdomsUnit& picked,
        int32_t third,
        int32_t fourth,
        int32_t fifth,
        int32_t sixth
    ) = nullptr;
    /// Signed pace word of the unit's motion. The motion slot is nonzero.
    int16_t (*motion_pace)(const KingdomsUnit& unit) = nullptr;
    /// Signed stage byte. A value from 128 through 255 is negative.
    int8_t (*stage_byte)(const KingdomsUnit& unit) = nullptr;
    /// Altitude the unit is holding, compared with the match limit.
    int32_t (*held_altitude)(const KingdomsUnit& unit) = nullptr;
};

/// Patrol order for an armed flying unit.
///
/// Returns 0 when a formation move was queued, 1 when the order continues,
/// 2 when it is waiting on a move, 4 when a step-out was queued, 5 when it
/// is finished, 7 when it cannot run, and 8 when the squad rewrite ran or
/// the step-out script is missing.
///
/// The caller passes the definition, the match, the generator state the tick
/// owns, and the two stores. Records are slots, so a target is resolved
/// through the hooks.
///
/// @quirk State 3 returns "keep going" with no flight. This can happen.
/// @quirk A full order store or goal store ends the program. A missing order
///        was then read at its kind byte, or the step continued with a null move.
/// @quirk A stage byte from 128 through 255 is negative and takes the low stage.
///
/// @param unit unit carrying out the order.
/// @param definition definition of `unit`.
/// @param order order being carried out.
/// @param events event word. The low byte is tested first; bits 8 to 10 are
///        tested again on the altitude step.
/// @param game match. The cruise step reads gravity.
/// @param random_state generator state. The caller owns it.
/// @param orders store for orders this step builds.
/// @param goals store for goals this step builds.
/// @param hooks calls into units that are not declared yet.
/// @return the order result above.
int32_t sim_order_vtol_patrol(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    uint32_t events,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks
) noexcept;

/// Air-to-air order for an armed flying unit that is not a hover attacker.
///
/// Returns the same codes as the patrol order. A stage below 5 waits and
/// returns 4. The altitude-limit step returns 2.
///
/// @quirk A full order store or goal store ends the program.
/// @quirk A stage byte from 128 through 255 is negative and takes the low stage.
///
/// @param unit unit carrying out the order.
/// @param definition definition of `unit`.
/// @param order order being carried out.
/// @param events event word. The low byte is tested first; bits 8 to 10 are
///        tested again on the altitude step.
/// @param game match. The last step reads the altitude limit and the screen
///        divisors.
/// @param random_state generator state. The caller owns it.
/// @param orders store for orders this step builds.
/// @param goals store for goals this step builds.
/// @param hooks calls into units that are not declared yet.
/// @return the order result above.
int32_t sim_order_air_to_air(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    AirOrder& order,
    uint32_t events,
    KingdomsGame& game,
    uint32_t& random_state,
    AirOrderStore& orders,
    AirGoalStore& goals,
    const AirPatrolHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders

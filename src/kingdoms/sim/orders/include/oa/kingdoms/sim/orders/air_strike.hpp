// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.
#pragma once

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {

/// One world point, three 16.16 coordinates.
using StrikePoint = oa::kingdoms::sim::map::CellPoint;

/// Motion words an attack run reads. `surge` is scaled by 0x20000 and shifted
/// down 16. `surface` bit 0x800 selects the road multiplier and bit 0x1000 the
/// water multiplier. `pace` is the third point of the attack move.
struct AirMotion {
    int32_t surge{};
    uint16_t surface{};
    alignas(int32_t) StrikePoint pace{};
};

/// Calls the air strike and air-to-ground orders make into the rest of the match.
///
/// An unset call ends the program and names the call.
///
/// New orders come from the order store and new goals from the goal store of the queue's
/// `OrderQueueEnv`. That environment also builds, queues and releases the orders and finds
/// a script by name. The caller passes the generator state beside these calls.
///
/// - `pick_nearby`: a builder near the unit, drawn at random, or null.
/// - `queue_chosen`: queues an order against `other` and returns nonzero when it did. The
///   arguments here are `engage` 0, no position, `counted` 1 and `force` 0.
/// - `sleep_order`: puts the order to sleep for that many ticks.
/// - `replace_bound`: replaces the order's goal. `goal` is one past the goal's slot in the
///   store. Zero detaches the goal.
/// - `beyond_span`: nonzero when the unit is outside its formation's span. `mode` is 1 and
///   `span` is 5 here.
/// - `rewrite_squad`: takes the unit out of the listed members of its squad.
/// - `begin_flight`: starts flight. `third` is not read. A nonzero `fourth` skips the
///   BeginFlight script. Both are zero here.
/// - `selected_weapon`: the selected slot in the low byte. The upper bytes can hold other
///   data.
/// - `set_busy` and `clear_busy`: mark a weapon slot busy or ready. Only the low byte of
///   `which` counts, and 3 is all three slots.
/// - `store_aim`: aims the slot at a unit.
/// - `write_aim`: writes the point the slot aims at, leading a moving target. Without a
///   target the point is unchanged. The point is the order's position, which the next
///   heading and distance use.
/// - `aim_ground`: aims the slot at a point. Whole units of x and z are kept.
/// - `make_move_at`: builds a goal at a point.
/// - `make_move_bound`: builds a goal that stays with `subject`, or at the point when
///   `subject` is null.
/// - `make_attack_move`: builds a sliding goal that starts at `point` and moves by `pace`
///   each tick.
/// - `move_radius`, `move_heading` and `move_height`: set the goal's arrival radius,
///   heading and height above the ground.
/// - `move_face`: sets the heading of a sliding goal.
/// - `unit_from_ref`, `order_from_ref`, `definition_of` and `weapon_from_ref`: the record a
///   reference names. Zero is absent. A nonzero reference that names nothing ends the
///   program.
/// - `cruise_level`: the altitude the unit is holding, compared with the match's altitude
///   limit.
/// - `motion_of`: the unit's speed, surface flags and velocity. An attack run of a unit
///   without motion ends the program.
struct AirHooks {
    void* context{};
    KingdomsUnit* (*pick_nearby)(void* context, KingdomsUnit& unit){};
    int32_t (*queue_chosen)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit& other,
        int32_t engage,
        const int32_t* position,
        int32_t counted,
        int32_t force
    ){};
    void (*sleep_order)(void* context, KingdomsOrder& order, int32_t ticks){};
    void (*replace_bound)(void* context, KingdomsOrder& order, uint32_t goal){};
    int32_t (*beyond_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t span){};
    void (*rewrite_squad)(void* context, KingdomsUnit& unit){};
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ){};
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit){};
    void (*set_busy)(void* context, KingdomsUnit& unit, uint32_t which){};
    void (*clear_busy)(void* context, KingdomsUnit& unit, uint32_t which){};
    void (*store_aim)(void* context, KingdomsUnit& unit, KingdomsUnit* subject, uint32_t slot){};
    void (*write_aim)(void* context, KingdomsUnit& unit, StrikePoint& point, uint32_t slot){};
    void (*aim_ground)(
        void* context, KingdomsUnit& unit, const StrikePoint& point, uint32_t slot
    ){};
    void (*make_move_at)(
        void* context, uint8_t* goal, KingdomsOrder& order, const StrikePoint& point
    ){};
    void (*make_move_bound)(
        void* context,
        uint8_t* goal,
        KingdomsOrder& order,
        KingdomsUnit* subject,
        const StrikePoint& point
    ){};
    void (*make_attack_move)(
        void* context,
        uint8_t* goal,
        KingdomsOrder& order,
        const StrikePoint& point,
        const StrikePoint& pace
    ){};
    void (*move_radius)(void* context, uint8_t* goal, int32_t word){};
    void (*move_heading)(void* context, uint8_t* goal, int32_t word){};
    void (*move_height)(void* context, uint8_t* goal, int32_t word){};
    void (*move_face)(void* context, uint8_t* goal, int32_t word){};
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref){};
    KingdomsOrder* (*order_from_ref)(void* context, uint32_t ref){};
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};
    const KingdomsWeapon* (*weapon_from_ref)(void* context, uint32_t ref){};
    int32_t (*cruise_level)(void* context, const KingdomsUnit& unit){};
    AirMotion (*motion_of)(void* context, const KingdomsUnit& unit){};
};

/// Runs one step of an armed unit's air strike.
///
/// Returns 7 when the unit cannot strike, 5 when the order is finished or
/// replaced, 2 when a move was issued, 0 when the order yielded, 8 when the
/// unit is beyond its span while the formation mark is already set and the
/// draw below 2 is 0, or when the step-out or evade script is missing, and 1
/// while the strike continues. The formation script missing returns 7.
///
/// The seek orders are appended to the unit's queue. The formation, step-out
/// and evade orders go to the head of it.
///
/// @param unit the unit carrying the order out
/// @param order the order being carried out
/// @param flags low byte bits 0x28 and 0x40 change the step; the rest is kept
///     for the caller
/// @param random_state caller-owned generator state
/// @param env the order queue's match, order store and goal store; this call
///     takes at most one order and one goal from them, and a full store ends
///     the program naming "order" or "goal"
/// @param hooks calls into the rest of the match
/// @return the status above
int32_t sim_order_air_strike(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
);

/// Runs one step of an armed hover unit's air-to-ground order.
///
/// The status values match the air strike, and 4 means the hover step changed
/// phase and will be visited again. The pause is tested before the limit.
/// Each new order is queued where the air strike queues it.
///
/// @param unit the unit carrying the order out
/// @param order the order being carried out
/// @param flags low byte bits 0x28 and 0x40, and bits 0xe00000, change the step
/// @param random_state caller-owned generator state
/// @param env the order queue's match, order store and goal store; this call
///     takes at most one order and one goal from them
/// @param hooks calls into the rest of the match
/// @return the status above
int32_t sim_order_air_to_ground(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
);

/// Returns 1 when `second`'s shifted heading agrees with the direction from
/// `first` to `second`.
///
/// The offset is shifted up 16 bits, biased by 7 when that value is negative,
/// shifted down 3, and added in 16 bits to `second`'s heading. Both headings
/// become negated sine and cosine at magnitude 0x140000. The high halves of
/// those four values are multiplied in 16 bits and added in 16 bits. The
/// result is 1 when that sum is not negative.
///
/// @param first the unit the direction is measured from
/// @param second the unit the direction is measured toward, whose heading is shifted
/// @param offset signed shift, in the same units as a heading divided by 8192
/// @return 1 when the shifted heading is not facing away, otherwise 0
int32_t
sim_vtol_bearing_ahead(const KingdomsUnit& first, const KingdomsUnit& second, int32_t offset);

} // namespace oa::kingdoms::sim::orders

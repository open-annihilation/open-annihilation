// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.
#pragma once

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Air strike and air-to-ground. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> air_strike_not_implemented{};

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

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. It does not skip.
///
/// New orders come from the order store and new goals from the goal store of
/// the queue's `OrderQueueEnv`; the order queue's own routines build, queue and
/// release the orders, and the script kind for a name comes from the queue's
/// `kind_for_name`. The generator state is not a field here; the caller passes
/// it beside these calls.
///
/// Who binds each call:
/// - `pick_nearby`: the order-queue unit, with `order_pick_nearby_builder` on
///   the queue's environment. It is a call here because it reads the seats'
///   pictures and the gather buffer of that environment and draws from its
///   generator. Returns the unit picked, or null.
/// - `queue_chosen`: the order-queue unit, with `sim_queue_chosen_order` on the
///   same environment, for the same reason. It returns nonzero when it queued
///   an order against `other`. The arguments here are `engage` 0, no position,
///   `counted` 1 and `force` 0.
/// - `sleep_order`: the order-queue unit. Puts the order to sleep for that many
///   ticks.
/// - `replace_bound`: the order-queue unit. Replaces the order's goal with the
///   goal token, which is the goal store's grant plus one. A zero token
///   detaches the goal.
/// - `beyond_span`: the formation-span unit. Nonzero means the unit is
///   farther than its span. The second argument is the test's mode, 1, and the
///   last is the span, 5.
/// - `rewrite_squad`: the squad-slot unit. One argument, the unit.
/// - `begin_flight`: movement. The last two integers are zero.
/// - `selected_weapon`, `set_busy`, `clear_busy`, `store_aim`, `write_aim`,
///   and `aim_ground`: combat. `selected_weapon` returns the whole register.
///   Callers mask the low byte where the slot is used as an index, and pass
///   the whole register to `clear_busy`. `set_busy` is called with 3.
///   `store_aim` and `write_aim` and `aim_ground` take the masked slot.
///   `write_aim` updates the order position for the next heading and distance calculations.
///   `aim_ground` stores the point's x and z high halves. A z high half of
///   0x8000 is stored as 0x8001.
/// - `make_move_at`, `make_move_bound`, `make_attack_move`, `move_radius`,
///   `move_heading`, `move_height`, and `move_face`: movement. They write the
///   goal's bytes. `make_move_at` and `make_move_bound` fill 0x36 bytes and
///   `make_attack_move` fills 0x2c. The radius, heading, height, and face
///   calls store one word on the goal.
/// - `unit_from_ref`, `order_from_ref`, `definition_of`, and `weapon_from_ref`:
///   the owners of those records. Zero is absent. A nonzero reference that
///   does not resolve ends the program.
/// - `cruise_level`: the unit-record owner. It is the whole unnamed word at
///   the sight block. This unit compares it with the game's altitude limit
///   and does not read the block itself.
/// - `motion_of`: the movement record's owner. A unit with no motion ends the
///   program when an attack run reads it.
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
/// @param hooks calls into units that are not declared yet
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
/// @param hooks calls into units that are not declared yet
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

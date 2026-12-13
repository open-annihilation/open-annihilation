// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.
#pragma once

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"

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

/// Move built for one step. Cruise, formation, and hover moves are 0x36 bytes.
/// The attack run's move is 0x2c bytes and uses the same slot.
struct AirMove {
    uint8_t bytes[0x36]{};
};

/// Orders and moves the caller owns.
///
/// One call takes at most one order and one move. A full list ends the program
/// and names the list. The order list is "air orders". The move list is
/// "air moves". Giving a slot back after a missing script returns that one
/// order to the list; the call took it and then released it.
struct AirStore {
    KingdomsOrder* orders{};
    uint32_t order_capacity{};
    uint32_t order_count{};
    AirMove* moves{};
    uint32_t move_capacity{};
    uint32_t move_count{};
};

/// Motion words an attack run reads. `surge` is scaled by 0x20000 and shifted
/// down 16. `surface` bit 0x800 selects the road multiplier and bit 0x1000 the
/// water multiplier. `pace` is the third point of the attack move.
struct AirMotion {
    int32_t surge{};
    uint16_t surface{};
    StrikePoint pace{};
};

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. It does not skip.
/// The generator state is not a field here; the caller passes it beside these
/// calls.
///
/// Who binds each call:
/// - `script_id_of`, `construct_order`, `destroy_order`, `queue_order`,
///   `queue_front`, `sleep_order`, `replace_bound`, `pick_nearby`, and
///   `queue_chosen`: the order-queue unit. `script_id_of` returns the script
///   byte, or zero when the name is absent. Zero is a real result: the order
///   is destroyed and the strike takes the failure return. `construct_order`
///   stores the draft, including the script byte. `queue_front` inserts at the
///   head; `queue_order` inserts at the tail. `replace_bound` accepts a null
///   move and then clears the previous bound. `queue_chosen` returns nonzero
///   when it queued a replacement. Its last four integers are 0, 0, 1, 0.
/// - `within_span`: the formation-span unit. Nonzero means the unit is inside
///   the span. The middle argument is 1 and the last is 5.
/// - `rewrite_squad`: the squad-slot unit. One argument, the unit.
/// - `begin_flight`: movement. The last two integers are zero.
/// - `selected_weapon`, `set_busy`, `clear_busy`, `store_aim`, `write_aim`,
///   and `aim_ground`: combat. `selected_weapon` returns the whole register.
///   Callers mask the low byte where the slot is used as an index, and pass
///   the whole register to `clear_busy`. `set_busy` is called with 3.
///   `store_aim` and `write_aim` and `aim_ground` take the masked slot.
///   `aim_ground` stores the point's x and z high halves. A z high half of
///   0x8000 is stored as 0x8001.
/// - `make_move_at`, `make_move_bound`, `make_attack_move`, `move_radius`,
///   `move_heading`, `move_height`, and `move_face`: movement.
///   `make_move_at` and `make_move_bound` fill a 0x36-byte move.
///   `make_attack_move` fills a 0x2c-byte move. The radius, heading, height,
///   and face calls store one word on the move.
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
    uint8_t (*script_id_of)(void* context, const char* name){};
    void (*construct_order)(void* context, KingdomsOrder& order, const OrderSpec& spec){};
    void (*destroy_order)(void* context, KingdomsOrder& order){};
    void (*queue_order)(void* context, KingdomsUnit& unit, KingdomsOrder& order){};
    void (*queue_front)(void* context, KingdomsUnit& unit, KingdomsOrder& order){};
    void (*sleep_order)(void* context, KingdomsOrder& order, int32_t ticks){};
    void (*replace_bound)(void* context, KingdomsOrder& order, AirMove* move){};
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t one, int32_t span){};
    void (*rewrite_squad)(void* context, KingdomsUnit& unit){};
    KingdomsUnit* (*pick_nearby)(void* context, KingdomsUnit& unit){};
    int32_t (*queue_chosen)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        int32_t third,
        int32_t fourth,
        int32_t fifth,
        int32_t sixth
    ){};
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ){};
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit){};
    void (*set_busy)(void* context, KingdomsUnit& unit, uint32_t which){};
    void (*clear_busy)(void* context, KingdomsUnit& unit, uint32_t which){};
    void (*store_aim)(void* context, KingdomsUnit& unit, KingdomsUnit* subject, uint32_t slot){};
    void (*write_aim)(void* context, KingdomsUnit& unit, const StrikePoint& point, uint32_t slot){};
    void (*aim_ground)(
        void* context, KingdomsUnit& unit, const StrikePoint& point, uint32_t slot
    ){};
    void (*make_move_at)(
        void* context, AirMove& move, KingdomsOrder& order, const StrikePoint& point
    ){};
    void (*make_move_bound)(
        void* context,
        AirMove& move,
        KingdomsOrder& order,
        KingdomsUnit* subject,
        const StrikePoint& point
    ){};
    void (*make_attack_move)(
        void* context,
        AirMove& move,
        KingdomsOrder& order,
        const StrikePoint& point,
        const StrikePoint& pace
    ){};
    void (*move_radius)(void* context, AirMove& move, int32_t word){};
    void (*move_heading)(void* context, AirMove& move, int32_t word){};
    void (*move_height)(void* context, AirMove& move, int32_t word){};
    void (*move_face)(void* context, AirMove& move, int32_t word){};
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
/// unit left the span or the step-out script is missing, and 1 while the
/// strike continues.
///
/// @param unit the unit carrying the order out
/// @param order the order being carried out
/// @param flags low byte bits 0x28 and 0x40 change the step; the rest is kept
///     for the caller
/// @param game screen edges and the altitude limit
/// @param random_state caller-owned generator state
/// @param store orders and moves this call may take
/// @param hooks calls into units that are not declared yet
/// @return the status above
int32_t sim_order_air_strike(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    KingdomsGame& game,
    uint32_t& random_state,
    AirStore& store,
    const AirHooks& hooks
);

/// Runs one step of an armed hover unit's air-to-ground order.
///
/// The status values match the air strike, and 4 means the hover step changed
/// phase and will be visited again.
///
/// @param unit the unit carrying the order out
/// @param order the order being carried out
/// @param flags low byte bits 0x28 and 0x40, and bits 0xe00000, change the step
/// @param game screen edges and the altitude limit
/// @param random_state caller-owned generator state
/// @param store orders and moves this call may take
/// @param hooks calls into units that are not declared yet
/// @return the status above
int32_t sim_order_air_to_ground(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    KingdomsGame& game,
    uint32_t& random_state,
    AirStore& store,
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

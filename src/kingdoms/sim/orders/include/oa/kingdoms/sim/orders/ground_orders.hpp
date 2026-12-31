// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standing, cloak, park, and ground move orders.
#pragma once

#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::orders {

/// Arguments of a new order. `position` is three world coordinates, or null
/// when the order has no point. The span words are the six values stored
/// after the position; this unit passes zero for each of them.
struct OrderSpec {
    uint8_t kind{};
    KingdomsUnit* target{};
    const int32_t* position{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
};

/// An order issued for a copied move or a park visit.
///
/// `number` is 1. `other` and `point` are null when that argument is absent.
/// A copied move then passes 0 and the remembered -1. A park visit passes the
/// scaled span and 1.
struct IssuedOrder {
    uint8_t kind{};
    int32_t number{};
    KingdomsUnit* unit{};
    KingdomsUnit* other{};
    const int32_t* point{};
    int32_t first{};
    int32_t second{};
};

/// A category bit table. `words` is indexed by the type's high bits.
struct CategoryTable {
    const uint32_t* words{};
    uint32_t count{};
};

/// Tests the bit of a unit type in a resolved category table.
/// An absent table or a type beyond its last word ends the program.
[[nodiscard]] bool category_contains(CategoryTable table, uint16_t type) noexcept;

/// Category table reference for one of the three weapon slots.
[[nodiscard]] uint32_t bad_target_table(const KingdomsUnitDef& definition, uint32_t slot) noexcept;

/// Which area walk to run. `park` is the walk a parked builder uses.
enum class AreaKind : uint32_t { park = 1 };

struct NearbyUnitList;
struct SeatPicture;

/// Calls the ground orders make into the rest of the match. An unset call ends
/// the program and names the call. The caller passes the random state beside
/// these calls.
struct GroundOrderHooks {
    void* context{};
    uint8_t (*named_kind)(void* context, const char* name){};
    void (*construct_order)(void* context, KingdomsOrder& order, const OrderSpec& spec){};
    void (*destroy_order)(void* context, KingdomsOrder& order){};
    void (*queue_order)(void* context, KingdomsUnit& unit, KingdomsOrder& order){};
    void (*issue_order)(void* context, const IssuedOrder& call){};
    void (*sleep_order)(void* context, KingdomsOrder& order, int32_t ticks){};
    void (*aim_order)(
        void* context, KingdomsOrder& order, const int32_t* position, int32_t bound
    ){};
    void (*replace_bound)(void* context, KingdomsOrder& order, int32_t value){};
    void (*apply_kind)(void* context, KingdomsOrder& order, uint8_t kind){};
    void (*prepare_park)(void* context, KingdomsUnit& unit, KingdomsOrder& order){};
    KingdomsUnit* (*find_subject)(void* context, KingdomsUnit& unit){};
    /// Finds the nearest feature the unit can clear at most `radius` from it on each axis, and
    /// writes where it stands. Zero when there is none. Asked for only when a patrol clears
    /// features (orders.con-patrol-guard-options).
    int32_t (*find_feature)(void* context, KingdomsUnit& unit, int32_t radius, int32_t* position){};
    /// The mana pool of a seat. Asked for only under the patrol hacks.
    const KingdomsPlayerPool* (*pool_of)(void* context, const KingdomsPlayer& seat){};
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t limit){};
    const int32_t* (*span_point)(
        void* context, int32_t* out, KingdomsUnit& unit, int32_t flag, int32_t mode
    ){};
    uint8_t (*choose_script)(
        void* context,
        uint32_t code,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        const int32_t* position,
        uint32_t last
    ){};
    void (*start_script)(void* context, uint32_t script_ref, const char* name){};
    void (*send_activity)(void* context, KingdomsUnit& unit, uint8_t bits, uint32_t mode){};
    void (*clear_weapon_target)(void* context, KingdomsUnit& unit, uint32_t slot){};
    void (*clear_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};
    void (*set_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};
    void (*rewrite_fire_order)(void* context, KingdomsUnit& unit, int32_t mode){};
    void (*weapon_hit)(
        void* context,
        KingdomsUnit& attacker,
        KingdomsUnit& victim,
        int32_t damage,
        int32_t kind,
        int32_t direction
    ){};
    uint8_t (*piece_query)(void* context, KingdomsUnit& unit){};
    void (*engage)(void* context, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot){};
    int32_t (*reach_slot)(void* context, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot){};
    int32_t (*reach_other)(
        void* context, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot
    ){};
    uint8_t (*weapon_method)(void* context, uint32_t weapon_ref, uint32_t method){};
    int32_t (*weapon_reach_addend)(void* context, uint32_t weapon_ref){};
    uint32_t (*weapon_limit_bits)(void* context, uint32_t weapon_ref){};
    int32_t (*weapon_accepts)(void* context, uint32_t weapon_ref, KingdomsUnit& target){};
    CategoryTable (*category_table)(void* context, uint32_t stored){};
    void (*scale_build)(void* context, KingdomsUnit& unit, int32_t step){};
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad){};
    void (*drop_pieces)(void* context, KingdomsUnit& unit, int32_t which){};
    void (*detach_unit)(void* context, KingdomsUnit& unit){};
    /// Returns the live target of a selected slot, or null if the target is gone.
    KingdomsUnit* (*current_target)(void* context, KingdomsUnit& unit, uint32_t slot){};

    /// Refreshes the unit's weapon slots. The result is not read.
    void (*refresh_weapon_slots)(void* context, KingdomsUnit& unit){};
    /// Nonzero if the target carrier can load this passenger.
    int32_t (*can_load)(
        void* context, const KingdomsUnit& carrier, const KingdomsUnit& passenger
    ){};
    int32_t (*queue_chosen)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        uint32_t zero,
        const int32_t* position,
        int32_t first,
        int32_t second
    ){};
    /// Fills `out` with the units the park walk keeps. The caller owns `out`.
    /// The walk stops at the nearby gather's limit, the whole pool; a full list
    /// ends the program and names that list.
    void (*visit_area)(
        void* context,
        AreaKind kind,
        KingdomsPlayer& seat,
        KingdomsUnit& unit,
        int32_t radius,
        const int32_t* position,
        NearbyUnitList& out
    ){};
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};
    KingdomsPlayer* (*player_of)(void* context, uint32_t seat){};
    KingdomsUnit* (*unit_at)(void* context, uint32_t ref){};
    KingdomsOrder* (*order_at)(void* context, uint32_t ref){};
    /// Combat credits use one-based slots even when order targets use addresses.
    KingdomsUnit* (*credit_at)(void* context, oa_ref32 credit){};
};

/// What a ground order reads besides the unit and the order.
///
/// `random_state` is the generator the caller owns. A missing state ends the
/// program and names the generator. `units_begin` and `units_end` are the
/// live units, and `units_end` is the last unit, included in the walk.
struct OrderEnv {
    GroundOrderHooks hooks{};
    uint32_t* random_state{};
    KingdomsUnit* units_begin{};
    KingdomsUnit* units_end{};
    /// Slots for a new order. A missing store, or one with no free slot, ends
    /// the program and names the list "order".
    OrderStore* orders{};
    /// Ten seat pictures. The selectable gather reads the unit's seat.
    SeatPicture* const* seats{};
    /// Caller-owned storage for the selectable gather and the park walk.
    /// The nearby gather stops at the whole pool; a full list ends the program.
    /// A missing array ends the program and names `gathered`.
    KingdomsUnit** gathered{};
    int32_t gathered_capacity{};
    /// The match's rules (orders.*). Left unset, the orders run as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
};

/// Clears the three weapon targets, and queues a landing order when the unit
/// is on water and can fly.
///
/// @param env calls and the generator
/// @param unit unit that may land
/// @param definition definition whose fly trait is read
/// @param order order being carried out; it is not read
/// @param command command word; it is not read
/// @return 5 after the targets are cleared
int32_t sim_try_vtol_land_if_can(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Marks the unit selectable and clears the hold that keeps a carried unit
/// out of orders.
///
/// @param env unused
/// @param unit unit whose marks change
/// @param order unused
/// @param command unused
/// @return 5
int32_t sim_order_be_carried(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Waits, then shortens the order's count by a draw, while a selectable list
/// is empty.
///
/// A gather that holds a unit returns 5. An empty gather with a count that is
/// not positive returns 5 as well. An empty gather with a positive count draws
/// from 7, adds 7, takes that from the count, sleeps it and returns 2.
///
/// @param env calls and the generator
/// @param unit unit being made selectable
/// @param order order whose extra, count, and state are read
/// @param command unused
/// @return 1 while the first wait runs, 2 after a draw, 5 when the order is
///         finished, 7 for any other state
int32_t sim_order_make_selectable(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Sleeps, then picks the nearest listed unit of the ordered type and queues
/// an attack on it.
///
/// The walk starts at the second unit and includes the last. The score is the
/// high halves of the two squared position deltas, minus a draw of half that
/// sum. A lower or equal score replaces the current best.
///
/// @param env calls, the generator, and the unit array
/// @param unit unit that will attack
/// @param definition definition whose weapon capability is read
/// @param order order whose state, count, and target are used
/// @param command unused
/// @return 1 after the first sleep, 0 when an attack is queued, 5 when none
///         is, 7 for any other state or when the unit has no weapon
int32_t sim_order_wait_for_attack(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Waits out the order's first state, then finishes.
///
/// @param env unused
/// @param unit unused
/// @param order order whose target, state, and pieces are used
/// @param command unused
/// @return 1 from the first state, 5 when there is no target or the wait is
///         over, 7 for any other state
int32_t
sim_order_wait(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command) noexcept;

/// Counts down a self-destruct and then hits the unit with its own weapon.
///
/// @param env calls and the generator
/// @param unit unit that may detonate
/// @param definition definition whose capability supplies the countdown
/// @param order order whose extra and count are the countdown
/// @param command command word; bit 1 finishes the order before the hit
/// @return 1 while the countdown sleeps, 5 when the order finishes
int32_t sim_order_build_weapon_and_self_destruct(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Returns the count a unit with a self-destruct order has left.
///
/// @param definition definition whose capability supplies the countdown
/// @param order the unit's self-destruct order
/// @return the steps left with the one running; 0 once the count is over, and
///         for a unit that goes off without counting
[[nodiscard]] int32_t
self_destruct_remaining(const KingdomsUnitDef& definition, const KingdomsOrder& order) noexcept;

/// Whether this slot participates in an attack with the current spell selection.
[[nodiscard]] inline bool
slot_selected(const KingdomsUnit& unit, const KingdomsUnitDef& def, int32_t index) noexcept {
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0)
        return true;
    if ((unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == OA_KINGDOMS_UNIT_WEAPON_SELECT)
        return true;
    return index == static_cast<int32_t>(unit.flags >> 30);
}

/// Clears pending weapon changes and restarts slots with no usable target.
/// @param[in,out] env supplies the match draw, target and range tests and slot changes
/// @param[in,out] unit structure with up to three slots
/// @param definition supplies the selection rule
void sim_refresh_building_weapons(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition
) noexcept;

/// Runs Guard_NoMove for a structure. Armed structures refresh before waiting.
/// @param[in,out] env supplies the refresh, draw and sleep services
/// @param[in,out] unit structure on guard
/// @param[in,out] order restarts at state zero after sleeping
/// @return 8 for a mobile unit or 2 after a wait
int32_t sim_order_guard_no_move(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order) noexcept;

/// Stops a structure that is firing on its target.
///
/// @param env calls and the generator
/// @param unit structure that is stopping
/// @param definition definition whose weapon trait is read
/// @param order order whose target, state, pieces, and link are used
/// @param command command word
/// @return 5 when the target is gone, 7 when the unit is not a structure or
///         the state is unused, 1 when a piece is in range or the weapons are
///         aimed, 4 when the state changes, 0 when the command asks for one
///         more tick, 9 when a link is still set
int32_t sim_order_stop(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Steps a foreground self-destruct, or signals that it has finished.
///
/// @param env calls
/// @param unit unit that is self-destructing
/// @param order order whose count is the time left
/// @param command unused
/// @return 5 when the count is below 1, 1 after one step
int32_t sim_order_self_destruct_fg(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Holds a unit that is still being built, or hands a finished unit the
/// target's orders.
///
/// A build fraction of zero, and a fraction that is not a number, count as
/// finished. The squad handed on is the target's squad index. A unit whose
/// occupy-follow word is nonzero is not credited.
///
/// @param env calls and the generator
/// @param unit unit that may be paralyzed
/// @param definition definition whose fly trait is read
/// @param order order whose state, target, and pieces are used
/// @param command command word
/// @return 1 while a built unit sleeps, 2 while an unfinished unit waits, 5
///         once the finished unit's orders are handed on, 7 for any other state
int32_t sim_order_paralyze(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Clears the weapons of a unit that still has a carrier, then waits.
///
/// @param env calls
/// @param unit unit that was built
/// @param order order whose state advances
/// @param command unused
/// @return 5 when the unit has no carrier, 1 after the weapons are cleared,
///         2 after the wait, 7 for any other state
int32_t sim_order_get_built(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Sends the on activity with the bit held, when the unit can be switched.
///
/// @param env calls
/// @param unit unit whose activity is sent
/// @param definition definition whose on-off capability is read
/// @param order unused
/// @param command unused
/// @return 5
int32_t sim_order_attack_no_move(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Sends the on activity with the bit cleared, when the unit can be switched.
///
/// @param env calls
/// @param unit unit whose activity is sent
/// @param definition definition whose on-off capability is read
/// @param order unused
/// @param command unused
/// @return 5
int32_t sim_order_activate(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Cloaks a unit whose cloak costs mana and that is not already cloaked.
///
/// A cost that is not a number does not cloak. The unit's StartCloaking script
/// starts.
///
/// @param env calls
/// @param unit unit that may cloak
/// @param definition definition whose cloak cost is read
/// @param order unused
/// @param command unused
/// @return 5
int32_t sim_order_deactivate(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Drops the cloak of a unit whose cloak costs mana and that is cloaked.
///
/// A cost that is not a number does not change the cloak. The unit's
/// StopCloaking script starts.
///
/// @param env calls
/// @param unit unit that may uncloak
/// @param definition definition whose cloak cost is read
/// @param order unused
/// @param command unused
/// @return 5
int32_t sim_order_cloak_on(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Writes the order's low two count bits into the unit's move-order bits.
///
/// @param env unused
/// @param unit unit whose move-order bits change
/// @param order order whose count supplies the two bits
/// @param command unused
/// @return 5
int32_t sim_order_cloak_off(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Writes the order's low two count bits into the unit's fire-order bits.
///
/// A count of 0 or 1 also clears every attached weapon's target.
///
/// @param env calls
/// @param unit unit whose fire-order bits change
/// @param order order whose count supplies the two bits
/// @param command unused
/// @return 5
int32_t sim_order_standing_move_order(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Asks the fire-order rewrite to run, then clears attached weapons when the
/// fire-order bits are empty or hold the first value.
///
/// @param env calls
/// @param unit unit whose fire order changes
/// @param order order whose count is the mode passed to the rewrite
/// @param command unused
/// @return 5
int32_t sim_order_standing_fire_order(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Stores the piece a kamikaze unit will use and returns.
///
/// @param env calls
/// @param unit unit that will detonate
/// @param definition definition whose weapon trait is read
/// @param order order whose target is passed to the script choice and whose
///        count receives the piece
/// @param command unused
/// @return 2
int32_t sim_order_attack_kamikaze(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Wanders inside a span, and from the last state queues a move toward a
/// subject that is still inside the leash.
///
/// @param env calls and the generator
/// @param unit unit that is wandering
/// @param definition definition whose leash is read
/// @param order order whose limit, state, extra, and position are used
/// @param command unused
/// @return 7 when the unit has a carrier or the state is past the last one,
///         5 when the unit is outside the span, 1 while a state repeats,
///         4 when the last state hands off
int32_t sim_order_standby_wander_and_move_ground_formation(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Keeps a ground formation, or hands the unit a new move when the formation
/// point and the unit disagree.
///
/// @param env calls and the generator
/// @param unit unit in the formation
/// @param definition definition whose weapons, leash, and categories are read
/// @param order order whose position, count, extra, and marks are used
/// @param command command word
/// @return 0 when a formation move is queued, 2 when the formation is
///         dropped, 7 when the new order is rejected or the state is unused,
///         1 when a state repeats, 5 when the command cancels the wait,
///         4 when the last states hand off
int32_t sim_order_move_ground_formation_standby(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Moves a unit to a ground target, following a pickup order on that target
/// when one is queued.
///
/// @param env calls
/// @param unit unit that is moving
/// @param order order whose target, state, count, and position are used
/// @param command command word
/// @return 5 when the carrier is the target, 8 when the move cannot start or
///         the retries are spent, 1 after the first step, 2 while a retry
///         sleeps, 4 when the move is restarted, 7 for any other state
int32_t sim_order_move_ground(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Parks a unit, and from the last state may visit nearby units.
///
/// The area walk writes into the caller's gathered array. The bound is that
/// array's capacity, and the nearby gather stops at the whole pool. The routine
/// reads the count and the one element the draw selects.
///
/// @param env calls and the generator
/// @param unit unit that is parking
/// @param definition definition whose sight, builder capability, and builder
///        trait are read
/// @param order order whose position, count, and marks are used
/// @param command command word
/// @return 7 when the unit has no motion, a new order is rejected, or the
///         state is unused, 0 when a formation move is queued, 2 when the
///         park is dropped or the visit sleeps, 1 when a state repeats, 6
///         when the command cancels the visit, 4 when the footprint extends
///         the count, 3 when a visit queues a move, 8 when the new order is
///         empty
int32_t sim_order_park(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

} // namespace oa::kingdoms::sim::orders

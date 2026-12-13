// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// VTOL unload, evade, and seek-attack. Every routine here has a body.
inline constexpr std::array<std::string_view, 0> vtol_flight_not_implemented{};

/// One world position, three 16.16 coordinates.
using FlightPos = oa::kingdoms::sim::map::CellPoint;

/// Move built for one step. The placement unit owns the bytes.
struct FlightGoal {
    uint8_t bytes[0x36]{};
};

OA_ASSERT_SIZE(FlightGoal, 0x36);

struct FlightHooks;

/// Caller-owned storage. A step takes at most one reserved order slot from
/// the queue's store and one goal. A full list or an empty slot stops the
/// engine and names the list. Reserved slots must belong to queue->orders.
///
/// The map visits each unit once. Give visited one slot per unit in the
/// match, since units of every allied seat may qualify. The seek follows
/// the first match and resets visit_count when it finishes.
struct FlightStore {
    KingdomsOrder** orders{};
    uint32_t order_capacity{};
    uint32_t order_count{};
    FlightGoal** goals{};
    uint32_t goal_capacity{};
    uint32_t goal_count{};
    KingdomsUnit** visited{};
    uint32_t visit_capacity{};
    uint32_t visit_count{};
    OrderQueueEnv* queue{};
    OrderPieceEnv* pieces{};
    SquadSlot* squads{};
    const SquadWithdrawHooks* withdrawal{};
    std::span<const int16_t> build_ids{};
    uint8_t sea_level{};
};

/// State passed through the area walk for one search.
struct GroundSearch {
    const KingdomsUnit& searcher;
    FlightStore& store;
    const FlightHooks& hooks;

    /// Reads the searcher's sight before conversion to 16.16 map coordinates.
    ///
    /// @return signed sight distance in whole map units
    [[nodiscard]] int32_t sight_distance() const;
};

/// Appends a live allied ground unit other than the searcher, in visit order.
/// A full list stops the engine naming "seek ground units". The engine also
/// stops at a searcher seat index of 11 or more to guard the alliance table.
///
/// @param[in,out] search searcher, record access and destination list
/// @param candidate unit visited by the map
void sim_push_ground_unit(GroundSearch& search, KingdomsUnit& candidate);

/// Calls across the flight orders' module boundaries. A missing call or
/// unresolved nonzero reference stops the engine and names the call.
struct FlightHooks {
    void* context{};
    /// Returns the script byte by name, zero for a miss.
    uint8_t (*script_id_of)(void* context, const char* name){};
    /// Movement constructs the goal at the given point for this order.
    void (*construct_goal)(
        void* context, FlightGoal& goal, const FlightPos& pos, KingdomsOrder& order
    ){};
    /// Sets the hold flag and stores the full 16-bit hold on the goal.
    void (*mark_goal)(void* context, FlightGoal& goal, uint16_t hold){};
    /// Replaces the moving order's goal. Null detaches it.
    void (*attach_goal)(void* context, KingdomsOrder& order, FlightGoal* goal){};
    /// Movement begins flight with the two trailing words zero.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
    ){};
    /// Returns a nonzero word outside the span. Modes 4 and 5 select the formation.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t one, int32_t mode){};
    /// Notifies the craft with code 3. The result is ignored.
    void (*weapon_notify)(void* context, KingdomsUnit& unit, int32_t code){};
    /// Returns the weapon slot in the low byte.
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit){};
    /// Returns the unit aimed at by this slot, or null.
    KingdomsUnit* (*weapon_target)(void* context, KingdomsUnit& unit, uint32_t slot){};
    /// Takes the slot in the low byte and returns the full damage word.
    int32_t (*weapon_damage)(
        void* context, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot
    ){};
    /// Sets the slot's target to the credit unit.
    void (*store_target)(void* context, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot){};
    /// Walks the map in the signed 16.16 radius and invokes visitor for each unit.
    void (*visit_ground)(
        void* context,
        const FlightPos& pos,
        int32_t radius,
        void (*visitor)(GroundSearch&, KingdomsUnit&),
        GroundSearch& search
    ){};
    /// Resolves a unit token. Zero is absent.
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref){};
    /// Returns a live unit's nonzero token.
    uint32_t (*unit_ref)(void* context, const KingdomsUnit& unit){};
    /// Returns the definition of the given unit.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};
    /// Resolves a seat token.
    KingdomsPlayer* (*player_from_ref)(void* context, uint32_t ref){};
    /// Resolves a mounted weapon token.
    const KingdomsWeapon* (*weapon_from_ref)(void* context, uint32_t ref){};
    /// Resolves a queue slot.
    KingdomsOrder* (*order_from_ref)(void* context, uint32_t ref){};
    /// Tests bit key & 31 in word key >> 5 of the definition's category table.
    int32_t (*category_bit)(void* context, uint32_t table, uint16_t key){};
};

/// Unloads `order.target` from `unit`, or hands the flight to another order.
///
/// Returns 5 when the cargo is gone and a following order is already queued,
/// or when a seek-guard order was queued in its place. Returns 0 when a step
/// out or a formation move was queued. Returns 8 when the step-out script is
/// absent, and 7 when the formation script is absent or the phase is not
/// handled. Returns 2 when the craft is pushed back inside the map, when it
/// leaves the formation, or when it orbits the cargo. Returns 3 when a follow
/// order was queued. Returns 1 after the flight starts or the weapon notice.
///
/// The dword carried after the unit's sight is compared with the match's
/// altitude limit. That dword is still unnamed. `unit.stage` is compared
/// with 5. A value below 5 skips the step out. The engine stops on a seat
/// index of 11 or more to guard the alliance table when engaging a unit.
///
/// @param[in,out] unit craft carrying out the order
/// @param[in,out] order order being carried out
/// @param reason bits supplied with this step. Either bit in 0x208 drops the cargo.
///        Bit 0x10 allows the credit unit to be engaged. Bits 0x700 turn the
///        orbit heading. Bit 0x200 is in the drop mask too, and that test is
///        first, so a reason of 0x700 never turns.
/// @param game match, for the map edges, the altitude limit, and the tick
/// @param[in,out] random_state generator state, owned by the caller
/// @param[in,out] store orders, goals, and the seek's ground-unit list
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_unload(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
);

/// Turns an armed craft away, or queues the order that replaces the evade.
///
/// An unarmed craft returns 7 before the cancel bit is read, so a cancelled
/// unarmed evade still returns 7. An armed craft with cancel bit 0x200
/// returns 5. The other results match the unload order: 0 queued, 2 pushed
/// back or orbiting, 8 leaving the squad or a missing step-out script, 7 not
/// handled, 1 still flying, 5 when a nearby unit was queued. The orbit always
/// uses the selected weapon's range. The formation tag is 0 when `order.extra`
/// is below 100, and otherwise -1 or 1 from whether `order.limit` is zero.
/// The formation span stored on the new order is -4.
///
/// @param[in,out] unit craft carrying out the order
/// @param[in,out] order order being carried out
/// @param reason bits supplied with this step
/// @param game match, for the map edges and the altitude limit
/// @param[in,out] random_state generator state, owned by the caller
/// @param[in,out] store orders and goals
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_evade(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
);

/// Seeks a ground unit, or orbits until one is found.
///
/// Cancel bit 0x200 returns 5. A step out is queued whenever the stage byte
/// is at least 5, including phase 0. An empty ground visit orbits: an armed
/// craft uses the selected weapon's range, and an unarmed craft uses a fixed
/// reach. The first accepted ground unit is given a follow order. A follow
/// whose script byte is zero returns 8. Phase 0 stores a heading and returns
/// 1 without starting the flight.
///
/// @param[in,out] unit craft carrying out the order
/// @param[in,out] order order being carried out
/// @param reason bits supplied with this step
/// @param game match, for the map edges and the altitude limit
/// @param[in,out] random_state generator state, owned by the caller
/// @param[in,out] store orders, goals, and the ground-unit list
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_seek_attack(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
);

} // namespace oa::kingdoms::sim::orders

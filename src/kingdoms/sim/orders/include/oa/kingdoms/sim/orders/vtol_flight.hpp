// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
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

/// One order these routines read and build. 0x72 bytes, the size the store hands out.
///
/// `subject` is the unit the order carries. `next` is the following order.
/// Both are 32-bit references. Zero is absent.
#pragma pack(push, 1)

struct FlightOrder {
    uint32_t method{};
    uint8_t script_id{};
    uint8_t phase{};
    uint32_t flags{};
    int32_t ready_at{};
    uint32_t bound{};
    uint8_t link_gap[4]{};
    uint32_t subject{};
    uint8_t after_subject[4]{};
    uint32_t self_order{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int16_t mark_x{};
    int16_t mark_z{};
    uint32_t carried_pair{};
    int32_t area_a_x{};
    int32_t area_a_y{};
    int32_t area_a_z{};
    int32_t area_b_x{};
    int32_t area_b_y{};
    int32_t area_b_z{};
    int32_t heading_seed{};
    int32_t tag{};
    int32_t span{};
    uint32_t script_flags{};
    uint32_t issued_tick{};
    uint32_t carried_62{};
    uint32_t next{};
    uint32_t tail_a{};
    uint32_t move_target{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(FlightOrder, 0x72);
OA_ASSERT_OFFSET(FlightOrder, script_id, 0x04);
OA_ASSERT_OFFSET(FlightOrder, phase, 0x05);
OA_ASSERT_OFFSET(FlightOrder, flags, 0x06);
OA_ASSERT_OFFSET(FlightOrder, ready_at, 0x0a);
OA_ASSERT_OFFSET(FlightOrder, bound, 0x0e);
OA_ASSERT_OFFSET(FlightOrder, link_gap, 0x12);
OA_ASSERT_OFFSET(FlightOrder, subject, 0x16);
OA_ASSERT_OFFSET(FlightOrder, self_order, 0x1e);
OA_ASSERT_OFFSET(FlightOrder, goal_x, 0x22);
OA_ASSERT_OFFSET(FlightOrder, goal_y, 0x26);
OA_ASSERT_OFFSET(FlightOrder, goal_z, 0x2a);
OA_ASSERT_OFFSET(FlightOrder, heading_seed, 0x4e);
OA_ASSERT_OFFSET(FlightOrder, tag, 0x52);
OA_ASSERT_OFFSET(FlightOrder, span, 0x56);
OA_ASSERT_OFFSET(FlightOrder, script_flags, 0x5a);
OA_ASSERT_OFFSET(FlightOrder, next, 0x66);

/// Arguments of one new order, in the order the constructor stores them.
///
/// `goal` null stores a zero goal. The constructor keeps the low eight bits of
/// `script_id`. The areas are the six words stored after the span.
struct FlightDraft {
    uint8_t script_id{};
    uint32_t subject{};
    const FlightPos* goal{};
    int32_t heading_seed{};
    int32_t tag{};
    int32_t span{};
    FlightPos area_a{};
    FlightPos area_b{};
};

/// Orders and goals the caller owns. One call takes at most one order and one goal.
///
/// A full order list or a full goal list ends the program and names the list.
/// A null order slot does too: the new order's script byte is always read.
/// A null goal slot is a failed goal and is still marked and attached.
/// `visited` is the ground units one seek accepts. The seek reads only the
/// first. The bound is the caller's unit pool, given here as the span. The
/// visit call ends the program, naming "seek ground units", when that span
/// is full. The seek clears `visit_count` before it returns.
struct FlightStore {
    FlightOrder** orders{};
    uint32_t order_capacity{};
    uint32_t order_count{};
    FlightGoal** goals{};
    uint32_t goal_capacity{};
    uint32_t goal_count{};
    KingdomsUnit** visited{};
    uint32_t visit_capacity{};
    uint32_t visit_count{};
};

/// Calls these orders make into units that are not declared yet.
///
/// An unset call ends the program and names the call. It does not skip.
/// The generator state is not a field of the match, so the caller passes it
/// beside these calls.
///
/// Who binds each call:
/// - `construct_order`, `destroy_order`, `queue_at_head`, `queue_front`,
///   `wait_order`, `attach_goal`, `pick_nearby`, `queue_chosen`, and
///   `clear_orders`: the order-queue unit.
/// - `script_id_of`: the order-name unit. It returns the script byte, or zero
///   when the name is absent.
/// - `construct_goal` and `mark_goal`: the placement unit. `mark_goal` is
///   called with a null goal when the goal slot was empty. `hold` is the
///   16-bit value stored on the goal.
/// - `choose_script`: the order-choice unit. The result's low byte is the
///   script. This call returns that byte. `command` is 8 for an unload
///   follow and 7 for a seek follow. The last two integers are zero.
/// - `can_lift` and `can_build`: the order-text unit. The whole register is
///   the result. Nonzero means the unit can take that subject. The subject
///   pointer is null when the followed order carries none.
/// - `leave_squad`: the squad-slot unit. One argument, the unit.
/// - `within_span`: the formation-span unit. Nonzero means the unit is
///   outside the span. The middle argument is 1. The last is 4 for unload
///   and seek, and 5 for evade.
/// - `begin_flight`: movement. The last two integers are zero.
/// - `weapon_notify`, `selected_weapon`, `weapon_target`, `weapon_damage`,
///   and `store_target`: combat.
///   `weapon_notify` is called with 3. Its result is not kept.
///   `selected_weapon` returns a register whose low byte is the slot. The
///   high bits are not a slot. Callers mask the low byte.
///   `weapon_target` returns the whole unit pointer. Null means no target.
///   `weapon_damage` takes the slot in the low byte. The whole register is
///   the damage. Zero damage still stores the credit unit.
///   `store_target` writes the credit unit into that slot.
/// - `visit_ground`: the map walk. It appends units the ground-unit filter
///   keeps: alive, flag bit 0x1000 clear, not the searcher, unable to fly,
///   and allied to the searcher's seat. The first appended unit is the one
///   the seek follows. `radius` is the definition's sight distance, sign
///   extended and shifted left 16.
/// - `unit_from_ref`, `definition_of`, `player_from_ref`, `weapon_from_ref`,
///   `order_from_ref`, and `unit_ref`: the owners of those records. Zero is
///   absent. A nonzero reference that does not resolve ends the program.
///   `unit_ref` returns the reference an order stores for that unit. A live
///   unit's reference is nonzero.
/// - `category_bit`: the unit-definition owner. `table` is the word stored
///   on the definition. That word selects a bitset, and the call tests bit
///   `key & 31` of dword `key >> 5`. Nonzero means the bit is set. This unit
///   does not turn the word into an address.
struct FlightHooks {
    void* context{};
    uint8_t (*script_id_of)(void* context, const char* name){};
    void (*construct_order)(void* context, FlightOrder& order, const FlightDraft& draft){};
    void (*destroy_order)(void* context, FlightOrder& order){};
    void (*queue_at_head)(void* context, KingdomsUnit& unit, FlightOrder& order){};
    void (*queue_front)(void* context, KingdomsUnit& unit, FlightOrder& order){};
    void (*wait_order)(void* context, FlightOrder& order, int32_t delay){};
    void (*construct_goal)(
        void* context, FlightGoal& goal, const FlightPos& pos, FlightOrder& order
    ){};
    void (*mark_goal)(void* context, FlightGoal* goal, uint16_t hold){};
    void (*attach_goal)(void* context, FlightOrder& order, FlightGoal* goal){};
    void (*clear_orders)(void* context, KingdomsUnit& unit, int32_t which){};
    void (*leave_squad)(void* context, KingdomsUnit& unit){};
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, FlightOrder& order, int32_t third, int32_t fourth
    ){};
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t one, int32_t mode){};
    int32_t (*queue_chosen)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d
    ){};
    KingdomsUnit* (*pick_nearby)(void* context, KingdomsUnit& unit){};
    uint8_t (*choose_script)(
        void* context,
        int32_t command,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        int32_t third,
        int32_t fourth
    ){};
    int32_t (*can_lift)(void* context, KingdomsUnit& unit, KingdomsUnit* subject){};
    int32_t (*can_build)(void* context, KingdomsUnit& unit, KingdomsUnit* subject){};
    void (*weapon_notify)(void* context, KingdomsUnit& unit, int32_t code){};
    uint32_t (*selected_weapon)(void* context, KingdomsUnit& unit){};
    KingdomsUnit* (*weapon_target)(void* context, KingdomsUnit& unit, uint32_t slot){};
    int32_t (*weapon_damage)(
        void* context, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot
    ){};
    void (*store_target)(void* context, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot){};
    void (*visit_ground)(
        void* context,
        const FlightPos& pos,
        int32_t radius,
        KingdomsUnit& searcher,
        FlightStore& store
    ){};
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref){};
    uint32_t (*unit_ref)(void* context, const KingdomsUnit& unit){};
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};
    KingdomsPlayer* (*player_from_ref)(void* context, uint32_t ref){};
    const KingdomsWeapon* (*weapon_from_ref)(void* context, uint32_t ref){};
    FlightOrder* (*order_from_ref)(void* context, uint32_t ref){};
    int32_t (*category_bit)(void* context, uint32_t table, uint16_t key){};
};

/// Unloads `order.subject` from `unit`, or hands the flight to another order.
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
/// with 5. A value below 5 skips the step out.
///
/// @param unit craft carrying out the order
/// @param order order being carried out
/// @param reason bits supplied with this step. Bit 0x208 drops the cargo.
///        Bit 0x10 allows the credit unit to be engaged. Bits 0x700 turn the
///        orbit heading. Bit 0x200 is in the drop mask too, and that test is
///        first, so a reason of 0x700 never turns.
/// @param game match, for the map edges, the altitude limit, and the tick
/// @param random_state generator state, owned by the caller
/// @param store orders, goals, and the seek's ground-unit list
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_unload(
    KingdomsUnit& unit,
    FlightOrder& order,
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
/// uses the selected weapon's range. The formation tag is 0 when `order.tag`
/// is below 100, and otherwise -1 or 1 from whether `order.span` is zero.
/// The formation span stored on the new order is -4.
///
/// @param unit craft carrying out the order
/// @param order order being carried out
/// @param reason bits supplied with this step
/// @param game match, for the map edges and the altitude limit
/// @param random_state generator state, owned by the caller
/// @param store orders and goals
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_evade(
    KingdomsUnit& unit,
    FlightOrder& order,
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
/// @param unit craft carrying out the order
/// @param order order being carried out
/// @param reason bits supplied with this step
/// @param game match, for the map edges and the altitude limit
/// @param random_state generator state, owned by the caller
/// @param store orders, goals, and the ground-unit list
/// @param hooks calls this unit does not own
/// @return the step result above
int32_t sim_order_vtol_seek_attack(
    KingdomsUnit& unit,
    FlightOrder& order,
    uint32_t reason,
    KingdomsGame& game,
    uint32_t& random_state,
    FlightStore& store,
    const FlightHooks& hooks
);

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Factory build queue: strike, backup and VTOL squads, and the retarget walk.
#pragma once

#include "oa/kingdoms/sim/orders/builder_squads.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> build_queue_not_implemented = {};

/// Squads a computer player keeps above the twenty builder slots.
inline constexpr int32_t k_high_slot_first = 0x51;
inline constexpr int32_t k_high_slot_last = 0x5f;
inline constexpr int32_t k_order_slot_count = 0x60;

/// Units gathered while a squad tick decides who is too hurt to keep building.
///
/// A seat holds at most ten times the 500-unit modulus, which is the bound the
/// builder squads already use for a list of units. An append past this ends
/// the program and names `dropped_units`.
inline constexpr int32_t k_dropped_unit_limit = 10 * 500;

/// Which computer squad a helper is.
enum class SquadKind : uint32_t {
    strike = 0,
    backup = 1,
    vtol = 2,
};

/// Prefix of an order node the build queue reads.
///
/// The node continues past the flags. Plan x and plan z are the point the
/// close check measures.
#pragma pack(push, 1)

struct OrderNode {
    uint8_t before_script[4]{};
    uint8_t script{};
    uint8_t before_plan_x[0x1d]{};
    int32_t plan_x{};
    uint8_t before_plan_z[4]{};
    int32_t plan_z{};
    uint8_t before_flags[0x2c]{};
    uint32_t flags{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(OrderNode, 0x5e);
OA_ASSERT_OFFSET(OrderNode, script, 4);
OA_ASSERT_OFFSET(OrderNode, plan_x, 0x22);
OA_ASSERT_OFFSET(OrderNode, plan_z, 0x2a);
OA_ASSERT_OFFSET(OrderNode, flags, 0x5a);

/// Order kept on a strike, backup or VTOL helper.
///
/// The unit span is the squad roster the builder-squad routines walk. The
/// saved unit slot lives with `remember_build_unit`, not on this record.
struct SquadBuildOrder {
    /// Seat whose units an issue walks. May be null until the order is filled.
    KingdomsPlayer* issuer{};
    /// Word stored beside the issuer and passed to the formation slot.
    int32_t issuer_word{};
    /// Squad slot this order is tied to.
    int32_t slot{};
    /// Second value stored for the strike order.
    int32_t stored{};
    /// Count the paired-squad total is compared with.
    int32_t progress{};
    /// Command word. A strike order stores 6.
    int32_t command{};
    /// 0 idle, 1 held on the build point, 2 spread away from it.
    int32_t state{};
    /// Squad whose unit list this order walks.
    Squad* squad{};
};

/// One computer player's squad table, including the high order slots.
///
/// Slots 0 through 20 are the same squads `group` names. Slots 0x51 through
/// 0x5f are only in `slots`. A null squad is an empty slot.
struct OrderRoster {
    KingdomsPlayer* player{};
    /// Seat byte copied onto a helper.
    uint8_t seat{};
    /// Returned when the activate gate is not open.
    uint8_t gate_fallback{};
    /// Set after the opening assignment has run once.
    uint8_t opening_done{};
    /// Unit the finished-unit walk will visit next. The walk steps first.
    KingdomsUnit* cursor{};
    Squad* slots[k_order_slot_count]{};
    /// Low slots, for the empty-slot search the builder squads own.
    SquadGroup* group{};
};

/// Helper bound to one computer squad.
struct BuildQueueHelper {
    /// Filled by `sim_init_squad_helper`. The method table is not stored.
    SquadHelper base{};
    OrderRoster* roster{};
    SquadBuildOrder* order{};
    /// Simulation tick this helper runs on next.
    int32_t next_tick{};
    SquadKind kind{};
};

/// Calls these routines make into routines that are not declared yet.
///
/// Each function must be set before it is used. A call through an unset one
/// ends the program and names the hook. The program has no path that skips
/// the call. `sim_minstd` is `random_bounded` and is not a hook: the caller
/// owns the generator state, because the match has not declared where that
/// state lives.
struct BuildQueueHooks {
    void* context{};

    /// Builder-squad calls. Required when a routine sums weapons, walks
    /// builders, searches an empty low slot, opens the activate gate, or
    /// jitters a build point. Null ends the program and names the call.
    const BuilderSquadHooks* squads{};

    /// Definition of a unit. Must be set when a routine reads the definition.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Weapon in a slot, or null when the slot is empty. The whole register is
    /// the weapon pointer.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// Seat that owns the unit, or null.
    KingdomsPlayer* (*unit_owner)(void* context, const KingdomsUnit& unit){};

    /// Unit carrying this one. Called only when the carrier reference is set.
    KingdomsUnit* (*unit_carrier)(void* context, const KingdomsUnit& unit){};

    /// Order node, or null when the unit has none. Called only when the node
    /// reference is set.
    const OrderNode* (*order_node)(void* context, const KingdomsUnit& unit){};

    /// Low byte of the order-stage query.
    ///
    /// 1 on the first call, or 2 on the second, means the squad is already
    /// placed. The hook returns that byte.
    uint8_t (*order_stage)(void* context, const KingdomsUnit& unit){};

    /// Nonzero when the motion record's gate at +4 is set. Called only when
    /// the unit's motion reference is set. The whole register is read.
    int32_t (*motion_gate)(void* context, const KingdomsUnit& unit){};

    /// Low byte of the helper's anchor query. Writes three world dwords.
    ///
    /// The query is the helper's second method. Zero means the tick stops.
    uint8_t (*helper_anchor)(void* context, BuildQueueHelper& helper, int32_t out[3]){};

    /// Low byte of a squad slot's anchor query. Writes three world dwords.
    ///
    /// The query is the slot object's second method. Zero skips the radius.
    uint8_t (*slot_anchor)(void* context, Squad& slot, int32_t out[3]){};

    /// Nearest nonempty squad slot to `point`, or 0.
    ///
    /// Three arguments: the roster, the point, and the minimum category sum.
    /// A slot whose category sum is below that minimum is skipped. The whole
    /// register is the slot index.
    int32_t (*nearest_slot)(
        void* context, const OrderRoster& roster, const int32_t point[3], int32_t minimum
    ){};

    /// Writes the search radius through `radius` and returns the low byte.
    ///
    /// Thiscall on the slot. The stack arguments are `spacing` then the
    /// radius pointer. Zero skips the order.
    uint8_t (*search_radius)(void* context, Squad& slot, int32_t spacing, int32_t* radius){};

    /// Byte of the script chosen for `command`.
    ///
    /// The first argument is the caller's one-byte buffer. The hook writes
    /// the script there and returns a pointer to that byte. This hook returns
    /// the byte. Zero means no script was chosen. The point may be null only
    /// when the caller passed none; these callers always pass a point.
    uint8_t (*choose_script)(
        void* context,
        uint8_t* script_out,
        int32_t command,
        KingdomsUnit& unit,
        int32_t zero,
        const int32_t* point,
        int32_t tail
    ){};

    /// Queues the built order. Eleven values, first the script byte.
    ///
    /// The sixth value is the search radius for a unit that left the squad,
    /// and 0 when the order uses the remembered unit's position. That order
    /// passes -1 as the seventh value. The hook takes every argument.
    void (*issue_built)(
        void* context,
        uint8_t script,
        int32_t zero_a,
        KingdomsUnit& unit,
        int32_t zero_b,
        const int32_t* point,
        int32_t radius,
        int32_t zero_c,
        int32_t zero_d,
        int32_t zero_e,
        int32_t zero_f,
        int32_t zero_g
    ){};

    /// Issues one command to every matching live unit of the issuer.
    ///
    /// Eight arguments. The first is the seat whose unit window
    /// is walked. `last` is -1 for a backup squad and 0 for a VTOL squad.
    void (*issue_matching)(
        void* context,
        KingdomsPlayer& issuer,
        int32_t issuer_word,
        int32_t command,
        int32_t zero_a,
        int32_t zero_b,
        const int32_t point[3],
        int32_t zero_c,
        int32_t last
    ){};

    /// Sets the formation slot's changed word when it differs.
    ///
    /// Three arguments: the seat, the word stored on the order, and 0 or 1.
    /// A null seat returns without writing. Otherwise the hook reads the
    /// seat's squad table. The caller always makes the call.
    void (*set_slot_changed)(
        void* context, KingdomsPlayer* player, int32_t word, int32_t changed
    ){};

    /// Moves the unit onto `squad_index` and stores that index on the unit.
    ///
    /// The whole index register is written. A drain loop calls this until the
    /// list it is walking is empty, so the hook removes the unit from that
    /// list. The index is the first word after the callback list; the unit
    /// record does not name it, and `unit_squad_index` is the split the
    /// builder squads already publish.
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad_index){};

    /// Clears the unit's current order. The second argument is 0.
    void (*clear_order)(void* context, KingdomsUnit& unit, int32_t zero){};

    /// Writes standing fire order `mode` into the unit flags. These callers
    /// pass 2.
    void (*standing_fire)(void* context, KingdomsUnit& unit, int32_t mode){};

    /// Remembers `unit` as the build target, or clears it when `unit` is null.
    ///
    /// Thiscall on the helper, one stack argument. Stores the unit's slot
    /// index, or 0 when the unit is missing or not alive.
    void (*remember_build_unit)(void* context, BuildQueueHelper& helper, KingdomsUnit* unit){};

    /// Alive unit whose slot index was remembered, or null.
    ///
    /// Thiscall on the helper, no stack arguments. The whole register is the
    /// unit pointer. Null when the slot is 0, outside the unit window, or dead.
    KingdomsUnit* (*remembered_build_unit)(void* context, BuildQueueHelper& helper){};

    /// Combined unit count of this order and the squad named by its slot.
    ///
    /// Thiscall on the helper, no stack arguments. The whole register is the
    /// count, compared with the order's progress.
    int32_t (*paired_squad_count)(void* context, BuildQueueHelper& helper){};

    /// Low byte. Nonzero when any live unit of the seat lies inside the radius.
    ///
    /// Three arguments: the seat byte, the point, and the radius.
    uint8_t (*point_occupied)(
        void* context, uint8_t seat, const int32_t point[3], int32_t radius
    ){};

    /// Low byte of the placement probe.
    ///
    /// Thiscall on the dword at the unit's motion record + 4. The stack is the
    /// unit's cell word, its footprint word, the remembered unit's cell word,
    /// the packed footprint pair, 1, and 0. Zero drops the unit.
    uint8_t (*probe_placement)(
        void* context,
        const KingdomsUnit& unit,
        int32_t unit_cell,
        int32_t unit_footprint,
        int32_t remembered_cell,
        int32_t footprint_pair,
        int32_t one,
        int32_t zero
    ){};

    /// Claims the build site on slot 1. The argument is the seat's roster flag,
    /// widened from the byte. Thiscall on that slot.
    void (*claim_build_site)(void* context, Squad& slot, int32_t roster_flag){};

    /// Sample mark. 0x21 before a placement and 0x22 after it succeeds, and
    /// only when phase marks are on.
    void (*phase_sample)(void* context, KingdomsGame& game, int32_t mark){};

    /// Appends live units inside the squared radius. Returns how many.
    ///
    /// Five arguments: the seat byte, the point, the radius, a zero, and the
    /// mark byte taken from the top of the retarget argument. Writes into
    /// `out`, which holds `capacity` pointers. A full list ends the program
    /// and names `nearby_units`. The hook takes its arguments.
    int32_t (*gather_sorted)(
        void* context,
        uint8_t seat,
        const int32_t point[3],
        uint16_t radius,
        int32_t zero,
        uint8_t mark,
        KingdomsUnit** out,
        int32_t capacity
    ){};

    /// Appends live units from the seat's third list. Same bound and cleanup
    /// as `gather_sorted`.
    int32_t (*gather_third)(
        void* context,
        uint8_t seat,
        const int32_t point[3],
        uint16_t radius,
        int32_t zero,
        uint8_t mark,
        KingdomsUnit** out,
        int32_t capacity
    ){};

    /// Live unit named by the weapon aim, or null after the aim is cleared.
    ///
    /// Two arguments: the unit and the selected weapon index.
    /// The whole register is the unit pointer.
    KingdomsUnit* (*current_target)(void* context, KingdomsUnit& unit, int32_t weapon_index){};

    /// Mana the weapon would spend, as a float.
    ///
    /// Thiscall on the weapon, one stack argument, the firing unit. A null
    /// second argument returns 0. The value is compared with 0.01 and with the
    /// unit's current mana.
    float (*mana_cost)(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit){};

    /// Low byte of a weapon-behavior query.
    ///
    /// Thiscall on the behavior object. `query` is 0x14, 0x1c, 0x20 or 0x24.
    /// Only the low byte is tested.
    uint8_t (*behavior_byte)(void* context, const KingdomsWeapon& weapon, int32_t query){};

    /// True when the target's type is in the weapon's bad-target table.
    ///
    /// The definition stores that table as a category word. The test treats the
    /// word as a pointer to dwords and reads bit `(type & 31)` of dword
    /// `type >> 5`. The definition's owner resolves the table.
    bool (*bad_target)(
        void* context, const KingdomsUnitDef& definition, int32_t weapon_index, uint16_t type_index
    ){};

    /// Lowest-scored live unit near this one for the weapon, or null.
    ///
    /// Three arguments: the unit, the weapon index, and 1. The whole register
    /// is the unit pointer.
    KingdomsUnit* (*pick_nearby)(void* context, KingdomsUnit& unit, int32_t weapon_index){};

    /// Stores `target` on the weapon slot.
    void (*store_target)(
        void* context, KingdomsUnit& unit, KingdomsUnit& target, int32_t weapon_index
    ){};

    /// Clears the weapon slot's aim.
    void (*clear_target)(void* context, KingdomsUnit& unit, int32_t weapon_index){};

    /// Selects weapon `index` when the unit type allows it.
    ///
    /// Two arguments. Index 0 clears the selection.
    void (*switch_weapon)(void* context, KingdomsUnit& unit, int32_t index){};
};

/// First empty slot from 0x51 through 0x5f, or 0 when every one of those slots
/// still has units.
///
/// A slot is empty when it has no squad or that squad's unit list is empty.
/// The search runs from 0x51 upward and stops at the first empty slot.
[[nodiscard]] int32_t sim_first_empty_high_slot(const OrderRoster& roster) noexcept;

/// Nearest builder slot for a strike squad.
///
/// Sums category 0. A sum below 100 is raised to 100 and the sum is not taken
/// again. A sum of 100 or more is taken a second time and that second result
/// is the minimum. The nearest slot at that minimum is used. When it is 0 the
/// search is repeated with a minimum of 0. When that is also 0 the slot is 2.
[[nodiscard]] int32_t sim_strike_builder_slot(
    BuildQueueHelper& helper, const int32_t point[3], const BuildQueueHooks& hooks
);

/// Nearest builder slot for a VTOL squad. Same steps as the strike slot.
[[nodiscard]] int32_t sim_vtol_builder_slot(
    BuildQueueHelper& helper, const int32_t point[3], const BuildQueueHooks& hooks
);

/// Binds a strike helper.
///
/// Initialises the helper, clears the order state and progress, stores command
/// 6, stores `slot` and `stored`, and remembers no build unit. Returns the
/// helper.
BuildQueueHelper& sim_make_strike_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order,
    int32_t slot,
    int32_t stored,
    const BuildQueueHooks& hooks
);

/// Binds a backup helper and stores `slot` on the order.
BuildQueueHelper& sim_make_backup_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order,
    int32_t slot
);

/// Binds a VTOL helper.
BuildQueueHelper& sim_make_vtol_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order
);

/// One backup tick.
///
/// The next tick is the simulation tick plus 150. When the order and the
/// stored slot both have units, and the slot anchor is present, matching units
/// are issued command 2 at that anchor. The last issue argument is -1.
void sim_tick_backup_squad(
    BuildQueueHelper& helper, const KingdomsGame& game, const BuildQueueHooks& hooks
);

/// One VTOL tick.
///
/// The next tick is the simulation tick plus a draw of 30 plus 15. An empty
/// order marks the formation slot unchanged and returns. Otherwise the anchor
/// is queried and, when it is present, a builder slot is chosen. A unit whose
/// health is below its max damage divided by a draw of 3 plus 3 is gathered.
/// Each gathered unit is assigned to that slot and may be issued an order.
/// A unit that is still being built sets the busy byte when its order node
/// lacks bit 0x2000. After the formation word is set, a busy squad returns
/// without moving when a draw of 30 is not zero. Otherwise command 9 is issued
/// at a random map edge.
///
/// @quirk A negative health compares as larger than the damage quotient, so it
///        is not gathered for being hurt.
/// @quirk When the second edge draw is 0, the north or south edge is the map
///        height plus 65535, shifted up 16. A nonzero draw stores 0. The third
///        draw does the same for the east or west edge.
void sim_tick_vtol_squad(
    BuildQueueHelper& helper,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
);

/// Assigns squads on the opening ticks, then the later formation and pad walks.
///
/// The opening block runs once, and only while the simulation tick is 30 or
/// less. `mission_kind` is the first dword of the mission record, which is not
/// a named field. `formation_ready_tick` is the seat's deadline in that record
/// at the per-seat stride; 0 skips the formation walk, and a later tick skips
/// it until the simulation tick reaches the deadline.
///
/// @quirk A negative search radius rejects a distance whose high half is 0.
void sim_assign_opening_squads(
    OrderRoster& roster,
    KingdomsGame& game,
    UnitRange window,
    int32_t mission_kind,
    uint32_t formation_ready_tick,
    const BuildQueueHooks& hooks
);

/// Aims the builder weapon, or clears it.
///
/// Runs only when the standing fire order is the middle value. A nearby unit
/// is stored as the target. No nearby unit clears the aim.
void sim_aim_builder_weapon(KingdomsUnit& unit, int32_t weapon_index, const BuildQueueHooks& hooks);

/// Walks finished live units and retargets them.
///
/// `units_per_player` is the signed count the walk divides by 30. It is not
/// the match's 16-bit unit limit. `argument` is one stack dword: the low byte
/// lets a command-fire weapon through, and the top byte is the gather mark.
/// The cursor steps before the unit is tested. A unit that is not finished and
/// live does not count. The walk stops after one more finished unit than the
/// quotient, or when the cursor returns to where it started.
///
/// @quirk A negative quotient returns 1 and visits nobody.
/// @quirk A walk that stops on the count, without wrapping, returns the low
///        half of `units_per_player` times 0x88888889.
/// @quirk A wrap returns the cursor saved at entry.
/// @quirk A negative health compares as larger than a third of max damage, so
///        a commander with negative health is not marked hurt.
/// @return the value described above. A cursor return is the unit's address.
uintptr_t sim_retarget_finished_units(
    OrderRoster& roster,
    KingdomsGame& game,
    UnitRange window,
    int32_t units_per_player,
    uint32_t argument,
    const ActivateReadiness& readiness,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
);

/// One strike tick.
///
/// The next tick is the simulation tick plus a draw of 60 plus 15. Builders
/// are walked first. An empty order goes idle. Otherwise an anchor and a
/// builder slot are taken. When the paired count is not above the stored
/// progress, both lists are drained onto that slot and the order goes idle.
/// Otherwise the remembered unit may be replaced. Units that are not armed,
/// have no motion, are too hurt, or fail the placement probe are gathered and
/// then assigned. A squad with no unit inside the spread radius is issued
/// away from the remembered unit. One that is inside, or whose order stage is
/// 1 or 2, is issued to hold.
///
/// @quirk A negative health compares as larger than the damage quotient, so it
///        is not gathered for being hurt.
/// @quirk The close test adds the high halves of the two squared deltas and
///        compares that sum with 2500. It does not take a square root.
void sim_tick_build_queue(
    BuildQueueHelper& helper,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
);

} // namespace oa::kingdoms::sim::orders

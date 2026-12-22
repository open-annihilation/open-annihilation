// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Factory build queue: strike, backup and VTOL squads, and the retarget walk.
#pragma once

#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> build_queue_not_implemented{};

/// Squads a computer player keeps above the twenty builder slots.
inline constexpr int32_t k_high_slot_first = 0x51;
inline constexpr int32_t k_high_slot_last = 0x5f;

/// Strike squad words in SquadState::values. The paired slot, walk threshold
/// and saved unit use the common squad indices.
inline constexpr int32_t strike_progress = 2;
inline constexpr int32_t strike_command = 3;
inline constexpr int32_t strike_state = 5;

/// Units gathered while a squad tick decides who is too hurt to keep building.
///
/// The match holds at most the highest unit modulus for each of ten seats, which is
/// the bound the builder squads already use for a list of units. An append past this ends
/// the program and names `dropped_units`.
inline constexpr int32_t k_dropped_unit_limit =
    OA_KINGDOMS_PLAYER_COUNT * OA_KINGDOMS_UNIT_MODULUS_MAX;

/// Match records, reference lookups and calls into the computer player's seat
/// and combat systems. A required binding that is missing ends the program.
struct BuildQueueHooks {
    void* context{};

    /// Squad and order references, search, script choice, seat pictures and pieces.
    BuildSiteHooks sites{};
    /// Where to queue a chosen script.
    OrderQueueEnv* queue{};
    /// Inclusive unit pool for the saved build slot.
    UnitRange pool{};
    /// Weapon scoring and the clear-target gate for nearby searches.
    NearbyHooks nearby{};
    uint8_t block_when_clear{};

    /// A queue with live squad links uses the packed table directly. Otherwise
    /// the builder routines use their seat's low slots and squad views.
    /// Resolve a state reference to its current builder view, including the
    /// same unit list. Assignment updates both views before returning.
    SquadHelper* (*builder_at)(void* context, oa_ref32 state){};
    SquadGroup* group{};
    /// Primary sites for the opening claim on slot one.
    BuildSiteSpan primary{};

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

    /// Nonzero when the motion record's gate at +4 is set. Called only when
    /// the unit's motion reference is set. The whole register is read.
    int32_t (*motion_gate)(void* context, const KingdomsUnit& unit){};

    /// Issues one command to every matching live unit of the issuer.
    ///
    /// Eight arguments. The first is the seat whose unit window
    /// is walked, and may be null. `last` is -1 for a backup squad and 0 for a VTOL squad.
    void (*issue_matching)(
        void* context,
        KingdomsPlayer* issuer,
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
    /// list and updates the unit's squad index.
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad_index){};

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

    /// Sample mark. 0x21 before a placement and 0x22 after it succeeds, and
    /// only when phase marks are on.
    void (*phase_sample)(void* context, KingdomsGame& game, int32_t mark){};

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
/// A squad with a missing or exhausted list is empty.
[[nodiscard]] int32_t
sim_first_empty_high_slot(const BuildSquadTable& roster, const SquadLinks& links) noexcept;

/// Nearest builder slot for a strike squad.
///
/// Sums category 0. A sum below 100 is raised to 100 and the sum is not taken
/// again. A sum of 100 or more is taken a second time and that second result
/// is the minimum. The nearest slot at that minimum is used. When it is 0 the
/// search is repeated with a minimum of 0. When that is also 0 the slot is 2.
[[nodiscard]] int32_t
sim_strike_builder_slot(BuildSquad& helper, const int32_t point[3], const BuildQueueHooks& hooks);

/// Nearest builder slot for a VTOL squad. Same steps as the strike slot.
[[nodiscard]] int32_t
sim_vtol_builder_slot(BuildSquad& helper, const int32_t point[3], const BuildQueueHooks& hooks);

/// Makes a strike squad with its operation table and seat. Clears progress,
/// state and saved unit, sets command 6 and stores the paired slot and the
/// distance threshold for the builder walk. Returns the squad.
BuildSquad& sim_make_strike_squad(
    BuildSquad& helper,
    oa_ref32 table,
    oa_ref32 state,
    oa_ref32 operations,
    int32_t slot,
    int32_t threshold,
    const BuildQueueHooks& hooks
);

/// Makes a backup squad, stores its paired slot and returns the squad.
BuildSquad& sim_make_backup_squad(
    BuildSquad& helper,
    oa_ref32 table,
    oa_ref32 state,
    oa_ref32 operations,
    int32_t slot,
    const BuildQueueHooks& hooks
);

/// Makes a VTOL squad without changing its state words. Returns the squad.
BuildSquad& sim_make_vtol_squad(
    BuildSquad& helper,
    oa_ref32 table,
    oa_ref32 state,
    oa_ref32 operations,
    const BuildQueueHooks& hooks
);

/// Sets the base helper's next update to 1800 ticks from now.
/// @param[in,out] helper squad timer
/// @param game current match clock
void sim_tick_squad_helper(BuildSquad& helper, const KingdomsGame& game);

/// Schedules the next rally and orders a move when both squads have members
/// and the strike squad has a position.
/// @param[in,out] helper waiting squad
/// @param game current match clock
/// @param hooks squad references, position and order delivery
void sim_tick_backup_squad(
    BuildSquad& helper, const KingdomsGame& game, const BuildQueueHooks& hooks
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
    BuildSquad& helper, KingdomsGame& game, uint32_t& random_state, const BuildQueueHooks& hooks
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
    BuildSquadTable& roster,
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
void sim_aim_builder_weapon(
    KingdomsUnit& unit, int32_t weapon_index, uint32_t& random_state, const BuildQueueHooks& hooks
);

/// Walks finished live units and retargets them.
///
/// `units_per_player` is the signed count the walk divides by 30. It is not
/// the match's 16-bit unit limit. The low byte of `argument` lets a command-fire
/// weapon through. The cursor is a unit reference in the contiguous unit pool.
/// It steps before the unit is tested. A unit that is not finished and
/// live does not count. The walk stops after one more finished unit than the
/// quotient, or when the cursor returns to where it started.
///
/// A negative quotient visits nobody.
/// @quirk A negative health compares as larger than a third of max damage, so
///        a commander with negative health is not marked hurt.
void sim_retarget_finished_units(
    BuildSquadTable& roster,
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
    BuildSquad& helper, KingdomsGame& game, uint32_t& random_state, const BuildQueueHooks& hooks
);

} // namespace oa::kingdoms::sim::orders

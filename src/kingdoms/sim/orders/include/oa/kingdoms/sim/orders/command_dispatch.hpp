// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Command gestures, repair visits and damage by unit definition.
#pragma once

#include "oa/kingdoms/sim/orders/order_commands.hpp"

#include <array>
#include <cstdint>
#include <string_view>
#include <span>

namespace oa::kingdoms::sim::core::walk {
struct WalkHooks;
}

namespace oa::kingdoms::sim::orders {

/// Operations still supplied by the cursor owner.
inline constexpr std::array<std::string_view, 1> dispatch_not_implemented = {
    "text_match_resting_cursor",
};

#pragma pack(push, 1)

/// Shape and strength of a repair over an area.
struct AreaRepair {
    uint32_t kind{};
    float scale{};
    int32_t radius{};
    float base{};
    uint8_t enemies{};
    uint8_t relative{};
};

/// The first walk counts matches. The second shares the repair among them.
struct RepairVisit {
    oa_ref32 methods{};
    oa_ref32 actor{};
    oa_ref32 rules{};
    oa_ref32 apply{};
    uint32_t count{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(AreaRepair, 18);
OA_ASSERT_OFFSET(AreaRepair, scale, 4);
OA_ASSERT_OFFSET(AreaRepair, radius, 8);
OA_ASSERT_OFFSET(AreaRepair, base, 12);
OA_ASSERT_OFFSET(AreaRepair, enemies, 16);
OA_ASSERT_OFFSET(AreaRepair, relative, 17);
OA_ASSERT_SIZE(RepairVisit, 20);
OA_ASSERT_OFFSET(RepairVisit, actor, 4);
OA_ASSERT_OFFSET(RepairVisit, rules, 8);
OA_ASSERT_OFFSET(RepairVisit, apply, 12);
OA_ASSERT_OFFSET(RepairVisit, count, 16);

/// Operations on the unit callback chains. Both are required.
struct RebindHooks {
    void* context{};
    /// Removes the receiving node from its unit's list and clears its links.
    void (*detach)(void* context, UnitCallbackNode& node){};
    /// Inserts the receiver at the unit's list head, or clears both links for null.
    void (*attach)(void* context, UnitCallbackNode& node, KingdomsUnit* unit){};
};

/// Repair rules and the operation on each match. A missing operation is fatal.
struct RepairVisitHooks {
    void* context{};
    std::span<const AreaRepair> rules{};
    /// Charges the actor's seat and updates the target's health and fraction.
    /// The last argument is the charge byte. The whole result is ignored.
    int32_t (*repair)(
        void* context, KingdomsUnit& actor, KingdomsUnit& target, float amount, uint8_t charge
    ){};
};

/// The desktop supplies these operations. An unset operation is fatal when needed.
struct DispatchHooks {
    void* context{};
    /// Appends the seat's live selected units in slot order to the empty list.
    /// The caller supplies room for one pointer per unit in the seat window.
    void (*collect)(void* context, UnitList& selected){};
    /// Rebuilds the command panel after the box takes at least one unit.
    void (*refresh_selection)(void* context){};
    /// Toggles the hovered unit, or replaces the selection, and refreshes the panel.
    void (*toggle)(void* context, const OrderGesture& gesture){};
    /// Returns the resting cursor's signed index, zero if absent.
    int32_t (*cursor)(void* context){};
    /// Refreshes the in-game panel after the selection has been cleared.
    void (*show_desktop)(void* context){};
    /// Restores mode one, clears the latch and releases the pending order.
    void (*reset)(void* context, KingdomsGame& game){};
};

/// The match owns the list storage and both random streams. The core supplies
/// clear_selected_units and its record lookup because it owns the unit walk.
struct DispatchEnv {
    KingdomsGame& game;
    const OrderCommandWorld& world;
    const OrderCommandHooks& commands;
    const IssueOrderHooks& issue;
    const DispatchHooks& hooks;
    UnitList& collected;
    UnitList& local_units;
    uint32_t& random_state;
    uint32_t& crt_seed;
    const core::walk::WalkHooks& walk;
    int32_t (&clear_selected_units)(KingdomsGame&, const core::walk::WalkHooks&);
};

/// Rebinds a callback after removing it from its previous unit.
///
/// @param[in,out] node callback whose links change
/// @param[in,out] unit new owner, or null to leave the callback unbound
/// @param hooks unit list operations
/// @quirk A dead or held unit leads to an explicit null binding.
void sim_rebind_if_alive(UnitCallbackNode& node, KingdomsUnit* unit, const RebindHooks& hooks);

/// Tests whether one unit can reclaim another.
///
/// @param actor unit making the attempt
/// @param target unit to reclaim
/// @param definitions table indexed by each unit's definition
/// @return 1 for a reclaimer against a non-capturer outside occupancy state two, otherwise 0
[[nodiscard]] int32_t sim_can_reclaim_target(
    const KingdomsUnit& actor,
    const KingdomsUnit& target,
    std::span<const KingdomsUnitDef> definitions
);

/// Counts a matching unit or gives it a share of the repair.
///
/// @param[in,out] visit actor, rules, pass and number of matches
/// @param[in,out] target unit in the area
/// @param world units and seats indexed by their references
/// @param hooks rule table and repair operation
/// @quirk The type comparison rejects every unit of the actor's type.
/// An unordered build fraction counts as finished.
void sim_visit_repair_target(
    RepairVisit& visit,
    KingdomsUnit& target,
    const OrderCommandWorld& world,
    const RepairVisitHooks& hooks
);

/// Chooses the lowest command code across the selection.
///
/// @param command command word to resolve
/// @param skip_hover nonzero suppresses both the hover lookup and the point
/// @param[in,out] selected scratch space for one pointer per unit of the local seat
/// @param[in,out] env match, command tables and desktop operations
/// @return the least code starting at 19, or 15 for a selectable local unit alone
/// @quirk The last selected unit fills the gap left by removing the hovered unit.
[[nodiscard]] int32_t
sim_best_order_command(uint32_t command, int32_t skip_hover, UnitList selected, DispatchEnv& env);

/// Keeps the order mode armed or resets it.
///
/// @param[in,out] game match whose command flags change
/// @param keep nonzero requests another order unless the latch is locked
/// @param hooks desktop reset operation
void sim_latch_command_bit(KingdomsGame& game, uint32_t keep, const DispatchHooks& hooks);

/// Issues a drag order when the selection accepts it, otherwise selects or clears.
///
/// @param gesture mouse modifiers
/// @param script script word whose low byte is cleared on issue
/// @param[in,out] env match, order stores and desktop operations
void sim_issue_or_select(const OrderGesture& gesture, uint32_t script, DispatchEnv& env);

/// Toggles, issues at the stored point, or clears according to the resting cursor.
///
/// @param gesture mouse modifiers
/// @param script script word whose low byte is cleared on issue
/// @param[in,out] env match, order stores and desktop operations
void sim_dispatch_order_command(const OrderGesture& gesture, uint32_t script, DispatchEnv& env);

/// Issues a plain order at the stored point when the drag is armed.
///
/// @param gesture mouse modifiers
/// @param script saved script word, with its low byte cleared on issue
/// @param[in,out] env match, order stores and desktop operations
void sim_issue_stored_order(const OrderGesture& gesture, uint32_t script, DispatchEnv& env);

/// Damage tables indexed by the weapon's damage reference and by tree links.
struct DamageTables {
    std::span<const KingdomsDamageHeader> headers{};
    std::span<const KingdomsDamageNode> nodes{};
};

/// Finds a weapon's damage for an unsigned key.
///
/// @param weapon weapon with optional damage categories
/// @param key category key
/// @param tables headers and tree nodes
/// @return the full damage word on an exact match, otherwise the unsigned default
[[nodiscard]] uint32_t
sim_map_lookup_or_word(const KingdomsWeapon& weapon, uint32_t key, const DamageTables& tables);

/// Looks up weapon damage by the target unit's damage category.
///
/// @param weapon weapon to query
/// @param unit target, or null
/// @param definitions unit definitions indexed by definition reference
/// @param tables headers and tree nodes
/// @return zero without a target, otherwise the damage for its category
[[nodiscard]] uint32_t sim_lookup_unit_damage(
    const KingdomsWeapon& weapon,
    const KingdomsUnit* unit,
    std::span<const KingdomsUnitDef> definitions,
    const DamageTables& tables
);

/// Looks up weapon damage by the target's definition reference.
///
/// @param weapon weapon to query
/// @param unit target, or null
/// @param tables headers and tree nodes
/// @return zero without a target, otherwise the damage for its definition reference
[[nodiscard]] uint32_t sim_lookup_def_word(
    const KingdomsWeapon& weapon, const KingdomsUnit* unit, const DamageTables& tables
);

} // namespace oa::kingdoms::sim::orders

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.
#pragma once

#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {

/// What a command reads that is not already a field of the match.
///
/// `plain_command_byte` is the byte the command object holds for a plain
/// command: while it is zero a plain command is answered as a selection of a
/// unit or a feature, and while it is nonzero it is answered as an attack, a
/// repair or a move. The match record does not hold it. `sight_words` is the word
/// grid the match's `sight_grid` names, one word per tile, a bit for each
/// seat. `feature_defs` is the table the match's `feature_defs` names and
/// `feature_animations` the animation records its features use. `plots` is
/// the match's row-major map plots. `tables` holds the live units, their
/// definitions and the seats' unit ranges: the unit searches walk them, the
/// repair, build and load tests index them, and `units[slot]` is the unit a
/// carrier slot names. `players` and `weapons` are indexed by the seat and
/// weapon references the units hold.
struct OrderCommandWorld {
    uint8_t plain_command_byte{};
    const uint16_t* sight_words{};
    uint32_t sight_word_count{};
    const KingdomsFeature* feature_defs{};
    uint32_t feature_def_limit{};
    const FeatureAnimGate* feature_animations{};
    std::span<const oa::kingdoms::sim::map::MapPlot> plots{};
    IssueTables tables{};
    const KingdomsPlayer* players{};
    uint32_t player_count{};
    const KingdomsWeapon* weapons{};
    uint32_t weapon_count{};
    oa_ref32 first_player_ref{}; ///< seat reference of players[0]
};

/// Calls these routines make into the rest of the match. None of them changes a
/// record.
///
/// An unset call ends the program and names the call.
///
struct OrderCommandHooks {
    /// Match context passed to every query. Unused by queries with no external state.
    void* context{};
    /// The match's rules (orders.*). Left unset, the orders run as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
    /// Selected weapon. The low byte is a slot of 0, 1 or 2, and the upper
    /// bytes can hold other data. The reach calls take the same value and use
    /// its low byte.
    uint32_t (*selected_weapon)(void* context, const KingdomsUnit& unit){};
    /// Nonzero for a melee weapon, whose attack looks at the feature under the
    /// point.
    uint8_t (*behavior_ground)(void* context, const KingdomsWeapon& weapon){};
    /// Nonzero for a weapon that turns to stone. It refuses a unit that cannot
    /// be turned to stone.
    uint8_t (*behavior_stone)(void* context, const KingdomsWeapon& weapon){};
    /// Nonzero for a weapon that freezes. It refuses a unit that cannot be
    /// frozen.
    uint8_t (*behavior_freeze)(void* context, const KingdomsWeapon& weapon){};
    /// Damage of the weapon against `target`, signed. Above zero, the weapon
    /// accepts the target.
    int32_t (*weapon_accepts)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& target
    ){};
    /// Mana the special weapon asks for, compared with the unit's mana: the
    /// weapon's mana per shot divided by the unit's strength, kept unrounded.
    double (*special_mana_cost)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit
    ){};
    /// Nonzero when a unit that cannot move has `point` in range. Zero refuses
    /// the attack.
    int32_t (*reach_point)(
        void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t weapon_index
    ){};
    /// Nonzero when `point` is inside the weapon's minimum range, which refuses
    /// the attack.
    int32_t (*reach_point_again)(
        void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t weapon_index
    ){};
    /// Nonzero when `target` is inside the weapon's minimum range, which
    /// refuses the attack.
    int32_t (*reach_target)(
        void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t weapon_index
    ){};
    /// Nonzero when the weapon does damage to `target` and has it in range.
    /// Zero refuses the attack.
    int32_t (*reach_target_last)(
        void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t weapon_index
    ){};
    /// Words of the table a definition's `no_target` field names: one bit per
    /// unit type, the bit `type % 32` of word `type / 32`. `stored` is that
    /// field.
    std::span<const uint32_t> (*no_target_words)(void* context, uint32_t stored){};
    /// Build ids the field `build_list_b` of a definition names. `stored` is
    /// that field.
    std::span<const int16_t> (*build_ids)(void* context, uint32_t stored){};
    /// Whether `actor` can repair or carry `target`. Nonzero means it can.
    int32_t (*can_repair)(void* context, const KingdomsUnit& actor, const KingdomsUnit& target){};
    int32_t (*can_load)(void* context, const KingdomsUnit& actor, const KingdomsUnit& target){};
};

/// Reports whether a command with no target and no point is still allowed.
///
/// Command 1 is allowed when the plain-command byte is zero, bits 8 and 0x10
/// of the match's command flags are both set, and a local unit can attack,
/// reclaim, or load. Command 3 is allowed when a local unit can attack.
/// Command 6 is allowed when a local unit can load. Command 12 is allowed
/// when a local unit can reclaim. Any other command is refused. A nonzero
/// search answer is reported as 1.
///
/// @param command command word. Only the low eight bits are read
/// @param game match, for its command flags
/// @param world plain-command byte and the local seat's units
/// @param hooks not read
/// @return 1 when the command is allowed, and 0 when it is refused
int32_t order_command_allowed_without_target(
    uint32_t command,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept;

/// Chooses the order a command becomes for one unit.
///
/// A unit that is not alive, or that is held out of orders, is refused.
/// With neither a target nor a point, the command is refused unless
/// `order_command_allowed_without_target` allows it. The returned values are
/// 1 attack, 2 a dropped weapon, 3 an attack that does not proceed, 5 guard,
/// 6 repair a unit or carry on building it, 7 patrol, 10 resurrect or
/// animate, 11 reclaim, 12 load, 13 transport, 14 move, 15 the player's own
/// finished unit, 16 build, 17 a hostile unit, 18 an allied unit or a matched
/// site, and 19 when the command is refused.
///
/// @param command command word. Only the low eight bits are read
/// @param unit unit that would carry out the order
/// @param target unit under the command, or null
/// @param point world point under the command, or null
/// @param game match record the command reads
/// @param world tables, plots and the plain-command byte
/// @param hooks combat calls and table lookups
/// @return the order id, or 19 when the unit cannot take the command
/// @quirk Command 1 is chosen again as command 3 when the plain-command byte is
///        set, the unit has its first weapon, and the target is hostile.
/// @quirk A build fraction that does not compare ordered with zero still
///        counts as finished, so a fraction that is not a number does too.
int32_t sim_resolve_order_command(
    uint32_t command,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders

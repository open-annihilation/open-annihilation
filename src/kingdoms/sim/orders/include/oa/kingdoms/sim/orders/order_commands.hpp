// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> order_commands_not_implemented = {};

/// What a command reads that is not already a field of the match.
///
/// `plain_stays_move` is the byte that keeps a plain command a move when it
/// is zero. The match record does not hold it. `sight_words` is the word
/// grid the match names. `type_bits` is the table the definition's no-target
/// field selects: one bit per unit type. A zero no-target field ends the
/// program, because the field is followed as that table.
struct OrderCommandWorld {
    uint8_t plain_stays_move{};
    const uint16_t* sight_words{};
    uint32_t sight_word_count{};
    const KingdomsFeature* feature_defs{};
    uint32_t feature_def_limit{};
    const uint32_t* type_bits{};
    uint32_t type_bit_words{};
    const KingdomsUnit* units{};
    uint32_t unit_count{};
    const KingdomsUnitDef* definitions{};
    uint32_t definition_count{};
    const KingdomsPlayer* players{};
    uint32_t player_count{};
    const KingdomsWeapon* weapons{};
    uint32_t weapon_count{};
    const oa::kingdoms::sim::map::MapPlot* features{};
    uint32_t feature_count{};
};

/// Calls these routines make into units that are not declared yet.
///
/// An unset call ends the program and names the call. The issue-orders unit
/// binds the three plain-unit searches. The order-queue unit binds the three
/// feature checks. The features unit binds the cell under a point. The reach
/// unit binds the four reach calls, the special weapon's mana cost, and
/// whether a weapon accepts a target. Each behavior query stands in for a
/// call on the weapon's behavior. The weapon choice and the repair, reclaim,
/// and load answers are orders calls that have no declaration yet.
///
/// A plain-unit search takes no stack argument and the whole register is
/// tested. The load search takes one integer, 0 or 1, and the whole register
/// is tested. A feature check takes the cell, which is null when the lookup
/// found none, and only its low byte is tested. The weapon choice is called
/// on the unit with no stack argument; its low byte is the slot and later
/// reach calls receive the whole register. Each behavior query stands in for
/// the behavior object's call, receives the weapon, takes no stack argument,
/// and only its low byte is tested. The accept call is on the weapon, the
/// stack argument is the target, and the
/// whole register is compared signed with zero. The mana call is on the
/// third weapon, the stack argument is the unit, and the returned float is
/// compared with the unit's mana. Each reach call takes the unit, the point
/// or the target, and the weapon choice's whole register. Repair, reclaim,
/// and load are called on the actor with the target on the stack, and the
/// whole register is tested. None of these calls writes a record.
struct OrderCommandHooks {
    /// Nonzero when the local seat has a unit for a plain attack.
    int32_t (*plain_attack_unit)() = nullptr;
    /// Nonzero when the local seat has a unit for a plain reclaim.
    int32_t (*plain_reclaim_unit)() = nullptr;
    /// Nonzero when the local seat has a unit for a plain load.
    /// `which` is 0 for the load command and 1 for every other command.
    int32_t (*plain_load_unit)(int32_t which) = nullptr;
    /// Feature cell under `point`, or null. The cell is inside `features`.
    /// Bit 0x20 of the high byte of the cell's marks ignores the unit there.
    const oa::kingdoms::sim::map::MapPlot* (*feature_under)(const OrderPoint& point) = nullptr;
    /// Low byte. Nonzero when the feature can be resurrected.
    uint8_t (*feature_resurrectable)(const oa::kingdoms::sim::map::MapPlot* feature) = nullptr;
    /// Low byte. Nonzero when the feature can be animated.
    uint8_t (*feature_animatable)(const oa::kingdoms::sim::map::MapPlot* feature) = nullptr;
    /// Low byte. Nonzero when the feature can be reclaimed.
    uint8_t (*feature_reclaimable)(const oa::kingdoms::sim::map::MapPlot* feature) = nullptr;
    /// Weapon choice. The low byte is a slot of 0, 1 or 2.
    uint32_t (*selected_weapon)(const KingdomsUnit& unit) = nullptr;
    /// Low byte. Nonzero when the attack looks at the feature under the point.
    uint8_t (*behavior_ground)(const KingdomsWeapon& weapon) = nullptr;
    /// Low byte. Nonzero when a unit that cannot be turned to stone is refused.
    uint8_t (*behavior_stone)(const KingdomsWeapon& weapon) = nullptr;
    /// Low byte. Nonzero when a unit that cannot be frozen is refused.
    uint8_t (*behavior_freeze)(const KingdomsWeapon& weapon) = nullptr;
    /// Signed. Above zero, the weapon accepts `target`.
    int32_t (*weapon_accepts)(const KingdomsWeapon& weapon, const KingdomsUnit& target) = nullptr;
    /// Mana the special weapon asks for, compared with the unit's mana.
    float (*special_mana_cost)(const KingdomsWeapon& weapon, const KingdomsUnit& unit) = nullptr;
    /// Nonzero when a standing unit can attack `point`. Zero refuses the attack.
    int32_t (*reach_point)(
        const KingdomsUnit& unit, const OrderPoint* point, uint32_t weapon_index
    ) = nullptr;
    /// Nonzero refuses the standing attack. Zero allows it.
    int32_t (*reach_point_again)(
        const KingdomsUnit& unit, const OrderPoint* point, uint32_t weapon_index
    ) = nullptr;
    /// Nonzero refuses the standing attack on `target`.
    int32_t (*reach_target)(
        const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t weapon_index
    ) = nullptr;
    /// Nonzero allows the standing attack. Zero refuses it.
    int32_t (*reach_target_last)(
        const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t weapon_index
    ) = nullptr;
    /// Nonzero when `actor` can repair `target`.
    int32_t (*can_repair)(const KingdomsUnit& actor, const KingdomsUnit& target) = nullptr;
    /// Nonzero when `actor` can reclaim `target`.
    int32_t (*can_reclaim_unit)(const KingdomsUnit& actor, const KingdomsUnit& target) = nullptr;
    /// Nonzero when `actor` can load `target`.
    int32_t (*can_load)(const KingdomsUnit& actor, const KingdomsUnit& target) = nullptr;
};

/// Reports whether a command with no target and no point is still allowed.
///
/// Command 1 is allowed when the plain-move byte is zero, the drag bit and
/// the right-button bit are both set, and a local unit can attack, reclaim,
/// or load. Command 3 is allowed when a local unit can attack. Command 6 is
/// allowed when a local unit can load. Command 12 is allowed when a local
/// unit can reclaim. Any other command is refused. A nonzero search answer
/// is reported as 1.
///
/// @param command command word. Only the low eight bits are read
/// @param game match, for the drag bit and the right-button bit
/// @param world plain-move byte
/// @param hooks plain-unit searches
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
/// 6 repair or reclaim of a unit, 7 patrol, 10 resurrect or animate, 11
/// reclaim, 12 load, 13 transport, 14 move, 15 the player's own finished
/// unit, 16 build, 17 a hostile unit, 18 an allied unit or a matched site,
/// and 19 when the command is refused.
///
/// @param command command word. Only the low eight bits are read
/// @param unit unit that would carry out the order
/// @param target unit under the command, or null
/// @param point world point under the command, or null
/// @param game match record the command reads
/// @param world tables and the plain-move byte
/// @param hooks calls into units that are not declared yet
/// @return the order id, or 19 when the unit cannot take the command
/// @quirk Command 1 is chosen again as command 3 when the plain-move byte is
///        set, the unit has its first weapon, and the target is hostile.
/// @quirk A build fraction that does not compare ordered with zero still
///        counts as finished, so a fraction that is not a number does too.
/// @quirk The periodic seat keeps its low five bits as the sight-bit shift.
int32_t sim_resolve_order_command(
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::orders

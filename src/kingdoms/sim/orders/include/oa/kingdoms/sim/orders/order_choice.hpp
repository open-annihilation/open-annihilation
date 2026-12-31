// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing the order script for a command.
#pragma once

#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_commands.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {

/// Words, feature definitions, and map cells the choice reads. The caller
/// resolves the match's sight grid, feature-definition table, and cell array.
struct OrderChoiceView {
    const uint16_t* sight{};
    const KingdomsFeature* features{};
    std::span<const oa::kingdoms::sim::map::MapPlot> plots{};
};

/// Calls the choice makes into the rest of the match. An unset call ends the
/// program and names the call. The choice reads map cells from the view.
struct OrderChoiceHooks {
    void* context{};
    /// The match's rules (orders.*). Left unset, the orders run as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};

    /// Script index of an order name. Zero is a real index.
    uint8_t (*script_index)(void* context, const char* name){};

    /// Nonzero when the cell's feature can be resurrected. Only the low byte
    /// counts.
    ///
    /// `plot` may be null. The high bytes of the result are ignored.
    uint32_t (*feature_can_resurrect)(void* context, const oa::kingdoms::sim::map::MapPlot* plot){};

    /// Nonzero when the cell's feature can be animated. Only the low byte
    /// counts.
    ///
    /// `plot` may be null. The high bytes of the result are ignored.
    uint32_t (*feature_can_animate)(void* context, const oa::kingdoms::sim::map::MapPlot* plot){};

    /// Nonzero when the cell's feature can be reclaimed. Only the low byte
    /// counts.
    ///
    /// `plot` may be null. The high bytes of the result are ignored.
    uint32_t (*feature_can_reclaim)(void* context, const oa::kingdoms::sim::map::MapPlot* plot){};

    /// Definition the unit's def reference names.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};

    /// Seat the unit's seat reference names.
    KingdomsPlayer* (*seat_of)(void* context, const KingdomsUnit& unit){};

    /// Weapon a reference names. A reference of zero is not passed here.
    const KingdomsWeapon* (*weapon_of)(void* context, oa_ref32 weapon){};

    /// Words of types this definition will not aim at. A set bit excludes
    /// that type. The choice shifts the target's type index itself.
    const uint32_t* (*excluded_types)(void* context, const KingdomsUnitDef& definition){};

    /// Selected weapon slot. Only the low byte is a slot index.
    uint32_t (*selected_slot)(void* context, const KingdomsUnit& unit){};

    /// Damage of the weapon against the target.
    ///
    /// An air attack accepts any result other than zero, including a negative
    /// one. A ground attack accepts only a result above zero.
    int32_t (*weapon_engages)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& target
    ){};

    /// Nonzero for the behavior of a melee weapon. Only the low byte counts.
    ///
    /// Zero chooses suppress for a friendly target, and chase for an enemy on
    /// the ground. A melee weapon chooses melee. The behavior reference may be
    /// zero.
    uint32_t (*behavior_hold)(void* context, oa_ref32 behavior){};

    /// Nonzero for the behavior of a weapon that turns to stone. Only the low
    /// byte counts.
    ///
    /// Such a weapon refuses a target with the can't-stone flag.
    uint32_t (*behavior_stone)(void* context, oa_ref32 behavior){};

    /// Nonzero for the behavior of a weapon that freezes. Only the low byte
    /// counts.
    ///
    /// Such a weapon refuses a target with the can't-freeze flag.
    uint32_t (*behavior_freeze)(void* context, oa_ref32 behavior){};

    /// Nonzero when the orderer can help build the target.
    int32_t (*can_help_build)(
        void* context, const KingdomsUnit& orderer, const KingdomsUnit& target
    ){};

    /// Nonzero when the orderer can repair the target.
    int32_t (*can_repair)(void* context, const KingdomsUnit& orderer, const KingdomsUnit& target){};

    /// Nonzero when the orderer can take the target as cargo.
    int32_t (*can_load)(void* context, const KingdomsUnit& orderer, const KingdomsUnit& target){};

    /// Nonzero when the local seat has exactly one selected unit that can carry
    /// others.
    ///
    /// `mode` is 1 for a click that may pick a unit up, which leaves out units
    /// with a first weapon, and 0 for a load order.
    int32_t (*local_builders)(void* context, int32_t mode){};

    /// Unit a carrier reference names. A reference of zero is not passed here.
    const KingdomsUnit* (*unit_at)(void* context, oa_ref32 unit){};
};

/// Chooses the script index for a command.
///
/// A unit that is not alive, or that is held, chooses nothing. So does a
/// target in that state. The low byte of `command` selects the order.
/// Commands 11 and 13, and any command above 14, choose nothing. A flying
/// definition chooses the flying script of the same order.
///
/// `assist` is the click mode. Zero is an ordinary click. Any other byte is
/// the assist click, which will not pick a unit up or follow it, and which
/// refuses a finished local builder that is idle or sitting on an airbase.
///
/// When `skip_sight` is zero, a resurrect, animate, or reclaim at a point
/// first requires the periodic seat's bit in the sight word. The cell column
/// is the high half of x, shifted down by 5. The cell row is the high half
/// of z minus the high half of y shifted down by 1, and that difference is
/// then shifted down by 5. A negative cell is out of sight. The periodic
/// seat is masked to five bits before it selects the bit. A nonzero
/// `skip_sight` does not read the grid.
///
/// A click on an enemy with a weapon asks again for the attack command.
/// That attack uses the selected weapon. A ground weapon refuses an air
/// target when the target's low two flag bits are 2, and an air weapon
/// refuses any other target. Below the sea the selected weapon or the
/// second weapon must work in water. A hovering unit at or above the sea
/// refuses a water weapon. An air attack accepts a negative engage result.
/// A ground attack does not.
///
/// @param hooks calls into the script table and combat
/// @param game match whose sight, sea, and map width are read
/// @param view sight words, feature definitions, and map cells
/// @param assist zero for an ordinary click, any other byte for assist
/// @param command order command; only the low byte is read
/// @param unit unit that would carry out the order
/// @param target unit the order is aimed at, or null when there is none
/// @param point world point, or null when the order has no point
/// @param skip_sight nonzero skips the sight test
/// @return the script index, or 0 when no script is chosen
/// @quirk A feature cell of 0xfffe steps back and does not check that the
///        anchor's feature index is below the definition count.
/// @quirk Help and repair of an ally are offered for an ordinary click only
///        when the orderer's seat is empty, its status is not 2, or the
///        command is guard or repair.
[[nodiscard]] uint8_t sim_choose_order_script(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& game,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    uint32_t skip_sight
) noexcept;

} // namespace oa::kingdoms::sim::orders

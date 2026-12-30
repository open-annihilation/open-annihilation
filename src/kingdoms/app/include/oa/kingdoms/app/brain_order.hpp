// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One order a Kingdoms brain asked the match to queue.
#pragma once

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::app {

/// One order, as the shared brain host described it.
///
/// `command` is the script name the match's order table looks up. `detail`
/// is extra text, such as a build type's name. `type` is that type's
/// definition index when the order already resolved it, or -1 when `detail`
/// names it. `defs` is the match's unit definitions. A build names a type
/// the ordered unit's build menu holds: `builder` is that unit's definition
/// and `products` the match's build-menu table its two build-list fields
/// index. A factory order changes the unit's build count through `pieces`,
/// as the build menu does. Pointers need only last for the call.
struct BrainOrderRequest {
    const char* command{};
    const char* detail{};
    int32_t unit_slot{};
    int32_t target_slot{-1};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t value{};
    /// A resolved unit-definition index, or -1 when `detail` names the type.
    int32_t type{-1};
    const KingdomsUnitDef* defs{};
    int def_count{};
    /// The ordered unit's definition. Null refuses every build and special attack.
    const KingdomsUnitDef* builder{};
    /// The match's build-menu table. Empty refuses every build.
    std::span<const uint16_t> products{};
    /// The match's order pieces. Null refuses every factory order.
    sim::orders::OrderPieceEnv* pieces{};
    bool has_point{false};
    bool has_target{false};
};

/// Whether a unit carries the weapon its special attack fires: the weapon it
/// has selected, or else its third.
///
/// @param unit the unit to attack with
/// @param definition the unit's own definition
/// @return true when that weapon is there
[[nodiscard]] bool has_special_weapon(const KingdomsUnit& unit, const KingdomsUnitDef& definition);

/// Queues `order` for `player` on `queue`.
///
/// A seat outside the ten, a slot outside the unit window, a unit that is
/// not that seat's, a command the order table does not know, a special attack
/// of a unit without its weapon, or a build of a type the unit's build menu
/// does not hold is refused. `BuildingBuild` is
/// the build menu's count change: `value` is added to the count, or taken
/// from it when negative, on the kind the build menu picks for the unit.
/// A refused order is not queued. An accepted order is given to the match
/// as it stands. Nothing stores the match's orders for later.
///
/// @param queue the match's order queue
/// @param units the match's units; null refuses the order
/// @param unit_count how many units `units` holds
/// @param player seat index, starting at 0
/// @param order the order the brain asked for
/// @return true when the order was given to the queue
[[nodiscard]] bool issue_brain_order(
    sim::orders::OrderQueueEnv& queue,
    KingdomsUnit* units,
    int unit_count,
    int player,
    const BrainOrderRequest& order
);

} // namespace oa::kingdoms::app

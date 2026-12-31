// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/core/unit.h"

#include <cstdint>

namespace oa::sim::unit_activation {

/// The settings a player gave a unit, which a gift keeps under
/// sharing.keep-unit-states.
struct UnitSettings {
    /// The standing move and fire orders and the cloak order, as they stand
    /// in Unit.flags (OA_UNIT_FLAG_MOVE_ORDER_MASK, OA_UNIT_FLAG_FIRE_ORDER_MASK
    /// and OA_UNIT_FLAG_CLOAK_RUNNING); no other bit is set.
    uint32_t orders{};
    uint8_t state_flags{}; ///< Unit.state_flags: switched on, cloaked
};

/// The Unit.flags bits UnitSettings.orders holds.
inline constexpr uint32_t unit_settings_order_mask =
    OA_UNIT_FLAG_MOVE_ORDER_MASK | OA_UNIT_FLAG_FIRE_ORDER_MASK | OA_UNIT_FLAG_CLOAK_RUNNING;

/// Tells whether both standing orders in a unit's flags are ones a player can give.
///
/// @param flags Unit.flags, or UnitSettings.orders.
/// @return Whether neither the move nor the fire order is the unused fourth value.
[[nodiscard]] constexpr bool standing_orders_valid(uint32_t flags) noexcept {
    return (flags & OA_UNIT_FLAG_MOVE_ORDER_MASK) != OA_UNIT_FLAG_MOVE_ORDER_MASK &&
           (flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) != OA_UNIT_FLAG_FIRE_ORDER_MASK;
}

} // namespace oa::sim::unit_activation

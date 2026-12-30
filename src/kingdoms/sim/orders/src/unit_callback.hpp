// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"

namespace oa::kingdoms::sim::orders::callbacks {

/// Order slots and goal slots each fit in 31 bits even at the largest unit limit.
/// Only a reference in the callback chain carries this bit.
inline constexpr oa_ref32 flying = 0x80000000u;

/// Locates a flying goal's packed link in an occupied slot.
uint8_t* goal_link(const GoalStore* goals, oa_ref32 token) noexcept;

/// Reads a callback from either store by value.
UnitCallbackNode
read(std::span<const KingdomsOrder> orders, const GoalStore* goals, oa_ref32 token) noexcept;

} // namespace oa::kingdoms::sim::orders::callbacks

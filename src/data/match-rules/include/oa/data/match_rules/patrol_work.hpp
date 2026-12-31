// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a patrolling builder looks for, by orders.con-patrol-guard-options, for both games.
#pragma once

#include "oa/data/match_rules.hpp"

namespace oa::data::match_rules {

/// What a builder on patrol looks for. The values are those of the hack's patrol parameters.
enum class PatrolWork : uint8_t {
    reclaim_only, ///< clears features, and neither repairs nor helps
    both,         ///< repairs and helps first, then clears features
    assist_only,  ///< repairs and helps, and clears no features
};

/// Returns what a patrolling builder looks for under its standing move order.
///
/// @param options the match's options
/// @param standing the standing move order: 0 hold position, 1 maneuver, 2 roam
/// @return the choice for that order; both for any other number
[[nodiscard]] constexpr PatrolWork
patrol_work(const OrdersConPatrolGuardOptions& options, uint32_t standing) noexcept {
    switch (standing) {
    case 0:
        return static_cast<PatrolWork>(options.patrol_hold_position);
    case 1:
        return static_cast<PatrolWork>(options.patrol_maneuver);
    case 2:
        return static_cast<PatrolWork>(options.patrol_roam);
    default:
        return PatrolWork::both;
    }
}

} // namespace oa::data::match_rules

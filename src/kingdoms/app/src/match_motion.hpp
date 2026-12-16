// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"

#include <array>

namespace oa::kingdoms::app {

/// Temporary movement view of the local and computer squad tables.
/// The unit windows, orders and navigators are the live match records.
struct MatchFormations {
    using Squads = sim::ai::squads::SquadTable;
    static constexpr std::size_t seats = OA_KINGDOMS_PLAYER_COUNT;
    sim::core::units::UnitEnv& env;
    std::array<Squads, seats>& membership;
    sim::orders::OrderStore& orders;
    std::array<sim::orders::FormationSlots, seats> movement{};

    /// Resolves a live order for both formation scans and builder decisions.
    /// @param ref slot in the match's order store
    /// @return null for an absent or released order
    [[nodiscard]] sim::orders::KingdomsOrder* order(oa_ref32 ref) const {
        return ref && ref < orders.capacity && orders.in_use[ref] ? orders.orders + ref : nullptr;
    }

    /// Resolves local waypoint storage for formation scans and ground searches.
    /// @param ref one-based navigator reference
    /// @return null for remote paths and flyers
    [[nodiscard]] sim::movement::Navigator* waypoint(oa_ref32 ref) const;

    /// Updates the seat tables before the first unit walk of each tick.
    void scan();
};

} // namespace oa::kingdoms::app

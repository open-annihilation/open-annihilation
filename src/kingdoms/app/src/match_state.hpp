// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match storage shared by the battle room and the loader.
#pragma once

#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::kingdoms::app {

/// Keeps references stable from the first seat assignment through simulation.
struct MatchState {
    static constexpr std::size_t max_tail_pad = 6992;
    std::array<uint8_t, sizeof(KingdomsGame) + max_tail_pad> storage{};
    sim::core::phases::CycleSnapshots snapshots{};
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    KingdomsGame& game;
    sim::scenario::mission_state::Mission selected{};
    sim::core::units::UnitEnv env{.game = &game};
    netgame::records::StartRoster roster{};
    netgame::records::RecordSession delivery{game};
    netgame::match_status::ReportTables reports{};

    /// Allocates the game and prepares one player record per seat.
    MatchState();
    MatchState(const MatchState&) = delete;
    MatchState& operator=(const MatchState&) = delete;
};

/// @param units the battle's unit slots
/// @param slot a slot another machine names as a carrier
/// @return true for a unit that is falling: it takes no passenger, which its removal would leave
///         held by an empty slot
[[nodiscard]] inline bool falling_carrier(std::span<const KingdomsUnit> units, uint16_t slot) {
    return slot && slot < units.size() && (units[slot].flags & OA_KINGDOMS_UNIT_DYING);
}

} // namespace oa::kingdoms::app

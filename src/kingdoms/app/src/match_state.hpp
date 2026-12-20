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

} // namespace oa::kingdoms::app

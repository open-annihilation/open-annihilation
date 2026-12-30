// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clock state and load acknowledgements for a local skirmish.
#pragma once

#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::app {

/// The loader has started and owns the match until the gate opens.
inline constexpr uint8_t load_started_bit = 0x01u;

/// Starts the clock and prepares the two acknowledgement lists once per load.
///
/// @param[in,out] game fresh match with seats already chosen
/// @param info player data indexed by each occupied seat's one-based reference
/// @param[out] roster host assignments cleared for the next load
/// @param clock display clock in milliseconds
inline void begin_load(
    KingdomsGame& game,
    const KingdomsPlayerInfo* info,
    netgame::records::StartRoster& roster,
    uint32_t clock
) noexcept {
    namespace tick = sim::core::tick;
    if (game.loaded_gate & load_started_bit)
        return;
    game.last_clock = clock;
    game.tick_iterations = 0;
    game.clock_step = 0;
    game.clock_accum = 0;
    game.sim_tick = 0;
    game.frame_streak = 0;
    game.pause_bit = 0;
    game.behind_seat = 0;
    game.tick_lag = 0;
    game.finish_clock = -1;

    roster = {};
    std::memset(game.block_after_roster_ack, 0, sizeof game.block_after_roster_ack);
    for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = game.players[i];
        game.loaded_ack[i] = seat.occupied && (seat.status == tick::seat_mode_local ||
                                               seat.status == tick::seat_mode_remote);
        if (seat.occupied &&
            (!info || !seat.player_info || seat.player_info > OA_KINGDOMS_PLAYER_RECORD_COUNT))
            netgame::records::not_implemented("loading player info");
        game.roster_ack[i] =
            seat.occupied && (info[seat.player_info - 1].flags_hi & OA_KINGDOMS_INFO_HI_OPEN);
    }
    game.loaded_gate |= load_started_bit;
}

/// Polls the loaded gate in a local match with no file transfer pending.
///
/// @param[in,out] game match whose loader waits for the ready bit
/// @param context match owner passed to send_roster
/// @param send_roster sends the roster and returns nonzero on completion
inline void poll_load(KingdomsGame& game, void* context, uint32_t (*send_roster)(void*)) {
    namespace tick = sim::core::tick;
    if ((game.loaded_gate & tick::loaded_gate_open_bit) ||
        !(game.loaded_gate & OA_KINGDOMS_LOADED_GATE_BIT))
        return;
    if (!send_roster)
        netgame::records::not_implemented("net_send_loaded_and_roster");
    if (send_roster(context))
        game.loaded_gate = static_cast<uint8_t>(
            (game.loaded_gate & ~OA_KINGDOMS_LOADED_GATE_BIT) | tick::loaded_gate_ready_bit
        );
}

} // namespace oa::kingdoms::app

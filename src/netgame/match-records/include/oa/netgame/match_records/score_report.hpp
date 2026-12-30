// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which machine sends a match's scores, which seats are listed, and the
// low 32 bits of a converted total. Both games call this. Each game supplies
// its own record.
#pragma once

#include <cstdint>

namespace oa::netgame::match_records {

/// The match ended. The local winner sends every listed seat, and the report is the last.
inline constexpr int32_t score_event_ended = 7;

/// The session closed. No scores are sent.
inline constexpr int32_t score_event_closed = 8;

/// A score sent during play. The host sends every listed seat, and the report is not the last.
inline constexpr int32_t score_event_interval = 99;

/// Whether this machine sends scores for an event, and whether the report is the last.
struct ScoreDispatch {
    bool send{};
    bool last{};
};

/// A seat is listed when it is occupied or it has built units.
///
/// @param seat the caller's seat
/// @param occupied true when the seat is occupied
/// @param units_built how many units the seat has built
/// @return true when the score report names this seat
template <class Seat, class Occupied, class Built>
constexpr bool score_seat_listed(const Seat& seat, Occupied occupied, Built units_built) {
    return static_cast<bool>(occupied(seat)) || units_built(seat) != 0;
}

/// Interval scores leave from the host. The final report leaves from the local winner.
/// A closed session sends no scores. `last` is set only on the final report.
///
/// @param record the caller's match record
/// @param event the match event
/// @param host_of true when this machine hosts the match
/// @param winner_of true when the local seat is the winner
/// @return whether to send, and whether each sent report is the last
template <class Record, class HostOf, class WinnerOf>
constexpr ScoreDispatch
score_dispatch(const Record& record, int32_t event, HostOf host_of, WinnerOf winner_of) {
    const bool host = static_cast<bool>(host_of(record));
    const bool winner = static_cast<bool>(winner_of(record));
    const bool send =
        (event == score_event_interval && host) || (event == score_event_ended && winner);
    return ScoreDispatch{send, event == score_event_ended};
}

/// Truncates toward zero to a 64-bit integer and keeps the low 32 bits.
/// A value outside that range, and a non-number, gives 0.
///
/// @param value a produced or wasted total
/// @return the low 32 bits of the converted value
inline int32_t truncated_low32(double value) noexcept {
    if (!(value > -9.2233720368547758e18 && value < 9.2233720368547758e18))
        return 0;
    return static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<uint64_t>(static_cast<int64_t>(value)))
    );
}

/// Sends each listed seat when `score_dispatch` says this machine sends.
/// `listed` is true for every index when `seat_count` is already how many seats were listed.
///
/// @param record the caller's match record
/// @param event the match event
/// @param seat_count how many seats to consider, in order
/// @param host_of true when this machine hosts the match
/// @param winner_of true when the local seat is the winner
/// @param listed true when seat `index` is listed
/// @param send delivers seat `index`; the last argument is the report's last flag
template <class Record, class HostOf, class WinnerOf, class Listed, class Send>
void dispatch_score_seats(
    const Record& record,
    int32_t event,
    int32_t seat_count,
    HostOf host_of,
    WinnerOf winner_of,
    Listed listed,
    Send send
) {
    const ScoreDispatch decision = score_dispatch(record, event, host_of, winner_of);
    if (!decision.send)
        return;
    for (int32_t index = 0; index < seat_count; ++index)
        if (listed(record, index))
            send(record, index, decision.last);
}

/// Only the host announces the launch. Start its interval clock after the last player.
///
/// @param host whether the local player hosts the battle
/// @param count how many players the game listed
/// @param settings sends the rules once
/// @param player sends the listed player at the given index
/// @param arm starts the game's score countdown
template <class Settings, class Player, class Arm>
void dispatch_listed_launch(bool host, int32_t count, Settings settings, Player player, Arm arm) {
    if (!host)
        return;
    settings();
    for (int32_t index = 0; index < count; ++index)
        player(index);
    arm();
}

/// Sends every seat in order when this machine sends.
/// `seat_count` is already how many seats were listed.
///
/// @param host true when this machine hosts the match
/// @param winner true when the local seat is the winner
/// @param event the match event
/// @param seat_count how many listed seats, in order
/// @param send delivers seat `index`; the last argument is the report's last flag
template <class Send>
void dispatch_listed_scores(bool host, bool winner, int32_t event, int32_t seat_count, Send send) {
    struct Decision {
        bool host;
        bool winner;
    };

    const Decision decision{host, winner};
    dispatch_score_seats(
        decision,
        event,
        seat_count,
        [](const Decision& row) { return row.host; },
        [](const Decision& row) { return row.winner; },
        [](const Decision&, int32_t) { return true; },
        [&](const Decision&, int32_t index, bool last) { send(index, last); }
    );
}

} // namespace oa::netgame::match_records

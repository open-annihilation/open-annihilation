// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a Kingdoms online match tells the service: its settings and players as
// it starts, and the scores while it is played and when it ends.
#pragma once

#include "oa/kingdoms/app/extension.hpp"

#include <cstdint>

namespace oa::boneyards::kingdoms_report {

/// One seat's figures before they are placed on the score report.
struct ScoreSource {
    uint32_t dpid{};
    int32_t seat{};
    int32_t kills{};
    int32_t losses{};
    uint32_t total_score{};
    int32_t pos_tick{};
    uint32_t peak_units{};
    uint32_t current_units{};
    bool has_pool{};
    double mana_total{};
    double mana_wasted{};
};

/// The score report of one seat. Its fields are this record's.
struct ScoreRecord {
    uint32_t dpid{};
    int32_t kills{};
    int32_t losses{};
    int32_t total_mana{};
    int32_t mana_wasted{};
    int32_t current_units{};
    int32_t peak_units{};
    int32_t score{};
    int32_t total_score{};
    int32_t winner{};

    static constexpr int32_t field_count = 9;

    /// The name of field `index`, in the order the report lists them.
    static const char* field_key(int32_t index) noexcept;

    /// The value of field `index`.
    [[nodiscard]] int32_t field_value(int32_t index) const noexcept;
};

/// Fills one seat's score report.
///
/// `local_winner` is true when this seat is the local seat and the match
/// has cleared the local link. The score is the placement tick divided by
/// 30. Mana keeps the low 32 bits of the pool total converted toward zero,
/// or 0 when the seat has no pool. `current_units` is the seat's Current Units.
///
/// @param source the seat's figures
/// @param local_winner whether this seat is the winner of a finished match
/// @return the report for this seat
[[nodiscard]] ScoreRecord fill_score(const ScoreSource& source, bool local_winner) noexcept;

/// Sends the final score report from the winner's machine.
///
/// A match whose finish clock is set submits the end event. Only the local
/// winner sends, and it sends every listed seat with the report marked last.
/// A loser submits that same event and sends nothing. A match with no result
/// and an abandoned battle submit the closed session and send nothing.
///
/// @param end the battle's end, including the seats read before it was released
/// @return how many reports the session accepted
[[nodiscard]] int32_t send_war_room_scores(const oa::kingdoms::app::WarRoomLaunchEnd& end);

/// Sends the scores of a battle still played, from the host's machine: every
/// listed seat, with no report marked last and no winner.
///
/// @param scores the battle so far
/// @return how many reports the session accepted
[[nodiscard]] int32_t
send_war_room_scores_so_far(const oa::kingdoms::app::WarRoomLaunchEnd& scores);

/// On the host, sends the settings and each listed player, then starts the score clock.
/// On a guest, sends nothing and leaves the clock stopped.
///
/// Every choice between two goes as 1 or 2, except the revealed map and the
/// map's script, which go as 0 or 1.
///
/// @param start the battle's rules and players
/// @return how many requests the session accepted
[[nodiscard]] int32_t send_war_room_battle(const oa::kingdoms::app::WarRoomBattleStart& start);

/// Prints each new request the session has recorded that reports a battle's
/// start, a score or a battle left.
void print_new_battle_reports();

} // namespace oa::boneyards::kingdoms_report

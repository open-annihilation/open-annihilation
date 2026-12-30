// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a Kingdoms online match tells the service (kingdoms_report.hpp).
#include "oa/boneyards/kingdoms_report.hpp"

#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/score_send.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/netgame/match_records/score_report.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iostream>

namespace oa::boneyards::kingdoms_report {
namespace {

constexpr const char* kFieldKeys[ScoreRecord::field_count] = {
    "kills",
    "losses",
    "total_mana",
    "mana_wasted",
    "current_units",
    "peak_units",
    "score",
    "total_score",
    "winner",
};

/// The report's score is the placement tick divided by 30, as an unsigned
/// quantity. A negative tick is the same bit pattern read unsigned.
int32_t reported_time(int32_t pos_tick) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pos_tick) / 30u);
}

/// The low 32 bits of a pool total converted toward zero. No pool is zero,
/// which the caller stores without calling this.
int32_t reported_mana(double value) noexcept {
    return oa::netgame::match_records::truncated_low32(value);
}

ScoreSource source_of(const oa::kingdoms::app::WarRoomScoreSeat& seat) noexcept {
    ScoreSource source{};
    source.dpid = seat.dpid;
    source.seat = seat.seat;
    source.kills = seat.kills;
    source.losses = seat.losses;
    source.total_score = seat.total_score;
    source.pos_tick = seat.pos_tick;
    source.peak_units = seat.peak_units;
    source.current_units = seat.current_units;
    source.has_pool = seat.has_pool != 0;
    source.mana_total = seat.mana_total;
    source.mana_wasted = seat.mana_wasted;
    return source;
}

} // namespace

const char* ScoreRecord::field_key(int32_t index) noexcept {
    return kFieldKeys[index];
}

int32_t ScoreRecord::field_value(int32_t index) const noexcept {
    switch (index) {
    case 0:
        return kills;
    case 1:
        return losses;
    case 2:
        return total_mana;
    case 3:
        return mana_wasted;
    case 4:
        return current_units;
    case 5:
        return peak_units;
    case 6:
        return score;
    case 7:
        return total_score;
    default:
        return winner;
    }
}

ScoreRecord fill_score(const ScoreSource& source, bool local_winner) noexcept {
    ScoreRecord record{};
    record.dpid = source.dpid;
    record.kills = source.kills;
    record.losses = source.losses;
    record.total_mana = source.has_pool ? reported_mana(source.mana_total) : 0;
    record.mana_wasted = source.has_pool ? reported_mana(source.mana_wasted) : 0;
    record.current_units = static_cast<int32_t>(source.current_units);
    record.peak_units = static_cast<int32_t>(source.peak_units);
    record.score = reported_time(source.pos_tick);
    record.total_score = static_cast<int32_t>(source.total_score);
    record.winner = local_winner ? 1 : 0;
    return record;
}

namespace {

/// Seats filled for one submission, and how many the session accepted.
struct ScoreSend {
    const oa::kingdoms::app::WarRoomLaunchEnd* end{};
    ScoreRecord records[oa::kingdoms::app::war_room_score_seats]{};
    int32_t count{};
    bool host{};
    bool local_winner{};
    int32_t sent{};
};

/// Lists the seats a score report names and marks the local winner on the final report.
int32_t fill_listed(
    void* context, oa::kingdoms::netgame::match_status::ReportTables&, uint8_t, uint8_t final_report
) {
    auto& send = *static_cast<ScoreSend*>(context);
    const auto& end = *send.end;
    send.count = 0;
    send.local_winner = false;
    const bool cleared = final_report != 0 && (end.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0;
    const int32_t count = end.seat_count < oa::kingdoms::app::war_room_score_seats
                              ? end.seat_count
                              : oa::kingdoms::app::war_room_score_seats;
    for (int32_t index = 0; index < count; ++index) {
        const auto& seat = end.seats[index];
        if (!oa::netgame::match_records::score_seat_listed(
                seat,
                [](const oa::kingdoms::app::WarRoomScoreSeat& row) { return row.occupied != 0; },
                [](const oa::kingdoms::app::WarRoomScoreSeat& row) { return row.peak_units; }
            ))
            continue;
        const bool mine = seat.seat == static_cast<int32_t>(end.local_seat);
        const bool winner = cleared && mine;
        if (winner)
            send.local_winner = true;
        send.records[send.count] = fill_score(source_of(seat), winner);
        ++send.count;
    }
    return send.count;
}

/// Fills the scores, then sends them when this machine is the one that reports.
uint32_t submit_scores(void* context, int32_t event, uint8_t routes) {
    auto& send = *static_cast<ScoreSend*>(context);
    oa::kingdoms::netgame::match_status::ReportTables tables{};
    const uint8_t final_report = event == oa::netgame::match_records::score_event_ended ? 1 : 0;
    (void)fill_listed(context, tables, 0, final_report);
    if ((routes & 1) == 0)
        return 0;

    oa::netgame::match_records::dispatch_listed_scores(
        send.host, send.local_winner, event, send.count, [&](int32_t index, bool last) {
            const auto& end = *send.end;
            if (score_send::send_score_report(end.area_id, end.game_id, last, send.records[index]))
                ++send.sent;
        }
    );
    return static_cast<uint32_t>(send.sent);
}

int32_t submit(const oa::kingdoms::app::WarRoomLaunchEnd& end, int32_t event, bool host) {
    if (end.game_id == nullptr || end.game_id[0] == '\0')
        return 0;
    ScoreSend send{};
    send.end = &end;
    send.host = host;
    oa::kingdoms::netgame::match_status::ReportTables tables{};
    tables.active = 1;
    oa::kingdoms::netgame::match_status::ReportHooks hooks{};
    hooks.context = &send;
    hooks.fill = fill_listed;
    hooks.submit = submit_scores;
    return static_cast<int32_t>(
        oa::kingdoms::netgame::match_status::net_submit_match_report(tables, event, 3, hooks)
    );
}

} // namespace

int32_t send_war_room_scores(const oa::kingdoms::app::WarRoomLaunchEnd& end) {
    namespace records = oa::netgame::match_records;
    const int32_t event =
        end.finish_clock >= 0 ? records::score_event_ended : records::score_event_closed;
    return submit(end, event, false);
}

int32_t send_war_room_scores_so_far(const oa::kingdoms::app::WarRoomLaunchEnd& scores) {
    return submit(scores, oa::netgame::match_records::score_event_interval, true);
}

int32_t send_war_room_battle(const oa::kingdoms::app::WarRoomBattleStart& start) {
    if (start.game_id == nullptr || start.game_id[0] == '\0')
        return 0;
    using score_send::ScoreField;
    const auto one_or_two = [](bool two) { return two ? 2 : 1; };
    const int32_t players =
        std::clamp(start.player_count, 0, oa::kingdoms::app::war_room_score_seats);
    const ScoreField settings[] = {
        {"lockOptions", start.lock_options},
        {.key = "mission", .text = start.mission != nullptr ? start.mission : ""},
        {"playerlimit", start.player_limit},
        {"playercount", players},
        {"max_units", start.max_units},
        {"deathopt", one_or_two(!start.monarch_death)},
        // At Play the fog flag is still clear. The report sends its inverse.
        {"los", 1},
        {"location", one_or_two(start.random_start)},
        {"watching", one_or_two(start.watching)},
        {"tournament", start.tournament},
        {"use_script", start.map_script ? 1 : 0},
        {"map_revealed", start.map_revealed ? 1 : 0},
    };
    int32_t sent = 0;
    oa::netgame::match_records::dispatch_listed_launch(
        start.hosting,
        players,
        [&] {
            if (score_send::send_settings_fields(start.area_id, start.game_id, settings))
                ++sent;
        },
        [&](int32_t index) {
            const auto& player = start.players[index];
            const ScoreField fields[] = {
                {.key = "allegiance", .text = player.side != nullptr ? player.side : ""},
                {"team", player.team},
            };
            if (score_send::send_player_fields(
                    start.area_id,
                    start.game_id,
                    player.dpid,
                    player.name != nullptr ? player.name : "",
                    fields
                ))
                ++sent;
        },
        [&] {
            if (start.start_score_clock != nullptr)
                start.start_score_clock(start.clock_context);
        }
    );
    return sent;
}

void print_new_battle_reports() {
    static std::size_t printed = 0;
    oa::boneyards::ReplaySent sent{};
    for (; oa::boneyards::rover_replay_sent(printed, &sent); ++printed) {
        if (sent.request != oa::boneyards::ReplayRequest::record)
            continue;
        const auto holds = [&](const char* command) {
            return std::strstr(sent.text, command) != nullptr;
        };
        const char* what = holds("<S:command=score_report>") ? "score report "
                           : holds("<S:command=game_settings>") || holds("<S:command=player_info>")
                               ? "battle start "
                           : holds("<S:command=left_game>") ? "battle left "
                                                            : nullptr;
        if (what != nullptr)
            std::cout << "Kingdoms war room launch: " << what << sent.text << '\n' << std::flush;
    }
}

} // namespace oa::boneyards::kingdoms_report

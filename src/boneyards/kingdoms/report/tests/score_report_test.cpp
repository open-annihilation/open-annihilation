// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The figures one seat's score report carries, and which machine sends them.
#include "oa/boneyards/kingdoms_report.hpp"

#include "oa/boneyards/rover_calls.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/netgame/match_records/score_report.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

// The program's score fill. The test reads the bytes it wrote.
// Reference cases, generated: set qmsxzyrhhg, 4 cases. Do not edit by hand.
enum FillScoreReportBuffer : int8_t {
    fill_score_report_game,
    fill_score_report_info,
    fill_score_report_pool,
    fill_score_report_player_slots,
    fill_score_report_player_report,
    fill_score_report_members,
    fill_score_report_mates,
    fill_score_report_board_slots,
    fill_score_report_board,
    fill_score_report_line_ptrs,
    fill_score_report_lines
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillScoreReportRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillScoreReportCase {
    const char* name{};
    uint32_t full{};
    uint32_t final_report{};
    uint32_t game_occupied{};
    int32_t game_dpid{};
    FillScoreReportRef game_info{};
    int16_t game_kills{};
    int16_t game_losses{};
    uint32_t game_total_score{};
    uint32_t game_pos_tick{};
    uint32_t game_units_built{};
    uint16_t game_current_units{};
    FillScoreReportRef game_pool{};
    uint8_t game_local_seat{};
    uint8_t game_link{};
    uint8_t info_side{};
    uint8_t info_team{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    FillScoreReportRef player_slots_slot0{};
    FillScoreReportRef player_report_members{};
    FillScoreReportRef player_report_mates{};
    FillScoreReportRef board_slots_slot0{};
    FillScoreReportRef board_lines{};
    FillScoreReportRef line_ptrs_units{};
    FillScoreReportRef line_ptrs_kills{};
    FillScoreReportRef line_ptrs_losses{};
    FillScoreReportRef line_ptrs_time{};
    FillScoreReportRef line_ptrs_winner{};
    FillScoreReportRef line_ptrs_mana{};
    FillScoreReportRef line_ptrs_excess{};
    FillScoreReportRef line_ptrs_current{};
    FillScoreReportRef line_ptrs_peak{};
    FillScoreReportRef game_ptr{};
    FillScoreReportRef player_slots_ptr{};
    FillScoreReportRef board_slots_ptr{};
    int32_t result{};
    /// Index into fill_score_report_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FillScoreReportCase fill_score_report_cases[] = {
    {"no seats",
     0u,
     0u,
     0u,
     0,
     {-1, 0},
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0x0000000000000000ull,
     0x0000000000000000ull,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {fill_score_report_game, 0},
     {fill_score_report_player_slots, 0},
     {fill_score_report_board_slots, 0},
     0,
     0,
     0},
    {"left with units",
     0u,
     0u,
     0u,
     11,
     {fill_score_report_info, 0},
     4,
     -1,
     80u,
     300u,
     7u,
     5u,
     {fill_score_report_pool, 0},
     0u,
     0u,
     1u,
     4u,
     0x4025cccccccccccdull,
     0xbff3333333333333ull,
     {fill_score_report_player_report, 0},
     {fill_score_report_members, 0},
     {fill_score_report_mates, 0},
     {fill_score_report_board, 0},
     {fill_score_report_line_ptrs, 0},
     {fill_score_report_lines, 0},
     {fill_score_report_lines, 8},
     {fill_score_report_lines, 16},
     {fill_score_report_lines, 24},
     {fill_score_report_lines, 32},
     {fill_score_report_lines, 40},
     {fill_score_report_lines, 48},
     {fill_score_report_lines, 56},
     {fill_score_report_lines, 64},
     {fill_score_report_game, 0},
     {fill_score_report_player_slots, 0},
     {fill_score_report_board_slots, 0},
     1,
     0,
     52},
    {"local winner",
     0u,
     1u,
     0u,
     11,
     {fill_score_report_info, 0},
     4,
     -1,
     80u,
     300u,
     7u,
     5u,
     {fill_score_report_pool, 0},
     0u,
     4u,
     1u,
     4u,
     0x4025cccccccccccdull,
     0xbff3333333333333ull,
     {fill_score_report_player_report, 0},
     {fill_score_report_members, 0},
     {fill_score_report_mates, 0},
     {fill_score_report_board, 0},
     {fill_score_report_line_ptrs, 0},
     {fill_score_report_lines, 0},
     {fill_score_report_lines, 8},
     {fill_score_report_lines, 16},
     {fill_score_report_lines, 24},
     {fill_score_report_lines, 32},
     {fill_score_report_lines, 40},
     {fill_score_report_lines, 48},
     {fill_score_report_lines, 56},
     {fill_score_report_lines, 64},
     {fill_score_report_game, 0},
     {fill_score_report_player_slots, 0},
     {fill_score_report_board_slots, 0},
     1,
     52,
     53},
    {"wide mana and tick",
     0u,
     0u,
     0u,
     -1,
     {fill_score_report_info, 0},
     0,
     0,
     0u,
     4294967295u,
     1u,
     0u,
     {fill_score_report_pool, 0},
     0u,
     0u,
     0u,
     4u,
     0x41e0000000000000ull,
     0xc1e0000000200000ull,
     {fill_score_report_player_report, 0},
     {fill_score_report_members, 0},
     {fill_score_report_mates, 0},
     {fill_score_report_board, 0},
     {fill_score_report_line_ptrs, 0},
     {fill_score_report_lines, 0},
     {fill_score_report_lines, 8},
     {fill_score_report_lines, 16},
     {fill_score_report_lines, 24},
     {fill_score_report_lines, 32},
     {fill_score_report_lines, 40},
     {fill_score_report_lines, 48},
     {fill_score_report_lines, 56},
     {fill_score_report_lines, 64},
     {fill_score_report_game, 0},
     {fill_score_report_player_slots, 0},
     {fill_score_report_board_slots, 0},
     1,
     105,
     47},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillScoreReportChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillScoreReportChange fill_score_report_changes[] = {
    {fill_score_report_player_report, 0, 0x58},  {fill_score_report_player_report, 1, 0x34},
    {fill_score_report_player_report, 3, 0x38},  {fill_score_report_player_report, 4, 0x0b},
    {fill_score_report_player_report, 8, 0x01},  {fill_score_report_player_report, 12, 0x58},
    {fill_score_report_player_report, 13, 0x41}, {fill_score_report_player_report, 15, 0x38},
    {fill_score_report_player_report, 24, 0x04}, {fill_score_report_board, 0, 0x50},
    {fill_score_report_board, 4, 0x09},          {fill_score_report_lines, 0, 0x10},
    {fill_score_report_lines, 1, 0x9d},          {fill_score_report_lines, 2, 0xe3},
    {fill_score_report_lines, 4, 0x07},          {fill_score_report_lines, 8, 0x10},
    {fill_score_report_lines, 9, 0xed},          {fill_score_report_lines, 10, 0xb9},
    {fill_score_report_lines, 12, 0x04},         {fill_score_report_lines, 16, 0x10},
    {fill_score_report_lines, 17, 0xb4},         {fill_score_report_lines, 18, 0xa9},
    {fill_score_report_lines, 20, 0xff},         {fill_score_report_lines, 21, 0xff},
    {fill_score_report_lines, 22, 0xff},         {fill_score_report_lines, 23, 0xff},
    {fill_score_report_lines, 24, 0x10},         {fill_score_report_lines, 25, 0x4d},
    {fill_score_report_lines, 26, 0x9e},         {fill_score_report_lines, 28, 0x0a},
    {fill_score_report_lines, 32, 0x10},         {fill_score_report_lines, 33, 0x3f},
    {fill_score_report_lines, 34, 0xa3},         {fill_score_report_lines, 40, 0x10},
    {fill_score_report_lines, 41, 0xc6},         {fill_score_report_lines, 42, 0x8f},
    {fill_score_report_lines, 44, 0x0a},         {fill_score_report_lines, 48, 0x10},
    {fill_score_report_lines, 49, 0xd0},         {fill_score_report_lines, 50, 0xb6},
    {fill_score_report_lines, 52, 0xff},         {fill_score_report_lines, 53, 0xff},
    {fill_score_report_lines, 54, 0xff},         {fill_score_report_lines, 55, 0xff},
    {fill_score_report_lines, 56, 0x10},         {fill_score_report_lines, 57, 0xe5},
    {fill_score_report_lines, 58, 0xb8},         {fill_score_report_lines, 60, 0x05},
    {fill_score_report_lines, 64, 0x10},         {fill_score_report_lines, 65, 0xb5},
    {fill_score_report_lines, 66, 0xd5},         {fill_score_report_lines, 68, 0x07},
    {fill_score_report_player_report, 0, 0x58},  {fill_score_report_player_report, 1, 0x34},
    {fill_score_report_player_report, 3, 0x38},  {fill_score_report_player_report, 4, 0x0b},
    {fill_score_report_player_report, 8, 0x01},  {fill_score_report_player_report, 12, 0x58},
    {fill_score_report_player_report, 13, 0x41}, {fill_score_report_player_report, 15, 0x38},
    {fill_score_report_player_report, 24, 0x04}, {fill_score_report_board, 0, 0x50},
    {fill_score_report_board, 4, 0x09},          {fill_score_report_lines, 0, 0x10},
    {fill_score_report_lines, 1, 0x9d},          {fill_score_report_lines, 2, 0xe3},
    {fill_score_report_lines, 4, 0x07},          {fill_score_report_lines, 8, 0x10},
    {fill_score_report_lines, 9, 0xed},          {fill_score_report_lines, 10, 0xb9},
    {fill_score_report_lines, 12, 0x04},         {fill_score_report_lines, 16, 0x10},
    {fill_score_report_lines, 17, 0xb4},         {fill_score_report_lines, 18, 0xa9},
    {fill_score_report_lines, 20, 0xff},         {fill_score_report_lines, 21, 0xff},
    {fill_score_report_lines, 22, 0xff},         {fill_score_report_lines, 23, 0xff},
    {fill_score_report_lines, 24, 0x10},         {fill_score_report_lines, 25, 0x4d},
    {fill_score_report_lines, 26, 0x9e},         {fill_score_report_lines, 28, 0x0a},
    {fill_score_report_lines, 32, 0x10},         {fill_score_report_lines, 33, 0x3f},
    {fill_score_report_lines, 34, 0xa3},         {fill_score_report_lines, 36, 0x01},
    {fill_score_report_lines, 40, 0x10},         {fill_score_report_lines, 41, 0xc6},
    {fill_score_report_lines, 42, 0x8f},         {fill_score_report_lines, 44, 0x0a},
    {fill_score_report_lines, 48, 0x10},         {fill_score_report_lines, 49, 0xd0},
    {fill_score_report_lines, 50, 0xb6},         {fill_score_report_lines, 52, 0xff},
    {fill_score_report_lines, 53, 0xff},         {fill_score_report_lines, 54, 0xff},
    {fill_score_report_lines, 55, 0xff},         {fill_score_report_lines, 56, 0x10},
    {fill_score_report_lines, 57, 0xe5},         {fill_score_report_lines, 58, 0xb8},
    {fill_score_report_lines, 60, 0x05},         {fill_score_report_lines, 64, 0x10},
    {fill_score_report_lines, 65, 0xb5},         {fill_score_report_lines, 66, 0xd5},
    {fill_score_report_lines, 68, 0x07},         {fill_score_report_player_report, 0, 0x58},
    {fill_score_report_player_report, 1, 0x34},  {fill_score_report_player_report, 3, 0x38},
    {fill_score_report_player_report, 8, 0x01},  {fill_score_report_player_report, 12, 0x78},
    {fill_score_report_player_report, 13, 0x40}, {fill_score_report_player_report, 15, 0x38},
    {fill_score_report_player_report, 24, 0x04}, {fill_score_report_board, 4, 0x09},
    {fill_score_report_lines, 0, 0x10},          {fill_score_report_lines, 1, 0x9d},
    {fill_score_report_lines, 2, 0xe3},          {fill_score_report_lines, 4, 0x01},
    {fill_score_report_lines, 8, 0x10},          {fill_score_report_lines, 9, 0xed},
    {fill_score_report_lines, 10, 0xb9},         {fill_score_report_lines, 16, 0x10},
    {fill_score_report_lines, 17, 0xb4},         {fill_score_report_lines, 18, 0xa9},
    {fill_score_report_lines, 24, 0x10},         {fill_score_report_lines, 25, 0x4d},
    {fill_score_report_lines, 26, 0x9e},         {fill_score_report_lines, 28, 0x88},
    {fill_score_report_lines, 29, 0x88},         {fill_score_report_lines, 30, 0x88},
    {fill_score_report_lines, 31, 0x08},         {fill_score_report_lines, 32, 0x10},
    {fill_score_report_lines, 33, 0x3f},         {fill_score_report_lines, 34, 0xa3},
    {fill_score_report_lines, 40, 0x10},         {fill_score_report_lines, 41, 0xc6},
    {fill_score_report_lines, 42, 0x8f},         {fill_score_report_lines, 47, 0x80},
    {fill_score_report_lines, 48, 0x10},         {fill_score_report_lines, 49, 0xd0},
    {fill_score_report_lines, 50, 0xb6},         {fill_score_report_lines, 52, 0xff},
    {fill_score_report_lines, 53, 0xff},         {fill_score_report_lines, 54, 0xff},
    {fill_score_report_lines, 55, 0x7f},         {fill_score_report_lines, 56, 0x10},
    {fill_score_report_lines, 57, 0xe5},         {fill_score_report_lines, 58, 0xb8},
    {fill_score_report_lines, 64, 0x10},         {fill_score_report_lines, 65, 0xb5},
    {fill_score_report_lines, 66, 0xd5},         {fill_score_report_lines, 68, 0x01},
};

// End of reference cases qmsxzyrhhg.
int32_t changed_word(const FillScoreReportCase& row, int8_t buffer, uint32_t offset) {
    uint32_t word = 0;
    for (uint32_t index = 0; index < row.change_count; ++index) {
        const FillScoreReportChange& change = fill_score_report_changes[row.first_change + index];
        if (change.buffer != buffer || change.offset < offset || change.offset >= offset + 4)
            continue;
        word |= static_cast<uint32_t>(change.value) << ((change.offset - offset) * 8);
    }
    return static_cast<int32_t>(word);
}

double recorded_double(uint64_t bits) {
    double value = 0.0;
    static_assert(sizeof value == sizeof bits);
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

/// Line values sit four bytes after each line the recording names.
struct RecordedScore {
    int32_t units{};
    int32_t kills{};
    int32_t losses{};
    int32_t time{};
    int32_t winner{};
    int32_t mana{};
    int32_t excess{};
    int32_t current{};
    int32_t peak{};
    int32_t total{};
};

RecordedScore recorded_score(const FillScoreReportCase& row) {
    RecordedScore score{};
    score.units = changed_word(row, fill_score_report_lines, 4);
    score.kills = changed_word(row, fill_score_report_lines, 12);
    score.losses = changed_word(row, fill_score_report_lines, 20);
    score.time = changed_word(row, fill_score_report_lines, 28);
    score.winner = changed_word(row, fill_score_report_lines, 36);
    score.mana = changed_word(row, fill_score_report_lines, 44);
    score.excess = changed_word(row, fill_score_report_lines, 52);
    score.current = changed_word(row, fill_score_report_lines, 60);
    score.peak = changed_word(row, fill_score_report_lines, 68);
    score.total = changed_word(row, fill_score_report_board, 0);
    return score;
}

void check_fill_matches(const FillScoreReportCase& row, bool local_winner) {
    using oa::boneyards::kingdoms_report::ScoreSource;
    using oa::boneyards::kingdoms_report::fill_score;
    const RecordedScore wrote = recorded_score(row);
    ScoreSource source{};
    source.dpid = static_cast<uint32_t>(row.game_dpid);
    source.kills = row.game_kills;
    source.losses = row.game_losses;
    source.total_score = row.game_total_score;
    source.pos_tick = static_cast<int32_t>(row.game_pos_tick);
    source.peak_units = row.game_units_built;
    source.current_units = row.game_current_units;
    source.has_pool = row.game_pool.buffer == fill_score_report_pool;
    source.mana_total = recorded_double(row.pool_total);
    source.mana_wasted = recorded_double(row.pool_wasted);
    const auto filled = fill_score(source, local_winner);
    OA_CHECK(filled.kills == wrote.kills);
    OA_CHECK(filled.losses == wrote.losses);
    OA_CHECK(filled.total_mana == wrote.mana);
    OA_CHECK(filled.mana_wasted == wrote.excess);
    OA_CHECK(filled.current_units == wrote.current);
    OA_CHECK(filled.peak_units == wrote.peak);
    OA_CHECK(filled.score == wrote.time);
    OA_CHECK(filled.total_score == static_cast<int32_t>(wrote.total));
    OA_CHECK(filled.winner == wrote.winner);
}

void check_recorded() {
    OA_CHECK(fill_score_report_cases[0].result == 0);
    OA_CHECK(fill_score_report_cases[0].change_count == 0);

    const FillScoreReportCase& left = fill_score_report_cases[1];
    OA_CHECK(left.result == 1);
    OA_CHECK(std::string(left.name) == "left with units");
    const RecordedScore left_score = recorded_score(left);
    OA_CHECK(left_score.units == 7);
    OA_CHECK(left_score.kills == 4);
    OA_CHECK(left_score.losses == -1);
    OA_CHECK(left_score.time == 10);
    OA_CHECK(left_score.winner == 0);
    OA_CHECK(left_score.mana == 10);
    OA_CHECK(left_score.excess == -1);
    OA_CHECK(left_score.current == 5);
    OA_CHECK(left_score.peak == 7);
    OA_CHECK(left_score.total == 80);
    check_fill_matches(left, false);

    const FillScoreReportCase& winner = fill_score_report_cases[2];
    OA_CHECK(winner.result == 1);
    OA_CHECK(recorded_score(winner).winner == 1);
    OA_CHECK(recorded_score(winner).time == 10);
    OA_CHECK(recorded_score(winner).mana == 10);
    check_fill_matches(winner, true);

    const FillScoreReportCase& wide = fill_score_report_cases[3];
    OA_CHECK(wide.result == 1);
    const RecordedScore wide_score = recorded_score(wide);
    OA_CHECK(wide_score.time == 143165576);
    OA_CHECK(wide_score.mana == static_cast<int32_t>(0x80000000u));
    OA_CHECK(wide_score.excess == 2147483647);
    OA_CHECK(wide_score.units == 1);
    OA_CHECK(wide_score.peak == 1);
    OA_CHECK(wide_score.winner == 0);
    OA_CHECK(wide_score.current == 0);
    check_fill_matches(wide, false);
}

void check_decision() {
    using oa::netgame::match_records::dispatch_score_seats;
    using oa::netgame::match_records::score_dispatch;
    using oa::netgame::match_records::score_event_closed;
    using oa::netgame::match_records::score_event_ended;
    using oa::netgame::match_records::score_event_interval;
    using oa::netgame::match_records::score_seat_listed;

    struct Facts {
        bool host;
        bool winner;
    };

    const auto decide = [](bool host, bool winner, int32_t event) {
        const Facts facts{host, winner};
        return score_dispatch(
            facts,
            event,
            [](const Facts& row) { return row.host; },
            [](const Facts& row) { return row.winner; }
        );
    };
    const auto ended_winner = decide(false, true, score_event_ended);
    OA_CHECK(ended_winner.send);
    OA_CHECK(ended_winner.last);
    OA_CHECK(!decide(true, false, score_event_ended).send);
    OA_CHECK(!decide(false, false, score_event_closed).send);
    OA_CHECK(!decide(false, false, score_event_closed).last);
    const auto interval = decide(true, false, score_event_interval);
    OA_CHECK(interval.send);
    OA_CHECK(!interval.last);
    OA_CHECK(!decide(false, true, score_event_interval).send);

    struct Seat {
        int occupied;
        int built;
    };

    const auto listed = [](Seat seat) {
        return score_seat_listed(
            seat, [](Seat row) { return row.occupied != 0; }, [](Seat row) { return row.built; }
        );
    };
    OA_CHECK(listed(Seat{1, 0}));
    OA_CHECK(listed(Seat{0, 4}));
    OA_CHECK(!listed(Seat{0, 0}));

    const Facts winner{false, true};
    const int present[] = {1, 0, 1};
    std::vector<int32_t> sent;
    dispatch_score_seats(
        winner,
        score_event_ended,
        3,
        [](const Facts& row) { return row.host; },
        [](const Facts& row) { return row.winner; },
        [&](const Facts&, int32_t index) { return present[index] != 0; },
        [&](const Facts&, int32_t index, bool last) {
            OA_CHECK(last);
            sent.push_back(index);
        }
    );
    OA_CHECK(sent.size() == 2);
    OA_CHECK(sent[0] == 0);
    OA_CHECK(sent[1] == 2);

    sent.clear();
    dispatch_score_seats(
        Facts{false, false},
        score_event_ended,
        3,
        [](const Facts& row) { return row.host; },
        [](const Facts& row) { return row.winner; },
        [](const Facts&, int32_t) { return true; },
        [&](const Facts&, int32_t index, bool) { sent.push_back(index); }
    );
    OA_CHECK(sent.empty());
}

std::string sent_text(std::size_t from, int32_t index) {
    oa::boneyards::ReplaySent sent{};
    if (!oa::boneyards::rover_replay_sent(from + static_cast<std::size_t>(index), &sent))
        return {};
    if (sent.request != oa::boneyards::ReplayRequest::record)
        return {};
    return sent.text;
}

/// Sends a battle's start, and returns the requests it made.
std::vector<std::string> told_of(const oa::kingdoms::app::WarRoomBattleStart& start) {
    const std::size_t from = oa::boneyards::rover_replay_sent_count();
    const int32_t sent = oa::boneyards::kingdoms_report::send_war_room_battle(start);
    oa::boneyards::rover_call_pump_events();
    std::vector<std::string> texts;
    for (int32_t index = 0; index < sent; ++index)
        texts.push_back(sent_text(from, index));
    OA_CHECK(oa::boneyards::rover_replay_sent_count() == from + texts.size());
    return texts;
}

/// The settings and the players of a battle that starts. The texts are the
/// original's own requests, recorded as its host pressed Play: once with the
/// battle room as it opens, once with the choices changed.
void check_battle_start() {
    oa::kingdoms::app::WarRoomBattleStart start{};
    int starts = 0;
    start.clock_context = &starts;
    start.start_score_clock = [](void* context) { ++*static_cast<int*>(context); };
    start.hosting = true;
    start.area_id = 15;
    start.game_id = "0c0ffee0d15eb066";
    start.mission = " adamantine gate";
    start.player_limit = 4;
    start.max_units = 251;
    start.random_start = true;
    start.watching = true;
    start.map_revealed = true;
    start.player_count = 2;
    start.players[0] = {0x13639f99, "nell", "TAROS", 1};
    start.players[1] = {0x13639f9b, "mara", "ARAMON", 0};
    const std::vector<std::string> changed = told_of(start);
    OA_CHECK(starts == 1);
    OA_CHECK(
        changed ==
        (std::vector<std::string>{
            "{[GameManager<U:area_id=f><S:command=game_settings><I:deathopt=2>"
            "<S:game_id=0c0ffee0d15eb066><I:location=2><I:lockOptions=0><I:los=1>"
            "<I:map_revealed=1><I:max_units=251><S:mission= adamantine gate><I:playercount=2>"
            "<I:playerlimit=4><I:tournament=0><I:use_script=0><I:watching=2>]}",
            "{[GameManager<S:allegiance=TAROS><U:area_id=f><S:command=player_info>"
            "<U:dpid=13639f99><S:game_id=0c0ffee0d15eb066><S:name=nell><I:team=1>]}",
            "{[GameManager<S:allegiance=ARAMON><U:area_id=f><S:command=player_info>"
            "<U:dpid=13639f9b><S:game_id=0c0ffee0d15eb066><S:name=mara><I:team=0>]}",
        })
    );

    start.area_id = 11;
    start.game_id = "0c0ffee0d15eb074";
    start.watching = start.map_revealed = false;
    start.monarch_death = true;
    start.max_units = 250;
    start.players[0] = {0x12e230e9, "mara", "ARAMON", 0};
    start.players[1] = {0x12e230eb, "nell", "ARAMON", 0};
    const std::vector<std::string> plain = told_of(start);
    OA_CHECK(starts == 2);
    OA_CHECK(
        plain ==
        (std::vector<std::string>{
            "{[GameManager<U:area_id=b><S:command=game_settings><I:deathopt=1>"
            "<S:game_id=0c0ffee0d15eb074><I:location=2><I:lockOptions=0><I:los=1>"
            "<I:map_revealed=0><I:max_units=250><S:mission= adamantine gate><I:playercount=2>"
            "<I:playerlimit=4><I:tournament=0><I:use_script=0><I:watching=1>]}",
            "{[GameManager<S:allegiance=ARAMON><U:area_id=b><S:command=player_info>"
            "<U:dpid=12e230e9><S:game_id=0c0ffee0d15eb074><S:name=mara><I:team=0>]}",
            "{[GameManager<S:allegiance=ARAMON><U:area_id=b><S:command=player_info>"
            "<U:dpid=12e230eb><S:game_id=0c0ffee0d15eb074><S:name=nell><I:team=0>]}",
        })
    );

    // The same launch on a guest sends nothing and leaves the clock stopped.
    start.hosting = false;
    OA_CHECK(told_of(start).empty());
    OA_CHECK(starts == 2);
    start.hosting = true;
    // A launch that named no battle has nothing to tell.
    start.game_id = nullptr;
    OA_CHECK(told_of(start).empty());
    OA_CHECK(starts == 2);
}

void check_send() {
    using oa::kingdoms::app::WarRoomLaunchEnd;
    using oa::kingdoms::app::WarRoomScoreSeat;
    const char* path = "kingdoms-score-replay.txt";
    {
        std::ofstream file(path);
        file << "delay 0\n";
    }
    char error[0x200]{};
    OA_CHECK(oa::boneyards::rover_replay_install(path, error, sizeof error));
    OA_CHECK(oa::boneyards::rover_module_load());
    OA_CHECK(oa::boneyards::rover_call_attach());

    WarRoomLaunchEnd end{};
    end.area_id = 1;
    end.game_id = "abc";
    end.local_seat = 0;
    end.link_flags = OA_KINGDOMS_LINK_CLEARED;
    end.finish_clock = 90;
    end.seat_count = 3;
    WarRoomScoreSeat& local = end.seats[0];
    local.dpid = 11;
    local.seat = 0;
    local.kills = 4;
    local.losses = -1;
    local.total_score = 80;
    local.pos_tick = 300;
    local.peak_units = 7;
    local.current_units = 5;
    local.has_pool = 1;
    local.mana_total = 10.9;
    local.mana_wasted = -1.2;
    local.occupied = 1;
    WarRoomScoreSeat& left = end.seats[1];
    left.dpid = 22;
    left.seat = 1;
    left.peak_units = 4;
    left.occupied = 0;
    end.seats[2].occupied = 0;
    end.seats[2].peak_units = 0;

    const std::size_t from = oa::boneyards::rover_replay_sent_count();
    OA_CHECK(oa::boneyards::kingdoms_report::send_war_room_scores(end) == 2);
    oa::boneyards::rover_call_pump_events();
    OA_CHECK(
        sent_text(from, 0) ==
        "{[GameManager<U:area_id=1><S:command=score_report><I:current_units=5><U:dpid=b>"
        "<S:game_id=abc><I:kills=4><I:last=1><I:losses=-1><I:mana_wasted=-1><I:peak_units=7>"
        "<I:score=10><I:total_mana=10><I:total_score=80><I:winner=1>]}"
    );
    OA_CHECK(
        sent_text(from, 1) ==
        "{[GameManager<U:area_id=1><S:command=score_report><I:current_units=0><U:dpid=16>"
        "<S:game_id=abc><I:kills=0><I:last=1><I:losses=0><I:mana_wasted=0><I:peak_units=4>"
        "<I:score=0><I:total_mana=0><I:total_score=0><I:winner=0>]}"
    );
    OA_CHECK(sent_text(from, 2).empty());

    const std::size_t after_win = oa::boneyards::rover_replay_sent_count();
    end.link_flags = 0;
    OA_CHECK(oa::boneyards::kingdoms_report::send_war_room_scores(end) == 0);
    oa::boneyards::rover_call_pump_events();
    OA_CHECK(oa::boneyards::rover_replay_sent_count() == after_win);

    end.link_flags = OA_KINGDOMS_LINK_CLEARED;
    end.finish_clock = -1;
    OA_CHECK(oa::boneyards::kingdoms_report::send_war_room_scores(end) == 0);
    oa::boneyards::rover_call_pump_events();
    OA_CHECK(oa::boneyards::rover_replay_sent_count() == after_win);

    end.game_id = "";
    end.finish_clock = 90;
    OA_CHECK(oa::boneyards::kingdoms_report::send_war_room_scores(end) == 0);

    // A battle still played is reported by its host, whatever the seats' links
    // say, and names neither a last report nor a winner.
    end.game_id = "abc";
    for (const uint8_t link : {uint8_t{0}, uint8_t{OA_KINGDOMS_LINK_CLEARED}}) {
        end.link_flags = link;
        const std::size_t so_far = oa::boneyards::rover_replay_sent_count();
        OA_CHECK(oa::boneyards::kingdoms_report::send_war_room_scores_so_far(end) == 2);
        oa::boneyards::rover_call_pump_events();
        OA_CHECK(
            sent_text(so_far, 0) ==
            "{[GameManager<U:area_id=1><S:command=score_report><I:current_units=5><U:dpid=b>"
            "<S:game_id=abc><I:kills=4><I:losses=-1><I:mana_wasted=-1><I:peak_units=7>"
            "<I:score=10><I:total_mana=10><I:total_score=80><I:winner=0>]}"
        );
    }

    check_battle_start();

    oa::boneyards::rover_call_detach();
    oa::boneyards::rover_module_unload();
    oa::boneyards::rover_replay_uninstall();
    std::remove(path);
}

} // namespace

int main() {
    check_recorded();
    check_decision();
    check_send();
    return oa::test::check_exit_status();
}

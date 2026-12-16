// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match clock, seat acknowledgements and the loaded gate with no file transfers.
#include "load_clock.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::netgame::records::StartRoster;
using oa::kingdoms::app::begin_load;
using oa::kingdoms::app::poll_load;

// Reference cases, generated: set hyzyzygzrh, 1 case. Do not edit by hand.
enum BeginLoadBuffer : int8_t {
    begin_load_game,
    begin_load_info,
    begin_load_root,
    begin_load_display,
    begin_load_settings
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BeginLoadCase {
    const char* name{};
    uint8_t game_gate{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    BeginLoadRef game_info{};
    uint32_t game_occupied1{};
    uint8_t game_status1{};
    BeginLoadRef game_info1{};
    uint32_t game_occupied9{};
    uint8_t game_status9{};
    BeginLoadRef game_info9{};
    uint8_t game_inactive_status{};
    uint32_t game_loaded[10]{};
    uint32_t game_replies[10]{};
    uint32_t game_assignments[22]{};
    uint32_t game_next_field{};
    uint32_t game_last_clock{};
    int32_t game_iterations{};
    int32_t game_step{};
    /// Bit pattern.
    uint32_t game_accum{};
    uint32_t game_tick{};
    int16_t game_streak{};
    uint16_t game_paused{};
    uint32_t game_behind{};
    int32_t game_lag{};
    uint32_t game_end{};
    uint8_t info_flags{};
    uint8_t info_computer_flags{};
    BeginLoadRef root_settings{};
    BeginLoadRef root_display{};
    BeginLoadRef match{};
    BeginLoadRef options{};
    /// Index into begin_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BeginLoadCase begin_load_cases[] = {
    {"local, remote and computer seats with old timing and assignments",
     0u,
     1u,
     1u,
     {begin_load_info, 0},
     1u,
     3u,
     {begin_load_info, 0},
     1u,
     2u,
     {begin_load_info, 156},
     1u,
     {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u},
     {4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     35u,
     8u,
     1,
     8,
     0x3f200000u,
     43u,
     1,
     2u,
     1u,
     77,
     41u,
     1u,
     2u,
     {begin_load_settings, 0},
     {begin_load_display, 0},
     {begin_load_game, 0},
     {begin_load_root, 0},
     0,
     58,
     0,
     19},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BeginLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BeginLoadChange begin_load_changes[] = {
    {begin_load_game, 12216, 0x01},  {begin_load_game, 12220, 0x00},
    {begin_load_game, 12224, 0x00},  {begin_load_game, 12228, 0x00},
    {begin_load_game, 12232, 0x00},  {begin_load_game, 12236, 0x00},
    {begin_load_game, 12240, 0x00},  {begin_load_game, 12244, 0x00},
    {begin_load_game, 12248, 0x00},  {begin_load_game, 12252, 0x01},
    {begin_load_game, 12256, 0x01},  {begin_load_game, 12260, 0x01},
    {begin_load_game, 12264, 0x00},  {begin_load_game, 12268, 0x00},
    {begin_load_game, 12272, 0x00},  {begin_load_game, 12276, 0x00},
    {begin_load_game, 12280, 0x00},  {begin_load_game, 12284, 0x00},
    {begin_load_game, 12288, 0x00},  {begin_load_game, 12292, 0x00},
    {begin_load_game, 12296, 0x00},  {begin_load_game, 12300, 0x00},
    {begin_load_game, 12304, 0x00},  {begin_load_game, 12308, 0x00},
    {begin_load_game, 12312, 0x00},  {begin_load_game, 12316, 0x00},
    {begin_load_game, 12320, 0x00},  {begin_load_game, 12324, 0x00},
    {begin_load_game, 12328, 0x00},  {begin_load_game, 12332, 0x00},
    {begin_load_game, 12336, 0x00},  {begin_load_game, 12340, 0x00},
    {begin_load_game, 12344, 0x00},  {begin_load_game, 12348, 0x00},
    {begin_load_game, 12352, 0x00},  {begin_load_game, 12356, 0x00},
    {begin_load_game, 12360, 0x00},  {begin_load_game, 12364, 0x00},
    {begin_load_game, 12368, 0x00},  {begin_load_game, 12372, 0x00},
    {begin_load_game, 12376, 0x00},  {begin_load_game, 12380, 0x00},
    {begin_load_game, 95707, 0x01},  {begin_load_game, 106292, 0xa4},
    {begin_load_game, 106293, 0x09}, {begin_load_game, 106296, 0x00},
    {begin_load_game, 106300, 0x00}, {begin_load_game, 106306, 0x00},
    {begin_load_game, 106307, 0x00}, {begin_load_game, 106308, 0x00},
    {begin_load_game, 106312, 0x00}, {begin_load_game, 106314, 0x00},
    {begin_load_game, 106316, 0x00}, {begin_load_game, 106320, 0x00},
    {begin_load_game, 106384, 0xff}, {begin_load_game, 106385, 0xff},
    {begin_load_game, 106386, 0xff}, {begin_load_game, 106387, 0xff},
};

enum BeginLoadCalled : uint8_t {
    begin_load_calls_files,
    begin_load_calls_roster,
    begin_load_calls_kind,
    begin_load_calls_sleep,
    begin_load_calls_music,
    begin_load_calls_close,
    begin_load_calls_reset,
    begin_load_calls_panel,
    begin_load_calls_clear,
    begin_load_calls_allocate,
    begin_load_calls_size,
    begin_load_calls_view,
    begin_load_calls_clock,
    begin_load_calls_balance,
    begin_load_calls_open,
    begin_load_calls_files_open,
    begin_load_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BeginLoadCall {
    BeginLoadCalled called{};
    uint8_t argument_count{};
    BeginLoadRef arguments[3]{};
    BeginLoadRef result{};
};

inline constexpr BeginLoadCall begin_load_calls[] = {
    {begin_load_calls_music, 0, {}, {-1, 0}},
    {begin_load_calls_close, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_load_calls_reset, 0, {}, {-1, 0}},
    {begin_load_calls_panel, 0, {}, {-1, 0}},
    {begin_load_calls_clear, 0, {}, {-1, 0}},
    {begin_load_calls_allocate, 1, {{-1, 181}}, {-1, 0}},
    {begin_load_calls_size, 3, {{begin_load_display, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_load_calls_view, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_load_calls_clock, 0, {}, {-1, 2468}},
    {begin_load_calls_kind, 0, {}, {-1, 2}},
    {begin_load_calls_kind, 0, {}, {-1, 2}},
    {begin_load_calls_balance, 1, {{begin_load_game, 0}}, {-1, 0}},
    {begin_load_calls_open, 0, {}, {-1, 0}},
    {begin_load_calls_files_open, 0, {}, {-1, 0}},
    {begin_load_calls_load, 3, {{-3, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {begin_load_calls_files, 0, {}, {-1, 0}},
    {begin_load_calls_kind, 0, {}, {-1, 2}},
    {begin_load_calls_files, 0, {}, {-1, 0}},
    {begin_load_calls_sleep, 1, {{-1, 200}}, {-1, 0}},
};

// End of reference cases hyzyzygzrh.
// Reference cases, generated: set mthgxppgyh, 4 cases. Do not edit by hand.
enum LoadGateBuffer : int8_t { load_gate_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadGateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadGateCase {
    const char* name{};
    uint8_t game_gate{};
    LoadGateRef match{};
    /// Index into load_gate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_gate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadGateCase load_gate_cases[] = {
    {"waiting for load", 1u, {load_gate_game, 0}, 0, 0, 0, 4},
    {"roster sent", 5u, {load_gate_game, 0}, 0, 1, 4, 5},
    {"roster pending", 5u, {load_gate_game, 0}, 1, 0, 9, 5},
    {"completion with other bits set", 133u, {load_gate_game, 0}, 1, 1, 14, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadGateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadGateChange load_gate_changes[] = {
    {load_gate_game, 95707, 0x09},
    {load_gate_game, 95707, 0x89},
};

enum LoadGateCalled : uint8_t {
    load_gate_calls_files,
    load_gate_calls_roster,
    load_gate_calls_kind,
    load_gate_calls_sleep
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadGateCall {
    LoadGateCalled called{};
    uint8_t argument_count{};
    LoadGateRef arguments[1]{};
    LoadGateRef result{};
};

inline constexpr LoadGateCall load_gate_calls[] = {
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_kind, 0, {}, {-1, 2}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_sleep, 1, {{-1, 200}}, {-1, 0}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_roster, 0, {}, {-1, 1}},
    {load_gate_calls_kind, 0, {}, {-1, 2}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_sleep, 1, {{-1, 200}}, {-1, 0}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_roster, 0, {}, {-1, 0}},
    {load_gate_calls_kind, 0, {}, {-1, 2}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_sleep, 1, {{-1, 200}}, {-1, 0}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_roster, 0, {}, {-1, 256}},
    {load_gate_calls_kind, 0, {}, {-1, 2}},
    {load_gate_calls_files, 0, {}, {-1, 0}},
    {load_gate_calls_sleep, 1, {{-1, 200}}, {-1, 0}},
};
// End of reference cases mthgxppgyh.

/// Applies the recorded changes and compares the entire match record.
template <class Change>
void check_game(KingdomsGame& before, const KingdomsGame& after, std::span<const Change> changes) {
    auto bytes = std::as_writable_bytes(std::span{&before, 1});
    for (const auto& change : changes) {
        OA_CHECK(change.buffer == 0);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof before) == 0);
}

/// Starts a match whose last seat is occupied and checks the two lists independently.
void check_begin(const BeginLoadCase& sample) {
    KingdomsGame game{};
    game.loaded_gate = sample.game_gate;
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    info[0].flags_hi = sample.info_flags;
    info[1].flags_hi = sample.info_computer_flags;
    const auto seat = [&](int index, uint32_t occupied, uint8_t status, BeginLoadRef ref) {
        OA_CHECK(ref.buffer == begin_load_info);
        game.players[index].occupied = occupied;
        game.players[index].status = status;
        game.players[index].player_info =
            1u +
            static_cast<uint32_t>(ref.offset) / static_cast<uint32_t>(sizeof(KingdomsPlayerInfo));
    };
    seat(0, sample.game_occupied, sample.game_status, sample.game_info);
    seat(1, sample.game_occupied1, sample.game_status1, sample.game_info1);
    seat(9, sample.game_occupied9, sample.game_status9, sample.game_info9);
    game.players[2].status = sample.game_inactive_status;
    for (int i = 0; i < 10; ++i) {
        game.loaded_ack[i] = sample.game_loaded[i];
        game.roster_ack[i] = sample.game_replies[i];
    }
    std::memcpy(
        game.block_after_roster_ack, sample.game_assignments, sizeof game.block_after_roster_ack
    );
    game.receive_capacity = sample.game_next_field;
    game.last_clock = sample.game_last_clock;
    game.tick_iterations = sample.game_iterations;
    game.clock_step = sample.game_step;
    game.clock_accum = std::bit_cast<float>(sample.game_accum);
    game.sim_tick = sample.game_tick;
    game.frame_streak = sample.game_streak;
    game.pause_bit = sample.game_paused;
    game.behind_seat = sample.game_behind;
    game.tick_lag = sample.game_lag;
    game.mission_end = sample.game_end;
    StartRoster roster{};
    roster.assigned = 1;
    roster.starts[9] = 2;
    auto before = game;
    uint32_t clock = 0;
    for (const auto& call :
         std::span{begin_load_calls}.subspan(sample.first_call, sample.call_count))
        if (call.called == begin_load_calls_clock)
            clock = static_cast<uint32_t>(call.result.offset);
    begin_load(game, info, roster, clock);
    check_game(
        before,
        game,
        std::span{begin_load_changes}.subspan(sample.first_change, sample.change_count)
    );
    OA_CHECK(roster.assigned == 0);
    OA_CHECK(roster.starts[9] == 0);
}

/// Answers just the roster request made while waiting for the loader.
struct RosterReply {
    uint32_t result{};
    uint32_t calls{};
};

/// Counts the roster exchange and returns the full completion value.
uint32_t send_roster(void* context) {
    auto& reply = *static_cast<RosterReply*>(context);
    ++reply.calls;
    return reply.result;
}

/// Checks that a pending roster holds the gate and a successful one wakes the loader.
void check_poll(const LoadGateCase& sample) {
    KingdomsGame game{};
    game.loaded_gate = sample.game_gate;
    auto before = game;
    RosterReply reply{};
    uint32_t exchanges = 0;
    for (const auto& call :
         std::span{load_gate_calls}.subspan(sample.first_call, sample.call_count)) {
        if (call.called == load_gate_calls_roster) {
            reply.result = static_cast<uint32_t>(call.result.offset);
            ++exchanges;
        }
    }
    StartRoster roster{};
    begin_load(game, nullptr, roster, 1234);
    poll_load(game, &reply, send_roster);
    OA_CHECK(reply.calls == exchanges);
    check_game(
        before, game, std::span{load_gate_changes}.subspan(sample.first_change, sample.change_count)
    );
}

} // namespace

int main() {
    for (const auto& sample : begin_load_cases)
        check_begin(sample);
    for (const auto& sample : load_gate_cases)
        check_poll(sample);
    return oa::test::check_exit_status();
}

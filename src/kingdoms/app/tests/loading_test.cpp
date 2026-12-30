// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match clock, seat acknowledgements and the loaded gate with no file transfers.
#include "load_clock.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/loading_test.txt"
};

enum BeginLoadBuffer : int8_t {
    begin_load_game,
    begin_load_info,
    begin_load_root,
    begin_load_display,
    begin_load_settings
};

struct BeginLoadCase {
    const char* name{};
    uint8_t game_gate{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    oa::test::Ref game_info{};
    uint32_t game_occupied1{};
    uint8_t game_status1{};
    oa::test::Ref game_info1{};
    uint32_t game_occupied9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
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
    oa::test::Ref root_settings{};
    oa::test::Ref root_display{};
    oa::test::Ref match{};
    oa::test::Ref options{};
    /// Index into begin_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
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

inline const auto& begin_load_cases = reference_file.cases<BeginLoadCase, 1>("begin_load");
inline const auto& begin_load_changes = reference_file.changes<58>("begin_load");
inline const auto& begin_load_calls = reference_file.calls<BeginLoadCalled, 3, 19>("begin_load");

enum LoadGateBuffer : int8_t { load_gate_game };

struct LoadGateCase {
    const char* name{};
    uint8_t game_gate{};
    oa::test::Ref match{};
    /// Index into load_gate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_gate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadGateCalled : uint8_t {
    load_gate_calls_files,
    load_gate_calls_roster,
    load_gate_calls_kind,
    load_gate_calls_sleep
};

inline const auto& load_gate_cases = reference_file.cases<LoadGateCase, 4>("load_gate");
inline const auto& load_gate_changes = reference_file.changes<2>("load_gate");
inline const auto& load_gate_calls = reference_file.calls<LoadGateCalled, 1, 19>("load_gate");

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
    const auto seat = [&](int index, uint32_t occupied, uint8_t status, oa::test::Ref ref) {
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

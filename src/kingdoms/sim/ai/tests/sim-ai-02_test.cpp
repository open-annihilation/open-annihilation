// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat scheduling, knowledge, profile text, computer names and squad commands.
#include "oa/kingdoms/sim/ai.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
namespace k = oa::kingdoms::sim::ai::knowledge;
namespace shared = oa::sim::ai_shared;
namespace orders = oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;

#ifndef _WIN32
// A short span is a match storage error. It must stop before any write past the span.
template <class Run>
void expect_full(std::string_view message, Run run) {
    int ends[2]{};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const auto child = fork();
    if (child == 0) {
        close(ends[0]);
        dup2(ends[1], STDERR_FILENO);
        close(ends[1]);
        std::signal(SIGABRT, [](int) { _exit(SIGABRT); });
        run();
        _exit(0);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char output[128]{};
        const auto length = read(ends[0], output, sizeof output);
        OA_CHECK(length > 0 && std::string_view(output, static_cast<size_t>(length)) == message);
        int status = 0;
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
    }
    close(ends[0]);
}

void check_full_picture() {
    expect_full("not implemented: visible enemies\n", [] {
        KingdomsPlayer player{};
        map::SeatSearch seat{};
        k::Knowledge data{seat, player};
        orders::SeatPicture picture{};
        data.picture = &picture;
        KingdomsUnit units[2]{};
        units[1].flags = 0x01000000;
        data.pool_units = {units, units + 1};
        data.sight.context = &player;
        data.sight.owner = [](void* ctx, const KingdomsUnit&) -> const KingdomsPlayer* {
            return static_cast<const KingdomsPlayer*>(ctx);
        };
        data.sight.visible = [](void*, const KingdomsPlayer&, const KingdomsUnit&) { return 1; };
        KingdomsUnit* storage[1]{};
        picture.primary = {storage, 0, 0};
        k::sim_bucket_live_units(data);
    });
}
#endif

// Reference cases, generated: set nkmrzpmxjv, 7 cases. Do not edit by hand.
enum StepSeatBuffer : int8_t {
    step_seat_roster,
    step_seat_player,
    step_seat_game,
    step_seat_settings,
    step_seat_options
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepSeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepSeatCase {
    StepSeatRef self{};
    StepSeatRef roster_player{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_live{};
    uint32_t game_marks{};
    StepSeatRef settings_options{};
    uint8_t options_enabled{};
    StepSeatRef match{};
    StepSeatRef config{};
    /// Index into step_seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepSeatCase step_seat_cases[] = {
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     0u,
     2u,
     1u,
     1u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     0,
     2},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     1u,
     1u,
     1u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     2,
     2},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     2u,
     0u,
     1u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     4,
     2},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     2u,
     1u,
     1u,
     {step_seat_options, 0},
     0u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     6,
     2},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     2u,
     1u,
     1u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     8,
     4},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     2u,
     1u,
     0u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     12,
     2},
    {{step_seat_roster, 0},
     {step_seat_player, 0},
     1u,
     3u,
     1u,
     0u,
     {step_seat_options, 0},
     1u,
     {step_seat_game, 0},
     {step_seat_settings, 0},
     14,
     1},
};

enum StepSeatCalled : uint8_t {
    step_seat_calls_pump,
    step_seat_calls_retarget,
    step_seat_calls_phase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepSeatCall {
    StepSeatCalled called{};
    uint8_t argument_count{};
    StepSeatRef arguments[2]{};
    StepSeatRef result{};
};

inline constexpr StepSeatCall step_seat_calls[] = {
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 0}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 0}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 1}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 1}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_seat_calls_pump, 1, {{step_seat_roster, 0}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 33}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 1}}, {-1, 0}},
    {step_seat_calls_phase, 2, {{step_seat_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_seat_calls_pump, 1, {{step_seat_roster, 0}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 1}}, {-1, 0}},
    {step_seat_calls_retarget, 2, {{step_seat_roster, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases nkmrzpmxjv.

// Reference cases, generated: set trxpxvkwmw, 7 cases. Do not edit by hand.
enum StepLiveBuffer : int8_t {
    step_live_roster,
    step_live_player,
    step_live_game,
    step_live_settings,
    step_live_options,
    step_live_limits,
    step_live_units,
    step_live_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepLiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepLiveCase {
    StepLiveRef self{};
    StepLiveRef roster_player{};
    int32_t roster_pace{};
    StepLiveRef roster_cursor{};
    uint32_t roster_cursor_raw{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_live{};
    StepLiveRef player_first{};
    StepLiveRef player_last{};
    uint32_t game_marks{};
    StepLiveRef settings_options{};
    StepLiveRef settings_limits{};
    uint8_t options_enabled{};
    int32_t limits_quota{};
    uint32_t units_flags{};
    StepLiveRef units_definition{};
    StepLiveRef units_owner{};
    StepLiveRef match{};
    StepLiveRef config{};
    /// Index into step_live_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_live_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepLiveCase step_live_cases[] = {
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     0u,
     2u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     1u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     0,
     2,
     0,
     1},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     1u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     1u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     2,
     2,
     1,
     1},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     2u,
     0u,
     {step_live_units, 0},
     {step_live_units, 312},
     1u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     4,
     2,
     2,
     1},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     2u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     1u,
     {step_live_options, 0},
     {step_live_limits, 0},
     0u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     6,
     2,
     3,
     1},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     2u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     1u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     8,
     3,
     4,
     2},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     2u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     0u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     11,
     3,
     6,
     0},
    {{step_live_roster, 0},
     {step_live_player, 0},
     5,
     {step_live_units, 0},
     939636480u,
     1u,
     3u,
     1u,
     {step_live_units, 0},
     {step_live_units, 312},
     0u,
     {step_live_options, 0},
     {step_live_limits, 0},
     1u,
     0,
     151519232u,
     {step_live_definition, 0},
     {step_live_player, 0},
     {step_live_game, 0},
     {step_live_settings, 0},
     14,
     2,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepLiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepLiveChange step_live_changes[] = {
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 5, 0x04},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 5, 0x04},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
    {step_live_roster, 417, 0x38},
    {step_live_roster, 418, 0xb8},
};

enum StepLiveCalled : uint8_t { step_live_calls_phase };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepLiveCall {
    StepLiveCalled called{};
    uint8_t argument_count{};
    StepLiveRef arguments[2]{};
    StepLiveRef result{};
};

inline constexpr StepLiveCall step_live_calls[] = {
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 35}}, {-1, 0}},
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 33}}, {-1, 0}},
    {step_live_calls_phase, 2, {{step_live_game, 97824}, {-1, 35}}, {-1, 0}},
};
// End of reference cases trxpxvkwmw.

// Reference cases, generated: set wwpgxkqzyj, 2 cases. Do not edit by hand.
enum ClearSquadsBuffer : int8_t { clear_squads_roster, clear_squads_player, clear_squads_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSquadsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearSquadsCase {
    ClearSquadsRef self{};
    ClearSquadsRef roster_player{};
    ClearSquadsRef player_first{};
    ClearSquadsRef player_last{};
    uint32_t units_flags0{};
    int32_t units_squad0{};
    uint32_t units_flags1{};
    int32_t units_squad1{};
    uint32_t units_flags2{};
    int32_t units_squad2{};
    uint32_t units_flags3{};
    int32_t units_squad3{};
    uint32_t units_flags4{};
    int32_t units_squad4{};
    uint32_t units_flags5{};
    int32_t units_squad5{};
    /// Index into clear_squads_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClearSquadsCase clear_squads_cases[] = {
    {{clear_squads_roster, 0},
     {clear_squads_player, 0},
     {clear_squads_units, 0},
     {clear_squads_units, 0},
     16781312u,
     0,
     4096u,
     1,
     16777216u,
     2,
     0u,
     3,
     16781312u,
     -1,
     16781312u,
     99,
     0,
     1},
    {{clear_squads_roster, 0},
     {clear_squads_player, 0},
     {clear_squads_units, 0},
     {clear_squads_units, 1560},
     16781312u,
     0,
     4096u,
     1,
     16777216u,
     2,
     0u,
     3,
     16781312u,
     -1,
     16781312u,
     99,
     1,
     2},
};

enum ClearSquadsCalled : uint8_t { clear_squads_calls_assign };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearSquadsCall {
    ClearSquadsCalled called{};
    uint8_t argument_count{};
    ClearSquadsRef arguments[2]{};
    ClearSquadsRef result{};
};

inline constexpr ClearSquadsCall clear_squads_calls[] = {
    {clear_squads_calls_assign, 2, {{clear_squads_units, 0}, {-1, 4294967295}}, {-1, 0}},
    {clear_squads_calls_assign, 2, {{clear_squads_units, 0}, {-1, 4294967295}}, {-1, 0}},
    {clear_squads_calls_assign, 2, {{clear_squads_units, 1560}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases wwpgxkqzyj.

// Reference cases, generated: set spwzkpnkhg, 6 cases. Do not edit by hand.
enum PumpBuffer : int8_t { pump_roster, pump_game, pump_squad, pump_ops };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PumpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PumpCase {
    PumpRef self{};
    int32_t roster_pace{};
    PumpRef roster_first{};
    PumpRef roster_next{};
    PumpRef roster_last{};
    uint32_t game_tick{};
    PumpRef squad_ops0{};
    PumpRef squad_ops1{};
    PumpRef squad_ops2{};
    uint32_t squad_wake0{};
    uint32_t squad_wake1{};
    uint32_t squad_wake2{};
    PumpRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into pump_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PumpCase pump_cases[] = {
    {{pump_roster, 0},
     1,
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     42u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     11u,
     true,
     184877u,
     0,
     1,
     0,
     4},
    {{pump_roster, 0},
     2,
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     42u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     1u,
     false,
     0,
     1,
     1,
     4,
     3},
    {{pump_roster, 0},
     5,
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     40u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     1u,
     false,
     0,
     2,
     1,
     7,
     0},
    {{pump_roster, 0},
     0,
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     4294967295u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     17u,
     true,
     285719u,
     3,
     1,
     7,
     5},
    {{pump_roster, 0},
     (-2147483647 - 1),
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     41u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     1u,
     false,
     0,
     4,
     4,
     12,
     2},
    {{pump_roster, 0},
     1,
     {pump_squad, 0},
     {pump_squad, 20},
     {pump_squad, 40},
     0u,
     {pump_ops, 0},
     {pump_ops, 0},
     {pump_ops, 0},
     42u,
     4294967295u,
     41u,
     {pump_game, 0},
     23u,
     true,
     386561u,
     8,
     1,
     14,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PumpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PumpChange pump_changes[] = {
    {pump_roster, 5, 0x03},
    {pump_roster, 5, 0x01},
    {pump_roster, 5, 0x04},
    {pump_roster, 5, 0x03},
    {pump_roster, 5, 0xff},
    {pump_roster, 6, 0xff},
    {pump_roster, 7, 0xff},
    {pump_roster, 8, 0x7f},
    {pump_roster, 5, 0x03},
};

enum PumpCalled : uint8_t { pump_calls_clear, pump_calls_opening, pump_calls_run };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PumpCall {
    PumpCalled called{};
    uint8_t argument_count{};
    PumpRef arguments[1]{};
    PumpRef result{};
};

inline constexpr PumpCall pump_calls[] = {
    {pump_calls_clear, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_opening, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 40}}, {-1, 0}},
    {pump_calls_clear, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 40}}, {-1, 0}},
    {pump_calls_clear, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_opening, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 20}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 40}}, {-1, 0}},
    {pump_calls_clear, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_run, 1, {{pump_squad, 40}}, {-1, 0}},
    {pump_calls_clear, 1, {{pump_roster, 0}}, {-1, 0}},
    {pump_calls_opening, 1, {{pump_roster, 0}}, {-1, 0}},
};
// End of reference cases spwzkpnkhg.

// Reference cases, generated: set rjsttngjvq, 8 cases. Do not edit by hand.
enum DefCountBuffer : int8_t { def_count_game, def_count_side, def_count_values };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DefCountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DefCountCase {
    uint32_t seat{};
    uint16_t index{};
    int32_t game_size{};
    DefCountRef side_table{};
    int16_t values_rows[4]{};
    DefCountRef match{};
    DefCountRef slot{};
    int32_t result{};
};

inline constexpr DefCountCase def_count_cases[] = {
    {1u,
     0u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     0},
    {1u,
     1u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     -1},
    {1u,
     2u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     145},
    {1u,
     3u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     -32768},
    {1u,
     4u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     0},
    {1u,
     65535u,
     4,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     0},
    {1u,
     2u,
     -1,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     0},
    {1u,
     1u,
     1,
     {def_count_values, 0},
     {1, -1, 145, (-32767 - 1)},
     {def_count_game, 0},
     {def_count_side, 0},
     0},
};
// End of reference cases rjsttngjvq.

// Reference cases, generated: set sgwgxsngtn, 8 cases. Do not edit by hand.
enum DefLimitBuffer : int8_t { def_limit_game, def_limit_side, def_limit_values };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DefLimitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DefLimitCase {
    uint32_t seat{};
    uint16_t index{};
    int32_t game_size{};
    DefLimitRef side_table{};
    int32_t values_rows[4]{};
    DefLimitRef match{};
    DefLimitRef slot{};
    int32_t result{};
};

inline constexpr DefLimitCase def_limit_cases[] = {
    {1u,
     0u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     0},
    {1u,
     1u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     -1},
    {1u,
     2u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     145},
    {1u,
     3u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     (-2147483647 - 1)},
    {1u,
     4u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     0},
    {1u,
     65535u,
     4,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     0},
    {1u,
     2u,
     -1,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     0},
    {1u,
     1u,
     1,
     {def_limit_values, 0},
     {1, -1, 145, (-2147483647 - 1)},
     {def_limit_game, 0},
     {def_limit_side, 0},
     0},
};
// End of reference cases sgwgxsngtn.

// Reference cases, generated: set wwgqwvyqnp, 4 cases. Do not edit by hand.
enum RecountBuffer : int8_t {
    recount_side,
    recount_player,
    recount_units,
    recount_live,
    recount_done
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RecountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RecountCase {
    RecountRef self{};
    RecountRef side_owner{};
    uint32_t side_total{};
    RecountRef side_live{};
    RecountRef side_live_end{};
    RecountRef side_done{};
    RecountRef side_done_end{};
    RecountRef player_first{};
    RecountRef player_last{};
    uint16_t units_type0{};
    uint32_t units_flags0{};
    uint32_t units_left0{};
    uint16_t units_type1{};
    uint32_t units_flags1{};
    uint32_t units_left1{};
    uint16_t units_type2{};
    uint32_t units_flags2{};
    uint32_t units_left2{};
    uint16_t units_type3{};
    uint32_t units_flags3{};
    uint32_t units_left3{};
    uint16_t units_type4{};
    uint32_t units_flags4{};
    uint32_t units_left4{};
    uint16_t units_type5{};
    uint32_t units_flags5{};
    uint32_t units_left5{};
    uint16_t live_rows[4]{};
    uint16_t done_rows[4]{};
    /// Index into recount_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RecountCase recount_cases[] = {
    {{recount_side, 0},
     {recount_player, 0},
     77u,
     {recount_live, 0},
     {recount_live, 8},
     {recount_done, 0},
     {recount_done, 8},
     {recount_units, 0},
     {recount_units, 0},
     1u,
     16777216u,
     0u,
     1u,
     16777216u,
     1065353216u,
     2u,
     16781312u,
     0u,
     2u,
     0u,
     0u,
     0u,
     16777216u,
     2143289344u,
     3u,
     16777216u,
     2147483648u,
     {5u, 6u, 7u, 8u},
     {10u, 11u, 12u, 13u},
     0,
     9},
    {{recount_side, 0},
     {recount_player, 0},
     77u,
     {recount_live, 0},
     {recount_live, 8},
     {recount_done, 0},
     {recount_done, 8},
     {recount_units, 0},
     {recount_units, 1560},
     1u,
     16777216u,
     0u,
     1u,
     16777216u,
     1065353216u,
     2u,
     16781312u,
     0u,
     2u,
     0u,
     0u,
     0u,
     16777216u,
     2143289344u,
     3u,
     16777216u,
     2147483648u,
     {5u, 6u, 7u, 8u},
     {10u, 11u, 12u, 13u},
     9,
     9},
    {{recount_side, 0},
     {recount_player, 0},
     77u,
     {recount_live, 0},
     {recount_live, 4},
     {recount_done, 0},
     {recount_done, 6},
     {recount_units, 0},
     {recount_units, 0},
     1u,
     16777216u,
     0u,
     1u,
     16777216u,
     1065353216u,
     2u,
     16781312u,
     0u,
     2u,
     0u,
     0u,
     0u,
     16777216u,
     2143289344u,
     3u,
     16777216u,
     2147483648u,
     {5u, 6u, 7u, 8u},
     {10u, 11u, 12u, 13u},
     18,
     6},
    {{recount_side, 0},
     {recount_player, 0},
     77u,
     {recount_live, 0},
     {recount_live, 8},
     {recount_done, 0},
     {recount_done, 4},
     {recount_units, 0},
     {recount_units, 0},
     1u,
     16777216u,
     0u,
     1u,
     16777216u,
     1065353216u,
     2u,
     16781312u,
     0u,
     2u,
     0u,
     0u,
     0u,
     16777216u,
     2143289344u,
     3u,
     16777216u,
     2147483648u,
     {5u, 6u, 7u, 8u},
     {10u, 11u, 12u, 13u},
     24,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RecountChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RecountChange recount_changes[] = {
    {recount_side, 125, 0x01}, {recount_live, 0, 0x00}, {recount_live, 2, 0x01},
    {recount_live, 4, 0x00},   {recount_live, 6, 0x00}, {recount_done, 0, 0x00},
    {recount_done, 2, 0x01},   {recount_done, 4, 0x00}, {recount_done, 6, 0x00},
    {recount_side, 125, 0x04}, {recount_live, 0, 0x01}, {recount_live, 2, 0x02},
    {recount_live, 4, 0x00},   {recount_live, 6, 0x01}, {recount_done, 0, 0x01},
    {recount_done, 2, 0x01},   {recount_done, 4, 0x00}, {recount_done, 6, 0x01},
    {recount_side, 125, 0x01}, {recount_live, 0, 0x00}, {recount_live, 2, 0x01},
    {recount_done, 0, 0x00},   {recount_done, 2, 0x01}, {recount_done, 4, 0x00},
    {recount_side, 125, 0x01}, {recount_live, 0, 0x00}, {recount_live, 2, 0x01},
    {recount_live, 4, 0x00},   {recount_live, 6, 0x00}, {recount_done, 0, 0x00},
    {recount_done, 2, 0x01},
};
// End of reference cases wwgqwvyqnp.

// Reference cases, generated: set vwxvtvprkn, 17 cases. Do not edit by hand.
enum PictureBuffer : int8_t {
    picture_units,
    picture_side,
    picture_game,
    picture_player,
    picture_other,
    picture_defn,
    picture_weight,
    picture_enemy,
    picture_ally,
    picture_marked,
    picture_pad
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PictureCase {
    PictureRef self{};
    uint32_t units_flags0{};
    PictureRef units_seat0{};
    PictureRef units_def0{};
    uint16_t units_type0{};
    int32_t units_point0[3]{};
    uint32_t units_left0{};
    uint8_t units_active0{};
    uint32_t units_flags1{};
    PictureRef units_seat1{};
    PictureRef units_def1{};
    uint16_t units_type1{};
    int32_t units_point1[3]{};
    uint32_t units_left1{};
    uint8_t units_active1{};
    uint32_t units_flags2{};
    PictureRef units_seat2{};
    PictureRef units_def2{};
    uint16_t units_type2{};
    int32_t units_point2[3]{};
    uint32_t units_left2{};
    uint8_t units_active2{};
    PictureRef side_owner{};
    PictureRef side_enemy[3]{};
    PictureRef side_ally[3]{};
    PictureRef side_marked[3]{};
    PictureRef side_pad[3]{};
    int32_t side_centre[3]{};
    uint32_t side_builders{};
    uint32_t side_upgrade{};
    PictureRef side_weight{};
    PictureRef game_pool{};
    PictureRef game_last{};
    uint8_t player_index{};
    uint8_t player_allied[2]{};
    uint8_t other_index{};
    uint32_t defn_traits{};
    uint32_t defn_build{};
    int8_t weight_rows[2]{};
    PictureRef match{};
    /// Index into picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PictureCase picture_cases[] = {
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     0,
     21,
     0,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777217u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 0u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     21,
     11,
     1,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 624},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     32,
     23,
     2,
     2},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 624},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 5},
     {picture_game, 0},
     55,
     23,
     4,
     2},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     2u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     78,
     19,
     6,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     256u,
     0u,
     {-2, 2},
     {picture_game, 0},
     97,
     19,
     7,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     512u,
     1u,
     {-2, 2},
     {picture_game, 0},
     116,
     19,
     8,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     1065353216u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     135,
     11,
     9,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     2143289344u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     146,
     21,
     10,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     167,
     11,
     11,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777472u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 0u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     178,
     13,
     12,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16785408u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 0u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     191,
     9,
     13,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777472u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 0u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     200,
     11,
     14,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_other, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     211,
     9,
     15,
     1},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16781312u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     220,
     9,
     16,
     0},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     0u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 312},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     229,
     9,
     16,
     0},
    {{picture_side, 0},
     16777216u,
     {picture_other, 0},
     {-1, 0},
     0u,
     {0, 0, 0},
     0u,
     0u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     1u,
     {111111119, -9876543, 4444444},
     0u,
     1u,
     16777216u,
     {picture_player, 0},
     {picture_defn, 0},
     0u,
     {1234567, -12345, 678},
     0u,
     0u,
     {picture_player, 0},
     {{picture_enemy, 0}, {picture_enemy, 12}, {-1, 939638288}},
     {{picture_ally, 0}, {picture_ally, 12}, {-1, 939638544}},
     {{picture_marked, 0}, {picture_marked, 12}, {-1, 939638800}},
     {{picture_pad, 0}, {picture_pad, 12}, {-1, 939639056}},
     {42, 98, 180},
     13u,
     7u,
     {picture_weight, 0},
     {picture_units, 0},
     {picture_units, 0},
     2u,
     {1u, 1u},
     3u,
     1792u,
     1u,
     {-2, 2},
     {picture_game, 0},
     238,
     9,
     16,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PictureChange picture_changes[] = {
    {picture_side, 13, 0x00},  {picture_side, 29, 0x04},  {picture_side, 45, 0x00},
    {picture_side, 61, 0x04},  {picture_side, 69, 0xd0},  {picture_side, 70, 0x6b},
    {picture_side, 71, 0x9f},  {picture_side, 72, 0x06},  {picture_side, 73, 0xc1},
    {picture_side, 74, 0x4b},  {picture_side, 75, 0x69},  {picture_side, 76, 0xff},
    {picture_side, 77, 0x1c},  {picture_side, 78, 0xd1},  {picture_side, 79, 0x43},
    {picture_side, 117, 0x01}, {picture_side, 121, 0x01}, {picture_ally, 0, 0x38},
    {picture_ally, 1, 0x11},   {picture_pad, 0, 0x38},    {picture_pad, 1, 0x11},
    {picture_side, 13, 0x04},  {picture_side, 29, 0x00},  {picture_side, 45, 0x00},
    {picture_side, 61, 0x00},  {picture_side, 69, 0x00},  {picture_side, 73, 0x00},
    {picture_side, 77, 0x00},  {picture_side, 117, 0x00}, {picture_side, 121, 0x00},
    {picture_enemy, 0, 0x38},  {picture_enemy, 1, 0x11},  {picture_side, 13, 0x00},
    {picture_side, 29, 0x08},  {picture_side, 45, 0x00},  {picture_side, 61, 0x04},
    {picture_side, 69, 0x90},  {picture_side, 70, 0x2a},  {picture_side, 71, 0x19},
    {picture_side, 72, 0x0d},  {picture_side, 73, 0xf4},  {picture_side, 74, 0xf7},
    {picture_side, 75, 0xd2},  {picture_side, 76, 0xfe},  {picture_side, 77, 0xec},
    {picture_side, 78, 0x9c},  {picture_side, 79, 0x87},  {picture_side, 117, 0x02},
    {picture_side, 121, 0x01}, {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},
    {picture_ally, 4, 0x70},   {picture_ally, 5, 0x12},   {picture_pad, 0, 0x38},
    {picture_pad, 1, 0x11},    {picture_side, 13, 0x00},  {picture_side, 29, 0x08},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x04},  {picture_side, 69, 0xb0},
    {picture_side, 70, 0x24},  {picture_side, 71, 0xfd},  {picture_side, 72, 0x0a},
    {picture_side, 73, 0xbd},  {picture_side, 74, 0xf3},  {picture_side, 75, 0x04},
    {picture_side, 76, 0xff},  {picture_side, 77, 0x6a},  {picture_side, 78, 0x05},
    {picture_side, 79, 0x71},  {picture_side, 117, 0x02}, {picture_side, 121, 0x01},
    {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},   {picture_ally, 4, 0x70},
    {picture_ally, 5, 0x12},   {picture_pad, 0, 0x38},    {picture_pad, 1, 0x11},
    {picture_side, 13, 0x00},  {picture_side, 29, 0x04},  {picture_side, 45, 0x00},
    {picture_side, 61, 0x00},  {picture_side, 69, 0xd0},  {picture_side, 70, 0x6b},
    {picture_side, 71, 0x9f},  {picture_side, 72, 0x06},  {picture_side, 73, 0xc1},
    {picture_side, 74, 0x4b},  {picture_side, 75, 0x69},  {picture_side, 76, 0xff},
    {picture_side, 77, 0x1c},  {picture_side, 78, 0xd1},  {picture_side, 79, 0x43},
    {picture_side, 117, 0x01}, {picture_side, 121, 0x00}, {picture_ally, 0, 0x38},
    {picture_ally, 1, 0x11},   {picture_side, 13, 0x00},  {picture_side, 29, 0x04},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x00},  {picture_side, 69, 0xd0},
    {picture_side, 70, 0x6b},  {picture_side, 71, 0x9f},  {picture_side, 72, 0x06},
    {picture_side, 73, 0xc1},  {picture_side, 74, 0x4b},  {picture_side, 75, 0x69},
    {picture_side, 76, 0xff},  {picture_side, 77, 0x1c},  {picture_side, 78, 0xd1},
    {picture_side, 79, 0x43},  {picture_side, 117, 0x00}, {picture_side, 121, 0x00},
    {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},   {picture_side, 13, 0x00},
    {picture_side, 29, 0x04},  {picture_side, 45, 0x00},  {picture_side, 61, 0x00},
    {picture_side, 69, 0xd0},  {picture_side, 70, 0x6b},  {picture_side, 71, 0x9f},
    {picture_side, 72, 0x06},  {picture_side, 73, 0xc1},  {picture_side, 74, 0x4b},
    {picture_side, 75, 0x69},  {picture_side, 76, 0xff},  {picture_side, 77, 0x1c},
    {picture_side, 78, 0xd1},  {picture_side, 79, 0x43},  {picture_side, 117, 0x01},
    {picture_side, 121, 0x00}, {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},
    {picture_side, 13, 0x00},  {picture_side, 29, 0x04},  {picture_side, 45, 0x00},
    {picture_side, 61, 0x00},  {picture_side, 69, 0x00},  {picture_side, 73, 0x00},
    {picture_side, 77, 0x00},  {picture_side, 117, 0x00}, {picture_side, 121, 0x00},
    {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},   {picture_side, 13, 0x00},
    {picture_side, 29, 0x04},  {picture_side, 45, 0x00},  {picture_side, 61, 0x04},
    {picture_side, 69, 0xd0},  {picture_side, 70, 0x6b},  {picture_side, 71, 0x9f},
    {picture_side, 72, 0x06},  {picture_side, 73, 0xc1},  {picture_side, 74, 0x4b},
    {picture_side, 75, 0x69},  {picture_side, 76, 0xff},  {picture_side, 77, 0x1c},
    {picture_side, 78, 0xd1},  {picture_side, 79, 0x43},  {picture_side, 117, 0x01},
    {picture_side, 121, 0x01}, {picture_ally, 0, 0x38},   {picture_ally, 1, 0x11},
    {picture_pad, 0, 0x38},    {picture_pad, 1, 0x11},    {picture_side, 13, 0x00},
    {picture_side, 29, 0x04},  {picture_side, 45, 0x00},  {picture_side, 61, 0x00},
    {picture_side, 69, 0x00},  {picture_side, 73, 0x00},  {picture_side, 77, 0x00},
    {picture_side, 117, 0x00}, {picture_side, 121, 0x00}, {picture_ally, 0, 0x38},
    {picture_ally, 1, 0x11},   {picture_side, 13, 0x04},  {picture_side, 29, 0x00},
    {picture_side, 45, 0x04},  {picture_side, 61, 0x00},  {picture_side, 69, 0x00},
    {picture_side, 73, 0x00},  {picture_side, 77, 0x00},  {picture_side, 117, 0x00},
    {picture_side, 121, 0x00}, {picture_enemy, 0, 0x38},  {picture_enemy, 1, 0x11},
    {picture_marked, 0, 0x38}, {picture_marked, 1, 0x11}, {picture_side, 13, 0x00},
    {picture_side, 29, 0x00},  {picture_side, 45, 0x00},  {picture_side, 61, 0x00},
    {picture_side, 69, 0x00},  {picture_side, 73, 0x00},  {picture_side, 77, 0x00},
    {picture_side, 117, 0x00}, {picture_side, 121, 0x00}, {picture_side, 13, 0x00},
    {picture_side, 29, 0x00},  {picture_side, 45, 0x04},  {picture_side, 61, 0x00},
    {picture_side, 69, 0x00},  {picture_side, 73, 0x00},  {picture_side, 77, 0x00},
    {picture_side, 117, 0x00}, {picture_side, 121, 0x00}, {picture_marked, 0, 0x38},
    {picture_marked, 1, 0x11}, {picture_side, 13, 0x00},  {picture_side, 29, 0x00},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x00},  {picture_side, 69, 0x00},
    {picture_side, 73, 0x00},  {picture_side, 77, 0x00},  {picture_side, 117, 0x00},
    {picture_side, 121, 0x00}, {picture_side, 13, 0x00},  {picture_side, 29, 0x00},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x00},  {picture_side, 69, 0x00},
    {picture_side, 73, 0x00},  {picture_side, 77, 0x00},  {picture_side, 117, 0x00},
    {picture_side, 121, 0x00}, {picture_side, 13, 0x00},  {picture_side, 29, 0x00},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x00},  {picture_side, 69, 0x00},
    {picture_side, 73, 0x00},  {picture_side, 77, 0x00},  {picture_side, 117, 0x00},
    {picture_side, 121, 0x00}, {picture_side, 13, 0x00},  {picture_side, 29, 0x00},
    {picture_side, 45, 0x00},  {picture_side, 61, 0x00},  {picture_side, 69, 0x00},
    {picture_side, 73, 0x00},  {picture_side, 77, 0x00},  {picture_side, 117, 0x00},
    {picture_side, 121, 0x00},
};

enum PictureCalled : uint8_t { picture_calls_sight };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PictureCall {
    PictureCalled called{};
    uint8_t argument_count{};
    PictureRef arguments[2]{};
    PictureRef result{};
};

inline constexpr PictureCall picture_calls[] = {
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 624}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 624}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 1}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 0}},
    {picture_calls_sight, 2, {{picture_player, 0}, {picture_units, 312}}, {-1, 0}},
};
// End of reference cases vwxvtvprkn.

// Reference cases, generated: set ytjvywpstj, 7 cases. Do not edit by hand.
enum RefreshBuffer : int8_t { refresh_side, refresh_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RefreshCase {
    RefreshRef self{};
    uint32_t side_previous{};
    uint32_t game_tick{};
    RefreshRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into refresh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RefreshCase refresh_cases[] = {
    {{refresh_side, 0}, 3u, 9u, {refresh_game, 0}, 30u, false, 0, 0, 0, 0, 1},
    {{refresh_side, 0}, 3u, 10u, {refresh_game, 0}, 30u, true, 504210u, 0, 1, 1, 3},
    {{refresh_side, 0}, 3u, 11u, {refresh_game, 0}, 1u, true, 16807u, 1, 1, 4, 2},
    {{refresh_side, 0}, 4294967292u, 3u, {refresh_game, 0}, 31u, true, 521017u, 2, 4, 6, 2},
    {{refresh_side, 0}, 4294967292u, 2u, {refresh_game, 0}, 2u, false, 0, 6, 0, 8, 1},
    {{refresh_side, 0}, 3u, 4294967295u, {refresh_game, 0}, 8u, true, 134456u, 6, 4, 9, 2},
    {{refresh_side, 0}, 3u, 10u, {refresh_game, 0}, 31u, true, 521017u, 10, 1, 11, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RefreshChange refresh_changes[] = {
    {refresh_side, 257, 0x0a},
    {refresh_side, 257, 0x0b},
    {refresh_side, 257, 0x03},
    {refresh_side, 258, 0x00},
    {refresh_side, 259, 0x00},
    {refresh_side, 260, 0x00},
    {refresh_side, 257, 0xff},
    {refresh_side, 258, 0xff},
    {refresh_side, 259, 0xff},
    {refresh_side, 260, 0xff},
    {refresh_side, 257, 0x0a},
};

enum RefreshCalled : uint8_t {
    refresh_calls_bucket,
    refresh_calls_priority,
    refresh_calls_recount
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshCall {
    RefreshCalled called{};
    uint8_t argument_count{};
    RefreshRef arguments[1]{};
    RefreshRef result{};
};

inline constexpr RefreshCall refresh_calls[] = {
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_bucket, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_priority, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_bucket, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_bucket, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_bucket, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_bucket, 1, {{refresh_side, 0}}, {-1, 0}},
    {refresh_calls_recount, 1, {{refresh_side, 0}}, {-1, 0}},
};
// End of reference cases ytjvywpstj.

// Reference cases, generated: set ykgyyvnxwg, 3 cases. Do not edit by hand.
enum ReaderInitBuffer : int8_t { reader_init_reader };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReaderInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReaderInitCase {
    ReaderInitRef self{};
    uint32_t base{};
    uint32_t length{};
    /// Index into reader_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReaderInitCase reader_init_cases[] = {
    {{reader_init_reader, 0}, 1234u, 56u, 0, 25},
    {{reader_init_reader, 0}, 4294967295u, 3u, 25, 25},
    {{reader_init_reader, 0}, 0u, 0u, 50, 25},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReaderInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReaderInitChange reader_init_changes[] = {
    {reader_init_reader, 0, 0x00},   {reader_init_reader, 128, 0xd2},
    {reader_init_reader, 129, 0x04}, {reader_init_reader, 130, 0x00},
    {reader_init_reader, 131, 0x00}, {reader_init_reader, 132, 0x0a},
    {reader_init_reader, 133, 0x05}, {reader_init_reader, 134, 0x00},
    {reader_init_reader, 135, 0x00}, {reader_init_reader, 136, 0xd2},
    {reader_init_reader, 137, 0x04}, {reader_init_reader, 138, 0x00},
    {reader_init_reader, 139, 0x00}, {reader_init_reader, 140, 0x00},
    {reader_init_reader, 141, 0x00}, {reader_init_reader, 142, 0x00},
    {reader_init_reader, 143, 0x00}, {reader_init_reader, 144, 0x00},
    {reader_init_reader, 145, 0x00}, {reader_init_reader, 146, 0x00},
    {reader_init_reader, 147, 0x00}, {reader_init_reader, 148, 0x02},
    {reader_init_reader, 149, 0x01}, {reader_init_reader, 150, 0x00},
    {reader_init_reader, 151, 0x00}, {reader_init_reader, 0, 0x00},
    {reader_init_reader, 128, 0xff}, {reader_init_reader, 129, 0xff},
    {reader_init_reader, 130, 0xff}, {reader_init_reader, 131, 0xff},
    {reader_init_reader, 132, 0x02}, {reader_init_reader, 133, 0x00},
    {reader_init_reader, 134, 0x00}, {reader_init_reader, 135, 0x00},
    {reader_init_reader, 136, 0xff}, {reader_init_reader, 137, 0xff},
    {reader_init_reader, 138, 0xff}, {reader_init_reader, 139, 0xff},
    {reader_init_reader, 140, 0x00}, {reader_init_reader, 141, 0x00},
    {reader_init_reader, 142, 0x00}, {reader_init_reader, 143, 0x00},
    {reader_init_reader, 144, 0x00}, {reader_init_reader, 145, 0x00},
    {reader_init_reader, 146, 0x00}, {reader_init_reader, 147, 0x00},
    {reader_init_reader, 148, 0x02}, {reader_init_reader, 149, 0x01},
    {reader_init_reader, 150, 0x00}, {reader_init_reader, 151, 0x00},
    {reader_init_reader, 0, 0x00},   {reader_init_reader, 128, 0x00},
    {reader_init_reader, 129, 0x00}, {reader_init_reader, 130, 0x00},
    {reader_init_reader, 131, 0x00}, {reader_init_reader, 132, 0x00},
    {reader_init_reader, 133, 0x00}, {reader_init_reader, 134, 0x00},
    {reader_init_reader, 135, 0x00}, {reader_init_reader, 136, 0x00},
    {reader_init_reader, 137, 0x00}, {reader_init_reader, 138, 0x00},
    {reader_init_reader, 139, 0x00}, {reader_init_reader, 140, 0x00},
    {reader_init_reader, 141, 0x00}, {reader_init_reader, 142, 0x00},
    {reader_init_reader, 143, 0x00}, {reader_init_reader, 144, 0x00},
    {reader_init_reader, 145, 0x00}, {reader_init_reader, 146, 0x00},
    {reader_init_reader, 147, 0x00}, {reader_init_reader, 148, 0x02},
    {reader_init_reader, 149, 0x01}, {reader_init_reader, 150, 0x00},
    {reader_init_reader, 151, 0x00},
};
// End of reference cases ykgyyvnxwg.

// Reference cases, generated: set tsvghgsyqt, 30 cases. Do not edit by hand.
enum ReadTokenBuffer : int8_t { read_token_reader, read_token_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadTokenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadTokenCase {
    ReadTokenRef self{};
    uint8_t reader_word[16]{};
    ReadTokenRef reader_start{};
    ReadTokenRef reader_end{};
    ReadTokenRef reader_cursor{};
    uint32_t reader_error{};
    uint32_t reader_cached{};
    uint32_t reader_token{};
    uint8_t text_content[16]{};
    uint32_t result{};
    /// Index into read_token_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReadTokenCase read_token_cases[] = {
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 0},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0,
     2},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 4},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {9u, 10u, 32u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     2,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 6},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {9u, 52u, 50u, 46u, 53u, 33u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     5,
     6},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 6},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {119u, 111u, 114u, 100u, 50u, 36u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     11,
     7},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     18,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 3},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {45u, 46u, 53u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     45u,
     21,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     46u,
     24,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     44u,
     27,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 7},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {97u, 98u, 99u, 95u, 100u, 101u, 102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     30,
     5},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     258u,
     35,
     0},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 3},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {32u, 32u, 33u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     33u,
     35,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 7},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {13u, 65u, 122u, 90u, 48u, 57u, 126u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     38,
     7},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 4},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {11u, 12u, 66u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     45,
     4},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {126u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     126u,
     49,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 5},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {57u, 48u, 46u, 46u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     52,
     7},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 2},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {57u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     59,
     4},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {95u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     95u,
     63,
     3},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 4},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {122u, 90u, 97u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     66,
     6},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 6},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {49u, 50u, 51u, 97u, 98u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     72,
     5},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 6},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {57u, 57u, 57u, 57u, 57u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     77,
     8},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 3},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {97u, 45u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     85,
     3},
    {{read_token_reader, 0},
     {112u, 114u, 101u, 118u, 105u, 111u, 117u, 115u, 32u, 119u, 111u, 114u, 100u, 0u, 0u, 0u},
     {read_token_text, 3},
     {read_token_text, 7},
     {read_token_text, 3},
     0u,
     0u,
     258u,
     {120u, 120u, 120u, 97u, 98u, 99u, 33u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     88,
     6},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 0},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {97u, 98u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     94,
     2},
    {{read_token_reader, 0},
     {108u, 97u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 1},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     96,
     4},
    {{read_token_reader, 0},
     {97u, 98u, 99u, 100u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 2},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {52u, 50u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     257u,
     100,
     5},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 2},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {0u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     105,
     2},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 2},
     {read_token_text, 0},
     0u,
     0u,
     258u,
     {97u, 108u, 112u, 104u, 97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     256u,
     107,
     4},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 3},
     {read_token_text, 0},
     0u,
     2u,
     123u,
     {97u, 98u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     123u,
     111,
     1},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 2},
     {read_token_text, 0},
     1u,
     1u,
     7u,
     {50u, 51u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     258u,
     112,
     0},
    {{read_token_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_token_text, 0},
     {read_token_text, 3},
     {read_token_text, 0},
     3u,
     0u,
     258u,
     {49u, 50u, 51u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     258u,
     112,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadTokenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadTokenChange read_token_changes[] = {
    {read_token_reader, 148, 0x00}, {read_token_reader, 149, 0x00}, {read_token_reader, 136, 0x04},
    {read_token_reader, 148, 0x00}, {read_token_reader, 149, 0x00}, {read_token_reader, 0, 0x34},
    {read_token_reader, 1, 0x32},   {read_token_reader, 2, 0x2e},   {read_token_reader, 3, 0x35},
    {read_token_reader, 136, 0x05}, {read_token_reader, 148, 0x01}, {read_token_reader, 0, 0x77},
    {read_token_reader, 1, 0x6f},   {read_token_reader, 2, 0x72},   {read_token_reader, 3, 0x64},
    {read_token_reader, 4, 0x32},   {read_token_reader, 136, 0x05}, {read_token_reader, 148, 0x00},
    {read_token_reader, 0, 0x30},   {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x01},
    {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x2d}, {read_token_reader, 149, 0x00},
    {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x2e}, {read_token_reader, 149, 0x00},
    {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x2c}, {read_token_reader, 149, 0x00},
    {read_token_reader, 0, 0x61},   {read_token_reader, 1, 0x62},   {read_token_reader, 2, 0x63},
    {read_token_reader, 136, 0x03}, {read_token_reader, 148, 0x00}, {read_token_reader, 136, 0x03},
    {read_token_reader, 148, 0x21}, {read_token_reader, 149, 0x00}, {read_token_reader, 0, 0x41},
    {read_token_reader, 1, 0x7a},   {read_token_reader, 2, 0x5a},   {read_token_reader, 3, 0x30},
    {read_token_reader, 4, 0x39},   {read_token_reader, 136, 0x06}, {read_token_reader, 148, 0x00},
    {read_token_reader, 0, 0x42},   {read_token_reader, 1, 0x39},   {read_token_reader, 136, 0x04},
    {read_token_reader, 148, 0x00}, {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x7e},
    {read_token_reader, 149, 0x00}, {read_token_reader, 0, 0x39},   {read_token_reader, 1, 0x30},
    {read_token_reader, 2, 0x2e},   {read_token_reader, 3, 0x2e},   {read_token_reader, 4, 0x39},
    {read_token_reader, 136, 0x05}, {read_token_reader, 148, 0x01}, {read_token_reader, 0, 0x39},
    {read_token_reader, 1, 0x2e},   {read_token_reader, 136, 0x02}, {read_token_reader, 148, 0x01},
    {read_token_reader, 136, 0x01}, {read_token_reader, 148, 0x5f}, {read_token_reader, 149, 0x00},
    {read_token_reader, 0, 0x7a},   {read_token_reader, 1, 0x5a},   {read_token_reader, 2, 0x61},
    {read_token_reader, 3, 0x7a},   {read_token_reader, 136, 0x04}, {read_token_reader, 148, 0x00},
    {read_token_reader, 0, 0x31},   {read_token_reader, 1, 0x32},   {read_token_reader, 2, 0x33},
    {read_token_reader, 136, 0x03}, {read_token_reader, 148, 0x01}, {read_token_reader, 0, 0x39},
    {read_token_reader, 1, 0x39},   {read_token_reader, 2, 0x39},   {read_token_reader, 3, 0x39},
    {read_token_reader, 4, 0x39},   {read_token_reader, 5, 0x39},   {read_token_reader, 136, 0x06},
    {read_token_reader, 148, 0x01}, {read_token_reader, 0, 0x61},   {read_token_reader, 136, 0x01},
    {read_token_reader, 148, 0x00}, {read_token_reader, 0, 0x61},   {read_token_reader, 1, 0x62},
    {read_token_reader, 2, 0x63},   {read_token_reader, 3, 0x00},   {read_token_reader, 136, 0x06},
    {read_token_reader, 148, 0x00}, {read_token_reader, 148, 0x00}, {read_token_reader, 149, 0x00},
    {read_token_reader, 0, 0x61},   {read_token_reader, 1, 0x00},   {read_token_reader, 136, 0x01},
    {read_token_reader, 148, 0x00}, {read_token_reader, 0, 0x34},   {read_token_reader, 1, 0x32},
    {read_token_reader, 2, 0x00},   {read_token_reader, 136, 0x02}, {read_token_reader, 148, 0x01},
    {read_token_reader, 148, 0x00}, {read_token_reader, 149, 0x00}, {read_token_reader, 0, 0x61},
    {read_token_reader, 1, 0x6c},   {read_token_reader, 136, 0x02}, {read_token_reader, 148, 0x00},
    {read_token_reader, 144, 0x00},
};
// End of reference cases tsvghgsyqt.

// Reference cases, generated: set zyxyqhhmwy, 3 cases. Do not edit by hand.
enum ProfileErrorBuffer : int8_t {
    profile_error_reader,
    profile_error_text,
    profile_error_game,
    profile_error_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfileErrorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProfileErrorCase {
    ProfileErrorRef self{};
    ProfileErrorRef message{};
    uint8_t reader_word[16]{};
    ProfileErrorRef reader_start{};
    ProfileErrorRef reader_end{};
    ProfileErrorRef reader_cursor{};
    uint32_t reader_error{};
    uint32_t reader_cached{};
    uint32_t reader_token{};
    uint8_t text_content[16]{};
    ProfileErrorRef game_mission{};
    uint8_t mission_path[16]{};
    ProfileErrorRef match{};
    /// Index into profile_error_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into profile_error_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProfileErrorCase profile_error_cases[] = {
    {{profile_error_reader, 0},
     {profile_error_text, 0},
     {108u, 97u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_text, 0},
     {profile_error_text, 3},
     {profile_error_text, 0},
     0u,
     0u,
     258u,
     {98u, 97u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_game, 0},
     0,
     1,
     0,
     2},
    {{profile_error_reader, 0},
     {profile_error_text, 0},
     {108u, 97u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_text, 0},
     {profile_error_text, 3},
     {profile_error_text, 0},
     1u,
     0u,
     258u,
     {98u, 97u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_game, 0},
     1,
     0,
     2,
     0},
    {{profile_error_reader, 0},
     {profile_error_text, 0},
     {108u, 97u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_text, 0},
     {profile_error_text, 3},
     {profile_error_text, 0},
     3u,
     0u,
     258u,
     {98u, 97u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {profile_error_game, 0},
     1,
     1,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProfileErrorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProfileErrorChange profile_error_changes[] = {
    {profile_error_reader, 140, 0x01},
    {profile_error_reader, 140, 0x01},
};

enum ProfileErrorCalled : uint8_t { profile_error_calls_profile, profile_error_calls_format };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProfileErrorCall {
    ProfileErrorCalled called{};
    uint8_t argument_count{};
    ProfileErrorRef arguments[5]{};
    ProfileErrorRef result{};
};

inline constexpr ProfileErrorCall profile_error_calls[] = {
    {profile_error_calls_profile,
     2,
     {{profile_error_mission, 0}, {-1, 6}},
     {profile_error_mission, 1796}},
    {profile_error_calls_format,
     5,
     {{-2, 0},
      {-3, 0},
      {profile_error_mission, 1796},
      {profile_error_text, 0},
      {profile_error_reader, 0}},
     {-1, 0}},
};
// End of reference cases zyxyqhhmwy.

// Reference cases, generated: set ztyjhgmnxs, 11 cases. Do not edit by hand.
enum ReadIntBuffer : int8_t { read_int_reader, read_int_text, read_int_game, read_int_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadIntRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadIntCase {
    ReadIntRef self{};
    uint8_t reader_word[16]{};
    ReadIntRef reader_start{};
    ReadIntRef reader_end{};
    ReadIntRef reader_cursor{};
    uint32_t reader_error{};
    uint32_t reader_cached{};
    uint32_t reader_token{};
    uint8_t text_content[16]{};
    ReadIntRef game_mission{};
    uint8_t mission_path[16]{};
    ReadIntRef match{};
    int32_t result{};
    /// Index into read_int_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_int_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadIntCase read_int_cases[] = {
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 5},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {49u, 50u, 46u, 53u, 54u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     12,
     0,
     7,
     0,
     0},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 6},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {32u, 32u, 49u, 50u, 51u, 52u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     1234,
     7,
     6,
     0,
     0},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 1},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     0,
     13,
     3,
     0,
     0},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 10},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {52u, 50u, 57u, 52u, 57u, 54u, 55u, 50u, 57u, 55u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     1,
     16,
     12,
     0,
     0},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 3},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {45u, 49u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     0,
     28,
     4,
     0,
     2},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 3},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {102u, 111u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     0,
     32,
     6,
     2,
     2},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 0},
     {read_int_text, 0},
     0u,
     0u,
     258u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     0,
     38,
     3,
     4,
     2},
    {{read_int_reader, 0},
     {32u, 45u, 50u, 49u, 55u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 0},
     {read_int_text, 0},
     0u,
     1u,
     257u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     -217,
     41,
     1,
     6,
     0},
    {{read_int_reader, 0},
     {43u, 49u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 0},
     {read_int_text, 0},
     0u,
     1u,
     257u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     19,
     42,
     1,
     6,
     0},
    {{read_int_reader, 0},
     {45u, 50u, 49u, 52u, 55u, 52u, 56u, 51u, 54u, 52u, 56u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 0},
     {read_int_text, 0},
     0u,
     1u,
     257u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     (-2147483647 - 1),
     43,
     1,
     6,
     0},
    {{read_int_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_text, 0},
     {read_int_text, 2},
     {read_int_text, 0},
     2u,
     0u,
     258u,
     {55u, 55u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_mission, 0},
     {115u, 97u, 109u, 112u, 108u, 101u, 46u, 97u, 105u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {read_int_game, 0},
     0,
     44,
     1,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadIntChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadIntChange read_int_changes[] = {
    {read_int_reader, 0, 0x31},   {read_int_reader, 1, 0x32},   {read_int_reader, 2, 0x2e},
    {read_int_reader, 3, 0x35},   {read_int_reader, 4, 0x36},   {read_int_reader, 136, 0x05},
    {read_int_reader, 148, 0x01}, {read_int_reader, 0, 0x31},   {read_int_reader, 1, 0x32},
    {read_int_reader, 2, 0x33},   {read_int_reader, 3, 0x34},   {read_int_reader, 136, 0x06},
    {read_int_reader, 148, 0x01}, {read_int_reader, 0, 0x30},   {read_int_reader, 136, 0x01},
    {read_int_reader, 148, 0x01}, {read_int_reader, 0, 0x34},   {read_int_reader, 1, 0x32},
    {read_int_reader, 2, 0x39},   {read_int_reader, 3, 0x34},   {read_int_reader, 4, 0x39},
    {read_int_reader, 5, 0x36},   {read_int_reader, 6, 0x37},   {read_int_reader, 7, 0x32},
    {read_int_reader, 8, 0x39},   {read_int_reader, 9, 0x37},   {read_int_reader, 136, 0x0a},
    {read_int_reader, 148, 0x01}, {read_int_reader, 136, 0x01}, {read_int_reader, 140, 0x01},
    {read_int_reader, 148, 0x2d}, {read_int_reader, 149, 0x00}, {read_int_reader, 0, 0x66},
    {read_int_reader, 1, 0x6f},   {read_int_reader, 2, 0x6f},   {read_int_reader, 136, 0x03},
    {read_int_reader, 140, 0x01}, {read_int_reader, 148, 0x00}, {read_int_reader, 140, 0x01},
    {read_int_reader, 148, 0x00}, {read_int_reader, 149, 0x00}, {read_int_reader, 144, 0x00},
    {read_int_reader, 144, 0x00}, {read_int_reader, 144, 0x00}, {read_int_reader, 140, 0x01},
};

enum ReadIntCalled : uint8_t { read_int_calls_profile, read_int_calls_format };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadIntCall {
    ReadIntCalled called{};
    uint8_t argument_count{};
    ReadIntRef arguments[5]{};
    ReadIntRef result{};
};

inline constexpr ReadIntCall read_int_calls[] = {
    {read_int_calls_profile, 2, {{read_int_mission, 0}, {-1, 6}}, {read_int_mission, 1796}},
    {read_int_calls_format,
     5,
     {{-2, 0}, {-3, 0}, {read_int_mission, 1796}, {-3, 0}, {read_int_reader, 0}},
     {-1, 0}},
    {read_int_calls_profile, 2, {{read_int_mission, 0}, {-1, 6}}, {read_int_mission, 1796}},
    {read_int_calls_format,
     5,
     {{-2, 0}, {-3, 0}, {read_int_mission, 1796}, {-3, 0}, {read_int_reader, 0}},
     {-1, 0}},
    {read_int_calls_profile, 2, {{read_int_mission, 0}, {-1, 6}}, {read_int_mission, 1796}},
    {read_int_calls_format,
     5,
     {{-2, 0}, {-3, 0}, {read_int_mission, 1796}, {-3, 0}, {read_int_reader, 0}},
     {-1, 0}},
};
// End of reference cases ztyjhgmnxs.

// Reference cases, generated: set wynyvhvynh, 3 cases. Do not edit by hand.
enum WordBoundBuffer : int8_t { word_bound_reader, word_bound_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordBoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WordBoundCase {
    WordBoundRef self{};
    uint8_t reader_word[16]{};
    WordBoundRef reader_start{};
    WordBoundRef reader_end{};
    WordBoundRef reader_cursor{};
    uint32_t reader_error{};
    uint32_t reader_cached{};
    uint32_t reader_token{};
    uint32_t result{};
    /// Index into word_bound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WordBoundCase word_bound_cases[] = {
    {{word_bound_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {word_bound_text, 0},
     {word_bound_text, 126},
     {word_bound_text, 0},
     0u,
     0u,
     1u,
     256u,
     0,
     129},
    {{word_bound_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {word_bound_text, 0},
     {word_bound_text, 127},
     {word_bound_text, 0},
     0u,
     0u,
     1u,
     258u,
     129,
     130},
    {{word_bound_reader, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {word_bound_text, 0},
     {word_bound_text, 128},
     {word_bound_text, 0},
     0u,
     0u,
     1u,
     258u,
     259,
     130},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WordBoundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WordBoundChange word_bound_changes[] = {
    {word_bound_reader, 0, 0x61},   {word_bound_reader, 1, 0x61},   {word_bound_reader, 2, 0x61},
    {word_bound_reader, 3, 0x61},   {word_bound_reader, 4, 0x61},   {word_bound_reader, 5, 0x61},
    {word_bound_reader, 6, 0x61},   {word_bound_reader, 7, 0x61},   {word_bound_reader, 8, 0x61},
    {word_bound_reader, 9, 0x61},   {word_bound_reader, 10, 0x61},  {word_bound_reader, 11, 0x61},
    {word_bound_reader, 12, 0x61},  {word_bound_reader, 13, 0x61},  {word_bound_reader, 14, 0x61},
    {word_bound_reader, 15, 0x61},  {word_bound_reader, 16, 0x61},  {word_bound_reader, 17, 0x61},
    {word_bound_reader, 18, 0x61},  {word_bound_reader, 19, 0x61},  {word_bound_reader, 20, 0x61},
    {word_bound_reader, 21, 0x61},  {word_bound_reader, 22, 0x61},  {word_bound_reader, 23, 0x61},
    {word_bound_reader, 24, 0x61},  {word_bound_reader, 25, 0x61},  {word_bound_reader, 26, 0x61},
    {word_bound_reader, 27, 0x61},  {word_bound_reader, 28, 0x61},  {word_bound_reader, 29, 0x61},
    {word_bound_reader, 30, 0x61},  {word_bound_reader, 31, 0x61},  {word_bound_reader, 32, 0x61},
    {word_bound_reader, 33, 0x61},  {word_bound_reader, 34, 0x61},  {word_bound_reader, 35, 0x61},
    {word_bound_reader, 36, 0x61},  {word_bound_reader, 37, 0x61},  {word_bound_reader, 38, 0x61},
    {word_bound_reader, 39, 0x61},  {word_bound_reader, 40, 0x61},  {word_bound_reader, 41, 0x61},
    {word_bound_reader, 42, 0x61},  {word_bound_reader, 43, 0x61},  {word_bound_reader, 44, 0x61},
    {word_bound_reader, 45, 0x61},  {word_bound_reader, 46, 0x61},  {word_bound_reader, 47, 0x61},
    {word_bound_reader, 48, 0x61},  {word_bound_reader, 49, 0x61},  {word_bound_reader, 50, 0x61},
    {word_bound_reader, 51, 0x61},  {word_bound_reader, 52, 0x61},  {word_bound_reader, 53, 0x61},
    {word_bound_reader, 54, 0x61},  {word_bound_reader, 55, 0x61},  {word_bound_reader, 56, 0x61},
    {word_bound_reader, 57, 0x61},  {word_bound_reader, 58, 0x61},  {word_bound_reader, 59, 0x61},
    {word_bound_reader, 60, 0x61},  {word_bound_reader, 61, 0x61},  {word_bound_reader, 62, 0x61},
    {word_bound_reader, 63, 0x61},  {word_bound_reader, 64, 0x61},  {word_bound_reader, 65, 0x61},
    {word_bound_reader, 66, 0x61},  {word_bound_reader, 67, 0x61},  {word_bound_reader, 68, 0x61},
    {word_bound_reader, 69, 0x61},  {word_bound_reader, 70, 0x61},  {word_bound_reader, 71, 0x61},
    {word_bound_reader, 72, 0x61},  {word_bound_reader, 73, 0x61},  {word_bound_reader, 74, 0x61},
    {word_bound_reader, 75, 0x61},  {word_bound_reader, 76, 0x61},  {word_bound_reader, 77, 0x61},
    {word_bound_reader, 78, 0x61},  {word_bound_reader, 79, 0x61},  {word_bound_reader, 80, 0x61},
    {word_bound_reader, 81, 0x61},  {word_bound_reader, 82, 0x61},  {word_bound_reader, 83, 0x61},
    {word_bound_reader, 84, 0x61},  {word_bound_reader, 85, 0x61},  {word_bound_reader, 86, 0x61},
    {word_bound_reader, 87, 0x61},  {word_bound_reader, 88, 0x61},  {word_bound_reader, 89, 0x61},
    {word_bound_reader, 90, 0x61},  {word_bound_reader, 91, 0x61},  {word_bound_reader, 92, 0x61},
    {word_bound_reader, 93, 0x61},  {word_bound_reader, 94, 0x61},  {word_bound_reader, 95, 0x61},
    {word_bound_reader, 96, 0x61},  {word_bound_reader, 97, 0x61},  {word_bound_reader, 98, 0x61},
    {word_bound_reader, 99, 0x61},  {word_bound_reader, 100, 0x61}, {word_bound_reader, 101, 0x61},
    {word_bound_reader, 102, 0x61}, {word_bound_reader, 103, 0x61}, {word_bound_reader, 104, 0x61},
    {word_bound_reader, 105, 0x61}, {word_bound_reader, 106, 0x61}, {word_bound_reader, 107, 0x61},
    {word_bound_reader, 108, 0x61}, {word_bound_reader, 109, 0x61}, {word_bound_reader, 110, 0x61},
    {word_bound_reader, 111, 0x61}, {word_bound_reader, 112, 0x61}, {word_bound_reader, 113, 0x61},
    {word_bound_reader, 114, 0x61}, {word_bound_reader, 115, 0x61}, {word_bound_reader, 116, 0x61},
    {word_bound_reader, 117, 0x61}, {word_bound_reader, 118, 0x61}, {word_bound_reader, 119, 0x61},
    {word_bound_reader, 120, 0x61}, {word_bound_reader, 121, 0x61}, {word_bound_reader, 122, 0x61},
    {word_bound_reader, 123, 0x61}, {word_bound_reader, 124, 0x61}, {word_bound_reader, 125, 0x61},
    {word_bound_reader, 136, 0x7e}, {word_bound_reader, 148, 0x00}, {word_bound_reader, 149, 0x01},
    {word_bound_reader, 0, 0x61},   {word_bound_reader, 1, 0x61},   {word_bound_reader, 2, 0x61},
    {word_bound_reader, 3, 0x61},   {word_bound_reader, 4, 0x61},   {word_bound_reader, 5, 0x61},
    {word_bound_reader, 6, 0x61},   {word_bound_reader, 7, 0x61},   {word_bound_reader, 8, 0x61},
    {word_bound_reader, 9, 0x61},   {word_bound_reader, 10, 0x61},  {word_bound_reader, 11, 0x61},
    {word_bound_reader, 12, 0x61},  {word_bound_reader, 13, 0x61},  {word_bound_reader, 14, 0x61},
    {word_bound_reader, 15, 0x61},  {word_bound_reader, 16, 0x61},  {word_bound_reader, 17, 0x61},
    {word_bound_reader, 18, 0x61},  {word_bound_reader, 19, 0x61},  {word_bound_reader, 20, 0x61},
    {word_bound_reader, 21, 0x61},  {word_bound_reader, 22, 0x61},  {word_bound_reader, 23, 0x61},
    {word_bound_reader, 24, 0x61},  {word_bound_reader, 25, 0x61},  {word_bound_reader, 26, 0x61},
    {word_bound_reader, 27, 0x61},  {word_bound_reader, 28, 0x61},  {word_bound_reader, 29, 0x61},
    {word_bound_reader, 30, 0x61},  {word_bound_reader, 31, 0x61},  {word_bound_reader, 32, 0x61},
    {word_bound_reader, 33, 0x61},  {word_bound_reader, 34, 0x61},  {word_bound_reader, 35, 0x61},
    {word_bound_reader, 36, 0x61},  {word_bound_reader, 37, 0x61},  {word_bound_reader, 38, 0x61},
    {word_bound_reader, 39, 0x61},  {word_bound_reader, 40, 0x61},  {word_bound_reader, 41, 0x61},
    {word_bound_reader, 42, 0x61},  {word_bound_reader, 43, 0x61},  {word_bound_reader, 44, 0x61},
    {word_bound_reader, 45, 0x61},  {word_bound_reader, 46, 0x61},  {word_bound_reader, 47, 0x61},
    {word_bound_reader, 48, 0x61},  {word_bound_reader, 49, 0x61},  {word_bound_reader, 50, 0x61},
    {word_bound_reader, 51, 0x61},  {word_bound_reader, 52, 0x61},  {word_bound_reader, 53, 0x61},
    {word_bound_reader, 54, 0x61},  {word_bound_reader, 55, 0x61},  {word_bound_reader, 56, 0x61},
    {word_bound_reader, 57, 0x61},  {word_bound_reader, 58, 0x61},  {word_bound_reader, 59, 0x61},
    {word_bound_reader, 60, 0x61},  {word_bound_reader, 61, 0x61},  {word_bound_reader, 62, 0x61},
    {word_bound_reader, 63, 0x61},  {word_bound_reader, 64, 0x61},  {word_bound_reader, 65, 0x61},
    {word_bound_reader, 66, 0x61},  {word_bound_reader, 67, 0x61},  {word_bound_reader, 68, 0x61},
    {word_bound_reader, 69, 0x61},  {word_bound_reader, 70, 0x61},  {word_bound_reader, 71, 0x61},
    {word_bound_reader, 72, 0x61},  {word_bound_reader, 73, 0x61},  {word_bound_reader, 74, 0x61},
    {word_bound_reader, 75, 0x61},  {word_bound_reader, 76, 0x61},  {word_bound_reader, 77, 0x61},
    {word_bound_reader, 78, 0x61},  {word_bound_reader, 79, 0x61},  {word_bound_reader, 80, 0x61},
    {word_bound_reader, 81, 0x61},  {word_bound_reader, 82, 0x61},  {word_bound_reader, 83, 0x61},
    {word_bound_reader, 84, 0x61},  {word_bound_reader, 85, 0x61},  {word_bound_reader, 86, 0x61},
    {word_bound_reader, 87, 0x61},  {word_bound_reader, 88, 0x61},  {word_bound_reader, 89, 0x61},
    {word_bound_reader, 90, 0x61},  {word_bound_reader, 91, 0x61},  {word_bound_reader, 92, 0x61},
    {word_bound_reader, 93, 0x61},  {word_bound_reader, 94, 0x61},  {word_bound_reader, 95, 0x61},
    {word_bound_reader, 96, 0x61},  {word_bound_reader, 97, 0x61},  {word_bound_reader, 98, 0x61},
    {word_bound_reader, 99, 0x61},  {word_bound_reader, 100, 0x61}, {word_bound_reader, 101, 0x61},
    {word_bound_reader, 102, 0x61}, {word_bound_reader, 103, 0x61}, {word_bound_reader, 104, 0x61},
    {word_bound_reader, 105, 0x61}, {word_bound_reader, 106, 0x61}, {word_bound_reader, 107, 0x61},
    {word_bound_reader, 108, 0x61}, {word_bound_reader, 109, 0x61}, {word_bound_reader, 110, 0x61},
    {word_bound_reader, 111, 0x61}, {word_bound_reader, 112, 0x61}, {word_bound_reader, 113, 0x61},
    {word_bound_reader, 114, 0x61}, {word_bound_reader, 115, 0x61}, {word_bound_reader, 116, 0x61},
    {word_bound_reader, 117, 0x61}, {word_bound_reader, 118, 0x61}, {word_bound_reader, 119, 0x61},
    {word_bound_reader, 120, 0x61}, {word_bound_reader, 121, 0x61}, {word_bound_reader, 122, 0x61},
    {word_bound_reader, 123, 0x61}, {word_bound_reader, 124, 0x61}, {word_bound_reader, 125, 0x61},
    {word_bound_reader, 126, 0x61}, {word_bound_reader, 136, 0x7f}, {word_bound_reader, 148, 0x02},
    {word_bound_reader, 149, 0x01}, {word_bound_reader, 0, 0x61},   {word_bound_reader, 1, 0x61},
    {word_bound_reader, 2, 0x61},   {word_bound_reader, 3, 0x61},   {word_bound_reader, 4, 0x61},
    {word_bound_reader, 5, 0x61},   {word_bound_reader, 6, 0x61},   {word_bound_reader, 7, 0x61},
    {word_bound_reader, 8, 0x61},   {word_bound_reader, 9, 0x61},   {word_bound_reader, 10, 0x61},
    {word_bound_reader, 11, 0x61},  {word_bound_reader, 12, 0x61},  {word_bound_reader, 13, 0x61},
    {word_bound_reader, 14, 0x61},  {word_bound_reader, 15, 0x61},  {word_bound_reader, 16, 0x61},
    {word_bound_reader, 17, 0x61},  {word_bound_reader, 18, 0x61},  {word_bound_reader, 19, 0x61},
    {word_bound_reader, 20, 0x61},  {word_bound_reader, 21, 0x61},  {word_bound_reader, 22, 0x61},
    {word_bound_reader, 23, 0x61},  {word_bound_reader, 24, 0x61},  {word_bound_reader, 25, 0x61},
    {word_bound_reader, 26, 0x61},  {word_bound_reader, 27, 0x61},  {word_bound_reader, 28, 0x61},
    {word_bound_reader, 29, 0x61},  {word_bound_reader, 30, 0x61},  {word_bound_reader, 31, 0x61},
    {word_bound_reader, 32, 0x61},  {word_bound_reader, 33, 0x61},  {word_bound_reader, 34, 0x61},
    {word_bound_reader, 35, 0x61},  {word_bound_reader, 36, 0x61},  {word_bound_reader, 37, 0x61},
    {word_bound_reader, 38, 0x61},  {word_bound_reader, 39, 0x61},  {word_bound_reader, 40, 0x61},
    {word_bound_reader, 41, 0x61},  {word_bound_reader, 42, 0x61},  {word_bound_reader, 43, 0x61},
    {word_bound_reader, 44, 0x61},  {word_bound_reader, 45, 0x61},  {word_bound_reader, 46, 0x61},
    {word_bound_reader, 47, 0x61},  {word_bound_reader, 48, 0x61},  {word_bound_reader, 49, 0x61},
    {word_bound_reader, 50, 0x61},  {word_bound_reader, 51, 0x61},  {word_bound_reader, 52, 0x61},
    {word_bound_reader, 53, 0x61},  {word_bound_reader, 54, 0x61},  {word_bound_reader, 55, 0x61},
    {word_bound_reader, 56, 0x61},  {word_bound_reader, 57, 0x61},  {word_bound_reader, 58, 0x61},
    {word_bound_reader, 59, 0x61},  {word_bound_reader, 60, 0x61},  {word_bound_reader, 61, 0x61},
    {word_bound_reader, 62, 0x61},  {word_bound_reader, 63, 0x61},  {word_bound_reader, 64, 0x61},
    {word_bound_reader, 65, 0x61},  {word_bound_reader, 66, 0x61},  {word_bound_reader, 67, 0x61},
    {word_bound_reader, 68, 0x61},  {word_bound_reader, 69, 0x61},  {word_bound_reader, 70, 0x61},
    {word_bound_reader, 71, 0x61},  {word_bound_reader, 72, 0x61},  {word_bound_reader, 73, 0x61},
    {word_bound_reader, 74, 0x61},  {word_bound_reader, 75, 0x61},  {word_bound_reader, 76, 0x61},
    {word_bound_reader, 77, 0x61},  {word_bound_reader, 78, 0x61},  {word_bound_reader, 79, 0x61},
    {word_bound_reader, 80, 0x61},  {word_bound_reader, 81, 0x61},  {word_bound_reader, 82, 0x61},
    {word_bound_reader, 83, 0x61},  {word_bound_reader, 84, 0x61},  {word_bound_reader, 85, 0x61},
    {word_bound_reader, 86, 0x61},  {word_bound_reader, 87, 0x61},  {word_bound_reader, 88, 0x61},
    {word_bound_reader, 89, 0x61},  {word_bound_reader, 90, 0x61},  {word_bound_reader, 91, 0x61},
    {word_bound_reader, 92, 0x61},  {word_bound_reader, 93, 0x61},  {word_bound_reader, 94, 0x61},
    {word_bound_reader, 95, 0x61},  {word_bound_reader, 96, 0x61},  {word_bound_reader, 97, 0x61},
    {word_bound_reader, 98, 0x61},  {word_bound_reader, 99, 0x61},  {word_bound_reader, 100, 0x61},
    {word_bound_reader, 101, 0x61}, {word_bound_reader, 102, 0x61}, {word_bound_reader, 103, 0x61},
    {word_bound_reader, 104, 0x61}, {word_bound_reader, 105, 0x61}, {word_bound_reader, 106, 0x61},
    {word_bound_reader, 107, 0x61}, {word_bound_reader, 108, 0x61}, {word_bound_reader, 109, 0x61},
    {word_bound_reader, 110, 0x61}, {word_bound_reader, 111, 0x61}, {word_bound_reader, 112, 0x61},
    {word_bound_reader, 113, 0x61}, {word_bound_reader, 114, 0x61}, {word_bound_reader, 115, 0x61},
    {word_bound_reader, 116, 0x61}, {word_bound_reader, 117, 0x61}, {word_bound_reader, 118, 0x61},
    {word_bound_reader, 119, 0x61}, {word_bound_reader, 120, 0x61}, {word_bound_reader, 121, 0x61},
    {word_bound_reader, 122, 0x61}, {word_bound_reader, 123, 0x61}, {word_bound_reader, 124, 0x61},
    {word_bound_reader, 125, 0x61}, {word_bound_reader, 126, 0x61}, {word_bound_reader, 136, 0x7f},
    {word_bound_reader, 148, 0x02}, {word_bound_reader, 149, 0x01},
};
// End of reference cases wynyvhvynh.

// Reference cases, generated: set tqyttzkmms, 9 cases. Do not edit by hand.
enum SquadCreateBuffer : int8_t { squad_create_command, squad_create_game, squad_create_option };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadCreateCase {
    const char* name{};
    SquadCreateRef console{};
    uint8_t game_seat{};
    uint8_t option_first{};
    uint8_t option_second{};
    SquadCreateRef match{};
    /// Index into squad_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadCreateCase squad_create_cases[] = {
    {"create 0", {squad_create_command, 0}, 0u, 0u, 0u, {squad_create_game, 0}, 0, 1},
    {"create 1", {squad_create_command, 0}, 9u, 70u, 1u, {squad_create_game, 0}, 1, 5},
    {"create 99", {squad_create_command, 0}, 2u, 102u, 0u, {squad_create_game, 0}, 6, 5},
    {"create 100", {squad_create_command, 0}, 3u, 0u, 0u, {squad_create_game, 0}, 11, 1},
    {"create -1", {squad_create_command, 0}, 4u, 0u, 0u, {squad_create_game, 0}, 12, 1},
    {"create 35", {squad_create_command, 0}, 5u, 0u, 0u, {squad_create_game, 0}, 13, 5},
    {"create 48", {squad_create_command, 0}, 6u, 103u, 102u, {squad_create_game, 0}, 18, 5},
    {"create 51", {squad_create_command, 0}, 7u, 255u, 70u, {squad_create_game, 0}, 23, 5},
    {"create 67", {squad_create_command, 0}, 8u, 101u, 102u, {squad_create_game, 0}, 28, 5},
};

enum SquadCreateCalled : uint8_t {
    squad_create_calls_token_int,
    squad_create_calls_play,
    squad_create_calls_token_text,
    squad_create_calls_mark,
    squad_create_calls_assign
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadCreateCall {
    SquadCreateCalled called{};
    uint8_t argument_count{};
    SquadCreateRef arguments[4]{};
    SquadCreateRef result{};
};

inline constexpr SquadCreateCall squad_create_calls[] = {
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 11668}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 1}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 99}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 9764}, {-1, 99}, {-1, 1}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 99}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 100}},
    {squad_create_calls_token_int,
     3,
     {{squad_create_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967295}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 35}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 10580}, {-1, 35}, {-1, 0}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 35}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 48}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 10852}, {-1, 48}, {-1, 0}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 48}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 51}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 11124}, {-1, 51}, {-1, 0}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 51}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_create_calls_token_int, 3, {{squad_create_command, 0}, {-1, 1}, {-1, 0}}, {-1, 67}},
    {squad_create_calls_token_text,
     3,
     {{squad_create_command, 0}, {-1, 2}, {-3, 0}},
     {squad_create_option, 0}},
    {squad_create_calls_mark, 3, {{squad_create_game, 11396}, {-1, 67}, {-1, 0}}, {-1, 0}},
    {squad_create_calls_assign, 1, {{-1, 67}}, {-1, 0}},
    {squad_create_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases tqyttzkmms.
// Reference cases, generated: set kvmhmqzpys, 6 cases. Do not edit by hand.
enum SquadSelectBuffer : int8_t { squad_select_command };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadSelectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadSelectCase {
    const char* name{};
    SquadSelectRef console{};
    /// Index into squad_select_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadSelectCase squad_select_cases[] = {
    {"select 0", {squad_select_command, 0}, 0, 1},
    {"select 1", {squad_select_command, 0}, 1, 3},
    {"select 99", {squad_select_command, 0}, 4, 3},
    {"select 100", {squad_select_command, 0}, 7, 1},
    {"select -1", {squad_select_command, 0}, 8, 1},
    {"select 41", {squad_select_command, 0}, 9, 3},
};

enum SquadSelectCalled : uint8_t {
    squad_select_calls_token_int,
    squad_select_calls_play,
    squad_select_calls_recall
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadSelectCall {
    SquadSelectCalled called{};
    uint8_t argument_count{};
    SquadSelectRef arguments[4]{};
    SquadSelectRef result{};
};

inline constexpr SquadSelectCall squad_select_calls[] = {
    {squad_select_calls_token_int, 3, {{squad_select_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {squad_select_calls_token_int, 3, {{squad_select_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {squad_select_calls_recall, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {squad_select_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_select_calls_token_int, 3, {{squad_select_command, 0}, {-1, 1}, {-1, 0}}, {-1, 99}},
    {squad_select_calls_recall, 2, {{-1, 99}, {-1, 0}}, {-1, 1}},
    {squad_select_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_select_calls_token_int, 3, {{squad_select_command, 0}, {-1, 1}, {-1, 0}}, {-1, 100}},
    {squad_select_calls_token_int,
     3,
     {{squad_select_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967295}},
    {squad_select_calls_token_int, 3, {{squad_select_command, 0}, {-1, 1}, {-1, 0}}, {-1, 41}},
    {squad_select_calls_recall, 2, {{-1, 41}, {-1, 0}}, {-1, 0}},
    {squad_select_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases kvmhmqzpys.
// Reference cases, generated: set hyssnxpstr, 6 cases. Do not edit by hand.
enum SquadAddBuffer : int8_t { squad_add_command };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadAddRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadAddCase {
    const char* name{};
    SquadAddRef console{};
    /// Index into squad_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadAddCase squad_add_cases[] = {
    {"add 0", {squad_add_command, 0}, 0, 1},
    {"add 1", {squad_add_command, 0}, 1, 3},
    {"add 99", {squad_add_command, 0}, 4, 3},
    {"add 100", {squad_add_command, 0}, 7, 1},
    {"add -1", {squad_add_command, 0}, 8, 1},
    {"add 41", {squad_add_command, 0}, 9, 3},
};

enum SquadAddCalled : uint8_t {
    squad_add_calls_token_int,
    squad_add_calls_play,
    squad_add_calls_recall
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadAddCall {
    SquadAddCalled called{};
    uint8_t argument_count{};
    SquadAddRef arguments[4]{};
    SquadAddRef result{};
};

inline constexpr SquadAddCall squad_add_calls[] = {
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {squad_add_calls_recall, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {squad_add_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 99}},
    {squad_add_calls_recall, 2, {{-1, 99}, {-1, 1}}, {-1, 1}},
    {squad_add_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 100}},
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967295}},
    {squad_add_calls_token_int, 3, {{squad_add_command, 0}, {-1, 1}, {-1, 0}}, {-1, 41}},
    {squad_add_calls_recall, 2, {{-1, 41}, {-1, 1}}, {-1, 0}},
    {squad_add_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases hyssnxpstr.
// Reference cases, generated: set jnnnvgjwgg, 3 cases. Do not edit by hand.
enum SquadAllocateBuffer : int8_t { squad_allocate_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadAllocateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadAllocateCase {
    const char* name{};
    SquadAllocateRef seat{};
    SquadAllocateRef player_squads{};
    /// Index into squad_allocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_allocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadAllocateCase squad_allocate_cases[] = {
    {"all slots", {squad_allocate_player, 0}, {-1, 7}, 0, 4, 0, 101},
    {"zero base", {squad_allocate_player, 0}, {-1, 9}, 4, 1, 101, 100},
    {"slot one wraps to zero", {squad_allocate_player, 0}, {-1, 8}, 5, 4, 201, 100},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SquadAllocateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SquadAllocateChange squad_allocate_changes[] = {
    {squad_allocate_player, 132, 0x40},
    {squad_allocate_player, 133, 0x30},
    {squad_allocate_player, 134, 0x20},
    {squad_allocate_player, 135, 0x10},
    {squad_allocate_player, 132, 0x00},
    {squad_allocate_player, 132, 0x3c},
    {squad_allocate_player, 133, 0xff},
    {squad_allocate_player, 134, 0xff},
    {squad_allocate_player, 135, 0xff},
};

enum SquadAllocateCalled : uint8_t {
    squad_allocate_calls_allocate,
    squad_allocate_calls_initialize
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadAllocateCall {
    SquadAllocateCalled called{};
    uint8_t argument_count{};
    SquadAllocateRef arguments[3]{};
    SquadAllocateRef result{};
};

inline constexpr SquadAllocateCall squad_allocate_calls[] = {
    {squad_allocate_calls_allocate, 2, {{-3, 0}, {-1, 19600}}, {-1, 270544960}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270544960}, {squad_allocate_player, 0}, {-1, 0}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270545156}, {squad_allocate_player, 0}, {-1, 1}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270545352}, {squad_allocate_player, 0}, {-1, 2}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270545548}, {squad_allocate_player, 0}, {-1, 3}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270545744}, {squad_allocate_player, 0}, {-1, 4}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270545940}, {squad_allocate_player, 0}, {-1, 5}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270546136}, {squad_allocate_player, 0}, {-1, 6}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270546332}, {squad_allocate_player, 0}, {-1, 7}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270546528}, {squad_allocate_player, 0}, {-1, 8}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270546724}, {squad_allocate_player, 0}, {-1, 9}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270546920}, {squad_allocate_player, 0}, {-1, 10}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270547116}, {squad_allocate_player, 0}, {-1, 11}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270547312}, {squad_allocate_player, 0}, {-1, 12}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270547508}, {squad_allocate_player, 0}, {-1, 13}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270547704}, {squad_allocate_player, 0}, {-1, 14}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270547900}, {squad_allocate_player, 0}, {-1, 15}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270548096}, {squad_allocate_player, 0}, {-1, 16}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270548292}, {squad_allocate_player, 0}, {-1, 17}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270548488}, {squad_allocate_player, 0}, {-1, 18}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270548684}, {squad_allocate_player, 0}, {-1, 19}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270548880}, {squad_allocate_player, 0}, {-1, 20}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270549076}, {squad_allocate_player, 0}, {-1, 21}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270549272}, {squad_allocate_player, 0}, {-1, 22}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270549468}, {squad_allocate_player, 0}, {-1, 23}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270549664}, {squad_allocate_player, 0}, {-1, 24}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270549860}, {squad_allocate_player, 0}, {-1, 25}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270550056}, {squad_allocate_player, 0}, {-1, 26}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270550252}, {squad_allocate_player, 0}, {-1, 27}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270550448}, {squad_allocate_player, 0}, {-1, 28}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270550644}, {squad_allocate_player, 0}, {-1, 29}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270550840}, {squad_allocate_player, 0}, {-1, 30}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270551036}, {squad_allocate_player, 0}, {-1, 31}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270551232}, {squad_allocate_player, 0}, {-1, 32}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270551428}, {squad_allocate_player, 0}, {-1, 33}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270551624}, {squad_allocate_player, 0}, {-1, 34}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270551820}, {squad_allocate_player, 0}, {-1, 35}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552016}, {squad_allocate_player, 0}, {-1, 36}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552212}, {squad_allocate_player, 0}, {-1, 37}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552408}, {squad_allocate_player, 0}, {-1, 38}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552604}, {squad_allocate_player, 0}, {-1, 39}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552800}, {squad_allocate_player, 0}, {-1, 40}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270552996}, {squad_allocate_player, 0}, {-1, 41}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270553192}, {squad_allocate_player, 0}, {-1, 42}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270553388}, {squad_allocate_player, 0}, {-1, 43}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270553584}, {squad_allocate_player, 0}, {-1, 44}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270553780}, {squad_allocate_player, 0}, {-1, 45}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270553976}, {squad_allocate_player, 0}, {-1, 46}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270554172}, {squad_allocate_player, 0}, {-1, 47}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270554368}, {squad_allocate_player, 0}, {-1, 48}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270554564}, {squad_allocate_player, 0}, {-1, 49}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270554760}, {squad_allocate_player, 0}, {-1, 50}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270554956}, {squad_allocate_player, 0}, {-1, 51}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270555152}, {squad_allocate_player, 0}, {-1, 52}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270555348}, {squad_allocate_player, 0}, {-1, 53}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270555544}, {squad_allocate_player, 0}, {-1, 54}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270555740}, {squad_allocate_player, 0}, {-1, 55}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270555936}, {squad_allocate_player, 0}, {-1, 56}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270556132}, {squad_allocate_player, 0}, {-1, 57}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270556328}, {squad_allocate_player, 0}, {-1, 58}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270556524}, {squad_allocate_player, 0}, {-1, 59}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270556720}, {squad_allocate_player, 0}, {-1, 60}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270556916}, {squad_allocate_player, 0}, {-1, 61}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270557112}, {squad_allocate_player, 0}, {-1, 62}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270557308}, {squad_allocate_player, 0}, {-1, 63}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270557504}, {squad_allocate_player, 0}, {-1, 64}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270557700}, {squad_allocate_player, 0}, {-1, 65}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270557896}, {squad_allocate_player, 0}, {-1, 66}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270558092}, {squad_allocate_player, 0}, {-1, 67}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270558288}, {squad_allocate_player, 0}, {-1, 68}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270558484}, {squad_allocate_player, 0}, {-1, 69}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270558680}, {squad_allocate_player, 0}, {-1, 70}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270558876}, {squad_allocate_player, 0}, {-1, 71}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270559072}, {squad_allocate_player, 0}, {-1, 72}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270559268}, {squad_allocate_player, 0}, {-1, 73}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270559464}, {squad_allocate_player, 0}, {-1, 74}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270559660}, {squad_allocate_player, 0}, {-1, 75}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270559856}, {squad_allocate_player, 0}, {-1, 76}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270560052}, {squad_allocate_player, 0}, {-1, 77}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270560248}, {squad_allocate_player, 0}, {-1, 78}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270560444}, {squad_allocate_player, 0}, {-1, 79}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270560640}, {squad_allocate_player, 0}, {-1, 80}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270560836}, {squad_allocate_player, 0}, {-1, 81}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270561032}, {squad_allocate_player, 0}, {-1, 82}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270561228}, {squad_allocate_player, 0}, {-1, 83}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270561424}, {squad_allocate_player, 0}, {-1, 84}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270561620}, {squad_allocate_player, 0}, {-1, 85}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270561816}, {squad_allocate_player, 0}, {-1, 86}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562012}, {squad_allocate_player, 0}, {-1, 87}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562208}, {squad_allocate_player, 0}, {-1, 88}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562404}, {squad_allocate_player, 0}, {-1, 89}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562600}, {squad_allocate_player, 0}, {-1, 90}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562796}, {squad_allocate_player, 0}, {-1, 91}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270562992}, {squad_allocate_player, 0}, {-1, 92}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270563188}, {squad_allocate_player, 0}, {-1, 93}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270563384}, {squad_allocate_player, 0}, {-1, 94}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270563580}, {squad_allocate_player, 0}, {-1, 95}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270563776}, {squad_allocate_player, 0}, {-1, 96}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270563972}, {squad_allocate_player, 0}, {-1, 97}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270564168}, {squad_allocate_player, 0}, {-1, 98}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 270564364}, {squad_allocate_player, 0}, {-1, 99}},
     {-1, 0}},
    {squad_allocate_calls_allocate, 2, {{-3, 0}, {-1, 19600}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 196}, {squad_allocate_player, 0}, {-1, 1}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 392}, {squad_allocate_player, 0}, {-1, 2}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 588}, {squad_allocate_player, 0}, {-1, 3}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 784}, {squad_allocate_player, 0}, {-1, 4}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 980}, {squad_allocate_player, 0}, {-1, 5}}, {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1176}, {squad_allocate_player, 0}, {-1, 6}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1372}, {squad_allocate_player, 0}, {-1, 7}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1568}, {squad_allocate_player, 0}, {-1, 8}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1764}, {squad_allocate_player, 0}, {-1, 9}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1960}, {squad_allocate_player, 0}, {-1, 10}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2156}, {squad_allocate_player, 0}, {-1, 11}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2352}, {squad_allocate_player, 0}, {-1, 12}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2548}, {squad_allocate_player, 0}, {-1, 13}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2744}, {squad_allocate_player, 0}, {-1, 14}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2940}, {squad_allocate_player, 0}, {-1, 15}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3136}, {squad_allocate_player, 0}, {-1, 16}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3332}, {squad_allocate_player, 0}, {-1, 17}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3528}, {squad_allocate_player, 0}, {-1, 18}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3724}, {squad_allocate_player, 0}, {-1, 19}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3920}, {squad_allocate_player, 0}, {-1, 20}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4116}, {squad_allocate_player, 0}, {-1, 21}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4312}, {squad_allocate_player, 0}, {-1, 22}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4508}, {squad_allocate_player, 0}, {-1, 23}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4704}, {squad_allocate_player, 0}, {-1, 24}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4900}, {squad_allocate_player, 0}, {-1, 25}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5096}, {squad_allocate_player, 0}, {-1, 26}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5292}, {squad_allocate_player, 0}, {-1, 27}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5488}, {squad_allocate_player, 0}, {-1, 28}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5684}, {squad_allocate_player, 0}, {-1, 29}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5880}, {squad_allocate_player, 0}, {-1, 30}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6076}, {squad_allocate_player, 0}, {-1, 31}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6272}, {squad_allocate_player, 0}, {-1, 32}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6468}, {squad_allocate_player, 0}, {-1, 33}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6664}, {squad_allocate_player, 0}, {-1, 34}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6860}, {squad_allocate_player, 0}, {-1, 35}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7056}, {squad_allocate_player, 0}, {-1, 36}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7252}, {squad_allocate_player, 0}, {-1, 37}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7448}, {squad_allocate_player, 0}, {-1, 38}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7644}, {squad_allocate_player, 0}, {-1, 39}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7840}, {squad_allocate_player, 0}, {-1, 40}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8036}, {squad_allocate_player, 0}, {-1, 41}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8232}, {squad_allocate_player, 0}, {-1, 42}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8428}, {squad_allocate_player, 0}, {-1, 43}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8624}, {squad_allocate_player, 0}, {-1, 44}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8820}, {squad_allocate_player, 0}, {-1, 45}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9016}, {squad_allocate_player, 0}, {-1, 46}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9212}, {squad_allocate_player, 0}, {-1, 47}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9408}, {squad_allocate_player, 0}, {-1, 48}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9604}, {squad_allocate_player, 0}, {-1, 49}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9800}, {squad_allocate_player, 0}, {-1, 50}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9996}, {squad_allocate_player, 0}, {-1, 51}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10192}, {squad_allocate_player, 0}, {-1, 52}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10388}, {squad_allocate_player, 0}, {-1, 53}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10584}, {squad_allocate_player, 0}, {-1, 54}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10780}, {squad_allocate_player, 0}, {-1, 55}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10976}, {squad_allocate_player, 0}, {-1, 56}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11172}, {squad_allocate_player, 0}, {-1, 57}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11368}, {squad_allocate_player, 0}, {-1, 58}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11564}, {squad_allocate_player, 0}, {-1, 59}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11760}, {squad_allocate_player, 0}, {-1, 60}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11956}, {squad_allocate_player, 0}, {-1, 61}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12152}, {squad_allocate_player, 0}, {-1, 62}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12348}, {squad_allocate_player, 0}, {-1, 63}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12544}, {squad_allocate_player, 0}, {-1, 64}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12740}, {squad_allocate_player, 0}, {-1, 65}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12936}, {squad_allocate_player, 0}, {-1, 66}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13132}, {squad_allocate_player, 0}, {-1, 67}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13328}, {squad_allocate_player, 0}, {-1, 68}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13524}, {squad_allocate_player, 0}, {-1, 69}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13720}, {squad_allocate_player, 0}, {-1, 70}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13916}, {squad_allocate_player, 0}, {-1, 71}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14112}, {squad_allocate_player, 0}, {-1, 72}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14308}, {squad_allocate_player, 0}, {-1, 73}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14504}, {squad_allocate_player, 0}, {-1, 74}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14700}, {squad_allocate_player, 0}, {-1, 75}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14896}, {squad_allocate_player, 0}, {-1, 76}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15092}, {squad_allocate_player, 0}, {-1, 77}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15288}, {squad_allocate_player, 0}, {-1, 78}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15484}, {squad_allocate_player, 0}, {-1, 79}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15680}, {squad_allocate_player, 0}, {-1, 80}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15876}, {squad_allocate_player, 0}, {-1, 81}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16072}, {squad_allocate_player, 0}, {-1, 82}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16268}, {squad_allocate_player, 0}, {-1, 83}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16464}, {squad_allocate_player, 0}, {-1, 84}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16660}, {squad_allocate_player, 0}, {-1, 85}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16856}, {squad_allocate_player, 0}, {-1, 86}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17052}, {squad_allocate_player, 0}, {-1, 87}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17248}, {squad_allocate_player, 0}, {-1, 88}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17444}, {squad_allocate_player, 0}, {-1, 89}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17640}, {squad_allocate_player, 0}, {-1, 90}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17836}, {squad_allocate_player, 0}, {-1, 91}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18032}, {squad_allocate_player, 0}, {-1, 92}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18228}, {squad_allocate_player, 0}, {-1, 93}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18424}, {squad_allocate_player, 0}, {-1, 94}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18620}, {squad_allocate_player, 0}, {-1, 95}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18816}, {squad_allocate_player, 0}, {-1, 96}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 19012}, {squad_allocate_player, 0}, {-1, 97}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 19208}, {squad_allocate_player, 0}, {-1, 98}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 19404}, {squad_allocate_player, 0}, {-1, 99}},
     {-1, 0}},
    {squad_allocate_calls_allocate, 2, {{-3, 0}, {-1, 19600}}, {-1, 4294967100}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4294967100}, {squad_allocate_player, 0}, {-1, 0}},
     {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 196}, {squad_allocate_player, 0}, {-1, 2}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 392}, {squad_allocate_player, 0}, {-1, 3}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 588}, {squad_allocate_player, 0}, {-1, 4}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 784}, {squad_allocate_player, 0}, {-1, 5}}, {-1, 0}},
    {squad_allocate_calls_initialize, 3, {{-1, 980}, {squad_allocate_player, 0}, {-1, 6}}, {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1176}, {squad_allocate_player, 0}, {-1, 7}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1372}, {squad_allocate_player, 0}, {-1, 8}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1568}, {squad_allocate_player, 0}, {-1, 9}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1764}, {squad_allocate_player, 0}, {-1, 10}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 1960}, {squad_allocate_player, 0}, {-1, 11}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2156}, {squad_allocate_player, 0}, {-1, 12}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2352}, {squad_allocate_player, 0}, {-1, 13}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2548}, {squad_allocate_player, 0}, {-1, 14}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2744}, {squad_allocate_player, 0}, {-1, 15}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 2940}, {squad_allocate_player, 0}, {-1, 16}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3136}, {squad_allocate_player, 0}, {-1, 17}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3332}, {squad_allocate_player, 0}, {-1, 18}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3528}, {squad_allocate_player, 0}, {-1, 19}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3724}, {squad_allocate_player, 0}, {-1, 20}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 3920}, {squad_allocate_player, 0}, {-1, 21}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4116}, {squad_allocate_player, 0}, {-1, 22}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4312}, {squad_allocate_player, 0}, {-1, 23}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4508}, {squad_allocate_player, 0}, {-1, 24}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4704}, {squad_allocate_player, 0}, {-1, 25}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 4900}, {squad_allocate_player, 0}, {-1, 26}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5096}, {squad_allocate_player, 0}, {-1, 27}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5292}, {squad_allocate_player, 0}, {-1, 28}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5488}, {squad_allocate_player, 0}, {-1, 29}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5684}, {squad_allocate_player, 0}, {-1, 30}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 5880}, {squad_allocate_player, 0}, {-1, 31}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6076}, {squad_allocate_player, 0}, {-1, 32}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6272}, {squad_allocate_player, 0}, {-1, 33}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6468}, {squad_allocate_player, 0}, {-1, 34}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6664}, {squad_allocate_player, 0}, {-1, 35}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 6860}, {squad_allocate_player, 0}, {-1, 36}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7056}, {squad_allocate_player, 0}, {-1, 37}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7252}, {squad_allocate_player, 0}, {-1, 38}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7448}, {squad_allocate_player, 0}, {-1, 39}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7644}, {squad_allocate_player, 0}, {-1, 40}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 7840}, {squad_allocate_player, 0}, {-1, 41}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8036}, {squad_allocate_player, 0}, {-1, 42}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8232}, {squad_allocate_player, 0}, {-1, 43}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8428}, {squad_allocate_player, 0}, {-1, 44}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8624}, {squad_allocate_player, 0}, {-1, 45}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 8820}, {squad_allocate_player, 0}, {-1, 46}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9016}, {squad_allocate_player, 0}, {-1, 47}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9212}, {squad_allocate_player, 0}, {-1, 48}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9408}, {squad_allocate_player, 0}, {-1, 49}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9604}, {squad_allocate_player, 0}, {-1, 50}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9800}, {squad_allocate_player, 0}, {-1, 51}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 9996}, {squad_allocate_player, 0}, {-1, 52}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10192}, {squad_allocate_player, 0}, {-1, 53}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10388}, {squad_allocate_player, 0}, {-1, 54}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10584}, {squad_allocate_player, 0}, {-1, 55}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10780}, {squad_allocate_player, 0}, {-1, 56}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 10976}, {squad_allocate_player, 0}, {-1, 57}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11172}, {squad_allocate_player, 0}, {-1, 58}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11368}, {squad_allocate_player, 0}, {-1, 59}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11564}, {squad_allocate_player, 0}, {-1, 60}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11760}, {squad_allocate_player, 0}, {-1, 61}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 11956}, {squad_allocate_player, 0}, {-1, 62}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12152}, {squad_allocate_player, 0}, {-1, 63}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12348}, {squad_allocate_player, 0}, {-1, 64}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12544}, {squad_allocate_player, 0}, {-1, 65}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12740}, {squad_allocate_player, 0}, {-1, 66}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 12936}, {squad_allocate_player, 0}, {-1, 67}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13132}, {squad_allocate_player, 0}, {-1, 68}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13328}, {squad_allocate_player, 0}, {-1, 69}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13524}, {squad_allocate_player, 0}, {-1, 70}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13720}, {squad_allocate_player, 0}, {-1, 71}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 13916}, {squad_allocate_player, 0}, {-1, 72}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14112}, {squad_allocate_player, 0}, {-1, 73}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14308}, {squad_allocate_player, 0}, {-1, 74}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14504}, {squad_allocate_player, 0}, {-1, 75}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14700}, {squad_allocate_player, 0}, {-1, 76}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 14896}, {squad_allocate_player, 0}, {-1, 77}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15092}, {squad_allocate_player, 0}, {-1, 78}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15288}, {squad_allocate_player, 0}, {-1, 79}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15484}, {squad_allocate_player, 0}, {-1, 80}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15680}, {squad_allocate_player, 0}, {-1, 81}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 15876}, {squad_allocate_player, 0}, {-1, 82}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16072}, {squad_allocate_player, 0}, {-1, 83}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16268}, {squad_allocate_player, 0}, {-1, 84}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16464}, {squad_allocate_player, 0}, {-1, 85}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16660}, {squad_allocate_player, 0}, {-1, 86}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 16856}, {squad_allocate_player, 0}, {-1, 87}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17052}, {squad_allocate_player, 0}, {-1, 88}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17248}, {squad_allocate_player, 0}, {-1, 89}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17444}, {squad_allocate_player, 0}, {-1, 90}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17640}, {squad_allocate_player, 0}, {-1, 91}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 17836}, {squad_allocate_player, 0}, {-1, 92}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18032}, {squad_allocate_player, 0}, {-1, 93}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18228}, {squad_allocate_player, 0}, {-1, 94}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18424}, {squad_allocate_player, 0}, {-1, 95}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18620}, {squad_allocate_player, 0}, {-1, 96}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 18816}, {squad_allocate_player, 0}, {-1, 97}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 19012}, {squad_allocate_player, 0}, {-1, 98}},
     {-1, 0}},
    {squad_allocate_calls_initialize,
     3,
     {{-1, 19208}, {squad_allocate_player, 0}, {-1, 99}},
     {-1, 0}},
};
// End of reference cases jnnnvgjwgg.

struct SquadCommandTrace {
    int32_t number{};
    char option[3]{};
    uint8_t recalled{};
    int32_t console{};
    const oa::kingdoms::KingdomsPlayer* marked{};
    uint32_t calls{};
    uint32_t number_call{};
    uint32_t option_call{};
    uint32_t mark_call{};
    uint32_t assign_call{};
    uint32_t recall_call{};
    uint32_t sound_call{};
    int32_t number_index{};
    int32_t number_default{};
    int32_t option_index{};
    int32_t mark_slot{};
    int32_t formation{};
    int32_t assigned_slot{};
    int32_t recalled_slot{};
    int32_t additive{};
    int32_t priority{};
    int32_t repeat{};
    int32_t volume{};
    std::string cue{};
};

k::SquadCommandHooks squad_command_hooks(SquadCommandTrace& trace) {
    k::SquadCommandHooks hooks{};
    hooks.context = &trace;
    hooks.token_int = [](void* context, void* console, int32_t index, int32_t fallback) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.number_call = ++t.calls;
        OA_CHECK(console == &t.console);
        t.number_index = index;
        t.number_default = fallback;
        return t.number;
    };
    hooks.token_text =
        [](void* context, void* console, int32_t index, const char* fallback) -> const char* {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.option_call = ++t.calls;
        OA_CHECK(console == &t.console);
        OA_CHECK(fallback && *fallback == '\0');
        t.option_index = index;
        return t.option;
    };
    hooks.set_formation =
        [](void* context, oa::kingdoms::KingdomsPlayer& player, int32_t slot, int32_t formation) {
            auto& t = *static_cast<SquadCommandTrace*>(context);
            t.mark_call = ++t.calls;
            t.marked = &player;
            t.mark_slot = slot;
            t.formation = formation;
        };
    hooks.assign_selection = [](void* context, int32_t slot) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.assign_call = ++t.calls;
        t.assigned_slot = slot;
    };
    hooks.recall_squad = [](void* context, int32_t slot, int32_t additive) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.recall_call = ++t.calls;
        t.recalled_slot = slot;
        t.additive = additive;
        return t.recalled;
    };
    hooks.play_named_sound =
        [](void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            auto& t = *static_cast<SquadCommandTrace*>(context);
            t.sound_call = ++t.calls;
            t.cue = name;
            t.priority = priority;
            t.repeat = repeat;
            t.volume = volume;
        };
    return hooks;
}

template <class Case, class Call, class Command, class Called>
void check_squad_command(
    const Case& c, const Call* calls, Command command, Called number, Called sound
) {
    using oa::kingdoms::KingdomsGame;
    auto game = std::make_unique<KingdomsGame>();
    SquadCommandTrace trace{};
    const auto* first = calls + c.first_call;
    trace.number = static_cast<int32_t>(first->result.offset);
    if constexpr (requires { c.option_first; }) {
        trace.option[0] = static_cast<char>(c.option_first);
        trace.option[1] = static_cast<char>(c.option_second);
        game->local_seat = c.game_seat;
        command(&trace.console, *game, squad_command_hooks(trace));
    } else {
        if (c.call_count > 1)
            trace.recalled = static_cast<uint8_t>(first[1].result.offset);
        command(&trace.console, squad_command_hooks(trace));
    }

    OA_CHECK(trace.calls == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = first[i];
        const auto* args = call.arguments;
        const auto position = i + 1;
        if (call.called == number) {
            OA_CHECK(trace.number_call == position);
            OA_CHECK(args[0].buffer == c.console.buffer && args[0].offset == c.console.offset);
            OA_CHECK(trace.number_index == args[1].offset);
            OA_CHECK(trace.number_default == args[2].offset);
        } else if (call.called == sound) {
            OA_CHECK(trace.sound_call == position);
            OA_CHECK(trace.cue == (requires { c.option_first; } ? "CreateSquad" : "SelectSquad"));
            OA_CHECK(trace.priority == args[1].offset);
            OA_CHECK(trace.repeat == args[2].offset);
            OA_CHECK(trace.volume == args[3].offset);
        } else if constexpr (requires { c.option_first; }) {
            if (call.called == squad_create_calls_token_text) {
                OA_CHECK(trace.option_call == position);
                OA_CHECK(args[0].buffer == c.console.buffer && args[0].offset == c.console.offset);
                OA_CHECK(trace.option_index == args[1].offset);
                OA_CHECK(args[2].buffer == -3);
                OA_CHECK(call.result.buffer == squad_create_option);
            } else if (call.called == squad_create_calls_mark) {
                OA_CHECK(trace.mark_call == position);
                OA_CHECK(args[0].buffer == c.match.buffer);
                const auto* bytes = reinterpret_cast<const unsigned char*>(game.get());
                OA_CHECK(static_cast<const void*>(trace.marked) == bytes + args[0].offset);
                OA_CHECK(trace.mark_slot == args[1].offset);
                OA_CHECK(trace.formation == args[2].offset);
            } else {
                OA_CHECK(call.called == squad_create_calls_assign);
                OA_CHECK(trace.assign_call == position);
                OA_CHECK(trace.assigned_slot == args[0].offset);
            }
        } else {
            OA_CHECK(trace.recall_call == position);
            OA_CHECK(trace.recalled_slot == args[0].offset);
            OA_CHECK(trace.additive == args[1].offset);
        }
    }
}

// Reference cases, generated: set txhrmsstzj, 1 case. Do not edit by hand.
enum SquadLiveBuffer : int8_t { squad_live_player, squad_live_slots, squad_live_references };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadLiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadLiveCase {
    SquadLiveRef seat{};
    uint32_t player_old_table{};
    SquadLiveRef references_seat_ref{};
    SquadLiveRef references_table_ref{};
    uint32_t references_owner{};
    uint32_t references_table{};
    /// Index into squad_live_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_live_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadLiveCase squad_live_cases[] = {
    {{squad_live_player, 0},
     7u,
     {squad_live_player, 0},
     {squad_live_slots, 0},
     939528192u,
     939528704u,
     0,
     592,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SquadLiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SquadLiveChange squad_live_changes[] = {
    {squad_live_player, 132, 0x00},  {squad_live_player, 133, 0x12},
    {squad_live_player, 135, 0x38},  {squad_live_slots, 0, 0x00},
    {squad_live_slots, 1, 0x10},     {squad_live_slots, 2, 0x00},
    {squad_live_slots, 3, 0x38},     {squad_live_slots, 4, 0x00},
    {squad_live_slots, 5, 0x00},     {squad_live_slots, 6, 0x00},
    {squad_live_slots, 7, 0x00},     {squad_live_slots, 8, 0x00},
    {squad_live_slots, 9, 0x00},     {squad_live_slots, 10, 0x00},
    {squad_live_slots, 11, 0x00},    {squad_live_slots, 12, 0x00},
    {squad_live_slots, 13, 0x00},    {squad_live_slots, 14, 0x00},
    {squad_live_slots, 15, 0x00},    {squad_live_slots, 16, 0x00},
    {squad_live_slots, 17, 0x00},    {squad_live_slots, 18, 0x00},
    {squad_live_slots, 19, 0x00},    {squad_live_slots, 20, 0x00},
    {squad_live_slots, 21, 0x00},    {squad_live_slots, 22, 0x00},
    {squad_live_slots, 23, 0x00},    {squad_live_slots, 24, 0x00},
    {squad_live_slots, 25, 0x00},    {squad_live_slots, 26, 0x00},
    {squad_live_slots, 27, 0x00},    {squad_live_slots, 28, 0x00},
    {squad_live_slots, 29, 0x00},    {squad_live_slots, 30, 0x00},
    {squad_live_slots, 31, 0x00},    {squad_live_slots, 32, 0x00},
    {squad_live_slots, 33, 0x00},    {squad_live_slots, 34, 0x00},
    {squad_live_slots, 35, 0x00},    {squad_live_slots, 36, 0x00},
    {squad_live_slots, 37, 0x00},    {squad_live_slots, 38, 0x00},
    {squad_live_slots, 39, 0x00},    {squad_live_slots, 40, 0x00},
    {squad_live_slots, 41, 0x00},    {squad_live_slots, 42, 0x00},
    {squad_live_slots, 43, 0x00},    {squad_live_slots, 44, 0x00},
    {squad_live_slots, 45, 0x00},    {squad_live_slots, 46, 0x00},
    {squad_live_slots, 47, 0x00},    {squad_live_slots, 48, 0x00},
    {squad_live_slots, 49, 0x00},    {squad_live_slots, 50, 0x00},
    {squad_live_slots, 51, 0x00},    {squad_live_slots, 52, 0x00},
    {squad_live_slots, 53, 0x00},    {squad_live_slots, 54, 0x00},
    {squad_live_slots, 55, 0x00},    {squad_live_slots, 56, 0x00},
    {squad_live_slots, 57, 0x00},    {squad_live_slots, 58, 0x00},
    {squad_live_slots, 59, 0x00},    {squad_live_slots, 60, 0x00},
    {squad_live_slots, 61, 0x00},    {squad_live_slots, 62, 0x00},
    {squad_live_slots, 63, 0x00},    {squad_live_slots, 64, 0x00},
    {squad_live_slots, 65, 0x00},    {squad_live_slots, 66, 0x00},
    {squad_live_slots, 67, 0x00},    {squad_live_slots, 68, 0x00},
    {squad_live_slots, 69, 0x00},    {squad_live_slots, 70, 0x00},
    {squad_live_slots, 71, 0x00},    {squad_live_slots, 72, 0x00},
    {squad_live_slots, 73, 0x00},    {squad_live_slots, 74, 0x00},
    {squad_live_slots, 75, 0x00},    {squad_live_slots, 76, 0x00},
    {squad_live_slots, 77, 0x00},    {squad_live_slots, 78, 0x00},
    {squad_live_slots, 79, 0x00},    {squad_live_slots, 80, 0x00},
    {squad_live_slots, 81, 0x00},    {squad_live_slots, 82, 0x00},
    {squad_live_slots, 83, 0x00},    {squad_live_slots, 84, 0x00},
    {squad_live_slots, 85, 0x00},    {squad_live_slots, 86, 0x00},
    {squad_live_slots, 87, 0x00},    {squad_live_slots, 88, 0x00},
    {squad_live_slots, 89, 0x00},    {squad_live_slots, 90, 0x00},
    {squad_live_slots, 91, 0x00},    {squad_live_slots, 92, 0x00},
    {squad_live_slots, 93, 0x00},    {squad_live_slots, 94, 0x00},
    {squad_live_slots, 95, 0x00},    {squad_live_slots, 96, 0x00},
    {squad_live_slots, 97, 0x00},    {squad_live_slots, 98, 0x00},
    {squad_live_slots, 99, 0x00},    {squad_live_slots, 100, 0x00},
    {squad_live_slots, 101, 0x00},   {squad_live_slots, 102, 0x00},
    {squad_live_slots, 103, 0x00},   {squad_live_slots, 104, 0x00},
    {squad_live_slots, 105, 0x00},   {squad_live_slots, 106, 0x00},
    {squad_live_slots, 107, 0x00},   {squad_live_slots, 108, 0x00},
    {squad_live_slots, 109, 0x00},   {squad_live_slots, 110, 0x00},
    {squad_live_slots, 111, 0x00},   {squad_live_slots, 112, 0x00},
    {squad_live_slots, 113, 0x00},   {squad_live_slots, 114, 0x00},
    {squad_live_slots, 115, 0x00},   {squad_live_slots, 116, 0x00},
    {squad_live_slots, 117, 0x00},   {squad_live_slots, 118, 0x00},
    {squad_live_slots, 119, 0x00},   {squad_live_slots, 120, 0x00},
    {squad_live_slots, 121, 0x00},   {squad_live_slots, 122, 0x00},
    {squad_live_slots, 123, 0x00},   {squad_live_slots, 124, 0x00},
    {squad_live_slots, 125, 0x00},   {squad_live_slots, 126, 0x00},
    {squad_live_slots, 127, 0x00},   {squad_live_slots, 128, 0x00},
    {squad_live_slots, 129, 0x00},   {squad_live_slots, 130, 0x00},
    {squad_live_slots, 131, 0x00},   {squad_live_slots, 132, 0x00},
    {squad_live_slots, 133, 0x00},   {squad_live_slots, 134, 0x00},
    {squad_live_slots, 135, 0x00},   {squad_live_slots, 136, 0x00},
    {squad_live_slots, 137, 0x00},   {squad_live_slots, 138, 0x00},
    {squad_live_slots, 139, 0x00},   {squad_live_slots, 140, 0x00},
    {squad_live_slots, 141, 0x00},   {squad_live_slots, 142, 0x00},
    {squad_live_slots, 143, 0x00},   {squad_live_slots, 144, 0x00},
    {squad_live_slots, 145, 0x00},   {squad_live_slots, 146, 0x00},
    {squad_live_slots, 147, 0x00},   {squad_live_slots, 148, 0x00},
    {squad_live_slots, 149, 0x00},   {squad_live_slots, 150, 0x00},
    {squad_live_slots, 151, 0x00},   {squad_live_slots, 152, 0x00},
    {squad_live_slots, 153, 0x00},   {squad_live_slots, 154, 0x00},
    {squad_live_slots, 155, 0x00},   {squad_live_slots, 156, 0x00},
    {squad_live_slots, 157, 0x00},   {squad_live_slots, 158, 0x00},
    {squad_live_slots, 159, 0x00},   {squad_live_slots, 160, 0x00},
    {squad_live_slots, 161, 0x00},   {squad_live_slots, 162, 0x00},
    {squad_live_slots, 163, 0x00},   {squad_live_slots, 164, 0x00},
    {squad_live_slots, 165, 0x00},   {squad_live_slots, 166, 0x00},
    {squad_live_slots, 167, 0x00},   {squad_live_slots, 168, 0x00},
    {squad_live_slots, 169, 0x00},   {squad_live_slots, 170, 0x00},
    {squad_live_slots, 171, 0x00},   {squad_live_slots, 172, 0x00},
    {squad_live_slots, 173, 0x00},   {squad_live_slots, 174, 0x00},
    {squad_live_slots, 175, 0x00},   {squad_live_slots, 176, 0x00},
    {squad_live_slots, 177, 0x00},   {squad_live_slots, 178, 0x00},
    {squad_live_slots, 179, 0x00},   {squad_live_slots, 180, 0x38},
    {squad_live_slots, 184, 0x00},   {squad_live_slots, 185, 0x00},
    {squad_live_slots, 186, 0x00},   {squad_live_slots, 187, 0x00},
    {squad_live_slots, 188, 0x00},   {squad_live_slots, 189, 0x00},
    {squad_live_slots, 190, 0x00},   {squad_live_slots, 191, 0x00},
    {squad_live_slots, 192, 0x00},   {squad_live_slots, 193, 0x00},
    {squad_live_slots, 194, 0x00},   {squad_live_slots, 195, 0x00},
    {squad_live_slots, 197, 0x10},   {squad_live_slots, 199, 0x38},
    {squad_live_slots, 200, 0x01},   {squad_live_slots, 376, 0x38},
    {squad_live_slots, 393, 0x10},   {squad_live_slots, 395, 0x38},
    {squad_live_slots, 396, 0x02},   {squad_live_slots, 572, 0x38},
    {squad_live_slots, 589, 0x10},   {squad_live_slots, 591, 0x38},
    {squad_live_slots, 592, 0x03},   {squad_live_slots, 768, 0x38},
    {squad_live_slots, 785, 0x10},   {squad_live_slots, 787, 0x38},
    {squad_live_slots, 788, 0x04},   {squad_live_slots, 964, 0x38},
    {squad_live_slots, 981, 0x10},   {squad_live_slots, 983, 0x38},
    {squad_live_slots, 984, 0x05},   {squad_live_slots, 1160, 0x38},
    {squad_live_slots, 1177, 0x10},  {squad_live_slots, 1179, 0x38},
    {squad_live_slots, 1180, 0x06},  {squad_live_slots, 1356, 0x38},
    {squad_live_slots, 1373, 0x10},  {squad_live_slots, 1375, 0x38},
    {squad_live_slots, 1376, 0x07},  {squad_live_slots, 1552, 0x38},
    {squad_live_slots, 1569, 0x10},  {squad_live_slots, 1571, 0x38},
    {squad_live_slots, 1572, 0x08},  {squad_live_slots, 1748, 0x38},
    {squad_live_slots, 1765, 0x10},  {squad_live_slots, 1767, 0x38},
    {squad_live_slots, 1768, 0x09},  {squad_live_slots, 1944, 0x38},
    {squad_live_slots, 1961, 0x10},  {squad_live_slots, 1963, 0x38},
    {squad_live_slots, 1964, 0x0a},  {squad_live_slots, 2140, 0x38},
    {squad_live_slots, 2157, 0x10},  {squad_live_slots, 2159, 0x38},
    {squad_live_slots, 2160, 0x0b},  {squad_live_slots, 2336, 0x38},
    {squad_live_slots, 2353, 0x10},  {squad_live_slots, 2355, 0x38},
    {squad_live_slots, 2356, 0x0c},  {squad_live_slots, 2532, 0x38},
    {squad_live_slots, 2549, 0x10},  {squad_live_slots, 2551, 0x38},
    {squad_live_slots, 2552, 0x0d},  {squad_live_slots, 2728, 0x38},
    {squad_live_slots, 2745, 0x10},  {squad_live_slots, 2747, 0x38},
    {squad_live_slots, 2748, 0x0e},  {squad_live_slots, 2924, 0x38},
    {squad_live_slots, 2941, 0x10},  {squad_live_slots, 2943, 0x38},
    {squad_live_slots, 2944, 0x0f},  {squad_live_slots, 3120, 0x38},
    {squad_live_slots, 3137, 0x10},  {squad_live_slots, 3139, 0x38},
    {squad_live_slots, 3140, 0x10},  {squad_live_slots, 3316, 0x38},
    {squad_live_slots, 3333, 0x10},  {squad_live_slots, 3335, 0x38},
    {squad_live_slots, 3336, 0x11},  {squad_live_slots, 3512, 0x38},
    {squad_live_slots, 3529, 0x10},  {squad_live_slots, 3531, 0x38},
    {squad_live_slots, 3532, 0x12},  {squad_live_slots, 3708, 0x38},
    {squad_live_slots, 3725, 0x10},  {squad_live_slots, 3727, 0x38},
    {squad_live_slots, 3728, 0x13},  {squad_live_slots, 3904, 0x38},
    {squad_live_slots, 3921, 0x10},  {squad_live_slots, 3923, 0x38},
    {squad_live_slots, 3924, 0x14},  {squad_live_slots, 4100, 0x38},
    {squad_live_slots, 4117, 0x10},  {squad_live_slots, 4119, 0x38},
    {squad_live_slots, 4120, 0x15},  {squad_live_slots, 4296, 0x38},
    {squad_live_slots, 4313, 0x10},  {squad_live_slots, 4315, 0x38},
    {squad_live_slots, 4316, 0x16},  {squad_live_slots, 4492, 0x38},
    {squad_live_slots, 4509, 0x10},  {squad_live_slots, 4511, 0x38},
    {squad_live_slots, 4512, 0x17},  {squad_live_slots, 4688, 0x38},
    {squad_live_slots, 4705, 0x10},  {squad_live_slots, 4707, 0x38},
    {squad_live_slots, 4708, 0x18},  {squad_live_slots, 4884, 0x38},
    {squad_live_slots, 4901, 0x10},  {squad_live_slots, 4903, 0x38},
    {squad_live_slots, 4904, 0x19},  {squad_live_slots, 5080, 0x38},
    {squad_live_slots, 5097, 0x10},  {squad_live_slots, 5099, 0x38},
    {squad_live_slots, 5100, 0x1a},  {squad_live_slots, 5276, 0x38},
    {squad_live_slots, 5293, 0x10},  {squad_live_slots, 5295, 0x38},
    {squad_live_slots, 5296, 0x1b},  {squad_live_slots, 5472, 0x38},
    {squad_live_slots, 5489, 0x10},  {squad_live_slots, 5491, 0x38},
    {squad_live_slots, 5492, 0x1c},  {squad_live_slots, 5668, 0x38},
    {squad_live_slots, 5685, 0x10},  {squad_live_slots, 5687, 0x38},
    {squad_live_slots, 5688, 0x1d},  {squad_live_slots, 5864, 0x38},
    {squad_live_slots, 5881, 0x10},  {squad_live_slots, 5883, 0x38},
    {squad_live_slots, 5884, 0x1e},  {squad_live_slots, 6060, 0x38},
    {squad_live_slots, 6077, 0x10},  {squad_live_slots, 6079, 0x38},
    {squad_live_slots, 6080, 0x1f},  {squad_live_slots, 6256, 0x38},
    {squad_live_slots, 6273, 0x10},  {squad_live_slots, 6275, 0x38},
    {squad_live_slots, 6276, 0x20},  {squad_live_slots, 6452, 0x38},
    {squad_live_slots, 6469, 0x10},  {squad_live_slots, 6471, 0x38},
    {squad_live_slots, 6472, 0x21},  {squad_live_slots, 6648, 0x38},
    {squad_live_slots, 6665, 0x10},  {squad_live_slots, 6667, 0x38},
    {squad_live_slots, 6668, 0x22},  {squad_live_slots, 6844, 0x38},
    {squad_live_slots, 6861, 0x10},  {squad_live_slots, 6863, 0x38},
    {squad_live_slots, 6864, 0x23},  {squad_live_slots, 7040, 0x38},
    {squad_live_slots, 7057, 0x10},  {squad_live_slots, 7059, 0x38},
    {squad_live_slots, 7060, 0x24},  {squad_live_slots, 7236, 0x38},
    {squad_live_slots, 7253, 0x10},  {squad_live_slots, 7255, 0x38},
    {squad_live_slots, 7256, 0x25},  {squad_live_slots, 7432, 0x38},
    {squad_live_slots, 7449, 0x10},  {squad_live_slots, 7451, 0x38},
    {squad_live_slots, 7452, 0x26},  {squad_live_slots, 7628, 0x38},
    {squad_live_slots, 7645, 0x10},  {squad_live_slots, 7647, 0x38},
    {squad_live_slots, 7648, 0x27},  {squad_live_slots, 7824, 0x38},
    {squad_live_slots, 7841, 0x10},  {squad_live_slots, 7843, 0x38},
    {squad_live_slots, 7844, 0x28},  {squad_live_slots, 8020, 0x38},
    {squad_live_slots, 8037, 0x10},  {squad_live_slots, 8039, 0x38},
    {squad_live_slots, 8040, 0x29},  {squad_live_slots, 8216, 0x38},
    {squad_live_slots, 8233, 0x10},  {squad_live_slots, 8235, 0x38},
    {squad_live_slots, 8236, 0x2a},  {squad_live_slots, 8412, 0x38},
    {squad_live_slots, 8429, 0x10},  {squad_live_slots, 8431, 0x38},
    {squad_live_slots, 8432, 0x2b},  {squad_live_slots, 8608, 0x38},
    {squad_live_slots, 8625, 0x10},  {squad_live_slots, 8627, 0x38},
    {squad_live_slots, 8628, 0x2c},  {squad_live_slots, 8804, 0x38},
    {squad_live_slots, 8821, 0x10},  {squad_live_slots, 8823, 0x38},
    {squad_live_slots, 8824, 0x2d},  {squad_live_slots, 9000, 0x38},
    {squad_live_slots, 9017, 0x10},  {squad_live_slots, 9019, 0x38},
    {squad_live_slots, 9020, 0x2e},  {squad_live_slots, 9196, 0x38},
    {squad_live_slots, 9213, 0x10},  {squad_live_slots, 9215, 0x38},
    {squad_live_slots, 9216, 0x2f},  {squad_live_slots, 9392, 0x38},
    {squad_live_slots, 9409, 0x10},  {squad_live_slots, 9411, 0x38},
    {squad_live_slots, 9412, 0x30},  {squad_live_slots, 9588, 0x38},
    {squad_live_slots, 9605, 0x10},  {squad_live_slots, 9607, 0x38},
    {squad_live_slots, 9608, 0x31},  {squad_live_slots, 9784, 0x38},
    {squad_live_slots, 9801, 0x10},  {squad_live_slots, 9803, 0x38},
    {squad_live_slots, 9804, 0x32},  {squad_live_slots, 9980, 0x38},
    {squad_live_slots, 9997, 0x10},  {squad_live_slots, 9999, 0x38},
    {squad_live_slots, 10000, 0x33}, {squad_live_slots, 10176, 0x38},
    {squad_live_slots, 10193, 0x10}, {squad_live_slots, 10195, 0x38},
    {squad_live_slots, 10196, 0x34}, {squad_live_slots, 10372, 0x38},
    {squad_live_slots, 10389, 0x10}, {squad_live_slots, 10391, 0x38},
    {squad_live_slots, 10392, 0x35}, {squad_live_slots, 10568, 0x38},
    {squad_live_slots, 10585, 0x10}, {squad_live_slots, 10587, 0x38},
    {squad_live_slots, 10588, 0x36}, {squad_live_slots, 10764, 0x38},
    {squad_live_slots, 10781, 0x10}, {squad_live_slots, 10783, 0x38},
    {squad_live_slots, 10784, 0x37}, {squad_live_slots, 10960, 0x38},
    {squad_live_slots, 10977, 0x10}, {squad_live_slots, 10979, 0x38},
    {squad_live_slots, 10980, 0x38}, {squad_live_slots, 11156, 0x38},
    {squad_live_slots, 11173, 0x10}, {squad_live_slots, 11175, 0x38},
    {squad_live_slots, 11176, 0x39}, {squad_live_slots, 11352, 0x38},
    {squad_live_slots, 11369, 0x10}, {squad_live_slots, 11371, 0x38},
    {squad_live_slots, 11372, 0x3a}, {squad_live_slots, 11548, 0x38},
    {squad_live_slots, 11565, 0x10}, {squad_live_slots, 11567, 0x38},
    {squad_live_slots, 11568, 0x3b}, {squad_live_slots, 11744, 0x38},
    {squad_live_slots, 11761, 0x10}, {squad_live_slots, 11763, 0x38},
    {squad_live_slots, 11764, 0x3c}, {squad_live_slots, 11940, 0x38},
    {squad_live_slots, 11957, 0x10}, {squad_live_slots, 11959, 0x38},
    {squad_live_slots, 11960, 0x3d}, {squad_live_slots, 12136, 0x38},
    {squad_live_slots, 12153, 0x10}, {squad_live_slots, 12155, 0x38},
    {squad_live_slots, 12156, 0x3e}, {squad_live_slots, 12332, 0x38},
    {squad_live_slots, 12349, 0x10}, {squad_live_slots, 12351, 0x38},
    {squad_live_slots, 12352, 0x3f}, {squad_live_slots, 12528, 0x38},
    {squad_live_slots, 12545, 0x10}, {squad_live_slots, 12547, 0x38},
    {squad_live_slots, 12548, 0x40}, {squad_live_slots, 12724, 0x38},
    {squad_live_slots, 12741, 0x10}, {squad_live_slots, 12743, 0x38},
    {squad_live_slots, 12744, 0x41}, {squad_live_slots, 12920, 0x38},
    {squad_live_slots, 12937, 0x10}, {squad_live_slots, 12939, 0x38},
    {squad_live_slots, 12940, 0x42}, {squad_live_slots, 13116, 0x38},
    {squad_live_slots, 13133, 0x10}, {squad_live_slots, 13135, 0x38},
    {squad_live_slots, 13136, 0x43}, {squad_live_slots, 13312, 0x38},
    {squad_live_slots, 13329, 0x10}, {squad_live_slots, 13331, 0x38},
    {squad_live_slots, 13332, 0x44}, {squad_live_slots, 13508, 0x38},
    {squad_live_slots, 13525, 0x10}, {squad_live_slots, 13527, 0x38},
    {squad_live_slots, 13528, 0x45}, {squad_live_slots, 13704, 0x38},
    {squad_live_slots, 13721, 0x10}, {squad_live_slots, 13723, 0x38},
    {squad_live_slots, 13724, 0x46}, {squad_live_slots, 13900, 0x38},
    {squad_live_slots, 13917, 0x10}, {squad_live_slots, 13919, 0x38},
    {squad_live_slots, 13920, 0x47}, {squad_live_slots, 14096, 0x38},
    {squad_live_slots, 14113, 0x10}, {squad_live_slots, 14115, 0x38},
    {squad_live_slots, 14116, 0x48}, {squad_live_slots, 14292, 0x38},
    {squad_live_slots, 14309, 0x10}, {squad_live_slots, 14311, 0x38},
    {squad_live_slots, 14312, 0x49}, {squad_live_slots, 14488, 0x38},
    {squad_live_slots, 14505, 0x10}, {squad_live_slots, 14507, 0x38},
    {squad_live_slots, 14508, 0x4a}, {squad_live_slots, 14684, 0x38},
    {squad_live_slots, 14701, 0x10}, {squad_live_slots, 14703, 0x38},
    {squad_live_slots, 14704, 0x4b}, {squad_live_slots, 14880, 0x38},
    {squad_live_slots, 14897, 0x10}, {squad_live_slots, 14899, 0x38},
    {squad_live_slots, 14900, 0x4c}, {squad_live_slots, 15076, 0x38},
    {squad_live_slots, 15093, 0x10}, {squad_live_slots, 15095, 0x38},
    {squad_live_slots, 15096, 0x4d}, {squad_live_slots, 15272, 0x38},
    {squad_live_slots, 15289, 0x10}, {squad_live_slots, 15291, 0x38},
    {squad_live_slots, 15292, 0x4e}, {squad_live_slots, 15468, 0x38},
    {squad_live_slots, 15485, 0x10}, {squad_live_slots, 15487, 0x38},
    {squad_live_slots, 15488, 0x4f}, {squad_live_slots, 15664, 0x38},
    {squad_live_slots, 15681, 0x10}, {squad_live_slots, 15683, 0x38},
    {squad_live_slots, 15684, 0x50}, {squad_live_slots, 15860, 0x38},
    {squad_live_slots, 15877, 0x10}, {squad_live_slots, 15879, 0x38},
    {squad_live_slots, 15880, 0x51}, {squad_live_slots, 16056, 0x38},
    {squad_live_slots, 16073, 0x10}, {squad_live_slots, 16075, 0x38},
    {squad_live_slots, 16076, 0x52}, {squad_live_slots, 16252, 0x38},
    {squad_live_slots, 16269, 0x10}, {squad_live_slots, 16271, 0x38},
    {squad_live_slots, 16272, 0x53}, {squad_live_slots, 16448, 0x38},
    {squad_live_slots, 16465, 0x10}, {squad_live_slots, 16467, 0x38},
    {squad_live_slots, 16468, 0x54}, {squad_live_slots, 16644, 0x38},
    {squad_live_slots, 16661, 0x10}, {squad_live_slots, 16663, 0x38},
    {squad_live_slots, 16664, 0x55}, {squad_live_slots, 16840, 0x38},
    {squad_live_slots, 16857, 0x10}, {squad_live_slots, 16859, 0x38},
    {squad_live_slots, 16860, 0x56}, {squad_live_slots, 17036, 0x38},
    {squad_live_slots, 17053, 0x10}, {squad_live_slots, 17055, 0x38},
    {squad_live_slots, 17056, 0x57}, {squad_live_slots, 17232, 0x38},
    {squad_live_slots, 17249, 0x10}, {squad_live_slots, 17251, 0x38},
    {squad_live_slots, 17252, 0x58}, {squad_live_slots, 17428, 0x38},
    {squad_live_slots, 17445, 0x10}, {squad_live_slots, 17447, 0x38},
    {squad_live_slots, 17448, 0x59}, {squad_live_slots, 17624, 0x38},
    {squad_live_slots, 17641, 0x10}, {squad_live_slots, 17643, 0x38},
    {squad_live_slots, 17644, 0x5a}, {squad_live_slots, 17820, 0x38},
    {squad_live_slots, 17837, 0x10}, {squad_live_slots, 17839, 0x38},
    {squad_live_slots, 17840, 0x5b}, {squad_live_slots, 18016, 0x38},
    {squad_live_slots, 18033, 0x10}, {squad_live_slots, 18035, 0x38},
    {squad_live_slots, 18036, 0x5c}, {squad_live_slots, 18212, 0x38},
    {squad_live_slots, 18229, 0x10}, {squad_live_slots, 18231, 0x38},
    {squad_live_slots, 18232, 0x5d}, {squad_live_slots, 18408, 0x38},
    {squad_live_slots, 18425, 0x10}, {squad_live_slots, 18427, 0x38},
    {squad_live_slots, 18428, 0x5e}, {squad_live_slots, 18604, 0x38},
    {squad_live_slots, 18621, 0x10}, {squad_live_slots, 18623, 0x38},
    {squad_live_slots, 18624, 0x5f}, {squad_live_slots, 18800, 0x38},
    {squad_live_slots, 18817, 0x10}, {squad_live_slots, 18819, 0x38},
    {squad_live_slots, 18820, 0x60}, {squad_live_slots, 18996, 0x38},
    {squad_live_slots, 19013, 0x10}, {squad_live_slots, 19015, 0x38},
    {squad_live_slots, 19016, 0x61}, {squad_live_slots, 19192, 0x38},
    {squad_live_slots, 19209, 0x10}, {squad_live_slots, 19211, 0x38},
    {squad_live_slots, 19212, 0x62}, {squad_live_slots, 19388, 0x38},
    {squad_live_slots, 19405, 0x10}, {squad_live_slots, 19407, 0x38},
    {squad_live_slots, 19408, 0x63}, {squad_live_slots, 19584, 0x38},
};

enum SquadLiveCalled : uint8_t { squad_live_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadLiveCall {
    SquadLiveCalled called{};
    uint8_t argument_count{};
    SquadLiveRef arguments[2]{};
    SquadLiveRef result{};
};

inline constexpr SquadLiveCall squad_live_calls[] = {
    {squad_live_calls_allocate, 2, {{-3, 0}, {-1, 19600}}, {squad_live_slots, 0}},
};
// End of reference cases txhrmsstzj.

void check_squad_allocation(const SquadAllocateCase& c) {
    using oa::kingdoms::KingdomsPlayer;
    using oa::kingdoms::sim::orders::SquadState;
    const auto& allocation = squad_allocate_calls[c.first_call];
    OA_CHECK(allocation.called == squad_allocate_calls_allocate);
    const auto base = static_cast<uint32_t>(allocation.result.offset);
    KingdomsPlayer player{};
    player.squads = static_cast<uint32_t>(c.player_squads.offset);
    auto expected = player;
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = squad_allocate_changes[c.first_change + i];
        OA_CHECK(change.buffer == squad_allocate_player);
        bytes[change.offset] = std::byte{change.value};
    }

    std::array<SquadState, 100> slots{};
    OA_CHECK(sizeof slots == static_cast<size_t>(allocation.arguments[1].offset));
    const auto seat = squad_live_cases[0].references_owner;
    k::sim_alloc_squads(player, seat, base, slots);
    OA_CHECK(std::memcmp(&expected, &player, sizeof player) == 0);
    auto cursor = c.first_call + 1;
    const auto end = c.first_call + c.call_count;
    for (size_t i = 0; i < slots.size(); ++i) {
        const auto ref = base + static_cast<uint32_t>(i * sizeof(SquadState));
        if (cursor == end || squad_allocate_calls[cursor].arguments[0].offset != ref) {
            const SquadState unused{};
            OA_CHECK(std::memcmp(&slots[i], &unused, sizeof unused) == 0);
            continue;
        }
        const auto& call = squad_allocate_calls[cursor++];
        OA_CHECK(call.called == squad_allocate_calls_initialize);
        OA_CHECK(
            call.arguments[1].buffer == squad_allocate_player && call.arguments[1].offset == 0
        );
        OA_CHECK(slots[i].seat == seat && slots[i].number == call.arguments[2].offset);
    }
    OA_CHECK(cursor == end);
}

void check_squad_records(const SquadLiveCase& c) {
    KingdomsPlayer player{};
    player.squads = c.player_old_table;
    auto expected = player;
    std::array<orders::SquadState, 100> slots{};
    std::ranges::fill(std::as_writable_bytes(std::span(slots).first<1>()), std::byte{0xa5});
    auto expected_slots = slots;
    OA_CHECK(c.call_count == 1);
    const auto& allocation = squad_live_calls[c.first_call];
    OA_CHECK(
        allocation.called == squad_live_calls_allocate &&
        allocation.result.buffer == squad_live_slots
    );
    OA_CHECK(allocation.arguments[1].offset == static_cast<int64_t>(sizeof slots));
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = squad_live_changes[c.first_change + i];
        if (change.buffer == squad_live_player)
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        else {
            OA_CHECK(change.buffer == squad_live_slots);
            std::as_writable_bytes(std::span(expected_slots))[change.offset] =
                std::byte{change.value};
        }
    }
    k::sim_alloc_squads(player, c.references_owner, c.references_table, slots);
    OA_CHECK(std::memcmp(&expected, &player, sizeof player) == 0);
    OA_CHECK(std::memcmp(expected_slots.data(), slots.data(), sizeof slots) == 0);
}

void check_commands() {
    for (const auto& c : squad_create_cases)
        check_squad_command(
            c,
            squad_create_calls,
            k::sim_command_create_squad,
            squad_create_calls_token_int,
            squad_create_calls_play
        );
    for (const auto& c : squad_select_cases)
        check_squad_command(
            c,
            squad_select_calls,
            k::sim_command_select_squad,
            squad_select_calls_token_int,
            squad_select_calls_play
        );
    for (const auto& c : squad_add_cases)
        check_squad_command(
            c,
            squad_add_calls,
            k::sim_command_add_squad,
            squad_add_calls_token_int,
            squad_add_calls_play
        );
    for (const auto& c : squad_live_cases)
        check_squad_records(c);
    for (const auto& c : squad_allocate_cases)
        check_squad_allocation(c);
}

// Reference cases, generated: set gptnxvjvtn, 44 cases. Do not edit by hand.
enum LoadNamesBuffer : int8_t {
    load_names_table,
    load_names_slots,
    load_names_strings,
    load_names_pattern,
    load_names_text,
    load_names_stream
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadNamesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadNamesCase {
    const char* name{};
    LoadNamesRef owner{};
    LoadNamesRef table_start{};
    LoadNamesRef table_end{};
    LoadNamesRef table_limit{};
    LoadNamesRef table_cursor{};
    uint32_t table_slots_base{};
    LoadNamesRef slots_old{};
    uint32_t slots_initial_text{};
    uint32_t slots_length{};
    uint32_t slots_capacity{};
    uint8_t strings_data[32]{};
    uint8_t pattern_data[16]{};
    uint32_t stream_seed{};
    /// Index into load_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadNamesCase load_names_cases[] = {
    {"missing file",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     0,
     6,
     0,
     4},
    {"missing section",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     6,
     6,
     4,
     5},
    {"empty section",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     12,
     7,
     9,
     6},
    {"one name",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {76u,  111u, 110u, 103u, 101u, 114u, 84u, 104u, 97u,  110u, 65u, 84u, 119u, 101u, 108u, 118u,
      101u, 66u,  121u, 116u, 101u, 78u,  97u, 109u, 101u, 0u,   0u,  0u,  0u,   0u,   0u,   0u},
     {84u, 101u, 115u, 116u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     19,
     18,
     15,
     9},
    {"twelve bytes",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {76u,  111u, 110u, 103u, 101u, 114u, 84u, 104u, 97u,  110u, 65u, 84u, 119u, 101u, 108u, 118u,
      101u, 66u,  121u, 116u, 101u, 78u,  97u, 109u, 101u, 0u,   0u,  0u,  0u,   0u,   0u,   0u},
     {37u, 37u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     37,
     16,
     24,
     9},
    {"field width",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 45u, 54u, 46u, 51u, 115u, 33u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     53,
     9,
     33,
     9},
    {"missing label",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 95u, 78u, 65u, 77u, 69u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     62,
     9,
     42,
     9},
    {"blank label",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     71,
     6,
     51,
     8},
    {"drop empty names",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 0u, 0u, 66u, 0u, 67u, 0u, 68u, 0u, 69u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u, 0u, 0u,  0u, 0u,  0u, 0u,  0u, 0u,  0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     77,
     48,
     59,
     26},
    {"trailing percent",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 115u, 37u, 37u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     125,
     9,
     85,
     9},
    {"pattern AI %",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     134,
     5,
     94,
     9},
    {"pattern AI %q",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 113u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     139,
     6,
     103,
     9},
    {"pattern AI %3",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 51u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     145,
     5,
     112,
     9},
    {"pattern %+s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 43u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     150,
     8,
     121,
     9},
    {"pattern AI %#+s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 35u, 43u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     158,
     11,
     130,
     9},
    {"pattern AI %.",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 73u, 32u, 37u, 46u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     169,
     5,
     139,
     9},
    {"pattern %05s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 48u, 53u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     174,
     8,
     148,
     9},
    {"pattern %hs",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 104u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     182,
     8,
     157,
     9},
    {"pattern %.2s%",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 46u, 50u, 115u, 37u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     190,
     4,
     166,
     9},
    {"pattern %09s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 48u, 57u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     194,
     11,
     175,
     9},
    {"pattern %-09s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 45u, 48u, 57u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     205,
     11,
     184,
     9},
    {"pattern %-8.3s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 45u, 56u, 46u, 51u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     216,
     10,
     193,
     9},
    {"pattern %8.3s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 56u, 46u, 51u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     226,
     10,
     202,
     9},
    {"pattern %s %q",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 115u, 32u, 37u, 113u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     236,
     10,
     211,
     9},
    {"pattern %#11.1s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 35u, 49u, 49u, 46u, 49u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     246,
     13,
     220,
     9},
    {"pattern % .s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 32u, 46u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     259,
     6,
     229,
     8},
    {"pattern %.0s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 46u, 48u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     265,
     6,
     237,
     8},
    {"pattern x%8.0s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {120u, 37u, 56u, 46u, 48u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     271,
     11,
     245,
     9},
    {"pattern %hsy",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 104u, 115u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     282,
     9,
     254,
     9},
    {"pattern %3%",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 51u, 37u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     291,
     3,
     263,
     9},
    {"pattern %zz",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 122u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     294,
     4,
     272,
     9},
    {"pattern %!-",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 33u, 45u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     298,
     4,
     281,
     9},
    {"pattern %.1s%%%",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 46u, 49u, 115u, 37u, 37u, 37u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     302,
     4,
     290,
     9},
    {"pattern A%sB",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 37u, 115u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     306,
     10,
     299,
     9},
    {"pattern %%:%s!",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 37u, 58u, 37u, 115u, 33u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     316,
     11,
     308,
     9},
    {"pattern %12s12345678",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 49u, 50u, 115u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 0u, 0u, 0u, 0u},
     1u,
     327,
     17,
     317,
     9},
    {"pattern %19s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 49u, 57u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     344,
     17,
     326,
     9},
    {"pattern %22s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 50u, 50u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     361,
     17,
     335,
     9},
    {"pattern %12.2s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 49u, 50u, 46u, 50u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     378,
     14,
     344,
     9},
    {"pattern %9.9s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 57u, 46u, 57u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     392,
     11,
     353,
     9},
    {"pattern %8.0s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 56u, 46u, 48u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     403,
     10,
     362,
     9},
    {"pattern [%010.2s]",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {91u, 37u, 48u, 49u, 48u, 46u, 50u, 115u, 93u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     413,
     14,
     371,
     9},
    {"pattern %016s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 48u, 49u, 54u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     427,
     17,
     380,
     9},
    {"pattern %16s",
     {load_names_table, 0},
     {load_names_slots, 0},
     {load_names_slots, 16},
     {load_names_slots, 80},
     {load_names_slots, 16},
     939528448u,
     {load_names_text, 1},
     939529217u,
     5u,
     31u,
     {65u, 114u, 97u, 109u, 111u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {37u, 49u, 54u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     444,
     17,
     389,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadNamesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadNamesChange load_names_changes[] = {
    {load_names_table, 25, 0x00},  {load_names_slots, 4, 0x00},   {load_names_slots, 5, 0x00},
    {load_names_slots, 7, 0x00},   {load_names_slots, 8, 0x00},   {load_names_slots, 12, 0x00},
    {load_names_table, 25, 0x00},  {load_names_slots, 4, 0x00},   {load_names_slots, 5, 0x00},
    {load_names_slots, 7, 0x00},   {load_names_slots, 8, 0x00},   {load_names_slots, 12, 0x00},
    {load_names_table, 25, 0x00},  {load_names_table, 33, 0x00},  {load_names_slots, 4, 0x00},
    {load_names_slots, 5, 0x00},   {load_names_slots, 7, 0x00},   {load_names_slots, 8, 0x00},
    {load_names_slots, 12, 0x00},  {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0f},
    {load_names_text, 1, 0x54},    {load_names_text, 2, 0x65},    {load_names_text, 3, 0x73},
    {load_names_text, 4, 0x74},    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x4c},
    {load_names_text, 7, 0x6f},    {load_names_text, 8, 0x6e},    {load_names_text, 9, 0x67},
    {load_names_text, 10, 0x65},   {load_names_text, 11, 0x72},   {load_names_text, 12, 0x54},
    {load_names_text, 13, 0x68},   {load_names_text, 14, 0x61},   {load_names_text, 15, 0x6e},
    {load_names_text, 16, 0x00},   {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0e},
    {load_names_text, 1, 0x25},    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x4c},
    {load_names_text, 4, 0x6f},    {load_names_text, 5, 0x6e},    {load_names_text, 6, 0x67},
    {load_names_text, 7, 0x65},    {load_names_text, 8, 0x72},    {load_names_text, 9, 0x54},
    {load_names_text, 10, 0x68},   {load_names_text, 11, 0x61},   {load_names_text, 12, 0x6e},
    {load_names_text, 13, 0x41},   {load_names_text, 14, 0x54},   {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x07},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},
    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},
    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x21},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x07},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},
    {load_names_text, 3, 0x5f},    {load_names_text, 4, 0x4e},    {load_names_text, 5, 0x41},
    {load_names_text, 6, 0x4d},    {load_names_text, 7, 0x45},    {load_names_table, 33, 0x00},
    {load_names_slots, 4, 0x00},   {load_names_slots, 5, 0x00},   {load_names_slots, 7, 0x00},
    {load_names_slots, 8, 0x00},   {load_names_slots, 12, 0x00},  {load_names_table, 25, 0x50},
    {load_names_table, 33, 0x00},  {load_names_slots, 4, 0x85},   {load_names_slots, 8, 0x04},
    {load_names_slots, 20, 0x64},  {load_names_slots, 21, 0x14},  {load_names_slots, 23, 0x38},
    {load_names_slots, 24, 0x04},  {load_names_slots, 28, 0x1f},  {load_names_slots, 36, 0x01},
    {load_names_slots, 37, 0x14},  {load_names_slots, 39, 0x38},  {load_names_slots, 40, 0x04},
    {load_names_slots, 44, 0x1f},  {load_names_slots, 52, 0x43},  {load_names_slots, 53, 0x14},
    {load_names_slots, 55, 0x38},  {load_names_slots, 56, 0x04},  {load_names_slots, 60, 0x1f},
    {load_names_slots, 68, 0x22},  {load_names_slots, 69, 0x14},  {load_names_slots, 71, 0x38},
    {load_names_slots, 72, 0x04},  {load_names_slots, 76, 0x1f},  {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x49},    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x41},
    {load_names_text, 34, 0x41},   {load_names_text, 35, 0x49},   {load_names_text, 36, 0x20},
    {load_names_text, 37, 0x42},   {load_names_text, 67, 0x41},   {load_names_text, 68, 0x49},
    {load_names_text, 69, 0x20},   {load_names_text, 70, 0x43},   {load_names_text, 100, 0x41},
    {load_names_text, 101, 0x49},  {load_names_text, 102, 0x20},  {load_names_text, 103, 0x44},
    {load_names_text, 133, 0x41},  {load_names_text, 134, 0x49},  {load_names_text, 135, 0x20},
    {load_names_text, 136, 0x45},  {load_names_stream, 20, 0x15}, {load_names_stream, 21, 0x71},
    {load_names_stream, 22, 0x84}, {load_names_stream, 23, 0xe7}, {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x07},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},
    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},    {load_names_text, 5, 0x6f},
    {load_names_text, 6, 0x6e},    {load_names_text, 7, 0x25},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x03},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},
    {load_names_text, 3, 0x20},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x04},
    {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},    {load_names_text, 3, 0x20},
    {load_names_text, 4, 0x71},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x03},
    {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},    {load_names_text, 3, 0x20},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x06},   {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x72},    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},
    {load_names_text, 5, 0x6f},    {load_names_text, 6, 0x6e},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x09},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},
    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x41},    {load_names_text, 5, 0x72},
    {load_names_text, 6, 0x61},    {load_names_text, 7, 0x6d},    {load_names_text, 8, 0x6f},
    {load_names_text, 9, 0x6e},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x03},
    {load_names_text, 1, 0x41},    {load_names_text, 2, 0x49},    {load_names_text, 3, 0x20},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x06},   {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x72},    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},
    {load_names_text, 5, 0x6f},    {load_names_text, 6, 0x6e},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x06},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},
    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},    {load_names_text, 5, 0x6f},
    {load_names_text, 6, 0x6e},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x02},
    {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x09},   {load_names_text, 1, 0x30},    {load_names_text, 2, 0x30},
    {load_names_text, 3, 0x30},    {load_names_text, 4, 0x41},    {load_names_text, 5, 0x72},
    {load_names_text, 6, 0x61},    {load_names_text, 7, 0x6d},    {load_names_text, 8, 0x6f},
    {load_names_text, 9, 0x6e},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x09},
    {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},    {load_names_text, 3, 0x61},
    {load_names_text, 4, 0x6d},    {load_names_text, 5, 0x6f},    {load_names_text, 6, 0x6e},
    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x08},   {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x72},    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x20},
    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x20},
    {load_names_text, 8, 0x20},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x08},
    {load_names_text, 1, 0x20},    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},
    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x41},
    {load_names_text, 7, 0x72},    {load_names_text, 8, 0x61},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x08},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x72},
    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},    {load_names_text, 5, 0x6f},
    {load_names_text, 6, 0x6e},    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x71},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0b},   {load_names_text, 1, 0x20},
    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x20},
    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x20},
    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},    {load_names_text, 10, 0x20},
    {load_names_text, 11, 0x41},   {load_names_table, 33, 0x00},  {load_names_slots, 4, 0x00},
    {load_names_slots, 5, 0x00},   {load_names_slots, 7, 0x00},   {load_names_slots, 8, 0x00},
    {load_names_slots, 12, 0x00},  {load_names_table, 33, 0x00},  {load_names_slots, 4, 0x00},
    {load_names_slots, 5, 0x00},   {load_names_slots, 7, 0x00},   {load_names_slots, 8, 0x00},
    {load_names_slots, 12, 0x00},  {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x09},
    {load_names_text, 1, 0x78},    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},
    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},
    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x07},   {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x72},    {load_names_text, 3, 0x61},    {load_names_text, 4, 0x6d},
    {load_names_text, 5, 0x6f},    {load_names_text, 6, 0x6e},    {load_names_text, 7, 0x79},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x01},   {load_names_text, 1, 0x25},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x02},   {load_names_text, 1, 0x7a},
    {load_names_text, 2, 0x7a},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x02},
    {load_names_text, 1, 0x21},    {load_names_text, 2, 0x2d},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x02},   {load_names_text, 1, 0x41},    {load_names_text, 2, 0x25},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x08},   {load_names_text, 1, 0x41},
    {load_names_text, 2, 0x41},    {load_names_text, 3, 0x72},    {load_names_text, 4, 0x61},
    {load_names_text, 5, 0x6d},    {load_names_text, 6, 0x6f},    {load_names_text, 7, 0x6e},
    {load_names_text, 8, 0x42},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x09},
    {load_names_text, 1, 0x25},    {load_names_text, 2, 0x3a},    {load_names_text, 3, 0x41},
    {load_names_text, 4, 0x72},    {load_names_text, 5, 0x61},    {load_names_text, 6, 0x6d},
    {load_names_text, 7, 0x6f},    {load_names_text, 8, 0x6e},    {load_names_text, 9, 0x21},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0f},   {load_names_text, 1, 0x20},
    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x20},
    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x41},
    {load_names_text, 8, 0x72},    {load_names_text, 9, 0x61},    {load_names_text, 10, 0x6d},
    {load_names_text, 11, 0x6f},   {load_names_text, 12, 0x6e},   {load_names_text, 13, 0x31},
    {load_names_text, 14, 0x32},   {load_names_text, 15, 0x33},   {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x0f},   {load_names_text, 1, 0x20},    {load_names_text, 2, 0x20},
    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},
    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x20},
    {load_names_text, 9, 0x20},    {load_names_text, 10, 0x20},   {load_names_text, 11, 0x20},
    {load_names_text, 12, 0x20},   {load_names_text, 13, 0x20},   {load_names_text, 14, 0x41},
    {load_names_text, 15, 0x72},   {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0f},
    {load_names_text, 1, 0x20},    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},
    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},
    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},
    {load_names_text, 10, 0x20},   {load_names_text, 11, 0x20},   {load_names_text, 12, 0x20},
    {load_names_text, 13, 0x20},   {load_names_text, 14, 0x20},   {load_names_text, 15, 0x20},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0c},   {load_names_text, 1, 0x20},
    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x20},
    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x20},
    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},    {load_names_text, 10, 0x20},
    {load_names_text, 11, 0x41},   {load_names_text, 12, 0x72},   {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x09},   {load_names_text, 1, 0x20},    {load_names_text, 2, 0x20},
    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x41},    {load_names_text, 5, 0x72},
    {load_names_text, 6, 0x61},    {load_names_text, 7, 0x6d},    {load_names_text, 8, 0x6f},
    {load_names_text, 9, 0x6e},    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x08},
    {load_names_text, 1, 0x20},    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},
    {load_names_text, 4, 0x20},    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},
    {load_names_text, 7, 0x20},    {load_names_text, 8, 0x20},    {load_names_table, 33, 0x00},
    {load_names_slots, 8, 0x0c},   {load_names_text, 1, 0x5b},    {load_names_text, 2, 0x30},
    {load_names_text, 3, 0x30},    {load_names_text, 4, 0x30},    {load_names_text, 5, 0x30},
    {load_names_text, 6, 0x30},    {load_names_text, 7, 0x30},    {load_names_text, 8, 0x30},
    {load_names_text, 9, 0x30},    {load_names_text, 10, 0x41},   {load_names_text, 11, 0x72},
    {load_names_text, 12, 0x5d},   {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0f},
    {load_names_text, 1, 0x30},    {load_names_text, 2, 0x30},    {load_names_text, 3, 0x30},
    {load_names_text, 4, 0x30},    {load_names_text, 5, 0x30},    {load_names_text, 6, 0x30},
    {load_names_text, 7, 0x30},    {load_names_text, 8, 0x30},    {load_names_text, 9, 0x30},
    {load_names_text, 10, 0x30},   {load_names_text, 11, 0x41},   {load_names_text, 12, 0x72},
    {load_names_text, 13, 0x61},   {load_names_text, 14, 0x6d},   {load_names_text, 15, 0x6f},
    {load_names_table, 33, 0x00},  {load_names_slots, 8, 0x0f},   {load_names_text, 1, 0x20},
    {load_names_text, 2, 0x20},    {load_names_text, 3, 0x20},    {load_names_text, 4, 0x20},
    {load_names_text, 5, 0x20},    {load_names_text, 6, 0x20},    {load_names_text, 7, 0x20},
    {load_names_text, 8, 0x20},    {load_names_text, 9, 0x20},    {load_names_text, 10, 0x20},
    {load_names_text, 11, 0x41},   {load_names_text, 12, 0x72},   {load_names_text, 13, 0x61},
    {load_names_text, 14, 0x6d},   {load_names_text, 15, 0x6f},
};

enum LoadNamesCalled : uint8_t {
    load_names_calls_free,
    load_names_calls_variant,
    load_names_calls_open,
    load_names_calls_section,
    load_names_calls_value,
    load_names_calls_format,
    load_names_calls_allocate,
    load_names_calls_rand_state,
    load_names_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadNamesCall {
    LoadNamesCalled called{};
    uint8_t argument_count{};
    LoadNamesRef arguments[3]{};
    LoadNamesRef result{};
};

inline constexpr LoadNamesCall load_names_calls[] = {
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 2}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 3}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 33}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 5}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 66}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 7}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 99}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 9}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 132}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_rand_state, 0, {}, {load_names_stream, 0}},
    {load_names_calls_rand_state, 0, {}, {load_names_stream, 0}},
    {load_names_calls_rand_state, 0, {}, {load_names_stream, 0}},
    {load_names_calls_rand_state, 0, {}, {load_names_stream, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {load_names_calls_free, 1, {{load_names_text, 0}}, {-1, 0}},
    {load_names_calls_variant, 0, {}, {-1, 0}},
    {load_names_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_names_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {load_names_strings, 0}},
    {load_names_calls_format, 1, {{-3, 0}}, {load_names_pattern, 0}},
    {load_names_calls_allocate, 1, {{-1, 33}}, {load_names_text, 0}},
    {load_names_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_names_calls_release, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases gptnxvjvtn.
// Reference cases, generated: set zhgrgzgqxq, 2 cases. Do not edit by hand.
enum NumberSeatsBuffer : int8_t { number_seats_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NumberSeatsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NumberSeatsCase {
    const char* name{};
    uint32_t game_used0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint8_t game_status1{};
    uint32_t game_used2{};
    uint8_t game_status2{};
    uint32_t game_used3{};
    uint8_t game_status3{};
    uint32_t game_used4{};
    uint8_t game_status4{};
    uint32_t game_used5{};
    uint8_t game_status5{};
    uint32_t game_used6{};
    uint8_t game_status6{};
    uint32_t game_used7{};
    uint8_t game_status7{};
    uint32_t game_used8{};
    uint8_t game_status8{};
    uint32_t game_used9{};
    uint8_t game_status9{};
    uint32_t game_used10{};
    uint8_t game_status10{};
    NumberSeatsRef match{};
    /// Index into number_seats_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr NumberSeatsCase number_seats_cases[] = {
    {"all computers",
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     1u,
     2u,
     {number_seats_game, 0},
     0,
     41},
    {"skip missing and human",
     256u,
     2u,
     0u,
     2u,
     1u,
     1u,
     1u,
     3u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     2u,
     1u,
     2u,
     {number_seats_game, 0},
     41,
     36},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NumberSeatsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NumberSeatsChange number_seats_changes[] = {
    {number_seats_game, 9304, 0x41},  {number_seats_game, 9305, 0x49},
    {number_seats_game, 9306, 0x20},  {number_seats_game, 9307, 0x31},
    {number_seats_game, 9576, 0x41},  {number_seats_game, 9577, 0x49},
    {number_seats_game, 9578, 0x20},  {number_seats_game, 9579, 0x32},
    {number_seats_game, 9848, 0x41},  {number_seats_game, 9849, 0x49},
    {number_seats_game, 9850, 0x20},  {number_seats_game, 9851, 0x33},
    {number_seats_game, 10120, 0x41}, {number_seats_game, 10121, 0x49},
    {number_seats_game, 10122, 0x20}, {number_seats_game, 10123, 0x34},
    {number_seats_game, 10392, 0x41}, {number_seats_game, 10393, 0x49},
    {number_seats_game, 10394, 0x20}, {number_seats_game, 10395, 0x35},
    {number_seats_game, 10664, 0x41}, {number_seats_game, 10665, 0x49},
    {number_seats_game, 10666, 0x20}, {number_seats_game, 10667, 0x36},
    {number_seats_game, 10936, 0x41}, {number_seats_game, 10937, 0x49},
    {number_seats_game, 10938, 0x20}, {number_seats_game, 10939, 0x37},
    {number_seats_game, 11208, 0x41}, {number_seats_game, 11209, 0x49},
    {number_seats_game, 11210, 0x20}, {number_seats_game, 11211, 0x38},
    {number_seats_game, 11480, 0x41}, {number_seats_game, 11481, 0x49},
    {number_seats_game, 11482, 0x20}, {number_seats_game, 11483, 0x39},
    {number_seats_game, 11752, 0x41}, {number_seats_game, 11753, 0x49},
    {number_seats_game, 11754, 0x20}, {number_seats_game, 11755, 0x31},
    {number_seats_game, 11756, 0x30}, {number_seats_game, 9304, 0x41},
    {number_seats_game, 9305, 0x49},  {number_seats_game, 9306, 0x20},
    {number_seats_game, 9307, 0x31},  {number_seats_game, 9308, 0x00},
    {number_seats_game, 9309, 0x00},  {number_seats_game, 9310, 0x00},
    {number_seats_game, 9311, 0x00},  {number_seats_game, 9312, 0x00},
    {number_seats_game, 9313, 0x00},  {number_seats_game, 9314, 0x00},
    {number_seats_game, 9315, 0x00},  {number_seats_game, 9316, 0x00},
    {number_seats_game, 9317, 0x00},  {number_seats_game, 9318, 0x00},
    {number_seats_game, 9319, 0x00},  {number_seats_game, 9320, 0x00},
    {number_seats_game, 9321, 0x00},  {number_seats_game, 9322, 0x00},
    {number_seats_game, 9323, 0x00},  {number_seats_game, 9324, 0x00},
    {number_seats_game, 9325, 0x00},  {number_seats_game, 9326, 0x00},
    {number_seats_game, 9327, 0x00},  {number_seats_game, 9328, 0x00},
    {number_seats_game, 9329, 0x00},  {number_seats_game, 9330, 0x00},
    {number_seats_game, 9331, 0x00},  {number_seats_game, 9332, 0x00},
    {number_seats_game, 9333, 0x00},  {number_seats_game, 9334, 0x00},
    {number_seats_game, 9335, 0x00},  {number_seats_game, 11752, 0x41},
    {number_seats_game, 11753, 0x49}, {number_seats_game, 11754, 0x20},
    {number_seats_game, 11755, 0x32},
};
// End of reference cases zhgrgzgqxq.

namespace name_reader = oa::kingdoms::data::tdf::reader;

struct NameRead {
    const LoadNamesCase& sample;
    k::AiNameList list{};
    std::array<oa::kingdoms::KingdomsStringObject, 5> slots{};
    std::array<k::AiNameText, 5> text{};
    uint32_t seed{};
    uint32_t next{};
    uint32_t key_index{};
    std::size_t allocated{};
    bool built{};
    bool described{};
    bool closed{};
    bool released{};

    const LoadNamesCall& take(LoadNamesCalled kind) {
        OA_CHECK(next < sample.call_count);
        if (next >= sample.call_count)
            std::abort();
        const auto& entry = load_names_calls[sample.first_call + next++];
        OA_CHECK(entry.called == kind);
        return entry;
    }
};

k::AiNameHooks name_hooks(NameRead& state) {
    k::AiNameHooks hooks{};
    hooks.context = &state;
    hooks.file.context = &state;
    hooks.variant = [](void* context) -> const char* {
        auto& read = *static_cast<NameRead*>(context);
        const auto& freed = read.take(load_names_calls_free);
        OA_CHECK(freed.arguments[0].buffer == load_names_text);
        OA_CHECK(
            read.slots[0].characters == 0 && read.slots[0].length == 0 &&
            read.slots[0].capacity == 0
        );
        OA_CHECK(read.list.end == read.list.begin);
        OA_CHECK(read.take(load_names_calls_variant).result.offset == 0);
        return nullptr;
    };
    hooks.build_path = [](void* context,
                          const char* variant,
                          std::span<char> dest,
                          const char* directory,
                          const char* stem,
                          const char* extension) {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(!read.built && !variant && dest.size() == 256);
        std::snprintf(dest.data(), dest.size(), "%s\\%s.%s", directory, stem, extension);
        read.built = true;
    };
    hooks.file.open_archived = [](void* context, const char* path) -> void* {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(read.built && std::string_view(path) == "GameData\\AINames.tdf");
        const auto& open = read.take(load_names_calls_open);
        OA_CHECK(open.arguments[2].offset == 0);
        return open.result.offset ? context : nullptr;
    };
    hooks.file.file_size = [](void*, void*) -> int32_t { return 1; };
    hooks.file.seek = [](void*, void*, int32_t offset) { OA_CHECK(offset == 0); };
    hooks.file.read = [](void*, void*, void* dest, int32_t size) -> int32_t {
        std::memset(dest, 0, static_cast<std::size_t>(size));
        return size;
    };
    hooks.file.file_flag = [](void*, void*) -> int32_t { return 0; };
    hooks.file.describe =
        [](void* context, name_reader::DefinitionDocument&, void*, int32_t, int32_t, const char*) {
            static_cast<NameRead*>(context)->described = true;
        };
    hooks.file.close = [](void* context, void*) { static_cast<NameRead*>(context)->closed = true; };
    hooks.section =
        [](void* context, name_reader::DefinitionDocument&, const char* name) -> int32_t {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(read.described && read.closed);
        OA_CHECK(std::string_view(name) == "AI_NAMES");
        return static_cast<int32_t>(read.take(load_names_calls_section).result.offset);
    };
    hooks.read_text = [](void* context,
                         name_reader::DefinitionDocument&,
                         char* dest,
                         const char* key,
                         uint32_t capacity,
                         const char* fallback) -> int32_t {
        auto& read = *static_cast<NameRead*>(context);
        if (read.next < read.sample.call_count &&
            load_names_calls[read.sample.first_call + read.next].called ==
                load_names_calls_allocate) {
            const auto& block = read.take(load_names_calls_allocate);
            OA_CHECK(block.arguments[0].offset == 33);
            OA_CHECK(block.result.offset == static_cast<int64_t>(33 * read.allocated));
            OA_CHECK(read.text.at(read.allocated).text[0] != 0);
            ++read.allocated;
        }
        constexpr const char* keys[]{"Name0", "Name1", "Name2", "Name3", "Name4", "Name5", "Name6"};
        OA_CHECK(read.key_index < 7 && std::string_view(key) == keys[read.key_index]);
        ++read.key_index;
        OA_CHECK(capacity == 13 && fallback[0] == 0);
        const auto& value = read.take(load_names_calls_value).result;
        const bool found = value.buffer == load_names_strings;
        const char* text =
            found ? reinterpret_cast<const char*>(read.sample.strings_data) + value.offset
                  : fallback;
        const std::size_t count = std::min<std::size_t>(std::strlen(text), capacity - 1);
        std::memcpy(dest, text, count);
        dest[count] = 0;
        return found ? 1 : 0;
    };
    hooks.lookup = [](void* context, const char* key) -> const char* {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(std::string_view(key) == "AI_NAME");
        OA_CHECK(read.take(load_names_calls_format).result.buffer == load_names_pattern);
        return reinterpret_cast<const char*>(read.sample.pattern_data);
    };
    hooks.release = [](void* context, name_reader::DefinitionDocument&) {
        auto& read = *static_cast<NameRead*>(context);
        auto remaining = read.allocated;
        while (remaining > 1) {
            OA_CHECK(read.take(load_names_calls_rand_state).result.buffer == load_names_stream);
            --remaining;
        }
        read.take(load_names_calls_release);
        OA_CHECK(!read.released);
        read.released = true;
    };
    return hooks;
}

void check_names() {
    for (const auto& sample : load_names_cases) {
        NameRead actual{sample};
        actual.list.begin = sample.table_slots_base;
        actual.list.end = sample.table_slots_base + static_cast<uint32_t>(sample.table_end.offset);
        actual.list.limit =
            sample.table_slots_base + static_cast<uint32_t>(sample.table_limit.offset);
        actual.list.cursor =
            sample.table_slots_base + static_cast<uint32_t>(sample.table_cursor.offset);
        actual.slots[0].characters = sample.slots_initial_text;
        actual.slots[0].length = sample.slots_length;
        actual.slots[0].capacity = sample.slots_capacity;
        actual.seed = sample.stream_seed;
        if (std::string_view(sample.name) == "one name")
            std::memset(actual.text[0].text, 'Z', sizeof actual.text[0].text);
        auto expected = actual;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = load_names_changes[sample.first_change + i];
            switch (change.buffer) {
            case load_names_table:
                reinterpret_cast<uint8_t*>(&expected.list)[change.offset] = change.value;
                break;
            case load_names_slots:
                reinterpret_cast<uint8_t*>(&expected.slots)[change.offset] = change.value;
                break;
            case load_names_text:
                reinterpret_cast<uint8_t*>(&expected.text)[change.offset] = change.value;
                break;
            case load_names_stream:
                reinterpret_cast<uint8_t*>(&expected.seed)[change.offset - 20] = change.value;
                break;
            default:
                OA_CHECK(false);
            }
        }
        const uint32_t text_begin =
            sample.slots_initial_text - static_cast<uint32_t>(sample.slots_old.offset);
#ifndef _WIN32
        if (std::string_view(sample.name) == "drop empty names") {
            const auto check_capacity = [&](size_t slots, size_t texts, uint32_t limit) {
                expect_full("AI_NAMES list full\n", [&] {
                    actual.list.limit = limit;
                    k::sim_load_ai_names(
                        actual.list,
                        {std::span(actual.slots).first(slots),
                         std::span(actual.text).first(texts),
                         text_begin},
                        actual.seed,
                        name_hooks(actual)
                    );
                });
            };
            check_capacity(4, 5, actual.list.limit);
            check_capacity(5, 4, actual.list.limit);
            check_capacity(5, 5, actual.list.end);
            check_capacity(0, 5, actual.list.limit);
        }
#endif
        k::sim_load_ai_names(
            actual.list, {actual.slots, actual.text, text_begin}, actual.seed, name_hooks(actual)
        );
        OA_CHECK(actual.next == sample.call_count && actual.released);
        OA_CHECK(actual.seed == expected.seed);
        OA_CHECK(std::memcmp(&actual.list, &expected.list, sizeof actual.list) == 0);
        OA_CHECK(std::memcmp(&actual.slots, &expected.slots, sizeof actual.slots) == 0);
        OA_CHECK(std::memcmp(&actual.text, &expected.text, sizeof actual.text) == 0);
    }
    for (const auto& sample : number_seats_cases) {
        auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
        const uint32_t occupied[]{
            sample.game_used0,
            sample.game_used1,
            sample.game_used2,
            sample.game_used3,
            sample.game_used4,
            sample.game_used5,
            sample.game_used6,
            sample.game_used7,
            sample.game_used8,
            sample.game_used9,
            sample.game_used10
        };
        const uint8_t status[]{
            sample.game_status0,
            sample.game_status1,
            sample.game_status2,
            sample.game_status3,
            sample.game_status4,
            sample.game_status5,
            sample.game_status6,
            sample.game_status7,
            sample.game_status8,
            sample.game_status9,
            sample.game_status10
        };
        for (int i = 0; i < 11; ++i) {
            game->players[i].occupied = occupied[i];
            game->players[i].status = status[i];
        }
        if (std::string_view(sample.name) == "skip missing and human")
            std::memset(game->players[0].name, '!', 32);
        auto expected = std::make_unique<oa::kingdoms::KingdomsGame>(*game);
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = number_seats_changes[sample.first_change + i];
            OA_CHECK(change.buffer == number_seats_game);
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
        }
        k::sim_number_ai_seats(*game);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
}

// clang-format off
// Reference cases, generated: set hjtpmzhngk, 14 cases. Do not edit by hand.
enum ScoreBuffer : int8_t { score_def, score_weapons };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScoreCase {
    const char* name{};
    ScoreRef def_ptr{};
    uint32_t def_traits{};
    ScoreRef def_w1{};
    ScoreRef def_w2{};
    ScoreRef def_w3{};
    int32_t weapons_range0{};
    uint16_t weapons_damage0{};
    int32_t weapons_range1{};
    uint16_t weapons_damage1{};
    int32_t weapons_range2{};
    uint16_t weapons_damage2{};
    int8_t result{};
};
inline constexpr ScoreCase score_cases[] = {
    {"idle", {score_def, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0u, 0, 0u, 0, 0u, 1},
    {"armed", {score_def, 0}, 65536u, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0u, 0, 0u, 0, 0u, 11},
    {"one", {score_def, 0}, 65536u, {score_weapons, 0}, {-1, 0}, {-1, 0}, 200, 80u, 0, 0u, 0, 0u, 20},
    {"third", {score_def, 0}, 0u, {-1, 0}, {-1, 0}, {score_weapons, 512}, 0, 0u, 0, 0u, 100, 0u, 7},
    {"heavy", {score_def, 0}, 65536u, {score_weapons, 0}, {score_weapons, 256}, {score_weapons, 512}, 10000, 4000u, 10000, 4000u, 10000, 4000u, 100},
    {"negative", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, -20000, 0u, 0, 0u, 0, 0u, -100},
    {"inside", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, -10000, 0u, 0, 0u, 0, 0u, -94},
    {"just over", {score_def, 0}, 65536u, {score_weapons, 0}, {-1, 0}, {-1, 0}, 8000, 200u, 0, 0u, 0, 0u, 100},
    {"just under", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, -10700, 0u, 0, 0u, 0, 0u, -100},
    {"exact 100", {score_def, 0}, 65536u, {score_weapons, 0}, {-1, 0}, {-1, 0}, 7900, 200u, 0, 0u, 0, 0u, 100},
    {"exact -100", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, -10600, 0u, 0, 0u, 0, 0u, -100},
    {"damage top", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, 0, 65535u, 0, 0u, 0, 0u, 100},
    {"range -199", {score_def, 0}, 0u, {score_weapons, 0}, {-1, 0}, {-1, 0}, -199, 0u, 0, 0u, 0, 0u, 5},
    {"all three", {score_def, 0}, 65536u, {score_weapons, 0}, {score_weapons, 256}, {score_weapons, 512}, 124, 81u, -199, 39u, 405, 40u, 33},
};
// End of reference cases hjtpmzhngk.
// Reference cases, generated: set vvsvmsgzkt, 14 cases. Do not edit by hand.
enum ClassificationBuffer : int8_t { classification_def, classification_weapons };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClassificationRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClassificationCase {
    const char* name{};
    ClassificationRef def_ptr{};
    uint32_t def_traits{};
    ClassificationRef def_w1{};
    ClassificationRef def_w2{};
    ClassificationRef def_w3{};
    int32_t weapons_range0{};
    uint16_t weapons_damage0{};
    int32_t weapons_range1{};
    uint16_t weapons_damage1{};
    int32_t weapons_range2{};
    uint16_t weapons_damage2{};
    int32_t result{};
};
inline constexpr ClassificationCase classification_cases[] = {
    {"idle", {classification_def, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0u, 0, 0u, 0, 0u, 2},
    {"armed", {classification_def, 0}, 65536u, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0u, 0, 0u, 0, 0u, 12},
    {"one", {classification_def, 0}, 65536u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, 200, 80u, 0, 0u, 0, 0u, 21},
    {"third", {classification_def, 0}, 0u, {-1, 0}, {-1, 0}, {classification_weapons, 512}, 0, 0u, 0, 0u, 100, 0u, 8},
    {"heavy", {classification_def, 0}, 65536u, {classification_weapons, 0}, {classification_weapons, 256}, {classification_weapons, 512}, 10000, 4000u, 10000, 4000u, 10000, 4000u, 100},
    {"negative", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, -20000, 0u, 0, 0u, 0, 0u, -99},
    {"inside", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, -10000, 0u, 0, 0u, 0, 0u, -93},
    {"just over", {classification_def, 0}, 65536u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, 8000, 200u, 0, 0u, 0, 0u, 100},
    {"just under", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, -10700, 0u, 0, 0u, 0, 0u, -99},
    {"exact 100", {classification_def, 0}, 65536u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, 7900, 200u, 0, 0u, 0, 0u, 100},
    {"exact -100", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, -10600, 0u, 0, 0u, 0, 0u, -99},
    {"damage top", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, 0, 65535u, 0, 0u, 0, 0u, 100},
    {"range -199", {classification_def, 0}, 0u, {classification_weapons, 0}, {-1, 0}, {-1, 0}, -199, 0u, 0, 0u, 0, 0u, 6},
    {"all three", {classification_def, 0}, 65536u, {classification_weapons, 0}, {classification_weapons, 256}, {classification_weapons, 512}, 124, 81u, -199, 39u, 405, 40u, 34},
};
// End of reference cases vvsvmsgzkt.
// Reference cases, generated: set nphjygkkqr, 6 cases. Do not edit by hand.
enum WeightsBuffer : int8_t { weights_game, weights_side, weights_mask, weights_values, weights_locks };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeightsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WeightsCase {
    const char* name{};
    uint32_t seat{};
    WeightsRef bits{};
    /// Bit pattern.
    uint32_t factor{};
    uint32_t lock{};
    int32_t game_type_count{};
    WeightsRef side_values_ptr{};
    WeightsRef side_locks_ptr{};
    uint32_t mask_bits{};
    uint8_t values_entries[4]{};
    uint32_t locks_items[4]{};
    WeightsRef game_ptr{};
    WeightsRef seat_ptr{};
    /// Index into weights_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WeightsCase weights_cases[] = {
    {"scale", 0u, {weights_mask, 0}, 0x3f000000u, 0u, 4, {weights_values, 0}, {weights_locks, 0}, 15u, {98u, 255u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 0, 2},
    {"lock after", 0u, {weights_mask, 0}, 0x40200000u, 7u, 4, {weights_values, 0}, {weights_locks, 0}, 15u, {98u, 40u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 2, 4},
    {"unselected", 0u, {weights_mask, 0}, 0xc0000000u, 1u, 4, {weights_values, 0}, {weights_locks, 0}, 5u, {98u, 40u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 6, 0},
    {"wrap", 0u, {weights_mask, 0}, 0x4f802666u, 0u, 4, {weights_values, 0}, {weights_locks, 0}, 2u, {98u, 1u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 6, 1},
    {"power", 0u, {weights_mask, 0}, 0x4f800000u, 1u, 4, {weights_values, 0}, {weights_locks, 0}, 2u, {98u, 1u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 7, 2},
    {"none", 0u, {weights_mask, 0}, 0x00000000u, 0u, 4, {weights_values, 0}, {weights_locks, 0}, 15u, {98u, 0u, 87u, 51u}, {0u, 0u, 7u, 0u}, {weights_game, 0}, {weights_side, 0}, 9, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WeightsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WeightsChange weights_changes[] = {
    {weights_values, 1, 0x64},
    {weights_values, 3, 0x19},
    {weights_values, 1, 0x64},
    {weights_values, 3, 0x64},
    {weights_locks, 4, 0x01},
    {weights_locks, 12, 0x01},
    {weights_values, 1, 0x64},
    {weights_values, 1, 0x00},
    {weights_locks, 4, 0x01},
    {weights_values, 3, 0x00},
};
// End of reference cases nphjygkkqr.
// Reference cases, generated: set vwwtgqgmjx, 3 cases. Do not edit by hand.
enum LimitsBuffer : int8_t { limits_game, limits_side, limits_mask, limits_values, limits_locks };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LimitsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LimitsCase {
    const char* name{};
    uint32_t seat{};
    LimitsRef bits{};
    int32_t limit{};
    uint32_t lock{};
    int32_t game_type_count{};
    LimitsRef side_values_ptr{};
    LimitsRef side_locks_ptr{};
    uint32_t mask_bits{};
    int32_t values_entries[4]{};
    uint32_t locks_items[4]{};
    LimitsRef game_ptr{};
    LimitsRef seat_ptr{};
    /// Index into limits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LimitsCase limits_cases[] = {
    {"unlimited", 0u, {limits_mask, 0}, -1, 7u, 4, {limits_values, 0}, {limits_locks, 0}, 15u, {98, 42, 87, 51}, {0u, 0u, 7u, 0u}, {limits_game, 0}, {limits_side, 0}, 0, 10},
    {"zero", 0u, {limits_mask, 0}, 0, 0u, 4, {limits_values, 0}, {limits_locks, 0}, 11u, {98, 8, 87, 51}, {0u, 0u, 7u, 0u}, {limits_game, 0}, {limits_side, 0}, 10, 2},
    {"high", 0u, {limits_mask, 0}, 1898136935, 0u, 4, {limits_values, 0}, {limits_locks, 0}, 4u, {98, 54, 87, 51}, {0u, 0u, 7u, 0u}, {limits_game, 0}, {limits_side, 0}, 12, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LimitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LimitsChange limits_changes[] = {
    {limits_values, 4, 0xff},
    {limits_values, 5, 0xff},
    {limits_values, 6, 0xff},
    {limits_values, 7, 0xff},
    {limits_values, 12, 0xff},
    {limits_values, 13, 0xff},
    {limits_values, 14, 0xff},
    {limits_values, 15, 0xff},
    {limits_locks, 4, 0x01},
    {limits_locks, 12, 0x01},
    {limits_values, 4, 0x00},
    {limits_values, 12, 0x00},
};
// End of reference cases vwwtgqgmjx.
// Reference cases, generated: set zxwxgqxrjt, 2 cases. Do not edit by hand.
enum WeightTextBuffer : int8_t { weight_text_game, weight_text_side, weight_text_locks, weight_text_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeightTextRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WeightTextCase {
    const char* name{};
    uint32_t seat{};
    int32_t game_type_count{};
    WeightTextRef game_defs_ptr{};
    WeightTextRef side_weight_locks{};
    WeightTextRef side_limit_locks{};
    uint32_t locks_weights[6]{};
    uint32_t locks_limits[6]{};
    uint32_t defs_trait0{};
    uint32_t defs_line0{};
    uint32_t defs_trait1{};
    uint32_t defs_line1{};
    uint32_t defs_trait2{};
    uint32_t defs_line2{};
    uint32_t defs_trait3{};
    uint32_t defs_line3{};
    uint32_t defs_trait4{};
    uint32_t defs_line4{};
    uint32_t defs_trait5{};
    uint32_t defs_line5{};
    WeightTextRef game_ptr{};
    WeightTextRef seat_ptr{};
    /// Index into weight_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WeightTextCase weight_text_cases[] = {
    {"empty", 0u, 1, {weight_text_defs, 0}, {weight_text_locks, 0}, {weight_text_locks, 24}, {0u, 0u, 1u, 0u, 0u, 2u}, {0u, 1u, 0u, 0u, 0u, 7u}, 128u, 64u, 128u, 65u, 128u, 16962u, 0u, 67u, 128u, 0u, 128u, 4539717u, {weight_text_game, 0}, {weight_text_side, 0}, 0, 1},
    {"two commands", 0u, 6, {weight_text_defs, 0}, {weight_text_locks, 0}, {weight_text_locks, 24}, {0u, 0u, 1u, 0u, 0u, 2u}, {0u, 1u, 0u, 0u, 0u, 7u}, 128u, 64u, 128u, 65u, 128u, 16962u, 0u, 67u, 128u, 0u, 128u, 4539717u, {weight_text_game, 0}, {weight_text_side, 0}, 1, 5},
};
enum WeightTextCalled : uint8_t { weight_text_calls_plan, weight_text_calls_clear, weight_text_calls_execute };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeightTextCall {
    WeightTextCalled called{};
    uint8_t argument_count{};
    WeightTextRef arguments[4]{};
    WeightTextRef result{};
};
inline constexpr WeightTextCall weight_text_calls[] = {
    {weight_text_calls_plan, 0, {}, {-1, 0}},
    {weight_text_calls_plan, 0, {}, {-1, 0}},
    {weight_text_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {weight_text_calls_execute, 4, {{weight_text_defs, 842}, {-1, 1}, {-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {weight_text_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {weight_text_calls_execute, 4, {{weight_text_defs, 3546}, {-1, 3}, {-2, 0}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases zxwxgqxrjt.
// Reference cases, generated: set zgvthttxzn, 2 cases. Do not edit by hand.
enum LimitTextBuffer : int8_t { limit_text_game, limit_text_side, limit_text_locks, limit_text_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LimitTextRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LimitTextCase {
    const char* name{};
    uint32_t seat{};
    int32_t game_type_count{};
    LimitTextRef game_defs_ptr{};
    LimitTextRef side_weight_locks{};
    LimitTextRef side_limit_locks{};
    uint32_t locks_weights[6]{};
    uint32_t locks_limits[6]{};
    uint32_t defs_trait0{};
    uint32_t defs_line0{};
    uint32_t defs_trait1{};
    uint32_t defs_line1{};
    uint32_t defs_trait2{};
    uint32_t defs_line2{};
    uint32_t defs_trait3{};
    uint32_t defs_line3{};
    uint32_t defs_trait4{};
    uint32_t defs_line4{};
    uint32_t defs_trait5{};
    uint32_t defs_line5{};
    LimitTextRef game_ptr{};
    LimitTextRef seat_ptr{};
    /// Index into limit_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LimitTextCase limit_text_cases[] = {
    {"empty", 0u, 1, {limit_text_defs, 0}, {limit_text_locks, 0}, {limit_text_locks, 24}, {0u, 0u, 1u, 0u, 0u, 2u}, {0u, 1u, 0u, 0u, 0u, 7u}, 128u, 64u, 128u, 65u, 128u, 16962u, 0u, 67u, 128u, 0u, 128u, 4539717u, {limit_text_game, 0}, {limit_text_side, 0}, 0, 1},
    {"two commands", 0u, 6, {limit_text_defs, 0}, {limit_text_locks, 0}, {limit_text_locks, 24}, {0u, 0u, 1u, 0u, 0u, 2u}, {0u, 1u, 0u, 0u, 0u, 7u}, 128u, 64u, 128u, 65u, 128u, 16962u, 0u, 67u, 128u, 0u, 128u, 4539717u, {limit_text_game, 0}, {limit_text_side, 0}, 1, 5},
};
enum LimitTextCalled : uint8_t { limit_text_calls_plan, limit_text_calls_clear, limit_text_calls_execute };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LimitTextCall {
    LimitTextCalled called{};
    uint8_t argument_count{};
    LimitTextRef arguments[4]{};
    LimitTextRef result{};
};
inline constexpr LimitTextCall limit_text_calls[] = {
    {limit_text_calls_plan, 0, {}, {-1, 0}},
    {limit_text_calls_plan, 0, {}, {-1, 0}},
    {limit_text_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {limit_text_calls_execute, 4, {{limit_text_defs, 1518}, {-1, 2}, {-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {limit_text_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {limit_text_calls_execute, 4, {{limit_text_defs, 3546}, {-1, 3}, {-2, 0}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases zgvthttxzn.
// Reference cases, generated: set zvqzsssjxw, 64 cases. Do not edit by hand.
enum PriorityBuffer : int8_t { priority_game, priority_side, priority_player, priority_pool, priority_tables, priority_defs, priority_priorities, priority_scores };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PriorityRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PriorityCase {
    const char* name{};
    PriorityRef seat{};
    int32_t game_type_count{};
    PriorityRef game_defs_ptr{};
    PriorityRef side_player{};
    PriorityRef side_priorities{};
    PriorityRef side_priorities_end{};
    PriorityRef side_priorities_room{};
    PriorityRef side_live{};
    PriorityRef side_finished{};
    PriorityRef side_scores{};
    PriorityRef side_scores_end{};
    PriorityRef side_scores_room{};
    PriorityRef side_limits{};
    uint16_t player_limit{};
    PriorityRef player_pool{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    int16_t tables_live{};
    int16_t tables_finished{};
    int32_t tables_limit{};
    uint32_t defs_traits{};
    uint32_t defs_caps{};
    /// Bit pattern.
    uint32_t defs_cost{};
    int16_t defs_depth{};
    PriorityRef game_ptr{};
    uint32_t random_state{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into priority_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PriorityCase priority_cases[] = {
    {"grow", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 0}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 0}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 0, 6},
    {"shrink", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 3}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 3}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 6, 4},
    {"income", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x3f800000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 10, 2},
    {"negative", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x42480000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 12, 2},
    {"equal", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41f00000u, 0x42c80000u, 0x3f800000u, 0x3f800000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 14, 2},
    {"quarter", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41200000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 8, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 16, 2},
    {"half", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41200000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 4, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 18, 2},
    {"over half", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41200000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 3, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 20, 2},
    {"quarter deficit", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 8, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 22, 2},
    {"half deficit", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 4, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 24, 2},
    {"over half deficit", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 3, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 26, 2},
    {"unfinished builder", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 1, 8, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 28, 2},
    {"water", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 1, 1, 2, 0u, 0u, 0x43fa0000u, 0, {priority_game, 0}, 17u, false, 0, 30, 2},
    {"armed", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0, 2, 65536u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 32, 2},
    {"feature", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0, 2, 16842752u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 34, 2},
    {"yard", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 36, 2},
    {"yard low", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x3f800000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 0u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 38, 2},
    {"yard cutoff", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41f00000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 256u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 40, 2},
    {"yard not scarce", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x40000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 42, 2},
    {"yard unfinished", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 1, 2, 256u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 44, 2},
    {"yard tiny cap", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x40000000u, 0x3c23d70au, 0x00000000u, 0x3f800000u, 2, 2, 2, 256u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 46, 2},
    {"water clamp", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0, 2, 65536u, 0u, 0x43fa0000u, 0, {priority_game, 0}, 17u, false, 0, 48, 2},
    {"cost 9 65536", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 50, 2},
    {"cost 9 65792", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65792u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 52, 2},
    {"cost 40 65536", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 40u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 54, 2},
    {"cost 40 65792", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 40u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65792u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 56, 2},
    {"cost 80 65536", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 80u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 58, 2},
    {"cost 80 65792", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 80u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65792u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 60, 2},
    {"cost 160 65536", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 160u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 62, 2},
    {"cost 160 65792", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 160u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65792u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 64, 2},
    {"small draw", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x4415c000u, -1, {priority_game, 0}, 17u, true, 285719u, 66, 2},
    {"high cost", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x460ca000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 68, 2},
    {"negative count", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, -1, -1, 8, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 70, 2},
    {"cost boundary", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 72, 2},
    {"positive rounding", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x3c23d70au, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 74, 2},
    {"negative rounding", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x40000000u, 0x42c80000u, 0x00000000u, 0x3c1374bcu, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 76, 2},
    {"less than half", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 5, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 78, 2},
    {"below quarter", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 9, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 80, 2},
    {"above quarter", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 7, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 82, 2},
    {"first affordable", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x44160000u, -1, {priority_game, 0}, 17u, true, 285719u, 84, 2},
    {"unarmed expensive", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x44fa0000u, -1, {priority_game, 0}, 17u, true, 285719u, 86, 2},
    {"unlimited", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x3f800000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, -1, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 88, 2},
    {"in water", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, 1, {priority_game, 0}, 17u, false, 0, 90, 2},
    {"yard high cap", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x40000000u, 0x3ca3d70au, 0x00000000u, 0x3f800000u, 2, 2, 2, 256u, 2147483648u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 92, 2},
    {"draw edge 38", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 38u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 94, 2},
    {"draw edge 39", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 39u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 96, 2},
    {"draw edge 58", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 58u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 98, 2},
    {"draw edge 59", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 59u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 100, 2},
    {"draw edge 116", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 116u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 102, 2},
    {"draw edge 117", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 117u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 65536u, 0u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 104, 2},
    {"no types", {priority_side, 0}, 0, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 0}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {priority_game, 0}, 17u, false, 0, 106, 0},
    {"yard expensive cutoff", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41f00000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 256u, 2147483648u, 0x4604d000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 106, 2},
    {"yard close", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x3f800000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 0u, 2147483648u, 0x44228000u, -1, {priority_game, 0}, 17u, true, 285719u, 108, 2},
    {"last affordable", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0, 2, 65536u, 0u, 0x43f98000u, -1, {priority_game, 0}, 17u, false, 0, 110, 2},
    {"draw cost", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 0, 0, 2, 65536u, 0u, 0x44480000u, -1, {priority_game, 0}, 17u, true, 1711656657u, 112, 2},
    {"low cost small draw", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 39u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 507111939u, 114, 2},
    {"low cost medium draw", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 59u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 1815247477u, 116, 2},
    {"at cutoff with draws", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 9u, {priority_pool, 0}, 0x41f00000u, 0x42c80000u, 0x00000000u, 0x3f800000u, 2, 2, 2, 0u, 2147483648u, 0x451c4000u, -1, {priority_game, 0}, 17u, true, 285719u, 118, 2},
    {"cheap draw 10", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 10u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 120, 2},
    {"cheap draw 20", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 20u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 122, 2},
    {"cheap draw 30", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 30u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 124, 2},
    {"cheap draw 37", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 37u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 126, 2},
    {"cheap draw 38", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 38u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 285719u, 128, 2},
    {"cheap draw 39", {priority_side, 0}, 2, {priority_defs, 0}, {priority_player, 0}, {priority_priorities, 0}, {priority_priorities, 2}, {priority_priorities, 3}, {priority_tables, 0}, {priority_tables, 4}, {priority_scores, 0}, {priority_scores, 2}, {priority_scores, 3}, {priority_tables, 8}, 39u, {priority_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 0u, 0u, 0x43fa8000u, -1, {priority_game, 0}, 17u, true, 507111939u, 130, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PriorityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PriorityChange priority_changes[] = {
    {priority_side, 109, 0x02},
    {priority_side, 169, 0x02},
    {priority_priorities, 0, 0x00},
    {priority_priorities, 1, 0x06},
    {priority_scores, 0, 0x00},
    {priority_scores, 1, 0x02},
    {priority_side, 109, 0x02},
    {priority_side, 169, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x1f},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x0b},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x07},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x04},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x54},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x3d},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x1f},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x42},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x64},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x03},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x08},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x03},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x09},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x11},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x16},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x15},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x1a},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x07},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x06},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x10},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x12},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x03},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x03},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x03},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x11},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x11},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x15},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x1f},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x54},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x48},
    {priority_scores, 1, 0x0c},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x00},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
    {priority_priorities, 1, 0x01},
    {priority_scores, 1, 0x02},
};
// End of reference cases zvqzsssjxw.
// Reference cases, generated: set pwqpmjyhmn, 2 cases. Do not edit by hand.
enum FreshRowsBuffer : int8_t { fresh_rows_game, fresh_rows_side, fresh_rows_player, fresh_rows_pool, fresh_rows_tables, fresh_rows_defs, fresh_rows_priorities, fresh_rows_scores };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreshRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FreshRowsCase {
    const char* name{};
    FreshRowsRef seat{};
    int32_t game_type_count{};
    FreshRowsRef game_defs_ptr{};
    FreshRowsRef side_player{};
    FreshRowsRef side_priorities{};
    FreshRowsRef side_priorities_end{};
    FreshRowsRef side_priorities_room{};
    FreshRowsRef side_live{};
    FreshRowsRef side_finished{};
    FreshRowsRef side_scores{};
    FreshRowsRef side_scores_end{};
    FreshRowsRef side_scores_room{};
    FreshRowsRef side_limits{};
    uint16_t player_limit{};
    FreshRowsRef player_pool{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    int16_t tables_live{};
    int16_t tables_finished{};
    int32_t tables_limit{};
    uint32_t defs_traits{};
    uint32_t defs_caps{};
    /// Bit pattern.
    uint32_t defs_cost{};
    int16_t defs_depth{};
    FreshRowsRef game_ptr{};
    uint32_t random_state{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into fresh_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fresh_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FreshRowsCase fresh_rows_cases[] = {
    {"first score table", {fresh_rows_side, 0}, 2, {fresh_rows_defs, 0}, {fresh_rows_player, 0}, {fresh_rows_priorities, 0}, {fresh_rows_priorities, 0}, {fresh_rows_priorities, 3}, {fresh_rows_tables, 0}, {fresh_rows_tables, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {fresh_rows_tables, 8}, 9u, {fresh_rows_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {fresh_rows_game, 0}, 17u, false, 0, 0, 16, 0, 2},
    {"first definition alone", {fresh_rows_side, 0}, 1, {fresh_rows_defs, 0}, {fresh_rows_player, 0}, {fresh_rows_priorities, 0}, {fresh_rows_priorities, 0}, {fresh_rows_priorities, 3}, {fresh_rows_tables, 0}, {fresh_rows_tables, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {fresh_rows_tables, 8}, 9u, {fresh_rows_pool, 0}, 0x00000000u, 0x42c80000u, 0x00000000u, 0x00000000u, 2, 2, 2, 256u, 0u, 0x43fa0000u, -1, {fresh_rows_game, 0}, 17u, false, 0, 16, 14, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreshRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FreshRowsChange fresh_rows_changes[] = {
    {fresh_rows_side, 109, 0x02},
    {fresh_rows_side, 166, 0x94},
    {fresh_rows_side, 167, 0x01},
    {fresh_rows_side, 168, 0x38},
    {fresh_rows_side, 169, 0x02},
    {fresh_rows_side, 170, 0x94},
    {fresh_rows_side, 171, 0x01},
    {fresh_rows_side, 172, 0x38},
    {fresh_rows_side, 173, 0x02},
    {fresh_rows_side, 174, 0x94},
    {fresh_rows_side, 175, 0x01},
    {fresh_rows_side, 176, 0x38},
    {fresh_rows_priorities, 0, 0x00},
    {fresh_rows_priorities, 1, 0x06},
    {fresh_rows_scores, 0, 0x00},
    {fresh_rows_scores, 1, 0x02},
    {fresh_rows_side, 109, 0x01},
    {fresh_rows_side, 166, 0x94},
    {fresh_rows_side, 167, 0x01},
    {fresh_rows_side, 168, 0x38},
    {fresh_rows_side, 169, 0x01},
    {fresh_rows_side, 170, 0x94},
    {fresh_rows_side, 171, 0x01},
    {fresh_rows_side, 172, 0x38},
    {fresh_rows_side, 173, 0x01},
    {fresh_rows_side, 174, 0x94},
    {fresh_rows_side, 175, 0x01},
    {fresh_rows_side, 176, 0x38},
    {fresh_rows_priorities, 0, 0x00},
    {fresh_rows_scores, 0, 0x00},
};
enum FreshRowsCalled : uint8_t { fresh_rows_calls_reserve, fresh_rows_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreshRowsCall {
    FreshRowsCalled called{};
    uint8_t argument_count{};
    FreshRowsRef arguments[1]{};
    FreshRowsRef result{};
};
inline constexpr FreshRowsCall fresh_rows_calls[] = {
    {fresh_rows_calls_reserve, 1, {{-1, 2}}, {fresh_rows_scores, 0}},
    {fresh_rows_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {fresh_rows_calls_reserve, 1, {{-1, 1}}, {fresh_rows_scores, 0}},
    {fresh_rows_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases pwqpmjyhmn.
// clang-format on

template <class Case, class Score>
void check_threat(const Case& c, Score score) {
    using oa::kingdoms::KingdomsUnitDef;
    using oa::kingdoms::KingdomsWeapon;
    KingdomsUnitDef def{};
    def.trait_flags = c.def_traits;
    def.weapon_1 = c.def_w1.buffer < 0 ? 0u : 1u;
    def.weapon_2 = c.def_w2.buffer < 0 ? 0u : 2u;
    def.weapon_3 = c.def_w3.buffer < 0 ? 0u : 3u;
    KingdomsWeapon weapons[4]{};
    weapons[1].range = c.weapons_range0;
    weapons[1].damage_default = c.weapons_damage0;
    weapons[2].range = c.weapons_range1;
    weapons[2].damage_default = c.weapons_damage1;
    weapons[3].range = c.weapons_range2;
    weapons[3].damage_default = c.weapons_damage2;
    OA_CHECK(score(def, std::span<const KingdomsWeapon>(weapons)) == c.result);
}

template <class Case, class Change>
void check_priority(
    const Case& c, const Change* changes, int8_t side, int8_t score_rows, int8_t priority_rows
) {
    using oa::kingdoms::KingdomsGame;
    using oa::kingdoms::KingdomsPlayerPool;
    using oa::kingdoms::KingdomsUnitDef;
    using oa::kingdoms::sim::map::SeatSearch;
    auto game = std::make_unique<KingdomsGame>();
    game->unit_def_count = c.game_type_count;
    auto& player = game->players[0];
    player.unit_limit = c.player_limit;
    KingdomsPlayerPool pool{};
    pool.cap = std::bit_cast<float>(c.pool_cap);
    pool.level = std::bit_cast<float>(c.pool_level);
    pool.samples[0].produced = std::bit_cast<float>(c.pool_produced);
    pool.samples[0].requested = std::bit_cast<float>(c.pool_requested);
    KingdomsUnitDef definitions[2]{};
    definitions[1].trait_flags = c.defs_traits;
    definitions[1].capability_flags = c.defs_caps;
    definitions[1].build_cost = std::bit_cast<float>(c.defs_cost);
    definitions[1].min_water_depth = c.defs_depth;
    uint16_t live[] = {0, static_cast<uint16_t>(c.tables_live)};
    uint16_t finished[] = {0, static_cast<uint16_t>(c.tables_finished)};
    uint32_t limits[] = {0, static_cast<uint32_t>(c.tables_limit)};
    SeatSearch seat{};
    seat.spare.live = c.side_scores.buffer >= 0;
    seat.spare.count = static_cast<int32_t>(c.side_scores_end.offset);
    seat.spare.room = static_cast<int32_t>(c.side_scores_room.offset);
    seat.narrow.live = 1;
    seat.narrow.count = static_cast<int32_t>(c.side_priorities_end.offset);
    seat.narrow.room = static_cast<int32_t>(c.side_priorities_room.offset);
    auto expected = seat;
    std::array<uint8_t, 4> scores{0xa5, 0xa5, 0xa5, 0xa5};
    auto priorities = scores;
    auto expected_scores = scores;
    auto expected_priorities = priorities;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == score_rows)
            expected_scores.at(change.offset) = change.value;
        else if (change.buffer == priority_rows)
            expected_priorities.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == side);
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        }
    }
    if constexpr (std::is_same_v<Case, FreshRowsCase>) {
        // A fresh table reserves one byte per definition. The seat keeps
        // the resulting live flag, count and room instead of three references.
        OA_CHECK(c.call_count == 2);
        const auto reserve = fresh_rows_calls[c.first_call];
        const auto release = fresh_rows_calls[c.first_call + 1];
        OA_CHECK(reserve.called == fresh_rows_calls_reserve && reserve.result.buffer == score_rows);
        OA_CHECK(release.called == fresh_rows_calls_release && release.arguments[0].offset == 0);
        const auto base = expected.spare.live;
        expected.spare.live = base != 0;
        expected.spare.count -= base;
        expected.spare.room -= base;
    }
    k::Knowledge data{seat, player};
    data.pool = &pool;
    data.live = live;
    data.finished = finished;
    data.limits = limits;
    data.definitions = definitions;
    data.priorities = priorities;
    data.scores = scores;
    // All samples except the first are zero.
    int calls = 0;
    data.priority.context = &calls;
    data.priority.produced = [](void* context, const KingdomsPlayerPool& p) {
        auto& count = *static_cast<int*>(context);
        OA_CHECK(count == 0);
        ++count;
        return static_cast<double>(p.samples[0].produced) * (30.0F / 29.0F);
    };
    data.priority.requested = [](void* context, const KingdomsPlayerPool& p) {
        auto& count = *static_cast<int*>(context);
        OA_CHECK(count == 1);
        ++count;
        return static_cast<double>(p.samples[0].requested) * (30.0F / 29.0F);
    };
    uint32_t state = c.random_state;
    k::sim_write_build_priority(data, *game, state);
    OA_CHECK(calls == 2);
    if constexpr (std::is_same_v<Case, FreshRowsCase>)
        OA_CHECK(seat.spare.room == fresh_rows_calls[c.first_call].arguments[0].offset);
    OA_CHECK(state == (c.random_state_written ? c.random_state_after : c.random_state));
    OA_CHECK(scores == expected_scores);
    OA_CHECK(priorities == expected_priorities);
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
}

using sim::ai::profile::ProfileEntries;
using sim::ai::profile::ProfileLines;

template <class Case, class Change>
void check_profile_entries(const Case& c, const Change* changes, int8_t values, int8_t locks) {
    using Value = std::remove_cvref_t<decltype(c.values_entries[0])>;
    using Entries = ProfileEntries<Value>;
    auto actual_values = std::to_array(c.values_entries);
    auto actual_locks = std::to_array(c.locks_items);
    Entries entries{actual_values, actual_locks};
    auto expected_values = actual_values;
    auto expected_locks = actual_locks;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == values)
            std::as_writable_bytes(std::span(expected_values))[change.offset] =
                std::byte{change.value};
        else {
            OA_CHECK(change.buffer == locks);
            std::as_writable_bytes(std::span(expected_locks))[change.offset] =
                std::byte{change.value};
        }
    }
    const auto selected = [&](uint32_t index) { return (c.mask_bits & (1u << index)) != 0; };
    const auto count = static_cast<uint32_t>(c.game_type_count);
    if constexpr (std::is_same_v<Case, WeightsCase>)
        shared::scale_weights<Entries, Entries>(
            entries,
            count,
            c.lock != 0,
            std::bit_cast<float>(c.factor),
            selected,
            oa::base::game_math::truncate_low32
        );
    else
        shared::store_limits<Entries, Entries>(entries, count, c.lock != 0, c.limit, selected);
    OA_CHECK(actual_values == expected_values);
    OA_CHECK(actual_locks == expected_locks);
}

template <class Case, class Call, class Event>
void check_profile_lines(
    const Case& c,
    const Call* calls,
    const uint32_t* locks,
    int8_t definitions,
    Event plan,
    Event clear,
    Event execute
) {
    using oa::kingdoms::KingdomsUnitDef;
    KingdomsUnitDef units[6]{};
    ProfileLines lines{units, {locks, std::size(units)}};
    const uint32_t traits[] = {
        c.defs_trait0, c.defs_trait1, c.defs_trait2, c.defs_trait3, c.defs_trait4, c.defs_trait5
    };
    const uint32_t text[] = {
        c.defs_line0, c.defs_line1, c.defs_line2, c.defs_line3, c.defs_line4, c.defs_line5
    };
    for (size_t i = 0; i < std::size(units); ++i) {
        units[i].trait_flags = traits[i];
        std::memcpy(units[i].ai_weight, &text[i], sizeof text[i]);
    }
    bool active = false;
    uint32_t seen = 0;
    auto run = [&](const char* line, size_t length, bool& matching) {
        OA_CHECK(matching);
        if (seen + 2 >= c.call_count) {
            OA_CHECK(false);
            return;
        }
        const auto& reset = calls[c.first_call + 1 + seen];
        const auto& command = calls[c.first_call + 2 + seen];
        OA_CHECK(reset.called == clear && reset.arguments[0].buffer == -2);
        OA_CHECK(command.called == execute && command.argument_count == 4);
        OA_CHECK(command.arguments[0].buffer == definitions);
        const auto offset = static_cast<size_t>(command.arguments[0].offset);
        const auto index = offset / sizeof(KingdomsUnitDef);
        OA_CHECK(offset % sizeof(KingdomsUnitDef) == offsetof(KingdomsUnitDef, ai_weight));
        OA_CHECK(index < std::size(lines.defs) && line == lines.defs[index].ai_weight);
        OA_CHECK(length == static_cast<size_t>(command.arguments[1].offset));
        OA_CHECK(command.arguments[2].buffer == -2);
        OA_CHECK(command.arguments[3].offset == UINT32_MAX);
        seen += 2;
    };
    shared::apply_downloadable<ProfileLines, ProfileLines>(
        lines, static_cast<uint32_t>(c.game_type_count), active, run
    );
    OA_CHECK(active && calls[c.first_call].called == plan);
    OA_CHECK(seen + 1 == c.call_count);
}

void check_shared() {
    for (const auto& c : score_cases)
        check_threat(c, k::sim_score_weapon_defs);
    for (const auto& c : classification_cases)
        check_threat(c, k::sim_bump_weapon_score);
    for (const auto& c : priority_cases)
        check_priority(c, priority_changes, priority_side, priority_scores, priority_priorities);
    for (const auto& c : fresh_rows_cases)
        check_priority(
            c, fresh_rows_changes, fresh_rows_side, fresh_rows_scores, fresh_rows_priorities
        );
    for (const auto& c : weights_cases)
        check_profile_entries(c, weights_changes, weights_values, weights_locks);
    for (const auto& c : limits_cases)
        check_profile_entries(c, limits_changes, limits_values, limits_locks);
    for (const auto& c : weight_text_cases)
        check_profile_lines(
            c,
            weight_text_calls,
            c.locks_weights,
            weight_text_defs,
            weight_text_calls_plan,
            weight_text_calls_clear,
            weight_text_calls_execute
        );
    for (const auto& c : limit_text_cases)
        check_profile_lines(
            c,
            limit_text_calls,
            c.locks_limits,
            limit_text_defs,
            limit_text_calls_plan,
            limit_text_calls_clear,
            limit_text_calls_execute
        );
}

template <class T, class Change>
void patch_byte(T& value, const Change& change) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = std::byte{change.value};
}

template <class T, class Case, class Change>
T changed(T before, const Case& c, const Change* changes, int buffer) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& d = changes[c.first_change + i];
        if (d.buffer == buffer)
            patch_byte(before, d);
    }
    return before;
}

template <class Case>
k::AiReader initial_reader(const Case& c) {
    k::AiReader reader{};
    std::memcpy(reader.word, c.reader_word, sizeof c.reader_word);
    reader.start = static_cast<uint32_t>(c.reader_start.offset);
    reader.cursor = static_cast<uint32_t>(c.reader_cursor.offset);
    reader.end = static_cast<uint32_t>(c.reader_end.offset);
    reader.error = c.reader_error;
    reader.cached = c.reader_cached;
    reader.token = c.reader_token;
    return reader;
}

template <class Case, class Change>
void check_token(const Case& c, const Change* changes, std::span<const uint8_t> text) {
    auto reader = initial_reader(c);
    const auto expected = changed(reader, c, changes, c.self.buffer);
    OA_CHECK(k::sim_read_ai_token(reader, text) == c.result);
    OA_CHECK(std::memcmp(&reader, &expected, sizeof reader) == 0);
}

template <class Case, class Change, class Call>
void check_integer_or_error(const Case& c, const Change* changes, const Call* calls) {
    auto reader = initial_reader(c);
    const auto expected = changed(reader, c, changes, c.self.buffer);
    auto game = std::make_unique<KingdomsGame>();
    game->mission = static_cast<uint32_t>(c.game_mission.buffer);

    struct Lookup {
        const Case& sample;
        const Call* calls{};
        uint32_t count{};
    } lookup{c, calls};

    k::ProfileHooks hooks{&lookup, [](void* ctx, oa_ref32 mission, int32_t slot) {
                              auto& trace = *static_cast<Lookup*>(ctx);
                              const auto& test = trace.sample;
                              OA_CHECK(trace.count == 0 && test.call_count == 2);
                              if (!test.call_count)
                                  return static_cast<const char*>(nullptr);
                              const auto& read = trace.calls[test.first_call];
                              const auto& format = trace.calls[test.first_call + 1];
                              OA_CHECK(static_cast<uint32_t>(read.arguments[0].buffer) == mission);
                              OA_CHECK(slot == read.arguments[1].offset);
                              OA_CHECK(format.arguments[2].buffer == read.result.buffer);
                              OA_CHECK(format.arguments[2].offset == read.result.offset);
                              OA_CHECK(format.arguments[4].buffer == test.self.buffer);
                              ++trace.count;
                              return reinterpret_cast<const char*>(test.mission_path);
                          }};
    if constexpr (requires { c.result; })
        OA_CHECK(k::sim_read_ai_int(reader, c.text_content, *game, hooks) == c.result);
    else
        k::sim_report_ai_parse_error(
            reader, *game, reinterpret_cast<const char*>(c.text_content), hooks
        );
    OA_CHECK(lookup.count * 2 == c.call_count);
    OA_CHECK(std::memcmp(&reader, &expected, sizeof reader) == 0);
}

void check_reader() {
    for (const auto& c : reader_init_cases) {
        k::AiReader reader{};
        auto bytes = std::as_writable_bytes(std::span(&reader, 1));
        std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
        const auto expected = changed(reader, c, reader_init_changes, reader_init_reader);
        k::sim_init_ai_reader(reader, c.base, c.length);
        OA_CHECK(std::memcmp(&reader, &expected, sizeof reader) == 0);
    }
    for (const auto& c : read_token_cases)
        check_token(
            c,
            read_token_changes,
            std::span(c.text_content).subspan(static_cast<size_t>(c.reader_start.offset))
        );
    std::array<uint8_t, 130> word{};
    word.fill('a');
    for (const auto& c : word_bound_cases)
        check_token(c, word_bound_changes, word);
    for (const auto& c : read_int_cases)
        check_integer_or_error(c, read_int_changes, read_int_calls);
    for (const auto& c : profile_error_cases)
        check_integer_or_error(c, profile_error_changes, profile_error_calls);
}

// Reference cases, generated: set pryvkgrqss, 16 cases. Do not edit by hand.
enum SeatAllowsBuffer : int8_t { seat_allows_game, seat_allows_picture, seat_allows_limits };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatAllowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatAllowsCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t count{};
    int32_t game_definitions{};
    uint8_t game_live{};
    SeatAllowsRef picture_limits{};
    int32_t limits_values[4]{};
    SeatAllowsRef world{};
    SeatAllowsRef seat_one{};
    int32_t result{};
};

inline constexpr SeatAllowsCase seat_allows_cases[] = {
    {1u,
     0u,
     -1,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     1u,
     2147483647,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {1u,
     2u,
     -1,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {1u,
     2u,
     0,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     3u,
     4,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {1u,
     3u,
     5,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     3u,
     6,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     4u,
     0,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     305397763u,
     4,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {1u,
     4294901763u,
     5,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {1u,
     0u,
     0,
     4,
     0u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {1u,
     2u,
     20,
     4,
     0u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {10u,
     0u,
     9,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {255u,
     3u,
     7,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
    {257u,
     3u,
     5,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     0},
    {257u,
     3u,
     0,
     4,
     1u,
     {seat_allows_limits, 0},
     {-1, -1, 0, 5},
     {seat_allows_game, 0},
     {seat_allows_picture, 0},
     1},
};
// End of reference cases pryvkgrqss.

// Reference cases, generated: set sswqyvzrqq, 10 cases. Do not edit by hand.
enum BelowLimitBuffer : int8_t { below_limit_game, below_limit_picture, below_limit_limits };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BelowLimitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BelowLimitCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t count{};
    int32_t game_definitions{};
    uint8_t game_live{};
    BelowLimitRef picture_limits{};
    int32_t limits_values[4]{};
    BelowLimitRef world{};
    BelowLimitRef seat_one{};
    int32_t result{};
};

inline constexpr BelowLimitCase below_limit_cases[] = {
    {1u,
     0u,
     -1,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
    {1u,
     1u,
     2147483647,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     1},
    {1u,
     2u,
     -1,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     1},
    {1u,
     2u,
     0,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
    {1u,
     3u,
     4,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     1},
    {1u,
     3u,
     5,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
    {1u,
     3u,
     6,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
    {1u,
     4u,
     0,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
    {1u,
     305397763u,
     4,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     1},
    {1u,
     4294901763u,
     5,
     4,
     1u,
     {below_limit_limits, 0},
     {-1, -1, 0, 5},
     {below_limit_game, 0},
     {below_limit_picture, 0},
     0},
};
// End of reference cases sswqyvzrqq.

// Reference cases, generated: set gsqzrphwsj, 7 cases. Do not edit by hand.
enum LiveCountBuffer : int8_t { live_count_game, live_count_picture, live_count_limits };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LiveCountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LiveCountCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t game_definitions{};
    uint8_t game_live{};
    LiveCountRef picture_limits{};
    int16_t limits_values[4]{};
    LiveCountRef world{};
    LiveCountRef seat_one{};
    int32_t result{};
};

inline constexpr LiveCountCase live_count_cases[] = {
    {1u,
     0u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     0},
    {1u,
     1u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     32767},
    {1u,
     2u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     -32768},
    {1u,
     3u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     -1},
    {1u,
     4u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     0},
    {1u,
     65538u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     -32768},
    {1u,
     4294901763u,
     4,
     1u,
     {live_count_limits, 0},
     {9, 32767, (-32767 - 1), -1},
     {live_count_game, 0},
     {live_count_picture, 0},
     -1},
};
// End of reference cases gsqzrphwsj.

void check_definitions() {
    KingdomsPlayer player{};
    map::SeatSearch seat{};
    k::Knowledge data{seat, player};
    auto game = std::make_unique<KingdomsGame>();
    uint16_t finished[4]{};
    uint32_t limits[4]{};
    data.finished = finished;
    data.limits = limits;
    const k::Knowledge* seats[] = {nullptr, &data};
    const auto prepare = [&](const auto& row) {
        game->unit_def_count = row.game_definitions;
        game->players[1].units_live = row.game_live;
        std::memcpy(limits, row.limits_values, sizeof limits);
    };
    uint16_t live[4]{};
    data.live = live;
    for (const auto& row : live_count_cases) {
        game->unit_def_count = row.game_definitions;
        std::memcpy(live, row.limits_values, sizeof live);
        OA_CHECK(k::sim_live_type_count(*game, *seats[row.seat], row.type) == row.result);
    }
    for (const auto& row : below_limit_cases) {
        prepare(row);
        const bool below = k::sim_below_type_limit(*game, *seats[row.seat], row.type, row.count);
        OA_CHECK(static_cast<int32_t>(below) == row.result);
    }
    for (const auto& row : seat_allows_cases) {
        prepare(row);
        OA_CHECK(
            k::sim_seat_allows_type(*game, seats, row.seat, row.type, row.count) == row.result
        );
    }
    for (const auto& c : def_count_cases) {
        game->unit_def_count = c.game_size;
        seat.seat = static_cast<uint8_t>(c.seat);
        std::memcpy(finished, c.values_rows, sizeof finished);
        OA_CHECK(k::sim_def_side_count(*game, data, c.index) == c.result);
    }
    for (const auto& c : def_limit_cases) {
        game->unit_def_count = c.game_size;
        seat.seat = static_cast<uint8_t>(c.seat);
        std::memcpy(limits, c.values_rows, sizeof limits);
        OA_CHECK(k::sim_def_side_limit(*game, data, c.index) == c.result);
    }
}

void check_counts(const RecountCase& c) {
    auto live = std::to_array(c.live_rows);
    auto done = std::to_array(c.done_rows);
    map::SeatSearch seat{};
    seat.pending = static_cast<int32_t>(c.side_total);
    const auto expected = changed(seat, c, recount_changes, recount_side);
    const auto expected_live = changed(live, c, recount_changes, recount_live);
    const auto expected_done = changed(done, c, recount_changes, recount_done);
    KingdomsUnit units[6]{};
    const auto set = [&](size_t i, uint16_t type, uint32_t flags, uint32_t left) {
        units[i].type_index = type;
        units[i].flags = flags;
        units[i].build_remaining = std::bit_cast<float>(left);
    };
    set(0, c.units_type0, c.units_flags0, c.units_left0);
    set(1, c.units_type1, c.units_flags1, c.units_left1);
    set(2, c.units_type2, c.units_flags2, c.units_left2);
    set(3, c.units_type3, c.units_flags3, c.units_left3);
    set(4, c.units_type4, c.units_flags4, c.units_left4);
    set(5, c.units_type5, c.units_flags5, c.units_left5);
    KingdomsPlayer player{};
    orders::SeatPicture picture{};
    k::Knowledge data{seat, player};
    data.owned = {units, units + static_cast<size_t>(c.player_last.offset) / sizeof *units};
    OA_CHECK(c.side_live_end.buffer == recount_live && c.side_done_end.buffer == recount_done);
    if (c.side_live_end.buffer != recount_live || c.side_done_end.buffer != recount_done)
        return;
    data.live =
        std::span(live).first(static_cast<size_t>(c.side_live_end.offset) / sizeof(uint16_t));
    data.finished =
        std::span(done).first(static_cast<size_t>(c.side_done_end.offset) / sizeof(uint16_t));
    data.picture = &picture;
    k::sim_count_live_by_def(data);
    OA_CHECK(live == expected_live && done == expected_done);
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
    OA_CHECK(picture.build_dword == expected.pending);
}

void check_picture(const PictureCase& c) {
    KingdomsPlayer player{}, other{};
    player.index = c.player_index;
    other.index = c.other_index;
    player.allied[player.index] = c.player_allied[0];
    player.allied[other.index] = c.player_allied[1];
    KingdomsUnitDef def{};
    def.trait_flags = c.defn_traits;
    def.build_list_b = c.defn_build;
    KingdomsUnit units[3]{};
    const auto set = [&](size_t i,
                         uint16_t type,
                         uint32_t flags,
                         uint32_t left,
                         uint8_t activity,
                         const int32_t* point,
                         PictureRef owner) {
        auto& unit = units[i];
        unit.type_index = type;
        unit.flags = flags;
        unit.build_remaining = std::bit_cast<float>(left);
        unit.activity = activity;
        unit.pos_x = point[0];
        unit.pos_y = point[1];
        unit.pos_z = point[2];
        unit.seat = static_cast<uint32_t>(owner.buffer);
    };
    set(0,
        c.units_type0,
        c.units_flags0,
        c.units_left0,
        c.units_active0,
        c.units_point0,
        c.units_seat0);
    set(1,
        c.units_type1,
        c.units_flags1,
        c.units_left1,
        c.units_active1,
        c.units_point1,
        c.units_seat1);
    set(2,
        c.units_type2,
        c.units_flags2,
        c.units_left2,
        c.units_active2,
        c.units_point2,
        c.units_seat2);
    map::SeatSearch seat{};
    seat.after_narrow = static_cast<int32_t>(c.side_builders);
    seat.targeting_upgrade = static_cast<int32_t>(c.side_upgrade);
    std::memcpy(seat.bare_a, c.side_centre, sizeof seat.bare_a);
    orders::SeatPicture picture{};
    picture.second_list_flag = static_cast<int32_t>(c.side_upgrade);
    KingdomsUnit* refs[4][4]{};
    orders::NearbyUnitList* lists[] = {
        &picture.primary, &picture.third, &picture.second, &picture.yard
    };
    map::ListHead* heads[] = {&seat.opened, &seat.second, &seat.third, &seat.fourth};
    const PictureRef* ranges[] = {c.side_enemy, c.side_ally, c.side_marked, c.side_pad};
    for (int i = 0; i < 4; ++i) {
        heads[i]->count = static_cast<int32_t>(ranges[i][1].offset);
        *lists[i] = {refs[i], heads[i]->count / 4, 4};
    }
    auto expected = changed(seat, c, picture_changes, picture_side);

    struct Sight {
        KingdomsPlayer* viewer{};
        KingdomsPlayer* other{};
        KingdomsUnitDef* def{};
        KingdomsUnit* units{};
        uint32_t cursor{};
        uint32_t end{};
    } trace{&player, &other, &def, units, c.first_call, c.first_call + c.call_count};

    k::Knowledge data{seat, player};
    data.picture = &picture;
    data.pool_units = {units, units + static_cast<size_t>(c.game_last.offset) / sizeof *units};
    data.weights = c.weight_rows;
    data.sight.context = &trace;
    data.sight.owner = [](void* ctx, const KingdomsUnit& u) -> const KingdomsPlayer* {
        auto& t = *static_cast<Sight*>(ctx);
        return u.seat == picture_player ? t.viewer : t.other;
    };
    data.sight.definition = [](void* ctx, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return static_cast<Sight*>(ctx)->def;
    };
    data.sight.visible = [](void* ctx, const KingdomsPlayer& seat, const KingdomsUnit& u) {
        auto& t = *static_cast<Sight*>(ctx);
        OA_CHECK(t.cursor < t.end && &seat == t.viewer);
        if (t.cursor >= t.end)
            return 0;
        const auto& call = picture_calls[t.cursor++];
        OA_CHECK(call.arguments[0].buffer == picture_player);
        OA_CHECK(call.arguments[1].buffer == picture_units);
        OA_CHECK(
            static_cast<size_t>(call.arguments[1].offset) ==
            static_cast<size_t>(&u - t.units) * sizeof u
        );
        return static_cast<int32_t>(call.result.offset);
    };
    k::sim_bucket_live_units(data);
    OA_CHECK(trace.cursor == trace.end);
    for (int i = 0; i < 4; ++i) {
        // The four list ends are byte positions in the cases and counts in the match.
        OA_CHECK(lists[i]->count == heads[i]->count);
        heads[i]->count *= 4;
        // The case's unit span starts one page into its window. Check every stored reference.
        std::array<uint32_t, 4> initial{};
        initial.fill(4096);
        const auto items = changed(initial, c, picture_changes, ranges[i][0].buffer);
        for (int j = 0; j < 4; ++j) {
            if (refs[i][j])
                initial[j] += static_cast<uint32_t>((refs[i][j] - units) * sizeof *units);
        }
        OA_CHECK(initial == items);
    }
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
    OA_CHECK(picture.stored_dword == expected.after_narrow);
    OA_CHECK(picture.second_list_flag == expected.targeting_upgrade);
    OA_CHECK(std::memcmp(&picture.anchor, expected.bare_a, sizeof picture.anchor) == 0);
}

void check_clear(const ClearSquadsCase& c) {
    KingdomsUnit units[6]{};
    const uint32_t flags[] = {
        c.units_flags0,
        c.units_flags1,
        c.units_flags2,
        c.units_flags3,
        c.units_flags4,
        c.units_flags5
    };
    const int32_t squads[] = {
        c.units_squad0,
        c.units_squad1,
        c.units_squad2,
        c.units_squad3,
        c.units_squad4,
        c.units_squad5
    };
    for (size_t i = 0; i < 6; ++i) {
        units[i].flags = flags[i];
        units[i].squad_index = static_cast<uint32_t>(squads[i]);
    }

    struct Assign {
        KingdomsUnit* units{};
        uint32_t at{};
        uint32_t end{};
    } trace{units, c.first_call, c.first_call + c.call_count};

    orders::BuildQueueHooks hooks{};
    hooks.context = &trace;
    hooks.assign_squad = [](void* ctx, KingdomsUnit& u, int32_t index) {
        auto& t = *static_cast<Assign*>(ctx);
        OA_CHECK(t.at < t.end);
        if (t.at >= t.end)
            return;
        const auto& call = clear_squads_calls[t.at++];
        OA_CHECK(call.called == clear_squads_calls_assign);
        OA_CHECK(call.arguments[0].buffer == clear_squads_units);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset) ==
            static_cast<size_t>(&u - t.units) * sizeof u
        );
        OA_CHECK(static_cast<uint32_t>(index) == call.arguments[1].offset);
        u.squad_index = static_cast<uint32_t>(index);
    };
    k::sim_clear_flagged_squads(
        {units, units + static_cast<size_t>(c.player_last.offset) / sizeof *units}, hooks
    );
    OA_CHECK(trace.at == trace.end);
}

void check_pump(const PumpCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = c.game_tick;
    orders::BuildSquadTable roster{};
    roster.order_countdown = static_cast<uint32_t>(c.roster_pace);
    roster.squads[0] = 1;
    roster.squads[1] = 2;
    roster.squads[98] = 3;
    auto expected = changed(roster, c, pump_changes, pump_roster);
    KingdomsUnit flagged{};
    flagged.flags = 0x01001000;

    struct Trace {
        orders::BuildSquadTable* roster{};
        KingdomsUnit* member{};
        orders::BuildSquad squads[3]{};
        uint32_t at{};
        uint32_t end{};

        void opening() {
            if (at < end && pump_calls[at].called == pump_calls_opening) {
                OA_CHECK(roster->opening_done == 1);
                ++at;
            } else {
                OA_CHECK(roster->opening_done == 0);
            }
        }
    } trace{};

    trace.roster = &roster;
    trace.member = &flagged;
    trace.at = c.first_call;
    trace.end = c.first_call + c.call_count;
    trace.squads[0].wake_tick = c.squad_wake0;
    trace.squads[1].wake_tick = c.squad_wake1;
    trace.squads[2].wake_tick = c.squad_wake2;
    k::SeatHooks hooks{};
    hooks.context = &trace;
    hooks.orders.context = &trace;
    hooks.orders.sites.links.context = &trace;
    hooks.orders.sites.links.squad_at = [](void* ctx, oa_ref32 ref) {
        return &static_cast<Trace*>(ctx)->squads[ref - 1];
    };
    hooks.orders.assign_squad = [](void* ctx, KingdomsUnit& u, int32_t index) {
        auto& t = *static_cast<Trace*>(ctx);
        OA_CHECK(t.at < t.end && pump_calls[t.at].called == pump_calls_clear);
        OA_CHECK(index == -1 && t.roster->opening_done == 0);
        ++t.at;
        u.squad_index = static_cast<uint32_t>(index);
    };
    hooks.run_squad = [](void* ctx, orders::BuildSquad& squad) {
        auto& t = *static_cast<Trace*>(ctx);
        if (t.at < t.end && pump_calls[t.at].called == pump_calls_opening)
            t.opening();
        OA_CHECK(t.at < t.end);
        if (t.at >= t.end)
            return;
        const auto& call = pump_calls[t.at++];
        // A squad can claim a member again before the next due squad runs.
        t.member->squad_index = 1;
        OA_CHECK(call.called == pump_calls_run && call.arguments[0].buffer == pump_squad);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset) ==
            static_cast<size_t>(&squad - t.squads) * sizeof squad
        );
    };
    uint32_t seed = c.seed;
    k::sim_pump_ai_callbacks(roster, *game, {&flagged, &flagged}, seed, hooks);
    if (trace.at < trace.end)
        trace.opening();
    OA_CHECK(trace.at == trace.end);
    OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(
        roster.order_countdown == expected.order_countdown &&
        roster.after_countdown == expected.after_countdown
    );
}

void check_step(const StepSeatCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    auto& player = game->players[0];
    player.occupied = c.player_occupied;
    player.status = c.player_status;
    player.units_live = c.player_live;
    game->phase_timer.phase_marks = c.game_marks;
    game->phase_timer.sampling = 1;
    orders::BuildSquadTable roster{};
    roster.cursor = 1;
    roster.seat = 1;
    roster.order_countdown = 5;
    roster.squads[1] = 1;

    struct Step {
        KingdomsPlayer* player{};
        KingdomsPlayer enemy{};
        KingdomsUnit units[3]{};
        KingdomsUnitDef def{};
        KingdomsWeapon weapon{};
        orders::BuildSquad sleeping{};
        uint32_t allowed{};
        uint32_t probes{};
        uint32_t cycles{};
    } trace{};

    trace.player = &player;
    trace.sleeping.wake_tick = 1;
    trace.enemy.index = 1;
    trace.units[1].flags = 0x09080000;
    trace.units[1].weapons[0].flags = 4;
    trace.weapon.flags = 0x20000;
    trace.units[2].flags = 0x01000001;
    k::SeatHooks hooks{};
    hooks.enabled = c.options_enabled;
    hooks.clock.context = &trace;
    hooks.clock.read_cycles = [](void* ctx) -> uint64_t {
        return ++static_cast<Step*>(ctx)->cycles;
    };
    auto& orders = hooks.orders;
    orders.context = &trace;
    auto& links = orders.sites.links;
    links.context = &trace;
    links.seat_at = [](void* ctx, oa_ref32) { return static_cast<Step*>(ctx)->player; };
    links.squad_at = [](void* ctx, oa_ref32) {
        auto& t = *static_cast<Step*>(ctx);
        ++t.probes;
        return &t.sleeping;
    };
    links.unit_at = [](void* ctx, oa_ref32) { return static_cast<Step*>(ctx)->units; };
    orders.unit_definition = [](void* ctx, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return &static_cast<Step*>(ctx)->def;
    };
    orders.slot_weapon = [](void* ctx, const KingdomsUnit&, int32_t slot) -> const KingdomsWeapon* {
        return slot == 0 ? &static_cast<Step*>(ctx)->weapon : nullptr;
    };
    orders.current_target = [](void* ctx, KingdomsUnit&, int32_t slot) {
        auto& t = *static_cast<Step*>(ctx);
        OA_CHECK(slot == 0);
        ++t.allowed;
        return &t.units[2];
    };
    orders.unit_owner = [](void* ctx, const KingdomsUnit&) {
        return &static_cast<Step*>(ctx)->enemy;
    };
    orders.behavior_byte = [](void*, const KingdomsWeapon&, int32_t) -> uint8_t { return 0; };
    orders.bad_target = [](void*, const KingdomsUnitDef&, int32_t, uint16_t) { return false; };
    uint32_t seed = 1;
    k::sim_step_ai_seat(roster, *game, {trace.units, trace.units + 1}, seed, hooks);
    uint32_t cycles = 0, pumps = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = step_seat_calls[c.first_call + i];
        if (call.called == step_seat_calls_phase) {
            ++cycles;
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
            OA_CHECK(game->phase_timer.accum[call.arguments[1].offset].low == 1);
        } else if (call.called == step_seat_calls_pump) {
            ++pumps;
        } else {
            OA_CHECK(call.called == step_seat_calls_retarget);
            OA_CHECK(trace.allowed == call.arguments[1].offset);
        }
    }
    OA_CHECK(trace.cycles == cycles);
    OA_CHECK(trace.probes == pumps);
}

// The pump and retarget both run. Apply every changed byte before mapping the
// resulting cursor from the recorded pool into the match's reference range.
void check_step_live(const StepLiveCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    auto& player = game->players[0];
    player.occupied = c.player_occupied;
    player.status = c.player_status;
    player.units_live = c.player_live;
    game->phase_timer.phase_marks = c.game_marks;
    game->phase_timer.sampling = 1;

    constexpr oa_ref32 pool_base = 1;
    const auto unit_ref = [](StepLiveRef ref) {
        OA_CHECK(ref.buffer == step_live_units);
        return pool_base + static_cast<oa_ref32>(ref.offset);
    };
    player.units_begin = unit_ref(c.player_first);
    player.units_end = unit_ref(c.player_last);
    orders::BuildSquadTable roster{};
    roster.seat = static_cast<oa_ref32>(c.roster_player.buffer);
    roster.order_countdown = static_cast<uint32_t>(c.roster_pace);
    roster.cursor = c.roster_cursor_raw;
    auto expected = changed(roster, c, step_live_changes, step_live_roster);
    roster.cursor = unit_ref(c.roster_cursor);
    expected.cursor = roster.cursor + (expected.cursor - c.roster_cursor_raw);

    struct Step {
        KingdomsPlayer* player{};
        KingdomsUnit units[2]{};
        KingdomsUnitDef definition{};
        uint32_t cycles{};
    } trace{};

    trace.player = &player;
    trace.units[1].flags = c.units_flags;
    trace.units[1].def = static_cast<oa_ref32>(c.units_definition.buffer);
    trace.units[1].seat = static_cast<oa_ref32>(c.units_owner.buffer);
    k::SeatHooks hooks{};
    hooks.enabled = c.options_enabled;
    hooks.units_per_player = c.limits_quota;
    hooks.clock.context = &trace;
    hooks.clock.read_cycles = [](void* ctx) -> uint64_t {
        return ++static_cast<Step*>(ctx)->cycles;
    };
    hooks.orders.context = &trace;
    auto& links = hooks.orders.sites.links;
    links.context = &trace;
    links.seat_at = [](void* ctx, oa_ref32 ref) {
        OA_CHECK(ref == step_live_player);
        return static_cast<Step*>(ctx)->player;
    };
    links.unit_at = [](void* ctx, oa_ref32 ref) {
        auto& t = *static_cast<Step*>(ctx);
        OA_CHECK(ref == t.player->units_begin);
        return t.units;
    };
    hooks.orders.unit_definition = [](void* ctx,
                                      const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        OA_CHECK(unit.def == step_live_definition && unit.seat == step_live_player);
        return &static_cast<Step*>(ctx)->definition;
    };
    hooks.orders.slot_weapon = [](void*, const KingdomsUnit&, int32_t) -> const KingdomsWeapon* {
        return nullptr;
    };
    uint32_t seed = 1;
    k::sim_step_ai_seat(roster, *game, {trace.units, trace.units + 1}, seed, hooks);
    OA_CHECK(roster.order_countdown == expected.order_countdown);
    OA_CHECK(roster.cursor == expected.cursor);
    OA_CHECK(trace.cycles == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = step_live_calls[c.first_call + i];
        OA_CHECK(call.called == step_live_calls_phase);
        OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
        OA_CHECK(game->phase_timer.accum[call.arguments[1].offset].low == 1);
    }
}

void check_refresh(const RefreshCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = c.game_tick;
    map::SeatSearch seat{};
    seat.before_patrol = static_cast<int32_t>(c.side_previous);
    const auto expected = changed(seat, c, refresh_changes, refresh_side);
    seat.pending = 9;
    seat.after_narrow = 6;
    k::Knowledge data{seat, game->players[0]};
    orders::SeatPicture picture{};
    data.picture = &picture;
    KingdomsPlayerPool pool{};
    data.pool = &pool;

    struct Draw {
        map::SeatSearch* seat{};
        uint32_t reads{};
    } trace{&seat};

    data.priority.context = &trace;
    data.priority.produced = [](void* ctx, const KingdomsPlayerPool&) {
        auto& t = *static_cast<Draw*>(ctx);
        OA_CHECK(t.seat->pending == 9 && t.seat->after_narrow == 0);
        ++t.reads;
        return 0.0;
    };
    data.priority.requested = [](void*, const KingdomsPlayerPool&) { return 0.0; };
    uint32_t state = c.seed;
    k::sim_refresh_ai_counts(data, *game, state);
    OA_CHECK(state == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(seat.before_patrol == expected.before_patrol);
    int builders = 6;
    uint32_t reads = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = refresh_calls[c.first_call + i];
        OA_CHECK(call.arguments[0].buffer == refresh_side);
        if (call.called == refresh_calls_bucket)
            builders = 0;
        if (call.called == refresh_calls_priority)
            ++reads;
        if (call.called == refresh_calls_recount)
            OA_CHECK(seat.pending == 0);
    }
    OA_CHECK(seat.after_narrow == builders && reads == trace.reads);
}
} // namespace

void check_knowledge() {
    const auto names = k::not_implemented_routines();
    OA_CHECK(names.empty());
    for (auto name : names)
        std::printf("%.*s\n", static_cast<int>(name.size()), name.data());
    check_reader();
    check_definitions();
    for (const auto& c : recount_cases)
        check_counts(c);
    for (const auto& c : picture_cases)
        check_picture(c);
    for (const auto& c : clear_squads_cases)
        check_clear(c);
    for (const auto& c : pump_cases)
        check_pump(c);
    for (const auto& c : step_seat_cases)
        check_step(c);
    for (const auto& c : step_live_cases)
        check_step_live(c);
    for (const auto& c : refresh_cases)
        check_refresh(c);
    check_shared();
    check_commands();
    check_names();
#ifndef _WIN32
    check_full_picture();
#endif
}

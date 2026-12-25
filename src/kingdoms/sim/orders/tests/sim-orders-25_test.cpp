// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat order slots, flyer build and repair, and the two console commands.

#include "oa/kingdoms/sim/orders/seat_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace orders = oa::kingdoms::sim::orders;
namespace game_math = oa::base::game_math;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using orders::SeatEnv;
using orders::KingdomsOrder;
namespace movement = oa::kingdoms::sim::movement;
using movement::VtolGoal;
using oa::kingdoms::sim::map::CellPoint;

#ifndef _WIN32
void expect_abort(const char* text, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    std::string diagnostic;
    char chunk[160];
    ssize_t n;
    while ((n = read(pipe_fds[0], chunk, sizeof chunk)) > 0)
        diagnostic.append(chunk, static_cast<std::size_t>(n));
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(n == 0);
    OA_CHECK(diagnostic == text);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_missing() {
    KingdomsUnit unit{};
    SeatEnv env{};
    orders::sim_scale_build_progress(unit, 1, env);
}

#endif

// clang-format off
// Reference cases, generated: set jywtmjhwxs, 13 cases. Do not edit by hand.
enum TurnBuffer : int8_t { turn_unit, turn_order, turn_definition, turn_motion, turn_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TurnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TurnCase {
    const char* name{};
    TurnRef p_unit{};
    TurnRef p_order{};
    uint32_t reason{};
    TurnRef unit_motion{};
    uint16_t unit_heading{};
    TurnRef unit_definition{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake_tick{};
    int32_t order_count{};
    uint16_t definition_rate{};
    int32_t definition_road{};
    int32_t definition_water{};
    uint16_t motion_flags{};
    uint32_t game_tick{};
    TurnRef match{};
    int32_t result{};
    /// Index into turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TurnCase turn_cases[] = {
    {"no motion", {turn_unit, 0}, {turn_order, 0}, 0u, {-1, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 0, 0, 0u, 1000u, {turn_game, 0}, 7, 0, 0, 0, 0},
    {"zero rate", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 0u, 0, 0, 0u, 1000u, {turn_game, 0}, 7, 0, 0, 0, 0},
    {"neither", {turn_unit, 0}, {turn_order, 0}, 1u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 1u, 0, 0, 0u, 1000u, {turn_game, 0}, 2, 0, 6, 0, 1},
    {"both use road", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 1, 2, 6144u, 1000u, {turn_game, 0}, 7, 6, 0, 1, 0},
    {"road step one", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 2, 0, 2048u, 1000u, {turn_game, 0}, 2, 6, 6, 1, 1},
    {"water below one", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 1u, 0, 65535, 4096u, 1000u, {turn_game, 0}, 7, 12, 0, 2, 0},
    {"water step negative", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 0, -2, 4096u, 1000u, {turn_game, 0}, 2, 12, 6, 2, 1},
    {"zero low word", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 131072, 0, 2048u, 1000u, {turn_game, 0}, 7, 18, 0, 3, 0},
    {"stop", {turn_unit, 0}, {turn_order, 0}, 2u, {turn_motion, 0}, 0u, {turn_definition, 0}, 1u, 2882343476u, 99u, 305401583, 32768u, 0, 0, 0u, 1000u, {turn_game, 0}, 5, 18, 0, 3, 1},
    {"already turning", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 1u, 2882343476u, 99u, 305401583, 32768u, 0, 0, 0u, 1000u, {turn_game, 0}, 7, 18, 0, 4, 0},
    {"equal headings", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 3823u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 0, 0, 0u, 1000u, {turn_game, 0}, 5, 18, 0, 4, 1},
    {"last tick", {turn_unit, 0}, {turn_order, 0}, 0u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 1u, 0, 0, 0u, 4294967295u, {turn_game, 0}, 2, 18, 5, 5, 1},
    {"other flag", {turn_unit, 0}, {turn_order, 0}, 4u, {turn_motion, 0}, 0u, {turn_definition, 0}, 0u, 2882343476u, 99u, 305401583, 32768u, 0, 0, 1u, 1000u, {turn_game, 0}, 2, 23, 6, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TurnChange turn_changes[] = {
    {turn_order, 6, 0x03},
    {turn_order, 7, 0x00},
    {turn_order, 8, 0x00},
    {turn_order, 9, 0x00},
    {turn_order, 10, 0xe9},
    {turn_order, 11, 0x03},
    {turn_order, 6, 0x03},
    {turn_order, 7, 0x00},
    {turn_order, 8, 0x00},
    {turn_order, 9, 0x00},
    {turn_order, 10, 0xe9},
    {turn_order, 11, 0x03},
    {turn_order, 6, 0x03},
    {turn_order, 7, 0x00},
    {turn_order, 8, 0x00},
    {turn_order, 9, 0x00},
    {turn_order, 10, 0xe9},
    {turn_order, 11, 0x03},
    {turn_order, 6, 0x03},
    {turn_order, 7, 0x00},
    {turn_order, 8, 0x00},
    {turn_order, 9, 0x00},
    {turn_order, 10, 0x00},
    {turn_order, 6, 0x03},
    {turn_order, 7, 0x00},
    {turn_order, 8, 0x00},
    {turn_order, 9, 0x00},
    {turn_order, 10, 0xe9},
    {turn_order, 11, 0x03},
};
enum TurnCalled : uint8_t { turn_calls_clear, turn_calls_set };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TurnCall {
    TurnCalled called{};
    uint8_t argument_count{};
    TurnRef arguments[2]{};
    TurnRef result{};
};
inline constexpr TurnCall turn_calls[] = {
    {turn_calls_set, 2, {{turn_motion, 0}, {-1, 939527919}}, {-1, 0}},
    {turn_calls_set, 2, {{turn_motion, 0}, {-1, 3823}}, {-1, 0}},
    {turn_calls_set, 2, {{turn_motion, 0}, {-1, 4294905583}}, {-1, 0}},
    {turn_calls_clear, 1, {{turn_motion, 0}}, {-1, 0}},
    {turn_calls_clear, 1, {{turn_motion, 0}}, {-1, 0}},
    {turn_calls_set, 2, {{turn_motion, 0}, {-1, 939527919}}, {-1, 0}},
    {turn_calls_set, 2, {{turn_motion, 0}, {-1, 939527919}}, {-1, 0}},
};
// End of reference cases jywtmjhwxs.
// clang-format on

// clang-format off
// Reference cases, generated: set yhvnjqjsqn, 4 cases. Do not edit by hand.
enum CommandBuffer : int8_t { command_console, command_text, command_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CommandRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CommandCase {
    const char* name{};
    CommandRef p_console{};
    int32_t console_count{};
    uint8_t text_script{};
    int32_t text_first{};
    int32_t text_second{};
    uint32_t game_keys{};
    CommandRef match{};
    /// Index into command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CommandCase command_cases[] = {
    {"no script", {command_console, 0}, 0, 0u, 0, 0, 0u, {command_game, 0}, 0, 2},
    {"issue", {command_console, 0}, 0, 120u, 40, 50, 0u, {command_game, 0}, 2, 5},
    {"shift", {command_console, 0}, 0, 211u, -10, 511, 8u, {command_game, 0}, 7, 5},
    {"one", {command_console, 0}, 0, 1u, 90, 30, 0u, {command_game, 0}, 12, 5},
};
enum CommandCalled : uint8_t { command_calls_text, command_calls_lookup, command_calls_number, command_calls_issue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CommandCall {
    CommandCalled called{};
    uint8_t argument_count{};
    CommandRef arguments[7]{};
    CommandRef result{};
};
inline constexpr CommandCall command_calls[] = {
    {command_calls_text, 3, {{command_console, 0}, {-1, 1}, {-3, 0}}, {command_text, 0}},
    {command_calls_lookup, 2, {{-2, 0}, {command_text, 0}}, {-1, 3141628}},
    {command_calls_text, 3, {{command_console, 0}, {-1, 1}, {-3, 0}}, {command_text, 0}},
    {command_calls_lookup, 2, {{-2, 0}, {command_text, 0}}, {-1, 3141628}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 1}, {-1, 0}}, {-1, 40}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 2}, {-1, 0}}, {-1, 50}},
    {command_calls_issue, 7, {{command_game, 95712}, {-1, 0}, {command_console, 120}, {-1, 0}, {-1, 40}, {-1, 50}, {-1, 0}}, {-1, 0}},
    {command_calls_text, 3, {{command_console, 0}, {-1, 1}, {-3, 0}}, {command_text, 0}},
    {command_calls_lookup, 2, {{-2, 0}, {command_text, 0}}, {-1, 3141628}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967286}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 2}, {-1, 0}}, {-1, 511}},
    {command_calls_issue, 7, {{command_game, 95712}, {-1, 0}, {command_console, 211}, {-1, 0}, {-1, 4294967286}, {-1, 511}, {-1, 0}}, {-1, 0}},
    {command_calls_text, 3, {{command_console, 0}, {-1, 1}, {-3, 0}}, {command_text, 0}},
    {command_calls_lookup, 2, {{-2, 0}, {command_text, 0}}, {-1, 3141628}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 1}, {-1, 0}}, {-1, 90}},
    {command_calls_number, 3, {{command_console, 0}, {-1, 2}, {-1, 0}}, {-1, 30}},
    {command_calls_issue, 7, {{command_game, 95712}, {-1, 0}, {command_console, 1}, {-1, 0}, {-1, 90}, {-1, 30}, {-1, 0}}, {-1, 0}},
};
// End of reference cases yhvnjqjsqn.
// clang-format on

// clang-format off
// Reference cases, generated: set zkwmmsmkqk, 5 cases. Do not edit by hand.
enum TokenBuffer : int8_t { token_console, token_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TokenRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TokenCase {
    TokenRef p_console{};
    int32_t console_count{};
    /// Index into token_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TokenCase token_cases[] = {
    {{token_console, 0}, -1, 0, 1},
    {{token_console, 0}, 0, 1, 1},
    {{token_console, 0}, 1, 2, 1},
    {{token_console, 0}, 2, 3, 2},
    {{token_console, 0}, 3, 5, 2},
};
enum TokenCalled : uint8_t { token_calls_text, token_calls_store };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TokenCall {
    TokenCalled called{};
    uint8_t argument_count{};
    TokenRef arguments[3]{};
    TokenRef result{};
};
inline constexpr TokenCall token_calls[] = {
    {token_calls_store, 1, {{-1, 0}}, {-1, 0}},
    {token_calls_store, 1, {{-1, 0}}, {-1, 0}},
    {token_calls_store, 1, {{-1, 0}}, {-1, 0}},
    {token_calls_text, 3, {{token_console, 0}, {-1, 1}, {-3, 0}}, {token_text, 0}},
    {token_calls_store, 1, {{token_text, 0}}, {-1, 0}},
    {token_calls_text, 3, {{token_console, 0}, {-1, 1}, {-3, 0}}, {token_text, 0}},
    {token_calls_store, 1, {{token_text, 0}}, {-1, 0}},
};
// End of reference cases zkwmmsmkqk.
// clang-format on

// clang-format off
// Reference cases, generated: set nsttgxmhtp, 4 cases. Do not edit by hand.
enum ModeBuffer : int8_t { mode_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ModeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ModeCase {
    uint8_t value{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    ModeRef match{};
    /// Index into mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ModeCase mode_cases[] = {
    {60u, 0u, 4294967295u, {mode_game, 0}, 0, 3},
    {0u, 255u, 0u, {mode_game, 0}, 3, 1},
    {128u, 128u, 8u, {mode_game, 0}, 4, 1},
    {1u, 2u, 1024u, {mode_game, 0}, 5, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ModeChange mode_changes[] = {
    {mode_game, 95788, 0x3c},
    {mode_game, 95795, 0xf7},
    {mode_game, 95796, 0xfb},
    {mode_game, 95788, 0x00},
    {mode_game, 95795, 0x00},
    {mode_game, 95788, 0x01},
    {mode_game, 95796, 0x00},
};
// End of reference cases nsttgxmhtp.
// clang-format on

// clang-format off
// Reference cases, generated: set prpqzshkky, 9 cases. Do not edit by hand.
enum ScaleBuffer : int8_t { scale_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScaleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScaleCase {
    ScaleRef p_unit{};
    int32_t amount{};
    /// Index into scale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ScaleCase scale_cases[] = {
    {{scale_unit, 0}, 4, 0, 1},
    {{scale_unit, 0}, 0, 1, 1},
    {{scale_unit, 0}, 1, 2, 1},
    {{scale_unit, 0}, -1, 3, 1},
    {{scale_unit, 0}, 3, 4, 1},
    {{scale_unit, 0}, 16777217, 5, 1},
    {{scale_unit, 0}, 16777219, 6, 1},
    {{scale_unit, 0}, 2147483647, 7, 1},
    {{scale_unit, 0}, (-2147483647 - 1), 8, 1},
};
enum ScaleCalled : uint8_t { scale_calls_advance };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScaleCall {
    ScaleCalled called{};
    uint8_t argument_count{};
    ScaleRef arguments[3]{};
    ScaleRef result{};
};
inline constexpr ScaleCall scale_calls[] = {
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3221225472}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 2147483648}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3204448256}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 1056964608}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3217031168}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3405774848}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3405774850}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 3464495104}}, {-1, 0}},
    {scale_calls_advance, 3, {{scale_unit, 0}, {scale_unit, 0}, {-1, 1317011456}}, {-1, 0}},
};
// End of reference cases prpqzshkky.
// clang-format on

/// Applies every changed byte to a copy, including bytes the routine clears.
template <class Record, class Case, class Change>
void apply_small_changes(Record& expected, const Case& c, const Change* changes, int8_t buffer) {
    auto* bytes = reinterpret_cast<unsigned char*>(&expected);
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        OA_CHECK(change.buffer == buffer && change.offset < sizeof expected);
        if (change.buffer == buffer && change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
}

/// Checks the complete order, including the wake tick on wrap.
void check_turn_cases() {
    for (const auto& c : turn_cases) {
        struct TurnState {
            KingdomsUnitDef definition{};
            movement::Motion record{};
            TurnCalled called{};
            uint32_t calls{};
            uint32_t motion{};
            uint16_t heading{};
        } input;

        input.record.flags = c.motion_flags;
        input.definition.turn_in_place_rate = c.definition_rate;
        input.definition.road_multiplier = c.definition_road;
        input.definition.water_multiplier = c.definition_water;
        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.definition_of = [](void* context, uint32_t ref) -> const KingdomsUnitDef* {
            OA_CHECK(ref == static_cast<uint32_t>(turn_definition));
            return &static_cast<TurnState*>(context)->definition;
        };
        env.hooks.motion_from = [](void* context, uint32_t ref) {
            OA_CHECK(ref == static_cast<uint32_t>(turn_motion));
            return &static_cast<TurnState*>(context)->record;
        };
        env.hooks.clear_heading = [](void* context, uint32_t motion) {
            auto& state = *static_cast<TurnState*>(context);
            ++state.calls;
            state.called = turn_calls_clear;
            state.motion = motion;
        };
        env.hooks.set_heading = [](void* context, uint32_t motion, uint16_t heading) {
            auto& state = *static_cast<TurnState*>(context);
            ++state.calls;
            state.called = turn_calls_set;
            state.motion = motion;
            state.heading = heading;
        };
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = c.game_tick;
        KingdomsUnit unit{};
        unit.motion = c.unit_motion.buffer < 0 ? 0u : static_cast<uint32_t>(c.unit_motion.buffer);
        unit.heading = c.unit_heading;
        unit.def = static_cast<uint32_t>(c.unit_definition.buffer);
        orders::KingdomsOrder order{};
        order.state = c.order_state;
        order.pieces = c.order_pieces;
        order.wake_tick = c.order_wake_tick;
        order.count = c.order_count;
        auto expected = order;
        apply_small_changes(expected, c, turn_changes, turn_order);
        const auto before = unit;
        OA_CHECK(orders::sim_order_turn(unit, order, c.reason, *game, env) == c.result);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
        OA_CHECK(order.pieces == expected.pieces && order.wake_tick == expected.wake_tick);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
        OA_CHECK(input.calls == c.call_count);
        if (c.call_count != 0) {
            const auto& call = turn_calls[c.first_call];
            OA_CHECK(input.called == call.called);
            OA_CHECK(input.motion == static_cast<uint32_t>(call.arguments[0].buffer));
            if (call.called == turn_calls_set)
                OA_CHECK(input.heading == static_cast<uint16_t>(call.arguments[1].offset));
        }
    }
}

/// Checks both references and the exact float the worker receives.
void check_scale_cases() {
    for (const auto& c : scale_cases) {
        struct Progress {
            KingdomsUnit unit{};
            uint32_t calls{};
            uint32_t bits{};
        } input;

        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.advance_build = [](void* context,
                                     KingdomsUnit& worker,
                                     KingdomsUnit& subject,
                                     float amount) -> int32_t {
            auto& state = *static_cast<Progress*>(context);
            ++state.calls;
            OA_CHECK(&worker == &state.unit && &subject == &state.unit);
            state.bits = std::bit_cast<uint32_t>(amount);
            return 0;
        };
        const auto before = input.unit;
        orders::sim_scale_build_progress(input.unit, c.amount, env);
        OA_CHECK(std::memcmp(&input.unit, &before, sizeof before) == 0);
        OA_CHECK(input.calls == c.call_count);
        const auto& call = scale_calls[c.first_call];
        OA_CHECK(call.arguments[0].buffer == c.p_unit.buffer);
        OA_CHECK(call.arguments[1].buffer == c.p_unit.buffer);
        OA_CHECK(input.bits == static_cast<uint32_t>(call.arguments[2].offset));
    }
}

/// Checks the console object, token number, default and stored category in sequence.
void check_token_cases() {
    for (const auto& c : token_cases) {
        struct Category {
            const TokenCase& row;
            const char text[5]{"horn"};
            uint32_t calls{};

            const TokenCall& next() {
                OA_CHECK(calls < row.call_count);
                const auto& call =
                    token_calls[row.first_call + (calls < row.call_count ? calls : 0)];
                ++calls;
                return call;
            }
        } input{c};

        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.token_count = [](void* context, void* console) {
            OA_CHECK(console == context);
            return static_cast<Category*>(context)->row.console_count;
        };
        env.hooks.token_text = [](
                                   void* context, void* console, int32_t index, const char* fallback
                               ) {
            auto& state = *static_cast<Category*>(context);
            const auto& call = state.next();
            OA_CHECK(call.called == token_calls_text);
            OA_CHECK(console == context && call.arguments[0].buffer == token_console);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].buffer == -3 && fallback != nullptr && *fallback == '\0');
            return state.text;
        };
        env.hooks.store_category = [](void* context, const char* text) {
            auto& state = *static_cast<Category*>(context);
            const auto& call = state.next();
            OA_CHECK(call.called == token_calls_store);
            OA_CHECK(text == (call.arguments[0].buffer == token_text ? state.text : nullptr));
        };
        orders::sim_command_order_token(&input, env);
        OA_CHECK(input.calls == c.call_count);
    }
}

/// Uses a selected unit so the issue is visible as a real order in its queue.
void check_command_cases() {
    for (const auto& c : command_cases) {
        struct Console {
            const CommandCase& row;
            const char text[3]{"go"};
            uint32_t calls{};
            uint32_t drops{};
            orders::ScriptKind scripts[256]{};
            std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
            const CommandCall* issued{};

            const CommandCall& next(CommandCalled kind) {
                OA_CHECK(calls < row.call_count);
                const auto& call =
                    command_calls[row.first_call + (calls < row.call_count ? calls : 0)];
                ++calls;
                OA_CHECK(call.called == kind);
                return call;
            }
        } input{c};

        uint32_t random_state = 1;
        SeatEnv env{};
        env.random_state = &random_state;
        env.hooks.context = &input;
        env.hooks.token_text = [](
                                   void* context, void* console, int32_t index, const char* fallback
                               ) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_text);
            OA_CHECK(console == context && call.arguments[0].buffer == command_console);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].buffer == -3 && fallback != nullptr && *fallback == '\0');
            return state.text;
        };
        env.hooks.script_id = [](void* context, const char* text) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_lookup);
            OA_CHECK(call.arguments[1].buffer == command_text && text == state.text);
            return state.row.text_script;
        };
        env.hooks.token_int = [](void* context, void* console, int32_t index, int32_t fallback) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_number);
            OA_CHECK(console == context && call.arguments[0].buffer == command_console);
            OA_CHECK(index == call.arguments[1].offset && fallback == call.arguments[2].offset);
            const int32_t value = index == 1 ? state.row.text_first : state.row.text_second;
            OA_CHECK(value == static_cast<int32_t>(call.result.offset));
            return value;
        };
        auto& game = *input.game;
        game.mouse_keys = c.game_keys;
        game.unit_array_begin = 1;
        game.unit_array_end = 1;
        auto& player = game.players[0];
        player.units_begin = 1;
        player.units_end = 1;
        player.occupied = 1;
        player.status = 2;
        KingdomsUnit unit{};
        unit.flags = 0x01000010u;
        unit.seat = 1;
        orders::KingdomsOrder slots[2]{};
        uint8_t used[2]{};
        orders::OrderStore store{slots, used, 2, 0};
        auto& queue = env.queue;
        queue.game = &game;
        queue.units = &unit;
        queue.unit_count = 1;
        queue.orders = &store;
        queue.hooks.context = &input;
        queue.hooks.player_from_ref = [](void* context, uint32_t seat) {
            OA_CHECK(seat == 1);
            return &static_cast<Console*>(context)->game->players[0];
        };
        queue.hooks.script_at = [](void* context, uint8_t kind) -> const orders::ScriptKind* {
            return &static_cast<Console*>(context)->scripts[kind];
        };
        queue.hooks.kind_for_name = [](void*, const char*) -> uint8_t { return 0; };
        queue.hooks.drop_marked_orders = [](void* context, KingdomsUnit&, int32_t flag) {
            OA_CHECK(flag == 0);
            ++static_cast<Console*>(context)->drops;
        };
        uint32_t chance = 1;
        orders::CommandIssue issue{};
        issue.crt_seed = &chance;
        issue.tables.units = &unit;
        issue.tables.unit_count = 1;
        issue.tables.scripts = input.scripts;
        issue.hooks.envs.queue = &queue;
        issue.hooks.context = &input;
        // A hover check identifies the script and both zero command gates.
        input.scripts[c.text_script].marks = 0x200;
        issue.hooks.hover_unit = [](void* context, KingdomsGame& match) -> KingdomsUnit* {
            auto& state = *static_cast<Console*>(context);
            OA_CHECK(&match == state.game.get());
            state.issued = &state.next(command_calls_issue);
            return nullptr;
        };
        const auto before = std::make_unique<KingdomsGame>(game);
        orders::sim_command_order_at(&input, game, env, issue);
        OA_CHECK(std::memcmp(&game, before.get(), sizeof game) == 0);
        OA_CHECK(input.calls == c.call_count);
        OA_CHECK((chance != 1) == (input.issued != nullptr));
        if (input.issued == nullptr) {
            OA_CHECK(unit.node_list == 0 && used[1] == 0);
            continue;
        }
        const auto& args = input.issued->arguments;
        OA_CHECK(
            args[0].buffer == command_game &&
            args[0].offset == static_cast<int64_t>(offsetof(KingdomsGame, mouse_x))
        );
        OA_CHECK(args[1].offset == 0 && args[3].offset == 0 && args[6].offset == 0);
        OA_CHECK(unit.node_list == 1 && used[1] == 1);
        OA_CHECK(args[2].buffer == command_console && slots[1].kind == args[2].offset);
        OA_CHECK(slots[1].count == static_cast<int32_t>(args[4].offset));
        OA_CHECK(slots[1].extra == static_cast<int32_t>(args[5].offset));
        OA_CHECK(slots[1].pos_x == 0 && slots[1].pos_y == 0 && slots[1].pos_z == 0);
        OA_CHECK(input.drops == (c.game_keys == 0 ? 1u : 0u));
    }
}

/// Checks the complete match after the two successive command flag clears.
void check_small_cases() {
    for (const auto& c : mode_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->order_mode = c.game_mode;
        game->command_flags = c.game_flags;
        auto expected = std::make_unique<KingdomsGame>(*game);
        apply_small_changes(*expected, c, mode_changes, mode_game);
        orders::sim_set_order_mode(*game, c.value);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
    check_turn_cases();
    check_scale_cases();
    check_token_cases();
    check_command_cases();
}

// Reference cases, generated: set wmvgrwvwnw, 3 cases. Do not edit by hand.
enum SeatStartBuffer : int8_t { seat_start_player, seat_start_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatStartCase {
    const char* name{};
    SeatStartRef table_ref{};
    uint32_t player_ref{};
    uint32_t player_occupied{};
    uint32_t player_units_end{};
    uint32_t player_squads{};
    uint8_t player_status{};
    uint8_t player_index{};
    SeatStartRef result{};
    /// Index into seat_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeatStartCase seat_start_cases[] = {
    {"occupied computer seat, wrapping state offsets",
     {seat_start_table, 0},
     939528192u,
     1u,
     324506182u,
     4294967280u,
     2u,
     4u,
     {seat_start_table, 0},
     0,
     423,
     0,
     196},
    {"empty",
     {seat_start_table, 0},
     939528192u,
     0u,
     324506182u,
     4294967280u,
     2u,
     4u,
     {seat_start_table, 0},
     423,
     1,
     196,
     196},
    {"other status",
     {seat_start_table, 0},
     939528192u,
     1u,
     324506182u,
     4294967280u,
     1u,
     4u,
     {seat_start_table, 0},
     424,
     1,
     392,
     196},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatStartChange seat_start_changes[] = {
    {seat_start_table, 0, 0x00},   {seat_start_table, 1, 0x10},   {seat_start_table, 2, 0x00},
    {seat_start_table, 3, 0x38},   {seat_start_table, 4, 0x04},   {seat_start_table, 5, 0x1e},
    {seat_start_table, 6, 0x00},   {seat_start_table, 7, 0x00},   {seat_start_table, 8, 0x00},
    {seat_start_table, 9, 0x00},   {seat_start_table, 10, 0x00},  {seat_start_table, 11, 0x00},
    {seat_start_table, 12, 0x00},  {seat_start_table, 13, 0x00},  {seat_start_table, 14, 0x00},
    {seat_start_table, 15, 0x00},  {seat_start_table, 16, 0x00},  {seat_start_table, 17, 0x00},
    {seat_start_table, 18, 0x00},  {seat_start_table, 19, 0x00},  {seat_start_table, 20, 0x00},
    {seat_start_table, 21, 0x01},  {seat_start_table, 22, 0x00},  {seat_start_table, 23, 0x00},
    {seat_start_table, 24, 0x00},  {seat_start_table, 25, 0x02},  {seat_start_table, 26, 0x00},
    {seat_start_table, 27, 0x00},  {seat_start_table, 28, 0x00},  {seat_start_table, 29, 0x03},
    {seat_start_table, 30, 0x00},  {seat_start_table, 31, 0x00},  {seat_start_table, 32, 0x00},
    {seat_start_table, 33, 0x04},  {seat_start_table, 34, 0x00},  {seat_start_table, 35, 0x00},
    {seat_start_table, 36, 0x00},  {seat_start_table, 37, 0x05},  {seat_start_table, 38, 0x00},
    {seat_start_table, 39, 0x00},  {seat_start_table, 40, 0x00},  {seat_start_table, 41, 0x06},
    {seat_start_table, 42, 0x00},  {seat_start_table, 43, 0x00},  {seat_start_table, 44, 0x00},
    {seat_start_table, 45, 0x07},  {seat_start_table, 46, 0x00},  {seat_start_table, 47, 0x00},
    {seat_start_table, 48, 0x00},  {seat_start_table, 49, 0x08},  {seat_start_table, 50, 0x00},
    {seat_start_table, 51, 0x00},  {seat_start_table, 52, 0x00},  {seat_start_table, 53, 0x09},
    {seat_start_table, 54, 0x00},  {seat_start_table, 55, 0x00},  {seat_start_table, 56, 0x00},
    {seat_start_table, 57, 0x0a},  {seat_start_table, 58, 0x00},  {seat_start_table, 59, 0x00},
    {seat_start_table, 60, 0x00},  {seat_start_table, 61, 0x0b},  {seat_start_table, 62, 0x00},
    {seat_start_table, 63, 0x00},  {seat_start_table, 64, 0x00},  {seat_start_table, 65, 0x0c},
    {seat_start_table, 66, 0x00},  {seat_start_table, 67, 0x00},  {seat_start_table, 68, 0x00},
    {seat_start_table, 69, 0x0d},  {seat_start_table, 70, 0x00},  {seat_start_table, 71, 0x00},
    {seat_start_table, 72, 0x00},  {seat_start_table, 73, 0x0e},  {seat_start_table, 74, 0x00},
    {seat_start_table, 75, 0x00},  {seat_start_table, 76, 0x00},  {seat_start_table, 77, 0x0f},
    {seat_start_table, 78, 0x00},  {seat_start_table, 79, 0x00},  {seat_start_table, 80, 0x00},
    {seat_start_table, 81, 0x10},  {seat_start_table, 82, 0x00},  {seat_start_table, 83, 0x00},
    {seat_start_table, 84, 0x00},  {seat_start_table, 85, 0x11},  {seat_start_table, 86, 0x00},
    {seat_start_table, 87, 0x00},  {seat_start_table, 88, 0x00},  {seat_start_table, 89, 0x12},
    {seat_start_table, 90, 0x00},  {seat_start_table, 91, 0x00},  {seat_start_table, 92, 0x00},
    {seat_start_table, 93, 0x13},  {seat_start_table, 94, 0x00},  {seat_start_table, 95, 0x00},
    {seat_start_table, 96, 0x00},  {seat_start_table, 97, 0x14},  {seat_start_table, 98, 0x00},
    {seat_start_table, 99, 0x00},  {seat_start_table, 100, 0x00}, {seat_start_table, 101, 0x15},
    {seat_start_table, 102, 0x00}, {seat_start_table, 103, 0x00}, {seat_start_table, 104, 0x00},
    {seat_start_table, 105, 0x16}, {seat_start_table, 106, 0x00}, {seat_start_table, 107, 0x00},
    {seat_start_table, 108, 0x00}, {seat_start_table, 109, 0x17}, {seat_start_table, 110, 0x00},
    {seat_start_table, 111, 0x00}, {seat_start_table, 112, 0x00}, {seat_start_table, 113, 0x18},
    {seat_start_table, 114, 0x00}, {seat_start_table, 115, 0x00}, {seat_start_table, 116, 0x00},
    {seat_start_table, 117, 0x19}, {seat_start_table, 118, 0x00}, {seat_start_table, 119, 0x00},
    {seat_start_table, 120, 0x00}, {seat_start_table, 121, 0x1a}, {seat_start_table, 122, 0x00},
    {seat_start_table, 123, 0x00}, {seat_start_table, 124, 0x00}, {seat_start_table, 125, 0x1b},
    {seat_start_table, 126, 0x00}, {seat_start_table, 127, 0x00}, {seat_start_table, 128, 0x00},
    {seat_start_table, 129, 0x1c}, {seat_start_table, 130, 0x00}, {seat_start_table, 131, 0x00},
    {seat_start_table, 132, 0x00}, {seat_start_table, 133, 0x1d}, {seat_start_table, 134, 0x00},
    {seat_start_table, 135, 0x00}, {seat_start_table, 136, 0x00}, {seat_start_table, 137, 0x1e},
    {seat_start_table, 138, 0x00}, {seat_start_table, 139, 0x00}, {seat_start_table, 140, 0x00},
    {seat_start_table, 141, 0x1f}, {seat_start_table, 142, 0x00}, {seat_start_table, 143, 0x00},
    {seat_start_table, 144, 0x00}, {seat_start_table, 145, 0x20}, {seat_start_table, 146, 0x00},
    {seat_start_table, 147, 0x00}, {seat_start_table, 148, 0x00}, {seat_start_table, 149, 0x21},
    {seat_start_table, 150, 0x00}, {seat_start_table, 151, 0x00}, {seat_start_table, 152, 0x00},
    {seat_start_table, 153, 0x22}, {seat_start_table, 154, 0x00}, {seat_start_table, 155, 0x00},
    {seat_start_table, 156, 0x00}, {seat_start_table, 157, 0x23}, {seat_start_table, 158, 0x00},
    {seat_start_table, 159, 0x00}, {seat_start_table, 160, 0x00}, {seat_start_table, 161, 0x24},
    {seat_start_table, 162, 0x00}, {seat_start_table, 163, 0x00}, {seat_start_table, 164, 0x00},
    {seat_start_table, 165, 0x25}, {seat_start_table, 166, 0x00}, {seat_start_table, 167, 0x00},
    {seat_start_table, 168, 0x00}, {seat_start_table, 169, 0x26}, {seat_start_table, 170, 0x00},
    {seat_start_table, 171, 0x00}, {seat_start_table, 172, 0x00}, {seat_start_table, 173, 0x27},
    {seat_start_table, 174, 0x00}, {seat_start_table, 175, 0x00}, {seat_start_table, 176, 0x00},
    {seat_start_table, 177, 0x28}, {seat_start_table, 178, 0x00}, {seat_start_table, 179, 0x00},
    {seat_start_table, 180, 0x00}, {seat_start_table, 181, 0x29}, {seat_start_table, 182, 0x00},
    {seat_start_table, 183, 0x00}, {seat_start_table, 184, 0x00}, {seat_start_table, 185, 0x2a},
    {seat_start_table, 186, 0x00}, {seat_start_table, 187, 0x00}, {seat_start_table, 188, 0x00},
    {seat_start_table, 189, 0x2b}, {seat_start_table, 190, 0x00}, {seat_start_table, 191, 0x00},
    {seat_start_table, 192, 0x00}, {seat_start_table, 193, 0x2c}, {seat_start_table, 194, 0x00},
    {seat_start_table, 195, 0x00}, {seat_start_table, 196, 0x00}, {seat_start_table, 197, 0x2d},
    {seat_start_table, 198, 0x00}, {seat_start_table, 199, 0x00}, {seat_start_table, 200, 0x00},
    {seat_start_table, 201, 0x2e}, {seat_start_table, 202, 0x00}, {seat_start_table, 203, 0x00},
    {seat_start_table, 204, 0x00}, {seat_start_table, 205, 0x2f}, {seat_start_table, 206, 0x00},
    {seat_start_table, 207, 0x00}, {seat_start_table, 208, 0x00}, {seat_start_table, 209, 0x30},
    {seat_start_table, 210, 0x00}, {seat_start_table, 211, 0x00}, {seat_start_table, 212, 0x00},
    {seat_start_table, 213, 0x31}, {seat_start_table, 214, 0x00}, {seat_start_table, 215, 0x00},
    {seat_start_table, 216, 0x00}, {seat_start_table, 217, 0x32}, {seat_start_table, 218, 0x00},
    {seat_start_table, 219, 0x00}, {seat_start_table, 220, 0x00}, {seat_start_table, 221, 0x33},
    {seat_start_table, 222, 0x00}, {seat_start_table, 223, 0x00}, {seat_start_table, 224, 0x00},
    {seat_start_table, 225, 0x34}, {seat_start_table, 226, 0x00}, {seat_start_table, 227, 0x00},
    {seat_start_table, 228, 0x00}, {seat_start_table, 229, 0x35}, {seat_start_table, 230, 0x00},
    {seat_start_table, 231, 0x00}, {seat_start_table, 232, 0x00}, {seat_start_table, 233, 0x36},
    {seat_start_table, 234, 0x00}, {seat_start_table, 235, 0x00}, {seat_start_table, 236, 0x00},
    {seat_start_table, 237, 0x37}, {seat_start_table, 238, 0x00}, {seat_start_table, 239, 0x00},
    {seat_start_table, 240, 0x00}, {seat_start_table, 241, 0x38}, {seat_start_table, 242, 0x00},
    {seat_start_table, 243, 0x00}, {seat_start_table, 244, 0x00}, {seat_start_table, 245, 0x39},
    {seat_start_table, 246, 0x00}, {seat_start_table, 247, 0x00}, {seat_start_table, 248, 0x00},
    {seat_start_table, 249, 0x3a}, {seat_start_table, 250, 0x00}, {seat_start_table, 251, 0x00},
    {seat_start_table, 252, 0x00}, {seat_start_table, 253, 0x3b}, {seat_start_table, 254, 0x00},
    {seat_start_table, 255, 0x00}, {seat_start_table, 256, 0x00}, {seat_start_table, 257, 0x3c},
    {seat_start_table, 258, 0x00}, {seat_start_table, 259, 0x00}, {seat_start_table, 260, 0x00},
    {seat_start_table, 261, 0x3d}, {seat_start_table, 262, 0x00}, {seat_start_table, 263, 0x00},
    {seat_start_table, 264, 0x00}, {seat_start_table, 265, 0x3e}, {seat_start_table, 266, 0x00},
    {seat_start_table, 267, 0x00}, {seat_start_table, 268, 0x00}, {seat_start_table, 269, 0x3f},
    {seat_start_table, 270, 0x00}, {seat_start_table, 271, 0x00}, {seat_start_table, 272, 0x00},
    {seat_start_table, 273, 0x40}, {seat_start_table, 274, 0x00}, {seat_start_table, 275, 0x00},
    {seat_start_table, 276, 0x00}, {seat_start_table, 277, 0x41}, {seat_start_table, 278, 0x00},
    {seat_start_table, 279, 0x00}, {seat_start_table, 280, 0x00}, {seat_start_table, 281, 0x42},
    {seat_start_table, 282, 0x00}, {seat_start_table, 283, 0x00}, {seat_start_table, 284, 0x00},
    {seat_start_table, 285, 0x43}, {seat_start_table, 286, 0x00}, {seat_start_table, 287, 0x00},
    {seat_start_table, 288, 0x00}, {seat_start_table, 289, 0x44}, {seat_start_table, 290, 0x00},
    {seat_start_table, 291, 0x00}, {seat_start_table, 292, 0x00}, {seat_start_table, 293, 0x45},
    {seat_start_table, 294, 0x00}, {seat_start_table, 295, 0x00}, {seat_start_table, 296, 0x00},
    {seat_start_table, 297, 0x46}, {seat_start_table, 298, 0x00}, {seat_start_table, 299, 0x00},
    {seat_start_table, 300, 0x00}, {seat_start_table, 301, 0x47}, {seat_start_table, 302, 0x00},
    {seat_start_table, 303, 0x00}, {seat_start_table, 304, 0x00}, {seat_start_table, 305, 0x48},
    {seat_start_table, 306, 0x00}, {seat_start_table, 307, 0x00}, {seat_start_table, 308, 0x00},
    {seat_start_table, 309, 0x49}, {seat_start_table, 310, 0x00}, {seat_start_table, 311, 0x00},
    {seat_start_table, 312, 0x00}, {seat_start_table, 313, 0x4a}, {seat_start_table, 314, 0x00},
    {seat_start_table, 315, 0x00}, {seat_start_table, 316, 0x00}, {seat_start_table, 317, 0x4b},
    {seat_start_table, 318, 0x00}, {seat_start_table, 319, 0x00}, {seat_start_table, 320, 0x00},
    {seat_start_table, 321, 0x4c}, {seat_start_table, 322, 0x00}, {seat_start_table, 323, 0x00},
    {seat_start_table, 324, 0x00}, {seat_start_table, 325, 0x4d}, {seat_start_table, 326, 0x00},
    {seat_start_table, 327, 0x00}, {seat_start_table, 328, 0x00}, {seat_start_table, 329, 0x4e},
    {seat_start_table, 330, 0x00}, {seat_start_table, 331, 0x00}, {seat_start_table, 332, 0x00},
    {seat_start_table, 333, 0x4f}, {seat_start_table, 334, 0x00}, {seat_start_table, 335, 0x00},
    {seat_start_table, 336, 0x00}, {seat_start_table, 337, 0x50}, {seat_start_table, 338, 0x00},
    {seat_start_table, 339, 0x00}, {seat_start_table, 340, 0x00}, {seat_start_table, 341, 0x51},
    {seat_start_table, 342, 0x00}, {seat_start_table, 343, 0x00}, {seat_start_table, 344, 0x00},
    {seat_start_table, 345, 0x52}, {seat_start_table, 346, 0x00}, {seat_start_table, 347, 0x00},
    {seat_start_table, 348, 0x00}, {seat_start_table, 349, 0x53}, {seat_start_table, 350, 0x00},
    {seat_start_table, 351, 0x00}, {seat_start_table, 352, 0x00}, {seat_start_table, 353, 0x54},
    {seat_start_table, 354, 0x00}, {seat_start_table, 355, 0x00}, {seat_start_table, 356, 0x00},
    {seat_start_table, 357, 0x55}, {seat_start_table, 358, 0x00}, {seat_start_table, 359, 0x00},
    {seat_start_table, 360, 0x00}, {seat_start_table, 361, 0x56}, {seat_start_table, 362, 0x00},
    {seat_start_table, 363, 0x00}, {seat_start_table, 364, 0x00}, {seat_start_table, 365, 0x57},
    {seat_start_table, 366, 0x00}, {seat_start_table, 367, 0x00}, {seat_start_table, 368, 0x00},
    {seat_start_table, 369, 0x58}, {seat_start_table, 370, 0x00}, {seat_start_table, 371, 0x00},
    {seat_start_table, 372, 0x00}, {seat_start_table, 373, 0x59}, {seat_start_table, 374, 0x00},
    {seat_start_table, 375, 0x00}, {seat_start_table, 376, 0x00}, {seat_start_table, 377, 0x5a},
    {seat_start_table, 378, 0x00}, {seat_start_table, 379, 0x00}, {seat_start_table, 380, 0x00},
    {seat_start_table, 381, 0x5b}, {seat_start_table, 382, 0x00}, {seat_start_table, 383, 0x00},
    {seat_start_table, 384, 0x00}, {seat_start_table, 385, 0x5c}, {seat_start_table, 386, 0x00},
    {seat_start_table, 387, 0x00}, {seat_start_table, 388, 0x00}, {seat_start_table, 389, 0x5d},
    {seat_start_table, 390, 0x00}, {seat_start_table, 391, 0x00}, {seat_start_table, 392, 0x00},
    {seat_start_table, 393, 0x5e}, {seat_start_table, 394, 0x00}, {seat_start_table, 395, 0x00},
    {seat_start_table, 396, 0x00}, {seat_start_table, 397, 0x5f}, {seat_start_table, 398, 0x00},
    {seat_start_table, 399, 0x00}, {seat_start_table, 400, 0x00}, {seat_start_table, 401, 0x60},
    {seat_start_table, 402, 0x00}, {seat_start_table, 403, 0x00}, {seat_start_table, 404, 0x00},
    {seat_start_table, 405, 0x61}, {seat_start_table, 406, 0x00}, {seat_start_table, 407, 0x00},
    {seat_start_table, 408, 0x00}, {seat_start_table, 409, 0x62}, {seat_start_table, 410, 0x00},
    {seat_start_table, 411, 0x00}, {seat_start_table, 412, 0x00}, {seat_start_table, 413, 0x00},
    {seat_start_table, 414, 0x00}, {seat_start_table, 415, 0x00}, {seat_start_table, 416, 0x00},
    {seat_start_table, 417, 0x46}, {seat_start_table, 418, 0x92}, {seat_start_table, 419, 0x57},
    {seat_start_table, 420, 0x13}, {seat_start_table, 421, 0x01}, {seat_start_table, 422, 0x00},
    {seat_start_table, 421, 0x00}, {seat_start_table, 421, 0x00},
};

enum SeatStartCalled : uint8_t {
    seat_start_calls_allocate,
    seat_start_calls_builder,
    seat_start_calls_strike,
    seat_start_calls_backup,
    seat_start_calls_vtol,
    seat_start_calls_helper
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatStartCall {
    SeatStartCalled called{};
    uint8_t argument_count{};
    SeatStartRef arguments[5]{};
    SeatStartRef result{};
};

inline constexpr SeatStartCall seat_start_calls[] = {
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 1}},
    {seat_start_calls_builder, 3, {{-1, 1}, {seat_start_table, 0}, {-1, 180}}, {-1, 1}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 2}},
    {seat_start_calls_builder, 3, {{-1, 2}, {seat_start_table, 0}, {-1, 376}}, {-1, 2}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 3}},
    {seat_start_calls_builder, 3, {{-1, 3}, {seat_start_table, 0}, {-1, 572}}, {-1, 3}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 4}},
    {seat_start_calls_builder, 3, {{-1, 4}, {seat_start_table, 0}, {-1, 768}}, {-1, 4}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 5}},
    {seat_start_calls_builder, 3, {{-1, 5}, {seat_start_table, 0}, {-1, 964}}, {-1, 5}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 6}},
    {seat_start_calls_builder, 3, {{-1, 6}, {seat_start_table, 0}, {-1, 1160}}, {-1, 6}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 7}},
    {seat_start_calls_builder, 3, {{-1, 7}, {seat_start_table, 0}, {-1, 1356}}, {-1, 7}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 8}},
    {seat_start_calls_builder, 3, {{-1, 8}, {seat_start_table, 0}, {-1, 1552}}, {-1, 8}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 9}},
    {seat_start_calls_builder, 3, {{-1, 9}, {seat_start_table, 0}, {-1, 1748}}, {-1, 9}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 10}},
    {seat_start_calls_builder, 3, {{-1, 10}, {seat_start_table, 0}, {-1, 1944}}, {-1, 10}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 11}},
    {seat_start_calls_builder, 3, {{-1, 11}, {seat_start_table, 0}, {-1, 2140}}, {-1, 11}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 12}},
    {seat_start_calls_builder, 3, {{-1, 12}, {seat_start_table, 0}, {-1, 2336}}, {-1, 12}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 13}},
    {seat_start_calls_builder, 3, {{-1, 13}, {seat_start_table, 0}, {-1, 2532}}, {-1, 13}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 14}},
    {seat_start_calls_builder, 3, {{-1, 14}, {seat_start_table, 0}, {-1, 2728}}, {-1, 14}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 15}},
    {seat_start_calls_builder, 3, {{-1, 15}, {seat_start_table, 0}, {-1, 2924}}, {-1, 15}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 16}},
    {seat_start_calls_builder, 3, {{-1, 16}, {seat_start_table, 0}, {-1, 3120}}, {-1, 16}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 17}},
    {seat_start_calls_builder, 3, {{-1, 17}, {seat_start_table, 0}, {-1, 3316}}, {-1, 17}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 18}},
    {seat_start_calls_builder, 3, {{-1, 18}, {seat_start_table, 0}, {-1, 3512}}, {-1, 18}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 19}},
    {seat_start_calls_builder, 3, {{-1, 19}, {seat_start_table, 0}, {-1, 3708}}, {-1, 19}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 20}},
    {seat_start_calls_builder, 3, {{-1, 20}, {seat_start_table, 0}, {-1, 3904}}, {-1, 20}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 21}},
    {seat_start_calls_strike,
     5,
     {{-1, 21}, {seat_start_table, 0}, {-1, 4100}, {-1, 22}, {-1, 200000}},
     {-1, 21}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 22}},
    {seat_start_calls_backup, 4, {{-1, 22}, {seat_start_table, 0}, {-1, 4296}, {-1, 21}}, {-1, 22}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 23}},
    {seat_start_calls_strike,
     5,
     {{-1, 23}, {seat_start_table, 0}, {-1, 4492}, {-1, 24}, {-1, 200000}},
     {-1, 23}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 24}},
    {seat_start_calls_backup, 4, {{-1, 24}, {seat_start_table, 0}, {-1, 4688}, {-1, 23}}, {-1, 24}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 25}},
    {seat_start_calls_strike,
     5,
     {{-1, 25}, {seat_start_table, 0}, {-1, 4884}, {-1, 26}, {-1, 200000}},
     {-1, 25}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 26}},
    {seat_start_calls_backup, 4, {{-1, 26}, {seat_start_table, 0}, {-1, 5080}, {-1, 25}}, {-1, 26}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 27}},
    {seat_start_calls_strike,
     5,
     {{-1, 27}, {seat_start_table, 0}, {-1, 5276}, {-1, 28}, {-1, 200000}},
     {-1, 27}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 28}},
    {seat_start_calls_backup, 4, {{-1, 28}, {seat_start_table, 0}, {-1, 5472}, {-1, 27}}, {-1, 28}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 29}},
    {seat_start_calls_strike,
     5,
     {{-1, 29}, {seat_start_table, 0}, {-1, 5668}, {-1, 30}, {-1, 200000}},
     {-1, 29}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 30}},
    {seat_start_calls_backup, 4, {{-1, 30}, {seat_start_table, 0}, {-1, 5864}, {-1, 29}}, {-1, 30}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 31}},
    {seat_start_calls_strike,
     5,
     {{-1, 31}, {seat_start_table, 0}, {-1, 6060}, {-1, 32}, {-1, 200000}},
     {-1, 31}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 32}},
    {seat_start_calls_backup, 4, {{-1, 32}, {seat_start_table, 0}, {-1, 6256}, {-1, 31}}, {-1, 32}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 33}},
    {seat_start_calls_strike,
     5,
     {{-1, 33}, {seat_start_table, 0}, {-1, 6452}, {-1, 34}, {-1, 200000}},
     {-1, 33}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 34}},
    {seat_start_calls_backup, 4, {{-1, 34}, {seat_start_table, 0}, {-1, 6648}, {-1, 33}}, {-1, 34}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 35}},
    {seat_start_calls_strike,
     5,
     {{-1, 35}, {seat_start_table, 0}, {-1, 6844}, {-1, 36}, {-1, 200000}},
     {-1, 35}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 36}},
    {seat_start_calls_backup, 4, {{-1, 36}, {seat_start_table, 0}, {-1, 7040}, {-1, 35}}, {-1, 36}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 37}},
    {seat_start_calls_strike,
     5,
     {{-1, 37}, {seat_start_table, 0}, {-1, 7236}, {-1, 38}, {-1, 200000}},
     {-1, 37}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 38}},
    {seat_start_calls_backup, 4, {{-1, 38}, {seat_start_table, 0}, {-1, 7432}, {-1, 37}}, {-1, 38}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 39}},
    {seat_start_calls_strike,
     5,
     {{-1, 39}, {seat_start_table, 0}, {-1, 7628}, {-1, 40}, {-1, 200000}},
     {-1, 39}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 40}},
    {seat_start_calls_backup, 4, {{-1, 40}, {seat_start_table, 0}, {-1, 7824}, {-1, 39}}, {-1, 40}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 41}},
    {seat_start_calls_strike,
     5,
     {{-1, 41}, {seat_start_table, 0}, {-1, 8020}, {-1, 42}, {-1, 200000}},
     {-1, 41}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 42}},
    {seat_start_calls_backup, 4, {{-1, 42}, {seat_start_table, 0}, {-1, 8216}, {-1, 41}}, {-1, 42}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 43}},
    {seat_start_calls_strike,
     5,
     {{-1, 43}, {seat_start_table, 0}, {-1, 8412}, {-1, 44}, {-1, 200000}},
     {-1, 43}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 44}},
    {seat_start_calls_backup, 4, {{-1, 44}, {seat_start_table, 0}, {-1, 8608}, {-1, 43}}, {-1, 44}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 45}},
    {seat_start_calls_strike,
     5,
     {{-1, 45}, {seat_start_table, 0}, {-1, 8804}, {-1, 46}, {-1, 200000}},
     {-1, 45}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 46}},
    {seat_start_calls_backup, 4, {{-1, 46}, {seat_start_table, 0}, {-1, 9000}, {-1, 45}}, {-1, 46}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 47}},
    {seat_start_calls_strike,
     5,
     {{-1, 47}, {seat_start_table, 0}, {-1, 9196}, {-1, 48}, {-1, 200000}},
     {-1, 47}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 48}},
    {seat_start_calls_backup, 4, {{-1, 48}, {seat_start_table, 0}, {-1, 9392}, {-1, 47}}, {-1, 48}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 49}},
    {seat_start_calls_strike,
     5,
     {{-1, 49}, {seat_start_table, 0}, {-1, 9588}, {-1, 50}, {-1, 200000}},
     {-1, 49}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 50}},
    {seat_start_calls_backup, 4, {{-1, 50}, {seat_start_table, 0}, {-1, 9784}, {-1, 49}}, {-1, 50}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 51}},
    {seat_start_calls_strike,
     5,
     {{-1, 51}, {seat_start_table, 0}, {-1, 9980}, {-1, 52}, {-1, 500000}},
     {-1, 51}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 52}},
    {seat_start_calls_backup,
     4,
     {{-1, 52}, {seat_start_table, 0}, {-1, 10176}, {-1, 51}},
     {-1, 52}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 53}},
    {seat_start_calls_strike,
     5,
     {{-1, 53}, {seat_start_table, 0}, {-1, 10372}, {-1, 54}, {-1, 500000}},
     {-1, 53}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 54}},
    {seat_start_calls_backup,
     4,
     {{-1, 54}, {seat_start_table, 0}, {-1, 10568}, {-1, 53}},
     {-1, 54}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 55}},
    {seat_start_calls_strike,
     5,
     {{-1, 55}, {seat_start_table, 0}, {-1, 10764}, {-1, 56}, {-1, 500000}},
     {-1, 55}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 56}},
    {seat_start_calls_backup,
     4,
     {{-1, 56}, {seat_start_table, 0}, {-1, 10960}, {-1, 55}},
     {-1, 56}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 57}},
    {seat_start_calls_strike,
     5,
     {{-1, 57}, {seat_start_table, 0}, {-1, 11156}, {-1, 58}, {-1, 500000}},
     {-1, 57}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 58}},
    {seat_start_calls_backup,
     4,
     {{-1, 58}, {seat_start_table, 0}, {-1, 11352}, {-1, 57}},
     {-1, 58}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 59}},
    {seat_start_calls_strike,
     5,
     {{-1, 59}, {seat_start_table, 0}, {-1, 11548}, {-1, 60}, {-1, 500000}},
     {-1, 59}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 60}},
    {seat_start_calls_backup,
     4,
     {{-1, 60}, {seat_start_table, 0}, {-1, 11744}, {-1, 59}},
     {-1, 60}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 61}},
    {seat_start_calls_strike,
     5,
     {{-1, 61}, {seat_start_table, 0}, {-1, 11940}, {-1, 62}, {-1, 500000}},
     {-1, 61}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 62}},
    {seat_start_calls_backup,
     4,
     {{-1, 62}, {seat_start_table, 0}, {-1, 12136}, {-1, 61}},
     {-1, 62}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 63}},
    {seat_start_calls_strike,
     5,
     {{-1, 63}, {seat_start_table, 0}, {-1, 12332}, {-1, 64}, {-1, 500000}},
     {-1, 63}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 64}},
    {seat_start_calls_backup,
     4,
     {{-1, 64}, {seat_start_table, 0}, {-1, 12528}, {-1, 63}},
     {-1, 64}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 65}},
    {seat_start_calls_strike,
     5,
     {{-1, 65}, {seat_start_table, 0}, {-1, 12724}, {-1, 66}, {-1, 500000}},
     {-1, 65}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 66}},
    {seat_start_calls_backup,
     4,
     {{-1, 66}, {seat_start_table, 0}, {-1, 12920}, {-1, 65}},
     {-1, 66}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 67}},
    {seat_start_calls_strike,
     5,
     {{-1, 67}, {seat_start_table, 0}, {-1, 13116}, {-1, 68}, {-1, 500000}},
     {-1, 67}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 68}},
    {seat_start_calls_backup,
     4,
     {{-1, 68}, {seat_start_table, 0}, {-1, 13312}, {-1, 67}},
     {-1, 68}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 69}},
    {seat_start_calls_strike,
     5,
     {{-1, 69}, {seat_start_table, 0}, {-1, 13508}, {-1, 70}, {-1, 500000}},
     {-1, 69}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 70}},
    {seat_start_calls_backup,
     4,
     {{-1, 70}, {seat_start_table, 0}, {-1, 13704}, {-1, 69}},
     {-1, 70}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 71}},
    {seat_start_calls_strike,
     5,
     {{-1, 71}, {seat_start_table, 0}, {-1, 13900}, {-1, 72}, {-1, 500000}},
     {-1, 71}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 72}},
    {seat_start_calls_backup,
     4,
     {{-1, 72}, {seat_start_table, 0}, {-1, 14096}, {-1, 71}},
     {-1, 72}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 73}},
    {seat_start_calls_strike,
     5,
     {{-1, 73}, {seat_start_table, 0}, {-1, 14292}, {-1, 74}, {-1, 500000}},
     {-1, 73}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 74}},
    {seat_start_calls_backup,
     4,
     {{-1, 74}, {seat_start_table, 0}, {-1, 14488}, {-1, 73}},
     {-1, 74}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 75}},
    {seat_start_calls_strike,
     5,
     {{-1, 75}, {seat_start_table, 0}, {-1, 14684}, {-1, 76}, {-1, 500000}},
     {-1, 75}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 76}},
    {seat_start_calls_backup,
     4,
     {{-1, 76}, {seat_start_table, 0}, {-1, 14880}, {-1, 75}},
     {-1, 76}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 77}},
    {seat_start_calls_strike,
     5,
     {{-1, 77}, {seat_start_table, 0}, {-1, 15076}, {-1, 78}, {-1, 500000}},
     {-1, 77}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 78}},
    {seat_start_calls_backup,
     4,
     {{-1, 78}, {seat_start_table, 0}, {-1, 15272}, {-1, 77}},
     {-1, 78}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 79}},
    {seat_start_calls_strike,
     5,
     {{-1, 79}, {seat_start_table, 0}, {-1, 15468}, {-1, 80}, {-1, 500000}},
     {-1, 79}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 80}},
    {seat_start_calls_backup,
     4,
     {{-1, 80}, {seat_start_table, 0}, {-1, 15664}, {-1, 79}},
     {-1, 80}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 81}},
    {seat_start_calls_vtol, 3, {{-1, 81}, {seat_start_table, 0}, {-1, 15860}}, {-1, 81}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 82}},
    {seat_start_calls_vtol, 3, {{-1, 82}, {seat_start_table, 0}, {-1, 16056}}, {-1, 82}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 83}},
    {seat_start_calls_vtol, 3, {{-1, 83}, {seat_start_table, 0}, {-1, 16252}}, {-1, 83}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 84}},
    {seat_start_calls_vtol, 3, {{-1, 84}, {seat_start_table, 0}, {-1, 16448}}, {-1, 84}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 85}},
    {seat_start_calls_vtol, 3, {{-1, 85}, {seat_start_table, 0}, {-1, 16644}}, {-1, 85}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 86}},
    {seat_start_calls_vtol, 3, {{-1, 86}, {seat_start_table, 0}, {-1, 16840}}, {-1, 86}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 87}},
    {seat_start_calls_vtol, 3, {{-1, 87}, {seat_start_table, 0}, {-1, 17036}}, {-1, 87}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 88}},
    {seat_start_calls_vtol, 3, {{-1, 88}, {seat_start_table, 0}, {-1, 17232}}, {-1, 88}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 89}},
    {seat_start_calls_vtol, 3, {{-1, 89}, {seat_start_table, 0}, {-1, 17428}}, {-1, 89}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 90}},
    {seat_start_calls_vtol, 3, {{-1, 90}, {seat_start_table, 0}, {-1, 17624}}, {-1, 90}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 91}},
    {seat_start_calls_vtol, 3, {{-1, 91}, {seat_start_table, 0}, {-1, 17820}}, {-1, 91}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 92}},
    {seat_start_calls_vtol, 3, {{-1, 92}, {seat_start_table, 0}, {-1, 18016}}, {-1, 92}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 93}},
    {seat_start_calls_vtol, 3, {{-1, 93}, {seat_start_table, 0}, {-1, 18212}}, {-1, 93}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 94}},
    {seat_start_calls_vtol, 3, {{-1, 94}, {seat_start_table, 0}, {-1, 18408}}, {-1, 94}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 95}},
    {seat_start_calls_vtol, 3, {{-1, 95}, {seat_start_table, 0}, {-1, 18604}}, {-1, 95}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 96}},
    {seat_start_calls_helper, 3, {{-1, 96}, {seat_start_table, 0}, {-1, 18800}}, {-1, 96}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 97}},
    {seat_start_calls_strike,
     5,
     {{-1, 97}, {seat_start_table, 0}, {-1, 18996}, {-1, 98}, {-1, 1000000}},
     {-1, 97}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 98}},
    {seat_start_calls_backup,
     4,
     {{-1, 98}, {seat_start_table, 0}, {-1, 19192}, {-1, 97}},
     {-1, 98}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 1}},
    {seat_start_calls_builder, 3, {{-1, 1}, {seat_start_table, 0}, {-1, 180}}, {-1, 1}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 2}},
    {seat_start_calls_builder, 3, {{-1, 2}, {seat_start_table, 0}, {-1, 376}}, {-1, 2}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 3}},
    {seat_start_calls_builder, 3, {{-1, 3}, {seat_start_table, 0}, {-1, 572}}, {-1, 3}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 4}},
    {seat_start_calls_builder, 3, {{-1, 4}, {seat_start_table, 0}, {-1, 768}}, {-1, 4}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 5}},
    {seat_start_calls_builder, 3, {{-1, 5}, {seat_start_table, 0}, {-1, 964}}, {-1, 5}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 6}},
    {seat_start_calls_builder, 3, {{-1, 6}, {seat_start_table, 0}, {-1, 1160}}, {-1, 6}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 7}},
    {seat_start_calls_builder, 3, {{-1, 7}, {seat_start_table, 0}, {-1, 1356}}, {-1, 7}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 8}},
    {seat_start_calls_builder, 3, {{-1, 8}, {seat_start_table, 0}, {-1, 1552}}, {-1, 8}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 9}},
    {seat_start_calls_builder, 3, {{-1, 9}, {seat_start_table, 0}, {-1, 1748}}, {-1, 9}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 10}},
    {seat_start_calls_builder, 3, {{-1, 10}, {seat_start_table, 0}, {-1, 1944}}, {-1, 10}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 11}},
    {seat_start_calls_builder, 3, {{-1, 11}, {seat_start_table, 0}, {-1, 2140}}, {-1, 11}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 12}},
    {seat_start_calls_builder, 3, {{-1, 12}, {seat_start_table, 0}, {-1, 2336}}, {-1, 12}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 13}},
    {seat_start_calls_builder, 3, {{-1, 13}, {seat_start_table, 0}, {-1, 2532}}, {-1, 13}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 14}},
    {seat_start_calls_builder, 3, {{-1, 14}, {seat_start_table, 0}, {-1, 2728}}, {-1, 14}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 15}},
    {seat_start_calls_builder, 3, {{-1, 15}, {seat_start_table, 0}, {-1, 2924}}, {-1, 15}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 16}},
    {seat_start_calls_builder, 3, {{-1, 16}, {seat_start_table, 0}, {-1, 3120}}, {-1, 16}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 17}},
    {seat_start_calls_builder, 3, {{-1, 17}, {seat_start_table, 0}, {-1, 3316}}, {-1, 17}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 18}},
    {seat_start_calls_builder, 3, {{-1, 18}, {seat_start_table, 0}, {-1, 3512}}, {-1, 18}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 19}},
    {seat_start_calls_builder, 3, {{-1, 19}, {seat_start_table, 0}, {-1, 3708}}, {-1, 19}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 20}},
    {seat_start_calls_builder, 3, {{-1, 20}, {seat_start_table, 0}, {-1, 3904}}, {-1, 20}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 21}},
    {seat_start_calls_strike,
     5,
     {{-1, 21}, {seat_start_table, 0}, {-1, 4100}, {-1, 22}, {-1, 200000}},
     {-1, 21}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 22}},
    {seat_start_calls_backup, 4, {{-1, 22}, {seat_start_table, 0}, {-1, 4296}, {-1, 21}}, {-1, 22}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 23}},
    {seat_start_calls_strike,
     5,
     {{-1, 23}, {seat_start_table, 0}, {-1, 4492}, {-1, 24}, {-1, 200000}},
     {-1, 23}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 24}},
    {seat_start_calls_backup, 4, {{-1, 24}, {seat_start_table, 0}, {-1, 4688}, {-1, 23}}, {-1, 24}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 25}},
    {seat_start_calls_strike,
     5,
     {{-1, 25}, {seat_start_table, 0}, {-1, 4884}, {-1, 26}, {-1, 200000}},
     {-1, 25}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 26}},
    {seat_start_calls_backup, 4, {{-1, 26}, {seat_start_table, 0}, {-1, 5080}, {-1, 25}}, {-1, 26}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 27}},
    {seat_start_calls_strike,
     5,
     {{-1, 27}, {seat_start_table, 0}, {-1, 5276}, {-1, 28}, {-1, 200000}},
     {-1, 27}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 28}},
    {seat_start_calls_backup, 4, {{-1, 28}, {seat_start_table, 0}, {-1, 5472}, {-1, 27}}, {-1, 28}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 29}},
    {seat_start_calls_strike,
     5,
     {{-1, 29}, {seat_start_table, 0}, {-1, 5668}, {-1, 30}, {-1, 200000}},
     {-1, 29}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 30}},
    {seat_start_calls_backup, 4, {{-1, 30}, {seat_start_table, 0}, {-1, 5864}, {-1, 29}}, {-1, 30}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 31}},
    {seat_start_calls_strike,
     5,
     {{-1, 31}, {seat_start_table, 0}, {-1, 6060}, {-1, 32}, {-1, 200000}},
     {-1, 31}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 32}},
    {seat_start_calls_backup, 4, {{-1, 32}, {seat_start_table, 0}, {-1, 6256}, {-1, 31}}, {-1, 32}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 33}},
    {seat_start_calls_strike,
     5,
     {{-1, 33}, {seat_start_table, 0}, {-1, 6452}, {-1, 34}, {-1, 200000}},
     {-1, 33}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 34}},
    {seat_start_calls_backup, 4, {{-1, 34}, {seat_start_table, 0}, {-1, 6648}, {-1, 33}}, {-1, 34}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 35}},
    {seat_start_calls_strike,
     5,
     {{-1, 35}, {seat_start_table, 0}, {-1, 6844}, {-1, 36}, {-1, 200000}},
     {-1, 35}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 36}},
    {seat_start_calls_backup, 4, {{-1, 36}, {seat_start_table, 0}, {-1, 7040}, {-1, 35}}, {-1, 36}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 37}},
    {seat_start_calls_strike,
     5,
     {{-1, 37}, {seat_start_table, 0}, {-1, 7236}, {-1, 38}, {-1, 200000}},
     {-1, 37}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 38}},
    {seat_start_calls_backup, 4, {{-1, 38}, {seat_start_table, 0}, {-1, 7432}, {-1, 37}}, {-1, 38}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 39}},
    {seat_start_calls_strike,
     5,
     {{-1, 39}, {seat_start_table, 0}, {-1, 7628}, {-1, 40}, {-1, 200000}},
     {-1, 39}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 40}},
    {seat_start_calls_backup, 4, {{-1, 40}, {seat_start_table, 0}, {-1, 7824}, {-1, 39}}, {-1, 40}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 41}},
    {seat_start_calls_strike,
     5,
     {{-1, 41}, {seat_start_table, 0}, {-1, 8020}, {-1, 42}, {-1, 200000}},
     {-1, 41}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 42}},
    {seat_start_calls_backup, 4, {{-1, 42}, {seat_start_table, 0}, {-1, 8216}, {-1, 41}}, {-1, 42}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 43}},
    {seat_start_calls_strike,
     5,
     {{-1, 43}, {seat_start_table, 0}, {-1, 8412}, {-1, 44}, {-1, 200000}},
     {-1, 43}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 44}},
    {seat_start_calls_backup, 4, {{-1, 44}, {seat_start_table, 0}, {-1, 8608}, {-1, 43}}, {-1, 44}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 45}},
    {seat_start_calls_strike,
     5,
     {{-1, 45}, {seat_start_table, 0}, {-1, 8804}, {-1, 46}, {-1, 200000}},
     {-1, 45}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 46}},
    {seat_start_calls_backup, 4, {{-1, 46}, {seat_start_table, 0}, {-1, 9000}, {-1, 45}}, {-1, 46}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 47}},
    {seat_start_calls_strike,
     5,
     {{-1, 47}, {seat_start_table, 0}, {-1, 9196}, {-1, 48}, {-1, 200000}},
     {-1, 47}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 48}},
    {seat_start_calls_backup, 4, {{-1, 48}, {seat_start_table, 0}, {-1, 9392}, {-1, 47}}, {-1, 48}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 49}},
    {seat_start_calls_strike,
     5,
     {{-1, 49}, {seat_start_table, 0}, {-1, 9588}, {-1, 50}, {-1, 200000}},
     {-1, 49}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 50}},
    {seat_start_calls_backup, 4, {{-1, 50}, {seat_start_table, 0}, {-1, 9784}, {-1, 49}}, {-1, 50}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 51}},
    {seat_start_calls_strike,
     5,
     {{-1, 51}, {seat_start_table, 0}, {-1, 9980}, {-1, 52}, {-1, 500000}},
     {-1, 51}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 52}},
    {seat_start_calls_backup,
     4,
     {{-1, 52}, {seat_start_table, 0}, {-1, 10176}, {-1, 51}},
     {-1, 52}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 53}},
    {seat_start_calls_strike,
     5,
     {{-1, 53}, {seat_start_table, 0}, {-1, 10372}, {-1, 54}, {-1, 500000}},
     {-1, 53}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 54}},
    {seat_start_calls_backup,
     4,
     {{-1, 54}, {seat_start_table, 0}, {-1, 10568}, {-1, 53}},
     {-1, 54}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 55}},
    {seat_start_calls_strike,
     5,
     {{-1, 55}, {seat_start_table, 0}, {-1, 10764}, {-1, 56}, {-1, 500000}},
     {-1, 55}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 56}},
    {seat_start_calls_backup,
     4,
     {{-1, 56}, {seat_start_table, 0}, {-1, 10960}, {-1, 55}},
     {-1, 56}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 57}},
    {seat_start_calls_strike,
     5,
     {{-1, 57}, {seat_start_table, 0}, {-1, 11156}, {-1, 58}, {-1, 500000}},
     {-1, 57}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 58}},
    {seat_start_calls_backup,
     4,
     {{-1, 58}, {seat_start_table, 0}, {-1, 11352}, {-1, 57}},
     {-1, 58}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 59}},
    {seat_start_calls_strike,
     5,
     {{-1, 59}, {seat_start_table, 0}, {-1, 11548}, {-1, 60}, {-1, 500000}},
     {-1, 59}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 60}},
    {seat_start_calls_backup,
     4,
     {{-1, 60}, {seat_start_table, 0}, {-1, 11744}, {-1, 59}},
     {-1, 60}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 61}},
    {seat_start_calls_strike,
     5,
     {{-1, 61}, {seat_start_table, 0}, {-1, 11940}, {-1, 62}, {-1, 500000}},
     {-1, 61}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 62}},
    {seat_start_calls_backup,
     4,
     {{-1, 62}, {seat_start_table, 0}, {-1, 12136}, {-1, 61}},
     {-1, 62}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 63}},
    {seat_start_calls_strike,
     5,
     {{-1, 63}, {seat_start_table, 0}, {-1, 12332}, {-1, 64}, {-1, 500000}},
     {-1, 63}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 64}},
    {seat_start_calls_backup,
     4,
     {{-1, 64}, {seat_start_table, 0}, {-1, 12528}, {-1, 63}},
     {-1, 64}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 65}},
    {seat_start_calls_strike,
     5,
     {{-1, 65}, {seat_start_table, 0}, {-1, 12724}, {-1, 66}, {-1, 500000}},
     {-1, 65}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 66}},
    {seat_start_calls_backup,
     4,
     {{-1, 66}, {seat_start_table, 0}, {-1, 12920}, {-1, 65}},
     {-1, 66}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 67}},
    {seat_start_calls_strike,
     5,
     {{-1, 67}, {seat_start_table, 0}, {-1, 13116}, {-1, 68}, {-1, 500000}},
     {-1, 67}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 68}},
    {seat_start_calls_backup,
     4,
     {{-1, 68}, {seat_start_table, 0}, {-1, 13312}, {-1, 67}},
     {-1, 68}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 69}},
    {seat_start_calls_strike,
     5,
     {{-1, 69}, {seat_start_table, 0}, {-1, 13508}, {-1, 70}, {-1, 500000}},
     {-1, 69}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 70}},
    {seat_start_calls_backup,
     4,
     {{-1, 70}, {seat_start_table, 0}, {-1, 13704}, {-1, 69}},
     {-1, 70}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 71}},
    {seat_start_calls_strike,
     5,
     {{-1, 71}, {seat_start_table, 0}, {-1, 13900}, {-1, 72}, {-1, 500000}},
     {-1, 71}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 72}},
    {seat_start_calls_backup,
     4,
     {{-1, 72}, {seat_start_table, 0}, {-1, 14096}, {-1, 71}},
     {-1, 72}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 73}},
    {seat_start_calls_strike,
     5,
     {{-1, 73}, {seat_start_table, 0}, {-1, 14292}, {-1, 74}, {-1, 500000}},
     {-1, 73}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 74}},
    {seat_start_calls_backup,
     4,
     {{-1, 74}, {seat_start_table, 0}, {-1, 14488}, {-1, 73}},
     {-1, 74}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 75}},
    {seat_start_calls_strike,
     5,
     {{-1, 75}, {seat_start_table, 0}, {-1, 14684}, {-1, 76}, {-1, 500000}},
     {-1, 75}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 76}},
    {seat_start_calls_backup,
     4,
     {{-1, 76}, {seat_start_table, 0}, {-1, 14880}, {-1, 75}},
     {-1, 76}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 77}},
    {seat_start_calls_strike,
     5,
     {{-1, 77}, {seat_start_table, 0}, {-1, 15076}, {-1, 78}, {-1, 500000}},
     {-1, 77}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 78}},
    {seat_start_calls_backup,
     4,
     {{-1, 78}, {seat_start_table, 0}, {-1, 15272}, {-1, 77}},
     {-1, 78}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 79}},
    {seat_start_calls_strike,
     5,
     {{-1, 79}, {seat_start_table, 0}, {-1, 15468}, {-1, 80}, {-1, 500000}},
     {-1, 79}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 80}},
    {seat_start_calls_backup,
     4,
     {{-1, 80}, {seat_start_table, 0}, {-1, 15664}, {-1, 79}},
     {-1, 80}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 81}},
    {seat_start_calls_vtol, 3, {{-1, 81}, {seat_start_table, 0}, {-1, 15860}}, {-1, 81}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 82}},
    {seat_start_calls_vtol, 3, {{-1, 82}, {seat_start_table, 0}, {-1, 16056}}, {-1, 82}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 83}},
    {seat_start_calls_vtol, 3, {{-1, 83}, {seat_start_table, 0}, {-1, 16252}}, {-1, 83}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 84}},
    {seat_start_calls_vtol, 3, {{-1, 84}, {seat_start_table, 0}, {-1, 16448}}, {-1, 84}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 85}},
    {seat_start_calls_vtol, 3, {{-1, 85}, {seat_start_table, 0}, {-1, 16644}}, {-1, 85}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 86}},
    {seat_start_calls_vtol, 3, {{-1, 86}, {seat_start_table, 0}, {-1, 16840}}, {-1, 86}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 87}},
    {seat_start_calls_vtol, 3, {{-1, 87}, {seat_start_table, 0}, {-1, 17036}}, {-1, 87}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 88}},
    {seat_start_calls_vtol, 3, {{-1, 88}, {seat_start_table, 0}, {-1, 17232}}, {-1, 88}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 89}},
    {seat_start_calls_vtol, 3, {{-1, 89}, {seat_start_table, 0}, {-1, 17428}}, {-1, 89}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 90}},
    {seat_start_calls_vtol, 3, {{-1, 90}, {seat_start_table, 0}, {-1, 17624}}, {-1, 90}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 91}},
    {seat_start_calls_vtol, 3, {{-1, 91}, {seat_start_table, 0}, {-1, 17820}}, {-1, 91}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 92}},
    {seat_start_calls_vtol, 3, {{-1, 92}, {seat_start_table, 0}, {-1, 18016}}, {-1, 92}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 93}},
    {seat_start_calls_vtol, 3, {{-1, 93}, {seat_start_table, 0}, {-1, 18212}}, {-1, 93}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 94}},
    {seat_start_calls_vtol, 3, {{-1, 94}, {seat_start_table, 0}, {-1, 18408}}, {-1, 94}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 95}},
    {seat_start_calls_vtol, 3, {{-1, 95}, {seat_start_table, 0}, {-1, 18604}}, {-1, 95}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 96}},
    {seat_start_calls_helper, 3, {{-1, 96}, {seat_start_table, 0}, {-1, 18800}}, {-1, 96}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 97}},
    {seat_start_calls_strike,
     5,
     {{-1, 97}, {seat_start_table, 0}, {-1, 18996}, {-1, 98}, {-1, 1000000}},
     {-1, 97}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 98}},
    {seat_start_calls_backup,
     4,
     {{-1, 98}, {seat_start_table, 0}, {-1, 19192}, {-1, 97}},
     {-1, 98}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 1}},
    {seat_start_calls_builder, 3, {{-1, 1}, {seat_start_table, 0}, {-1, 180}}, {-1, 1}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 2}},
    {seat_start_calls_builder, 3, {{-1, 2}, {seat_start_table, 0}, {-1, 376}}, {-1, 2}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 3}},
    {seat_start_calls_builder, 3, {{-1, 3}, {seat_start_table, 0}, {-1, 572}}, {-1, 3}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 4}},
    {seat_start_calls_builder, 3, {{-1, 4}, {seat_start_table, 0}, {-1, 768}}, {-1, 4}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 5}},
    {seat_start_calls_builder, 3, {{-1, 5}, {seat_start_table, 0}, {-1, 964}}, {-1, 5}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 6}},
    {seat_start_calls_builder, 3, {{-1, 6}, {seat_start_table, 0}, {-1, 1160}}, {-1, 6}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 7}},
    {seat_start_calls_builder, 3, {{-1, 7}, {seat_start_table, 0}, {-1, 1356}}, {-1, 7}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 8}},
    {seat_start_calls_builder, 3, {{-1, 8}, {seat_start_table, 0}, {-1, 1552}}, {-1, 8}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 9}},
    {seat_start_calls_builder, 3, {{-1, 9}, {seat_start_table, 0}, {-1, 1748}}, {-1, 9}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 10}},
    {seat_start_calls_builder, 3, {{-1, 10}, {seat_start_table, 0}, {-1, 1944}}, {-1, 10}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 11}},
    {seat_start_calls_builder, 3, {{-1, 11}, {seat_start_table, 0}, {-1, 2140}}, {-1, 11}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 12}},
    {seat_start_calls_builder, 3, {{-1, 12}, {seat_start_table, 0}, {-1, 2336}}, {-1, 12}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 13}},
    {seat_start_calls_builder, 3, {{-1, 13}, {seat_start_table, 0}, {-1, 2532}}, {-1, 13}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 14}},
    {seat_start_calls_builder, 3, {{-1, 14}, {seat_start_table, 0}, {-1, 2728}}, {-1, 14}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 15}},
    {seat_start_calls_builder, 3, {{-1, 15}, {seat_start_table, 0}, {-1, 2924}}, {-1, 15}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 16}},
    {seat_start_calls_builder, 3, {{-1, 16}, {seat_start_table, 0}, {-1, 3120}}, {-1, 16}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 17}},
    {seat_start_calls_builder, 3, {{-1, 17}, {seat_start_table, 0}, {-1, 3316}}, {-1, 17}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 18}},
    {seat_start_calls_builder, 3, {{-1, 18}, {seat_start_table, 0}, {-1, 3512}}, {-1, 18}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 19}},
    {seat_start_calls_builder, 3, {{-1, 19}, {seat_start_table, 0}, {-1, 3708}}, {-1, 19}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 20}},
    {seat_start_calls_builder, 3, {{-1, 20}, {seat_start_table, 0}, {-1, 3904}}, {-1, 20}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 21}},
    {seat_start_calls_strike,
     5,
     {{-1, 21}, {seat_start_table, 0}, {-1, 4100}, {-1, 22}, {-1, 200000}},
     {-1, 21}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 22}},
    {seat_start_calls_backup, 4, {{-1, 22}, {seat_start_table, 0}, {-1, 4296}, {-1, 21}}, {-1, 22}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 23}},
    {seat_start_calls_strike,
     5,
     {{-1, 23}, {seat_start_table, 0}, {-1, 4492}, {-1, 24}, {-1, 200000}},
     {-1, 23}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 24}},
    {seat_start_calls_backup, 4, {{-1, 24}, {seat_start_table, 0}, {-1, 4688}, {-1, 23}}, {-1, 24}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 25}},
    {seat_start_calls_strike,
     5,
     {{-1, 25}, {seat_start_table, 0}, {-1, 4884}, {-1, 26}, {-1, 200000}},
     {-1, 25}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 26}},
    {seat_start_calls_backup, 4, {{-1, 26}, {seat_start_table, 0}, {-1, 5080}, {-1, 25}}, {-1, 26}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 27}},
    {seat_start_calls_strike,
     5,
     {{-1, 27}, {seat_start_table, 0}, {-1, 5276}, {-1, 28}, {-1, 200000}},
     {-1, 27}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 28}},
    {seat_start_calls_backup, 4, {{-1, 28}, {seat_start_table, 0}, {-1, 5472}, {-1, 27}}, {-1, 28}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 29}},
    {seat_start_calls_strike,
     5,
     {{-1, 29}, {seat_start_table, 0}, {-1, 5668}, {-1, 30}, {-1, 200000}},
     {-1, 29}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 30}},
    {seat_start_calls_backup, 4, {{-1, 30}, {seat_start_table, 0}, {-1, 5864}, {-1, 29}}, {-1, 30}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 31}},
    {seat_start_calls_strike,
     5,
     {{-1, 31}, {seat_start_table, 0}, {-1, 6060}, {-1, 32}, {-1, 200000}},
     {-1, 31}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 32}},
    {seat_start_calls_backup, 4, {{-1, 32}, {seat_start_table, 0}, {-1, 6256}, {-1, 31}}, {-1, 32}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 33}},
    {seat_start_calls_strike,
     5,
     {{-1, 33}, {seat_start_table, 0}, {-1, 6452}, {-1, 34}, {-1, 200000}},
     {-1, 33}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 34}},
    {seat_start_calls_backup, 4, {{-1, 34}, {seat_start_table, 0}, {-1, 6648}, {-1, 33}}, {-1, 34}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 35}},
    {seat_start_calls_strike,
     5,
     {{-1, 35}, {seat_start_table, 0}, {-1, 6844}, {-1, 36}, {-1, 200000}},
     {-1, 35}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 36}},
    {seat_start_calls_backup, 4, {{-1, 36}, {seat_start_table, 0}, {-1, 7040}, {-1, 35}}, {-1, 36}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 37}},
    {seat_start_calls_strike,
     5,
     {{-1, 37}, {seat_start_table, 0}, {-1, 7236}, {-1, 38}, {-1, 200000}},
     {-1, 37}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 38}},
    {seat_start_calls_backup, 4, {{-1, 38}, {seat_start_table, 0}, {-1, 7432}, {-1, 37}}, {-1, 38}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 39}},
    {seat_start_calls_strike,
     5,
     {{-1, 39}, {seat_start_table, 0}, {-1, 7628}, {-1, 40}, {-1, 200000}},
     {-1, 39}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 40}},
    {seat_start_calls_backup, 4, {{-1, 40}, {seat_start_table, 0}, {-1, 7824}, {-1, 39}}, {-1, 40}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 41}},
    {seat_start_calls_strike,
     5,
     {{-1, 41}, {seat_start_table, 0}, {-1, 8020}, {-1, 42}, {-1, 200000}},
     {-1, 41}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 42}},
    {seat_start_calls_backup, 4, {{-1, 42}, {seat_start_table, 0}, {-1, 8216}, {-1, 41}}, {-1, 42}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 43}},
    {seat_start_calls_strike,
     5,
     {{-1, 43}, {seat_start_table, 0}, {-1, 8412}, {-1, 44}, {-1, 200000}},
     {-1, 43}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 44}},
    {seat_start_calls_backup, 4, {{-1, 44}, {seat_start_table, 0}, {-1, 8608}, {-1, 43}}, {-1, 44}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 45}},
    {seat_start_calls_strike,
     5,
     {{-1, 45}, {seat_start_table, 0}, {-1, 8804}, {-1, 46}, {-1, 200000}},
     {-1, 45}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 46}},
    {seat_start_calls_backup, 4, {{-1, 46}, {seat_start_table, 0}, {-1, 9000}, {-1, 45}}, {-1, 46}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 47}},
    {seat_start_calls_strike,
     5,
     {{-1, 47}, {seat_start_table, 0}, {-1, 9196}, {-1, 48}, {-1, 200000}},
     {-1, 47}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 48}},
    {seat_start_calls_backup, 4, {{-1, 48}, {seat_start_table, 0}, {-1, 9392}, {-1, 47}}, {-1, 48}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 49}},
    {seat_start_calls_strike,
     5,
     {{-1, 49}, {seat_start_table, 0}, {-1, 9588}, {-1, 50}, {-1, 200000}},
     {-1, 49}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 50}},
    {seat_start_calls_backup, 4, {{-1, 50}, {seat_start_table, 0}, {-1, 9784}, {-1, 49}}, {-1, 50}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 51}},
    {seat_start_calls_strike,
     5,
     {{-1, 51}, {seat_start_table, 0}, {-1, 9980}, {-1, 52}, {-1, 500000}},
     {-1, 51}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 52}},
    {seat_start_calls_backup,
     4,
     {{-1, 52}, {seat_start_table, 0}, {-1, 10176}, {-1, 51}},
     {-1, 52}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 53}},
    {seat_start_calls_strike,
     5,
     {{-1, 53}, {seat_start_table, 0}, {-1, 10372}, {-1, 54}, {-1, 500000}},
     {-1, 53}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 54}},
    {seat_start_calls_backup,
     4,
     {{-1, 54}, {seat_start_table, 0}, {-1, 10568}, {-1, 53}},
     {-1, 54}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 55}},
    {seat_start_calls_strike,
     5,
     {{-1, 55}, {seat_start_table, 0}, {-1, 10764}, {-1, 56}, {-1, 500000}},
     {-1, 55}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 56}},
    {seat_start_calls_backup,
     4,
     {{-1, 56}, {seat_start_table, 0}, {-1, 10960}, {-1, 55}},
     {-1, 56}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 57}},
    {seat_start_calls_strike,
     5,
     {{-1, 57}, {seat_start_table, 0}, {-1, 11156}, {-1, 58}, {-1, 500000}},
     {-1, 57}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 58}},
    {seat_start_calls_backup,
     4,
     {{-1, 58}, {seat_start_table, 0}, {-1, 11352}, {-1, 57}},
     {-1, 58}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 59}},
    {seat_start_calls_strike,
     5,
     {{-1, 59}, {seat_start_table, 0}, {-1, 11548}, {-1, 60}, {-1, 500000}},
     {-1, 59}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 60}},
    {seat_start_calls_backup,
     4,
     {{-1, 60}, {seat_start_table, 0}, {-1, 11744}, {-1, 59}},
     {-1, 60}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 61}},
    {seat_start_calls_strike,
     5,
     {{-1, 61}, {seat_start_table, 0}, {-1, 11940}, {-1, 62}, {-1, 500000}},
     {-1, 61}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 62}},
    {seat_start_calls_backup,
     4,
     {{-1, 62}, {seat_start_table, 0}, {-1, 12136}, {-1, 61}},
     {-1, 62}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 63}},
    {seat_start_calls_strike,
     5,
     {{-1, 63}, {seat_start_table, 0}, {-1, 12332}, {-1, 64}, {-1, 500000}},
     {-1, 63}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 64}},
    {seat_start_calls_backup,
     4,
     {{-1, 64}, {seat_start_table, 0}, {-1, 12528}, {-1, 63}},
     {-1, 64}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 65}},
    {seat_start_calls_strike,
     5,
     {{-1, 65}, {seat_start_table, 0}, {-1, 12724}, {-1, 66}, {-1, 500000}},
     {-1, 65}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 66}},
    {seat_start_calls_backup,
     4,
     {{-1, 66}, {seat_start_table, 0}, {-1, 12920}, {-1, 65}},
     {-1, 66}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 67}},
    {seat_start_calls_strike,
     5,
     {{-1, 67}, {seat_start_table, 0}, {-1, 13116}, {-1, 68}, {-1, 500000}},
     {-1, 67}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 68}},
    {seat_start_calls_backup,
     4,
     {{-1, 68}, {seat_start_table, 0}, {-1, 13312}, {-1, 67}},
     {-1, 68}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 69}},
    {seat_start_calls_strike,
     5,
     {{-1, 69}, {seat_start_table, 0}, {-1, 13508}, {-1, 70}, {-1, 500000}},
     {-1, 69}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 70}},
    {seat_start_calls_backup,
     4,
     {{-1, 70}, {seat_start_table, 0}, {-1, 13704}, {-1, 69}},
     {-1, 70}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 71}},
    {seat_start_calls_strike,
     5,
     {{-1, 71}, {seat_start_table, 0}, {-1, 13900}, {-1, 72}, {-1, 500000}},
     {-1, 71}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 72}},
    {seat_start_calls_backup,
     4,
     {{-1, 72}, {seat_start_table, 0}, {-1, 14096}, {-1, 71}},
     {-1, 72}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 73}},
    {seat_start_calls_strike,
     5,
     {{-1, 73}, {seat_start_table, 0}, {-1, 14292}, {-1, 74}, {-1, 500000}},
     {-1, 73}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 74}},
    {seat_start_calls_backup,
     4,
     {{-1, 74}, {seat_start_table, 0}, {-1, 14488}, {-1, 73}},
     {-1, 74}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 75}},
    {seat_start_calls_strike,
     5,
     {{-1, 75}, {seat_start_table, 0}, {-1, 14684}, {-1, 76}, {-1, 500000}},
     {-1, 75}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 76}},
    {seat_start_calls_backup,
     4,
     {{-1, 76}, {seat_start_table, 0}, {-1, 14880}, {-1, 75}},
     {-1, 76}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 77}},
    {seat_start_calls_strike,
     5,
     {{-1, 77}, {seat_start_table, 0}, {-1, 15076}, {-1, 78}, {-1, 500000}},
     {-1, 77}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 78}},
    {seat_start_calls_backup,
     4,
     {{-1, 78}, {seat_start_table, 0}, {-1, 15272}, {-1, 77}},
     {-1, 78}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 79}},
    {seat_start_calls_strike,
     5,
     {{-1, 79}, {seat_start_table, 0}, {-1, 15468}, {-1, 80}, {-1, 500000}},
     {-1, 79}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 80}},
    {seat_start_calls_backup,
     4,
     {{-1, 80}, {seat_start_table, 0}, {-1, 15664}, {-1, 79}},
     {-1, 80}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 81}},
    {seat_start_calls_vtol, 3, {{-1, 81}, {seat_start_table, 0}, {-1, 15860}}, {-1, 81}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 82}},
    {seat_start_calls_vtol, 3, {{-1, 82}, {seat_start_table, 0}, {-1, 16056}}, {-1, 82}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 83}},
    {seat_start_calls_vtol, 3, {{-1, 83}, {seat_start_table, 0}, {-1, 16252}}, {-1, 83}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 84}},
    {seat_start_calls_vtol, 3, {{-1, 84}, {seat_start_table, 0}, {-1, 16448}}, {-1, 84}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 85}},
    {seat_start_calls_vtol, 3, {{-1, 85}, {seat_start_table, 0}, {-1, 16644}}, {-1, 85}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 86}},
    {seat_start_calls_vtol, 3, {{-1, 86}, {seat_start_table, 0}, {-1, 16840}}, {-1, 86}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 87}},
    {seat_start_calls_vtol, 3, {{-1, 87}, {seat_start_table, 0}, {-1, 17036}}, {-1, 87}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 88}},
    {seat_start_calls_vtol, 3, {{-1, 88}, {seat_start_table, 0}, {-1, 17232}}, {-1, 88}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 89}},
    {seat_start_calls_vtol, 3, {{-1, 89}, {seat_start_table, 0}, {-1, 17428}}, {-1, 89}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 90}},
    {seat_start_calls_vtol, 3, {{-1, 90}, {seat_start_table, 0}, {-1, 17624}}, {-1, 90}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 91}},
    {seat_start_calls_vtol, 3, {{-1, 91}, {seat_start_table, 0}, {-1, 17820}}, {-1, 91}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 92}},
    {seat_start_calls_vtol, 3, {{-1, 92}, {seat_start_table, 0}, {-1, 18016}}, {-1, 92}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 93}},
    {seat_start_calls_vtol, 3, {{-1, 93}, {seat_start_table, 0}, {-1, 18212}}, {-1, 93}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 94}},
    {seat_start_calls_vtol, 3, {{-1, 94}, {seat_start_table, 0}, {-1, 18408}}, {-1, 94}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 95}},
    {seat_start_calls_vtol, 3, {{-1, 95}, {seat_start_table, 0}, {-1, 18604}}, {-1, 95}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 96}},
    {seat_start_calls_helper, 3, {{-1, 96}, {seat_start_table, 0}, {-1, 18800}}, {-1, 96}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 97}},
    {seat_start_calls_strike,
     5,
     {{-1, 97}, {seat_start_table, 0}, {-1, 18996}, {-1, 98}, {-1, 1000000}},
     {-1, 97}},
    {seat_start_calls_allocate, 1, {{-1, 20}}, {-1, 98}},
    {seat_start_calls_backup,
     4,
     {{-1, 98}, {seat_start_table, 0}, {-1, 19192}, {-1, 97}},
     {-1, 98}},
};

// End of reference cases wmvgrwvwnw.
// Reference cases, generated: set pyyhxwhytx, 2 cases. Do not edit by hand.
enum SeatStopBuffer : int8_t { seat_stop_table, seat_stop_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatStopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SeatStopCase {
    SeatStopRef table_ref{};
    uint32_t table_slots[100]{};
    /// Index into seat_stop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_stop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SeatStopCase seat_stop_cases[] = {
    {{seat_stop_table, 0},
     {0u,         939528704u, 939528724u, 939528744u, 939528764u, 939528784u, 939528804u,
      939528824u, 939528844u, 939528864u, 939528884u, 939528904u, 939528924u, 939528944u,
      939528964u, 939528984u, 939529004u, 939529024u, 939529044u, 939529064u, 939529084u,
      939529104u, 939529124u, 939529144u, 939529164u, 939529184u, 939529204u, 939529224u,
      939529244u, 939529264u, 939529284u, 939529304u, 939529324u, 939529344u, 939529364u,
      939529384u, 939529404u, 939529424u, 939529444u, 939529464u, 939529484u, 939529504u,
      939529524u, 939529544u, 939529564u, 939529584u, 939529604u, 939529624u, 939529644u,
      939529664u, 939529684u, 939529704u, 939529724u, 939529744u, 939529764u, 939529784u,
      939529804u, 939529824u, 939529844u, 939529864u, 939529884u, 939529904u, 939529924u,
      939529944u, 939529964u, 939529984u, 939530004u, 939530024u, 939530044u, 939530064u,
      939530084u, 939530104u, 939530124u, 939530144u, 939530164u, 939530184u, 939530204u,
      939530224u, 939530244u, 939530264u, 939530284u, 939530304u, 939530324u, 939530344u,
      939530364u, 939530384u, 939530404u, 939530424u, 939530444u, 939530464u, 939530484u,
      939530504u, 939530524u, 939530544u, 939530564u, 939530584u, 939530604u, 939530624u,
      939530644u, 0u},
     0,
     292,
     0,
     98},
    {{seat_stop_table, 0},
     {939528724u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,        0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,        0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,        0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,        0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,        0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 939528704u},
     292,
     5,
     98,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatStopChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SeatStopChange seat_stop_changes[] = {
    {seat_stop_table, 22, 0x00},  {seat_stop_table, 24, 0x00},  {seat_stop_table, 25, 0x00},
    {seat_stop_table, 26, 0x00},  {seat_stop_table, 28, 0x00},  {seat_stop_table, 29, 0x00},
    {seat_stop_table, 30, 0x00},  {seat_stop_table, 32, 0x00},  {seat_stop_table, 33, 0x00},
    {seat_stop_table, 34, 0x00},  {seat_stop_table, 36, 0x00},  {seat_stop_table, 37, 0x00},
    {seat_stop_table, 38, 0x00},  {seat_stop_table, 40, 0x00},  {seat_stop_table, 41, 0x00},
    {seat_stop_table, 42, 0x00},  {seat_stop_table, 44, 0x00},  {seat_stop_table, 45, 0x00},
    {seat_stop_table, 46, 0x00},  {seat_stop_table, 48, 0x00},  {seat_stop_table, 49, 0x00},
    {seat_stop_table, 50, 0x00},  {seat_stop_table, 52, 0x00},  {seat_stop_table, 53, 0x00},
    {seat_stop_table, 54, 0x00},  {seat_stop_table, 56, 0x00},  {seat_stop_table, 57, 0x00},
    {seat_stop_table, 58, 0x00},  {seat_stop_table, 60, 0x00},  {seat_stop_table, 61, 0x00},
    {seat_stop_table, 62, 0x00},  {seat_stop_table, 64, 0x00},  {seat_stop_table, 65, 0x00},
    {seat_stop_table, 66, 0x00},  {seat_stop_table, 68, 0x00},  {seat_stop_table, 69, 0x00},
    {seat_stop_table, 70, 0x00},  {seat_stop_table, 72, 0x00},  {seat_stop_table, 73, 0x00},
    {seat_stop_table, 74, 0x00},  {seat_stop_table, 76, 0x00},  {seat_stop_table, 77, 0x00},
    {seat_stop_table, 78, 0x00},  {seat_stop_table, 80, 0x00},  {seat_stop_table, 81, 0x00},
    {seat_stop_table, 82, 0x00},  {seat_stop_table, 84, 0x00},  {seat_stop_table, 85, 0x00},
    {seat_stop_table, 86, 0x00},  {seat_stop_table, 88, 0x00},  {seat_stop_table, 89, 0x00},
    {seat_stop_table, 90, 0x00},  {seat_stop_table, 92, 0x00},  {seat_stop_table, 93, 0x00},
    {seat_stop_table, 94, 0x00},  {seat_stop_table, 96, 0x00},  {seat_stop_table, 97, 0x00},
    {seat_stop_table, 98, 0x00},  {seat_stop_table, 100, 0x00}, {seat_stop_table, 101, 0x00},
    {seat_stop_table, 102, 0x00}, {seat_stop_table, 104, 0x00}, {seat_stop_table, 105, 0x00},
    {seat_stop_table, 106, 0x00}, {seat_stop_table, 108, 0x00}, {seat_stop_table, 109, 0x00},
    {seat_stop_table, 110, 0x00}, {seat_stop_table, 112, 0x00}, {seat_stop_table, 113, 0x00},
    {seat_stop_table, 114, 0x00}, {seat_stop_table, 116, 0x00}, {seat_stop_table, 117, 0x00},
    {seat_stop_table, 118, 0x00}, {seat_stop_table, 120, 0x00}, {seat_stop_table, 121, 0x00},
    {seat_stop_table, 122, 0x00}, {seat_stop_table, 124, 0x00}, {seat_stop_table, 125, 0x00},
    {seat_stop_table, 126, 0x00}, {seat_stop_table, 128, 0x00}, {seat_stop_table, 129, 0x00},
    {seat_stop_table, 130, 0x00}, {seat_stop_table, 132, 0x00}, {seat_stop_table, 133, 0x00},
    {seat_stop_table, 134, 0x00}, {seat_stop_table, 136, 0x00}, {seat_stop_table, 137, 0x00},
    {seat_stop_table, 138, 0x00}, {seat_stop_table, 140, 0x00}, {seat_stop_table, 141, 0x00},
    {seat_stop_table, 142, 0x00}, {seat_stop_table, 144, 0x00}, {seat_stop_table, 145, 0x00},
    {seat_stop_table, 146, 0x00}, {seat_stop_table, 148, 0x00}, {seat_stop_table, 149, 0x00},
    {seat_stop_table, 150, 0x00}, {seat_stop_table, 152, 0x00}, {seat_stop_table, 153, 0x00},
    {seat_stop_table, 154, 0x00}, {seat_stop_table, 156, 0x00}, {seat_stop_table, 157, 0x00},
    {seat_stop_table, 158, 0x00}, {seat_stop_table, 160, 0x00}, {seat_stop_table, 161, 0x00},
    {seat_stop_table, 162, 0x00}, {seat_stop_table, 164, 0x00}, {seat_stop_table, 165, 0x00},
    {seat_stop_table, 166, 0x00}, {seat_stop_table, 168, 0x00}, {seat_stop_table, 169, 0x00},
    {seat_stop_table, 170, 0x00}, {seat_stop_table, 172, 0x00}, {seat_stop_table, 173, 0x00},
    {seat_stop_table, 174, 0x00}, {seat_stop_table, 176, 0x00}, {seat_stop_table, 177, 0x00},
    {seat_stop_table, 178, 0x00}, {seat_stop_table, 180, 0x00}, {seat_stop_table, 181, 0x00},
    {seat_stop_table, 182, 0x00}, {seat_stop_table, 184, 0x00}, {seat_stop_table, 185, 0x00},
    {seat_stop_table, 186, 0x00}, {seat_stop_table, 188, 0x00}, {seat_stop_table, 189, 0x00},
    {seat_stop_table, 190, 0x00}, {seat_stop_table, 192, 0x00}, {seat_stop_table, 193, 0x00},
    {seat_stop_table, 194, 0x00}, {seat_stop_table, 196, 0x00}, {seat_stop_table, 197, 0x00},
    {seat_stop_table, 198, 0x00}, {seat_stop_table, 200, 0x00}, {seat_stop_table, 201, 0x00},
    {seat_stop_table, 202, 0x00}, {seat_stop_table, 204, 0x00}, {seat_stop_table, 205, 0x00},
    {seat_stop_table, 206, 0x00}, {seat_stop_table, 208, 0x00}, {seat_stop_table, 209, 0x00},
    {seat_stop_table, 210, 0x00}, {seat_stop_table, 212, 0x00}, {seat_stop_table, 213, 0x00},
    {seat_stop_table, 214, 0x00}, {seat_stop_table, 216, 0x00}, {seat_stop_table, 217, 0x00},
    {seat_stop_table, 218, 0x00}, {seat_stop_table, 220, 0x00}, {seat_stop_table, 221, 0x00},
    {seat_stop_table, 222, 0x00}, {seat_stop_table, 224, 0x00}, {seat_stop_table, 225, 0x00},
    {seat_stop_table, 226, 0x00}, {seat_stop_table, 228, 0x00}, {seat_stop_table, 229, 0x00},
    {seat_stop_table, 230, 0x00}, {seat_stop_table, 232, 0x00}, {seat_stop_table, 233, 0x00},
    {seat_stop_table, 234, 0x00}, {seat_stop_table, 236, 0x00}, {seat_stop_table, 237, 0x00},
    {seat_stop_table, 238, 0x00}, {seat_stop_table, 240, 0x00}, {seat_stop_table, 241, 0x00},
    {seat_stop_table, 242, 0x00}, {seat_stop_table, 244, 0x00}, {seat_stop_table, 245, 0x00},
    {seat_stop_table, 246, 0x00}, {seat_stop_table, 248, 0x00}, {seat_stop_table, 249, 0x00},
    {seat_stop_table, 250, 0x00}, {seat_stop_table, 252, 0x00}, {seat_stop_table, 253, 0x00},
    {seat_stop_table, 254, 0x00}, {seat_stop_table, 256, 0x00}, {seat_stop_table, 257, 0x00},
    {seat_stop_table, 258, 0x00}, {seat_stop_table, 260, 0x00}, {seat_stop_table, 261, 0x00},
    {seat_stop_table, 262, 0x00}, {seat_stop_table, 264, 0x00}, {seat_stop_table, 265, 0x00},
    {seat_stop_table, 266, 0x00}, {seat_stop_table, 268, 0x00}, {seat_stop_table, 269, 0x00},
    {seat_stop_table, 270, 0x00}, {seat_stop_table, 272, 0x00}, {seat_stop_table, 273, 0x00},
    {seat_stop_table, 274, 0x00}, {seat_stop_table, 276, 0x00}, {seat_stop_table, 278, 0x00},
    {seat_stop_table, 280, 0x00}, {seat_stop_table, 281, 0x00}, {seat_stop_table, 282, 0x00},
    {seat_stop_table, 284, 0x00}, {seat_stop_table, 285, 0x00}, {seat_stop_table, 286, 0x00},
    {seat_stop_table, 288, 0x00}, {seat_stop_table, 289, 0x00}, {seat_stop_table, 290, 0x00},
    {seat_stop_table, 292, 0x00}, {seat_stop_table, 293, 0x00}, {seat_stop_table, 294, 0x00},
    {seat_stop_table, 296, 0x00}, {seat_stop_table, 297, 0x00}, {seat_stop_table, 298, 0x00},
    {seat_stop_table, 300, 0x00}, {seat_stop_table, 301, 0x00}, {seat_stop_table, 302, 0x00},
    {seat_stop_table, 304, 0x00}, {seat_stop_table, 305, 0x00}, {seat_stop_table, 306, 0x00},
    {seat_stop_table, 308, 0x00}, {seat_stop_table, 309, 0x00}, {seat_stop_table, 310, 0x00},
    {seat_stop_table, 312, 0x00}, {seat_stop_table, 313, 0x00}, {seat_stop_table, 314, 0x00},
    {seat_stop_table, 316, 0x00}, {seat_stop_table, 317, 0x00}, {seat_stop_table, 318, 0x00},
    {seat_stop_table, 320, 0x00}, {seat_stop_table, 321, 0x00}, {seat_stop_table, 322, 0x00},
    {seat_stop_table, 324, 0x00}, {seat_stop_table, 325, 0x00}, {seat_stop_table, 326, 0x00},
    {seat_stop_table, 328, 0x00}, {seat_stop_table, 329, 0x00}, {seat_stop_table, 330, 0x00},
    {seat_stop_table, 332, 0x00}, {seat_stop_table, 333, 0x00}, {seat_stop_table, 334, 0x00},
    {seat_stop_table, 336, 0x00}, {seat_stop_table, 337, 0x00}, {seat_stop_table, 338, 0x00},
    {seat_stop_table, 340, 0x00}, {seat_stop_table, 341, 0x00}, {seat_stop_table, 342, 0x00},
    {seat_stop_table, 344, 0x00}, {seat_stop_table, 345, 0x00}, {seat_stop_table, 346, 0x00},
    {seat_stop_table, 348, 0x00}, {seat_stop_table, 349, 0x00}, {seat_stop_table, 350, 0x00},
    {seat_stop_table, 352, 0x00}, {seat_stop_table, 353, 0x00}, {seat_stop_table, 354, 0x00},
    {seat_stop_table, 356, 0x00}, {seat_stop_table, 357, 0x00}, {seat_stop_table, 358, 0x00},
    {seat_stop_table, 360, 0x00}, {seat_stop_table, 361, 0x00}, {seat_stop_table, 362, 0x00},
    {seat_stop_table, 364, 0x00}, {seat_stop_table, 365, 0x00}, {seat_stop_table, 366, 0x00},
    {seat_stop_table, 368, 0x00}, {seat_stop_table, 369, 0x00}, {seat_stop_table, 370, 0x00},
    {seat_stop_table, 372, 0x00}, {seat_stop_table, 373, 0x00}, {seat_stop_table, 374, 0x00},
    {seat_stop_table, 376, 0x00}, {seat_stop_table, 377, 0x00}, {seat_stop_table, 378, 0x00},
    {seat_stop_table, 380, 0x00}, {seat_stop_table, 381, 0x00}, {seat_stop_table, 382, 0x00},
    {seat_stop_table, 384, 0x00}, {seat_stop_table, 385, 0x00}, {seat_stop_table, 386, 0x00},
    {seat_stop_table, 388, 0x00}, {seat_stop_table, 389, 0x00}, {seat_stop_table, 390, 0x00},
    {seat_stop_table, 392, 0x00}, {seat_stop_table, 393, 0x00}, {seat_stop_table, 394, 0x00},
    {seat_stop_table, 396, 0x00}, {seat_stop_table, 397, 0x00}, {seat_stop_table, 398, 0x00},
    {seat_stop_table, 400, 0x00}, {seat_stop_table, 401, 0x00}, {seat_stop_table, 402, 0x00},
    {seat_stop_table, 404, 0x00}, {seat_stop_table, 405, 0x00}, {seat_stop_table, 406, 0x00},
    {seat_stop_table, 408, 0x00}, {seat_stop_table, 409, 0x00}, {seat_stop_table, 410, 0x00},
    {seat_stop_table, 412, 0x00}, {seat_stop_table, 17, 0x00},  {seat_stop_table, 18, 0x00},
    {seat_stop_table, 20, 0x00},  {seat_stop_table, 414, 0x00}, {seat_stop_table, 416, 0x00},
};

enum SeatStopCalled : uint8_t { seat_stop_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatStopCall {
    SeatStopCalled called{};
    uint8_t argument_count{};
    SeatStopRef arguments[2]{};
    SeatStopRef result{};
};

inline constexpr SeatStopCall seat_stop_calls[] = {
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 0}, {-1, 1}}, {seat_stop_nodes, 0}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 20}, {-1, 1}}, {seat_stop_nodes, 20}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 40}, {-1, 1}}, {seat_stop_nodes, 40}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 60}, {-1, 1}}, {seat_stop_nodes, 60}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 80}, {-1, 1}}, {seat_stop_nodes, 80}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 100}, {-1, 1}}, {seat_stop_nodes, 100}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 120}, {-1, 1}}, {seat_stop_nodes, 120}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 140}, {-1, 1}}, {seat_stop_nodes, 140}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 160}, {-1, 1}}, {seat_stop_nodes, 160}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 180}, {-1, 1}}, {seat_stop_nodes, 180}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 200}, {-1, 1}}, {seat_stop_nodes, 200}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 220}, {-1, 1}}, {seat_stop_nodes, 220}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 240}, {-1, 1}}, {seat_stop_nodes, 240}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 260}, {-1, 1}}, {seat_stop_nodes, 260}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 280}, {-1, 1}}, {seat_stop_nodes, 280}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 300}, {-1, 1}}, {seat_stop_nodes, 300}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 320}, {-1, 1}}, {seat_stop_nodes, 320}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 340}, {-1, 1}}, {seat_stop_nodes, 340}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 360}, {-1, 1}}, {seat_stop_nodes, 360}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 380}, {-1, 1}}, {seat_stop_nodes, 380}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 400}, {-1, 1}}, {seat_stop_nodes, 400}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 420}, {-1, 1}}, {seat_stop_nodes, 420}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 440}, {-1, 1}}, {seat_stop_nodes, 440}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 460}, {-1, 1}}, {seat_stop_nodes, 460}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 480}, {-1, 1}}, {seat_stop_nodes, 480}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 500}, {-1, 1}}, {seat_stop_nodes, 500}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 520}, {-1, 1}}, {seat_stop_nodes, 520}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 540}, {-1, 1}}, {seat_stop_nodes, 540}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 560}, {-1, 1}}, {seat_stop_nodes, 560}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 580}, {-1, 1}}, {seat_stop_nodes, 580}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 600}, {-1, 1}}, {seat_stop_nodes, 600}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 620}, {-1, 1}}, {seat_stop_nodes, 620}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 640}, {-1, 1}}, {seat_stop_nodes, 640}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 660}, {-1, 1}}, {seat_stop_nodes, 660}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 680}, {-1, 1}}, {seat_stop_nodes, 680}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 700}, {-1, 1}}, {seat_stop_nodes, 700}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 720}, {-1, 1}}, {seat_stop_nodes, 720}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 740}, {-1, 1}}, {seat_stop_nodes, 740}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 760}, {-1, 1}}, {seat_stop_nodes, 760}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 780}, {-1, 1}}, {seat_stop_nodes, 780}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 800}, {-1, 1}}, {seat_stop_nodes, 800}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 820}, {-1, 1}}, {seat_stop_nodes, 820}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 840}, {-1, 1}}, {seat_stop_nodes, 840}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 860}, {-1, 1}}, {seat_stop_nodes, 860}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 880}, {-1, 1}}, {seat_stop_nodes, 880}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 900}, {-1, 1}}, {seat_stop_nodes, 900}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 920}, {-1, 1}}, {seat_stop_nodes, 920}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 940}, {-1, 1}}, {seat_stop_nodes, 940}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 960}, {-1, 1}}, {seat_stop_nodes, 960}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 980}, {-1, 1}}, {seat_stop_nodes, 980}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1000}, {-1, 1}}, {seat_stop_nodes, 1000}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1020}, {-1, 1}}, {seat_stop_nodes, 1020}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1040}, {-1, 1}}, {seat_stop_nodes, 1040}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1060}, {-1, 1}}, {seat_stop_nodes, 1060}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1080}, {-1, 1}}, {seat_stop_nodes, 1080}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1100}, {-1, 1}}, {seat_stop_nodes, 1100}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1120}, {-1, 1}}, {seat_stop_nodes, 1120}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1140}, {-1, 1}}, {seat_stop_nodes, 1140}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1160}, {-1, 1}}, {seat_stop_nodes, 1160}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1180}, {-1, 1}}, {seat_stop_nodes, 1180}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1200}, {-1, 1}}, {seat_stop_nodes, 1200}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1220}, {-1, 1}}, {seat_stop_nodes, 1220}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1240}, {-1, 1}}, {seat_stop_nodes, 1240}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1260}, {-1, 1}}, {seat_stop_nodes, 1260}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1280}, {-1, 1}}, {seat_stop_nodes, 1280}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1300}, {-1, 1}}, {seat_stop_nodes, 1300}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1320}, {-1, 1}}, {seat_stop_nodes, 1320}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1340}, {-1, 1}}, {seat_stop_nodes, 1340}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1360}, {-1, 1}}, {seat_stop_nodes, 1360}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1380}, {-1, 1}}, {seat_stop_nodes, 1380}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1400}, {-1, 1}}, {seat_stop_nodes, 1400}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1420}, {-1, 1}}, {seat_stop_nodes, 1420}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1440}, {-1, 1}}, {seat_stop_nodes, 1440}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1460}, {-1, 1}}, {seat_stop_nodes, 1460}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1480}, {-1, 1}}, {seat_stop_nodes, 1480}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1500}, {-1, 1}}, {seat_stop_nodes, 1500}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1520}, {-1, 1}}, {seat_stop_nodes, 1520}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1540}, {-1, 1}}, {seat_stop_nodes, 1540}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1560}, {-1, 1}}, {seat_stop_nodes, 1560}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1580}, {-1, 1}}, {seat_stop_nodes, 1580}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1600}, {-1, 1}}, {seat_stop_nodes, 1600}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1620}, {-1, 1}}, {seat_stop_nodes, 1620}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1640}, {-1, 1}}, {seat_stop_nodes, 1640}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1660}, {-1, 1}}, {seat_stop_nodes, 1660}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1680}, {-1, 1}}, {seat_stop_nodes, 1680}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1700}, {-1, 1}}, {seat_stop_nodes, 1700}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1720}, {-1, 1}}, {seat_stop_nodes, 1720}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1740}, {-1, 1}}, {seat_stop_nodes, 1740}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1760}, {-1, 1}}, {seat_stop_nodes, 1760}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1780}, {-1, 1}}, {seat_stop_nodes, 1780}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1800}, {-1, 1}}, {seat_stop_nodes, 1800}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1820}, {-1, 1}}, {seat_stop_nodes, 1820}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1840}, {-1, 1}}, {seat_stop_nodes, 1840}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1860}, {-1, 1}}, {seat_stop_nodes, 1860}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1880}, {-1, 1}}, {seat_stop_nodes, 1880}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1900}, {-1, 1}}, {seat_stop_nodes, 1900}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1920}, {-1, 1}}, {seat_stop_nodes, 1920}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 1940}, {-1, 1}}, {seat_stop_nodes, 1940}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 20}, {-1, 1}}, {seat_stop_nodes, 20}},
    {seat_stop_calls_release, 2, {{seat_stop_nodes, 0}, {-1, 1}}, {seat_stop_nodes, 0}},
};

// End of reference cases pyyhxwhytx.
// Reference cases, generated: set zqmvwhqyyn, 9 cases. Do not edit by hand.
enum SquadSlotBuffer : int8_t { squad_slot_helper };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadSlotCase {
    SquadSlotRef self{};
    int32_t index{};
    uint32_t helper_state{};
    uint32_t result{};
};

inline constexpr SquadSlotCase squad_slot_cases[] = {
    {{squad_slot_helper, 0}, (-2147483647 - 1), 36984440u, 36984452u},
    {{squad_slot_helper, 0}, -1, 36984440u, 36984452u},
    {{squad_slot_helper, 0}, 0, 36984440u, 36984452u},
    {{squad_slot_helper, 0}, 1, 36984440u, 36984456u},
    {{squad_slot_helper, 0}, 3, 36984440u, 36984464u},
    {{squad_slot_helper, 0}, 7, 4294967280u, 24u},
    {{squad_slot_helper, 0}, 8, 36984440u, 36984452u},
    {{squad_slot_helper, 0}, 9, 36984440u, 36984452u},
    {{squad_slot_helper, 0}, 2147483647, 36984440u, 36984452u},
};

// End of reference cases zqmvwhqyyn.
// Reference cases, generated: set xvmpzqkymk, 1 case. Do not edit by hand.
enum SquadCallBuffer : int8_t {
    squad_call_helper,
    squad_call_state,
    squad_call_members,
    squad_call_unit,
    squad_call_position
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadCallRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadCallCase {
    SquadCallRef self{};
    SquadCallRef point{};
    SquadCallRef helper_state{};
    SquadCallRef state_begin{};
    SquadCallRef state_end{};
    SquadCallRef members_first{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    /// Index into squad_call_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadCallCase squad_call_cases[] = {
    {{squad_call_helper, 0},
     {squad_call_position, 0},
     {squad_call_state, 0},
     {squad_call_members, 0},
     {squad_call_members, 4},
     {squad_call_unit, 0},
     0u,
     284280,
     -344865,
     703710,
     0,
     1},
};

enum SquadCallCalled : uint8_t { squad_call_calls_average };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadCallCall {
    SquadCallCalled called{};
    uint8_t argument_count{};
    SquadCallRef arguments[3]{};
    SquadCallRef result{};
};

inline constexpr SquadCallCall squad_call_calls[] = {
    {squad_call_calls_average,
     3,
     {{squad_call_helper, 0}, {squad_call_position, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases xvmpzqkymk.
// Reference cases, generated: set mrshqntjwy, 2 cases. Do not edit by hand.
enum SquadAverageBuffer : int8_t {
    squad_average_helper,
    squad_average_state,
    squad_average_members,
    squad_average_unit,
    squad_average_position
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadAverageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadAverageCase {
    SquadAverageRef self{};
    SquadAverageRef point{};
    SquadAverageRef helper_state{};
    SquadAverageRef state_begin{};
    SquadAverageRef state_end{};
    SquadAverageRef members_first{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    /// Index into squad_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_average_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadAverageCase squad_average_cases[] = {
    {{squad_average_helper, 0},
     {squad_average_position, 0},
     {squad_average_state, 0},
     {squad_average_members, 0},
     {squad_average_members, 4},
     {squad_average_unit, 0},
     16777216u,
     284280,
     -344865,
     703710,
     0,
     12,
     0,
     1},
    {{squad_average_helper, 0},
     {squad_average_position, 0},
     {squad_average_state, 0},
     {squad_average_members, 0},
     {squad_average_members, 4},
     {squad_average_unit, 0},
     0u,
     284280,
     -344865,
     703710,
     12,
     0,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SquadAverageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SquadAverageChange squad_average_changes[] = {
    {squad_average_position, 0, 0x00},
    {squad_average_position, 1, 0x00},
    {squad_average_position, 2, 0x04},
    {squad_average_position, 3, 0x00},
    {squad_average_position, 4, 0x00},
    {squad_average_position, 5, 0x00},
    {squad_average_position, 6, 0xfa},
    {squad_average_position, 7, 0xff},
    {squad_average_position, 8, 0x00},
    {squad_average_position, 9, 0x00},
    {squad_average_position, 10, 0x0a},
    {squad_average_position, 11, 0x00},
};

enum SquadAverageCalled : uint8_t { squad_average_calls_category };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadAverageCall {
    SquadAverageCalled called{};
    uint8_t argument_count{};
    SquadAverageRef arguments[2]{};
    SquadAverageRef result{};
};

inline constexpr SquadAverageCall squad_average_calls[] = {
    {squad_average_calls_category, 2, {{squad_average_unit, 0}, {-1, 0}}, {-1, 1}},
    {squad_average_calls_category, 2, {{squad_average_unit, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases mrshqntjwy.
// Reference cases, generated: set ktgwhvtxxy, 1 case. Do not edit by hand.
enum StoredSlotBuffer : int8_t { stored_slot_helper };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StoredSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StoredSlotCase {
    StoredSlotRef self{};
    int32_t index{};
    uint32_t helper_state{};
    uint32_t result{};
};

inline constexpr StoredSlotCase stored_slot_cases[] = {
    {{stored_slot_helper, 0}, 0, 180u, 192u},
};
// End of reference cases ktgwhvtxxy.

/// Resolves each constructor's table and state in the order the seat builds them.
struct SeatSquads {
    orders::BuildSquadTable table{};
    orders::SeatSquadStore store{};
    orders::SeatSquadBindings bindings{
        {},
        41,
        seat_start_calls_builder,
        seat_start_calls_strike,
        seat_start_calls_backup,
        seat_start_calls_vtol,
        seat_start_calls_helper
    };
    std::array<orders::SquadState, 99> states{};
    KingdomsPlayer player{};
    uint32_t seat{};
    uint32_t seen{};
    uint32_t lookups{};
    KingdomsUnit member{};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    uint32_t random_state{123};

    SeatSquads() {
        bindings.links.context = this;
        bindings.links.seat_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.seat);
            return &s.player;
        };
        bindings.links.table_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.bindings.table);
            // Every constructor asks for the table. The previous slot must
            // already hold its helper and the new slot must still be empty.
            const uint32_t count = s.store.count;
            OA_CHECK(count >= 1 && count <= 98);
            if (count != s.seen && count >= 1 && count <= 98) {
                OA_CHECK(count == s.seen + 1);
                OA_CHECK(s.table.squads[s.seen] == s.seen);
                OA_CHECK(s.table.squads[count] == 0);
                OA_CHECK(s.table.after_squads == 0);
                s.seen = count;
            }
            return &s.table;
        };
        bindings.links.state_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            const uint32_t offset = ref - s.player.squads;
            OA_CHECK(offset % 196 == 0);
            if (s.seen < 98)
                OA_CHECK(offset / 196 == s.store.count);
            return &s.states.at(offset / 196);
        };
        bindings.links.squad_at = [](void* context, uint32_t ref) -> orders::BuildSquad* {
            auto& s = *static_cast<SeatSquads*>(context);
            if (!ref)
                return nullptr;
            return &s.store.helpers.at(ref - s.store.first);
        };
        bindings.links.list_entry = [](void* context, uint32_t ref) -> uint32_t {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.states[1].units_begin);
            ++s.lookups;
            return squad_average_unit;
        };
        bindings.links.unit_at = [](void* context, uint32_t ref) {
            OA_CHECK(ref == squad_average_unit);
            return &static_cast<SeatSquads*>(context)->member;
        };
        for (int32_t i = 1; i <= 98; ++i)
            states[i].number = i;
    }

    orders::BuildSquadTable& start(const SeatStartCase& c) {
        player.index = c.player_index;
        player.status = c.player_status;
        player.occupied = c.player_occupied;
        player.squads = c.player_squads;
        player.units_end = c.player_units_end;
        seat = c.player_ref;
        return orders::sim_init_seat_orders(
            table, seat, player, store, *game, random_state, bindings
        );
    }
};

/// Checks the allocation, kind, table, state and extra arguments of each constructor.
void check_squad_start() {
    std::array<uint8_t, 423> initial{};
    initial.fill(0xa5);
    for (const auto& c : seat_start_cases) {
        SeatSquads s;
        s.table = std::bit_cast<orders::BuildSquadTable>(initial);
        auto expected = s.table;
        apply_small_changes(expected, c, seat_start_changes, seat_start_table);
        if (c.first_change == 0)
            initial = std::bit_cast<decltype(initial)>(expected);
        auto& result = s.start(c);
        OA_CHECK(
            &result == &s.table && c.result.buffer == seat_start_table && c.result.offset == 0
        );
        OA_CHECK(result.order_countdown == expected.order_countdown);
        OA_CHECK(result.after_countdown == expected.after_countdown);
        OA_CHECK(std::memcmp(&expected, &result, sizeof expected) == 0);
        OA_CHECK(s.seen == 98 && s.store.count == 98 && s.store.helpers.size() == 98);
        OA_CHECK(c.call_count == 196);
        for (uint32_t i = 0; i < c.call_count; i += 2) {
            const auto& alloc = seat_start_calls[c.first_call + i];
            const auto& call = seat_start_calls[c.first_call + i + 1];
            const auto slot = i / 2 + 1;
            const auto& node = s.store.helpers.at(i / 2);
            const auto& state = s.states.at(slot);
            OA_CHECK(alloc.called == seat_start_calls_allocate && alloc.argument_count == 1);
            OA_CHECK(alloc.arguments[0].offset == static_cast<int64_t>(sizeof node));
            OA_CHECK(alloc.result.offset == result.squads[slot]);
            OA_CHECK(call.arguments[0].offset == alloc.result.offset);
            OA_CHECK(call.result.offset == result.squads[slot]);
            OA_CHECK(node.operations == call.called);
            OA_CHECK(
                call.arguments[1].buffer == c.table_ref.buffer && call.arguments[1].offset == 0
            );
            OA_CHECK(node.table == s.bindings.table && node.state == call.arguments[2].offset);
            OA_CHECK(node.seat_index == c.player_index && node.wake_tick == 0);
            if (call.argument_count > 3)
                OA_CHECK(state.values[0] == call.arguments[3].offset);
            if (call.argument_count > 4)
                OA_CHECK(state.values[1] == call.arguments[4].offset);
        }
    }
}

/// Checks release order on a full seat and on the two end slots alone.
void check_squad_stop() {
    for (const auto& c : seat_stop_cases) {
        SeatSquads s;
        s.store.count = c.call_count;
        for (uint32_t i = 0; i < 99; ++i)
            s.table.squads[i] = c.table_slots[i];
        s.table.after_squads = c.table_slots[99];
        auto expected = s.table;
        apply_small_changes(expected, c, seat_stop_changes, seat_stop_table);

        struct Releases {
            const SeatStopCase& input;
            SeatSquads& seat;
            uint32_t calls{};
        } releases{c, s};

        s.bindings.links.context = &releases;
        s.bindings.links.squad_at = [](void* context, uint32_t token) -> orders::BuildSquad* {
            auto& log = *static_cast<Releases*>(context);
            OA_CHECK(log.calls < log.input.call_count);
            if (log.calls >= log.input.call_count)
                return nullptr;
            const auto& call = seat_stop_calls[log.input.first_call + log.calls++];
            OA_CHECK(call.called == seat_stop_calls_release && call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == seat_stop_nodes && call.arguments[1].offset == 1);
            // The first full table slot gives the base token for both cases.
            const uint32_t offset = token - seat_stop_cases[0].table_slots[1];
            OA_CHECK(offset == call.arguments[0].offset && offset == call.result.offset);
            return &log.seat.store.helpers.at(offset / 20);
        };
        orders::sim_free_seat_orders(s.table, s.store, s.bindings);
        OA_CHECK(std::memcmp(&expected, &s.table, sizeof expected) == 0);
        OA_CHECK(releases.calls == c.call_count && s.store.count == 0);
        for (uint32_t i = 0; i < c.call_count; ++i)
            OA_CHECK(s.store.helpers.at(i).operations == s.bindings.helper);
    }
}

/// Runs the first allocated helper on the seat's recorded member list.
struct SquadPosition {
    SeatSquads seat{};
    std::array<int32_t, 3> out{};

    template <typename Case>
    void run(const Case& c) {
        auto& table = seat.start(seat_start_cases[0]);
        orders::BuilderSquadHooks hooks{};
        hooks.links = seat.bindings.links;
        auto& links = hooks.links;
        OA_CHECK(links.squad_at(links.context, table.squads[0]) == nullptr);
        auto* helper = links.squad_at(links.context, table.squads[1]);
        OA_CHECK(helper == &seat.store.helpers[0]);
        auto* state = links.state_at(links.context, helper->state);
        OA_CHECK(state == &seat.states[1]);
        for (const auto& slot : stored_slot_cases) {
            OA_CHECK(helper->state == slot.helper_state);
            OA_CHECK(orders::sim_order_dword_slot(*helper, slot.index) == slot.result);
        }
        state->units_begin = 16 + static_cast<uint32_t>(c.state_begin.offset);
        state->units_end = 16 + static_cast<uint32_t>(c.state_end.offset);
        seat.member.flags = c.unit_flags;
        seat.member.pos_x = c.unit_x;
        seat.member.pos_y = c.unit_y;
        seat.member.pos_z = c.unit_z;
        out.fill(static_cast<int32_t>(0xa5a5a5a5u));
        orders::sim_call_order_zero(*helper, out.data(), hooks);
    }
};

void check_seat_squads() {
    check_squad_start();
    check_squad_stop();
    for (const auto& c : squad_slot_cases) {
        orders::BuildSquad helper{};
        helper.state = c.helper_state;
        OA_CHECK(orders::sim_order_dword_slot(helper, c.index) == c.result);
    }
    for (const auto& c : squad_call_cases) {
        SquadPosition s;
        s.run(c);
        OA_CHECK(s.seat.lookups == c.call_count);
        const auto& call = squad_call_calls[c.first_call];
        OA_CHECK(call.called == squad_call_calls_average && call.argument_count == 3);
        OA_CHECK(
            call.arguments[0].buffer == c.self.buffer && call.arguments[1].buffer == c.point.buffer
        );
        OA_CHECK(call.arguments[2].offset == 0);
        for (int32_t coordinate : s.out)
            OA_CHECK(coordinate == static_cast<int32_t>(0xa5a5a5a5u));
    }
    for (const auto& c : squad_average_cases) {
        SquadPosition s;
        s.run(c);
        OA_CHECK(s.seat.lookups == c.call_count);
        const auto& call = squad_average_calls[c.first_call];
        OA_CHECK(
            call.arguments[0].buffer == c.members_first.buffer && call.arguments[1].offset == 0
        );
        std::array<int32_t, 3> expected{};
        expected.fill(static_cast<int32_t>(0xa5a5a5a5u));
        apply_small_changes(expected, c, squad_average_changes, squad_average_position);
        OA_CHECK(s.out == expected);
    }
}

#ifndef _WIN32
void abort_squads() {
    SeatSquads s;
    s.store.count = 98;
    s.start(seat_start_cases[0]);
}
#endif

// clang-format off
// Reference cases, generated: set twtskznmhg, 2 cases. Do not edit by hand.
enum FlightEffectsBuffer : int8_t { flight_effects_subject, flight_effects_worker, flight_effects_order, flight_effects_store, flight_effects_builder, flight_effects_built, flight_effects_player, flight_effects_pool, flight_effects_world, flight_effects_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlightEffectsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlightEffectsCase {
    const char* name{};
    FlightEffectsRef unit_arg{};
    FlightEffectsRef order_arg{};
    uint32_t reason{};
    uint8_t order_state{};
    uint32_t order_bound{};
    uint16_t motion_flags{};
    FlightEffectsRef current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into flight_effects_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_effects_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlightEffectsCase flight_effects_cases[] = {
    {"begin", {flight_effects_worker, 0}, {flight_effects_order, 0}, 0u, 0u, 553862503u, 5u, {flight_effects_world, 0}, 5u, 1, false, 0, 0, 1, 0, 6},
    {"rise", {flight_effects_worker, 0}, {flight_effects_order, 0}, 0u, 1u, 553862503u, 5u, {flight_effects_world, 0}, 5u, 1, false, 0, 1, 20, 6, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlightEffectsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlightEffectsChange flight_effects_changes[] = {
    {flight_effects_motion, 54, 0x06},
    {flight_effects_order, 6, 0x00},
    {flight_effects_order, 7, 0x07},
    {flight_effects_order, 36, 0x38},
    {flight_effects_order, 86, 0x00},
    {flight_effects_store, 0, 0x10},
    {flight_effects_store, 1, 0xfb},
    {flight_effects_store, 2, 0xba},
    {flight_effects_store, 5, 0x14},
    {flight_effects_store, 7, 0x38},
    {flight_effects_store, 8, 0x30},
    {flight_effects_store, 10, 0x0e},
    {flight_effects_store, 16, 0xff},
    {flight_effects_store, 17, 0xff},
    {flight_effects_store, 18, 0x67},
    {flight_effects_store, 19, 0x45},
    {flight_effects_store, 20, 0x03},
    {flight_effects_store, 21, 0x21},
    {flight_effects_store, 40, 0x38},
    {flight_effects_store, 42, 0x29},
    {flight_effects_store, 48, 0xa0},
};
enum FlightEffectsCalled : uint8_t { flight_effects_calls_activity, flight_effects_calls_alloc, flight_effects_calls_attach_goal, flight_effects_calls_start_line, flight_effects_calls_clear_weapons, flight_effects_calls_post, flight_effects_calls_make_link };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlightEffectsCall {
    FlightEffectsCalled called{};
    uint8_t argument_count{};
    FlightEffectsRef arguments[4]{};
    FlightEffectsRef result{};
};
inline constexpr FlightEffectsCall flight_effects_calls[] = {
    {flight_effects_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {flight_effects_calls_clear_weapons, 2, {{flight_effects_worker, 0}, {-1, 3}}, {-1, 0}},
    {flight_effects_calls_activity, 3, {{flight_effects_worker, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {flight_effects_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {flight_effects_calls_post, 2, {{flight_effects_worker, 0}, {-3, 0}}, {-1, 0}},
    {flight_effects_calls_activity, 3, {{flight_effects_worker, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {flight_effects_calls_alloc, 1, {{-1, 54}}, {flight_effects_store, 0}},
    {flight_effects_calls_make_link, 3, {{flight_effects_store, 22}, {-1, 0}, {-1, 0}}, {flight_effects_store, 22}},
    {flight_effects_calls_attach_goal, 2, {{flight_effects_order, 0}, {flight_effects_store, 0}}, {-1, 0}},
};
// End of reference cases twtskznmhg.
// clang-format on

/// Captures the calls at the flight order's boundaries. Orders and activity
/// changes go through the match queue, including script and seat lookups.
struct Rig {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit units[2]{};
    KingdomsUnit& unit = units[0];
    KingdomsUnit& subject = units[1];
    KingdomsUnitDef builder_def{}, built_def{};
    KingdomsPlayer player{};
    KingdomsPlayerPool pool{};
    KingdomsOrder order{}, made[4]{};
    uint8_t order_used[4]{}, goal_used[4]{};
    uint8_t storage[4 * orders::goal_slot_bytes]{};
    orders::OrderStore orders_store{made, order_used, 4, 0};
    orders::GoalStore goals{storage, goal_used, 4, 0};
    orders::IssueOrderHooks activity_hooks{};
    orders::ScriptKind script{};
    SeatEnv env{};
    uint32_t random_state = 1;
    std::vector<std::string_view> trace;
    int says{}, activities{}, weapons{}, flights{}, lines{}, follows{}, cells{}, places{};
    int rebinds{}, adjusts{}, blocked{}, reports{}, advances{}, repairs{}, sparks{};
    int goals_made{}, attached{};
    std::string said[4]{};
    movement::Motion motion{};
    std::string played{}, posted{};
    std::vector<FlightEffectsCalled> effects;
    int32_t activity_code[4]{}, activity_value[4]{};
    int32_t weapon_mode = -1;
    uint32_t line_script{};
    int32_t line_a{}, line_b{};
    int32_t follow_limit{}, follow_result = 1;
    uint32_t cell_packed[4]{};
    int32_t cell_zero[4]{}, cell_mark[4]{}, cell_which[4]{}, cell_answer[4]{1, 1, 1, 1};
    uint8_t place_seat{}, blocked_seat{}, report_seat{};
    uint16_t place_type{}, blocked_type{}, report_type{};
    int32_t place_x{}, place_y{}, place_z{}, place_tail[5]{};
    uint32_t place_result{}, rebound{}, reported_count{};
    uint16_t adjusted{};
    uint32_t blocked_count_result = 3;
    int32_t report_result{}, advance_result = 1;
    float advanced{}, repaired{};
    int32_t repair_tail{};
    uint32_t spark_machine[4]{};
    int32_t spark_code[4]{}, spark_tail[4]{};
    CellPoint goal_pos{}, site{};
    VtolGoal planted{};
    uint32_t attach_flags{}, goal_token{};
    uint8_t script_word = 1;
    std::string script_name{}, line_name{};
    int32_t repair_ok = 1;
    int32_t built_index = -1;

    int32_t build(uint32_t reason) {
        before_activity = unit.activity;
        return orders::sim_order_vtol_build(unit, order, reason, *game, env);
    }

    int32_t repair(uint32_t reason) {
        before_activity = unit.activity;
        return orders::sim_order_vtol_repair(unit, order, reason, *game, env);
    }

    static Rig& self(void* context) { return *static_cast<Rig*>(context); }

    Rig() {
        order.bound = 0x21034567;
        motion.flags = 5;
        unit.def = 1;
        subject.def = 2;
        unit.seat = 7;
        builder_def.build_distance = 7;
        built_def.max_damage = 100;
        built_def.footprint_x = 1;
        built_def.footprint_z = 4;
        player.occupied = 1;
        player.status = 2;
        player.float_object = 9;
        game->players[3].units_live = 1;
        game->unit_defs = 4;
        unit.script = 6;
        unit.script_machine = 11;
        subject.script_machine = 12;
        env.random_state = &random_state;
        game->unit_array_begin = 1;
        env.queue.game = game.get();
        env.queue.units = units;
        env.queue.unit_count = 2;
        env.queue.orders = &orders_store;
        env.queue.goals = &goals;
        env.queue.activity_hooks = &activity_hooks;
        auto& q = env.queue.hooks;
        q.context = this;
        q.player_from_ref = [](void* c, uint32_t ref) {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.seat || ref == r.subject.seat);
            return &r.player;
        };
        q.script_at = [](void* c, uint8_t kind) -> const orders::ScriptKind* {
            auto& r = self(c);
            r.trace.emplace_back("script_at");
            OA_CHECK(kind == r.script_word);
            r.script.marks = r.script_name == "GETBUILT" ? 0x200u : 0;
            return &r.script;
        };
        q.find_script = [](void* c, KingdomsUnit& u, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("adjust_heading");
            OA_CHECK(&u == &r.unit && std::strcmp(name, "StartBuilding") == 0);
            return 42;
        };
        q.start_script = [](void* c,
                            KingdomsUnit& u,
                            int32_t index,
                            int32_t a,
                            int32_t b,
                            int32_t d,
                            int32_t word,
                            int32_t e,
                            int32_t f,
                            int32_t g) {
            auto& r = self(c);
            OA_CHECK(
                &u == &r.unit && index == 42 && a == 0 && b == 0 && d == 2 && e == 1 && f == 0 &&
                g == 0
            );
            r.adjusted = static_cast<uint16_t>(word);
            ++r.adjusts;
        };
        q.send_script_call = [](void* c,
                                uint32_t token,
                                int32_t index,
                                int32_t a,
                                int32_t word,
                                int32_t b,
                                int32_t d,
                                int32_t e) {
            OA_CHECK(
                token == 1 && index == 42 && a == 2 && word == self(c).adjusted && b == 1 &&
                d == 0 && e == 0
            );
        };

        activity_hooks.context = this;
        activity_hooks.start_script =
            [](void* c, uint32_t machine, const char* name, int32_t a, int32_t b) {
                OA_CHECK(
                    machine == self(c).unit.script && std::strcmp(name, "StopBuilding") == 0 &&
                    a == 0 && b == 1
                );
            };
        activity_hooks.player_from_ref = [](void* c, uint32_t ref) {
            auto& r = self(c);
            r.trace.emplace_back("activity");
            OA_CHECK(ref == r.unit.seat);
            r.activity_code[r.activities] = r.unit.activity ^ r.before_activity;
            r.activity_value[r.activities++] = (r.unit.activity & 8) != 0;
            return &r.player;
        };
        activity_hooks.send_notice = [](void* c,
                                        uint32_t destination,
                                        const orders::ActivityNotice& notice) {
            auto& r = self(c);
            OA_CHECK(destination == r.player.directplay_id && notice.activity == r.unit.activity);
        };

        auto& h = env.hooks;
        h.context = this;
        h.definition_of = [](void* c, uint32_t ref) -> const KingdomsUnitDef* {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.def || ref == r.subject.def);
            return ref == r.unit.def ? &r.builder_def : &r.built_def;
        };
        h.definition_at = [](void* c, uint32_t table, int32_t index) -> const KingdomsUnitDef* {
            auto& r = self(c);
            OA_CHECK(table == r.game->unit_defs);
            r.built_index = index;
            return &r.built_def;
        };
        h.unit_from = [](void* c, uint32_t ref) -> KingdomsUnit* {
            auto& r = self(c);
            return ref == 2 ? &r.subject : ref == 1 ? &r.unit : nullptr;
        };
        h.player_from = [](void* c, uint32_t ref) {
            OA_CHECK(ref == self(c).unit.seat);
            return &self(c).player;
        };
        h.pool_from = [](void* c, uint32_t ref) -> const KingdomsPlayerPool* {
            OA_CHECK(ref == self(c).player.float_object);
            return &self(c).pool;
        };
        h.script_id = [](void* c, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("script_id");
            r.script_name = name;
            return r.script_word;
        };
        h.follow_near = [](void* c, KingdomsUnit& u, KingdomsOrder& o, int32_t limit) {
            auto& r = self(c);
            r.trace.emplace_back("follow_near");
            OA_CHECK(&u == &r.unit && &o == &r.order);
            ++r.follows;
            r.follow_limit = limit;
            return r.follow_result;
        };
        env.goal_hooks.context = this;
        env.goal_hooks.link_make =
            [](void* c, movement::AirborneLink* link, KingdomsUnit* target, uint32_t extra) {
                auto& r = self(c);
                OA_CHECK(link != nullptr && target == nullptr && extra == 0);
                r.trace.emplace_back("construct_goal");
                r.effects.push_back(flight_effects_calls_make_link);
                ++r.goals_made;
            };
        h.attach_goal = [](void* c, KingdomsOrder& o, uint32_t token) {
            auto& r = self(c);
            r.trace.emplace_back("attach_goal");
            OA_CHECK(&o == &r.order && token > 0 && token <= 4);
            if (token > 0 && token <= 4) {
                OA_CHECK(r.goal_used[token - 1] == 1);
                std::memcpy(&r.planted, r.storage + (token - 1) * 56, sizeof r.planted);
            }
            OA_CHECK(r.goals_made == 1 && r.attached == 0);
            OA_CHECK(r.planted.owner.kind == 2 && r.planted.owner.order == o.self);
            OA_CHECK(r.planted.unit == o.bound && r.planted.piece == -1);
            OA_CHECK(r.planted.height_bias == 0 && r.planted.target == 0);
            r.goal_pos = {r.planted.position_x, r.planted.position_y, r.planted.position_z};
            r.effects.push_back(flight_effects_calls_attach_goal);
            ++r.attached;
            r.attach_flags = o.pieces;
            r.goal_token = token;
        };
        h.start_line = [](void* c, uint32_t machine, const char* name, int32_t a, int32_t b) {
            auto& r = self(c);
            r.trace.emplace_back("start_line");
            r.effects.push_back(flight_effects_calls_start_line);
            ++r.lines;
            r.line_script = machine;
            r.line_name = name;
            r.line_a = a;
            r.line_b = b;
        };
        h.motion_from = [](void* c, uint32_t ref) {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.motion && ref != 0);
            return &r.motion;
        };
        auto& ground = env.ground_hooks;
        ground.context = this;
        ground.clear_weapon_busy = [](void* c, KingdomsUnit* u, int32_t slots) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit && slots == 3);
            r.trace.emplace_back("begin_flight");
            r.effects.push_back(flight_effects_calls_clear_weapons);
            ++r.flights;
        };
        ground.toggle_activity = [](void* c, KingdomsUnit* u, int32_t kind, int32_t value) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit && kind == 1 && value == 1);
            r.effects.push_back(flight_effects_calls_activity);
        };
        ground.play_and_post =
            [](void* c, uint32_t script_ref, const char* name, int32_t a, int32_t b) {
                auto& r = self(c);
                OA_CHECK(script_ref == r.unit.script && a == 0 && b == 1);
                r.played = name;
                r.effects.push_back(flight_effects_calls_start_line);
            };
        ground.post_script_event = [](void* c, KingdomsUnit* u, const char* name) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit);
            r.posted = name;
            r.effects.push_back(flight_effects_calls_post);
        };
        env.class_hooks.context = this;
        env.class_hooks.send_activity = [](void* c, KingdomsUnit& u, int32_t kind, int32_t active) {
            auto& r = self(c);
            OA_CHECK(&u == &r.unit && kind == 1 && active == 1 && r.motion.flags == 5);
            r.effects.push_back(flight_effects_calls_activity);
        };
        h.cell_open = [](void* c,
                         const KingdomsUnitDef& def,
                         int32_t zero,
                         uint32_t cells,
                         int32_t mark,
                         int32_t which) {
            auto& r = self(c);
            r.trace.emplace_back("cell_open");
            OA_CHECK(&def == &r.built_def);
            const int at = r.cells++;
            r.cell_zero[at] = zero;
            r.cell_packed[at] = cells;
            r.cell_mark[at] = mark;
            r.cell_which[at] = which;
            return r.cell_answer[at];
        };
        h.prepare_site = [](void* c, const KingdomsUnitDef& def, CellPoint& pos) {
            auto& r = self(c);
            r.trace.emplace_back("prepare_site");
            OA_CHECK(&def == &r.built_def);
            r.site = pos;
        };
        h.place_unit = [](void* c,
                          uint8_t seat,
                          uint16_t type,
                          int32_t x,
                          int32_t y,
                          int32_t z,
                          int32_t a,
                          int32_t b,
                          int32_t d,
                          int32_t e,
                          int32_t f) {
            auto& r = self(c);
            r.trace.emplace_back("place_unit");
            ++r.places;
            r.place_seat = seat;
            r.place_type = type;
            r.place_x = x;
            r.place_y = y;
            r.place_z = z;
            OA_CHECK(x == r.site.x && y == r.site.y && z == r.site.z);
            r.place_tail[0] = a;
            r.place_tail[1] = b;
            r.place_tail[2] = d;
            r.place_tail[3] = e;
            r.place_tail[4] = f;
            return r.place_result;
        };
        h.rebind = [](void* c, KingdomsOrder& o, uint32_t ref) {
            auto& r = self(c);
            r.trace.emplace_back("rebind");
            OA_CHECK(&o == &r.order);
            ++r.rebinds;
            r.rebound = ref;
            o.target = ref;
        };
        h.blocked_count = [](void* c, uint8_t seat, uint16_t type) {
            auto& r = self(c);
            r.trace.emplace_back("blocked_count");
            ++r.blocked;
            r.blocked_seat = seat;
            r.blocked_type = type;
            return r.blocked_count_result;
        };
        h.report_blocked = [](void* c, uint8_t seat, uint16_t type, uint32_t count) {
            auto& r = self(c);
            r.trace.emplace_back("report_blocked");
            ++r.reports;
            r.report_seat = seat;
            r.report_type = type;
            r.reported_count = count;
            return r.report_result;
        };
        h.clear_weapons = [](void* c, KingdomsUnit& u, int32_t mode) {
            auto& r = self(c);
            r.trace.emplace_back("clear_weapons");
            OA_CHECK(&u == &r.unit);
            ++r.weapons;
            r.weapon_mode = mode;
        };
        h.repair_allowed = [](void* c, KingdomsUnit& u, KingdomsUnit& target) {
            auto& r = self(c);
            r.trace.emplace_back("repair_allowed");
            OA_CHECK(&u == &r.unit && &target == &r.subject);
            return r.repair_ok;
        };
        h.advance_build = [](void* c, KingdomsUnit& u, KingdomsUnit& target, float value) {
            auto& r = self(c);
            r.trace.emplace_back("advance_build");
            OA_CHECK(&u == &r.unit && &target == &r.subject);
            ++r.advances;
            r.advanced = value;
            return r.advance_result;
        };
        h.apply_repair =
            [](void* c, KingdomsUnit& u, KingdomsUnit& target, float value, int32_t tail) {
                auto& r = self(c);
                r.trace.emplace_back("apply_repair");
                OA_CHECK(&u == &r.unit && &target == &r.subject);
                ++r.repairs;
                r.repaired = value;
                r.repair_tail = tail;
            };
        h.emit_spark = [](void* c, uint32_t machine, int32_t code, int32_t tail) {
            auto& r = self(c);
            r.trace.emplace_back("emit_spark");
            r.spark_machine[r.sparks] = machine;
            r.spark_code[r.sparks] = code;
            r.spark_tail[r.sparks++] = tail;
        };
        h.say = [](void* c, KingdomsUnit& u, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("say");
            OA_CHECK(&u == &r.unit);
            r.said[r.says++] = name;
        };
    }

    uint8_t before_activity{};
};

void check_store_slots() {
    Rig r;
    r.unit.stage = 8;
    r.game->altitude_limit = 1;
    r.orders_store.cursor = 3;
    r.order_used[1] = r.order_used[3] = 1;
    r.player.occupied = 1;
    r.player.status = 2;
    r.unit.activity = 8;
    r.build(0);
    OA_CHECK(r.unit.node_list == 2 && r.order_used[2] == 1 && r.orders_store.cursor == 2);
    // Wrap with just the first order slot free. It becomes the new head.
    r.orders_store.cursor = 3;
    r.order_used[1] = 0;
    r.build(0);
    OA_CHECK(r.unit.node_list == 1 && r.order_used[1] == 1 && r.orders_store.cursor == 1);
    OA_CHECK(r.made[1].next == 2);
    // The last candidate is the cursor itself. Slots 1 and 2 are both live.
    r.orders_store.cursor = 3;
    r.order_used[3] = 0;
    r.build(0);
    OA_CHECK(r.unit.node_list == 3 && r.order_used[3] == 1 && r.orders_store.cursor == 3);
    OA_CHECK(r.made[3].next == 1);
    r.order.self = 3;
    r.goals.cursor = 2;
    r.goal_used[3] = r.goal_used[1] = r.goal_used[2] = 1;
    r.unit.held_altitude = 1;
    r.build(0);
    OA_CHECK(r.goal_token == 1 && r.goals.cursor == 0);
    OA_CHECK(r.planted.owner.order == 3);
}

#ifndef _WIN32
void abort_orders() {
    Rig r;
    r.game->altitude_limit = 1;
    r.unit.stage = 8;
    r.order_used[1] = r.order_used[2] = r.order_used[3] = 1;
    r.build(0);
}

void abort_goals() {
    Rig r;
    r.goal_used[0] = r.goal_used[1] = r.goal_used[2] = r.goal_used[3] = 1;
    r.build(0);
}
#endif

// clang-format off
// Reference cases, generated: set qxpkjwhjhw, 72 cases. Do not edit by hand.
enum AirBuildBuffer : int8_t { air_build_subject, air_build_worker, air_build_order, air_build_store, air_build_builder, air_build_built, air_build_player, air_build_pool, air_build_world };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AirBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AirBuildCase {
    const char* name{};
    AirBuildRef unit_arg{};
    AirBuildRef order_arg{};
    uint32_t reason{};
    int32_t subject_x{};
    uint32_t subject_flags{};
    /// Bit pattern.
    uint32_t subject_remaining{};
    int16_t subject_health{};
    uint32_t worker_motion{};
    int32_t worker_x{};
    int32_t worker_z{};
    int16_t worker_foot{};
    uint8_t worker_activity{};
    int8_t worker_stage{};
    uint32_t worker_flags{};
    uint8_t order_state{};
    AirBuildRef order_target{};
    uint32_t order_token{};
    int32_t order_x{};
    int32_t order_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    /// Bit pattern.
    uint32_t builder_worker{};
    uint32_t builder_traits{};
    /// Bit pattern.
    uint32_t built_income{};
    uint32_t built_traits{};
    uint8_t player_index{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t world_limit{};
    uint32_t world_tick{};
    int32_t world_width{};
    AirBuildRef current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AirBuildCase air_build_cases[] = {
    {"begin", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 0, 0, 0, 2},
    {"cannot fly", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 0u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 7, false, 0, 0, 0, 2, 0},
    {"no motion", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 0u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 7, false, 0, 0, 0, 2, 0},
    {"rise", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 18, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 0, 4, 2, 4},
    {"stop", {air_build_worker, 0}, {air_build_order, 0}, 2u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 4, 0, 6, 1},
    {"push", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 24903680, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 0, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 4, 1, 7, 4},
    {"step outward", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 8, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 99u, 0, true, 1663893u, 5, 4, 11, 5},
    {"negative width", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, -9, 8u, 8, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 99u, 0, true, 1663893u, 9, 4, 16, 5},
    {"step refused", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 8, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 99u, 8, true, 1663893u, 13, 0, 21, 5},
    {"cancel below", {air_build_worker, 0}, {air_build_order, 0}, 8u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 9999999, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 13, 0, 26, 2},
    {"cancel at", {air_build_worker, 0}, {air_build_order, 0}, 8u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 10000000, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 13, 5, 28, 1},
    {"cancel above", {air_build_worker, 0}, {air_build_order, 0}, 8u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 10000001, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 18, 5, 29, 1},
    {"target lost", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 3u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 23, 0, 30, 2},
    {"target unavailable", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16781312u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 23, 0, 32, 2},
    {"unfinished", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 23, 1, 34, 2},
    {"finished", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x00000000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 24, 0, 36, 0},
    {"unknown progress", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x7fc00000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 24, 0, 36, 0},
    {"site refused", {air_build_worker, 0}, {air_build_order, 0}, 512u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 24, 0, 36, 0},
    {"wait 5", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 5, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 24, 4, 36, 2},
    {"wait 6", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 6, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 28, 4, 38, 3},
    {"wait 30", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 30, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 32, 4, 41, 2},
    {"wait 31", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 31, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 36, 0, 43, 3},
    {"closed", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 36, 2, 46, 3},
    {"wait wrapped", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 2147483647, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 38, 7, 49, 2},
    {"income low", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x3c23d70au, 0u, 3u, 0x3f333333u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 45, 0, 51, 2},
    {"income high", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x3c23d70bu, 0u, 3u, 0x3f333333u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 45, 0, 53, 9},
    {"pool high", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x3c23d70au, 0u, 3u, 0x3f333334u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 45, 0, 62, 8},
    {"income unordered", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x7fc00000u, 0u, 3u, 0x00000000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 45, 0, 70, 2},
    {"pool unordered", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x7fc00000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 45, 0, 72, 2},
    {"placed", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 45, 3, 74, 8},
    {"follow", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 0u, 0, 16777248u, 3u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 48, 0, 82, 2},
    {"follow denied", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 3u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 48, 0, 84, 1},
    {"orbit", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 4u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 1u, 4, true, 984943658u, 48, 1, 85, 4},
    {"return to orbit", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 5u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 49, 1, 89, 0},
    {"stay", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 5u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, true, 84035u, 50, 0, 89, 0},
    {"work", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 50, 4, 89, 3},
    {"work large", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x415693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 4294967295u, 512, {air_build_world, 0}, 5u, 4, false, 0, 54, 2, 92, 3},
    {"work larger", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x42d693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 56, 4, 95, 3},
    {"work done", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x00000000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 60, 0, 98, 1},
    {"work unordered", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x7fc00000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 60, 0, 99, 3},
    {"complete", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 7u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 60, 0, 102, 1},
    {"park", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 7u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 10000000, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 0, true, 1670799424u, 60, 5, 103, 4},
    {"park grounded", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 7u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 10000000, 0, 0x3fd693a4u, 0u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 0, true, 1670799424u, 65, 5, 107, 4},
    {"walked seat", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 9u, 0x00000000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 70, 0, 111, 2},
    {"past seat", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 10u, 0x00000000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 70, 0, 113, 9},
    {"no builder mark", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777217u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x00000000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 70, 0, 122, 9},
    {"alternate reason", {air_build_worker, 0}, {air_build_order, 0}, 1u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 70, 0, 131, 2},
    {"near stage", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 7, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 70, 0, 133, 2},
    {"signed stage", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, (-127 - 1), 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 70, 0, 135, 2},
    {"feature", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 0u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 16777216u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 70, 3, 137, 4},
    {"grounded", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 1u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 73, 0, 141, 2},
    {"work usual", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x41f00000u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 73, 4, 143, 3},
    {"last wait", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 5u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 50u, 4, true, 840350u, 77, 1, 146, 0},
    {"edge", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 12582911, 12582911, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 0, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 78, 1, 146, 4},
    {"upper edge", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 20971521, 20971521, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 0, 1000u, 512, {air_build_world, 0}, 5u, 0, false, 0, 79, 1, 150, 4},
    {"negative x", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, -1234, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 80, 4, 154, 2},
    {"negative z", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, -1234, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 84, 4, 156, 2},
    {"unknown", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 8u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 7, false, 0, 88, 0, 158, 0},
    {"narrow", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 12582912, 12124160, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 0, 1000u, 256, {air_build_world, 0}, 5u, 0, false, 0, 88, 1, 158, 4},
    {"snap below", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145727, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 89, 4, 162, 2},
    {"alternate cancel", {air_build_worker, 0}, {air_build_order, 0}, 1u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 7, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 1, false, 0, 93, 0, 164, 2},
    {"alternate refusal", {air_build_worker, 0}, {air_build_order, 0}, 1u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 93, 4, 166, 2},
    {"alternate stay", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777217u, 5u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 97, 1, 168, 0},
    {"alternate wait", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777224u, 5u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 1u, 1, true, 16807u, 98, 0, 168, 0},
    {"stop and cancel", {air_build_worker, 0}, {air_build_order, 0}, 10u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 5, false, 0, 98, 0, 168, 1},
    {"second mark", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 3u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 98, 0, 169, 1},
    {"target upper bit", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16781313u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 16777216u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 2, false, 0, 98, 4, 170, 2},
    {"income no mark", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777217u, 2u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x00000000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 102, 0, 172, 9},
    {"negative work", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0xbf800000u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 102, 4, 181, 3},
    {"small work", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x00002000u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 106, 4, 184, 3},
    {"vacant feature", {air_build_worker, 0}, {air_build_order, 0}, 512u, 65536, 0u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 16777216u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 8, false, 0, 110, 0, 187, 0},
    {"work low bit", {air_build_worker, 0}, {air_build_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_build_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fa6e49cu, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_build_world, 0}, 5u, 4, false, 0, 110, 4, 187, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AirBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AirBuildChange air_build_changes[] = {
    {air_build_order, 6, 0x00},
    {air_build_order, 7, 0x07},
    {air_build_order, 36, 0x38},
    {air_build_order, 86, 0x00},
    {air_build_order, 7, 0x07},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_store, 4, 0x03},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_store, 4, 0x03},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 23, 0x00},
    {air_build_order, 25, 0x00},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 23, 0x00},
    {air_build_order, 25, 0x00},
    {air_build_order, 4, 0x03},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x06},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x07},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x1f},
    {air_build_order, 86, 0xe7},
    {air_build_order, 87, 0x03},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0xe7},
    {air_build_order, 87, 0x03},
    {air_build_order, 88, 0x00},
    {air_build_order, 89, 0x80},
    {air_build_order, 23, 0x10},
    {air_build_order, 25, 0x38},
    {air_build_order, 92, 0x20},
    {air_build_order, 5, 0x06},
    {air_build_order, 5, 0x04},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 23, 0x00},
    {air_build_order, 25, 0x00},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 23, 0x00},
    {air_build_order, 25, 0x00},
    {air_build_order, 6, 0x00},
    {air_build_order, 7, 0x07},
    {air_build_order, 36, 0x38},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 5, 0x04},
    {air_build_order, 7, 0x07},
    {air_build_order, 7, 0x07},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x01},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x01},
    {air_build_order, 7, 0x07},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x01},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x01},
    {air_build_order, 5, 0x04},
    {air_build_order, 6, 0x81},
    {air_build_order, 10, 0xf2},
    {air_build_order, 11, 0x03},
    {air_build_order, 86, 0x01},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
    {air_build_order, 5, 0x05},
    {air_build_order, 6, 0x8b},
    {air_build_order, 10, 0xe9},
    {air_build_order, 11, 0x03},
};
enum AirBuildCalled : uint8_t { air_build_calls_activity, air_build_calls_say, air_build_calls_rebind, air_build_calls_alloc, air_build_calls_free, air_build_calls_construct_goal, air_build_calls_mark_reach, air_build_calls_mark_heading, air_build_calls_attach_goal, air_build_calls_script_id, air_build_calls_construct_order, air_build_calls_queue_order, air_build_calls_destroy_order, air_build_calls_start_line, air_build_calls_begin_flight, air_build_calls_apply_help, air_build_calls_cell_open, air_build_calls_clear_weapons, air_build_calls_prepare_site, air_build_calls_place_unit, air_build_calls_queue_named, air_build_calls_adjust_heading, air_build_calls_blocked_count, air_build_calls_report_blocked, air_build_calls_follow_near, air_build_calls_advance_build, air_build_calls_emit_spark, air_build_calls_repair_allowed, air_build_calls_apply_repair };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AirBuildCall {
    AirBuildCalled called{};
    uint8_t argument_count{};
    AirBuildRef arguments[13]{};
    AirBuildRef result{};
};
inline constexpr AirBuildCall air_build_calls[] = {
    {air_build_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_build_calls_begin_flight, 4, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {air_build_order, 34}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 14}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {-2, 0}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 128}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 114}}, {air_build_store, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_build_calls_construct_order, 13, {{air_build_store, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_build_store, 0}},
    {air_build_calls_queue_order, 2, {{air_build_worker, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 114}}, {air_build_store, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_build_calls_construct_order, 13, {{air_build_store, 0}, {-1, 4294967043}, {-1, 0}, {-1, 0}, {-1, 4294967200}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_build_store, 0}},
    {air_build_calls_queue_order, 2, {{air_build_worker, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 114}}, {air_build_store, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_build_calls_construct_order, 13, {{air_build_store, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_build_store, 0}},
    {air_build_calls_destroy_order, 1, {{air_build_store, 0}}, {-1, 0}},
    {air_build_calls_free, 1, {{air_build_store, 0}}, {-1, 0}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141548}},
    {air_build_calls_apply_help, 2, {{air_build_order, 0}, {-1, 16777219}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_blocked_count, 2, {{-1, 3}, {-1, 1}}, {-1, 9}},
    {air_build_calls_report_blocked, 3, {{-1, 3}, {-2, 0}, {-1, 9}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_blocked_count, 2, {{-1, 3}, {-1, 1}}, {-1, 9}},
    {air_build_calls_report_blocked, 3, {{-1, 3}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {air_build_subject, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {air_build_subject, 0}}, {-1, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {air_build_calls_queue_named, 11, {{air_build_order, 3}, {-1, 1}, {air_build_subject, 0}, {air_build_worker, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_adjust_heading, 3, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 16361}}, {-1, 0}},
    {air_build_calls_follow_near, 3, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 10}}, {-1, 1}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {air_build_calls_follow_near, 3, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 10}}, {-1, 5}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {-2, 0}}, {air_build_store, 0}},
    {air_build_calls_mark_heading, 2, {{air_build_store, 0}, {-1, 13924}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1030021566}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1055187390}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1080353214}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1030021566}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1030021566}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {air_build_calls_queue_named, 11, {{air_build_subject, 3}, {-1, 1}, {air_build_subject, 0}, {-1, 0}, {-1, 0}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {air_build_calls_queue_named, 11, {{air_build_subject, 3}, {-1, 1}, {air_build_subject, 0}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_blocked_count, 2, {{-1, 3}, {-1, 1}}, {-1, 9}},
    {air_build_calls_report_blocked, 3, {{-1, 3}, {-2, 0}, {-1, 9}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_blocked_count, 2, {{-1, 3}, {-1, 1}}, {-1, 9}},
    {air_build_calls_report_blocked, 3, {{-1, 3}, {-2, 0}, {-1, 9}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_build_calls_begin_flight, 4, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_build_calls_begin_flight, 4, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_build_calls_begin_flight, 4, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {air_build_order, 34}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 14}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1065353214}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {-2, 0}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 128}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {-2, 0}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 128}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 589823}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 589823}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 4294836227}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 4294836227}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_alloc, 1, {{-1, 54}}, {air_build_store, 0}},
    {air_build_calls_construct_goal, 3, {{air_build_store, 0}, {air_build_order, 0}, {-2, 0}}, {air_build_store, 0}},
    {air_build_calls_mark_reach, 2, {{air_build_store, 0}, {-1, 128}}, {-1, 0}},
    {air_build_calls_attach_goal, 2, {{air_build_order, 0}, {air_build_store, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524290}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524290}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_build_calls_begin_flight, 4, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_follow_near, 3, {{air_build_worker, 0}, {air_build_order, 0}, {-1, 10}}, {-1, 2}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {air_build_calls_cell_open, 5, {{air_build_built, 676}, {-1, 0}, {-1, 524291}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {air_build_calls_clear_weapons, 2, {{air_build_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_build_calls_prepare_site, 2, {{air_build_built, 676}, {air_build_order, 34}}, {-1, 0}},
    {air_build_calls_place_unit, 10, {{-2, 0}, {-1, 1}, {-1, 3145728}, {-1, 41}, {-1, 10485760}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_rebind, 2, {{air_build_order, 18}, {-1, 0}}, {-1, 0}},
    {air_build_calls_blocked_count, 2, {{-1, 3}, {-1, 1}}, {-1, 9}},
    {air_build_calls_report_blocked, 3, {{-1, 3}, {-2, 0}, {-1, 9}}, {-1, 1}},
    {air_build_calls_say, 2, {{air_build_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_build_calls_activity, 3, {{air_build_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 3171453064}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 273}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_build_calls_advance_build, 3, {{air_build_worker, 0}, {air_build_subject, 0}, {-1, 1026688234}}, {-1, 1}},
    {air_build_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_build_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qxpkjwhjhw.
// Reference cases, generated: set tqmqwhzsht, 35 cases. Do not edit by hand.
enum AirRepairBuffer : int8_t { air_repair_subject, air_repair_worker, air_repair_order, air_repair_store, air_repair_builder, air_repair_built, air_repair_player, air_repair_pool, air_repair_world };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AirRepairRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AirRepairCase {
    const char* name{};
    AirRepairRef unit_arg{};
    AirRepairRef order_arg{};
    uint32_t reason{};
    int32_t subject_x{};
    uint32_t subject_flags{};
    /// Bit pattern.
    uint32_t subject_remaining{};
    int16_t subject_health{};
    uint32_t worker_motion{};
    int32_t worker_x{};
    int32_t worker_z{};
    int16_t worker_foot{};
    uint8_t worker_activity{};
    int8_t worker_stage{};
    uint32_t worker_flags{};
    uint8_t order_state{};
    AirRepairRef order_target{};
    uint32_t order_token{};
    int32_t order_x{};
    int32_t order_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    /// Bit pattern.
    uint32_t builder_worker{};
    uint32_t builder_traits{};
    /// Bit pattern.
    uint32_t built_income{};
    uint32_t built_traits{};
    uint8_t player_index{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t world_limit{};
    uint32_t world_tick{};
    int32_t world_width{};
    AirRepairRef current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_repair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_repair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AirRepairCase air_repair_cases[] = {
    {"begin", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 0, 3, 0, 3},
    {"cannot fly", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 0u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 7, false, 0, 3, 3, 3, 0},
    {"no motion", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 0u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 7, false, 0, 6, 3, 3, 0},
    {"rise", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 18, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 9, 5, 3, 4},
    {"stop", {air_repair_worker, 0}, {air_repair_order, 0}, 2u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 14, 0, 7, 1},
    {"push", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 24903680, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 0, 1000u, 512, {air_repair_world, 0}, 5u, 0, false, 0, 14, 4, 8, 4},
    {"step outward", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 8, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 99u, 0, true, 1663893u, 18, 7, 12, 5},
    {"negative width", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, -9, 8u, 8, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 99u, 0, true, 1663893u, 25, 7, 17, 5},
    {"step refused", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 8, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 99u, 8, true, 1663893u, 32, 3, 22, 5},
    {"lost", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {-1, 0}, 0u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 8, false, 0, 35, 0, 27, 2},
    {"not alive", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 1u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 8, false, 0, 35, 0, 29, 2},
    {"unavailable", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16781312u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 8, false, 0, 35, 0, 31, 2},
    {"airborne", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777216u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 35, 0, 33, 2},
    {"denied", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 8, false, 0, 35, 3, 35, 2},
    {"leash equal", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 15, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 38, 0, 37, 1},
    {"leash inside", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 917504, 0, 3, 8u, 0, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 15, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 38, 3, 38, 3},
    {"clear", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 0u, 0, 16777248u, 2u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 41, 3, 41, 2},
    {"refused", {air_repair_worker, 0}, {air_repair_order, 0}, 512u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 2u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 8, false, 0, 44, 3, 43, 0},
    {"orbit", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 3u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 1u, 4, true, 984943658u, 47, 4, 43, 4},
    {"return to orbit", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 4u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 4, false, 0, 51, 4, 47, 0},
    {"stay", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 4u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 8u, 1, true, 112318345u, 55, 3, 47, 0},
    {"twice reach", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 4, false, 0, 58, 7, 47, 3},
    {"out of reach", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 1048576, 0, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 0, false, 0, 65, 3, 50, 1},
    {"at capacity", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 100, 3u, 983040, 0, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 68, 3, 51, 0},
    {"negative health", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, -1, 3u, 983040, 0, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 71, 3, 51, 0},
    {"finish", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 6u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 74, 3, 51, 1},
    {"stay first draw", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 4u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 4, true, 84035u, 77, 4, 52, 0},
    {"stay second draw", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777221u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 4u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 50u, 4, true, 840350u, 81, 4, 52, 0},
    {"unknown", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 7u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 7, false, 0, 85, 3, 52, 0},
    {"leash diagonal", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 196608, 262144, 3, 8u, 0, 16777248u, 1u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 6, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 88, 5, 52, 4},
    {"reach diagonal", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 720896, 655360, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 4, false, 0, 93, 7, 56, 3},
    {"negative leash", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 1u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, -1, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 100, 0, 59, 1},
    {"wrong footing", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777219u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777248u, 5u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 5, false, 0, 100, 0, 60, 2},
    {"stay still", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777221u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 0, 16777220u, 4u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 1u, 1, true, 16807u, 100, 3, 62, 0},
    {"near stage", {air_repair_worker, 0}, {air_repair_order, 0}, 0u, 65536, 16777217u, 0x3f800000u, 10, 3u, 983040, 0, 3, 8u, 7, 16777248u, 0u, {air_repair_subject, 0}, 939528192u, 3145728, 10485760, 0, 0, 0x3fd693a4u, 2048u, 0x00000000u, 0u, 3u, 0x3f800000u, 1, 1000u, 512, {air_repair_world, 0}, 5u, 1, false, 0, 103, 3, 62, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AirRepairChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AirRepairChange air_repair_changes[] = {
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 6, 0x00},
    {air_repair_order, 7, 0x07},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 7, 0x07},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 6, 0x81},
    {air_repair_order, 10, 0xe9},
    {air_repair_order, 11, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_store, 4, 0x03},
    {air_repair_order, 6, 0x81},
    {air_repair_order, 10, 0xe9},
    {air_repair_order, 11, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_store, 4, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x05},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x04},
    {air_repair_order, 6, 0x8b},
    {air_repair_order, 10, 0xe9},
    {air_repair_order, 11, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 6, 0x00},
    {air_repair_order, 7, 0x07},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 5, 0x04},
    {air_repair_order, 6, 0x8b},
    {air_repair_order, 10, 0xe9},
    {air_repair_order, 11, 0x03},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
    {air_repair_order, 36, 0x01},
    {air_repair_order, 38, 0x21},
    {air_repair_order, 44, 0x00},
};
enum AirRepairCalled : uint8_t { air_repair_calls_activity, air_repair_calls_say, air_repair_calls_rebind, air_repair_calls_alloc, air_repair_calls_free, air_repair_calls_construct_goal, air_repair_calls_mark_reach, air_repair_calls_mark_heading, air_repair_calls_attach_goal, air_repair_calls_script_id, air_repair_calls_construct_order, air_repair_calls_queue_order, air_repair_calls_destroy_order, air_repair_calls_start_line, air_repair_calls_begin_flight, air_repair_calls_apply_help, air_repair_calls_cell_open, air_repair_calls_clear_weapons, air_repair_calls_prepare_site, air_repair_calls_place_unit, air_repair_calls_queue_named, air_repair_calls_adjust_heading, air_repair_calls_blocked_count, air_repair_calls_report_blocked, air_repair_calls_follow_near, air_repair_calls_advance_build, air_repair_calls_emit_spark, air_repair_calls_repair_allowed, air_repair_calls_apply_repair };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AirRepairCall {
    AirRepairCalled called{};
    uint8_t argument_count{};
    AirRepairRef arguments[13]{};
    AirRepairRef result{};
};
inline constexpr AirRepairCall air_repair_calls[] = {
    {air_repair_calls_repair_allowed, 2, {{air_repair_worker, 0}, {air_repair_subject, 0}}, {-1, 1}},
    {air_repair_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_begin_flight, 4, {{air_repair_worker, 0}, {air_repair_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 54}}, {air_repair_store, 0}},
    {air_repair_calls_construct_goal, 3, {{air_repair_store, 0}, {air_repair_order, 0}, {air_repair_order, 34}}, {air_repair_store, 0}},
    {air_repair_calls_mark_reach, 2, {{air_repair_store, 0}, {-1, 14}}, {-1, 0}},
    {air_repair_calls_attach_goal, 2, {{air_repair_order, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 54}}, {air_repair_store, 0}},
    {air_repair_calls_construct_goal, 3, {{air_repair_store, 0}, {air_repair_order, 0}, {-2, 0}}, {air_repair_store, 0}},
    {air_repair_calls_mark_reach, 2, {{air_repair_store, 0}, {-1, 128}}, {-1, 0}},
    {air_repair_calls_attach_goal, 2, {{air_repair_order, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 114}}, {air_repair_store, 0}},
    {air_repair_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_repair_calls_construct_order, 13, {{air_repair_store, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_repair_store, 0}},
    {air_repair_calls_queue_order, 2, {{air_repair_worker, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 114}}, {air_repair_store, 0}},
    {air_repair_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_repair_calls_construct_order, 13, {{air_repair_store, 0}, {-1, 4294967043}, {-1, 0}, {-1, 0}, {-1, 4294967200}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_repair_store, 0}},
    {air_repair_calls_queue_order, 2, {{air_repair_worker, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 114}}, {air_repair_store, 0}},
    {air_repair_calls_script_id, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {air_repair_calls_construct_order, 13, {{air_repair_store, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {air_repair_store, 0}},
    {air_repair_calls_destroy_order, 1, {{air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_free, 1, {{air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_repair_allowed, 2, {{air_repair_worker, 0}, {air_repair_subject, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_repair_allowed, 2, {{air_repair_worker, 0}, {air_repair_subject, 0}}, {-1, 1}},
    {air_repair_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_begin_flight, 4, {{air_repair_worker, 0}, {air_repair_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_clear_weapons, 2, {{air_repair_worker, 0}, {-1, 3}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 54}}, {air_repair_store, 0}},
    {air_repair_calls_construct_goal, 3, {{air_repair_store, 0}, {air_repair_order, 0}, {-2, 0}}, {air_repair_store, 0}},
    {air_repair_calls_mark_heading, 2, {{air_repair_store, 0}, {-1, 13924}}, {-1, 0}},
    {air_repair_calls_attach_goal, 2, {{air_repair_order, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_apply_repair, 4, {{air_repair_worker, 0}, {air_repair_subject, 0}, {-1, 1030021566}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_alloc, 1, {{-1, 54}}, {air_repair_store, 0}},
    {air_repair_calls_construct_goal, 3, {{air_repair_store, 0}, {air_repair_order, 0}, {air_repair_order, 34}}, {air_repair_store, 0}},
    {air_repair_calls_mark_reach, 2, {{air_repair_store, 0}, {-1, 14}}, {-1, 0}},
    {air_repair_calls_attach_goal, 2, {{air_repair_order, 0}, {air_repair_store, 0}}, {-1, 0}},
    {air_repair_calls_apply_repair, 4, {{air_repair_worker, 0}, {air_repair_subject, 0}, {-1, 1030021566}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_emit_spark, 3, {{-1, 11}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_emit_spark, 3, {{-1, 12}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_say, 2, {{air_repair_worker, 0}, {-3, 0}}, {-1, 0}},
    {air_repair_calls_activity, 3, {{air_repair_worker, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {air_repair_calls_repair_allowed, 2, {{air_repair_worker, 0}, {air_repair_subject, 0}}, {-1, 1}},
    {air_repair_calls_start_line, 4, {{-1, 6}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {air_repair_calls_begin_flight, 4, {{air_repair_worker, 0}, {air_repair_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tqmqwhzsht.
// clang-format on
/// The two tables use the same buffers and calls, in the same order.
/// A change to a call in either table requires updating both descriptions.
constexpr std::string_view flight_calls[] = {
    "activity",
    "say",
    "rebind",
    "alloc",
    "free",
    "construct_goal",
    "mark_reach",
    "mark_heading",
    "attach_goal",
    "script_id",
    "construct_order",
    "queue_order",
    "destroy_order",
    "start_line",
    "begin_flight",
    "apply_help",
    "cell_open",
    "clear_weapons",
    "prepare_site",
    "place_unit",
    "queue_named",
    "adjust_heading",
    "blocked_count",
    "report_blocked",
    "follow_near",
    "advance_build",
    "emit_spark",
    "repair_allowed",
    "apply_repair"
};

/// Supplies the unit, site and player records and the replies to the outside calls.
template <class Case, class Call>
void set_flight_inputs(Rig& rig, const Case& c, const Call* calls) {
    rig.unit.seat = 1;
    rig.subject.seat = 1;
    rig.player.float_object = 1;
    rig.unit.motion = c.worker_motion;
    rig.unit.pos_x = c.worker_x;
    rig.unit.pos_y = 29;
    rig.unit.pos_z = c.worker_z;
    rig.unit.footprint_x = c.worker_foot;
    rig.unit.heading = 23;
    rig.unit.seat_byte = 3;
    rig.unit.stage = c.worker_stage;
    rig.unit.flags = c.worker_flags;
    rig.unit.activity = c.worker_activity;
    rig.subject.pos_x = c.subject_x;
    rig.subject.pos_y = 33;
    rig.subject.flags = c.subject_flags;
    rig.subject.health = c.subject_health;
    rig.subject.build_remaining = std::bit_cast<float>(c.subject_remaining);
    rig.order.state = c.order_state;
    rig.order.pieces = 128;
    rig.order.target = c.order_target.buffer == air_build_subject ? 2u : 0u;
    rig.order.pos_x = c.order_x;
    rig.order.pos_y = 41;
    rig.order.pos_z = c.order_z;
    rig.order.count = 1;
    rig.order.extra = c.order_extra;
    rig.order.limit = c.order_limit;
    rig.builder_def.worker_time = std::bit_cast<float>(c.builder_worker);
    rig.builder_def.trait_flags = c.builder_traits;
    rig.built_def.mogrium_income = std::bit_cast<float>(c.built_income);
    rig.built_def.trait_flags = c.built_traits;
    rig.pool.ratio = std::bit_cast<float>(c.pool_ratio);
    rig.player.index = c.player_index;
    rig.game->players[9].units_live = 1;
    rig.game->players[10].units_live = 1;
    rig.game->screen_div_x = c.world_width;
    rig.game->screen_div_y = 512;
    rig.game->altitude_limit = c.world_limit;
    rig.game->sim_tick = c.world_tick;
    rig.random_state = c.seed;
    rig.script_word = std::string_view(c.name) == "step refused" ? 0 : 3;
    int cells = 0;
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const auto& call = calls[i];
        const int32_t result = static_cast<int32_t>(call.result.offset);
        switch (static_cast<AirBuildCalled>(call.called)) {
        case air_build_calls_follow_near:
            rig.follow_result = result;
            break;
        case air_build_calls_cell_open:
            rig.cell_answer[cells++] = result;
            break;
        case air_build_calls_place_unit:
            rig.place_result = call.result.buffer == air_build_subject ? 2u : 0u;
            break;
        case air_build_calls_blocked_count:
            rig.blocked_count_result = static_cast<uint32_t>(result);
            break;
        case air_build_calls_report_blocked:
            rig.report_result = result;
            break;
        case air_build_calls_repair_allowed:
            rig.repair_ok = result;
            break;
        case air_build_calls_advance_build:
            rig.advance_result = result;
            break;
        default:
            break;
        }
    }
}

/// Checks the position passed to the goal and the order flags at the time of attachment.
void check_flight_point(const Rig& rig, std::string_view name, bool repair) {
    const auto& p = rig.goal_pos;
    if (name == "push")
        OA_CHECK(p.x == 50768640 && p.y == 29 && p.z == 8455680);
    else if (name == "narrow")
        OA_CHECK(p.x == -39781888 && p.y == 29 && p.z == 14696960);
    else if (name == "edge")
        OA_CHECK(p.x == 49658111 && p.y == 29 && p.z == 49658111);
    else if (name == "upper edge")
        OA_CHECK(p.x == -16103679 && p.y == 29 && p.z == -16103679);
    else if (name == "orbit")
        OA_CHECK(p.x == 575616 && p.y == 33 && p.z == 121152);
    else if (repair)
        OA_CHECK(p.x == 65536 && p.y == 33 && p.z == 0);
    else
        OA_CHECK(p.x == 3670016 && p.y == 41 && p.z == 10485760);
    const bool pushed =
        name == "push" || name == "edge" || name == "upper edge" || name == "narrow";
    OA_CHECK(rig.attach_flags == (pushed ? 0x780u : 0x80u));
}

/// Checks which line the pilot says. The air order sometimes changes the same
/// activity bit with and without a line.
std::string_view pilot_line(std::string_view name, bool repair) {
    if (repair)
        return name == "denied" ? "UNITCHATTER_REPAIRMISSIONFAILED"
                                : "UNITCHATTER_REPAIRSUNSUCCESSFULL";
    if (name == "wait 6")
        return "UNITCHATTER_WAITFORTARGETTOCLEAR";
    if (name == "wait 31" || name == "closed")
        return "UNITCHATTER_TARGETBLOCKED";
    if (name == "income high" || name == "past seat" || name == "no builder mark" ||
        name == "income no mark")
        return "UNITCHATTER_NOMOREUNITS";
    return "UNITCHATTER_CONSTRUCTIONTERMINATED";
}

/// Checks the order and changed bytes as well as call ordering and the arguments
/// visible at the module boundaries. Script kind lookup and queue links make the
/// effects of a direct order construction visible.
template <class Case, class Change, class Call>
void check_flight_case(const Case& c, const Change* changes, const Call* calls, bool repair) {
    Rig rig;
    set_flight_inputs(rig, c, calls);
    auto expected = rig.order;
    expected.target = c.order_token;
    auto worker = rig.unit;
    auto subject = rig.subject;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == air_build_order && change.offset < sizeof expected)
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        else {
            OA_CHECK(change.buffer == air_build_store && change.offset == 4u);
            OA_CHECK(change.value == rig.script_word);
        }
    }
    // The two tables use a single target token. The fixture resolves it as slot 2.
    if (expected.target != 0) {
        OA_CHECK(expected.target == air_build_cases[0].order_token);
        expected.target = 2;
    }
    const int32_t result = repair ? rig.repair(c.reason) : rig.build(c.reason);
    OA_CHECK(result == c.result);
    OA_CHECK(rig.order.pieces == expected.pieces && rig.order.wake_tick == expected.wake_tick);
    OA_CHECK(std::memcmp(&rig.order, &expected, sizeof expected) == 0);
    OA_CHECK(rig.random_state == (c.seed_written ? c.seed_after : c.seed));

    std::vector<std::string_view> trace;
    const std::string_view name = c.name;
    int cell = 0;
    int spark = 0;
    const auto& made = rig.made[1];
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const auto& call = calls[i];
        const auto& a = call.arguments;
        const auto which = static_cast<AirBuildCalled>(call.called);
        switch (which) {
        case air_build_calls_alloc:
            OA_CHECK(a[0].offset == (c.worker_stage == 8 ? 114 : 54));
            continue;
        case air_build_calls_construct_order:
            trace.emplace_back("script_at");
            OA_CHECK(made.kind == static_cast<uint8_t>(a[1].offset));
            OA_CHECK(made.target == a[2].offset && made.pos_x == a[3].offset);
            OA_CHECK(made.pos_y == 0 && made.pos_z == 0);
            OA_CHECK(static_cast<uint32_t>(made.count) == a[4].offset);
            OA_CHECK(made.extra == a[5].offset && made.limit == a[6].offset);
            OA_CHECK(made.span_a == a[7].offset && made.span_b == a[8].offset);
            OA_CHECK(made.span_c == a[9].offset && made.span_d == a[10].offset);
            OA_CHECK(made.span_e == a[11].offset && made.span_f == a[12].offset);
            continue;
        case air_build_calls_queue_order:
            OA_CHECK(rig.order_used[1] == 1 && made.bound == 1);
            worker.node_list = 1;
            continue;
        case air_build_calls_destroy_order:
            OA_CHECK(made.kind == 0 && made.bound == 0);
            continue;
        case air_build_calls_free:
            OA_CHECK(rig.order_used[1] == 0);
            continue;
        case air_build_calls_apply_help:
            trace.emplace_back("script_at");
            OA_CHECK(rig.order.kind == static_cast<uint8_t>(a[1].offset));
            continue;
        case air_build_calls_queue_named:
            trace.emplace_back("script_at");
            OA_CHECK(rig.order_used[1] == 1 && made.kind == static_cast<uint8_t>(a[0].offset));
            OA_CHECK(made.bound == 313 && a[2].buffer == air_build_subject);
            // Queue mode zero inserts the interrupt order.
            OA_CHECK(a[7].offset == 0 && (made.marks & 0x1000u) != 0);
            subject.node_list = 1;
            if (a[3].buffer == air_build_worker)
                worker.callback_list = 1;
            OA_CHECK(made.target == worker.callback_list);
            OA_CHECK(made.pos_x == a[4].offset && made.pos_y == 0 && made.pos_z == 0);
            OA_CHECK(made.count == a[5].offset && made.extra == a[6].offset);
            OA_CHECK(made.limit == 0 && made.span_a == 0 && made.span_b == 0 && made.span_c == 0);
            OA_CHECK(made.span_d == 0 && made.span_e == 0 && made.span_f == 0);
            continue;
        case air_build_calls_activity:
            worker.activity = a[2].offset == 0 ? 0 : static_cast<uint8_t>(a[1].offset);
            OA_CHECK(rig.unit.activity == worker.activity);
            OA_CHECK(rig.activities == 1 && rig.activity_code[0] == a[1].offset);
            OA_CHECK(rig.activity_value[0] == a[2].offset);
            break;
        case air_build_calls_script_id:
            if (name == "unfinished")
                OA_CHECK(std::string_view(rig.script_name) == "VTOL_HelpBuild");
            else if (name == "placed")
                OA_CHECK(std::string_view(rig.script_name) == "GETBUILT");
            else if (name == "park" || name == "park grounded")
                OA_CHECK(std::string_view(rig.script_name) == "PARK");
            else
                OA_CHECK(std::string_view(rig.script_name) == "VTOL_StepOutNoFormation");
            break;
        case air_build_calls_say:
            OA_CHECK(rig.says == 1 && std::string_view(rig.said[0]) == pilot_line(name, repair));
            break;
        case air_build_calls_start_line:
            OA_CHECK(
                rig.line_script == a[0].offset && std::string_view(rig.line_name) == "MaybeBuilding"
            );
            OA_CHECK(rig.line_a == a[2].offset && rig.line_b == a[3].offset);
            break;
        case air_build_calls_begin_flight:
            OA_CHECK(a[2].offset == 0 && a[3].offset == 0);
            OA_CHECK(rig.flights == 1 && rig.motion.flags == 6);
            OA_CHECK(rig.played == "BeginFlight" && rig.posted == "BeginFlight");
            break;
        case air_build_calls_construct_goal:
            check_flight_point(rig, name, repair);
            break;
        case air_build_calls_mark_reach:
            OA_CHECK(rig.planted.flags == 0x30 && rig.planted.arrival_radius == a[1].offset);
            OA_CHECK(rig.planted.bearing == 0);
            continue;
        case air_build_calls_mark_heading:
            OA_CHECK(rig.planted.flags == 0x60 && rig.planted.bearing == a[1].offset);
            OA_CHECK(rig.planted.arrival_radius == 0);
            continue;
        case air_build_calls_attach_goal:
            OA_CHECK(rig.goal_token == 2 && rig.attached == 1);
            break;
        case air_build_calls_cell_open:
            OA_CHECK(rig.built_index == 1 && rig.cell_zero[cell] == a[1].offset);
            OA_CHECK(rig.cell_packed[cell] == a[2].offset);
            OA_CHECK(rig.cell_mark[cell] == a[3].offset && rig.cell_which[cell] == a[4].offset);
            ++cell;
            break;
        case air_build_calls_clear_weapons:
            OA_CHECK(rig.weapon_mode == a[1].offset);
            break;
        case air_build_calls_prepare_site:
            OA_CHECK(rig.built_index == 1);
            break;
        case air_build_calls_place_unit:
            OA_CHECK(rig.place_seat == 3 && rig.place_type == a[1].offset);
            OA_CHECK(
                rig.place_x == a[2].offset && rig.place_y == a[3].offset &&
                rig.place_z == a[4].offset
            );
            for (int k = 0; k < 5; ++k)
                OA_CHECK(rig.place_tail[k] == a[5 + k].offset);
            break;
        case air_build_calls_rebind:
            OA_CHECK(rig.rebound == (a[1].buffer == air_build_subject ? 2u : 0u));
            break;
        case air_build_calls_adjust_heading:
            OA_CHECK(rig.adjusted == a[2].offset);
            break;
        case air_build_calls_blocked_count:
            OA_CHECK(rig.blocked_seat == a[0].offset && rig.blocked_type == a[1].offset);
            break;
        case air_build_calls_report_blocked:
            OA_CHECK(rig.report_seat == a[0].offset && rig.report_type == 1);
            OA_CHECK(rig.reported_count == a[2].offset);
            break;
        case air_build_calls_follow_near:
            OA_CHECK(rig.follow_limit == a[2].offset);
            break;
        case air_build_calls_advance_build:
            OA_CHECK(std::bit_cast<uint32_t>(rig.advanced) == a[2].offset);
            break;
        case air_build_calls_emit_spark:
            OA_CHECK(rig.spark_machine[spark] == a[0].offset);
            OA_CHECK(rig.spark_code[spark] == a[1].offset && rig.spark_tail[spark] == a[2].offset);
            ++spark;
            break;
        case air_build_calls_repair_allowed:
            break;
        case air_build_calls_apply_repair:
            OA_CHECK(
                std::bit_cast<uint32_t>(rig.repaired) == a[2].offset &&
                rig.repair_tail == a[3].offset
            );
            break;
        }
        trace.emplace_back(flight_calls[which]);
    }
    OA_CHECK(rig.trace == trace);
    OA_CHECK(std::memcmp(&worker, &rig.unit, sizeof worker) == 0);
    OA_CHECK(std::memcmp(&subject, &rig.subject, sizeof subject) == 0);
}

/// Runs takeoff and the first climb with the movement routines active.
void check_flight_effects() {
    for (const auto& c : flight_effects_cases) {
        Rig rig;
        for (const auto& input : air_build_cases) {
            if (std::string_view(input.name) == c.name)
                set_flight_inputs(rig, input, air_build_calls);
        }
        OA_CHECK(rig.order.state == c.order_state);
        rig.order.bound = c.order_bound;
        rig.motion.flags = c.motion_flags;
        auto expected_order = rig.order;
        auto expected_motion = rig.motion;
        VtolGoal expected_goal{};
        expected_goal.owner = {2, rig.order.self};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = flight_effects_changes[i];
            if (change.buffer == flight_effects_order)
                reinterpret_cast<unsigned char*>(&expected_order)[change.offset] = change.value;
            else if (change.buffer == flight_effects_motion)
                reinterpret_cast<unsigned char*>(&expected_motion)[change.offset] = change.value;
            else {
                OA_CHECK(
                    change.buffer == flight_effects_store && change.offset < sizeof expected_goal
                );
                // The first eight bytes are the method and navigator references.
                if (change.offset >= 8 && change.offset < sizeof expected_goal)
                    reinterpret_cast<unsigned char*>(&expected_goal)[change.offset] = change.value;
            }
        }
        OA_CHECK(rig.build(c.reason) == c.result);
        OA_CHECK(std::memcmp(&rig.order, &expected_order, sizeof expected_order) == 0);
        OA_CHECK(std::memcmp(&rig.motion, &expected_motion, sizeof expected_motion) == 0);
        std::vector<FlightEffectsCalled> effects;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = flight_effects_calls[i];
            if (call.called == flight_effects_calls_alloc) {
                OA_CHECK(call.arguments[0].offset == 54 && rig.goal_token == 2);
                continue;
            }
            effects.push_back(call.called);
        }
        OA_CHECK(rig.effects == effects);
        if (c.order_state == 1) {
            OA_CHECK(std::memcmp(&rig.planted, &expected_goal, sizeof expected_goal) == 0);
            OA_CHECK(
                rig.goal_pos.x == expected_goal.position_x &&
                rig.goal_pos.y == expected_goal.position_y &&
                rig.goal_pos.z == expected_goal.position_z
            );
        }
    }
}

/// Checks every build and repair phase and the decisions before each phase.
void check_flight_cases() {
    for (const auto& c : air_build_cases)
        check_flight_case(c, air_build_changes, air_build_calls, false);
    for (const auto& c : air_repair_cases)
        check_flight_case(c, air_repair_changes, air_repair_calls, true);
}

} // namespace

int main() {
    OA_CHECK(orders::seat_orders_not_implemented.empty());
    check_small_cases();
#ifndef _WIN32
    expect_abort("missing call: advance_build\n", abort_missing);
#endif
    check_seat_squads();
#ifndef _WIN32
    expect_abort("list full: seat squad helpers\n", abort_squads);
#endif
    check_store_slots();
#ifndef _WIN32
    expect_abort("list full: goal\n", abort_goals);
    expect_abort("list full: order\n", abort_orders);
#endif
    check_flight_cases();
    check_flight_effects();
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Local results, scheduled seat work, radar, resource sharing and session updates.
#include "oa/kingdoms/netgame/match_status.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;

// Reference cases, generated: set xsvsxhvxwm, 6 cases. Do not edit by hand.
enum ExpiryBuffer : int8_t { expiry_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpiryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpiryCase {
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    ExpiryRef world{};
    /// Index into expiry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expiry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExpiryCase expiry_cases[] = {
    {0u, -1, 49413u, {expiry_game, 0}, 0, 0, 0, 0},
    {0u, 0, 49413u, {expiry_game, 0}, 0, 0, 0, 0},
    {0u, 1, 0u, {expiry_game, 0}, 0, 1, 0, 1},
    {0u, 99, 49413u, {expiry_game, 0}, 1, 1, 1, 1},
    {0u, 100, 49413u, {expiry_game, 0}, 2, 0, 2, 1},
    {0u, 101, 49413u, {expiry_game, 0}, 2, 0, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpiryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExpiryChange expiry_changes[] = {
    {expiry_game, 106388, 0x02},
    {expiry_game, 106388, 0x07},
};

enum ExpiryCalled : uint8_t { expiry_calls_clock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExpiryCall {
    ExpiryCalled called{};
    uint8_t argument_count{};
    ExpiryRef arguments[1]{};
    ExpiryRef result{};
};

inline constexpr ExpiryCall expiry_calls[] = {
    {expiry_calls_clock, 0, {}, {-1, 100}},
    {expiry_calls_clock, 0, {}, {-1, 100}},
    {expiry_calls_clock, 0, {}, {-1, 100}},
    {expiry_calls_clock, 0, {}, {-1, 100}},
};
// End of reference cases xsvsxhvxwm.

// Reference cases, generated: set zkmwxvmnzk, 5 cases. Do not edit by hand.
enum MarkBuffer : int8_t { mark_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MarkCase {
    uint8_t seat{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    MarkRef world{};
    /// Index into mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mark_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MarkCase mark_cases[] = {
    {2u, 2u, -1, 45219u, {mark_game, 0}, 0, 5, 0, 2},
    {2u, 2u, -2, 0u, {mark_game, 0}, 5, 5, 2, 2},
    {2u, 2u, 0, 45219u, {mark_game, 0}, 10, 0, 4, 0},
    {2u, 2u, 1, 45219u, {mark_game, 0}, 10, 0, 4, 0},
    {1u, 2u, -1, 45219u, {mark_game, 0}, 10, 0, 4, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MarkChange mark_changes[] = {
    {mark_game, 106384, 0xbe},
    {mark_game, 106385, 0x00},
    {mark_game, 106386, 0x00},
    {mark_game, 106387, 0x00},
    {mark_game, 106388, 0xa7},
    {mark_game, 106384, 0xbe},
    {mark_game, 106385, 0x00},
    {mark_game, 106386, 0x00},
    {mark_game, 106387, 0x00},
    {mark_game, 106388, 0x04},
};

enum MarkCalled : uint8_t { mark_calls_victory, mark_calls_clock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MarkCall {
    MarkCalled called{};
    uint8_t argument_count{};
    MarkRef arguments[1]{};
    MarkRef result{};
};

inline constexpr MarkCall mark_calls[] = {
    {mark_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {mark_calls_clock, 0, {}, {-1, 100}},
    {mark_calls_victory, 1, {{-1, 4294967294}}, {-1, 0}},
    {mark_calls_clock, 0, {}, {-1, 100}},
};
// End of reference cases zkmwxvmnzk.

// Reference cases, generated: set hyxrnxszys, 6 cases. Do not edit by hand.
enum ClearBuffer : int8_t { clear_game, clear_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearCase {
    uint8_t seat{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    ClearRef session_table{};
    ClearRef world{};
    ClearRef match{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClearCase clear_cases[] = {
    {2u, 2u, -1, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 0, 5, 0, 3},
    {2u, 2u, -4, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 5, 6, 3, 4},
    {2u, 2u, 0, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 11, 0, 7, 1},
    {2u, 2u, 4, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 11, 0, 8, 1},
    {9u, 2u, -1, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 11, 1, 9, 2},
    {1u, 2u, -1, 39663u, {clear_session, 4}, {clear_game, 0}, {clear_session, 0}, 12, 0, 11, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearChange clear_changes[] = {
    {clear_game, 106384, 0xbe},
    {clear_game, 106385, 0x00},
    {clear_game, 106386, 0x00},
    {clear_game, 106387, 0x00},
    {clear_game, 106388, 0xeb},
    {clear_game, 10031, 0x01},
    {clear_game, 106384, 0xbe},
    {clear_game, 106385, 0x00},
    {clear_game, 106386, 0x00},
    {clear_game, 106387, 0x00},
    {clear_game, 106388, 0xeb},
    {clear_game, 11935, 0x01},
};

enum ClearCalled : uint8_t {
    clear_calls_defeat,
    clear_calls_clock,
    clear_calls_check,
    clear_calls_sweep
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearCall {
    ClearCalled called{};
    uint8_t argument_count{};
    ClearRef arguments[1]{};
    ClearRef result{};
};

inline constexpr ClearCall clear_calls[] = {
    {clear_calls_defeat, 1, {{-1, 4294967295}}, {-1, 0}},
    {clear_calls_clock, 0, {}, {-1, 100}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 256}},
    {clear_calls_defeat, 1, {{-1, 4294967292}}, {-1, 0}},
    {clear_calls_clock, 0, {}, {-1, 100}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 1}},
    {clear_calls_sweep, 1, {{-1, 2}}, {-1, 0}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 0}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 0}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 2}},
    {clear_calls_sweep, 1, {{-1, 9}}, {-1, 0}},
    {clear_calls_check, 1, {{clear_session, 0}}, {-1, 0}},
};
// End of reference cases hyxrnxszys.

// Reference cases, generated: set rpkpptgwzp, 39 cases. Do not edit by hand.
enum AdvanceBuffer : int8_t {
    advance_game,
    advance_session,
    advance_search,
    advance_info,
    advance_pool
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdvanceCase {
    const char* name{};
    int32_t iterations{};
    int32_t left{};
    uint8_t game_local{};
    int32_t game_finish{};
    uint16_t game_flags{};
    uint32_t game_tick{};
    uint8_t game_viewer{};
    uint32_t game_timeline{};
    AdvanceRef game_search{};
    uint32_t game_mission{};
    uint32_t game_end{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint16_t game_limit{};
    uint32_t game_pos{};
    int32_t game_stamp{};
    uint32_t game_due{};
    uint32_t game_squad{};
    AdvanceRef game_setup{};
    AdvanceRef game_store{};
    uint8_t game_share[10]{};
    uint8_t game_team{};
    AdvanceRef game_store9{};
    uint8_t game_share9[10]{};
    uint32_t game_used9{};
    uint8_t game_kind9{};
    uint32_t game_time9{};
    uint32_t game_used10{};
    uint8_t game_kind10{};
    uint32_t game_time10{};
    AdvanceRef session_table{};
    uint8_t search_first{};
    uint8_t search_batch{};
    uint8_t info_flags{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    AdvanceRef world{};
    AdvanceRef match{};
    uint32_t counter{};
    bool counter_written{};
    uint32_t counter_after{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AdvanceCase advance_cases[] = {
    {"all steps",
     0,
     0,
     10u,
     -1,
     61459u,
     90u,
     0u,
     1u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {1u, 1u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 255u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     3u,
     85u,
     1u,
     3u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x42c238d5u,
     0x42eae1cbu,
     {advance_game, 0},
     {advance_session, 0},
     3u,
     true,
     4u,
     0,
     7,
     0,
     20},
    {"batch",
     3,
     2,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     2u,
     0u,
     1u,
     7u,
     -2,
     91u,
     42u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     1u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     7,
     4,
     20,
     3},
    {"no batch",
     0,
     0,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     5u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     2u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     true,
     1u,
     11,
     1,
     23,
     7},
    {"negative batch",
     -1,
     0,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     2u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     1u,
     true,
     2u,
     12,
     5,
     30,
     7},
    {"one search",
     3,
     2,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     1u,
     1u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     2u,
     true,
     3u,
     17,
     5,
     37,
     8},
    {"middle",
     3,
     1,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     1u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     4294967295u,
     false,
     0,
     22,
     5,
     45,
     6},
    {"no first",
     0,
     -1,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     1u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     4294967295u,
     true,
     0u,
     27,
     5,
     51,
     8},
    {"first of one",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     1u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     32,
     10,
     59,
     7},
    {"win after poll",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     42,
     9,
     66,
     9},
    {"neither",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     51,
     5,
     75,
     6},
    {"defeat first",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     2u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     56,
     9,
     81,
     8},
    {"open",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     1u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     65,
     10,
     89,
     7},
    {"victory second",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     2u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     75,
     10,
     96,
     8},
    {"still playing",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     85,
     5,
     104,
     3},
    {"finish expired",
     1,
     0,
     0u,
     99,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     90,
     5,
     107,
     3},
    {"other negative",
     1,
     0,
     0u,
     -2,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     95,
     5,
     110,
     2},
    {"zero deadline",
     1,
     0,
     0u,
     0,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     100,
     5,
     112,
     2},
    {"vacant",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     0u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     105,
     0,
     114,
     1},
    {"inactive",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     0u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     105,
     0,
     115,
     1},
    {"out of range",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     4u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     105,
     0,
     116,
     1},
    {"absent",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     10u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     105,
     0,
     117,
     1},
    {"server",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     3u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x41100000u,
     0x41200000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     105,
     5,
     118,
     2},
    {"half",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x40a00000u,
     0x41200000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     110,
     5,
     120,
     2},
    {"just above half",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     2u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x40a00001u,
     0x41200000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     115,
     5,
     122,
     3},
    {"cap one",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x3f800000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     120,
     5,
     125,
     2},
    {"small cap",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x3f666666u,
     0x3f8ccccdu,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     125,
     5,
     127,
     3},
    {"only self",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x41100000u,
     0x41200000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     130,
     5,
     130,
     2},
    {"last recipient",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x42fe0000u,
     0x43110000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     135,
     5,
     132,
     3},
    {"wrapped schedule",
     1,
     0,
     10u,
     -1,
     61459u,
     4294967295u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     4294967280u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     4u,
     true,
     5u,
     140,
     5,
     135,
     8},
    {"future unsigned",
     1,
     0,
     10u,
     -1,
     61459u,
     0u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     4294967295u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     145,
     4,
     143,
     2},
    {"late seat",
     1,
     0,
     9u,
     99,
     61459u,
     90u,
     9u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     0u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     3u,
     90u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     7u,
     true,
     8u,
     149,
     2,
     145,
     10},
    {"lower counter bit",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     0u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     5u,
     true,
     6u,
     151,
     5,
     155,
     8},
    {"scheduled zero",
     1,
     0,
     0u,
     -1,
     61459u,
     0u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     0u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     156,
     10,
     163,
     7},
    {"no picture",
     1,
     0,
     0u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     166,
     5,
     170,
     6},
    {"nonzero index",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     2u,
     11u,
     2u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     171,
     5,
     176,
     2},
    {"last donor",
     1,
     0,
     9u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     0u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {advance_pool, 0},
     {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     1u,
     2u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x42b40000u,
     0x42c80000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     176,
     7,
     178,
     8},
    {"single batch",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     1u,
     0u,
     0x42c80000u,
     0x42c80000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     183,
     5,
     186,
     4},
    {"second step",
     1,
     1,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     1u,
     1u,
     0u,
     0x00000000u,
     0x3f800000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     188,
     5,
     190,
     1},
    {"zero balance",
     1,
     0,
     10u,
     -1,
     61459u,
     90u,
     10u,
     0u,
     {advance_search, 0},
     76u,
     77u,
     1u,
     1u,
     0u,
     0u,
     0u,
     -2,
     90u,
     0u,
     {advance_info, 0},
     {advance_pool, 0},
     {1u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {advance_session, 4},
     0u,
     0u,
     0u,
     0x00000000u,
     0x42c80000u,
     {advance_game, 0},
     {advance_session, 0},
     0u,
     false,
     0,
     193,
     5,
     191,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdvanceChange advance_changes[] = {
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 11820, 0x73},
    {advance_game, 11836, 0x5a},  {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe}, {advance_game, 106385, 0x00},
    {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00}, {advance_game, 106388, 0x17},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe},
    {advance_game, 106385, 0x00}, {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe}, {advance_game, 106385, 0x00},
    {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00}, {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe}, {advance_game, 106385, 0x00},
    {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00}, {advance_game, 106388, 0x17},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe},
    {advance_game, 106385, 0x00}, {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00},
    {advance_game, 106388, 0x17}, {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x0e},
    {advance_game, 9373, 0x00},   {advance_game, 9374, 0x00},   {advance_game, 9375, 0x00},
    {advance_game, 9388, 0xff},   {advance_game, 9388, 0x00},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 11820, 0x78},
    {advance_game, 11836, 0x5a},  {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x1e},   {advance_game, 9388, 0x00},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 106384, 0xbe},
    {advance_game, 106385, 0x00}, {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00},
    {advance_game, 106388, 0x17}, {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 11820, 0x1e},
    {advance_game, 11836, 0x5a},  {advance_game, 106384, 0xbe}, {advance_game, 106385, 0x00},
    {advance_game, 106386, 0x00}, {advance_game, 106387, 0x00}, {advance_game, 106388, 0x17},
    {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},
    {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},
    {advance_game, 9388, 0x5a},   {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},
    {advance_game, 9391, 0x00},   {advance_game, 9372, 0x78},   {advance_game, 9388, 0x5a},
    {advance_game, 9389, 0x00},   {advance_game, 9390, 0x00},   {advance_game, 9391, 0x00},
};

enum AdvanceCalled : uint8_t {
    advance_calls_paths,
    advance_calls_phase,
    advance_calls_ai,
    advance_calls_refresh,
    advance_calls_check,
    advance_calls_kind,
    advance_calls_won,
    advance_calls_lost,
    advance_calls_victory,
    advance_calls_defeat,
    advance_calls_clock,
    advance_calls_radar,
    advance_calls_units,
    advance_calls_picture,
    advance_calls_send,
    advance_calls_timer,
    advance_calls_give
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AdvanceCall {
    AdvanceCalled called{};
    uint8_t argument_count{};
    AdvanceRef arguments[3]{};
    AdvanceRef result{};
};

inline constexpr AdvanceCall advance_calls[] = {
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 23}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 2}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 2}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 2}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 24}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_send, 3, {{advance_game, 9220}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 9492}, {-1, 1040386593}},
     {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 10036}, {-1, 1040386593}},
     {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 11668}, {-1, 1040386593}},
     {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 2}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 9}}, {-1, 0}},
    {advance_calls_phase, 2, {{advance_game, 97824}, {-1, 2}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 3}}, {-1, 0}},
    {advance_calls_ai, 1, {{-1, 42}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 2}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_send, 3, {{advance_game, 9220}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 1}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 256}},
    {advance_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 1}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_lost, 1, {{-1, 77}}, {-1, 1}},
    {advance_calls_defeat, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 1}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_lost, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 2}},
    {advance_calls_lost, 1, {{-1, 77}}, {-1, 256}},
    {advance_calls_defeat, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 1}},
    {advance_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_lost, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 1}},
    {advance_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 1}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_give, 3, {{advance_game, 9220}, {advance_game, 9492}, {-1, 832821002}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_give, 3, {{advance_game, 9220}, {advance_game, 9492}, {-1, 996499520}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 11668}, {-1, 1057719583}},
     {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 9}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_send, 3, {{advance_game, 11668}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_units, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_radar, 0, {}, {-1, 57}},
    {advance_calls_picture, 1, {{-1, 57}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 3}},
    {advance_calls_timer, 0, {}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 1}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 1}},
    {advance_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 2}},
    {advance_calls_lost, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 9}}, {-1, 0}},
    {advance_calls_check, 1, {{advance_session, 0}}, {-1, 0}},
    {advance_calls_kind, 1, {{-1, 76}}, {-1, 1}},
    {advance_calls_won, 1, {{-1, 77}}, {-1, 1}},
    {advance_calls_victory, 1, {{-1, 4294967295}}, {-1, 0}},
    {advance_calls_clock, 0, {}, {-1, 100}},
    {advance_calls_give,
     3,
     {{advance_game, 11668}, {advance_game, 9220}, {-1, 1053609164}},
     {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 9492}, {-1, 1048576000}},
     {-1, 0}},
    {advance_calls_give,
     3,
     {{advance_game, 9220}, {advance_game, 9764}, {-1, 1048576000}},
     {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
    {advance_calls_paths, 2, {{advance_search, 0}, {-1, 1}}, {-1, 0}},
    {advance_calls_refresh, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases rpkpptgwzp.

// Reference cases, generated: set nwjsjghjzm, 3 cases. Do not edit by hand.
enum PublishBuffer : int8_t { publish_session, publish_title, publish_connection };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PublishRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PublishCase {
    PublishRef target{};
    PublishRef caption{};
    uint32_t unused{};
    uint32_t one{};
    uint32_t two{};
    uint32_t three{};
    uint32_t four{};
    PublishRef session_connection{};
    uint8_t title_text[20]{};
    PublishRef connection_table{};
    uint32_t result{};
    /// Index into publish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into publish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PublishCase publish_cases[] = {
    {{publish_session, 0},
     {publish_title, 0},
     99u,
     71u,
     72u,
     73u,
     74u,
     {-1, 0},
     {66u,  97u,  116u, 116u, 108u, 101u, 32u,  111u, 102u, 32u,
      116u, 104u, 101u, 32u,  82u,  105u, 118u, 101u, 114u, 0u},
     {publish_connection, 4},
     0u,
     0,
     0,
     0,
     1},
    {{publish_session, 0},
     {publish_title, 0},
     99u,
     71u,
     72u,
     73u,
     74u,
     {publish_connection, 0},
     {66u,  97u,  116u, 116u, 108u, 101u, 32u,  111u, 102u, 32u,
      116u, 104u, 101u, 32u,  82u,  105u, 118u, 101u, 114u, 0u},
     {publish_connection, 4},
     1u,
     0,
     26,
     1,
     3},
    {{publish_session, 0},
     {publish_title, 0},
     99u,
     71u,
     72u,
     73u,
     74u,
     {publish_connection, 0},
     {66u,  97u,  116u, 116u, 108u, 101u, 32u,  111u, 102u, 32u,
      116u, 104u, 101u, 32u,  82u,  105u, 118u, 101u, 114u, 0u},
     {publish_connection, 4},
     0u,
     26,
     26,
     4,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PublishChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PublishChange publish_changes[] = {
    {publish_session, 0, 0x42},    {publish_session, 1, 0x61},    {publish_session, 2, 0x74},
    {publish_session, 3, 0x74},    {publish_session, 4, 0x6c},    {publish_session, 5, 0x65},
    {publish_session, 6, 0x20},    {publish_session, 7, 0x6f},    {publish_session, 8, 0x66},
    {publish_session, 9, 0x20},    {publish_session, 10, 0x74},   {publish_session, 11, 0x68},
    {publish_session, 12, 0x65},   {publish_session, 13, 0x20},   {publish_session, 14, 0x52},
    {publish_session, 15, 0x69},   {publish_session, 16, 0x76},   {publish_session, 17, 0x65},
    {publish_session, 18, 0x72},   {publish_session, 1280, 0x50}, {publish_session, 1329, 0x10},
    {publish_session, 1331, 0x38}, {publish_session, 1344, 0x47}, {publish_session, 1348, 0x48},
    {publish_session, 1352, 0x49}, {publish_session, 1356, 0x4a}, {publish_session, 0, 0x42},
    {publish_session, 1, 0x61},    {publish_session, 2, 0x74},    {publish_session, 3, 0x74},
    {publish_session, 4, 0x6c},    {publish_session, 5, 0x65},    {publish_session, 6, 0x20},
    {publish_session, 7, 0x6f},    {publish_session, 8, 0x66},    {publish_session, 9, 0x20},
    {publish_session, 10, 0x74},   {publish_session, 11, 0x68},   {publish_session, 12, 0x65},
    {publish_session, 13, 0x20},   {publish_session, 14, 0x52},   {publish_session, 15, 0x69},
    {publish_session, 16, 0x76},   {publish_session, 17, 0x65},   {publish_session, 18, 0x72},
    {publish_session, 1280, 0x50}, {publish_session, 1329, 0x10}, {publish_session, 1331, 0x38},
    {publish_session, 1344, 0x47}, {publish_session, 1348, 0x48}, {publish_session, 1352, 0x49},
    {publish_session, 1356, 0x4a},
};

enum PublishCalled : uint8_t { publish_calls_trace, publish_calls_copy, publish_calls_publish };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PublishCall {
    PublishCalled called{};
    uint8_t argument_count{};
    PublishRef arguments[3]{};
    PublishRef result{};
};

inline constexpr PublishCall publish_calls[] = {
    {publish_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {publish_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {publish_calls_copy, 3, {{publish_session, 0}, {publish_title, 0}, {-1, 180}}, {-1, 0}},
    {publish_calls_publish,
     3,
     {{publish_connection, 0}, {publish_session, 1280}, {-1, 0}},
     {-1, 0}},
    {publish_calls_trace, 1, {{-3, 0}}, {-1, 0}},
    {publish_calls_copy, 3, {{publish_session, 0}, {publish_title, 0}, {-1, 180}}, {-1, 0}},
    {publish_calls_publish,
     3,
     {{publish_connection, 0}, {publish_session, 1280}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases nwjsjghjzm.

constexpr int sweep = -1;

struct Expected {
    int operation{};
    AdvanceRef args[3]{};
    uint8_t count{};
    uint32_t result{};
};

/// Represents a plain argument in a call.
AdvanceRef word(uint32_t value) {
    return {-1, value};
}

struct Match {
    KingdomsGame game{};
    KingdomsGame expected{};
    media::video::DisplayTables display{};
    sim::core::units::UnitEnv world{};
    sim::combat::Announcements announcements{world};
    FinishHooks finish{};
    std::vector<Expected> calls{};
    size_t cursor{};
    uint8_t defeated[10]{};
    uint8_t expected_defeat[10]{};
    KingdomsUnit units[2]{};
    KingdomsUnitDef defs[2]{};
    sim::map::UnitGridCell cell{};
    uint32_t link{};
    uint8_t los{};
    uint16_t sight{};

    static Match& of(void* p) { return *static_cast<Match*>(p); }

    /// Keeps each call's argument widths and buffer identity across the four sets.
    template <class Case, class Call, class Map>
    void load(const Case& c, const Call& table, Map operation) {
        game.local_seat = c.game_local;
        game.finish_clock = c.game_finish;
        game.link_flags = c.game_flags;
        for (const auto& row : std::span(table).subspan(c.first_call, c.call_count)) {
            Expected event{operation(row.called)};
            event.count = row.argument_count;
            for (unsigned i = 0; i < event.count; ++i)
                event.args[i] = {row.arguments[i].buffer, row.arguments[i].offset};
            event.result = static_cast<uint32_t>(row.result.offset);
            calls.push_back(event);
        }
    }

    /// Consumes one expected call and checks every argument before returning the answer.
    uint32_t take(int operation, std::initializer_list<AdvanceRef> args = {}) {
        OA_CHECK(cursor < calls.size());
        if (cursor == calls.size())
            return {};
        const auto& e = calls[cursor++];
        OA_CHECK(e.operation == operation);
        OA_CHECK(e.count == args.size());
        size_t index = 0;
        for (auto arg : args) {
            OA_CHECK(e.args[index].buffer == arg.buffer);
            OA_CHECK(e.args[index].offset == arg.offset);
            ++index;
        }
        return e.result;
    }

    /// Sets up a real removal so the sweep and the following marker can be observed separately.
    void prepare_sweep(uint8_t seat) {
        auto& player = game.players[seat];
        player.units_begin = 1;
        player.units_end = 1;
        player.unit_limit = 2;
        player.index = seat;
        units[1].seat = seat + 1u;
        units[1].seat_byte = seat;
        units[1].slot_index = 1;
        units[1].flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_DYING;
        world.units = units;
        world.unit_count = 2;
        units[1].def = 1;
        world.defs = defs;
        world.def_count = 2;
        world.los_bytes = &los;
        world.sight_words = &sight;
        world.map.unit_grid = &cell;
        world.footprint.context = this;
        world.footprint.grid_link = [](void* p, KingdomsUnit&) { return &of(p).link; };
        world.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        world.calls.context = this;
        world.calls.mission_removed = [](void* p, KingdomsGame&, KingdomsUnit& unit) {
            of(p).take(sweep, {word(unit.seat_byte)});
        };
        world.calls.notify_removed = [](void*, KingdomsUnit&) {};
    }

    Match() {
        world.game = &game;
        display.time_scale = 1000;
        finish.context = this;
        finish.display = &display;
        finish.announcements = &announcements;
        finish.clock.context = this;
        finish.clock.seconds = [](void* p) { return of(p).take(advance_calls_clock) / 1000.0; };
        finish.victory = [](void* p, int32_t stamp) {
            auto& m = of(p);
            OA_CHECK(m.game.link_flags == m.expected.link_flags);
            m.take(advance_calls_victory, {word(static_cast<uint32_t>(stamp))});
        };
        finish.defeat = [](void* p, int32_t stamp) {
            auto& m = of(p);
            OA_CHECK(m.game.link_flags == m.expected.link_flags);
            m.take(advance_calls_defeat, {word(static_cast<uint32_t>(stamp))});
        };
        finish.sweep_enabled = [](void* p) {
            return static_cast<uint8_t>(of(p).take(advance_calls_check, {{advance_session, 0}}));
        };
        finish.store_defeat = [](void* p, KingdomsPlayer& player, uint8_t value) {
            auto& m = of(p);
            OA_CHECK(m.cursor == m.calls.size());
            OA_CHECK(player.unit_limit == 1);
            m.defeated[&player - m.game.players] = value;
        };
    }

    /// Applies every recorded change to the starting image and compares all bytes.
    template <class Case, class Changes>
    void verify(const Case& c, const Changes& changes) {
        OA_CHECK(cursor == calls.size());
        for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == 0);
            if constexpr (std::is_same_v<Case, ClearCase>) {
                // The record owner stores the defeat marker separately from the sweep.
                if (change.offset < offsetof(KingdomsGame, finish_clock)) {
                    const auto seat =
                        (change.offset - offsetof(KingdomsGame, players)) / sizeof(KingdomsPlayer);
                    OA_CHECK(seat == c.seat);
                    expected_defeat[seat] = change.value;
                    expected.players[seat].unit_limit = 1;
                    continue;
                }
            }
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(defeated, expected_defeat, sizeof(defeated)) == 0);
        OA_CHECK(std::memcmp(&game, &expected, sizeof(game)) == 0);
    }
};

#ifndef _WIN32
void check_missing_panel() {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        KingdomsGame game{};
        game.finish_clock = -1;
        net_mark_respawn_wait(game, 0, {});
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, "not implemented: ui_hud_show_victory_text\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_finish() {
    for (const auto& c : expiry_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, expiry_calls, [](ExpiryCalled) { return advance_calls_clock; });
        m->expected = m->game;
        net_check_finish_clock(m->game, m->finish);
        m->verify(c, expiry_changes);
    }
    for (const auto& c : mark_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, mark_calls, [](MarkCalled op) {
            return op == mark_calls_clock ? advance_calls_clock : advance_calls_victory;
        });
        m->expected = m->game;
        net_mark_respawn_wait(m->game, c.seat, m->finish);
        m->verify(c, mark_changes);
    }
    for (const auto& c : clear_cases) {
        auto m = std::make_unique<Match>();
        m->load(c, clear_calls, [](ClearCalled op) {
            constexpr int operations[]{
                advance_calls_defeat, advance_calls_clock, advance_calls_check, sweep
            };
            return operations[op];
        });
        m->prepare_sweep(c.seat);
        m->expected = m->game;
        net_clear_respawn_wait(m->game, c.seat, m->finish);
        m->verify(c, clear_changes);
    }
}

struct Tick : Match {
    sim::map::PathSearch search{};
    sim::movement::SearchStores stores{};
    StatusState state{search, stores};
    sim::orders::SeatPicture pictures[10]{};
    sim::orders::BuildSquadTable roster{};
    sim::ai::knowledge::SeatHooks ai{};
    KingdomsPlayerPool pool{};
    KingdomsPlayerInfo info{};
    uint32_t seed{};
    uint32_t elapsed{};
    uint32_t delta{1};
    int32_t active[10]{1};
    bool paths{};
    bool ai_stepped{};

    static Tick& tick(void* p) { return *static_cast<Tick*>(p); }

    AdvanceRef player_ref(const KingdomsPlayer& player) const {
        const auto seat = &player - game.players;
        return {
            advance_game,
            static_cast<int64_t>(
                offsetof(KingdomsGame, players) + static_cast<size_t>(seat) * sizeof(KingdomsPlayer)
            )
        };
    }

    /// Checks the real path pass before the first seat or timer callback.
    void check_paths() {
        OA_CHECK(state.caller.game == (paths ? &game : nullptr));
        OA_CHECK(search.pass_count == (paths ? 1 : 0));
    }

    explicit Tick(const AdvanceCase& c) {
        load(c, advance_calls, [](AdvanceCalled op) { return op; });
        game.sim_tick = c.game_tick;
        game.periodic_seat = c.game_viewer;
        game.phase_timer.phase_marks = c.game_timeline;
        game.phase_timer.sampling = 1;
        game.mission = c.game_mission;
        game.mission_end = c.game_end;
        game.player_count = 1;
        game.ai_search = static_cast<oa_ref32>(c.game_search.buffer);
        auto& player = game.players[0];
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.index = c.game_index;
        player.unit_limit = c.game_limit;
        player.units_built = c.game_pos;
        player.pos_tick = c.game_stamp;
        player.schedule_tick = c.game_due;
        player.squad_group = c.game_squad;
        player.player_info = static_cast<oa_ref32>(c.game_setup.buffer);
        player.float_object = static_cast<oa_ref32>(c.game_store.buffer);
        std::copy_n(c.game_share, 10, player.share_with);
        player.team_seat[0] = c.game_team;
        game.players[9].float_object = c.game_store9.buffer == advance_pool ? advance_pool : 0;
        std::copy_n(c.game_share9, 10, game.players[9].share_with);
        game.players[9].occupied = c.game_used9;
        game.players[9].status = c.game_kind9;
        game.players[9].schedule_tick = c.game_time9;
        game.players[10].occupied = c.game_used10;
        game.players[10].status = c.game_kind10;
        game.players[10].schedule_tick = c.game_time10;
        info.flags_hi = c.info_flags;
        pool.level = std::bit_cast<float>(c.pool_level);
        pool.cap = std::bit_cast<float>(c.pool_cap);
        search.end_a = c.search_first;
        search.end_b = c.search_batch;
        search.share_numerator = -60;
        state.caller.active_counts = active;
        state.status_count = c.counter;
        state.finish = finish;
        expected = game;

        paths = !calls.empty() && calls.front().operation == advance_calls_paths;
        if (paths) {
            const auto& call = calls.front();
            OA_CHECK(call.args[0].buffer == advance_search);
            OA_CHECK(call.args[0].offset == 0);
            OA_CHECK(call.count == 2);
            ++cursor;
        }
        state.clock.context = this;
        state.clock.read_cycles = [](void* p) -> uint64_t {
            auto& m = tick(p);
            m.check_paths();
            OA_CHECK(m.cursor < m.calls.size());
            if (m.cursor == m.calls.size())
                return {};
            const auto& call = m.calls[m.cursor++];
            OA_CHECK(call.operation == advance_calls_phase);
            OA_CHECK(call.args[0].buffer == advance_game);
            OA_CHECK(call.args[0].offset == offsetof(KingdomsGame, phase_timer));
            const auto slot = call.args[1].offset;
            OA_CHECK(slot >= 0 && slot < 43);
            if (slot >= 0 && slot < 43)
                m.expected.phase_timer.accum[slot].low += m.delta;
            m.elapsed += m.delta;
            m.delta *= 2;
            m.expected.phase_timer.sample_lo = m.elapsed;
            return m.elapsed;
        };
        state.nearby.context = this;
        state.nearby.refresh_counts = [](void* p, sim::orders::SeatPicture& picture) {
            auto& m = tick(p);
            m.check_paths();
            const auto seat = static_cast<uint32_t>(&picture - m.pictures);
            m.take(advance_calls_refresh, {word(seat)});
        };
        for (unsigned i = 0; i < 10; ++i)
            state.pictures[i] = &pictures[i];
        auto& links = ai.orders.sites.links;
        links.context = this;
        links.seat_at = [](void* p, oa_ref32) {
            auto& m = tick(p);
            m.ai_stepped = true;
            return &m.game.players[0];
        };
        links.unit_at = [](void* p, oa_ref32) { return tick(p).units; };
        auto& h = state.hooks;
        h.context = this;
        h.squads = [](void* p, oa_ref32 ref) -> SquadStep {
            auto& m = tick(p);
            m.check_paths();
            m.take(advance_calls_ai, {word(ref)});
            return {m.roster, {m.units, m.units}, m.seed, m.ai};
        };
        h.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            OA_CHECK(ref == advance_info);
            return tick(p).info;
        };
        h.pool = [](void* p, oa_ref32 ref) -> const KingdomsPlayerPool& {
            OA_CHECK(ref == advance_pool);
            return tick(p).pool;
        };
        h.mission_kind = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_kind, {word(ref)}));
        };
        h.won = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_won, {word(ref)}));
        };
        h.lost = [](void* p, oa_ref32 ref) {
            return static_cast<int32_t>(tick(p).take(advance_calls_lost, {word(ref)}));
        };
        h.radar = [](void* p) { return tick(p).take(advance_calls_radar); };
        h.mark_units = [](void* p, oa_ref32 ref) {
            tick(p).take(advance_calls_units, {word(ref)});
        };
        h.refresh_map = [](void* p, oa_ref32 ref) {
            tick(p).take(advance_calls_picture, {word(ref)});
        };
        h.send_status = [](void* p, KingdomsPlayer& source, uint32_t target, uint8_t flag) {
            auto& m = tick(p);
            m.take(advance_calls_send, {m.player_ref(source), word(target), word(flag)});
        };
        h.step_countdown = [](void* p) { tick(p).take(advance_calls_timer); };
        h.give = [](void* p, KingdomsPlayer& source, KingdomsPlayer& target, float amount) {
            auto& m = tick(p);
            m.take(
                advance_calls_give,
                {m.player_ref(source), m.player_ref(target), word(std::bit_cast<uint32_t>(amount))}
            );
        };
    }

    void run(const AdvanceCase& c) {
        net_tick_player_status(game, c.iterations, c.left, state);
        check_paths();
        if (paths && search.empty_count == 0) {
            const auto divisor = calls.front().args[1].offset;
            OA_CHECK(search.seat_share[0] * divisor == -60);
        }
        OA_CHECK(ai_stepped == std::any_of(calls.begin(), calls.end(), [](const Expected& e) {
                     return e.operation == advance_calls_ai;
                 }));
        OA_CHECK(state.status_count == (c.counter_written ? c.counter_after : c.counter));
        verify(c, advance_changes);
    }
};

/// Checks the session update's success convention and its two outstanding differences.
void check_session() {
    namespace session = oa::netgame::session;
    namespace dp = oa::netgame::dplay;
    for (const auto& c : publish_cases) {
        auto engine = std::make_unique<dp::Engine>();
        auto live = std::make_unique<session::Session>();
        KingdomsNetSession expected{};
        for (auto change : std::span(publish_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == publish_session);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        const auto calls = std::span(publish_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls.front().called == publish_calls_trace);
        const bool connected = c.session_connection.buffer == publish_connection;
        if (connected) {
            OA_CHECK(calls.size() == 3);
            OA_CHECK(calls[1].called == publish_calls_copy);
            OA_CHECK(calls[1].arguments[2].offset == 180);
            OA_CHECK(calls[2].called == publish_calls_publish);
            OA_CHECK(calls[2].arguments[1].offset == offsetof(KingdomsNetSession, desc_size));
            live->initialized = true;
            live->backend.engine = engine.get();
            engine->state = calls[2].result.offset == 0 ? dp::EngineState::open_host
                                                        : dp::EngineState::open_client;
        }
        const auto* name = reinterpret_cast<const char*>(c.title_text);
        const auto result = session::session_update_game_info(live.get(), name);
        OA_CHECK((result == dp::result::ok) == (c.result != 0));
        if (!connected) {
            OA_CHECK(live->session_name[0] == 0);
            OA_CHECK(c.change_count == 0);
            continue;
        }
        OA_CHECK(std::strcmp(expected.session_name, name) == 0);
        OA_CHECK(expected.desc_size == 80);
        OA_CHECK(expected.desc_user1 == c.one && expected.desc_user2 == c.two);
        OA_CHECK(expected.desc_user3 == c.three && expected.desc_user4 == c.four);
        OA_CHECK(
            std::string_view(live->session_name) == std::string_view(expected.session_name, 16)
        );
        OA_CHECK(std::strcmp(live->session_name, expected.session_name) != 0);
        for (auto user : live->desc.user)
            OA_CHECK(user == 0);
        if (c.result) {
            OA_CHECK(engine->desc.size == expected.desc_size);
            OA_CHECK(std::strcmp(engine->session_name, expected.session_name) == 0);
            OA_CHECK(engine->desc.user[0] != expected.desc_user1);
        }
    }
}

// clang-format off
// Reference cases, generated: set mygxztzgzy, 18 cases. Do not edit by hand.
enum MarkVisibleBuffer : int8_t { mark_visible_game, mark_visible_unit, mark_visible_defn, mark_visible_config_root, mark_visible_rules, mark_visible_info, mark_visible_coverage, mark_visible_grid };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkVisibleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MarkVisibleCase {
    const char* name{};
    uint32_t self{};
    uint16_t game_players{};
    uint8_t game_seat{};
    MarkVisibleRef game_begin{};
    MarkVisibleRef game_end{};
    uint32_t game_occupied{};
    MarkVisibleRef game_info{};
    MarkVisibleRef game_owned{};
    MarkVisibleRef game_last{};
    MarkVisibleRef game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    uint8_t game_status{};
    MarkVisibleRef game_grid{};
    uint32_t game_tick{};
    uint32_t unit_flags{};
    uint8_t unit_who{};
    MarkVisibleRef unit_owner{};
    MarkVisibleRef unit_type{};
    uint32_t unit_remaining{};
    uint32_t unit_deadline{};
    uint8_t unit_activity{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t defn_cost{};
    int16_t defn_radar{};
    int16_t defn_radius{};
    MarkVisibleRef config_root_options{};
    uint8_t rules_on{};
    uint8_t info_flags{};
    uint8_t coverage_visible{};
    uint16_t grid_bits{};
    MarkVisibleRef active{};
    MarkVisibleRef config{};
    /// Index into mark_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mark_visible_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MarkVisibleCase mark_visible_cases[] = {
    {"other", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 0, 1, 0, 0},
    {"alone", 0u, 1u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 1, 0, 0, 0},
    {"own", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 0u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 1, 1, 0, 0},
    {"open", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 1u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 2, 1, 0, 0},
    {"off", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 0u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 1u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 3, 1, 0, 0},
    {"dead", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 1280u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 4, 0, 0, 0},
    {"active", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 4u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 1u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 4, 1, 0, 0},
    {"seen", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 1u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 5, 1, 0, 0},
    {"mapped", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 0u, 0u, 0u, 1u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 6, 1, 0, 0},
    {"foreign", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 0u, 0u, 0u, 2u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 7, 1, 0, 0},
    {"outside", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, -65536, 0, 0, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 1u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 8, 1, 0, 0},
    {"high", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 655360, 2293760, 0u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 1u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 9, 1, 0, 0},
    {"near", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 1065353216u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 10, 3, 0, 1},
    {"near_later", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 350u, 0u, 0, 0, 0, 1065353216u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 13, 1, 1, 1},
    {"far", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 1065353216u, 0, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 14, 1, 2, 1},
    {"radar", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 0u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 3, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 15, 1, 3, 1},
    {"silent", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16781312u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 0u, 31u, 0u, 0, 0, 0, 0u, 3, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 16, 0, 4, 0},
    {"building", 0u, 2u, 0u, {mark_visible_game, 106440}, {mark_visible_unit, 0}, 1u, {mark_visible_info, 0}, {mark_visible_unit, 0}, {mark_visible_unit, 0}, {mark_visible_coverage, 0}, 2u, 2u, 1u, {mark_visible_grid, 0}, 200u, 16778496u, 1u, {mark_visible_game, 9220}, {mark_visible_defn, 0}, 1056964608u, 31u, 0u, 0, 0, 0, 0u, 3, 9, {mark_visible_rules, 0}, 1u, 0u, 0u, 0u, {mark_visible_game, 0}, {mark_visible_config_root, 0}, 16, 1, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkVisibleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MarkVisibleChange mark_visible_changes[] = {
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 204, 0x22},
    {mark_visible_unit, 205, 0x01},
    {mark_visible_unit, 305, 0x04},
    {mark_visible_unit, 305, 0x04},
    {mark_visible_unit, 305, 0x00},
    {mark_visible_unit, 305, 0x01},
    {mark_visible_unit, 305, 0x00},
};
enum MarkVisibleCalled : uint8_t { mark_visible_calls_search, mark_visible_calls_area };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MarkVisibleCall {
    MarkVisibleCalled called{};
    uint8_t argument_count{};
    MarkVisibleRef arguments[3]{};
    MarkVisibleRef result{};
};
inline constexpr MarkVisibleCall mark_visible_calls[] = {
    {mark_visible_calls_search, 3, {{-1, 1}, {mark_visible_unit, 104}, {-1, 9}}, {-1, 1}},
    {mark_visible_calls_search, 3, {{-1, 1}, {mark_visible_unit, 104}, {-1, 9}}, {-1, 1}},
    {mark_visible_calls_search, 3, {{-1, 1}, {mark_visible_unit, 104}, {-1, 9}}, {-1, 0}},
    {mark_visible_calls_area, 3, {{mark_visible_unit, 104}, {-1, 196608}, {-2, 0}}, {-1, 0}},
};
// End of reference cases mygxztzgzy.

// Reference cases, generated: set shygqsjqzr, 5 cases. Do not edit by hand.
enum RadarContactBuffer : int8_t { radar_contact_game, radar_contact_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarContactRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarContactCase {
    const char* name{};
    RadarContactRef slot{};
    uint8_t game_viewer{};
    uint32_t unit_flags{};
    uint8_t unit_who{};
    uint8_t unit_activity{};
    RadarContactRef active{};
    /// Index into radar_contact_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RadarContactCase radar_contact_cases[] = {
    {"dead", {radar_contact_unit, 0}, 0u, 0u, 1u, 0u, {radar_contact_game, 0}, 0, 0},
    {"other", {radar_contact_unit, 0}, 0u, 16777216u, 1u, 0u, {radar_contact_game, 0}, 0, 1},
    {"own", {radar_contact_unit, 0}, 0u, 16777216u, 0u, 0u, {radar_contact_game, 0}, 1, 0},
    {"hidden", {radar_contact_unit, 0}, 0u, 16777216u, 1u, 4u, {radar_contact_game, 0}, 1, 0},
    {"active", {radar_contact_unit, 0}, 0u, 16777248u, 2u, 1u, {radar_contact_game, 0}, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarContactChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarContactChange radar_contact_changes[] = {
    {radar_contact_unit, 305, 0x01},
    {radar_contact_unit, 305, 0x01},
};
// End of reference cases shygqsjqzr.

// Reference cases, generated: set xjtpvvyqmv, 7 cases. Do not edit by hand.
enum RadiusScanBuffer : int8_t { radius_scan_centre, radius_scan_game, radius_scan_cells, radius_scan_units, radius_scan_object, radius_scan_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadiusScanRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadiusScanCase {
    const char* name{};
    RadiusScanRef point{};
    int32_t radius{};
    RadiusScanRef visit{};
    int32_t centre_x{};
    int32_t centre_z{};
    RadiusScanRef game_cells{};
    int32_t game_columns{};
    int32_t game_rows{};
    RadiusScanRef cells_first{};
    RadiusScanRef cells_next{};
    int32_t units_x0{};
    int32_t units_z0{};
    RadiusScanRef units_child0{};
    RadiusScanRef units_next0{};
    int32_t units_x1{};
    int32_t units_z1{};
    RadiusScanRef units_child1{};
    RadiusScanRef units_next1{};
    int32_t units_x2{};
    int32_t units_z2{};
    RadiusScanRef units_child2{};
    RadiusScanRef units_next2{};
    RadiusScanRef object_table{};
    uint32_t methods_check{};
    RadiusScanRef active{};
    /// Index into radius_scan_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadiusScanCase radius_scan_cases[] = {
    {"origin", {radius_scan_centre, 0}, 327680, {radius_scan_object, 0}, 0, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 0, 2},
    {"large", {radius_scan_centre, 0}, 9830400, {radius_scan_object, 0}, 6553600, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 2, 3},
    {"clip", {radius_scan_centre, 0}, 327680, {radius_scan_object, 0}, 4587520, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 5, 0},
    {"edge", {radius_scan_centre, 0}, 131072, {radius_scan_object, 0}, 8323072, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 5, 1},
    {"empty", {radius_scan_centre, 0}, 131072, {radius_scan_object, 0}, 15728640, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 6, 0},
    {"zero", {radius_scan_centre, 0}, 0, {radius_scan_object, 0}, 0, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 196608, 262144, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 6, 1},
    {"fraction", {radius_scan_centre, 0}, 65536, {radius_scan_object, 0}, 262144, 0, {radius_scan_cells, 0}, 2, 1, {radius_scan_units, 0}, {radius_scan_units, 624}, 0, 0, {radius_scan_units, 312}, {-1, 0}, 327681, 2, {-1, 0}, {-1, 0}, 8388608, 0, {-1, 0}, {-1, 0}, {radius_scan_methods, 0}, 12753936u, {radius_scan_game, 0}, 7, 1},
};
enum RadiusScanCalled : uint8_t { radius_scan_calls_touch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadiusScanCall {
    RadiusScanCalled called{};
    uint8_t argument_count{};
    RadiusScanRef arguments[2]{};
    RadiusScanRef result{};
};
inline constexpr RadiusScanCall radius_scan_calls[] = {
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 0}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 312}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 0}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 312}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 624}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 624}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 0}}, {-1, 0}},
    {radius_scan_calls_touch, 2, {{radius_scan_object, 0}, {radius_scan_units, 312}}, {-1, 0}},
};
// End of reference cases xjtpvvyqmv.
// clang-format on

/// Start with the object's original bytes and apply only the recorded changes.
template <class Case, class Changes>
void check_changed_unit(
    KingdomsUnit original,
    const KingdomsUnit& after,
    const Case& c,
    const Changes& changes,
    int buffer
) {
    auto bytes = std::as_writable_bytes(std::span{&original, 1});
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& d = changes[c.first_change + i];
        OA_CHECK(d.buffer == buffer && d.offset < bytes.size());
        if (d.offset < bytes.size())
            bytes[d.offset] = std::byte{d.value};
    }
    OA_CHECK(std::memcmp(&original, &after, sizeof after) == 0);
}

struct SightCalls {
    const MarkVisibleCase& c;
    uint32_t calls{};

    const MarkVisibleCall& next(MarkVisibleCalled kind, const sim::map::CellPoint& point) {
        OA_CHECK(calls < c.call_count);
        const auto& call = mark_visible_calls[c.first_call + calls++];
        OA_CHECK(call.called == kind);
        OA_CHECK(point.x == c.unit_x && point.y == c.unit_y && point.z == c.unit_z);
        return call;
    }
};

void check_visibility() {
    for (const auto& c : radar_contact_cases) {
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.seat_byte = c.unit_who;
        unit.activity = c.unit_activity;
        const KingdomsUnit original = unit;
        mark_radar_contact(c.game_viewer, unit);
        check_changed_unit(original, unit, c, radar_contact_changes, radar_contact_unit);
    }
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : mark_visible_cases) {
        game->player_count = c.game_players;
        game->periodic_seat = c.game_seat;
        game->sim_tick = c.game_tick;
        auto& player = game->players[0];
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.los_pitch = c.game_pitch;
        player.los_rows = c.game_rows;
        player.units_begin = player.units_end = 1;
        KingdomsPlayerInfo info{};
        info.flags_hi = c.info_flags;
        KingdomsUnit pool[2]{};
        auto& unit = pool[1];
        unit.flags = c.unit_flags;
        unit.seat_byte = c.unit_who;
        unit.seat = 1;
        unit.def = 1;
        unit.build_remaining = std::bit_cast<float>(c.unit_remaining);
        unit.callback_cleared = c.unit_deadline;
        unit.activity = c.unit_activity;
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        KingdomsUnitDef types[2]{};
        types[1].cloak_cost = std::bit_cast<float>(c.defn_cost);
        types[1].radar_distance = c.defn_radar;
        types[1].min_cloak_distance = c.defn_radius;
        sim::map::MapWorld world{};
        world.game = game.get();
        world.units = pool;
        world.units_end = pool + 1;
        world.definitions = types;
        world.definition_count = 2;
        KingdomsMatchSettings settings{};
        settings.los_on = c.rules_on;
        uint8_t coverage[4] = {c.coverage_visible};
        uint16_t grid[4] = {c.grid_bits};
        sim::visibility::SightBuffers sight{};
        sight.grid = grid;
        sight.los[0] = coverage;
        SightCalls calls{c};
        RadarSightHooks hooks{};
        hooks.context = &calls;
        hooks.area = [](void* owner,
                        const sim::map::CellPoint& point,
                        int32_t radius,
                        void (*)(void*, KingdomsUnit&),
                        void*) {
            auto& log = *static_cast<SightCalls*>(owner);
            const auto& call = log.next(mark_visible_calls_area, point);
            OA_CHECK(call.arguments[0].buffer == mark_visible_unit);
            OA_CHECK(call.arguments[1].offset == radius);
        };
        hooks.nearby =
            [](void* owner, int32_t seat, const sim::map::CellPoint& point, int32_t radius) {
                auto& log = *static_cast<SightCalls*>(owner);
                const auto& call = log.next(mark_visible_calls_search, point);
                OA_CHECK(call.arguments[0].offset == seat);
                OA_CHECK(call.arguments[1].buffer == mark_visible_unit);
                OA_CHECK(call.arguments[2].offset == radius);
                return static_cast<int32_t>(call.result.offset);
            };
        const KingdomsUnit original = unit;
        net_mark_units_to_draw(world, info, settings, sight, hooks);
        OA_CHECK(calls.calls == c.call_count);
        check_changed_unit(original, unit, c, mark_visible_changes, mark_visible_unit);
    }
}

void check_radius_scan() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : radius_scan_cases) {
        game->unit_grid_x = c.game_columns;
        game->unit_grid_y = c.game_rows;
        game->unit_array_begin = 1;
        sim::map::GridCell cells[2]{};
        KingdomsUnit pool[4]{};
        const auto slot = [](RadiusScanRef ref) -> oa_ref32 {
            if (ref.buffer < 0)
                return 0;
            OA_CHECK(ref.buffer == radius_scan_units);
            return 1 +
                   static_cast<oa_ref32>(ref.offset) / static_cast<oa_ref32>(sizeof(KingdomsUnit));
        };
        cells[0].head = slot(c.cells_first);
        cells[1].head = slot(c.cells_next);
        const int32_t x[] = {c.units_x0, c.units_x1, c.units_x2};
        const int32_t z[] = {c.units_z0, c.units_z1, c.units_z2};
        const RadiusScanRef children[] = {c.units_child0, c.units_child1, c.units_child2};
        const RadiusScanRef next[] = {c.units_next0, c.units_next1, c.units_next2};
        for (int n = 0; n < 3; ++n) {
            auto& unit = pool[n + 1];
            unit.pos_x = x[n];
            unit.pos_z = z[n];
            const auto child = slot(children[n]);
            unit.chain =
                child ? game->unit_array_begin + child * static_cast<oa_ref32>(sizeof(KingdomsUnit))
                      : 0;
            unit.chain_next = slot(next[n]);
        }
        sim::map::MapWorld world{};
        world.game = game.get();
        world.units = pool;
        world.units_end = pool + 3;
        world.world_grid = cells;
        std::vector<KingdomsUnit*> visits;
        sim::map::sim_visit_area(
            {c.centre_x, 0, c.centre_z},
            c.radius,
            world,
            [](void* context, KingdomsUnit& unit) {
                static_cast<std::vector<KingdomsUnit*>*>(context)->push_back(&unit);
            },
            &visits
        );
        OA_CHECK(visits.size() == c.call_count);
        for (uint32_t n = 0; n < c.call_count && n < visits.size(); ++n) {
            const auto& call = radius_scan_calls[c.first_call + n];
            OA_CHECK(visits[n] == pool + slot(call.arguments[1]));
        }
    }
}

// Reference cases, generated: set npyjsjgqqt, 41 cases. Do not edit by hand.
enum PlayingPeopleBuffer : int8_t { playing_people_game, playing_people_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayingPeopleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayingPeopleCase {
    const char* name{};
    uint32_t game_occupied0{};
    PlayingPeopleRef game_info0{};
    int32_t game_built0{};
    uint16_t game_left0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied4{};
    PlayingPeopleRef game_info4{};
    int32_t game_built4{};
    uint16_t game_left4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_occupied9{};
    PlayingPeopleRef game_info9{};
    int32_t game_built9{};
    uint16_t game_left9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint8_t info_role0{};
    uint8_t info_marks0{};
    uint8_t info_role4{};
    uint8_t info_marks4{};
    uint8_t info_role9{};
    uint8_t info_marks9{};
    PlayingPeopleRef match_ref{};
    int32_t result{};
};

inline constexpr PlayingPeopleCase playing_people_cases[] = {
    {"people",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     3},
    {"a beaten watcher",
     1u,
     {playing_people_info, 0},
     5,
     0u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     2},
    {"own computer",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     2},
    {"computer elsewhere",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     2},
    {"beaten computer",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     2},
    {"not begun",
     1u,
     {playing_people_info, 0},
     0,
     0u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     0,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     2},
    {"watching",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     1u,
     2u,
     1u,
     1u,
     1u,
     {playing_people_game, 0},
     0},
    {"other marks",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     2u,
     2u,
     2u,
     1u,
     254u,
     {playing_people_game, 0},
     2},
    {"absent",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     10u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     2u,
     10u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     10u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"empty",
     0u,
     {playing_people_info, 0},
     0,
     0u,
     0u,
     10u,
     0u,
     {playing_people_info, 156},
     0,
     0u,
     0u,
     10u,
     0u,
     {playing_people_info, 312},
     0,
     0u,
     0u,
     10u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {playing_people_game, 0},
     0},
    {"own role",
     1u,
     {playing_people_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     5,
     3u,
     3u,
     9u,
     2u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 0",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     4u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     1u,
     9u,
     1u,
     2u,
     1u,
     0u,
     1u,
     2u,
     {playing_people_game, 0},
     2},
    {"mixed 1",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     1u,
     0u,
     0u,
     {playing_people_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     3u,
     1u,
     9u,
     1u,
     2u,
     1u,
     0u,
     2u,
     2u,
     {playing_people_game, 0},
     2},
    {"mixed 2",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     3u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     2u,
     2u,
     1u,
     {playing_people_game, 0},
     2},
    {"mixed 3",
     0u,
     {playing_people_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     0u,
     1u,
     9u,
     1u,
     0u,
     2u,
     1u,
     0u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 4",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     3u,
     0u,
     0u,
     {playing_people_info, 156},
     7,
     3u,
     4u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     2u,
     9u,
     1u,
     2u,
     0u,
     2u,
     1u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 5",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     4u,
     10u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     0u,
     {playing_people_info, 312},
     0,
     3u,
     1u,
     9u,
     0u,
     0u,
     2u,
     0u,
     2u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 6",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     3u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     2u,
     10u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     1u,
     0u,
     2u,
     0u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 7",
     1u,
     {playing_people_info, 0},
     0,
     0u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     0u,
     2u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 8",
     0u,
     {playing_people_info, 0},
     7,
     3u,
     4u,
     0u,
     0u,
     {playing_people_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     0u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 9",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     2u,
     1u,
     0u,
     2u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 10",
     0u,
     {playing_people_info, 0},
     7,
     3u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     2u,
     9u,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 11",
     0u,
     {playing_people_info, 0},
     7,
     0u,
     4u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     4u,
     10u,
     1u,
     {playing_people_info, 312},
     0,
     3u,
     2u,
     9u,
     1u,
     2u,
     2u,
     2u,
     2u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 12",
     0u,
     {playing_people_info, 0},
     0,
     0u,
     3u,
     0u,
     0u,
     {playing_people_info, 156},
     7,
     3u,
     4u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     0u,
     4u,
     9u,
     1u,
     0u,
     1u,
     0u,
     2u,
     1u,
     {playing_people_game, 0},
     0},
    {"mixed 13",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     0u,
     4u,
     9u,
     1u,
     1u,
     1u,
     1u,
     0u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 14",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     4u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     2u,
     {playing_people_game, 0},
     2},
    {"mixed 15",
     0u,
     {playing_people_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     2u,
     9u,
     1u,
     0u,
     1u,
     1u,
     2u,
     2u,
     {playing_people_game, 0},
     0},
    {"mixed 16",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     0u,
     3u,
     9u,
     0u,
     0u,
     0u,
     2u,
     1u,
     1u,
     {playing_people_game, 0},
     0},
    {"mixed 17",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     2u,
     0u,
     0u,
     {playing_people_info, 156},
     7,
     0u,
     3u,
     4u,
     0u,
     {playing_people_info, 312},
     7,
     3u,
     1u,
     9u,
     1u,
     1u,
     2u,
     2u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 18",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     1u,
     0u,
     1u,
     {playing_people_info, 156},
     0,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     3u,
     9u,
     0u,
     2u,
     1u,
     0u,
     1u,
     2u,
     {playing_people_game, 0},
     1},
    {"mixed 19",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     3u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     3u,
     2u,
     10u,
     0u,
     0u,
     1u,
     1u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 20",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     4u,
     10u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 21",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     1u,
     4u,
     0u,
     {playing_people_info, 312},
     7,
     3u,
     1u,
     9u,
     2u,
     2u,
     2u,
     2u,
     1u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 22",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     1u,
     10u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     2u,
     4u,
     0u,
     {playing_people_info, 312},
     7,
     3u,
     4u,
     9u,
     1u,
     0u,
     1u,
     2u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 23",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     3u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     3u,
     10u,
     1u,
     {playing_people_info, 312},
     0,
     3u,
     1u,
     9u,
     2u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {playing_people_game, 0},
     1},
    {"mixed 24",
     0u,
     {playing_people_info, 0},
     0,
     0u,
     3u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     2u,
     4u,
     0u,
     {playing_people_info, 312},
     0,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 25",
     1u,
     {playing_people_info, 0},
     0,
     3u,
     1u,
     0u,
     0u,
     {playing_people_info, 156},
     0,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     3u,
     10u,
     1u,
     2u,
     0u,
     0u,
     0u,
     2u,
     {playing_people_game, 0},
     1},
    {"mixed 26",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     1u,
     9u,
     1u,
     0u,
     1u,
     0u,
     0u,
     2u,
     {playing_people_game, 0},
     1},
    {"mixed 27",
     1u,
     {playing_people_info, 0},
     7,
     0u,
     4u,
     0u,
     1u,
     {playing_people_info, 156},
     0,
     3u,
     3u,
     4u,
     1u,
     {playing_people_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     1u,
     2u,
     0u,
     2u,
     0u,
     {playing_people_game, 0},
     0},
    {"mixed 28",
     1u,
     {playing_people_info, 0},
     0,
     0u,
     2u,
     0u,
     1u,
     {playing_people_info, 156},
     7,
     3u,
     2u,
     4u,
     1u,
     {playing_people_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     1u,
     {playing_people_game, 0},
     0},
    {"mixed 29",
     1u,
     {playing_people_info, 0},
     7,
     3u,
     4u,
     0u,
     0u,
     {playing_people_info, 156},
     0,
     3u,
     4u,
     10u,
     1u,
     {playing_people_info, 312},
     0,
     3u,
     4u,
     9u,
     1u,
     2u,
     0u,
     0u,
     1u,
     0u,
     {playing_people_game, 0},
     0},
};
// End of reference cases npyjsjgqqt.

// Reference cases, generated: set pgmzzpqjtp, 41 cases. Do not edit by hand.
enum OwnComputersBuffer : int8_t { own_computers_game, own_computers_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OwnComputersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OwnComputersCase {
    const char* name{};
    uint32_t game_occupied0{};
    OwnComputersRef game_info0{};
    int32_t game_built0{};
    uint16_t game_left0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied4{};
    OwnComputersRef game_info4{};
    int32_t game_built4{};
    uint16_t game_left4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_occupied9{};
    OwnComputersRef game_info9{};
    int32_t game_built9{};
    uint16_t game_left9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint8_t info_role0{};
    uint8_t info_marks0{};
    uint8_t info_role4{};
    uint8_t info_marks4{};
    uint8_t info_role9{};
    uint8_t info_marks9{};
    OwnComputersRef match_ref{};
    int32_t result{};
};

inline constexpr OwnComputersCase own_computers_cases[] = {
    {"people",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"a beaten watcher",
     1u,
     {own_computers_info, 0},
     5,
     0u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"own computer",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"computer elsewhere",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"beaten computer",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"not begun",
     1u,
     {own_computers_info, 0},
     0,
     0u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     0,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"watching",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     1u,
     2u,
     1u,
     1u,
     1u,
     {own_computers_game, 0},
     1},
    {"other marks",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     1u,
     2u,
     2u,
     2u,
     1u,
     254u,
     {own_computers_game, 0},
     1},
    {"absent",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     10u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     2u,
     10u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     10u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"empty",
     0u,
     {own_computers_info, 0},
     0,
     0u,
     0u,
     10u,
     0u,
     {own_computers_info, 156},
     0,
     0u,
     0u,
     10u,
     0u,
     {own_computers_info, 312},
     0,
     0u,
     0u,
     10u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {own_computers_game, 0},
     0},
    {"own role",
     1u,
     {own_computers_info, 0},
     5,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     5,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     5,
     3u,
     3u,
     9u,
     2u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 0",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     4u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     1u,
     9u,
     1u,
     2u,
     1u,
     0u,
     1u,
     2u,
     {own_computers_game, 0},
     0},
    {"mixed 1",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     1u,
     0u,
     0u,
     {own_computers_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     3u,
     1u,
     9u,
     1u,
     2u,
     1u,
     0u,
     2u,
     2u,
     {own_computers_game, 0},
     0},
    {"mixed 2",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     3u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     2u,
     2u,
     1u,
     {own_computers_game, 0},
     0},
    {"mixed 3",
     0u,
     {own_computers_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     0u,
     1u,
     9u,
     1u,
     0u,
     2u,
     1u,
     0u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 4",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     3u,
     0u,
     0u,
     {own_computers_info, 156},
     7,
     3u,
     4u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     2u,
     9u,
     1u,
     2u,
     0u,
     2u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 5",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     4u,
     10u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     0u,
     {own_computers_info, 312},
     0,
     3u,
     1u,
     9u,
     0u,
     0u,
     2u,
     0u,
     2u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 6",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     3u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     2u,
     10u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     1u,
     0u,
     2u,
     0u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 7",
     1u,
     {own_computers_info, 0},
     0,
     0u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     3u,
     9u,
     1u,
     0u,
     1u,
     0u,
     2u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 8",
     0u,
     {own_computers_info, 0},
     7,
     3u,
     4u,
     0u,
     0u,
     {own_computers_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     0u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 9",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     2u,
     1u,
     0u,
     2u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 10",
     0u,
     {own_computers_info, 0},
     7,
     3u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     2u,
     9u,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 11",
     0u,
     {own_computers_info, 0},
     7,
     0u,
     4u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     4u,
     10u,
     1u,
     {own_computers_info, 312},
     0,
     3u,
     2u,
     9u,
     1u,
     2u,
     2u,
     2u,
     2u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 12",
     0u,
     {own_computers_info, 0},
     0,
     0u,
     3u,
     0u,
     0u,
     {own_computers_info, 156},
     7,
     3u,
     4u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     0u,
     4u,
     9u,
     1u,
     0u,
     1u,
     0u,
     2u,
     1u,
     {own_computers_game, 0},
     0},
    {"mixed 13",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     0u,
     4u,
     9u,
     1u,
     1u,
     1u,
     1u,
     0u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 14",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     4u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     2u,
     {own_computers_game, 0},
     0},
    {"mixed 15",
     0u,
     {own_computers_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     2u,
     9u,
     1u,
     0u,
     1u,
     1u,
     2u,
     2u,
     {own_computers_game, 0},
     1},
    {"mixed 16",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     0u,
     3u,
     9u,
     0u,
     0u,
     0u,
     2u,
     1u,
     1u,
     {own_computers_game, 0},
     1},
    {"mixed 17",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     2u,
     0u,
     0u,
     {own_computers_info, 156},
     7,
     0u,
     3u,
     4u,
     0u,
     {own_computers_info, 312},
     7,
     3u,
     1u,
     9u,
     1u,
     1u,
     2u,
     2u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 18",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     1u,
     0u,
     1u,
     {own_computers_info, 156},
     0,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     3u,
     9u,
     0u,
     2u,
     1u,
     0u,
     1u,
     2u,
     {own_computers_game, 0},
     1},
    {"mixed 19",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     3u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     3u,
     2u,
     10u,
     0u,
     0u,
     1u,
     1u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 20",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     4u,
     10u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     2},
    {"mixed 21",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     1u,
     4u,
     0u,
     {own_computers_info, 312},
     7,
     3u,
     1u,
     9u,
     2u,
     2u,
     2u,
     2u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 22",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     1u,
     10u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     2u,
     4u,
     0u,
     {own_computers_info, 312},
     7,
     3u,
     4u,
     9u,
     1u,
     0u,
     1u,
     2u,
     1u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 23",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     3u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     3u,
     10u,
     1u,
     {own_computers_info, 312},
     0,
     3u,
     1u,
     9u,
     2u,
     0u,
     1u,
     0u,
     0u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 24",
     0u,
     {own_computers_info, 0},
     0,
     0u,
     3u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     2u,
     4u,
     0u,
     {own_computers_info, 312},
     0,
     3u,
     3u,
     9u,
     1u,
     0u,
     2u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
    {"mixed 25",
     1u,
     {own_computers_info, 0},
     0,
     3u,
     1u,
     0u,
     0u,
     {own_computers_info, 156},
     0,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     3u,
     10u,
     1u,
     2u,
     0u,
     0u,
     0u,
     2u,
     {own_computers_game, 0},
     0},
    {"mixed 26",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     0u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     1u,
     9u,
     1u,
     0u,
     1u,
     0u,
     0u,
     2u,
     {own_computers_game, 0},
     0},
    {"mixed 27",
     1u,
     {own_computers_info, 0},
     7,
     0u,
     4u,
     0u,
     1u,
     {own_computers_info, 156},
     0,
     3u,
     3u,
     4u,
     1u,
     {own_computers_info, 312},
     7,
     3u,
     2u,
     9u,
     1u,
     1u,
     2u,
     0u,
     2u,
     0u,
     {own_computers_game, 0},
     1},
    {"mixed 28",
     1u,
     {own_computers_info, 0},
     0,
     0u,
     2u,
     0u,
     1u,
     {own_computers_info, 156},
     7,
     3u,
     2u,
     4u,
     1u,
     {own_computers_info, 312},
     0,
     0u,
     3u,
     9u,
     1u,
     1u,
     1u,
     0u,
     1u,
     1u,
     {own_computers_game, 0},
     2},
    {"mixed 29",
     1u,
     {own_computers_info, 0},
     7,
     3u,
     4u,
     0u,
     0u,
     {own_computers_info, 156},
     0,
     3u,
     4u,
     10u,
     1u,
     {own_computers_info, 312},
     0,
     3u,
     4u,
     9u,
     1u,
     2u,
     0u,
     0u,
     1u,
     0u,
     {own_computers_game, 0},
     0},
};
// End of reference cases pgmzzpqjtp.

/// Builds a case's three seats with their player information and gives them to a count.
template <class Case, class Count>
void check_count(std::span<const Case> cases, Count count) {
    for (const auto& c : cases) {
        auto game = std::make_unique<KingdomsGame>();
        KingdomsPlayerInfo info[3]{};
        const auto seat = [&](std::size_t slot,
                              uint32_t occupied,
                              const auto& ref,
                              int32_t built,
                              uint16_t left,
                              uint8_t status,
                              uint8_t index) {
            auto& player = game->players[slot];
            player.occupied = occupied;
            player.player_info = static_cast<oa_ref32>(ref.offset / sizeof *info + 1);
            player.units_built = static_cast<decltype(player.units_built)>(built);
            player.unit_limit = left;
            player.status = status;
            player.index = index;
        };
        seat(
            0,
            c.game_occupied0,
            c.game_info0,
            c.game_built0,
            c.game_left0,
            c.game_status0,
            c.game_index0
        );
        seat(
            4,
            c.game_occupied4,
            c.game_info4,
            c.game_built4,
            c.game_left4,
            c.game_status4,
            c.game_index4
        );
        seat(
            9,
            c.game_occupied9,
            c.game_info9,
            c.game_built9,
            c.game_left9,
            c.game_status9,
            c.game_index9
        );
        info[0].lobby_role = c.info_role0;
        info[1].lobby_role = c.info_role4;
        info[2].lobby_role = c.info_role9;
        info[0].flags_hi = c.info_marks0;
        info[1].flags_hi = c.info_marks4;
        info[2].flags_hi = c.info_marks9;
        const sim::core::session::SeatInfoHooks hooks{
            info, [](void* context, const KingdomsPlayer& player) {
                return static_cast<KingdomsPlayerInfo*>(context) + player.player_info - 1;
            }
        };
        const int32_t result = count(*game, hooks);
        if (result != c.result)
            std::fprintf(stderr, "%s: %d, expected %d\n", c.name, result, c.result);
        OA_CHECK(result == c.result);
    }
}

void check_players_left() {
    check_count<PlayingPeopleCase>(playing_people_cases, net_count_playing_people);
    check_count<OwnComputersCase>(own_computers_cases, [](const auto& game, const auto&) {
        return net_count_own_computers(game);
    });
}
} // namespace

int main() {
    OA_CHECK(speed_low == 0);
    OA_CHECK(speed_high == 20);
    OA_CHECK(network_speed_floor == 1);
    OA_CHECK(stall_grace_seconds == 20);
    const auto pending = not_implemented_routines();
    OA_CHECK(pending.size() == 6);
    check_visibility();
    check_radius_scan();
    check_players_left();
    for (std::string_view name : pending) {
        OA_CHECK(name != "net_mark_respawn_wait" && name != "net_clear_respawn_wait");
        OA_CHECK(name != "net_apply_unit_state" && name != "net_send_speed");
        OA_CHECK(name != "net_tick_player_status" && name != "net_check_finish_clock");
    }
    check_finish();
#ifndef _WIN32
    check_missing_panel();
#endif
    for (const auto& c : advance_cases)
        std::make_unique<Tick>(c)->run(c);
    check_session();
    return oa::test::check_exit_status();
}

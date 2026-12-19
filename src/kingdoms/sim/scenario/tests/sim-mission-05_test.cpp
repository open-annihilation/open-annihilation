// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission outcomes, defeat accounts, unit events and the two campaign seats.
#include "oa/kingdoms/sim/scenario/mission_end.hpp"

#include "oa/base/text.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::scenario::mission_end;
namespace io = oa::data::save_bank;

// Reference cases, generated: set gvknvhvwjq, 9 cases. Do not edit by hand.
enum AllPassBuffer : int8_t { all_pass_state, all_pass_items, all_pass_table, all_pass_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllPassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllPassCase {
    AllPassRef self{};
    int32_t state_wins{};
    int32_t state_losses{};
    AllPassRef state_victory[3]{};
    AllPassRef state_defeat[3]{};
    uint8_t game_seat{};
    uint32_t game_present{};
    AllPassRef match{};
    uint32_t result{};
    /// Index into all_pass_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AllPassCase all_pass_cases[] = {
    {{all_pass_state, 0},
     0,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     0u,
     0,
     0},
    {{all_pass_state, 0},
     2,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     0u,
     {all_pass_game, 0},
     0u,
     0,
     0},
    {{all_pass_state, 0},
     -1,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     1u,
     0,
     0},
    {{all_pass_state, 0},
     3,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     1u,
     0,
     3},
    {{all_pass_state, 0},
     3,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     0u,
     3,
     1},
    {{all_pass_state, 0},
     3,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     0u,
     4,
     2},
    {{all_pass_state, 0},
     3,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     0u,
     6,
     1},
    {{all_pass_state, 0},
     1,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     0u,
     7,
     1},
    {{all_pass_state, 0},
     1,
     1,
     {{all_pass_items, 16}, {all_pass_items, 32}, {all_pass_items, 48}},
     {{all_pass_items, 64}, {all_pass_items, 80}, {all_pass_items, 96}},
     2u,
     1u,
     {all_pass_game, 0},
     1u,
     8,
     1},
};

enum AllPassCalled : uint8_t { all_pass_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllPassCall {
    AllPassCalled called{};
    uint8_t argument_count{};
    AllPassRef arguments[1]{};
    AllPassRef result{};
};

inline constexpr AllPassCall all_pass_calls[] = {
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 256}},
    {all_pass_calls_query, 1, {{all_pass_items, 32}}, {-1, 2}},
    {all_pass_calls_query, 1, {{all_pass_items, 48}}, {-1, 5}},
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 0}},
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 1}},
    {all_pass_calls_query, 1, {{all_pass_items, 32}}, {-1, 0}},
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 0}},
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 0}},
    {all_pass_calls_query, 1, {{all_pass_items, 16}}, {-1, 1}},
};

// End of reference cases gvknvhvwjq.
// Reference cases, generated: set xrxvkrnmyk, 8 cases. Do not edit by hand.
enum AnyLossBuffer : int8_t { any_loss_state, any_loss_items, any_loss_table, any_loss_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnyLossRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnyLossCase {
    AnyLossRef self{};
    int32_t state_wins{};
    int32_t state_losses{};
    AnyLossRef state_victory[3]{};
    AnyLossRef state_defeat[3]{};
    uint8_t game_seat{};
    uint32_t game_present{};
    AnyLossRef match{};
    uint32_t result{};
    /// Index into any_loss_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AnyLossCase any_loss_cases[] = {
    {{any_loss_state, 0},
     1,
     2,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     0u,
     {any_loss_game, 0},
     0u,
     0,
     0},
    {{any_loss_state, 0},
     1,
     -1,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     0u,
     0,
     0},
    {{any_loss_state, 0},
     1,
     3,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     1u,
     0,
     1},
    {{any_loss_state, 0},
     1,
     3,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     0u,
     1,
     3},
    {{any_loss_state, 0},
     1,
     3,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     1u,
     4,
     1},
    {{any_loss_state, 0},
     1,
     3,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     1u,
     5,
     2},
    {{any_loss_state, 0},
     1,
     1,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     0u,
     7,
     1},
    {{any_loss_state, 0},
     1,
     1,
     {{any_loss_items, 16}, {any_loss_items, 32}, {any_loss_items, 48}},
     {{any_loss_items, 64}, {any_loss_items, 80}, {any_loss_items, 96}},
     2u,
     1u,
     {any_loss_game, 0},
     1u,
     8,
     1},
};

enum AnyLossCalled : uint8_t { any_loss_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnyLossCall {
    AnyLossCalled called{};
    uint8_t argument_count{};
    AnyLossRef arguments[1]{};
    AnyLossRef result{};
};

inline constexpr AnyLossCall any_loss_calls[] = {
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 256}},
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 0}},
    {any_loss_calls_query, 1, {{any_loss_items, 80}}, {-1, 0}},
    {any_loss_calls_query, 1, {{any_loss_items, 96}}, {-1, 0}},
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 1}},
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 0}},
    {any_loss_calls_query, 1, {{any_loss_items, 80}}, {-1, 256}},
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 0}},
    {any_loss_calls_query, 1, {{any_loss_items, 64}}, {-1, 1}},
};

// End of reference cases xrxvkrnmyk.
// Reference cases, generated: set pxskmzwkmk, 12 cases. Do not edit by hand.
enum ClearBuffer : int8_t { clear_state, clear_unit, clear_parent };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearCase {
    ClearRef self{};
    ClearRef subject{};
    int32_t state_met{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    uint32_t unit_follow{};
    ClearRef unit_carrier{};
    uint32_t parent_flags{};
    uint32_t result{};
    /// Index into clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearCase clear_cases[] = {
    {{clear_state, 12}, {clear_unit, 0}, 257, 16777248u, 0x00000000u, 0u, {-1, 0}, 0u, 0u, 0, 2},
    {{clear_state, 12}, {clear_unit, 0}, 257, 32u, 0x00000000u, 0u, {-1, 0}, 0u, 257u, 2, 0},
    {{clear_state, 12}, {clear_unit, 0}, 257, 16777216u, 0x00000000u, 0u, {-1, 0}, 0u, 257u, 2, 0},
    {{clear_state, 12}, {clear_unit, 0}, 257, 16781344u, 0x00000000u, 0u, {-1, 0}, 0u, 257u, 2, 0},
    {{clear_state, 12}, {clear_unit, 0}, 1, 16777248u, 0x80000000u, 0u, {-1, 0}, 0u, 0u, 2, 1},
    {{clear_state, 12}, {clear_unit, 0}, 1, 16777248u, 0x3f800000u, 0u, {-1, 0}, 0u, 1u, 3, 0},
    {{clear_state, 12}, {clear_unit, 0}, 1, 16777248u, 0xbf800000u, 0u, {-1, 0}, 0u, 1u, 3, 0},
    {{clear_state, 12}, {clear_unit, 0}, 1, 16777248u, 0x7fc00001u, 0u, {-1, 0}, 0u, 0u, 3, 1},
    {{clear_state, 12}, {clear_unit, 0}, 1, 16777248u, 0x00000000u, 1u, {-1, 0}, 0u, 1u, 4, 0},
    {{clear_state, 12},
     {clear_unit, 0},
     1,
     16777248u,
     0x00000000u,
     0u,
     {clear_parent, 0},
     0u,
     1u,
     4,
     0},
    {{clear_state, 12},
     {clear_unit, 0},
     1,
     16777248u,
     0x00000000u,
     0u,
     {clear_parent, 0},
     67108864u,
     0u,
     4,
     1},
    {{clear_state, 12}, {clear_unit, 0}, 0, 0u, 0x00000000u, 0u, {-1, 0}, 0u, 0u, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearChange clear_changes[] = {
    {clear_state, 4, 0x00},
    {clear_state, 5, 0x00},
    {clear_state, 4, 0x00},
    {clear_state, 4, 0x00},
    {clear_state, 4, 0x00},
};

// End of reference cases pxskmzwkmk.
// Reference cases, generated: set skpznskhht, 10 cases. Do not edit by hand.
enum ClearedBuffer : int8_t { cleared_state, cleared_game, cleared_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearedCase {
    ClearedRef self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    ClearedRef game_first{};
    ClearedRef game_last{};
    ClearedRef game_next{};
    ClearedRef game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    ClearedRef match{};
    uint32_t result{};
    /// Index into cleared_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearedCase cleared_cases[] = {
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {cleared_game, 0},
     1u,
     0,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777248u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     55u,
     1,
     9,
     9,
     9,
     9,
     9,
     {cleared_game, 0},
     0u,
     1,
     0},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     9,
     1,
     9,
     9,
     9,
     9,
     {cleared_game, 0},
     1u,
     1,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777248u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     9,
     9,
     1,
     9,
     9,
     9,
     {cleared_game, 0},
     0u,
     2,
     0},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777248u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     9,
     9,
     9,
     1,
     9,
     9,
     {cleared_game, 0},
     1u,
     2,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     9,
     9,
     9,
     9,
     1,
     9,
     {cleared_game, 0},
     1u,
     3,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777248u,
     55u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     9,
     9,
     9,
     9,
     9,
     1,
     {cleared_game, 0},
     1u,
     4,
     1},
    {{cleared_state, 0},
     7,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777248u,
     0u,
     16777248u,
     16777248u,
     0u,
     16777248u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     1,
     1,
     1,
     1,
     1,
     1,
     {cleared_game, 0},
     0u,
     5,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 312},
     {cleared_units, 0},
     {cleared_units, 1248},
     {cleared_units, 936},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {cleared_game, 0},
     1u,
     6,
     1},
    {{cleared_state, 0},
     0,
     122u,
     9u,
     {cleared_units, 0},
     {cleared_units, 624},
     {cleared_units, 936},
     {cleared_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {cleared_game, 0},
     1u,
     7,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearedChange cleared_changes[] = {
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x00},
    {cleared_state, 4, 0x01},
    {cleared_state, 4, 0x01},
};

// End of reference cases skpznskhht.
// Reference cases, generated: set pqnzyzwhty, 6 cases. Do not edit by hand.
enum CommanderBuffer : int8_t {
    commander_state,
    commander_unit,
    commander_definition,
    commander_player,
    commander_info,
    commander_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CommanderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CommanderCase {
    const char* name{};
    CommanderRef self{};
    CommanderRef subject{};
    int32_t state_met{};
    int32_t state_cue{};
    uint8_t unit_owner{};
    CommanderRef unit_player{};
    CommanderRef unit_definition{};
    CommanderRef player_info{};
    uint8_t info_side{};
    CommanderRef match{};
    /// Index into commander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CommanderCase commander_cases[] = {
    {"KING",
     {commander_state, 0},
     {commander_unit, 0},
     0,
     0,
     0u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     0,
     1},
    {"KING",
     {commander_state, 0},
     {commander_unit, 0},
     0,
     0,
     1u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     1,
     0},
    {"king",
     {commander_state, 0},
     {commander_unit, 0},
     0,
     5,
     0u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     1,
     1},
    {"knight",
     {commander_state, 0},
     {commander_unit, 0},
     0,
     0,
     0u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     2,
     0},
    {"KiNg",
     {commander_state, 0},
     {commander_unit, 0},
     8,
     0,
     0u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     2,
     1},
    {"king",
     {commander_state, 0},
     {commander_unit, 0},
     0,
     0,
     2u,
     {commander_player, 0},
     {commander_definition, 0},
     {commander_info, 0},
     2u,
     {commander_game, 0},
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CommanderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CommanderChange commander_changes[] = {
    {commander_state, 4, 0x01},
    {commander_state, 4, 0x01},
    {commander_state, 4, 0x01},
};

// End of reference cases pqnzyzwhty.
// Reference cases, generated: set nqzzpmmzpz, 6 cases. Do not edit by hand.
enum CountDeathsBuffer : int8_t { count_deaths_state, count_deaths_unit, count_deaths_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountDeathsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountDeathsCase {
    const char* name{};
    CountDeathsRef self{};
    CountDeathsRef subject{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    CountDeathsRef unit_definition{};
    /// Index into count_deaths_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CountDeathsCase count_deaths_cases[] = {
    {"scout",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     0,
     31,
     2,
     {count_deaths_definition, 0},
     0,
     1},
    {"SCOUT",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     0,
     31,
     1,
     {count_deaths_definition, 0},
     1,
     2},
    {"Scout",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     0,
     31,
     0,
     {count_deaths_definition, 0},
     3,
     5},
    {"Scout",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     4,
     31,
     -1,
     {count_deaths_definition, 0},
     8,
     2},
    {"scout",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     0,
     31,
     (-2147483647 - 1),
     {count_deaths_definition, 0},
     10,
     4},
    {"ship",
     {count_deaths_state, 0},
     {count_deaths_unit, 0},
     0,
     31,
     1,
     {count_deaths_definition, 0},
     14,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CountDeathsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CountDeathsChange count_deaths_changes[] = {
    {count_deaths_state, 44, 0x01},
    {count_deaths_state, 4, 0x01},
    {count_deaths_state, 44, 0x00},
    {count_deaths_state, 4, 0x01},
    {count_deaths_state, 44, 0xff},
    {count_deaths_state, 45, 0xff},
    {count_deaths_state, 46, 0xff},
    {count_deaths_state, 47, 0xff},
    {count_deaths_state, 4, 0x01},
    {count_deaths_state, 44, 0xfe},
    {count_deaths_state, 44, 0xff},
    {count_deaths_state, 45, 0xff},
    {count_deaths_state, 46, 0xff},
    {count_deaths_state, 47, 0x7f},
};

// End of reference cases nqzzpmmzpz.
// Reference cases, generated: set rsqskjsryh, 10 cases. Do not edit by hand.
enum CrossXBuffer : int8_t { cross_x_state, cross_x_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrossXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrossXCase {
    CrossXRef self{};
    CrossXRef subject{};
    int32_t state_met{};
    int32_t state_line{};
    uint32_t unit_flags{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t result{};
    /// Index into cross_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CrossXCase cross_x_cases[] = {
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, 0, 16777216u, -2, 32, 0u, 0, 1},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, -10, 16777216u, -7, 32, 1u, 1, 0},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, 0, 16777216u, 2, 32, 0u, 1, 1},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, 0, 16777216u, -3, 32, 1u, 2, 0},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, (-2147483647 - 1), 16777216u, 0, 32, 0u, 2, 1},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, 0, 0u, 0, 32, 1u, 3, 0},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, 0, 16781312u, 1, 32, 1u, 3, 0},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 17, 0, 16777216u, 0, 32, 0u, 3, 1},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 9, 0, 16777216u, 9, 32, 0u, 4, 0},
    {{cross_x_state, 12}, {cross_x_unit, 0}, 0, -32767, 16777216u, (-32767 - 1), 32, 0u, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CrossXChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CrossXChange cross_x_changes[] = {
    {cross_x_state, 4, 0x01},
    {cross_x_state, 4, 0x01},
    {cross_x_state, 4, 0x01},
    {cross_x_state, 4, 0x01},
    {cross_x_state, 4, 0x01},
};

// End of reference cases rsqskjsryh.
// Reference cases, generated: set jxtnhyhpzy, 10 cases. Do not edit by hand.
enum CrossZBuffer : int8_t { cross_z_state, cross_z_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CrossZRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CrossZCase {
    CrossZRef self{};
    CrossZRef subject{};
    int32_t state_met{};
    int32_t state_line{};
    uint32_t unit_flags{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t result{};
    /// Index into cross_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CrossZCase cross_z_cases[] = {
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, 0, 16777216u, 32, -2, 0u, 0, 1},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, -10, 16777216u, 32, -7, 1u, 1, 0},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, 0, 16777216u, 32, 2, 0u, 1, 1},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, 0, 16777216u, 32, -3, 1u, 2, 0},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, (-2147483647 - 1), 16777216u, 32, 0, 0u, 2, 1},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, 0, 0u, 32, 0, 1u, 3, 0},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, 0, 16781312u, 32, 1, 1u, 3, 0},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 17, 0, 16777216u, 32, 0, 0u, 3, 1},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 9, 0, 16777216u, 32, 9, 0u, 4, 0},
    {{cross_z_state, 12}, {cross_z_unit, 0}, 0, -32767, 16777216u, 32, (-32767 - 1), 0u, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CrossZChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CrossZChange cross_z_changes[] = {
    {cross_z_state, 4, 0x01},
    {cross_z_state, 4, 0x01},
    {cross_z_state, 4, 0x01},
    {cross_z_state, 4, 0x01},
    {cross_z_state, 4, 0x01},
};

// End of reference cases jxtnhyhpzy.
// Reference cases, generated: set qkkxztzzwm, 4 cases. Do not edit by hand.
enum DeathBuffer : int8_t { death_state, death_items, death_table, death_payload };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DeathCase {
    DeathRef self{};
    DeathRef arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    DeathRef state_victory[3]{};
    DeathRef state_defeat[3]{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DeathCase death_cases[] = {
    {{death_state, 0},
     {death_payload, 0},
     2,
     3,
     {{death_items, 16}, {death_items, 32}, {death_items, 48}},
     {{death_items, 64}, {death_items, 80}, {death_items, 96}},
     0,
     5},
    {{death_state, 0},
     {death_payload, 0},
     -1,
     1,
     {{death_items, 16}, {death_items, 32}, {death_items, 48}},
     {{death_items, 64}, {death_items, 80}, {death_items, 96}},
     5,
     1},
    {{death_state, 0},
     {death_payload, 0},
     2,
     -1,
     {{death_items, 16}, {death_items, 32}, {death_items, 48}},
     {{death_items, 64}, {death_items, 80}, {death_items, 96}},
     6,
     2},
    {{death_state, 0},
     {death_payload, 0},
     0,
     0,
     {{death_items, 16}, {death_items, 32}, {death_items, 48}},
     {{death_items, 64}, {death_items, 80}, {death_items, 96}},
     8,
     0},
};

enum DeathCalled : uint8_t {
    death_calls_first,
    death_calls_second,
    death_calls_third,
    death_calls_save,
    death_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeathCall {
    DeathCalled called{};
    uint8_t argument_count{};
    DeathRef arguments[2]{};
    DeathRef result{};
};

inline constexpr DeathCall death_calls[] = {
    {death_calls_first, 2, {{death_items, 16}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 32}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 64}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 80}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 96}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 64}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 16}, {death_payload, 0}}, {-1, 0}},
    {death_calls_first, 2, {{death_items, 32}, {death_payload, 0}}, {-1, 0}},
};

// End of reference cases qkkxztzzwm.
// Reference cases, generated: set rvqpwxgyks, 2 cases. Do not edit by hand.
enum DefaultLossBuffer : int8_t { default_loss_state, default_loss_game, default_loss_created };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DefaultLossRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DefaultLossCase {
    DefaultLossRef self{};
    uint32_t game_present{};
    uint32_t game_first{};
    uint32_t game_last{};
    DefaultLossRef match{};
    uint32_t result{};
    /// Index into default_loss_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into default_loss_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DefaultLossCase default_loss_cases[] = {
    {{default_loss_state, 0}, 0u, 1u, 0u, {default_loss_game, 0}, 0u, 0, 19, 0, 1},
    {{default_loss_state, 0}, 1u, 1u, 0u, {default_loss_game, 0}, 1u, 19, 19, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DefaultLossChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DefaultLossChange default_loss_changes[] = {
    {default_loss_state, 69, 0x43},   {default_loss_state, 71, 0x38},
    {default_loss_state, 132, 0x01},  {default_loss_created, 0, 0x28},
    {default_loss_created, 1, 0x33},  {default_loss_created, 2, 0x5f},
    {default_loss_created, 3, 0x00},  {default_loss_created, 4, 0x00},
    {default_loss_created, 5, 0x00},  {default_loss_created, 6, 0x00},
    {default_loss_created, 7, 0x00},  {default_loss_created, 8, 0x00},
    {default_loss_created, 9, 0x00},  {default_loss_created, 10, 0x00},
    {default_loss_created, 11, 0x00}, {default_loss_created, 12, 0x20},
    {default_loss_created, 13, 0x33}, {default_loss_created, 14, 0x5f},
    {default_loss_created, 15, 0x00}, {default_loss_state, 69, 0x43},
    {default_loss_state, 71, 0x38},   {default_loss_state, 132, 0x01},
    {default_loss_created, 0, 0x28},  {default_loss_created, 1, 0x33},
    {default_loss_created, 2, 0x5f},  {default_loss_created, 3, 0x00},
    {default_loss_created, 4, 0x01},  {default_loss_created, 5, 0x00},
    {default_loss_created, 6, 0x00},  {default_loss_created, 7, 0x00},
    {default_loss_created, 8, 0x00},  {default_loss_created, 9, 0x00},
    {default_loss_created, 10, 0x00}, {default_loss_created, 11, 0x00},
    {default_loss_created, 12, 0x20}, {default_loss_created, 13, 0x33},
    {default_loss_created, 14, 0x5f}, {default_loss_created, 15, 0x00},
};

enum DefaultLossCalled : uint8_t { default_loss_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DefaultLossCall {
    DefaultLossCalled called{};
    uint8_t argument_count{};
    DefaultLossRef arguments[1]{};
    DefaultLossRef result{};
};

inline constexpr DefaultLossCall default_loss_calls[] = {
    {default_loss_calls_create, 1, {{-1, 16}}, {default_loss_created, 0}},
    {default_loss_calls_create, 1, {{-1, 16}}, {default_loss_created, 0}},
};

// End of reference cases rvqpwxgyks.
// Reference cases, generated: set gtyhrxpygv, 1 case. Do not edit by hand.
enum DisableBuffer : int8_t { disable_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisableRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisableCase {
    DisableRef self{};
    uint32_t state_enabled{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    /// Index into disable_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DisableCase disable_cases[] = {
    {{disable_state, 0}, 4275878552u, 11u, 12u, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisableChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DisableChange disable_changes[] = {
    {disable_state, 136, 0x00},
    {disable_state, 137, 0x00},
    {disable_state, 138, 0x00},
    {disable_state, 139, 0x00},
};

// End of reference cases gtyhrxpygv.
// Reference cases, generated: set khswmgrnkm, 6 cases. Do not edit by hand.
enum EnemyBuffer : int8_t {
    enemy_state,
    enemy_unit,
    enemy_definition,
    enemy_player,
    enemy_info,
    enemy_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnemyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnemyCase {
    const char* name{};
    EnemyRef self{};
    EnemyRef subject{};
    int32_t state_met{};
    int32_t state_cue{};
    uint8_t unit_owner{};
    EnemyRef unit_player{};
    EnemyRef unit_definition{};
    EnemyRef player_info{};
    uint8_t info_side{};
    EnemyRef match{};
    /// Index into enemy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enemy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnemyCase enemy_cases[] = {
    {"KING",
     {enemy_state, 0},
     {enemy_unit, 0},
     0,
     0,
     1u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     0,
     2,
     0,
     1},
    {"KING",
     {enemy_state, 0},
     {enemy_unit, 0},
     0,
     0,
     0u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     2,
     0,
     1,
     0},
    {"king",
     {enemy_state, 0},
     {enemy_unit, 0},
     0,
     5,
     1u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     2,
     1,
     1,
     0},
    {"knight",
     {enemy_state, 0},
     {enemy_unit, 0},
     0,
     0,
     1u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     3,
     0,
     1,
     0},
    {"KiNg",
     {enemy_state, 0},
     {enemy_unit, 0},
     8,
     0,
     1u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     3,
     2,
     1,
     1},
    {"king",
     {enemy_state, 0},
     {enemy_unit, 0},
     0,
     0,
     2u,
     {enemy_player, 0},
     {enemy_definition, 0},
     {enemy_info, 0},
     2u,
     {enemy_game, 0},
     5,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnemyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnemyChange enemy_changes[] = {
    {enemy_state, 4, 0x01},
    {enemy_state, 8, 0x01},
    {enemy_state, 4, 0x01},
    {enemy_state, 4, 0x01},
    {enemy_state, 8, 0x01},
};

enum EnemyCalled : uint8_t { enemy_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnemyCall {
    EnemyCalled called{};
    uint8_t argument_count{};
    EnemyRef arguments[4]{};
    EnemyRef result{};
};

inline constexpr EnemyCall enemy_calls[] = {
    {enemy_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {enemy_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases khswmgrnkm.
// Reference cases, generated: set zkmksvvrts, 4 cases. Do not edit by hand.
enum EventThreeBuffer : int8_t {
    event_three_state,
    event_three_items,
    event_three_table,
    event_three_payload
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EventThreeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EventThreeCase {
    EventThreeRef self{};
    EventThreeRef arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    EventThreeRef state_victory[3]{};
    EventThreeRef state_defeat[3]{};
    /// Index into event_three_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EventThreeCase event_three_cases[] = {
    {{event_three_state, 0},
     {event_three_payload, 0},
     2,
     3,
     {{event_three_items, 16}, {event_three_items, 32}, {event_three_items, 48}},
     {{event_three_items, 64}, {event_three_items, 80}, {event_three_items, 96}},
     0,
     5},
    {{event_three_state, 0},
     {event_three_payload, 0},
     -1,
     1,
     {{event_three_items, 16}, {event_three_items, 32}, {event_three_items, 48}},
     {{event_three_items, 64}, {event_three_items, 80}, {event_three_items, 96}},
     5,
     1},
    {{event_three_state, 0},
     {event_three_payload, 0},
     2,
     -1,
     {{event_three_items, 16}, {event_three_items, 32}, {event_three_items, 48}},
     {{event_three_items, 64}, {event_three_items, 80}, {event_three_items, 96}},
     6,
     2},
    {{event_three_state, 0},
     {event_three_payload, 0},
     0,
     0,
     {{event_three_items, 16}, {event_three_items, 32}, {event_three_items, 48}},
     {{event_three_items, 64}, {event_three_items, 80}, {event_three_items, 96}},
     8,
     0},
};

enum EventThreeCalled : uint8_t {
    event_three_calls_first,
    event_three_calls_second,
    event_three_calls_third,
    event_three_calls_save,
    event_three_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EventThreeCall {
    EventThreeCalled called{};
    uint8_t argument_count{};
    EventThreeRef arguments[2]{};
    EventThreeRef result{};
};

inline constexpr EventThreeCall event_three_calls[] = {
    {event_three_calls_third, 2, {{event_three_items, 16}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 32}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 64}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 80}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 96}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 64}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 16}, {event_three_payload, 0}}, {-1, 0}},
    {event_three_calls_third, 2, {{event_three_items, 32}, {event_three_payload, 0}}, {-1, 0}},
};

// End of reference cases zkmksvvrts.
// Reference cases, generated: set qqpgwhjhvr, 4 cases. Do not edit by hand.
enum EventTwoBuffer : int8_t {
    event_two_state,
    event_two_items,
    event_two_table,
    event_two_payload
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EventTwoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EventTwoCase {
    EventTwoRef self{};
    EventTwoRef arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    EventTwoRef state_victory[3]{};
    EventTwoRef state_defeat[3]{};
    /// Index into event_two_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EventTwoCase event_two_cases[] = {
    {{event_two_state, 0},
     {event_two_payload, 0},
     2,
     3,
     {{event_two_items, 16}, {event_two_items, 32}, {event_two_items, 48}},
     {{event_two_items, 64}, {event_two_items, 80}, {event_two_items, 96}},
     0,
     5},
    {{event_two_state, 0},
     {event_two_payload, 0},
     -1,
     1,
     {{event_two_items, 16}, {event_two_items, 32}, {event_two_items, 48}},
     {{event_two_items, 64}, {event_two_items, 80}, {event_two_items, 96}},
     5,
     1},
    {{event_two_state, 0},
     {event_two_payload, 0},
     2,
     -1,
     {{event_two_items, 16}, {event_two_items, 32}, {event_two_items, 48}},
     {{event_two_items, 64}, {event_two_items, 80}, {event_two_items, 96}},
     6,
     2},
    {{event_two_state, 0},
     {event_two_payload, 0},
     0,
     0,
     {{event_two_items, 16}, {event_two_items, 32}, {event_two_items, 48}},
     {{event_two_items, 64}, {event_two_items, 80}, {event_two_items, 96}},
     8,
     0},
};

enum EventTwoCalled : uint8_t {
    event_two_calls_first,
    event_two_calls_second,
    event_two_calls_third,
    event_two_calls_save,
    event_two_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EventTwoCall {
    EventTwoCalled called{};
    uint8_t argument_count{};
    EventTwoRef arguments[2]{};
    EventTwoRef result{};
};

inline constexpr EventTwoCall event_two_calls[] = {
    {event_two_calls_second, 2, {{event_two_items, 16}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 32}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 64}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 80}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 96}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 64}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 16}, {event_two_payload, 0}}, {-1, 0}},
    {event_two_calls_second, 2, {{event_two_items, 32}, {event_two_payload, 0}}, {-1, 0}},
};

// End of reference cases qqpgwhjhvr.
// Reference cases, generated: set hmgzvvrmwp, 2 cases. Do not edit by hand.
enum LatchBuffer : int8_t { latch_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LatchCase {
    LatchRef self{};
    uint32_t value{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    /// Index into latch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LatchCase latch_cases[] = {
    {{latch_state, 0}, 0u, 7u, 8u, 0, 2},
    {{latch_state, 0}, 2271560481u, 7u, 8u, 2, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LatchChange latch_changes[] = {
    {latch_state, 140, 0x01},
    {latch_state, 144, 0x00},
    {latch_state, 140, 0x01},
    {latch_state, 144, 0x21},
    {latch_state, 145, 0x43},
    {latch_state, 146, 0x65},
    {latch_state, 147, 0x87},
};

// End of reference cases hmgzvvrmwp.
// Reference cases, generated: set wyjnwnwxyh, 6 cases. Do not edit by hand.
enum LoadListsBuffer : int8_t {
    load_lists_state,
    load_lists_items,
    load_lists_table,
    load_lists_payload,
    load_lists_game,
    load_lists_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadListsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadListsCase {
    LoadListsRef self{};
    LoadListsRef arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    LoadListsRef state_victory[3]{};
    LoadListsRef state_defeat[3]{};
    LoadListsRef game_mission{};
    uint32_t mission_kind{};
    LoadListsRef match{};
    /// Index into load_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadListsCase load_lists_cases[] = {
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     2,
     3,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     1u,
     {load_lists_game, 0},
     0,
     5},
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     -1,
     1,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     1u,
     {load_lists_game, 0},
     5,
     1},
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     2,
     -1,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     1u,
     {load_lists_game, 0},
     6,
     2},
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     0,
     0,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     1u,
     {load_lists_game, 0},
     8,
     0},
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     1,
     1,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     0u,
     {load_lists_game, 0},
     8,
     0},
    {{load_lists_state, 0},
     {load_lists_payload, 0},
     2,
     2,
     {{load_lists_items, 16}, {load_lists_items, 32}, {load_lists_items, 48}},
     {{load_lists_items, 64}, {load_lists_items, 80}, {load_lists_items, 96}},
     {load_lists_mission, 0},
     2u,
     {load_lists_game, 0},
     8,
     0},
};

enum LoadListsCalled : uint8_t {
    load_lists_calls_first,
    load_lists_calls_second,
    load_lists_calls_third,
    load_lists_calls_save,
    load_lists_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadListsCall {
    LoadListsCalled called{};
    uint8_t argument_count{};
    LoadListsRef arguments[2]{};
    LoadListsRef result{};
};

inline constexpr LoadListsCall load_lists_calls[] = {
    {load_lists_calls_load, 2, {{load_lists_items, 16}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 32}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 64}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 80}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 96}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 64}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 16}, {load_lists_payload, 0}}, {-1, 0}},
    {load_lists_calls_load, 2, {{load_lists_items, 32}, {load_lists_payload, 0}}, {-1, 0}},
};

// End of reference cases wyjnwnwxyh.
// Reference cases, generated: set gxgvvmjhtt, 5 cases. Do not edit by hand.
enum MarkBuffer : int8_t { mark_state, mark_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MarkCase {
    MarkRef self{};
    MarkRef subject{};
    uint16_t state_id{};
    uint8_t state_found{};
    uint32_t unit_flags{};
    uint16_t unit_id{};
    uint32_t result{};
    /// Index into mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MarkCase mark_cases[] = {
    {{mark_state, 12}, {mark_unit, 0}, 65501u, 5u, 16777216u, 65501u, 0u, 0, 1},
    {{mark_state, 12}, {mark_unit, 0}, 65501u, 5u, 0u, 65501u, 1u, 1, 0},
    {{mark_state, 12}, {mark_unit, 0}, 65501u, 5u, 16781312u, 65501u, 1u, 1, 0},
    {{mark_state, 12}, {mark_unit, 0}, 65501u, 5u, 16777216u, 221u, 1u, 1, 0},
    {{mark_state, 12}, {mark_unit, 0}, 65501u, 5u, 16777216u, 65500u, 1u, 1, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MarkChange mark_changes[] = {
    {mark_state, 50, 0x01},
};

// End of reference cases gxgvvmjhtt.
// Reference cases, generated: set zkjtmktypv, 20 cases. Do not edit by hand.
enum PollBuffer : int8_t { poll_state, poll_game, poll_mission, poll_rng, poll_loss };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PollRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PollCase {
    PollRef self{};
    uint32_t state_enabled{};
    uint32_t state_scripted{};
    uint32_t state_win{};
    int32_t state_losses{};
    PollRef state_defeat{};
    uint32_t game_tick{};
    PollRef game_mission{};
    uint32_t game_present{};
    uint16_t game_limit{};
    int32_t mission_kind{};
    uint32_t rng_seed{};
    int32_t loss_met{};
    PollRef match{};
    uint8_t timed{};
    uint32_t deadline{};
    uint32_t result{};
    bool deadline_written{};
    uint32_t deadline_after{};
    /// Index into poll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into poll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PollCase poll_cases[] = {
    {{poll_state, 0},
     0u,
     1u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     2,
     1u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     false,
     0,
     0,
     0,
     0,
     0},
    {{poll_state, 0},
     1u,
     1u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     2u,
     0,
     {poll_game, 0},
     1u,
     0u,
     1u,
     false,
     0,
     0,
     0,
     0,
     0},
    {{poll_state, 0},
     1u,
     1u,
     1u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     3u,
     0,
     {poll_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     0,
     0,
     0,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     30u,
     {poll_mission, 0},
     1u,
     0u,
     1,
     4u,
     0,
     {poll_game, 0},
     0u,
     12u,
     0u,
     false,
     0,
     0,
     0,
     1,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     30u,
     {poll_mission, 0},
     1u,
     0u,
     2,
     5u,
     0,
     {poll_game, 0},
     0u,
     0u,
     1u,
     false,
     0,
     0,
     0,
     2,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     30u,
     {poll_mission, 0},
     1u,
     1u,
     2,
     6u,
     0,
     {poll_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     0,
     0,
     3,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     899u,
     {poll_mission, 0},
     1u,
     0u,
     3,
     7u,
     0,
     {poll_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     0,
     0,
     4,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     900u,
     {poll_mission, 0},
     1u,
     0u,
     3,
     8u,
     0,
     {poll_game, 0},
     0u,
     0u,
     1u,
     false,
     0,
     0,
     0,
     5,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     900u,
     {poll_mission, 0},
     1u,
     0u,
     4,
     9u,
     0,
     {poll_game, 0},
     0u,
     0u,
     0u,
     false,
     0,
     0,
     0,
     6,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     1u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     true,
     9011u,
     0,
     3,
     7,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     9000u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     3u,
     0,
     {poll_game, 0},
     1u,
     9001u,
     0u,
     false,
     0,
     3,
     0,
     9,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     9001u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     1u,
     0,
     {poll_game, 0},
     1u,
     9001u,
     1u,
     true,
     0u,
     3,
     0,
     10,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     4294967295u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     1u,
     0,
     {poll_game, 0},
     1u,
     50u,
     1u,
     true,
     0u,
     3,
     0,
     11,
     1},
    {{poll_state, 0},
     1u,
     1u,
     1u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     30091u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     true,
     17999u,
     3,
     4,
     12,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     2,
     102400u,
     0,
     {poll_game, 0},
     1u,
     0u,
     1u,
     true,
     10854u,
     7,
     4,
     14,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     4294967295u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     7u,
     0,
     {poll_game, 0},
     0u,
     5u,
     0u,
     false,
     0,
     11,
     0,
     16,
     1},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     0u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     true,
     9010u,
     11,
     3,
     17,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     190u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     true,
     9180u,
     14,
     4,
     19,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     -1,
     {-1, 0},
     0u,
     {poll_mission, 0},
     1u,
     0u,
     0,
     277u,
     0,
     {poll_game, 0},
     1u,
     0u,
     0u,
     true,
     9259u,
     18,
     4,
     21,
     2},
    {{poll_state, 0},
     1u,
     0u,
     0u,
     1,
     {poll_loss, 0},
     30u,
     {poll_mission, 0},
     1u,
     0u,
     1,
     4u,
     1,
     {poll_game, 0},
     0u,
     12u,
     1u,
     false,
     0,
     22,
     0,
     23,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PollChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PollChange poll_changes[] = {
    {poll_rng, 20, 0xc0}, {poll_rng, 21, 0xe2}, {poll_rng, 22, 0x29}, {poll_rng, 20, 0x22},
    {poll_rng, 21, 0x2a}, {poll_rng, 22, 0xff}, {poll_rng, 23, 0x7f}, {poll_rng, 20, 0xc3},
    {poll_rng, 21, 0xee}, {poll_rng, 22, 0x61}, {poll_rng, 23, 0x1a}, {poll_rng, 20, 0xc3},
    {poll_rng, 21, 0x9e}, {poll_rng, 22, 0x26}, {poll_rng, 20, 0x89}, {poll_rng, 21, 0x14},
    {poll_rng, 22, 0x93}, {poll_rng, 23, 0x02}, {poll_rng, 20, 0x84}, {poll_rng, 21, 0x2f},
    {poll_rng, 22, 0xaf}, {poll_rng, 23, 0x03},
};

enum PollCalled : uint8_t { poll_calls_flag, poll_calls_random_data };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PollCall {
    PollCalled called{};
    uint8_t argument_count{};
    PollRef arguments[1]{};
    PollRef result{};
};

inline constexpr PollCall poll_calls[] = {
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 1}},
    {poll_calls_random_data, 0, {}, {poll_rng, 0}},
    {poll_calls_flag, 0, {}, {-1, 0}},
};

// End of reference cases zkjtmktypv.
// Reference cases, generated: set zrwywtpznh, 2 cases. Do not edit by hand.
enum ReadAllBuffer : int8_t { read_all_state, read_all_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadAllRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadAllCase {
    ReadAllRef self{};
    ReadAllRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_all_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadAllCase read_all_cases[] = {
    {{read_all_state, 0}, {read_all_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_all_state, 0}, {read_all_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadAllChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadAllChange read_all_changes[] = {
    {read_all_state, 4, 0x07},
    {read_all_state, 5, 0x00},
    {read_all_state, 6, 0x00},
    {read_all_state, 7, 0x00},
    {read_all_state, 8, 0x6f},
    {read_all_state, 9, 0x00},
    {read_all_state, 10, 0x00},
    {read_all_state, 11, 0x00},
    {read_all_state, 4, 0x00},
    {read_all_state, 5, 0x00},
    {read_all_state, 6, 0x00},
    {read_all_state, 7, 0x00},
    {read_all_state, 8, 0x00},
    {read_all_state, 9, 0x00},
    {read_all_state, 10, 0x00},
    {read_all_state, 11, 0x00},
};

enum ReadAllCalled : uint8_t { read_all_calls_open, read_all_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadAllCall {
    ReadAllCalled called{};
    uint8_t argument_count{};
    ReadAllRef arguments[3]{};
    ReadAllRef result{};
};

inline constexpr ReadAllCall read_all_calls[] = {
    {read_all_calls_open, 2, {{read_all_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_all_calls_fetch, 3, {{read_all_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_all_calls_fetch, 3, {{read_all_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_all_calls_open, 2, {{read_all_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_all_calls_fetch, 3, {{read_all_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_all_calls_fetch, 3, {{read_all_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases zrwywtpznh.
// Reference cases, generated: set hptmwqyrjs, 2 cases. Do not edit by hand.
enum ReadColumnBuffer : int8_t { read_column_state, read_column_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadColumnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadColumnCase {
    ReadColumnRef self{};
    ReadColumnRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_column_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_column_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadColumnCase read_column_cases[] = {
    {{read_column_state, 0}, {read_column_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_column_state, 0}, {read_column_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadColumnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadColumnChange read_column_changes[] = {
    {read_column_state, 4, 0x07},
    {read_column_state, 5, 0x00},
    {read_column_state, 6, 0x00},
    {read_column_state, 7, 0x00},
    {read_column_state, 8, 0x6f},
    {read_column_state, 9, 0x00},
    {read_column_state, 10, 0x00},
    {read_column_state, 11, 0x00},
    {read_column_state, 4, 0x00},
    {read_column_state, 5, 0x00},
    {read_column_state, 6, 0x00},
    {read_column_state, 7, 0x00},
    {read_column_state, 8, 0x00},
    {read_column_state, 9, 0x00},
    {read_column_state, 10, 0x00},
    {read_column_state, 11, 0x00},
};

enum ReadColumnCalled : uint8_t { read_column_calls_open, read_column_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadColumnCall {
    ReadColumnCalled called{};
    uint8_t argument_count{};
    ReadColumnRef arguments[3]{};
    ReadColumnRef result{};
};

inline constexpr ReadColumnCall read_column_calls[] = {
    {read_column_calls_open, 2, {{read_column_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_column_calls_fetch, 3, {{read_column_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_column_calls_fetch, 3, {{read_column_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_column_calls_open, 2, {{read_column_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_column_calls_fetch, 3, {{read_column_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_column_calls_fetch, 3, {{read_column_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases hptmwqyrjs.
// Reference cases, generated: set hmjnkjywvx, 2 cases. Do not edit by hand.
enum ReadLeaderBuffer : int8_t { read_leader_state, read_leader_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadLeaderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadLeaderCase {
    ReadLeaderRef self{};
    ReadLeaderRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_leader_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_leader_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadLeaderCase read_leader_cases[] = {
    {{read_leader_state, 0}, {read_leader_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_leader_state, 0}, {read_leader_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadLeaderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadLeaderChange read_leader_changes[] = {
    {read_leader_state, 4, 0x07},
    {read_leader_state, 5, 0x00},
    {read_leader_state, 6, 0x00},
    {read_leader_state, 7, 0x00},
    {read_leader_state, 8, 0x6f},
    {read_leader_state, 9, 0x00},
    {read_leader_state, 10, 0x00},
    {read_leader_state, 11, 0x00},
    {read_leader_state, 4, 0x00},
    {read_leader_state, 5, 0x00},
    {read_leader_state, 6, 0x00},
    {read_leader_state, 7, 0x00},
    {read_leader_state, 8, 0x00},
    {read_leader_state, 9, 0x00},
    {read_leader_state, 10, 0x00},
    {read_leader_state, 11, 0x00},
};

enum ReadLeaderCalled : uint8_t { read_leader_calls_open, read_leader_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadLeaderCall {
    ReadLeaderCalled called{};
    uint8_t argument_count{};
    ReadLeaderRef arguments[3]{};
    ReadLeaderRef result{};
};

inline constexpr ReadLeaderCall read_leader_calls[] = {
    {read_leader_calls_open, 2, {{read_leader_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_leader_calls_fetch, 3, {{read_leader_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_leader_calls_fetch, 3, {{read_leader_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_leader_calls_open, 2, {{read_leader_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_leader_calls_fetch, 3, {{read_leader_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_leader_calls_fetch, 3, {{read_leader_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases hmjnkjywvx.
// Reference cases, generated: set pksrgvxkwj, 2 cases. Do not edit by hand.
enum ReadQuotaBuffer : int8_t { read_quota_state, read_quota_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadQuotaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadQuotaCase {
    ReadQuotaRef self{};
    ReadQuotaRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_quota_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_quota_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadQuotaCase read_quota_cases[] = {
    {{read_quota_state, 0}, {read_quota_bank, 0}, 591751049, -25, -42, 0, 12, 0, 4},
    {{read_quota_state, 0}, {read_quota_bank, 0}, 591751049, -25, -42, 12, 12, 4, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadQuotaChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadQuotaChange read_quota_changes[] = {
    {read_quota_state, 4, 0x07},  {read_quota_state, 5, 0x00},  {read_quota_state, 6, 0x00},
    {read_quota_state, 7, 0x00},  {read_quota_state, 8, 0x6f},  {read_quota_state, 9, 0x00},
    {read_quota_state, 10, 0x00}, {read_quota_state, 11, 0x00}, {read_quota_state, 44, 0x12},
    {read_quota_state, 45, 0xef}, {read_quota_state, 46, 0xcd}, {read_quota_state, 47, 0xab},
    {read_quota_state, 4, 0x00},  {read_quota_state, 5, 0x00},  {read_quota_state, 6, 0x00},
    {read_quota_state, 7, 0x00},  {read_quota_state, 8, 0x00},  {read_quota_state, 9, 0x00},
    {read_quota_state, 10, 0x00}, {read_quota_state, 11, 0x00}, {read_quota_state, 44, 0x00},
    {read_quota_state, 45, 0x00}, {read_quota_state, 46, 0x00}, {read_quota_state, 47, 0x00},
};

enum ReadQuotaCalled : uint8_t { read_quota_calls_open, read_quota_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadQuotaCall {
    ReadQuotaCalled called{};
    uint8_t argument_count{};
    ReadQuotaRef arguments[3]{};
    ReadQuotaRef result{};
};

inline constexpr ReadQuotaCall read_quota_calls[] = {
    {read_quota_calls_open, 2, {{read_quota_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2882400018}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_quota_calls_open, 2, {{read_quota_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_quota_calls_fetch, 3, {{read_quota_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases pksrgvxkwj.
// Reference cases, generated: set stwhgssgqv, 2 cases. Do not edit by hand.
enum ReadRowBuffer : int8_t { read_row_state, read_row_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadRowCase {
    ReadRowRef self{};
    ReadRowRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadRowCase read_row_cases[] = {
    {{read_row_state, 0}, {read_row_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_row_state, 0}, {read_row_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadRowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadRowChange read_row_changes[] = {
    {read_row_state, 4, 0x07},
    {read_row_state, 5, 0x00},
    {read_row_state, 6, 0x00},
    {read_row_state, 7, 0x00},
    {read_row_state, 8, 0x6f},
    {read_row_state, 9, 0x00},
    {read_row_state, 10, 0x00},
    {read_row_state, 11, 0x00},
    {read_row_state, 4, 0x00},
    {read_row_state, 5, 0x00},
    {read_row_state, 6, 0x00},
    {read_row_state, 7, 0x00},
    {read_row_state, 8, 0x00},
    {read_row_state, 9, 0x00},
    {read_row_state, 10, 0x00},
    {read_row_state, 11, 0x00},
};

enum ReadRowCalled : uint8_t { read_row_calls_open, read_row_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadRowCall {
    ReadRowCalled called{};
    uint8_t argument_count{};
    ReadRowRef arguments[3]{};
    ReadRowRef result{};
};

inline constexpr ReadRowCall read_row_calls[] = {
    {read_row_calls_open, 2, {{read_row_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_row_calls_fetch, 3, {{read_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_row_calls_fetch, 3, {{read_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_row_calls_open, 2, {{read_row_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_row_calls_fetch, 3, {{read_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_row_calls_fetch, 3, {{read_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases stwhgssgqv.
// Reference cases, generated: set nngmrmqrhj, 2 cases. Do not edit by hand.
enum ReadTimerBuffer : int8_t { read_timer_state, read_timer_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadTimerCase {
    ReadTimerRef self{};
    ReadTimerRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadTimerCase read_timer_cases[] = {
    {{read_timer_state, 0}, {read_timer_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_timer_state, 0}, {read_timer_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadTimerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadTimerChange read_timer_changes[] = {
    {read_timer_state, 4, 0x07},
    {read_timer_state, 5, 0x00},
    {read_timer_state, 6, 0x00},
    {read_timer_state, 7, 0x00},
    {read_timer_state, 8, 0x6f},
    {read_timer_state, 9, 0x00},
    {read_timer_state, 10, 0x00},
    {read_timer_state, 11, 0x00},
    {read_timer_state, 4, 0x00},
    {read_timer_state, 5, 0x00},
    {read_timer_state, 6, 0x00},
    {read_timer_state, 7, 0x00},
    {read_timer_state, 8, 0x00},
    {read_timer_state, 9, 0x00},
    {read_timer_state, 10, 0x00},
    {read_timer_state, 11, 0x00},
};

enum ReadTimerCalled : uint8_t { read_timer_calls_open, read_timer_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadTimerCall {
    ReadTimerCalled called{};
    uint8_t argument_count{};
    ReadTimerRef arguments[3]{};
    ReadTimerRef result{};
};

inline constexpr ReadTimerCall read_timer_calls[] = {
    {read_timer_calls_open, 2, {{read_timer_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_timer_calls_fetch, 3, {{read_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_timer_calls_fetch, 3, {{read_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_timer_calls_open, 2, {{read_timer_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_timer_calls_fetch, 3, {{read_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_timer_calls_fetch, 3, {{read_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases nngmrmqrhj.
// Reference cases, generated: set rmrvpjyhqt, 2 cases. Do not edit by hand.
enum ReadWipeBuffer : int8_t { read_wipe_state, read_wipe_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadWipeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadWipeCase {
    ReadWipeRef self{};
    ReadWipeRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into read_wipe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_wipe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadWipeCase read_wipe_cases[] = {
    {{read_wipe_state, 0}, {read_wipe_bank, 0}, 591751049, -25, -42, 0, 8, 0, 3},
    {{read_wipe_state, 0}, {read_wipe_bank, 0}, 591751049, -25, -42, 8, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadWipeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadWipeChange read_wipe_changes[] = {
    {read_wipe_state, 4, 0x07},
    {read_wipe_state, 5, 0x00},
    {read_wipe_state, 6, 0x00},
    {read_wipe_state, 7, 0x00},
    {read_wipe_state, 8, 0x6f},
    {read_wipe_state, 9, 0x00},
    {read_wipe_state, 10, 0x00},
    {read_wipe_state, 11, 0x00},
    {read_wipe_state, 4, 0x00},
    {read_wipe_state, 5, 0x00},
    {read_wipe_state, 6, 0x00},
    {read_wipe_state, 7, 0x00},
    {read_wipe_state, 8, 0x00},
    {read_wipe_state, 9, 0x00},
    {read_wipe_state, 10, 0x00},
    {read_wipe_state, 11, 0x00},
};

enum ReadWipeCalled : uint8_t { read_wipe_calls_open, read_wipe_calls_fetch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadWipeCall {
    ReadWipeCalled called{};
    uint8_t argument_count{};
    ReadWipeRef arguments[3]{};
    ReadWipeRef result{};
};

inline constexpr ReadWipeCall read_wipe_calls[] = {
    {read_wipe_calls_open, 2, {{read_wipe_bank, 0}, {-3, 0}}, {-1, 1}},
    {read_wipe_calls_fetch, 3, {{read_wipe_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_wipe_calls_fetch, 3, {{read_wipe_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 111}},
    {read_wipe_calls_open, 2, {{read_wipe_bank, 0}, {-3, 0}}, {-1, 0}},
    {read_wipe_calls_fetch, 3, {{read_wipe_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_wipe_calls_fetch, 3, {{read_wipe_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases rmrvpjyhqt.
// Reference cases, generated: set rvkmnhyqvm, 6 cases. Do not edit by hand.
enum SaveListsBuffer : int8_t {
    save_lists_state,
    save_lists_items,
    save_lists_table,
    save_lists_payload,
    save_lists_game,
    save_lists_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveListsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveListsCase {
    SaveListsRef self{};
    SaveListsRef arg{};
    int32_t state_wins{};
    int32_t state_losses{};
    SaveListsRef state_victory[3]{};
    SaveListsRef state_defeat[3]{};
    SaveListsRef game_mission{};
    uint32_t mission_kind{};
    SaveListsRef match{};
    /// Index into save_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveListsCase save_lists_cases[] = {
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     2,
     3,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     1u,
     {save_lists_game, 0},
     0,
     5},
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     -1,
     1,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     1u,
     {save_lists_game, 0},
     5,
     1},
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     2,
     -1,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     1u,
     {save_lists_game, 0},
     6,
     2},
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     0,
     0,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     1u,
     {save_lists_game, 0},
     8,
     0},
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     1,
     1,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     0u,
     {save_lists_game, 0},
     8,
     0},
    {{save_lists_state, 0},
     {save_lists_payload, 0},
     2,
     2,
     {{save_lists_items, 16}, {save_lists_items, 32}, {save_lists_items, 48}},
     {{save_lists_items, 64}, {save_lists_items, 80}, {save_lists_items, 96}},
     {save_lists_mission, 0},
     2u,
     {save_lists_game, 0},
     8,
     0},
};

enum SaveListsCalled : uint8_t {
    save_lists_calls_first,
    save_lists_calls_second,
    save_lists_calls_third,
    save_lists_calls_save,
    save_lists_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveListsCall {
    SaveListsCalled called{};
    uint8_t argument_count{};
    SaveListsRef arguments[2]{};
    SaveListsRef result{};
};

inline constexpr SaveListsCall save_lists_calls[] = {
    {save_lists_calls_save, 2, {{save_lists_items, 16}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 32}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 64}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 80}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 96}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 64}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 16}, {save_lists_payload, 0}}, {-1, 0}},
    {save_lists_calls_save, 2, {{save_lists_items, 32}, {save_lists_payload, 0}}, {-1, 0}},
};

// End of reference cases rvkmnhyqvm.
// Reference cases, generated: set ysjrkykptg, 10 cases. Do not edit by hand.
enum SecondScanBuffer : int8_t { second_scan_state, second_scan_game, second_scan_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SecondScanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SecondScanCase {
    SecondScanRef self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    SecondScanRef game_first{};
    SecondScanRef game_last{};
    SecondScanRef game_next{};
    SecondScanRef game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    SecondScanRef match{};
    uint32_t result{};
    /// Index into second_scan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SecondScanCase second_scan_cases[] = {
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     0,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777248u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     55u,
     1,
     9,
     9,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     0,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     9,
     1,
     9,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     0,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777248u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     9,
     9,
     1,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     0,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777248u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     9,
     9,
     9,
     1,
     9,
     9,
     {second_scan_game, 0},
     1u,
     0,
     1},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     9,
     9,
     9,
     9,
     1,
     9,
     {second_scan_game, 0},
     0u,
     1,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777248u,
     55u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     9,
     9,
     9,
     9,
     9,
     1,
     {second_scan_game, 0},
     1u,
     1,
     1},
    {{second_scan_state, 0},
     7,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777248u,
     0u,
     16777248u,
     16777248u,
     0u,
     16777248u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     1,
     1,
     1,
     1,
     1,
     1,
     {second_scan_game, 0},
     7u,
     2,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 312},
     {second_scan_units, 0},
     {second_scan_units, 1248},
     {second_scan_units, 936},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     2,
     0},
    {{second_scan_state, 0},
     0,
     122u,
     9u,
     {second_scan_units, 0},
     {second_scan_units, 624},
     {second_scan_units, 936},
     {second_scan_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {second_scan_game, 0},
     0u,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SecondScanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SecondScanChange second_scan_changes[] = {
    {second_scan_state, 4, 0x01},
    {second_scan_state, 4, 0x01},
};

// End of reference cases ysjrkykptg.
// Reference cases, generated: set xrxxtxrvtj, 10 cases. Do not edit by hand.
enum WipedBuffer : int8_t { wiped_state, wiped_game, wiped_units, wiped_unit, wiped_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WipedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WipedCase {
    const char* name{};
    WipedRef self{};
    WipedRef subject{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    WipedRef game_first{};
    WipedRef game_last{};
    WipedRef game_next{};
    WipedRef game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    WipedRef unit_definition{};
    WipedRef match{};
    /// Index into wiped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wiped_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WipedCase wiped_cases[] = {
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     0,
     4,
     0,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777248u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     55u,
     1,
     9,
     9,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     4,
     3,
     1,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     9,
     1,
     9,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     7,
     4,
     2,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777248u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     55u,
     9,
     9,
     1,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     11,
     3,
     3,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777248u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     9,
     9,
     9,
     1,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     14,
     3,
     4,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     9,
     9,
     9,
     9,
     1,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     17,
     4,
     5,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777248u,
     55u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     9,
     9,
     9,
     9,
     9,
     1,
     {wiped_definition, 0},
     {wiped_game, 0},
     21,
     3,
     6,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     7,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777248u,
     0u,
     16777248u,
     16777248u,
     0u,
     16777248u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     43981u,
     1,
     1,
     1,
     1,
     1,
     1,
     {wiped_definition, 0},
     {wiped_game, 0},
     24,
     3,
     7,
     1},
    {"GUARD",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 312},
     {wiped_units, 0},
     {wiped_units, 1248},
     {wiped_units, 936},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     27,
     4,
     8,
     1},
    {"Other",
     {wiped_state, 0},
     {wiped_unit, 0},
     0,
     122u,
     9u,
     {wiped_units, 0},
     {wiped_units, 624},
     {wiped_units, 936},
     {wiped_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {wiped_definition, 0},
     {wiped_game, 0},
     31,
     0,
     9,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WipedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WipedChange wiped_changes[] = {
    {wiped_state, 4, 0x01},  {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab},
    {wiped_state, 50, 0x00}, {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab},
    {wiped_state, 50, 0x01}, {wiped_state, 4, 0x01},  {wiped_state, 48, 0xcd},
    {wiped_state, 49, 0xab}, {wiped_state, 50, 0x00}, {wiped_state, 48, 0xcd},
    {wiped_state, 49, 0xab}, {wiped_state, 50, 0x01}, {wiped_state, 48, 0xcd},
    {wiped_state, 49, 0xab}, {wiped_state, 50, 0x01}, {wiped_state, 4, 0x01},
    {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab}, {wiped_state, 50, 0x00},
    {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab}, {wiped_state, 50, 0x01},
    {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab}, {wiped_state, 50, 0x01},
    {wiped_state, 4, 0x01},  {wiped_state, 48, 0xcd}, {wiped_state, 49, 0xab},
    {wiped_state, 50, 0x00},
};

enum WipedCalled : uint8_t { wiped_calls_lookup };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WipedCall {
    WipedCalled called{};
    uint8_t argument_count{};
    WipedRef arguments[1]{};
    WipedRef result{};
};

inline constexpr WipedCall wiped_calls[] = {
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
    {wiped_calls_lookup, 1, {{wiped_state, 16}}, {-1, 591768525}},
};

// End of reference cases xrxxtxrvtj.
// Reference cases, generated: set khjvysqyzq, 1 case. Do not edit by hand.
enum WriteAllBuffer : int8_t { write_all_state, write_all_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteAllRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteAllCase {
    WriteAllRef self{};
    WriteAllRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteAllCase write_all_cases[] = {
    {{write_all_state, 0}, {write_all_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteAllCalled : uint8_t { write_all_calls_open, write_all_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteAllCall {
    WriteAllCalled called{};
    uint8_t argument_count{};
    WriteAllRef arguments[3]{};
    WriteAllRef result{};
};

inline constexpr WriteAllCall write_all_calls[] = {
    {write_all_calls_open, 2, {{write_all_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_all_calls_store, 3, {{write_all_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_all_calls_store, 3, {{write_all_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases khjvysqyzq.
// Reference cases, generated: set pnptvrnnmn, 1 case. Do not edit by hand.
enum WriteColumnBuffer : int8_t { write_column_state, write_column_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteColumnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteColumnCase {
    WriteColumnRef self{};
    WriteColumnRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_column_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteColumnCase write_column_cases[] = {
    {{write_column_state, 0}, {write_column_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteColumnCalled : uint8_t { write_column_calls_open, write_column_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteColumnCall {
    WriteColumnCalled called{};
    uint8_t argument_count{};
    WriteColumnRef arguments[3]{};
    WriteColumnRef result{};
};

inline constexpr WriteColumnCall write_column_calls[] = {
    {write_column_calls_open, 2, {{write_column_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_column_calls_store, 3, {{write_column_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_column_calls_store, 3, {{write_column_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases pnptvrnnmn.
// Reference cases, generated: set mztyxwvxsp, 1 case. Do not edit by hand.
enum WriteLeaderBuffer : int8_t { write_leader_state, write_leader_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteLeaderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteLeaderCase {
    WriteLeaderRef self{};
    WriteLeaderRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_leader_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteLeaderCase write_leader_cases[] = {
    {{write_leader_state, 0}, {write_leader_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteLeaderCalled : uint8_t { write_leader_calls_open, write_leader_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteLeaderCall {
    WriteLeaderCalled called{};
    uint8_t argument_count{};
    WriteLeaderRef arguments[3]{};
    WriteLeaderRef result{};
};

inline constexpr WriteLeaderCall write_leader_calls[] = {
    {write_leader_calls_open, 2, {{write_leader_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_leader_calls_store, 3, {{write_leader_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_leader_calls_store, 3, {{write_leader_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases mztyxwvxsp.
// Reference cases, generated: set wmjvtjxkqs, 1 case. Do not edit by hand.
enum WriteQuotaBuffer : int8_t { write_quota_state, write_quota_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteQuotaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteQuotaCase {
    WriteQuotaRef self{};
    WriteQuotaRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_quota_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteQuotaCase write_quota_cases[] = {
    {{write_quota_state, 0}, {write_quota_bank, 0}, 591751049, -25, -42, 0, 4},
};

enum WriteQuotaCalled : uint8_t { write_quota_calls_open, write_quota_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteQuotaCall {
    WriteQuotaCalled called{};
    uint8_t argument_count{};
    WriteQuotaRef arguments[3]{};
    WriteQuotaRef result{};
};

inline constexpr WriteQuotaCall write_quota_calls[] = {
    {write_quota_calls_open, 2, {{write_quota_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_quota_calls_store, 3, {{write_quota_bank, 0}, {-3, 0}, {-1, 4294967254}}, {-1, 1}},
    {write_quota_calls_store, 3, {{write_quota_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_quota_calls_store, 3, {{write_quota_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases wmjvtjxkqs.
// Reference cases, generated: set zknttxqvxt, 1 case. Do not edit by hand.
enum WriteRowBuffer : int8_t { write_row_state, write_row_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteRowCase {
    WriteRowRef self{};
    WriteRowRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteRowCase write_row_cases[] = {
    {{write_row_state, 0}, {write_row_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteRowCalled : uint8_t { write_row_calls_open, write_row_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteRowCall {
    WriteRowCalled called{};
    uint8_t argument_count{};
    WriteRowRef arguments[3]{};
    WriteRowRef result{};
};

inline constexpr WriteRowCall write_row_calls[] = {
    {write_row_calls_open, 2, {{write_row_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_row_calls_store, 3, {{write_row_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_row_calls_store, 3, {{write_row_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases zknttxqvxt.
// Reference cases, generated: set sxkswwgjrm, 1 case. Do not edit by hand.
enum WriteTimerBuffer : int8_t { write_timer_state, write_timer_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteTimerCase {
    WriteTimerRef self{};
    WriteTimerRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteTimerCase write_timer_cases[] = {
    {{write_timer_state, 0}, {write_timer_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteTimerCalled : uint8_t { write_timer_calls_open, write_timer_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteTimerCall {
    WriteTimerCalled called{};
    uint8_t argument_count{};
    WriteTimerRef arguments[3]{};
    WriteTimerRef result{};
};

inline constexpr WriteTimerCall write_timer_calls[] = {
    {write_timer_calls_open, 2, {{write_timer_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_timer_calls_store, 3, {{write_timer_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_timer_calls_store, 3, {{write_timer_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};

// End of reference cases sxkswwgjrm.
// Reference cases, generated: set rhqgvgpptv, 1 case. Do not edit by hand.
enum WriteWipeBuffer : int8_t { write_wipe_state, write_wipe_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteWipeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteWipeCase {
    WriteWipeRef self{};
    WriteWipeRef account{};
    int32_t state_met{};
    int32_t state_cue{};
    int32_t state_left{};
    /// Index into write_wipe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteWipeCase write_wipe_cases[] = {
    {{write_wipe_state, 0}, {write_wipe_bank, 0}, 591751049, -25, -42, 0, 3},
};

enum WriteWipeCalled : uint8_t { write_wipe_calls_open, write_wipe_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteWipeCall {
    WriteWipeCalled called{};
    uint8_t argument_count{};
    WriteWipeRef arguments[3]{};
    WriteWipeRef result{};
};

inline constexpr WriteWipeCall write_wipe_calls[] = {
    {write_wipe_calls_open, 2, {{write_wipe_bank, 0}, {-3, 0}}, {-1, 1}},
    {write_wipe_calls_store, 3, {{write_wipe_bank, 0}, {-3, 0}, {-1, 591751049}}, {-1, 1}},
    {write_wipe_calls_store, 3, {{write_wipe_bank, 0}, {-3, 0}, {-1, 4294967271}}, {-1, 1}},
};
// End of reference cases rhqgvgpptv.

// Reference cases, generated: set rxmpmsvmyv, 2 cases. Do not edit by hand.
enum SingleBuffer : int8_t { single_state, single_game, single_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SingleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SingleCase {
    SingleRef self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    SingleRef game_first{};
    SingleRef game_last{};
    SingleRef game_next{};
    SingleRef game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_x0{};
    int16_t units_x1{};
    int16_t units_x2{};
    int16_t units_x3{};
    int16_t units_x4{};
    int16_t units_x5{};
    SingleRef match{};
    uint32_t result{};
    /// Index into single_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SingleCase single_cases[] = {
    {{single_state, 0},
     0,
     122u,
     9u,
     {single_units, 0},
     {single_units, 0},
     {single_units, 936},
     {single_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {single_game, 0},
     1u,
     0,
     1},
    {{single_state, 0},
     0,
     122u,
     9u,
     {single_units, 0},
     {single_units, 0},
     {single_units, 936},
     {single_units, 1560},
     16777248u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     43981u,
     55u,
     55u,
     55u,
     55u,
     55u,
     1,
     9,
     9,
     9,
     9,
     9,
     {single_game, 0},
     0u,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SingleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SingleChange single_changes[] = {
    {single_state, 4, 0x01},
};
// End of reference cases rxmpmsvmyv.

// Reference cases, generated: set hgzzwpgypk, 3 cases. Do not edit by hand.
enum SecondRowBuffer : int8_t { second_row_state, second_row_game, second_row_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SecondRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SecondRowCase {
    SecondRowRef self{};
    int32_t state_met{};
    uint16_t state_id{};
    uint8_t state_found{};
    SecondRowRef game_first{};
    SecondRowRef game_last{};
    SecondRowRef game_next{};
    SecondRowRef game_end{};
    uint32_t units_f0{};
    uint32_t units_f1{};
    uint32_t units_f2{};
    uint32_t units_f3{};
    uint32_t units_f4{};
    uint32_t units_f5{};
    uint16_t units_t0{};
    uint16_t units_t1{};
    uint16_t units_t2{};
    uint16_t units_t3{};
    uint16_t units_t4{};
    uint16_t units_t5{};
    int16_t units_z0{};
    int16_t units_z1{};
    int16_t units_z2{};
    int16_t units_z3{};
    int16_t units_z4{};
    int16_t units_z5{};
    SecondRowRef match{};
    uint32_t result{};
    /// Index into second_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SecondRowCase second_row_cases[] = {
    {{second_row_state, 0},
     0,
     122u,
     9u,
     {second_row_units, 0},
     {second_row_units, 624},
     {second_row_units, 936},
     {second_row_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     55u,
     55u,
     55u,
     9,
     9,
     9,
     9,
     9,
     9,
     {second_row_game, 0},
     0u,
     0,
     0},
    {{second_row_state, 0},
     0,
     122u,
     9u,
     {second_row_units, 0},
     {second_row_units, 624},
     {second_row_units, 936},
     {second_row_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777248u,
     0u,
     16777216u,
     55u,
     55u,
     55u,
     43981u,
     55u,
     55u,
     9,
     9,
     9,
     1,
     9,
     9,
     {second_row_game, 0},
     1u,
     0,
     1},
    {{second_row_state, 0},
     0,
     122u,
     9u,
     {second_row_units, 0},
     {second_row_units, 624},
     {second_row_units, 936},
     {second_row_units, 1560},
     16777216u,
     0u,
     16777216u,
     16777216u,
     0u,
     16777248u,
     55u,
     55u,
     55u,
     55u,
     55u,
     43981u,
     9,
     9,
     9,
     9,
     9,
     1,
     {second_row_game, 0},
     1u,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SecondRowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SecondRowChange second_row_changes[] = {
    {second_row_state, 4, 0x01},
    {second_row_state, 4, 0x01},
};
// End of reference cases hgzzwpgypk.

/// Applies the recorded edits to a copy. Every other byte must remain intact.
template <typename T, typename Case, typename Change>
T changed(T before, const Case& c, const Change* changes, int buffer = 0) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& edit = changes[c.first_change + i];
        if (edit.buffer == buffer) {
            OA_CHECK(edit.offset < bytes.size());
            bytes.at(edit.offset) = edit.value;
        }
    }
    return std::bit_cast<T>(bytes);
}

template <typename T>
void same(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

void flags() {
    for (const auto& c : latch_cases) {
        EndLists lists{};
        lists.scripted = c.state_scripted;
        lists.win = c.state_win;
        const auto expected = changed(lists, c, latch_changes);
        sim_latch_scripted_end(lists, c.value);
        same(lists, expected);
    }
    for (const auto& c : disable_cases) {
        EndLists lists{};
        lists.enabled = c.state_enabled;
        lists.scripted = c.state_scripted;
        lists.win = c.state_win;
        const auto expected = changed(lists, c, disable_changes);
        sim_disable_mission_end(lists);
        same(lists, expected);
    }
}

template <typename Cases, typename Changes, typename Cross>
void lines(const Cases& cases, const Changes& changes, Cross cross) {
    for (const auto& c : cases) {
        Line line{};
        line.line = c.state_line;
        line.check.state.satisfied = c.state_met;
        const auto expected = changed(line, c, changes);
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.cell[0] = c.unit_x;
        unit.cell[1] = c.unit_z;
        OA_CHECK(cross(line, unit) == c.result);
        same(line, expected);
    }
}

void survivors() {
    for (const auto& c : mark_cases) {
        TypeSearch search{};
        search.type_index = c.state_id;
        search.found = c.state_found;
        const auto expected = changed(search, c, mark_changes);
        KingdomsUnit unit{};
        unit.type_index = c.unit_id;
        unit.flags = c.unit_flags;
        OA_CHECK(sim_mark_live_type(search, unit) == c.result);
        same(search, expected);
    }
    for (const auto& c : clear_cases) {
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, clear_changes);
        KingdomsUnit unit{}, parent{};
        unit.flags = c.unit_flags;
        unit.build_remaining = std::bit_cast<float>(c.unit_remaining);
        unit.occupy_follow = c.unit_follow;
        unit.carrier = c.unit_carrier.buffer == clear_parent ? 31 : 0;
        parent.flags = c.parent_flags;
        EndHooks hooks{};
        hooks.context = &parent;
        hooks.carrier = [](void* context, oa_ref32 id) -> const KingdomsUnit* {
            OA_CHECK(id == 31);
            return static_cast<KingdomsUnit*>(context);
        };
        OA_CHECK(sim_clear_if_unit_lives(check, unit, hooks) == c.result);
        same(check, expected);
    }
}

struct World {
    KingdomsGame game{};
    KingdomsUnit units[6]{};
    UnitEnv env{};
    KingdomsUnitDef def{};
    KingdomsPlayerInfo info{};
    MapScriptHooks hooks{};
    std::string cue;
    int32_t kind{}, pan{}, volume{};
    uint32_t sounds{}, lookups{}, resolved{};
    const char* query{};

    World() {
        env.game = &game;
        env.units = units;
        env.unit_count = 6;
        hooks.units = &env;
        hooks.context = this;
        hooks.unit_def = [](void* p, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &static_cast<World*>(p)->def;
        };
        hooks.unit_seat = [](void* p, const KingdomsUnit& u) {
            OA_CHECK(u.seat == 3);
            return &static_cast<World*>(p)->game.players[2];
        };
        hooks.player_info = [](void* p, const KingdomsPlayer& player) -> const KingdomsPlayerInfo* {
            auto& w = *static_cast<World*>(p);
            OA_CHECK(&player == &w.game.players[2]);
            return &w.info;
        };
        hooks.play_named_sound =
            [](void* p, const char* name, int32_t k, int32_t pan_value, int32_t level) {
                auto& w = *static_cast<World*>(p);
                ++w.sounds;
                w.cue = name;
                w.kind = k;
                w.pan = pan_value;
                w.volume = level;
            };
        hooks.type_id = [](void* p, const char* name) {
            auto& w = *static_cast<World*>(p);
            ++w.lookups;
            OA_CHECK(w.query == name);
            OA_CHECK(std::strcmp(name, "Guard") == 0);
            return w.resolved;
        };
    }

    template <typename Case>
    void seats(const Case& c) {
        game.players[0].units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        game.players[0].units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        game.players[1].units_begin = static_cast<uint32_t>(c.game_next.offset / 312);
        game.players[1].units_end = static_cast<uint32_t>(c.game_end.offset / 312);
        const uint32_t masks[] = {
            c.units_f0, c.units_f1, c.units_f2, c.units_f3, c.units_f4, c.units_f5
        };
        const uint16_t types[] = {
            c.units_t0, c.units_t1, c.units_t2, c.units_t3, c.units_t4, c.units_t5
        };
        const int16_t cells[] = {
            c.units_x0, c.units_x1, c.units_x2, c.units_x3, c.units_x4, c.units_x5
        };
        for (int i = 0; i < 6; ++i) {
            units[i].flags = masks[i];
            units[i].type_index = types[i];
            units[i].cell[0] = cells[i];
        }
    }
};

#ifndef _WIN32
// These errors concern the host bindings. A bad slot must stop the scan
// with a diagnostic before it can read a unit from another seat.
template <typename Run>
void binding_error(const char* expected, Run run) {
    std::FILE* report = std::tmpfile();
    OA_CHECK(report != nullptr);
    if (!report)
        return;
    const auto child = fork();
    if (child == 0) {
        if (dup2(fileno(report), STDERR_FILENO) < 0)
            _exit(1);
        World world;
        run(world);
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        std::rewind(report);
        char line[128]{};
        OA_CHECK(std::fgets(line, sizeof line, report) != nullptr);
        OA_CHECK(std::strcmp(line, expected) == 0);
    }
    std::fclose(report);
}

void invalid_bindings() {
    constexpr auto slot_error = "mission end: invalid or missing condition unit slot\n";
    binding_error(slot_error, [](World& w) {
        w.env.units = nullptr;
        UnitCheck check{};
        (void)sim_test_seat_cleared(check, w.env, {});
    });
    for (int count : {-1, 0, 3}) {
        binding_error(slot_error, [count](World& w) {
            w.env.unit_count = count;
            w.game.players[0].units_end = 3;
            UnitCheck check{};
            (void)sim_test_seat_cleared(check, w.env, {});
        });
    }
    binding_error("mission end: invalid or missing commander side\n", [](World& w) {
        w.info.side = 16;
        w.units[0].seat = 3;
        Condition check{Kind::commander};
        sim_note_commander_dead(check, w.units[0], w.hooks);
    });
    binding_error("mission end: invalid or missing timed\n", [](World& w) {
        EndState state{};
        state.lists.enabled = 1;
        (void)sim_poll_mission_end(state, w.env, {});
    });
}
#endif

template <typename Cases, typename Changes, typename Note>
void commanders(const Cases& cases, const Changes& changes, Note note) {
    for (const auto& c : cases) {
        World world;
        world.info.side = c.info_side;
        oa::base::text::copy_terminated(world.game.sides[c.info_side].commander, "king");
        oa::base::text::copy_terminated(world.def.unitname, c.name);
        KingdomsUnit unit{};
        unit.seat_byte = c.unit_owner;
        unit.seat = 3;
        Condition condition{Kind::commander, c.state_met, c.state_cue};
        const auto expected = changed(condition, c, changes);
        note(condition, unit, world.hooks);
        same(condition, expected);
        if constexpr (requires { c.call_count; }) {
            OA_CHECK(world.sounds == c.call_count);
            if (c.call_count) {
                const auto& call = enemy_calls[c.first_call];
                OA_CHECK(call.called == enemy_calls_play && call.argument_count == 4);
                OA_CHECK(call.arguments[0].buffer == -3 && world.cue == "Victory Condition");
                OA_CHECK(world.kind == call.arguments[1].offset);
                OA_CHECK(world.pan == call.arguments[2].offset);
                OA_CHECK(world.volume == call.arguments[3].offset);
            }
        } else
            OA_CHECK(world.sounds == 0);
    }
}

void casualties() {
    for (const auto& c : count_deaths_cases) {
        World w;
        oa::base::text::copy_terminated(w.def.unitname, c.name);
        Quota quota{};
        quota.kills_left = c.state_left;
        quota.satisfied = c.state_met;
        quota.celebrated = c.state_cue;
        oa::base::text::copy_terminated(quota.type_name, "Scout");
        const auto expected = changed(quota, c, count_deaths_changes);
        sim_note_type_killed(quota, {}, w.hooks);
        same(quota, expected);
        OA_CHECK(w.sounds == 0);
    }
    for (const auto& c : wiped_cases) {
        World w;
        w.seats(c);
        oa::base::text::copy_terminated(w.def.unitname, c.name);
        TypeSearch search{};
        search.check.state.satisfied = c.state_met;
        search.type_index = c.state_id;
        search.found = c.state_found;
        oa::base::text::copy_terminated(search.type_name, "Guard");
        w.query = search.type_name;
        if (c.call_count) {
            const auto& call = wiped_calls[c.first_call];
            OA_CHECK(call.called == wiped_calls_lookup && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == wiped_state && call.arguments[0].offset == 16);
            w.resolved = static_cast<uint32_t>(call.result.offset);
        }
        const auto expected = changed(search, c, wiped_changes);
        sim_note_type_wiped(search, {}, w.hooks);
        same(search, expected);
        OA_CHECK(w.lookups == c.call_count);
    }
}

void scans() {
    for (const auto& c : single_cases) {
        World w;
        w.env.unit_count = 1;
        w.game.players[0].units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        w.game.players[0].units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        w.units[0].flags = c.units_f0;
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, single_changes);
        OA_CHECK(sim_test_seat_cleared(check, w.env, {}) == c.result);
        same(check, expected);
    }
    for (const auto& c : second_row_cases) {
        World w;
        auto& player = w.game.players[1];
        player.units_begin = static_cast<uint32_t>(c.game_next.offset / 312);
        player.units_end = static_cast<uint32_t>(c.game_end.offset / 312);
        w.units[3].flags = c.units_f3;
        w.units[4].flags = c.units_f4;
        w.units[5].flags = c.units_f5;
        w.units[3].cell[1] = c.units_z3;
        w.units[4].cell[1] = c.units_z4;
        w.units[5].cell[1] = c.units_z5;
        Line line{};
        line.check.state = {Kind::pass_z, c.state_met};
        const auto expected = changed(line, c, second_row_changes);
        OA_CHECK(sim_scan_second_seat(line, w.env) == c.result);
        same(line, expected);
    }

    for (const auto& c : cleared_cases) {
        World w;
        w.seats(c);
        UnitCheck check{};
        check.state.satisfied = c.state_met;
        const auto expected = changed(check, c, cleared_changes);
        OA_CHECK(sim_test_seat_cleared(check, w.env, {}) == c.result);
        same(check, expected);
    }
    for (const auto& c : second_scan_cases) {
        World w;
        w.seats(c);
        Line line{};
        line.check.state = {Kind::pass_x, c.state_met};
        const auto expected = changed(line, c, second_scan_changes);
        OA_CHECK(sim_scan_second_seat(line, w.env) == c.result);
        same(line, expected);
    }
}

template <
    typename Record,
    typename Writes,
    typename Stores,
    typename Reads,
    typename Fetches,
    typename Edits>
void account(
    Kind kind,
    const char* name,
    const Writes& writes,
    const Stores& stores,
    const Reads& reads,
    const Fetches& fetches,
    const Edits& edits
) {
    constexpr bool quota = std::is_same_v<Record, Quota>;
    const char* keys[] = {"NumLeftToKill", "Satisfied", "Celebrated"};
    for (const auto& c : writes) {
        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        Record state{kind, c.state_met, c.state_cue};
        if constexpr (quota)
            state.kills_left = c.state_left;
        const auto before = state;
        save_defeat(state, bank);
        same(state, before);
        OA_CHECK(bank.accounts->count == 1 && bank.accounts->open == 0);
        if (bank.accounts->count == 1) {
            const auto& row = bank.accounts->items[0];
            OA_CHECK(std::strcmp(row.name, name) == 0);
            OA_CHECK(row.field_count == static_cast<int32_t>(c.call_count) - 1);
            const auto& open = stores[c.first_call];
            OA_CHECK(
                open.called == 0 && open.argument_count == 2 &&
                open.arguments[0].buffer == c.account.buffer && open.arguments[1].buffer == -3
            );
            for (int i = 0; i < row.field_count && i < (quota ? 3 : 2); ++i) {
                const auto& call = stores[c.first_call + 1 + i];
                OA_CHECK(
                    call.called == 1 && call.argument_count == 3 &&
                    call.arguments[0].buffer == c.account.buffer && call.arguments[1].buffer == -3
                );
                const auto& field = row.fields[i];
                OA_CHECK(std::strcmp(field.name, keys[i + (quota ? 0 : 1)]) == 0);
                OA_CHECK(static_cast<int32_t>(field.type) == 1);
                OA_CHECK(static_cast<uint32_t>(field.integer) == call.arguments[2].offset);
            }
        }
        io::bank_destroy(&bank);
    }
    for (const auto& c : reads) {
        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        const auto& open = fetches[c.first_call];
        OA_CHECK(
            open.called == 0 && open.argument_count == 2 &&
            open.arguments[0].buffer == c.account.buffer && open.arguments[1].buffer == -3
        );
        if (open.result.offset != 0)
            io::bank_open_account(&bank, name);
        for (uint32_t i = 1; i < c.call_count; ++i) {
            const auto& call = fetches[c.first_call + i];
            OA_CHECK(
                call.called == 1 && call.argument_count == 3 &&
                call.arguments[0].buffer == c.account.buffer && call.arguments[1].buffer == -3
            );
            OA_CHECK(call.arguments[2].offset == 0);
            if (open.result.offset != 0)
                OA_CHECK(
                    io::bank_set_int(
                        &bank, keys[i - (quota ? 1 : 0)], static_cast<int32_t>(call.result.offset)
                    )
                );
        }
        Record state{kind, c.state_met, c.state_cue};
        if constexpr (quota)
            state.kills_left = c.state_left;
        const auto expected = changed(state, c, edits);
        load_defeat(state, bank);
        same(state, expected);
        OA_CHECK(bank.accounts->count == 1 && bank.accounts->open == 0);
        if (bank.accounts->count == 1)
            OA_CHECK(std::strcmp(bank.accounts->items[0].name, name) == 0);
        io::bank_destroy(&bank);
    }
}

void accounts() {
    account<Condition>(
        Kind::commander,
        "DefeatCondition_CommanderKilled",
        write_leader_cases,
        write_leader_calls,
        read_leader_cases,
        read_leader_calls,
        read_leader_changes
    );
    account<Condition>(
        Kind::all_killed,
        "DefeatCondition_AllUnitsKilled",
        write_all_cases,
        write_all_calls,
        read_all_cases,
        read_all_calls,
        read_all_changes
    );
    account<Quota>(
        Kind::quota,
        "DefeatCondition_UnitTypeKilled",
        write_quota_cases,
        write_quota_calls,
        read_quota_cases,
        read_quota_calls,
        read_quota_changes
    );
    account<Condition>(
        Kind::wiped,
        "DefeatCondition_AllUnitsKilledOfType",
        write_wipe_cases,
        write_wipe_calls,
        read_wipe_cases,
        read_wipe_calls,
        read_wipe_changes
    );
    account<Condition>(
        Kind::pass_x,
        "DefeatCondition_AnyUnitPassesX",
        write_column_cases,
        write_column_calls,
        read_column_cases,
        read_column_calls,
        read_column_changes
    );
    account<Condition>(
        Kind::pass_z,
        "DefeatCondition_AnyUnitPassesZ",
        write_row_cases,
        write_row_calls,
        read_row_cases,
        read_row_calls,
        read_row_changes
    );
    account<Condition>(
        Kind::timer,
        "DefeatCondition_DeathTimerRunsOut",
        write_timer_cases,
        write_timer_calls,
        read_timer_cases,
        read_timer_calls,
        read_timer_changes
    );
}

struct Events {
    struct Event {
        int slot{};
        oa_ref32 condition{};
        const void* payload{};
    };

    std::vector<Event> log;
    std::vector<uint32_t> answers;
    uint8_t timed{};
    std::array<uint32_t, 6> random_data{};
    std::vector<uint32_t> seeds_at_flag;
    EndHooks hooks{};

    Events() {
        hooks.context = this;
        hooks.destroyed = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({0, id, &u});
        };
        hooks.second = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({1, id, &u});
        };
        hooks.third = [](void* p, oa_ref32 id, const KingdomsUnit& u) {
            static_cast<Events*>(p)->log.push_back({2, id, &u});
        };
        hooks.save = [](void* p, oa_ref32 id, Bank& b) {
            static_cast<Events*>(p)->log.push_back({3, id, &b});
        };
        hooks.load = [](void* p, oa_ref32 id, Bank& b) {
            static_cast<Events*>(p)->log.push_back({4, id, &b});
        };
        hooks.query = [](void* p, oa_ref32 id) {
            auto& e = *static_cast<Events*>(p);
            auto i = e.log.size();
            e.log.push_back({0, id, nullptr});
            OA_CHECK(i < e.answers.size());
            return i < e.answers.size() ? e.answers[i] : 0u;
        };
        hooks.timed = [](void* p) {
            auto& e = *static_cast<Events*>(p);
            OA_CHECK(e.log.empty());
            e.seeds_at_flag.push_back(e.random_data.back());
            return e.timed;
        };
    }
};

template <typename Case>
EndState registered(const Case& c) {
    EndState state{};
    state.lists.victory_count = c.state_wins;
    state.lists.defeat_count = c.state_losses;
    for (int i = 0; i < 3; ++i) {
        state.lists.victory[i] = static_cast<oa_ref32>(c.state_victory[i].offset);
        state.lists.defeat[i] = static_cast<oa_ref32>(c.state_defeat[i].offset);
    }
    return state;
}

template <typename Cases, typename Calls, typename Run>
void events(const Cases& cases, const Calls& calls, Run run) {
    for (const auto& c : cases) {
        auto state = registered(c);
        const auto before = state.lists;
        Events event;
        KingdomsUnit unit{};
        Bank bank{};
        const void* payload{};
        if constexpr (requires { c.mission_kind; }) {
            payload = &bank;
            run(state, MissionHeader{static_cast<int32_t>(c.mission_kind)}, bank, event.hooks);
        } else {
            payload = &unit;
            run(state.lists, unit, event.hooks);
        }
        same(state.lists, before);
        OA_CHECK(event.log.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < event.log.size(); ++i) {
            const auto& call = calls[c.first_call + i];
            const auto& seen = event.log[i];
            OA_CHECK(call.argument_count == 2 && call.called == seen.slot);
            OA_CHECK(call.arguments[0].buffer == 1 && call.arguments[0].offset == seen.condition);
            OA_CHECK(
                call.arguments[1].buffer == c.arg.buffer && call.arguments[1].offset == c.arg.offset
            );
            OA_CHECK(seen.payload == payload);
        }
    }
}

template <typename Cases, typename Calls>
void queries(const Cases& cases, const Calls& calls, bool victory) {
    for (const auto& c : cases) {
        World w;
        w.game.local_seat = c.game_seat;
        w.game.players[c.game_seat].units_built = c.game_present;
        auto state = registered(c);
        const auto before = state.lists;
        Events event;
        for (uint32_t i = 0; i < c.call_count; ++i)
            event.answers.push_back(static_cast<uint32_t>(calls[c.first_call + i].result.offset));
        const auto result = victory ? sim_end_list_all_pass(state.lists, w.game, event.hooks)
                                    : sim_ensure_all_killed(state, w.env, event.hooks);
        OA_CHECK(result == c.result);
        same(state.lists, before);
        OA_CHECK(event.log.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count && i < event.log.size(); ++i) {
            const auto& call = calls[c.first_call + i];
            OA_CHECK(call.called == 0 && call.argument_count == 1 && call.arguments[0].buffer == 1);
            OA_CHECK(event.log[i].condition == call.arguments[0].offset);
        }
    }
}

void defaults() {
    for (const auto& c : default_loss_cases) {
        World w;
        w.game.players[0].units_built = c.game_present;
        w.game.players[0].units_begin = c.game_first;
        w.game.players[0].units_end = c.game_last;
        EndState state{};
        state.fallback.state = {Kind::timer, 42, 43};
        const auto& create = default_loss_calls[c.first_call];
        OA_CHECK(
            c.call_count == 1 && create.called == default_loss_calls_create &&
            create.argument_count == 1
        );
        OA_CHECK(
            create.arguments[0].offset == sizeof(UnitCheck) &&
            create.result.buffer == default_loss_created
        );
        OA_CHECK(sim_ensure_all_killed(state, w.env, {}) == c.result);
        auto lists = changed(EndLists{}, c, default_loss_changes, default_loss_state);
        // The built-in record occupies a reserved slot in the controller.
        OA_CHECK(lists.defeat[0] != 0);
        lists.defeat[0] = UINT32_MAX;
        same(state.lists, lists);
        std::array<uint8_t, 16> fill{};
        fill.fill(0x55);
        auto check =
            changed(std::bit_cast<UnitCheck>(fill), c, default_loss_changes, default_loss_created);
        OA_CHECK(check.visit != 0);
        check.state.kind = Kind::all_killed;
        check.visit = UINT32_MAX;
        same(state.fallback, check);

        Bank bank{};
        OA_CHECK(io::bank_reset(&bank));
        sim_save_end_lists(state, {1}, bank, {});
        OA_CHECK(bank.accounts->count == 1);
        state.fallback.state.satisfied = 23;
        sim_load_end_lists(state, {1}, bank, {});
        same(state.fallback, check);
        io::bank_destroy(&bank);
        sim_fanout_end_slot1(state.lists, {}, {});
        sim_fanout_end_slot2(state.lists, {}, {});
        sim_fanout_end_slot3(state.lists, {}, {});
        OA_CHECK(sim_ensure_all_killed(state, w.env, {}) == c.result);
        same(state.lists, lists);
    }
}

void polling() {
    for (const auto& c : poll_cases) {
        World w;
        w.game.sim_tick = c.game_tick;
        w.game.players[0].units_built = c.game_present;
        w.game.players[0].unit_limit = c.game_limit;
        MissionHeader mission{c.mission_kind};
        w.env.mission = &mission;
        EndState state{};
        state.lists.enabled = c.state_enabled;
        state.lists.scripted = c.state_scripted;
        state.lists.win = c.state_win;
        state.lists.defeat_count = c.state_losses;
        Events event;
        event.timed = c.timed;
        event.random_data.back() = c.rng_seed;
        w.env.slot_seed = &event.random_data.back();
        const auto expected = changed(event.random_data, c, poll_changes, poll_rng);
        if (c.state_defeat.buffer == poll_loss) {
            state.lists.defeat[0] = 12;
            event.answers.push_back(static_cast<uint32_t>(c.loss_met));
        }
        state.deadline = c.deadline;
        const auto before = state.lists;
        OA_CHECK(sim_poll_mission_end(state, w.env, event.hooks) == c.result);
        same(state.lists, before);
        OA_CHECK(event.log.size() == event.answers.size());
        OA_CHECK(state.deadline == (c.deadline_written ? c.deadline_after : c.deadline));
        same(event.random_data, expected);

        // A draw changes the seed in place. Check the seed at each flag read
        // as well as on return, so a draw before the read cannot go unnoticed.
        std::size_t flags_seen = 0;
        bool drew = false;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = poll_calls[c.first_call + i];
            OA_CHECK(call.argument_count == 0);
            if (call.called == poll_calls_flag) {
                OA_CHECK(call.result.buffer == -1 && call.result.offset == event.timed);
                OA_CHECK(flags_seen < event.seeds_at_flag.size());
                if (flags_seen < event.seeds_at_flag.size())
                    OA_CHECK(
                        event.seeds_at_flag[flags_seen] == (drew ? expected.back() : c.rng_seed)
                    );
                ++flags_seen;
            } else {
                OA_CHECK(call.called == poll_calls_random_data);
                OA_CHECK(call.result.buffer == poll_rng && call.result.offset == 0);
                OA_CHECK(!drew);
                drew = true;
            }
        }
        OA_CHECK(flags_seen == event.seeds_at_flag.size());
        OA_CHECK(drew == (event.random_data.back() != c.rng_seed));
    }
}

} // namespace

int main() {
    flags();
    lines(cross_x_cases, cross_x_changes, sim_note_unit_crosses_x);
    lines(cross_z_cases, cross_z_changes, sim_note_unit_crosses_z);
    survivors();
    commanders(enemy_cases, enemy_changes, sim_note_enemy_commander);
    commanders(commander_cases, commander_changes, sim_note_commander_dead);
    casualties();
    scans();
    accounts();
    events(death_cases, death_calls, sim_fanout_end_slot1);
    events(event_two_cases, event_two_calls, sim_fanout_end_slot2);
    events(event_three_cases, event_three_calls, sim_fanout_end_slot3);
    events(save_lists_cases, save_lists_calls, sim_save_end_lists);
    events(load_lists_cases, load_lists_calls, sim_load_end_lists);
    queries(all_pass_cases, all_pass_calls, true);
    queries(any_loss_cases, any_loss_calls, false);
    defaults();
    polling();
#ifndef _WIN32
    invalid_bindings();
#endif
    return oa::test::check_exit_status();
}

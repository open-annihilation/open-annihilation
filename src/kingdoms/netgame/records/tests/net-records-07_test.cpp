// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Directed delivery, team sight, selected chat and the shared send interval.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;

// Reference cases, generated: set mhsmzrsszj, 7 cases. Do not edit by hand.
enum DirectedSendBuffer : int8_t { directed_send_game, directed_send_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectedSendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirectedSendCase {
    DirectedSendRef sender{};
    uint32_t peer{};
    uint8_t value{};
    uint32_t game_sender{};
    uint32_t game_occupied{};
    uint32_t game_target{};
    uint8_t game_status{};
    DirectedSendRef game_setup{};
    uint8_t info_role{};
    DirectedSendRef world{};
    /// Index into directed_send_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DirectedSendCase directed_send_cases[] = {
    {{directed_send_game, 9220},
     265u,
     255u,
     101u,
     1u,
     203u,
     3u,
     {directed_send_info, 0},
     1u,
     {directed_send_game, 0},
     0,
     1},
    {{directed_send_game, 9220},
     265u,
     0u,
     101u,
     2u,
     203u,
     3u,
     {directed_send_info, 0},
     3u,
     {directed_send_game, 0},
     1,
     1},
    {{directed_send_game, 9220},
     265u,
     3u,
     101u,
     1u,
     203u,
     3u,
     {directed_send_info, 0},
     2u,
     {directed_send_game, 0},
     2,
     0},
    {{directed_send_game, 9220},
     265u,
     1u,
     101u,
     1u,
     203u,
     2u,
     {directed_send_info, 0},
     1u,
     {directed_send_game, 0},
     2,
     0},
    {{directed_send_game, 9220},
     265u,
     1u,
     101u,
     1u,
     203u,
     4u,
     {directed_send_info, 0},
     1u,
     {directed_send_game, 0},
     2,
     0},
    {{directed_send_game, 9220},
     265u,
     1u,
     101u,
     0u,
     203u,
     3u,
     {directed_send_info, 0},
     1u,
     {directed_send_game, 0},
     2,
     0},
    {{directed_send_game, 9220},
     265u,
     17u,
     101u,
     1u,
     203u,
     3u,
     {directed_send_info, 0},
     0u,
     {directed_send_game, 0},
     2,
     1},
};

enum DirectedSendCalled : uint8_t { directed_send_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirectedSendCall {
    DirectedSendCalled called{};
    uint8_t argument_count{};
    DirectedSendRef arguments[4]{};
    DirectedSendRef result{};
};

inline constexpr DirectedSendCall directed_send_calls[] = {
    {directed_send_calls_send, 4, {{-1, 101}, {-1, 203}, {-2, 0}, {-1, 2}}, {-1, 1}},
    {directed_send_calls_send, 4, {{-1, 101}, {-1, 203}, {-2, 0}, {-1, 2}}, {-1, 1}},
    {directed_send_calls_send, 4, {{-1, 101}, {-1, 203}, {-2, 0}, {-1, 2}}, {-1, 1}},
};
// End of reference cases mhsmzrsszj.

// Reference cases, generated: set znvyvgvttt, 8 cases. Do not edit by hand.
enum DirectedSightBuffer : int8_t { directed_sight_game, directed_sight_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DirectedSightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DirectedSightCase {
    DirectedSightRef receiver{};
    uint32_t peer{};
    uint8_t value{};
    uint8_t game_previous{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    DirectedSightRef game_first{};
    DirectedSightRef game_last{};
    DirectedSightRef world{};
    /// Index into directed_sight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into directed_sight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DirectedSightCase directed_sight_cases[] = {
    {{directed_sight_game, 9492},
     265u,
     255u,
     0u,
     1u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 936},
     {directed_sight_game, 0},
     0,
     1,
     0,
     6},
    {{directed_sight_game, 9492},
     265u,
     0u,
     1u,
     1u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 624},
     {directed_sight_game, 0},
     1,
     1,
     6,
     2},
    {{directed_sight_game, 9492},
     265u,
     1u,
     1u,
     1u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 936},
     {directed_sight_game, 0},
     2,
     0,
     8,
     0},
    {{directed_sight_game, 9492},
     265u,
     1u,
     0u,
     1u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 0},
     {directed_sight_game, 0},
     2,
     1,
     8,
     0},
    {{directed_sight_game, 9492},
     265u,
     1u,
     0u,
     0u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 624},
     {directed_sight_game, 0},
     3,
     0,
     8,
     0},
    {{directed_sight_game, 9492},
     265u,
     1u,
     0u,
     1u,
     2u,
     {directed_sight_units, 312},
     {directed_sight_units, 312},
     {directed_sight_game, 0},
     3,
     0,
     8,
     0},
    {{directed_sight_game, 9492},
     265u,
     1u,
     0u,
     1u,
     4u,
     {directed_sight_units, 312},
     {directed_sight_units, 312},
     {directed_sight_game, 0},
     3,
     0,
     8,
     0},
    {{directed_sight_game, 9492},
     265u,
     1u,
     2u,
     2u,
     3u,
     {directed_sight_units, 312},
     {directed_sight_units, 312},
     {directed_sight_game, 0},
     3,
     1,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DirectedSightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DirectedSightChange directed_sight_changes[] = {
    {directed_sight_game, 9748, 0xff},
    {directed_sight_game, 9748, 0x00},
    {directed_sight_game, 9748, 0x01},
    {directed_sight_game, 9748, 0x01},
};

enum DirectedSightCalled : uint8_t { directed_sight_calls_retarget, directed_sight_calls_stamp };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DirectedSightCall {
    DirectedSightCalled called{};
    uint8_t argument_count{};
    DirectedSightRef arguments[3]{};
    DirectedSightRef result{};
};

inline constexpr DirectedSightCall directed_sight_calls[] = {
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 444}, {directed_sight_game, 9492}},
     {-1, 0}},
    {directed_sight_calls_stamp, 3, {{directed_sight_units, 444}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 756}, {directed_sight_game, 9492}},
     {-1, 0}},
    {directed_sight_calls_stamp, 3, {{directed_sight_units, 756}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 1068}, {directed_sight_game, 9492}},
     {-1, 0}},
    {directed_sight_calls_stamp, 3, {{directed_sight_units, 1068}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 444}, {directed_sight_game, 11668}},
     {-1, 0}},
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 756}, {directed_sight_game, 11668}},
     {-1, 0}},
    {directed_sight_calls_retarget,
     2,
     {{directed_sight_units, 444}, {directed_sight_game, 9492}},
     {-1, 0}},
    {directed_sight_calls_stamp, 3, {{directed_sight_units, 444}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases znvyvgvttt.

// Reference cases, generated: set qvxjhvjymm, 4 cases. Do not edit by hand.
enum TeamMapBuffer : int8_t {
    team_map_game,
    team_map_unit,
    team_map_local,
    team_map_other,
    team_map_grid
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TeamMapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TeamMapCase {
    TeamMapRef receiver{};
    uint32_t peer{};
    uint8_t value{};
    uint8_t game_previous{};
    uint32_t game_source{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint8_t game_remote{};
    TeamMapRef game_local_map{};
    TeamMapRef game_other_map{};
    uint32_t game_columns{};
    uint32_t game_rows{};
    TeamMapRef game_grid{};
    TeamMapRef game_first{};
    TeamMapRef game_last{};
    TeamMapRef unit_selected{};
    uint8_t unit_extent{};
    uint8_t unit_live{};
    uint8_t local_count{};
    uint8_t other_count{};
    uint16_t grid_bits{};
    TeamMapRef world{};
    /// Index into team_map_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TeamMapCase team_map_cases[] = {
    {{team_map_game, 9492},
     9u,
     2u,
     0u,
     1u,
     3u,
     1u,
     9u,
     {team_map_local, 0},
     {team_map_other, 0},
     2u,
     2u,
     {team_map_grid, 0},
     {team_map_unit, 0},
     {team_map_unit, 0},
     {team_map_game, 11668},
     1u,
     1u,
     5u,
     7u,
     8u,
     {team_map_game, 0},
     0,
     6},
    {{team_map_game, 9492},
     9u,
     0u,
     2u,
     1u,
     3u,
     1u,
     9u,
     {team_map_local, 0},
     {team_map_other, 0},
     2u,
     2u,
     {team_map_grid, 0},
     {team_map_unit, 0},
     {team_map_unit, 0},
     {team_map_game, 9492},
     1u,
     1u,
     5u,
     7u,
     8u,
     {team_map_game, 0},
     6,
     5},
    {{team_map_game, 9492},
     9u,
     2u,
     1u,
     1u,
     3u,
     1u,
     9u,
     {team_map_local, 0},
     {team_map_other, 0},
     2u,
     2u,
     {team_map_grid, 0},
     {team_map_unit, 0},
     {team_map_unit, 0},
     {team_map_game, 9492},
     1u,
     1u,
     5u,
     7u,
     8u,
     {team_map_game, 0},
     11,
     2},
    {{team_map_game, 9492},
     9u,
     1u,
     1u,
     1u,
     3u,
     1u,
     9u,
     {team_map_local, 0},
     {team_map_other, 0},
     2u,
     2u,
     {team_map_grid, 0},
     {team_map_unit, 0},
     {team_map_unit, 0},
     {team_map_game, 9492},
     1u,
     1u,
     5u,
     7u,
     8u,
     {team_map_game, 0},
     13,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TeamMapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TeamMapChange team_map_changes[] = {
    {team_map_game, 9748, 0x02},
    {team_map_unit, 132, 0x14},
    {team_map_unit, 133, 0x35},
    {team_map_local, 0, 0x06},
    {team_map_other, 0, 0x06},
    {team_map_grid, 0, 0x0a},
    {team_map_game, 9748, 0x00},
    {team_map_unit, 132, 0x94},
    {team_map_unit, 133, 0x3d},
    {team_map_unit, 163, 0x00},
    {team_map_local, 0, 0x04},
    {team_map_game, 9748, 0x02},
    {team_map_grid, 0, 0x0a},
};
// End of reference cases qvxjhvjymm.

// Reference cases, generated: set sjjytjvtrw, 14 cases. Do not edit by hand.
enum SelectedChatBuffer : int8_t {
    selected_chat_game,
    selected_chat_audience,
    selected_chat_own,
    selected_chat_other,
    selected_chat_front,
    selected_chat_text,
    selected_chat_label,
    selected_chat_mode
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectedChatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectedChatCase {
    SelectedChatRef sender{};
    SelectedChatRef selected{};
    SelectedChatRef body{};
    uint32_t channel{};
    SelectedChatRef recipient{};
    uint32_t game_occupied{};
    uint8_t game_local{};
    uint8_t game_status{};
    uint32_t game_front{};
    uint8_t game_front_status{};
    uint32_t game_end{};
    SelectedChatRef game_from_setup{};
    SelectedChatRef game_to_setup{};
    SelectedChatRef game_end_setup{};
    SelectedChatRef game_mission{};
    uint32_t game_spare{};
    uint8_t game_spare_status{};
    SelectedChatRef game_spare_setup{};
    uint8_t audience_mask[11]{};
    uint8_t own_flags{};
    uint8_t other_role{};
    uint8_t other_flags{};
    uint8_t front_role{};
    uint8_t front_flags{};
    uint32_t mode_kind{};
    SelectedChatRef world{};
    /// Index into selected_chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectedChatCase selected_chat_cases[] = {
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     1u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     0,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {-1, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     2u,
     {selected_chat_game, 0},
     3,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     257u,
     {selected_chat_label, 0},
     0u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     1u,
     1u,
     1u,
     1u,
     0u,
     4u,
     {selected_chat_game, 0},
     6,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     1u,
     1u,
     2u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     9,
     2},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     2u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     11,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     2u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     14,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     4u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     17,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     0u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     20,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     23,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     26,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     29,
     2},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     0u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     31,
     3},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {selected_chat_label, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     2u,
     1u,
     2u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     34,
     4},
    {{selected_chat_game, 9492},
     {selected_chat_audience, 0},
     {selected_chat_text, 0},
     4u,
     {-1, 0},
     1u,
     7u,
     3u,
     1u,
     3u,
     1u,
     {selected_chat_own, 0},
     {selected_chat_front, 0},
     {selected_chat_other, 0},
     {selected_chat_mode, 0},
     1u,
     3u,
     {selected_chat_front, 0},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     0u,
     1u,
     1u,
     1u,
     0u,
     3u,
     {selected_chat_game, 0},
     38,
     4},
};

enum SelectedChatCalled : uint8_t {
    selected_chat_calls_send,
    selected_chat_calls_report,
    selected_chat_calls_post
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectedChatCall {
    SelectedChatCalled called{};
    uint8_t argument_count{};
    SelectedChatRef arguments[4]{};
    SelectedChatRef result{};
};

inline constexpr SelectedChatCall selected_chat_calls[] = {
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 257}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 9220}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_send, 2, {{selected_chat_game, 11668}, {-2, 0}}, {-1, 0}},
    {selected_chat_calls_report, 1, {{-2, 0}}, {-1, 0}},
    {selected_chat_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases sjjytjvtrw.

// Reference cases, generated: set pvkgtxtrqy, 10 cases. Do not edit by hand.
enum PacingBuffer : int8_t { pacing_queue };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PacingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PacingCase {
    PacingRef queue_ptr{};
    int32_t rate{};
    uint32_t enabled{};
    bool enabled_written{};
    uint32_t enabled_after{};
    /// Index into pacing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pacing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PacingCase pacing_cases[] = {
    {{pacing_queue, 0}, -1, 1u, true, 0u, 0, 0, 0, 0},
    {{pacing_queue, 0}, 0, 1u, false, 0, 0, 12, 0, 1},
    {{pacing_queue, 0}, 1, 1u, false, 0, 12, 13, 1, 1},
    {{pacing_queue, 0}, 2, 1u, false, 0, 25, 13, 2, 1},
    {{pacing_queue, 0}, 3, 1u, false, 0, 38, 13, 3, 1},
    {{pacing_queue, 0}, 7, 1u, false, 0, 51, 12, 4, 1},
    {{pacing_queue, 0}, 15, 1u, false, 0, 63, 12, 5, 1},
    {{pacing_queue, 0}, 29, 1u, false, 0, 75, 12, 6, 1},
    {{pacing_queue, 0}, 30, 1u, false, 0, 87, 12, 7, 1},
    {{pacing_queue, 0}, 31, 1u, false, 0, 99, 12, 8, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PacingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PacingChange pacing_changes[] = {
    {pacing_queue, 4, 0xc8},     {pacing_queue, 12, 0x06},    {pacing_queue, 4176, 0x06},
    {pacing_queue, 8340, 0x06},  {pacing_queue, 12504, 0x06}, {pacing_queue, 16668, 0x06},
    {pacing_queue, 20832, 0x06}, {pacing_queue, 24996, 0x06}, {pacing_queue, 29160, 0x06},
    {pacing_queue, 33324, 0x06}, {pacing_queue, 37488, 0x06}, {pacing_queue, 41652, 0x06},
    {pacing_queue, 4, 0xf4},     {pacing_queue, 5, 0x01},     {pacing_queue, 12, 0x0f},
    {pacing_queue, 4176, 0x0f},  {pacing_queue, 8340, 0x0f},  {pacing_queue, 12504, 0x0f},
    {pacing_queue, 16668, 0x0f}, {pacing_queue, 20832, 0x0f}, {pacing_queue, 24996, 0x0f},
    {pacing_queue, 29160, 0x0f}, {pacing_queue, 33324, 0x0f}, {pacing_queue, 37488, 0x0f},
    {pacing_queue, 41652, 0x0f}, {pacing_queue, 4, 0xf4},     {pacing_queue, 5, 0x01},
    {pacing_queue, 12, 0x0f},    {pacing_queue, 4176, 0x0f},  {pacing_queue, 8340, 0x0f},
    {pacing_queue, 12504, 0x0f}, {pacing_queue, 16668, 0x0f}, {pacing_queue, 20832, 0x0f},
    {pacing_queue, 24996, 0x0f}, {pacing_queue, 29160, 0x0f}, {pacing_queue, 33324, 0x0f},
    {pacing_queue, 37488, 0x0f}, {pacing_queue, 41652, 0x0f}, {pacing_queue, 4, 0x4d},
    {pacing_queue, 5, 0x01},     {pacing_queue, 12, 0x0a},    {pacing_queue, 4176, 0x0a},
    {pacing_queue, 8340, 0x0a},  {pacing_queue, 12504, 0x0a}, {pacing_queue, 16668, 0x0a},
    {pacing_queue, 20832, 0x0a}, {pacing_queue, 24996, 0x0a}, {pacing_queue, 29160, 0x0a},
    {pacing_queue, 33324, 0x0a}, {pacing_queue, 37488, 0x0a}, {pacing_queue, 41652, 0x0a},
    {pacing_queue, 4, 0x8e},     {pacing_queue, 12, 0x05},    {pacing_queue, 4176, 0x05},
    {pacing_queue, 8340, 0x05},  {pacing_queue, 12504, 0x05}, {pacing_queue, 16668, 0x05},
    {pacing_queue, 20832, 0x05}, {pacing_queue, 24996, 0x05}, {pacing_queue, 29160, 0x05},
    {pacing_queue, 33324, 0x05}, {pacing_queue, 37488, 0x05}, {pacing_queue, 41652, 0x05},
    {pacing_queue, 4, 0x42},     {pacing_queue, 12, 0x02},    {pacing_queue, 4176, 0x02},
    {pacing_queue, 8340, 0x02},  {pacing_queue, 12504, 0x02}, {pacing_queue, 16668, 0x02},
    {pacing_queue, 20832, 0x02}, {pacing_queue, 24996, 0x02}, {pacing_queue, 29160, 0x02},
    {pacing_queue, 33324, 0x02}, {pacing_queue, 37488, 0x02}, {pacing_queue, 41652, 0x02},
    {pacing_queue, 4, 0x22},     {pacing_queue, 12, 0x02},    {pacing_queue, 4176, 0x02},
    {pacing_queue, 8340, 0x02},  {pacing_queue, 12504, 0x02}, {pacing_queue, 16668, 0x02},
    {pacing_queue, 20832, 0x02}, {pacing_queue, 24996, 0x02}, {pacing_queue, 29160, 0x02},
    {pacing_queue, 33324, 0x02}, {pacing_queue, 37488, 0x02}, {pacing_queue, 41652, 0x02},
    {pacing_queue, 4, 0x21},     {pacing_queue, 12, 0x01},    {pacing_queue, 4176, 0x01},
    {pacing_queue, 8340, 0x01},  {pacing_queue, 12504, 0x01}, {pacing_queue, 16668, 0x01},
    {pacing_queue, 20832, 0x01}, {pacing_queue, 24996, 0x01}, {pacing_queue, 29160, 0x01},
    {pacing_queue, 33324, 0x01}, {pacing_queue, 37488, 0x01}, {pacing_queue, 41652, 0x01},
    {pacing_queue, 4, 0x21},     {pacing_queue, 12, 0x01},    {pacing_queue, 4176, 0x01},
    {pacing_queue, 8340, 0x01},  {pacing_queue, 12504, 0x01}, {pacing_queue, 16668, 0x01},
    {pacing_queue, 20832, 0x01}, {pacing_queue, 24996, 0x01}, {pacing_queue, 29160, 0x01},
    {pacing_queue, 33324, 0x01}, {pacing_queue, 37488, 0x01}, {pacing_queue, 41652, 0x01},
};

enum PacingCalled : uint8_t { pacing_calls_note };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PacingCall {
    PacingCalled called{};
    uint8_t argument_count{};
    PacingRef arguments[1]{};
    PacingRef result{};
};

inline constexpr PacingCall pacing_calls[] = {
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
    {pacing_calls_note, 0, {}, {-1, 0}},
};
// End of reference cases pvkgtxtrqy.

// Reference cases, generated: set kjspqwwzrk, 7 cases. Do not edit by hand.
enum IntervalBuffer : int8_t { interval_channel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IntervalRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IntervalCase {
    IntervalRef current{};
    uint32_t milliseconds{};
    /// Index into interval_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr IntervalCase interval_cases[] = {
    {{interval_channel, 0}, 33u, 0, 1},
    {{interval_channel, 0}, 34u, 1, 1},
    {{interval_channel, 0}, 66u, 2, 1},
    {{interval_channel, 0}, 142u, 3, 1},
    {{interval_channel, 0}, 200u, 4, 1},
    {{interval_channel, 0}, 333u, 5, 1},
    {{interval_channel, 0}, 500u, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IntervalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr IntervalChange interval_changes[] = {
    {interval_channel, 4, 0x01},
    {interval_channel, 4, 0x02},
    {interval_channel, 4, 0x02},
    {interval_channel, 4, 0x05},
    {interval_channel, 4, 0x06},
    {interval_channel, 4, 0x0a},
    {interval_channel, 4, 0x0f},
};
// End of reference cases kjspqwwzrk.

/// Wire bytes at each guaranteed send.
constexpr uint8_t messages[][2] = {
    {0x15, 0xff},
    {0x15, 0x0},
    {0x15, 0x11},
};

/// The text received by the local chat service.
constexpr std::string_view lines[] = {
    "Blue->Red: Hello",
    "Blue: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue->Red: Hello",
    "Blue: XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX"
    "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX"
    "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX"
    "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX",
};

struct Event {
    SelectedChatCalled kind{};
    std::string line{};
    uint32_t target{};
    uint8_t channel{};
    uint16_t flags{};
    uint8_t seat{};
};

struct Fixture {
    KingdomsGame game{};
    KingdomsNetSession network{};
    KingdomsPlayerInfo info[11]{};
    KingdomsUnit units[5]{};
    sim::visibility::SightHooks sight{};
    sim::core::units::UnitEnv world{};
    sim::core::units::MissionHeader mission{};
    std::array<uint8_t, 299> packet{};
    Session session{game, network, world, info, packet};
    DirectedHooks hooks{};
    size_t sent{};
    uint32_t from{};
    uint32_t to{};
    wire::DirectedMessage message{};
    std::vector<Event> events{};

    Fixture() {
        world.game = &game;
        world.units = units;
        world.unit_count = 5;
        world.sight = &sight;
        world.mission = &mission;
        session.hooks.context = this;
        hooks.context = this;
        hooks.guaranteed =
            [](void* context, uint32_t from, uint32_t to, const wire::DirectedMessage& message) {
                auto& f = *static_cast<Fixture*>(context);
                ++f.sent;
                f.from = from;
                f.to = to;
                f.message = message;
                return 1u;
            };
        session.hooks.direct = [](void* context,
                                  uint32_t from,
                                  uint32_t to,
                                  std::span<const uint8_t> bytes,
                                  Delivery mode) {
            auto& f = *static_cast<Fixture*>(context);
            OA_CHECK(from == 41);
            OA_CHECK(mode == Delivery::normal);
            OA_CHECK(bytes.size() == 299);
            OA_CHECK(bytes.front() == 5);
            const auto end = std::find(bytes.begin() + 1, bytes.end(), 0);
            OA_CHECK(end != bytes.end());
            f.events.push_back({selected_chat_calls_send, std::string(bytes.begin() + 1, end), to});
            return 1u;
        };
        hooks.report = [](void* context, std::string_view line) {
            static_cast<Fixture*>(context)->events.push_back(
                {selected_chat_calls_report, std::string(line)}
            );
            return 0u;
        };
        session.hooks.chat = [](void* context,
                                std::string_view line,
                                uint8_t channel,
                                uint16_t flags,
                                uint8_t seat) {
            static_cast<Fixture*>(context)->events.push_back(
                {selected_chat_calls_post, std::string(line), 0, channel, flags, seat}
            );
        };
    }

    void setup(size_t i, uint8_t role, uint8_t flags) {
        KingdomsNetPlayerSetup block{};
        block.role = role;
        block.flags = flags;
        info[i] = std::bit_cast<KingdomsPlayerInfo>(block);
    }
};

/// Checks each destination filter and both wire bytes at the delivery boundary.
void test_directed_send() {
    for (const auto& r : directed_send_cases) {
        Fixture f;
        auto& sender = f.game.players[0];
        auto& to = f.game.players[9];
        sender.directplay_id = r.game_sender;
        to.directplay_id = r.game_target;
        to.occupied = r.game_occupied;
        to.status = r.game_status;
        f.setup(9, r.info_role, 0);
        const auto before = f.game;
        net_send_directed_byte(f.session, sender, static_cast<uint8_t>(r.peer), r.value, f.hooks);
        OA_CHECK(std::memcmp(&before, &f.game, sizeof before) == 0);
        OA_CHECK(f.sent == r.call_count);
        if (r.call_count) {
            const auto& call = directed_send_calls[r.first_call];
            OA_CHECK(f.from == call.arguments[0].offset);
            OA_CHECK(f.to == call.arguments[1].offset);
            OA_CHECK(sizeof f.message == static_cast<size_t>(call.arguments[3].offset));
            OA_CHECK(f.message.type == messages[r.first_call][0]);
            OA_CHECK(f.message.value == messages[r.first_call][1]);
        }
    }
}

/// Converts a player position in the match to a zero-based seat.
size_t seat_index(int64_t position) {
    return (static_cast<size_t>(position) - offsetof(KingdomsGame, players)) /
           sizeof(KingdomsPlayer);
}

/// Matches each retarget and stamp to the affected unit, including both ends of the range.
void test_sight_walk() {
    for (const auto& r : directed_sight_cases) {
        Fixture f;
        auto& receiver = f.game.players[seat_index(r.receiver.offset)];
        auto& sender = f.game.players[9];
        sender.occupied = r.game_occupied;
        sender.status = r.game_status;
        sender.units_begin = static_cast<oa_ref32>(r.game_first.offset / 312);
        sender.units_end = static_cast<oa_ref32>(r.game_last.offset / 312);
        receiver.index = 1;
        receiver.team_seat[9] = r.game_previous;
        auto expected = f.game;
        for (size_t j = 0; j < r.change_count; ++j) {
            const auto& change = directed_sight_changes[r.first_change + j];
            OA_CHECK(change.buffer == directed_sight_game);
            OA_CHECK(
                change.offset == offsetof(KingdomsGame, players) + sizeof(KingdomsPlayer) +
                                     offsetof(KingdomsPlayer, team_seat) + 9
            );
            expected.players[1].team_seat[9] = change.value;
        }
        KingdomsUnit after[5]{};
        for (size_t j = 0; j < r.call_count; ++j) {
            const auto& call = directed_sight_calls[r.first_call + j];
            OA_CHECK(call.arguments[0].buffer == directed_sight_units);
            const size_t slot =
                (static_cast<size_t>(call.arguments[0].offset) - offsetof(KingdomsUnit, sight)) /
                sizeof(KingdomsUnit);
            auto& sight = after[slot].sight;
            if (call.called == directed_sight_calls_retarget) {
                OA_CHECK(call.arguments[1].buffer == directed_sight_game);
                sight.selected_seat =
                    static_cast<oa_ref32>(seat_index(call.arguments[1].offset) + 1);
            } else {
                OA_CHECK(sight.selected_seat == 2);
                sight.live = static_cast<uint8_t>(call.arguments[1].offset);
                OA_CHECK(call.arguments[2].offset == 1);
            }
        }
        net_handle_directed_byte(f.session, receiver, static_cast<uint8_t>(r.peer), r.value);
        OA_CHECK(std::memcmp(&f.game, &expected, sizeof expected) == 0);
        OA_CHECK(std::memcmp(f.units, after, sizeof after) == 0);
    }
}

/// Checks the live disk removal, the new disk and the explored bit on a one-cell map.
void test_sight_cells() {
    // Selected seat positions after the change, with match references normalized.
    constexpr int64_t selected[] = {9492, 11668, 9492, 9492};
    for (const auto& r : team_map_cases) {
        Fixture f;
        auto& receiver = f.game.players[r.game_index];
        auto& sender = f.game.players[r.game_remote];
        sender.occupied = r.game_source;
        sender.status = r.game_status;
        sender.index = r.game_remote;
        receiver.index = r.game_index;
        receiver.team_seat[9] = r.game_previous;
        f.game.map_tiles_x = static_cast<int32_t>(r.game_columns);
        f.game.map_tiles_y = static_cast<int32_t>(r.game_rows);
        auto& sight = f.units[0].sight;
        sight.selected_seat = static_cast<oa_ref32>(seat_index(r.unit_selected.offset) + 1);
        sight.extent = r.unit_extent;
        sight.live = r.unit_live;
        auto local = r.local_count;
        auto remote = r.other_count;
        auto grid = r.grid_bits;
        f.sight.buffers.los[1] = &local;
        f.sight.buffers.los[9] = &remote;
        f.sight.buffers.grid = &grid;
        auto game = f.game;
        auto unit = f.units[0];
        auto expected_local = local;
        auto expected_remote = remote;
        auto expected_grid = grid;
        for (size_t j = 0; j < r.change_count; ++j) {
            const auto& c = team_map_changes[r.first_change + j];
            switch (c.buffer) {
            case team_map_local:
                expected_local = c.value;
                break;
            case team_map_other:
                expected_remote = c.value;
                break;
            case team_map_grid:
                expected_grid = c.value;
                break;
            case team_map_game:
                game.players[1].team_seat[9] = c.value;
                break;
            case team_map_unit:
                if (c.offset == offsetof(KingdomsUnit, sight) + offsetof(KingdomsSight, live))
                    unit.sight.live = c.value;
                else
                    OA_CHECK(c.offset == 132 || c.offset == 133);
                break;
            default:
                OA_CHECK(false);
            }
        }
        unit.sight.selected_seat =
            static_cast<oa_ref32>(seat_index(selected[&r - team_map_cases]) + 1);
        net_handle_directed_byte(f.session, receiver, static_cast<uint8_t>(r.peer), r.value);
        OA_CHECK(std::memcmp(&f.game, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(f.units, &unit, sizeof unit) == 0);
        OA_CHECK(local == expected_local);
        OA_CHECK(remote == expected_remote);
        OA_CHECK(grid == expected_grid);
    }
}

/// Checks the directed records and the report before the local post.
void test_chat() {
    for (const auto& r : selected_chat_cases) {
        Fixture f;
        auto& sender = f.game.players[1];
        sender.occupied = r.game_occupied;
        std::memcpy(sender.name, "Blue", sizeof "Blue");
        f.setup(1, 0, r.own_flags);
        f.game.local_seat = r.game_local;
        f.game.players[7].status = 1;
        f.game.players[7].directplay_id = 41;
        f.game.players[0].occupied = r.game_front;
        f.game.players[0].status = r.game_front_status;
        f.game.players[0].directplay_id = 70;
        f.setup(0, r.front_role, r.front_flags);
        f.game.players[9].occupied = r.game_end;
        f.game.players[9].status = r.game_status;
        f.game.players[9].directplay_id = 79;
        f.setup(9, r.other_role, r.other_flags);
        // The spare record follows the last possible recipient.
        f.game.players[10].occupied = r.game_spare;
        f.game.players[10].status = r.game_spare_status;
        f.game.players[10].directplay_id = 80;
        f.setup(10, r.front_role, r.front_flags);
        f.mission.kind = static_cast<int32_t>(r.mode_kind);
        const auto index = &r - selected_chat_cases;
        const std::string text = index == 13 ? std::string(292, 'X') : "Hello";
        const auto before = f.game;
        net_send_selected_chat(
            f.session,
            1,
            std::span{r.audience_mask}.first<10>(),
            text.c_str(),
            static_cast<uint8_t>(r.channel),
            r.recipient.buffer == selected_chat_label ? "Red" : nullptr,
            f.hooks
        );
        OA_CHECK(std::memcmp(&before, &f.game, sizeof before) == 0);
        OA_CHECK(f.events.size() == r.call_count);
        for (size_t j = 0; j < r.call_count && j < f.events.size(); ++j) {
            const auto& call = selected_chat_calls[r.first_call + j];
            const auto& event = f.events[j];
            OA_CHECK(event.kind == call.called);
            OA_CHECK(event.line == lines[index]);
            if (call.called == selected_chat_calls_send) {
                OA_CHECK(call.arguments[0].buffer == selected_chat_game);
                OA_CHECK(event.target == 70 + seat_index(call.arguments[0].offset));
            }
            if (call.called == selected_chat_calls_post) {
                OA_CHECK(event.channel == static_cast<uint8_t>(call.arguments[1].offset));
                OA_CHECK(event.flags == call.arguments[2].offset);
                OA_CHECK(event.seat == static_cast<uint8_t>(call.arguments[3].offset));
            }
        }
    }
}

/// Checks the shared rate against the stored milliseconds and all eleven tick intervals.
void test_send_pacing() {
    for (const auto& r : pacing_cases) {
        const auto pacing = oa::netgame::send_pacing(r.rate);
        OA_CHECK(r.call_count == (pacing.layer_enabled ? 1u : 0u));
        if (r.call_count)
            OA_CHECK(pacing_calls[r.first_call].called == pacing_calls_note);
        OA_CHECK(pacing.layer_enabled == ((r.enabled_written ? r.enabled_after : r.enabled) != 0));
        KingdomsSendQueue expected{};
        for (size_t j = 0; j < r.change_count; ++j) {
            const auto& c = pacing_changes[r.first_change + j];
            OA_CHECK(c.buffer == pacing_queue);
            if (c.offset == offsetof(KingdomsSendQueue, default_rate))
                expected.default_rate = c.value;
            else if (c.offset == offsetof(KingdomsSendQueue, default_rate) + 1)
                expected.default_rate |= static_cast<uint32_t>(c.value) << 8;
            else {
                const auto start = offsetof(KingdomsSendQueue, channels) +
                                   offsetof(KingdomsNetChannel, interval_ticks);
                const auto slot = (c.offset - start) / sizeof(KingdomsNetChannel);
                OA_CHECK(slot < 11 && c.offset == start + slot * sizeof(KingdomsNetChannel));
                expected.channels[slot].interval_ticks = c.value;
            }
        }
        OA_CHECK(static_cast<uint32_t>(pacing.interval_ms) == expected.default_rate);
        for (const auto& ch : expected.channels)
            OA_CHECK(pacing.ticks_between_sends == ch.interval_ticks);
    }
    for (const auto& r : interval_cases) {
        const auto& c = interval_changes[r.first_change];
        OA_CHECK(r.change_count == 1 && c.offset == offsetof(KingdomsNetChannel, interval_ticks));
        bool matched = false;
        for (const auto& p : pacing_cases) {
            const auto pacing = oa::netgame::send_pacing(p.rate);
            if (static_cast<uint32_t>(pacing.interval_ms) == r.milliseconds) {
                OA_CHECK(pacing.ticks_between_sends == c.value);
                matched = true;
            }
        }
        OA_CHECK(matched);
    }
}

/// Checks the common payload limit independently of packet pool ownership.
void test_queue_limit() {
    namespace net = oa::netgame;

    struct Packet {
        uint32_t sender{};
        uint8_t type{};
        size_t size{};
        uint32_t accepted{};
        uint32_t pending{};
    };

    constexpr Packet packets[] = {
        {35, 21, 2, 1, 2},
        {35, 21, 1066, 1, 1066},
        {35, 21, 1067, 0, 0},
    };
    for (const auto& p : packets) {
        net::SendChannel channel{};
        net::send_channel_init(&channel, 0, 6);
        uint8_t bytes[1067]{p.type};
        const auto result = net::send_channel_queue(&channel, p.sender, bytes, p.size, 0, {});
        OA_CHECK(result == (p.accepted ? net::WireError::ok : net::WireError::buffer_too_small));
        OA_CHECK(channel.pending_bytes == p.pending);
        OA_CHECK(channel.queue_count == p.accepted);
        if (p.accepted) {
            const auto& packet = channel.queue[channel.queue_head];
            OA_CHECK(packet.sender_id == p.sender);
            OA_CHECK(packet.length == p.size);
            OA_CHECK(std::memcmp(channel.bytes + packet.offset, bytes, p.size) == 0);
        }
    }
}

} // namespace

int main() {
    test_directed_send();
    test_sight_walk();
    test_sight_cells();
    test_chat();
    test_send_pacing();
    test_queue_limit();
    return oa::test::check_exit_status();
}

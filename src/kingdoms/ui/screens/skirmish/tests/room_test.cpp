// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Single-player controls, seat changes, match rules and launch checks.
#include "pointer.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"

#include "oa/test/check.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"

#include <algorithm>
#include <bit>
#include <fstream>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using oa::kingdoms::ui::gui::panel::find_deep;
using namespace oa::kingdoms::ui::screens_skirmish;
using oa::formats::gui::Widget;

// Reference cases, generated: set mnhgmgtvnw, 5 cases. Do not edit by hand.
enum RoomClickBuffer : int8_t {
    room_click_room,
    room_click_event,
    room_click_holder,
    room_click_settings,
    room_click_screen,
    room_click_control,
    room_click_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomClickCase {
    const char* name{};
    RoomClickRef self{};
    RoomClickRef click{};
    RoomClickRef preferences{};
    uint32_t locked{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into room_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomClickCase room_click_cases[] = {
    {"Options",
     {room_click_room, 0},
     {room_click_event, 0},
     {room_click_holder, 0},
     0u,
     false,
     0,
     0,
     0,
     0,
     3},
    {"LoadSkirmish",
     {room_click_room, 0},
     {room_click_event, 0},
     {room_click_holder, 0},
     0u,
     false,
     0,
     0,
     0,
     3,
     2},
    {"Previous",
     {room_click_room, 0},
     {room_click_event, 0},
     {room_click_holder, 0},
     0u,
     false,
     0,
     0,
     5,
     5,
     8},
    {"Play",
     {room_click_room, 0},
     {room_click_event, 0},
     {room_click_holder, 0},
     0u,
     false,
     0,
     5,
     0,
     13,
     3},
    {"MapDescription",
     {room_click_room, 0},
     {room_click_event, 0},
     {room_click_holder, 0},
     0u,
     false,
     0,
     5,
     0,
     16,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomClickChange room_click_changes[] = {
    {room_click_room, 23, 0x01},
    {room_click_settings, 29, 0x01},
    {room_click_screen, 0, 0x10},
    {room_click_screen, 1, 0xd4},
    {room_click_screen, 2, 0x9e},
};

enum RoomClickCalled : uint8_t {
    room_click_calls_update_map,
    room_click_calls_allocate,
    room_click_calls_options,
    room_click_calls_load,
    room_click_calls_local_seat,
    room_click_calls_play,
    room_click_calls_side,
    room_click_calls_occupied,
    room_click_calls_reset,
    room_click_calls_panel,
    room_click_calls_main,
    room_click_calls_rows,
    room_click_calls_rules
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomClickCall {
    RoomClickCalled called{};
    uint8_t argument_count{};
    RoomClickRef arguments[4]{};
    RoomClickRef result{};
};

inline constexpr RoomClickCall room_click_calls[] = {
    {room_click_calls_update_map,
     3,
     {{room_click_room, 157}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_allocate, 1, {{-1, 193}}, {room_click_screen, 0}},
    {room_click_calls_options, 1, {{room_click_screen, 0}}, {-1, 0}},
    {room_click_calls_update_map,
     3,
     {{room_click_room, 157}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_load, 2, {{room_click_control, 0}, {-1, 1}}, {-1, 0}},
    {room_click_calls_update_map,
     3,
     {{room_click_room, 157}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_side, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {room_click_calls_occupied, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {room_click_calls_side, 2, {{-1, 0}, {-1, 1}}, {-1, 1}},
    {room_click_calls_reset, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {room_click_calls_allocate, 1, {{-1, 153}}, {room_click_screen, 0}},
    {room_click_calls_panel, 3, {{room_click_screen, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {room_click_calls_main, 1, {{room_click_screen, 0}}, {-1, 0}},
    {room_click_calls_update_map,
     3,
     {{room_click_room, 157}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_local_seat, 1, {{-1, 0}}, {-1, 0}},
    {room_click_calls_play, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {room_click_calls_update_map,
     3,
     {{room_click_room, 157}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_rows,
     4,
     {{room_click_room, 189}, {room_click_room, 0}, {-1, 0}, {room_click_event, 0}},
     {-1, 0}},
    {room_click_calls_rules,
     3,
     {{room_click_room, 190}, {room_click_room, 0}, {room_click_event, 0}},
     {-1, 0}},
};

// End of reference cases mnhgmgtvnw.
// Reference cases, generated: set ktkkrpnygv, 10 cases. Do not edit by hand.
enum RoomColourBuffer : int8_t {
    room_colour_room,
    room_colour_game,
    room_colour_local_seat,
    room_colour_computer_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomColourCase {
    const char* name{};
    RoomColourRef panel{};
    uint32_t slot{};
    uint8_t local_seat_colour{};
    uint8_t computer_seat_colour{};
    RoomColourRef owner{};
    uint32_t result{};
};

inline constexpr RoomColourCase room_colour_cases[] = {
    {"colour", {room_colour_room, 0}, 0u, 255u, 1u, {room_colour_game, 0}, 0u},
    {"colour", {room_colour_room, 0}, 0u, 0u, 1u, {room_colour_game, 0}, 2u},
    {"colour", {room_colour_room, 0}, 0u, 2u, 1u, {room_colour_game, 0}, 3u},
    {"colour", {room_colour_room, 0}, 0u, 3u, 1u, {room_colour_game, 0}, 4u},
    {"colour", {room_colour_room, 0}, 0u, 4u, 1u, {room_colour_game, 0}, 5u},
    {"colour", {room_colour_room, 0}, 0u, 5u, 1u, {room_colour_game, 0}, 6u},
    {"colour", {room_colour_room, 0}, 0u, 6u, 1u, {room_colour_game, 0}, 7u},
    {"colour", {room_colour_room, 0}, 0u, 7u, 1u, {room_colour_game, 0}, 8u},
    {"colour", {room_colour_room, 0}, 0u, 8u, 1u, {room_colour_game, 0}, 9u},
    {"colour", {room_colour_room, 0}, 0u, 9u, 1u, {room_colour_game, 0}, 0u},
};

// End of reference cases ktkkrpnygv.
// Reference cases, generated: set rqhvjjxgrm, 3 cases. Do not edit by hand.
enum RoomPlayBuffer : int8_t {
    room_play_room,
    room_play_game,
    room_play_local_seat,
    room_play_computer_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomPlayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomPlayCase {
    const char* name{};
    RoomPlayRef panel{};
    uint32_t slot{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    RoomPlayRef owner{};
    /// Index into room_play_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_play_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomPlayCase room_play_cases[] = {
    {"no_opponent", {room_play_room, 0}, 0u, 1u, 0u, {room_play_game, 0}, 0, 0, 0, 8},
    {"same_team", {room_play_room, 0}, 0u, 1u, 1u, {room_play_game, 0}, 0, 0, 8, 11},
    {"ready", {room_play_room, 0}, 0u, 1u, 1u, {room_play_game, 0}, 0, 2, 19, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomPlayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomPlayChange room_play_changes[] = {
    {room_play_local_seat, 153, 0x20},
    {room_play_computer_seat, 153, 0x20},
};

enum RoomPlayCalled : uint8_t {
    room_play_calls_local_seat,
    room_play_calls_campaign,
    room_play_calls_restricted,
    room_play_calls_mode,
    room_play_calls_count,
    room_play_calls_teams,
    room_play_calls_same,
    room_play_calls_allocate,
    room_play_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomPlayCall {
    RoomPlayCalled called{};
    uint8_t argument_count{};
    RoomPlayRef arguments[2]{};
    RoomPlayRef result{};
};

inline constexpr RoomPlayCall room_play_calls[] = {
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_campaign, 0, {}, {-1, 0}},
    {room_play_calls_restricted, 1, {{-1, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_count, 1, {{room_play_room, 0}}, {-1, 1}},
    {room_play_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_campaign, 0, {}, {-1, 0}},
    {room_play_calls_restricted, 1, {{-1, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_count, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_play_calls_same, 1, {{-2, 0}}, {-1, 1}},
    {room_play_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_play_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_campaign, 0, {}, {-1, 0}},
    {room_play_calls_restricted, 1, {{-1, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_local_seat, 1, {{room_play_room, 0}}, {-1, 0}},
    {room_play_calls_mode, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_count, 1, {{room_play_room, 0}}, {-1, 2}},
    {room_play_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_play_calls_same, 1, {{-2, 0}}, {-1, 0}},
    {room_play_calls_close, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases rqhvjjxgrm.
// Reference cases, generated: set hwnggnrszm, 10 cases. Do not edit by hand.
enum RoomPlayerBuffer : int8_t {
    room_player_room,
    room_player_names,
    room_player_event,
    room_player_control,
    room_player_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomPlayerCase {
    const char* name{};
    RoomPlayerRef owner{};
    RoomPlayerRef panel{};
    RoomPlayerRef strings{};
    RoomPlayerRef click{};
    uint32_t locked{};
    uint32_t network{};
    bool locked_written{};
    uint32_t locked_after{};
    bool network_written{};
    uint32_t network_after{};
    /// Index into room_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomPlayerCase room_player_cases[] = {
    {"PlayerName",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     0,
     5},
    {"PlayerName",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     5,
     3},
    {"PlayerName",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     8,
     3},
    {"PlayerTeam",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     11,
     2},
    {"PlayerTeam",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     13,
     2},
    {"PlayerTeam",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     15,
     2},
    {"PlayerTeam",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     17,
     2},
    {"PlayerTeam",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     19,
     2},
    {"PlayerColor",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     21,
     1},
    {"PlayerSide",
     {room_player_room, 0},
     {room_player_room, 0},
     {room_player_names, 0},
     {room_player_event, 0},
     0u,
     0u,
     false,
     0,
     false,
     0,
     22,
     1},
};

enum RoomPlayerCalled : uint8_t {
    room_player_calls_status,
    room_player_calls_mode,
    room_player_calls_controller,
    room_player_calls_side,
    room_player_calls_colour,
    room_player_calls_team,
    room_player_calls_change_team
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomPlayerCall {
    RoomPlayerCalled called{};
    uint8_t argument_count{};
    RoomPlayerRef arguments[3]{};
    RoomPlayerRef result{};
};

inline constexpr RoomPlayerCall room_player_calls[] = {
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_controller, 3, {{room_player_names, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 1}},
    {room_player_calls_mode, 1, {{room_player_names, 0}}, {-1, 2}},
    {room_player_calls_controller, 3, {{room_player_names, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 2}},
    {room_player_calls_status, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 2}},
    {room_player_calls_controller, 3, {{room_player_names, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {room_player_calls_team, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_change_team, 3, {{room_player_names, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {room_player_calls_team, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 1}},
    {room_player_calls_change_team, 3, {{room_player_names, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {room_player_calls_team, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 2}},
    {room_player_calls_change_team, 3, {{room_player_names, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {room_player_calls_team, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 3}},
    {room_player_calls_change_team, 3, {{room_player_names, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {room_player_calls_team, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 4}},
    {room_player_calls_change_team, 3, {{room_player_names, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_colour, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
    {room_player_calls_side, 2, {{room_player_names, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases hwnggnrszm.
// Reference cases, generated: set vttxyrstwq, 18 cases. Do not edit by hand.
enum RoomRuleBuffer : int8_t {
    room_rule_rules,
    room_rule_event,
    room_rule_room,
    room_rule_holder,
    room_rule_game,
    room_rule_settings,
    room_rule_control,
    room_rule_info,
    room_rule_cheats,
    room_rule_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomRuleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomRuleCase {
    const char* name{};
    RoomRuleRef self{};
    RoomRuleRef menu{};
    RoomRuleRef click{};
    int32_t settings_limit{};
    int32_t settings_monarch{};
    uint8_t settings_los{};
    uint8_t settings_random{};
    uint8_t settings_mapping{};
    int32_t control_state{};
    RoomRuleRef preferences{};
    uint32_t locked{};
    RoomRuleRef owner{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into room_rule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_rule_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomRuleCase room_rule_cases[] = {
    {"MonarchDeath",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     0,
     0,
     0,
     0},
    {"MonarchDeath",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     0,
     1,
     0,
     0},
    {"StartLocations",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     1,
     1,
     0,
     0},
    {"StartLocations",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     2,
     0,
     0,
     0},
    {"Mapping",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     2,
     0,
     0,
     0},
    {"Mapping",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     2,
     1,
     0,
     0},
    {"LineOfSight",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     3,
     1,
     0,
     0},
    {"LineOfSight",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     4,
     0,
     0,
     0},
    {"CheatCodes",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     4,
     0,
     0,
     2},
    {"CheatCodes",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     4,
     1,
     2,
     2},
    {"SlowGame",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     500,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     5,
     2,
     4,
     1},
    {"SlowGame",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     500,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     7,
     1,
     5,
     1},
    {"CrusadesBalance",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     3,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     8,
     0,
     6,
     1},
    {"CrusadesBalance",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     4,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     8,
     2,
     7,
     1},
    {"MaxUnits",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     0,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     10,
     1,
     8,
     2},
    {"MaxUnits",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     130,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     11,
     0,
     10,
     2},
    {"MaxUnits",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     480,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     11,
     2,
     12,
     2},
    {"MaxUnits",
     {room_rule_rules, 0},
     {room_rule_room, 0},
     {room_rule_event, 0},
     150,
     1,
     1u,
     1u,
     1u,
     780,
     {room_rule_holder, 0},
     0u,
     {room_rule_game, 0},
     false,
     0,
     13,
     2,
     14,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomRuleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomRuleChange room_rule_changes[] = {
    {room_rule_settings, 8, 0x00},
    {room_rule_settings, 20, 0x00},
    {room_rule_settings, 22, 0x00},
    {room_rule_settings, 21, 0x00},
    {room_rule_settings, 24, 0x01},
    {room_rule_settings, 12, 0xc8},
    {room_rule_settings, 13, 0x00},
    {room_rule_settings, 27, 0x01},
    {room_rule_settings, 28, 0x01},
    {room_rule_info, 155, 0x10},
    {room_rule_settings, 12, 0x14},
    {room_rule_settings, 12, 0xf4},
    {room_rule_settings, 13, 0x01},
    {room_rule_settings, 12, 0xf4},
    {room_rule_settings, 13, 0x01},
};

enum RoomRuleCalled : uint8_t {
    room_rule_calls_online,
    room_rule_calls_allowed,
    room_rule_calls_clear,
    room_rule_calls_refresh,
    room_rule_calls_slider
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomRuleCall {
    RoomRuleCalled called{};
    uint8_t argument_count{};
    RoomRuleRef arguments[3]{};
    RoomRuleRef result{};
};

inline constexpr RoomRuleCall room_rule_calls[] = {
    {room_rule_calls_allowed, 1, {{room_rule_settings, 0}}, {-1, 0}},
    {room_rule_calls_clear, 1, {{room_rule_cheats, 0}}, {-1, 0}},
    {room_rule_calls_allowed, 1, {{room_rule_settings, 0}}, {-1, 0}},
    {room_rule_calls_clear, 1, {{room_rule_cheats, 0}}, {-1, 0}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
    {room_rule_calls_online, 1, {{room_rule_game, 0}}, {-1, 0}},
    {room_rule_calls_online, 1, {{room_rule_game, 0}}, {-1, 0}},
    {room_rule_calls_slider, 1, {{room_rule_control, 0}}, {-1, 0}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
    {room_rule_calls_slider, 1, {{room_rule_control, 0}}, {-1, 130}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
    {room_rule_calls_slider, 1, {{room_rule_control, 0}}, {-1, 480}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
    {room_rule_calls_slider, 1, {{room_rule_control, 0}}, {-1, 780}},
    {room_rule_calls_refresh, 3, {{room_rule_rules, 0}, {room_rule_room, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases vttxyrstwq.
// Reference cases, generated: set gthgtgqrkv, 5 cases. Do not edit by hand.
enum RoomSideBuffer : int8_t { room_side_room, room_side_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomSideRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomSideCase {
    const char* name{};
    RoomSideRef panel{};
    uint32_t slot{};
    RoomSideRef owner{};
    /// Index into room_side_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomSideCase room_side_cases[] = {
    {"select", {room_side_room, 0}, 0u, {room_side_game, 0}, 0, 3},
    {"select", {room_side_room, 0}, 0u, {room_side_game, 0}, 3, 3},
    {"select", {room_side_room, 0}, 0u, {room_side_game, 0}, 6, 3},
    {"select", {room_side_room, 0}, 0u, {room_side_game, 0}, 9, 3},
    {"select", {room_side_room, 0}, 0u, {room_side_game, 0}, 12, 3},
};

enum RoomSideCalled : uint8_t {
    room_side_calls_side,
    room_side_calls_online,
    room_side_calls_set_side
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomSideCall {
    RoomSideCalled called{};
    uint8_t argument_count{};
    RoomSideRef arguments[3]{};
    RoomSideRef result{};
};

inline constexpr RoomSideCall room_side_calls[] = {
    {room_side_calls_side, 2, {{room_side_room, 0}, {-1, 0}}, {-1, 0}},
    {room_side_calls_online, 1, {{-1, 1}}, {-1, 0}},
    {room_side_calls_set_side, 3, {{room_side_room, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {room_side_calls_side, 2, {{room_side_room, 0}, {-1, 0}}, {-1, 1}},
    {room_side_calls_online, 1, {{-1, 1}}, {-1, 0}},
    {room_side_calls_set_side, 3, {{room_side_room, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {room_side_calls_side, 2, {{room_side_room, 0}, {-1, 0}}, {-1, 2}},
    {room_side_calls_online, 1, {{-1, 1}}, {-1, 0}},
    {room_side_calls_set_side, 3, {{room_side_room, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {room_side_calls_side, 2, {{room_side_room, 0}, {-1, 0}}, {-1, 3}},
    {room_side_calls_online, 1, {{-1, 1}}, {-1, 0}},
    {room_side_calls_set_side, 3, {{room_side_room, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {room_side_calls_side, 2, {{room_side_room, 0}, {-1, 0}}, {-1, 7}},
    {room_side_calls_online, 1, {{-1, 1}}, {-1, 0}},
    {room_side_calls_set_side, 3, {{room_side_room, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gthgtgqrkv.

// Reference cases, generated: set vrzjrgzrzj, 6 cases. Do not edit by hand.
enum RoomCapacityBuffer : int8_t {
    room_capacity_room,
    room_capacity_game,
    room_capacity_local_seat,
    room_capacity_computer_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomCapacityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomCapacityCase {
    const char* name{};
    RoomCapacityRef panel{};
    uint32_t slot{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    RoomCapacityRef owner{};
    /// Index into room_capacity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_capacity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomCapacityCase room_capacity_cases[] = {
    {"too_many",
     {room_capacity_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     164u,
     165u,
     {room_capacity_game, 0},
     0,
     0,
     0,
     10},
    {"not_human",
     {room_capacity_room, 0},
     0u,
     2u,
     2u,
     1u,
     1u,
     164u,
     165u,
     {room_capacity_game, 0},
     0,
     0,
     10,
     9},
    {"absent",
     {room_capacity_room, 0},
     0u,
     1u,
     2u,
     0u,
     1u,
     164u,
     165u,
     {room_capacity_game, 0},
     0,
     0,
     19,
     9},
    {"observer",
     {room_capacity_room, 0},
     0u,
     1u,
     3u,
     1u,
     1u,
     132u,
     133u,
     {room_capacity_game, 0},
     0,
     1,
     28,
     12},
    {"eligible",
     {room_capacity_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     132u,
     133u,
     {room_capacity_game, 0},
     1,
     2,
     40,
     12},
    {"empty",
     {room_capacity_room, 0},
     0u,
     1u,
     4u,
     1u,
     1u,
     132u,
     133u,
     {room_capacity_game, 0},
     3,
     0,
     52,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomCapacityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomCapacityChange room_capacity_changes[] = {
    {room_capacity_local_seat, 153, 0xa4},
    {room_capacity_local_seat, 153, 0xa4},
    {room_capacity_computer_seat, 153, 0xa5},
};

enum RoomCapacityCalled : uint8_t {
    room_capacity_calls_local_seat,
    room_capacity_calls_campaign,
    room_capacity_calls_restricted,
    room_capacity_calls_mode,
    room_capacity_calls_count,
    room_capacity_calls_teams,
    room_capacity_calls_same,
    room_capacity_calls_allocate,
    room_capacity_calls_close,
    room_capacity_calls_capacity,
    room_capacity_calls_lookup,
    room_capacity_calls_format,
    room_capacity_calls_reset
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomCapacityCall {
    RoomCapacityCalled called{};
    uint8_t argument_count{};
    RoomCapacityRef arguments[3]{};
    RoomCapacityRef result{};
};

inline constexpr RoomCapacityCall room_capacity_calls[] = {
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 1}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 1}},
    {room_capacity_calls_lookup, 1, {{-3, 0}}, {-1, 0}},
    {room_capacity_calls_format, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {room_capacity_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_capacity_calls_reset, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_capacity_calls_reset, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 1}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_capacity_calls_reset, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_capacity_calls_same, 1, {{-2, 0}}, {-1, 0}},
    {room_capacity_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_capacity_calls_same, 1, {{-2, 0}}, {-1, 0}},
    {room_capacity_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_campaign, 0, {}, {-1, 0}},
    {room_capacity_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 1}},
    {room_capacity_calls_capacity, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_local_seat, 1, {{room_capacity_room, 0}}, {-1, 0}},
    {room_capacity_calls_mode, 1, {{room_capacity_room, 0}}, {-1, 2}},
    {room_capacity_calls_count, 1, {{room_capacity_room, 0}}, {-1, 1}},
    {room_capacity_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};
// End of reference cases vrzjrgzrzj.

// Reference cases, generated: set xvrymvshjn, 9 cases. Do not edit by hand.
enum RoomCensusBuffer : int8_t {
    room_census_room,
    room_census_game,
    room_census_local_seat,
    room_census_computer_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomCensusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomCensusCase {
    const char* name{};
    RoomCensusRef panel{};
    uint32_t slot{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint8_t game_index{};
    uint8_t game_human_index{};
    uint16_t game_count{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    uint8_t computer_seat_hi{};
    RoomCensusRef owner{};
    /// Index into room_census_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_census_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomCensusCase room_census_cases[] = {
    {"too_many",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     65535u,
     164u,
     165u,
     0u,
     {room_census_game, 0},
     0,
     4,
     0,
     9},
    {"not_human",
     {room_census_room, 0},
     0u,
     2u,
     2u,
     1u,
     1u,
     1u,
     0u,
     65535u,
     164u,
     165u,
     0u,
     {room_census_game, 0},
     4,
     4,
     9,
     8},
    {"absent",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     0u,
     1u,
     1u,
     0u,
     65535u,
     164u,
     165u,
     0u,
     {room_census_game, 0},
     8,
     3,
     17,
     8},
    {"watching",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     65535u,
     132u,
     133u,
     1u,
     {room_census_game, 0},
     11,
     2,
     25,
     8},
    {"unassigned",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     10u,
     0u,
     65535u,
     132u,
     133u,
     0u,
     {room_census_game, 0},
     13,
     2,
     33,
     8},
    {"no_start_positions",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     65535u,
     164u,
     165u,
     0u,
     {room_census_game, 0},
     15,
     4,
     41,
     9},
    {"local_and_computer",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {room_census_game, 0},
     19,
     3,
     50,
     10},
    {"watching_computer",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u,
     1u,
     {room_census_game, 0},
     22,
     1,
     60,
     8},
    {"watching_with_one_start",
     {room_census_room, 0},
     0u,
     1u,
     2u,
     1u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0u,
     1u,
     {room_census_game, 0},
     23,
     1,
     68,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomCensusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomCensusChange room_census_changes[] = {
    {room_census_game, 12392, 0x02},        {room_census_game, 12393, 0x00},
    {room_census_local_seat, 153, 0x84},    {room_census_computer_seat, 153, 0x85},
    {room_census_game, 12392, 0x02},        {room_census_game, 12393, 0x00},
    {room_census_local_seat, 153, 0x84},    {room_census_computer_seat, 153, 0x85},
    {room_census_game, 12392, 0x01},        {room_census_game, 12393, 0x00},
    {room_census_computer_seat, 153, 0x85}, {room_census_game, 12392, 0x02},
    {room_census_game, 12393, 0x00},        {room_census_game, 12392, 0x01},
    {room_census_game, 12393, 0x00},        {room_census_game, 12392, 0x02},
    {room_census_game, 12393, 0x00},        {room_census_local_seat, 153, 0x84},
    {room_census_computer_seat, 153, 0x85}, {room_census_game, 12392, 0x02},
    {room_census_local_seat, 153, 0x20},    {room_census_computer_seat, 153, 0x20},
    {room_census_game, 12392, 0x02},        {room_census_game, 12392, 0x02},
};

enum RoomCensusCalled : uint8_t {
    room_census_calls_local_seat,
    room_census_calls_campaign,
    room_census_calls_restricted,
    room_census_calls_mode,
    room_census_calls_teams,
    room_census_calls_same,
    room_census_calls_allocate,
    room_census_calls_close,
    room_census_calls_capacity,
    room_census_calls_lookup,
    room_census_calls_format
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomCensusCall {
    RoomCensusCalled called{};
    uint8_t argument_count{};
    RoomCensusRef arguments[3]{};
    RoomCensusRef result{};
};

inline constexpr RoomCensusCall room_census_calls[] = {
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 1}},
    {room_census_calls_lookup, 1, {{-3, 0}}, {-1, 0}},
    {room_census_calls_format, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_lookup, 1, {{-3, 0}}, {-1, 0}},
    {room_census_calls_format, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 4}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_census_calls_same, 1, {{-2, 0}}, {-1, 0}},
    {room_census_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 4}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_campaign, 0, {}, {-1, 0}},
    {room_census_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {room_census_calls_capacity, 1, {{room_census_room, 0}}, {-1, 1}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_local_seat, 1, {{room_census_room, 0}}, {-1, 0}},
    {room_census_calls_mode, 1, {{room_census_room, 0}}, {-1, 2}},
    {room_census_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
};
// End of reference cases xvrymvshjn.

// Reference cases, generated: set qvzhmgsjxt, 3 cases. Do not edit by hand.
enum RoomResetBuffer : int8_t {
    room_reset_room,
    room_reset_game,
    room_reset_local_seat,
    room_reset_computer_seat,
    room_reset_added
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomResetCase {
    const char* name{};
    RoomResetRef panel{};
    uint32_t slot{};
    uint32_t controller{};
    uint8_t game_human_status{};
    uint8_t game_computer_status{};
    uint32_t game_human_taken{};
    uint32_t game_computer_taken{};
    uint32_t game_third_taken{};
    uint8_t game_third_status{};
    uint8_t local_seat_flags{};
    uint8_t computer_seat_flags{};
    RoomResetRef owner{};
    uint32_t result{};
    /// Index into room_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomResetCase room_reset_cases[] = {
    {"add",
     {room_reset_room, 0},
     2u,
     1u,
     1u,
     2u,
     1u,
     1u,
     0u,
     0u,
     164u,
     165u,
     {room_reset_game, 0},
     1u,
     0,
     2,
     0,
     5},
    {"remove",
     {room_reset_room, 0},
     2u,
     4u,
     1u,
     2u,
     1u,
     1u,
     1u,
     2u,
     164u,
     165u,
     {room_reset_game, 0},
     1u,
     2,
     2,
     5,
     3},
    {"human",
     {room_reset_room, 0},
     0u,
     2u,
     1u,
     2u,
     1u,
     1u,
     0u,
     0u,
     164u,
     165u,
     {room_reset_game, 0},
     1u,
     4,
     2,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomResetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomResetChange room_reset_changes[] = {
    {room_reset_local_seat, 153, 0x84},
    {room_reset_computer_seat, 153, 0x85},
    {room_reset_local_seat, 153, 0x84},
    {room_reset_computer_seat, 153, 0x85},
    {room_reset_local_seat, 153, 0x84},
    {room_reset_computer_seat, 153, 0x85},
};

enum RoomResetCalled : uint8_t {
    room_reset_calls_mode,
    room_reset_calls_remove,
    room_reset_calls_name,
    room_reset_calls_add,
    room_reset_calls_colour
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomResetCall {
    RoomResetCalled called{};
    uint8_t argument_count{};
    RoomResetRef arguments[4]{};
    RoomResetRef result{};
};

inline constexpr RoomResetCall room_reset_calls[] = {
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
    {room_reset_calls_name, 1, {{room_reset_room, 0}}, {-1, 0}},
    {room_reset_calls_add, 4, {{-1, 2}, {-1, 2}, {-1, 4294967295}, {-1, 0}}, {-1, 0}},
    {room_reset_calls_colour, 2, {{room_reset_room, 0}, {-1, 2}}, {-1, 0}},
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
    {room_reset_calls_remove, 2, {{room_reset_room, 0}, {-1, 2}}, {-1, 0}},
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
    {room_reset_calls_mode, 1, {{room_reset_room, 0}}, {-1, 2}},
};
// End of reference cases qvzhmgsjxt.

// Reference cases, generated: set zzzhpykgwy, 2 cases. Do not edit by hand.
enum RoomShuffleBuffer : int8_t { room_shuffle_table, room_shuffle_slots, room_shuffle_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomShuffleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomShuffleCase {
    const char* name{};
    RoomShuffleRef owner{};
    uint32_t stream_seed{};
    /// Index into room_shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomShuffleCase room_shuffle_cases[] = {
    {"first", {room_shuffle_table, 0}, 1u, 0, 4, 0, 53},
    {"reopen", {room_shuffle_table, 0}, 2652862833u, 4, 4, 53, 53},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomShuffleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomShuffleChange room_shuffle_changes[] = {
    {room_shuffle_stream, 20, 0x71},
    {room_shuffle_stream, 21, 0x79},
    {room_shuffle_stream, 22, 0x1f},
    {room_shuffle_stream, 23, 0x9e},
    {room_shuffle_stream, 20, 0xe1},
    {room_shuffle_stream, 21, 0x36},
    {room_shuffle_stream, 22, 0x22},
    {room_shuffle_stream, 23, 0x54},
};

enum RoomShuffleCalled : uint8_t {
    room_shuffle_calls_variant,
    room_shuffle_calls_open,
    room_shuffle_calls_section,
    room_shuffle_calls_value,
    room_shuffle_calls_rand_state,
    room_shuffle_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomShuffleCall {
    RoomShuffleCalled called{};
    uint8_t argument_count{};
    RoomShuffleRef arguments[3]{};
    RoomShuffleRef result{};
};

inline constexpr RoomShuffleCall room_shuffle_calls[] = {
    {room_shuffle_calls_variant, 0, {}, {-1, 0}},
    {room_shuffle_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {room_shuffle_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {room_shuffle_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {room_shuffle_calls_variant, 0, {}, {-1, 0}},
    {room_shuffle_calls_open, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {room_shuffle_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {room_shuffle_calls_value, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_rand_state, 0, {}, {room_shuffle_stream, 0}},
    {room_shuffle_calls_release, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases zzzhpykgwy.

Widget& named(Widget& root, std::string_view name) {
    auto* widget = find_deep(root, name);
    OA_CHECK(widget);
    if (!widget)
        std::abort();
    return *widget;
}

void open_room(Room& room, Widget& root, const oa::AssetStore& store, Battle& battle) {
    const bool loaded = room.open(store, root, battle);
    OA_CHECK(loaded);
    if (!loaded)
        std::abort();
}

Action press(Room& room, Widget& root, std::string_view label) {
    return room.click(named(root, label), 0, 0);
}

// Press the installed controls through the desktop. Keep the file's nested
// controls for their rectangles and for coverage; the desktop alone picks
// which visible child gets the event.
struct Walk {
    Widget layout{};
    std::vector<const Widget*> visited{};
    oa::kingdoms::platform::Options options{};
    Setup setup;
    Battle& battle;

    Walk(const oa::AssetStore& store, Battle& match, PlayerProfiles& profiles)
        : setup(store, match, profiles, options), battle(match) {
        if (!load_screen(store, "battlemenusingle", layout) || !setup.open(Page::room)) {
            OA_CHECK(false);
            std::abort();
        }
    }

    const Widget& visible(std::string_view name, int32_t row = -1) const {
        for (const auto& child : setup.panel().children)
            if (child.name.text == name && (row < 0 || row == child.y))
                return child;
        std::fprintf(stderr, "Missing room control %s at row %d\n", std::string(name).c_str(), row);
        std::abort();
    }

    void
    hit(const Widget& item,
        int32_t x,
        int32_t y,
        std::string_view receiver,
        Outcome expected = Outcome::stay) {
        if (std::find(visited.begin(), visited.end(), &item) == visited.end())
            visited.push_back(&item);
        OA_CHECK(press_at(setup, receiver, x, y) == expected);
    }

    void click(const Widget& item, Outcome expected = Outcome::stay) {
        hit(item, item.x + item.width / 2, item.y + item.height / 2, item.name.text, expected);
    }

    // Static text and group margins have no action. Disabled controls must
    // not activate a different control through their overlapping rectangles.
    void passive(const Widget& item) {
        const auto rules = battle.rules;
        const auto seats = battle.info;
        const auto map = setup.selection();
        hit(item, item.x + 1, item.y + 1, "");
        OA_CHECK(setup.page() == Page::room);
        OA_CHECK(setup.selection() == map);
        OA_CHECK(std::memcmp(&battle.rules, &rules, sizeof rules) == 0);
        OA_CHECK(std::memcmp(battle.info.data(), seats.data(), sizeof seats) == 0);
    }
};

void walk_map(Walk& path) {
    auto& list = named(path.layout, "MapList");
    auto& rail = named(list, "slider");
    auto& frame = named(list, "MapNameEntryTemplate");
    auto& text = named(frame, "MapNameTemplate");
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    namespace app = oa::kingdoms::app;
    const auto move = [&](int32_t key) {
        app::MenuInput menu(path.setup.panel(), nullptr, nullptr, nullptr, false, true);
        const app::MenuEvent event{app::MenuEvent::Kind::key, 0, 0, key};
        return path.setup.navigate_maps([&](oa::kingdoms::KingdomsListBox& list) {
            return menu.navigate_list(list, event, false);
        });
    };
    OA_CHECK(!move(app::menu_keys::up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    for (const auto* name :
         {"Alkhest Quadrille",
          "Angvir's Maze",
          "Athri Cay",
          "Berms Of Glyn",
          "Black Heart Jungle"}) {
        OA_CHECK(move(app::menu_keys::down));
        OA_CHECK(path.setup.selection() == name);
    }
    OA_CHECK(path.visible("MapList").first_row == 1);
    for (int i = 0; i < 5; ++i)
        OA_CHECK(move(app::menu_keys::up));
    OA_CHECK(path.visible("MapList").first_row == 0);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    // Page Down chooses the map one page on and shows it first; Page Up goes the same way back.
    OA_CHECK(move(app::menu_keys::page_down));
    OA_CHECK(path.setup.selection() == "Black Heart Jungle");
    OA_CHECK(path.visible("MapList").first_row == 5);
    OA_CHECK(move(app::menu_keys::page_up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.visible("MapList").first_row == 0);
    OA_CHECK(move(app::menu_keys::end));
    OA_CHECK(path.visible("MapList").last_row == path.visible("MapList").selection);
    OA_CHECK(path.setup.selection() != "Abnar's Terrace");
    OA_CHECK(move(app::menu_keys::home));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    // The list names itself under the pointer.
    OA_CHECK(path.visible("MapList").help.text.text == "Select map");
    for (const auto* row : {&frame, &text}) {
        path.hit(list, 230, 303, "MapList");
        OA_CHECK(path.setup.selection() == "Alkhest Quadrille");
        path.hit(*row, row->x + 1, row->y + 1, "MapList");
        OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    }
    path.click(named(rail, "decbutton"));
    OA_CHECK(path.visible("MapList").first_row == 1);
    path.click(named(rail, "incbutton"));
    OA_CHECK(path.visible("MapList").first_row == 0);
    const auto& thumb = path.visible("sbutton");
    OA_CHECK(thumb.x == named(rail, "sbutton").x);
    path.hit(named(rail, "sbutton"), thumb.x + 4, thumb.y + 4, "sbutton");
    OA_CHECK(path.visible("MapList").first_row == 0);
    path.hit(rail, 570, 356, "slider");
    OA_CHECK(path.visible("MapList").first_row == 1);
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.battle.rules.unit_modulus == 150);
    // The keys go on choosing maps after a press on the list or on any part of its bar, and the
    // list shows the chosen map again. At the first map Up moves nothing, not even the list.
    OA_CHECK(!move(app::menu_keys::up));
    OA_CHECK(path.setup.key(oa::kingdoms::ui::gui::toolkit_rules::keys().up) == Outcome::stay);
    OA_CHECK(path.visible("MapList").first_row == 1);
    OA_CHECK(move(app::menu_keys::down));
    OA_CHECK(path.setup.selection() == "Alkhest Quadrille");
    OA_CHECK(path.visible("MapList").first_row == 1);
    path.click(named(rail, "decbutton"));
    OA_CHECK(path.visible("MapList").first_row == 2);
    OA_CHECK(move(app::menu_keys::up));
    OA_CHECK(path.setup.selection() == "Abnar's Terrace");
    OA_CHECK(path.visible("MapList").first_row == 0);
    path.hit(rail, 570, 356, "slider");
    path.hit(list, 230, 303, "MapList");
    const std::string pressed(path.setup.selection());
    OA_CHECK(move(app::menu_keys::up) && path.setup.selection() != pressed);
    OA_CHECK(move(app::menu_keys::home));
    path.hit(rail, 570, 356, "slider");
    OA_CHECK(path.visible("MapList").first_row == 1);
    const auto& moved = path.visible("sbutton");
    OA_CHECK(press_at(path.setup, "sbutton", moved.x + 4, moved.y + 4, 380) == Outcome::stay);
    const auto& bottom = path.visible("MapList");
    OA_CHECK(bottom.first_row == bottom.item_count - 5);
    OA_CHECK(path.battle.rules.unit_modulus == 150);
}

void walk_players(Walk& path) {
    auto& battle = path.battle;
    for (int row = 0; row < 8; ++row) {
        auto& box = named(path.layout, std::to_string(row));
        auto& name = named(box, "PlayerName");
        auto& colour = named(box, "PlayerColor");
        auto& team = named(box, "PlayerTeam");
        auto& side = named(box, "PlayerSide");
        path.passive(box);
        auto& seat = battle.game.players[row];
        auto& info = battle.info[static_cast<size_t>(row)];
        if (row == 0) {
            path.click(name);
            OA_CHECK(seat.status == 1 && seat.occupied == 1);
        } else if (row > 1) {
            path.passive(colour);
            path.passive(team);
            path.passive(side);
            path.click(name);
            OA_CHECK(seat.status == 2 && seat.occupied == 1);
        }
        OA_CHECK(path.visible("PlayerName", name.y).texts.at(1).text.text == seat.name);
        OA_CHECK(seat.name[0]);
        const auto old_colour = info.colour;
        path.click(colour);
        OA_CHECK(info.colour != old_colour);
        const auto& caption = path.visible("PlayerName", name.y);
        for (const auto& face : caption.texts) {
            OA_CHECK(face.text.text == seat.name);
            OA_CHECK(face.text.length == static_cast<int32_t>(std::strlen(seat.name)));
        }
        const auto& swatch = path.visible("PlayerColor", colour.y);
        OA_CHECK(swatch.frames.at(static_cast<size_t>(swatch.state)).frame == info.colour + 2);
        path.click(team);
        OA_CHECK(path.visible("PlayerTeam", team.y).state == 2);
        path.click(side);
        OA_CHECK(info.side == (row == 1 ? 2 : 1));
        OA_CHECK(
            path.visible("PlayerSide", side.y).texts.at(2).text.text ==
            (row == 1 ? "Veruna" : "Taros")
        );
        if (row) {
            path.click(name);
            OA_CHECK(seat.occupied == 0 && info.colour == 255);
            path.passive(colour);
        }
    }
    path.click(named(named(path.layout, "1"), "PlayerName"));
    OA_CHECK(battle.game.players[1].occupied == 1);
}

void walk_rules(Walk& path) {
    auto& rules = path.battle.rules;
    for (auto& group : path.layout.children) {
        if (auto* text = find_deep(group, "Static0")) {
            path.passive(group);
            path.passive(*text);
        }
    }
    path.passive(named(path.layout, "NumberOfUnits"));
    path.passive(named(path.layout, "SlowGame"));
    OA_CHECK(!rules.option_high);
    auto toggle = [&](const char* name, int32_t state) {
        path.click(named(path.layout, name));
        OA_CHECK(path.visible(name).state == state);
    };
    toggle("LineOfSight", 3);
    OA_CHECK(rules.los_on == 0);
    toggle("StartLocations", 3);
    OA_CHECK(rules.random_start_locations == 0);
    toggle("CheatCodes", 4);
    OA_CHECK(rules.allow_cheating == 1);
    toggle("MonarchDeath", 4);
    OA_CHECK(rules.monarch_death == 0);
    toggle("Mapping", 4);
    OA_CHECK(rules.mapping_on == 0);
    toggle("CrusadesBalance", 4);
    OA_CHECK(rules.crusades_balance == 1);
    auto& units = named(path.layout, "MaxUnits");
    path.hit(units, 500, 224, "MaxUnits");
    OA_CHECK(path.visible("MaxUnits").value == 131);
    OA_CHECK(path.visible("NumberOfUnits").texts.at(1).text.text == "151");
    path.hit(named(units, "sbutton"), 465, 224, "sbutton");
    OA_CHECK(rules.unit_modulus == 151);
    path.click(named(units, "incbutton"));
    OA_CHECK(rules.unit_modulus == 152);
    path.click(named(units, "decbutton"));
    OA_CHECK(rules.unit_modulus == 151);
}

// The installed file contains 49 numbered names. The next visit must
// continue the same stream even when the menu object has been destroyed.
void check_shuffle(const Battle& battle, const RoomShuffleCase& c) {
    uint32_t expected = c.stream_seed;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = room_shuffle_changes[i];
        const uint32_t shift = 8 * (change.offset - 20);
        expected = (expected & ~(0xffu << shift)) | (uint32_t{change.value} << shift);
    }
    OA_CHECK(battle.seed == expected);
}

// Each name after the first accounts for one draw. The next computer after
// the full list takes the same name as the initial opponent.
void name_cycle(const oa::AssetStore& store) {
    const auto& c = room_shuffle_cases[0];
    const auto draws = std::count_if(
        room_shuffle_calls + c.first_call,
        room_shuffle_calls + c.first_call + c.call_count,
        [](const RoomShuffleCall& call) { return call.called == room_shuffle_calls_rand_state; }
    );
    auto battle = std::make_unique<Battle>();
    Room room;
    Widget root;
    open_room(room, root, store, *battle);
    auto& opponent = named(root, "1");
    const std::string initial = battle->game.players[1].name;
    OA_CHECK(initial.starts_with("AI "));
    for (int i = 0; i <= draws; ++i) {
        OA_CHECK(press(room, opponent, "PlayerName") == Action::changed);
        OA_CHECK(press(room, opponent, "PlayerName") == Action::changed);
        const std::string_view name = battle->game.players[1].name;
        OA_CHECK(name.starts_with("AI "));
        OA_CHECK(named(opponent, "PlayerName").texts.at(1).text.text == name);
    }
    OA_CHECK(initial == battle->game.players[1].name);
}

// A name list that cannot be read leaves the computers without names and draws nothing.
void damaged_names(const std::filesystem::path& folder) {
    const auto archive = folder / "names.hpi";
    oa::test::write_damaged_archive(
        archive, "GameData/AINames.tdf", "[AI_NAMES]{Name0=Ada;Name1=Bea;Name2=Cyd;}"
    );
    oa::AssetStore store(folder);
    store.mount(archive);
    constexpr uint32_t start = 7;
    uint32_t seed = start;
    ComputerNames names;
    names.load(store, seed);
    OA_CHECK(names.next() == nullptr);
    OA_CHECK(seed == start);
}

void walk(const oa::AssetStore& store) {
    auto battle = std::make_unique<Battle>();
    PlayerProfiles profiles;
    OA_CHECK(battle->seed == room_shuffle_cases[0].stream_seed);
    Walk path(store, *battle, profiles);
    check_shuffle(*battle, room_shuffle_cases[0]);
    for (auto& label : path.layout.children)
        if (label.name.text == "Name" || label.name.text == "Team")
            path.passive(label);
    for (const auto* name : {"Side", "Color", "MapDescription", "HelpText", "SelectedMapView"})
        path.passive(named(path.layout, name));
    walk_map(path);
    for (const auto* group : {"2", "3", "4"})
        path.click(named(named(path.layout, group), "PlayerName"));
    path.click(named(path.layout, "Play"), Outcome::refused);
    OA_CHECK(path.setup.refusal() == "This map can only accommodate 4 players.");
    // The sentence belongs in a box. The help line stays free for the buttons' help.
    OA_CHECK(path.visible("HelpText").texts.at(1).text.text.empty());
    for (const auto* group : {"2", "3", "4"})
        path.click(named(named(path.layout, group), "PlayerName"));
    walk_players(path);
    walk_rules(path);
    path.click(named(path.layout, "Options"));
    OA_CHECK(path.setup.page() == Page::options);
    OA_CHECK(path.setup.key(27) == Outcome::stay);
    OA_CHECK(path.setup.page() == Page::room);
    path.click(named(path.layout, "LoadSkirmish"), Outcome::load);
    OA_CHECK(path.setup.page() == Page::room);
    path.click(named(path.layout, "Play"), Outcome::play);
    OA_CHECK(battle->map == "Abnar's Terrace");
    OA_CHECK(battle->capacity == 4);
    OA_CHECK(battle->game.players[0].status == 1);
    OA_CHECK(battle->game.players[1].status == 2);
    OA_CHECK(battle->rules.unit_modulus == 151 && !battle->rules.los_on);
    OA_CHECK(battle->rules.crusades_balance == 1 && battle->rules.allow_cheating == 1);

    path.click(named(path.layout, "Previous"), Outcome::back);
    OA_CHECK(path.visited.size() == 88);
    OA_CHECK(battle->rules.favorite_units == 151);
    OA_CHECK(battle->rules.multi_timeout_secs == 60);
    OA_CHECK(battle->rules.can_drop_player == 1);
    OA_CHECK(battle->rules.disable_map_script == 1);
    OA_CHECK(battle->rules.option_low == 1);
    OA_CHECK(battle->seed == room_shuffle_cases[1].stream_seed);
    Setup reopened(store, *battle, profiles, path.options);
    OA_CHECK(reopened.open(Page::room));
    check_shuffle(*battle, room_shuffle_cases[1]);
    OA_CHECK(battle->info[0].side == 1 && battle->info[1].side == 2);
    OA_CHECK(battle->rules.unit_modulus == 151);
    OA_CHECK(!battle->rules.los_on);
}

void navigation(const oa::AssetStore& store) {
    walk(store);
    for (const auto& c : room_click_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        const auto action = press(room, root, c.name);
        switch (room_click_calls[c.first_call + c.call_count - 1].called) {
        case room_click_calls_options:
            OA_CHECK(action == Action::options);
            break;
        case room_click_calls_load:
            OA_CHECK(action == Action::load);
            break;
        case room_click_calls_main:
            OA_CHECK(action == Action::previous);
            OA_CHECK(press(room, root, "Options") == Action::none);
            for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
                const auto& change = room_click_changes[i];
                if (change.buffer == room_click_settings)
                    OA_CHECK(battle->rules.enemy_side == change.value);
            }
            break;
        case room_click_calls_play:
            OA_CHECK(action == Action::play);
            break;
        case room_click_calls_rules:
            OA_CHECK(action == Action::none);
            break;
        default:
            OA_CHECK(false);
        }
    }
}

// Reference cases, generated: set tptpwtwjsq, 2 cases. Do not edit by hand.
enum PlayTeamsBuffer : int8_t {
    play_teams_room,
    play_teams_game,
    play_teams_p0,
    play_teams_p1,
    play_teams_p2,
    play_teams_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayTeamsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayTeamsCase {
    const char* name{};
    PlayTeamsRef panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    PlayTeamsRef owner{};
    /// Index into play_teams_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into play_teams_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayTeamsCase play_teams_cases[] = {
    {"watcher", {play_teams_room, 0}, 0u, 2u, 2u, 4u, {play_teams_game, 0}, 0, 4, 0, 9},
    {"together", {play_teams_room, 0}, 0u, 2u, 2u, 0u, {play_teams_game, 0}, 4, 1, 9, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayTeamsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlayTeamsChange play_teams_changes[] = {
    {play_teams_game, 12392, 0x03},
    {play_teams_p0, 153, 0x20},
    {play_teams_p1, 153, 0x20},
    {play_teams_p2, 153, 0x20},
    {play_teams_game, 12392, 0x03},
};

enum PlayTeamsCalled : uint8_t {
    play_teams_calls_local_seat,
    play_teams_calls_campaign,
    play_teams_calls_restricted,
    play_teams_calls_mode,
    play_teams_calls_teams,
    play_teams_calls_allocate,
    play_teams_calls_close,
    play_teams_calls_capacity,
    play_teams_calls_lookup,
    play_teams_calls_format
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayTeamsCall {
    PlayTeamsCalled called{};
    uint8_t argument_count{};
    PlayTeamsRef arguments[2]{};
    PlayTeamsRef result{};
};

inline constexpr PlayTeamsCall play_teams_calls[] = {
    {play_teams_calls_local_seat, 1, {{play_teams_room, 0}}, {-1, 0}},
    {play_teams_calls_campaign, 0, {}, {-1, 0}},
    {play_teams_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {play_teams_calls_capacity, 1, {{play_teams_room, 0}}, {-1, 4}},
    {play_teams_calls_mode, 1, {{play_teams_room, 0}}, {-1, 2}},
    {play_teams_calls_local_seat, 1, {{play_teams_room, 0}}, {-1, 0}},
    {play_teams_calls_mode, 1, {{play_teams_room, 0}}, {-1, 2}},
    {play_teams_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {play_teams_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {play_teams_calls_local_seat, 1, {{play_teams_room, 0}}, {-1, 0}},
    {play_teams_calls_campaign, 0, {}, {-1, 0}},
    {play_teams_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {play_teams_calls_capacity, 1, {{play_teams_room, 0}}, {-1, 4}},
    {play_teams_calls_mode, 1, {{play_teams_room, 0}}, {-1, 2}},
    {play_teams_calls_local_seat, 1, {{play_teams_room, 0}}, {-1, 0}},
    {play_teams_calls_mode, 1, {{play_teams_room, 0}}, {-1, 2}},
    {play_teams_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {play_teams_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {play_teams_calls_close, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases tptpwtwjsq.

// Reference cases, generated: set nywxxzmxhx, 3 cases. Do not edit by hand.
enum SideChoiceBuffer : int8_t {
    side_choice_room,
    side_choice_game,
    side_choice_p0,
    side_choice_p1,
    side_choice_p2,
    side_choice_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SideChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SideChoiceCase {
    const char* name{};
    SideChoiceRef panel{};
    uint32_t slot{};
    uint32_t value{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    SideChoiceRef owner{};
    uint8_t checked{};
    uint8_t available{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    /// Index into side_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into side_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SideChoiceCase side_choice_cases[] = {
    {"both",
     {side_choice_room, 0},
     1u,
     7u,
     2u,
     2u,
     4u,
     {side_choice_game, 0},
     0u,
     0u,
     true,
     1u,
     true,
     1u,
     0,
     1,
     0,
     9},
    {"missing",
     {side_choice_room, 0},
     1u,
     7u,
     2u,
     2u,
     4u,
     {side_choice_game, 0},
     0u,
     0u,
     true,
     1u,
     false,
     0,
     1,
     1,
     9,
     8},
    {"hidden",
     {side_choice_room, 0},
     1u,
     7u,
     2u,
     2u,
     4u,
     {side_choice_game, 0},
     0u,
     0u,
     true,
     1u,
     false,
     0,
     2,
     1,
     17,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SideChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SideChoiceChange side_choice_changes[] = {
    {side_choice_p1, 133, 0x07},
    {side_choice_p1, 133, 0x00},
    {side_choice_p1, 133, 0x00},
};

enum SideChoiceCalled : uint8_t {
    side_choice_calls_mode,
    side_choice_calls_suppress,
    side_choice_calls_path,
    side_choice_calls_open,
    side_choice_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SideChoiceCall {
    SideChoiceCalled called{};
    uint8_t argument_count{};
    SideChoiceRef arguments[5]{};
    SideChoiceRef result{};
};

inline constexpr SideChoiceCall side_choice_calls[] = {
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
    {side_choice_calls_suppress, 0, {}, {-1, 0}},
    {side_choice_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {side_choice_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {side_choice_calls_open, 1, {{-2, 0}}, {-1, 1}},
    {side_choice_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {side_choice_calls_open, 1, {{-2, 0}}, {-1, 2}},
    {side_choice_calls_close, 1, {{-1, 2}}, {-1, 0}},
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
    {side_choice_calls_suppress, 0, {}, {-1, 0}},
    {side_choice_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {side_choice_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {side_choice_calls_open, 1, {{-2, 0}}, {-1, 1}},
    {side_choice_calls_close, 1, {{-1, 1}}, {-1, 0}},
    {side_choice_calls_open, 1, {{-2, 0}}, {-1, 0}},
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
    {side_choice_calls_suppress, 0, {}, {-1, 1}},
    {side_choice_calls_mode, 1, {{side_choice_room, 0}}, {-1, 2}},
};
// End of reference cases nywxxzmxhx.

// Reference cases, generated: set mjvjjjgpzw, 5 cases. Do not edit by hand.
enum TakenColourBuffer : int8_t {
    taken_colour_room,
    taken_colour_game,
    taken_colour_p0,
    taken_colour_p1,
    taken_colour_p2,
    taken_colour_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TakenColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TakenColourCase {
    const char* name{};
    TakenColourRef panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    TakenColourRef owner{};
    uint32_t result{};
};

inline constexpr TakenColourCase taken_colour_cases[] = {
    {"inactive", {taken_colour_room, 0}, 0u, 4u, 2u, 4u, {taken_colour_game, 0}, 2u},
    {"assigned", {taken_colour_room, 0}, 0u, 2u, 2u, 4u, {taken_colour_game, 0}, 3u},
    {"remote", {taken_colour_room, 0}, 0u, 3u, 2u, 4u, {taken_colour_game, 0}, 3u},
    {"absent", {taken_colour_room, 0}, 0u, 1u, 10u, 4u, {taken_colour_game, 0}, 2u},
    {"local", {taken_colour_room, 0}, 0u, 1u, 2u, 4u, {taken_colour_game, 0}, 3u},
};
// End of reference cases mjvjjjgpzw.

// Reference cases, generated: set rhmppkwjnk, 2 cases. Do not edit by hand.
enum TeamChoiceBuffer : int8_t {
    team_choice_room,
    team_choice_game,
    team_choice_p0,
    team_choice_p1,
    team_choice_p2,
    team_choice_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TeamChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TeamChoiceCase {
    const char* name{};
    TeamChoiceRef panel{};
    uint32_t slot{};
    uint32_t value{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    TeamChoiceRef owner{};
    /// Index into team_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into team_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TeamChoiceCase team_choice_cases[] = {
    {"join", {team_choice_room, 0}, 1u, 0u, 2u, 2u, 4u, {team_choice_game, 0}, 0, 11, 0, 3},
    {"leave", {team_choice_room, 0}, 1u, 1u, 2u, 2u, 4u, {team_choice_game, 0}, 11, 8, 3, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TeamChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TeamChoiceChange team_choice_changes[] = {
    {team_choice_game, 9392, 0x01}, {team_choice_game, 9393, 0x01}, {team_choice_game, 9403, 0x01},
    {team_choice_game, 9404, 0x01}, {team_choice_game, 9664, 0x01}, {team_choice_game, 9665, 0x01},
    {team_choice_game, 9675, 0x01}, {team_choice_game, 9676, 0x01}, {team_choice_game, 9938, 0x01},
    {team_choice_game, 9949, 0x01}, {team_choice_p1, 138, 0x00},    {team_choice_game, 9392, 0x01},
    {team_choice_game, 9393, 0x00}, {team_choice_game, 9403, 0x01}, {team_choice_game, 9665, 0x01},
    {team_choice_game, 9676, 0x01}, {team_choice_game, 9938, 0x01}, {team_choice_game, 9949, 0x01},
    {team_choice_p1, 138, 0x01},
};

enum TeamChoiceCalled : uint8_t { team_choice_calls_mode, team_choice_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TeamChoiceCall {
    TeamChoiceCalled called{};
    uint8_t argument_count{};
    TeamChoiceRef arguments[1]{};
    TeamChoiceRef result{};
};

inline constexpr TeamChoiceCall team_choice_calls[] = {
    {team_choice_calls_mode, 1, {{team_choice_room, 0}}, {-1, 2}},
    {team_choice_calls_send, 1, {{team_choice_p1, 0}}, {-1, 0}},
    {team_choice_calls_mode, 1, {{team_choice_room, 0}}, {-1, 2}},
    {team_choice_calls_mode, 1, {{team_choice_room, 0}}, {-1, 2}},
    {team_choice_calls_send, 1, {{team_choice_p1, 0}}, {-1, 0}},
    {team_choice_calls_mode, 1, {{team_choice_room, 0}}, {-1, 2}},
};
// End of reference cases rhmppkwjnk.

// Reference cases, generated: set gnvhqryypn, 1 case. Do not edit by hand.
enum RemoteTeamBuffer : int8_t {
    remote_team_room,
    remote_team_game,
    remote_team_p0,
    remote_team_p1,
    remote_team_p2,
    remote_team_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoteTeamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemoteTeamCase {
    const char* name{};
    RemoteTeamRef panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    RemoteTeamRef owner{};
    /// Index into remote_team_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remote_team_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RemoteTeamCase remote_team_cases[] = {
    {"remote_team", {remote_team_room, 0}, 0u, 3u, 2u, 4u, {remote_team_game, 0}, 0, 3, 0, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoteTeamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemoteTeamChange remote_team_changes[] = {
    {remote_team_game, 12392, 0x03},
    {remote_team_p0, 153, 0x20},
    {remote_team_p1, 153, 0x20},
};

enum RemoteTeamCalled : uint8_t {
    remote_team_calls_local_seat,
    remote_team_calls_campaign,
    remote_team_calls_restricted,
    remote_team_calls_mode,
    remote_team_calls_teams,
    remote_team_calls_allocate,
    remote_team_calls_close,
    remote_team_calls_capacity,
    remote_team_calls_lookup,
    remote_team_calls_format
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemoteTeamCall {
    RemoteTeamCalled called{};
    uint8_t argument_count{};
    RemoteTeamRef arguments[2]{};
    RemoteTeamRef result{};
};

inline constexpr RemoteTeamCall remote_team_calls[] = {
    {remote_team_calls_local_seat, 1, {{remote_team_room, 0}}, {-1, 0}},
    {remote_team_calls_campaign, 0, {}, {-1, 0}},
    {remote_team_calls_restricted, 1, {{-1, 0}}, {-1, 1}},
    {remote_team_calls_capacity, 1, {{remote_team_room, 0}}, {-1, 4}},
    {remote_team_calls_mode, 1, {{remote_team_room, 0}}, {-1, 2}},
    {remote_team_calls_local_seat, 1, {{remote_team_room, 0}}, {-1, 0}},
    {remote_team_calls_mode, 1, {{remote_team_room, 0}}, {-1, 2}},
    {remote_team_calls_teams, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {remote_team_calls_close, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases gnvhqryypn.

// Reference cases, generated: set jqyxrnjhyw, 1 case. Do not edit by hand.
enum SpareColourBuffer : int8_t {
    spare_colour_room,
    spare_colour_game,
    spare_colour_p0,
    spare_colour_p1,
    spare_colour_p2,
    spare_colour_unused,
    spare_colour_spare
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpareColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpareColourCase {
    const char* name{};
    SpareColourRef panel{};
    uint32_t slot{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint8_t p2_mark{};
    uint8_t spare_colour{};
    SpareColourRef owner{};
    uint32_t result{};
};

inline constexpr SpareColourCase spare_colour_cases[] = {
    {"spare_colour", {spare_colour_room, 0}, 0u, 2u, 2u, 4u, 3u, {spare_colour_game, 0}, 3u},
};
// End of reference cases jqyxrnjhyw.

void recorded_roster(const oa::AssetStore& store) {
    namespace phases = oa::kingdoms::sim::core::phases;
    using oa::kingdoms::KingdomsNetPlayerSetup;
    // Keep the third seat's data in another valid slot. The spare record
    // has a controller and an ordinary index but cannot reserve a colour.
    for (const auto& c : spare_colour_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        third.player_info = 4;
        std::swap(battle->info[2], battle->info[3]);
        battle->game.players[3].player_info = 3;
        auto& spare = battle->game.players[10];
        spare.occupied = 1;
        spare.status = 2;
        spare.index = 4;
        spare.player_info = 11;
        battle->info[10].colour = c.spare_colour;
        OA_CHECK(press(room, named(root, "0"), "PlayerColor") == Action::changed);
        OA_CHECK(battle->info[c.slot].colour == c.result);
    }
    for (const auto& c : remote_team_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        battle->map = "Abnar's Terrace";
        const auto calls = std::span(remote_team_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == remote_team_calls_capacity)
                battle->capacity = static_cast<int32_t>(call.result.offset);
        OA_CHECK(battle->capacity == 4);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        for (auto row : {"0", "1"})
            OA_CHECK(press(room, named(root, row), "PlayerTeam") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        phases::info_alliance_mark(battle->info[2]).mark = c.p2_mark;
        third.player_info = 4;
        std::swap(battle->info[2], battle->info[3]);
        battle->game.players[3].player_info = 3;
        OA_CHECK(std::bit_cast<KingdomsNetPlayerSetup>(battle->info[3]).role == 2);
        OA_CHECK(press(room, root, "Play") == Action::play);
        const auto changes = std::span(remote_team_changes).subspan(c.first_change, c.change_count);
        OA_CHECK(battle->game.player_count == changes[0].value);
        OA_CHECK(battle->info[0].session_flags == changes[1].value);
        OA_CHECK(battle->info[1].session_flags == changes[2].value);
        OA_CHECK(battle->info[3].session_flags == 0);
    }
    for (const auto& c : taken_colour_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        auto& third = battle->game.players[2];
        third.status = c.game_status2;
        third.index = c.game_index2;
        OA_CHECK(press(room, named(root, "0"), "PlayerColor") == Action::changed);
        OA_CHECK(battle->info[c.slot].colour == c.result);
    }
    for (const auto& c : play_teams_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        battle->map = "Abnar's Terrace";
        const auto calls = std::span(play_teams_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == play_teams_calls_capacity)
                battle->capacity = static_cast<int32_t>(call.result.offset);
        OA_CHECK(battle->capacity == 4);
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        for (auto row : {"0", "1"})
            OA_CHECK(press(room, named(root, row), "PlayerTeam") == Action::changed);
        battle->info[2].flags_hi = 1;
        phases::info_alliance_mark(battle->info[2]).mark = c.p2_mark;
        const auto action = press(room, root, "Play");
        // Both paths close a panel. Only a launch writes the three ready bytes.
        const bool launch = c.change_count == 4;
        OA_CHECK(action == (launch ? Action::play : Action::changed));
        OA_CHECK(battle->game.player_count == play_teams_changes[c.first_change].value);
        for (size_t i = 0; i < 3; ++i)
            OA_CHECK(
                battle->info[i].session_flags ==
                (launch ? play_teams_changes[c.first_change + 1 + i].value : 0)
            );
    }
    for (const auto& c : team_choice_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto role = [&](size_t i) {
            return std::bit_cast<KingdomsNetPlayerSetup>(battle->info[i]).role;
        };
        OA_CHECK(role(0) == 1 && role(1) == 2);
        battle->map = "Abnar's Terrace";
        battle->capacity = 4;
        OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
        auto& second = named(root, "1");
        OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
        if (c.value)
            OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
        // The team notification names the setup block belonging to the edited seat.
        for (const auto& call : std::span(team_choice_calls).subspan(c.first_call, c.call_count))
            if (call.called == team_choice_calls_send)
                OA_CHECK(
                    battle->game.players[c.slot].player_info ==
                    static_cast<uint32_t>(call.arguments[0].buffer - team_choice_p0 + 1)
                );
        OA_CHECK(press(room, root, "Play") == Action::play);
        OA_CHECK(battle->game.player_count == 3);
        OA_CHECK(
            phases::info_alliance_mark(battle->info[c.slot]).mark ==
            team_choice_changes[c.first_change + c.change_count - 1].value
        );
        auto check_links = [&](uint8_t expected) {
            for (size_t i = 0; i < 2; ++i) {
                auto& seat = battle->game.players[i];
                OA_CHECK(seat.allied[1 - i] == expected);
                OA_CHECK(phases::second_alliance_row(seat).allied[1 - i] == expected);
                OA_CHECK(seat.allied[i] == 1);
                OA_CHECK(phases::second_alliance_row(seat).allied[i] == 1);
            }
        };
        check_links(team_choice_changes[c.first_change + 1].value);
        OA_CHECK(press(room, second, "PlayerName") == Action::changed);
        check_links(0);
        OA_CHECK(role(1) == 0 && battle->game.players[1].status == 0);
        OA_CHECK(std::string_view(battle->game.players[1].name) == "Empty");
    }
}

void expansion_sides(const oa::AssetStore& store) {
    const auto path = oa::test::make_scratch_directory("room-books");
    for (const auto* name :
         {"guis/BattleMenuSingle.gui", "gamedata/sidedata.tdf", "camps/the iron plague.tdf"}) {
        const auto file = store.read(name);
        const auto dest = path / name;
        std::filesystem::create_directories(dest.parent_path());
        std::ofstream(dest, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(file.bytes.data()),
                static_cast<std::streamsize>(file.bytes.size())
            );
    }
    const oa::AssetStore missing(path);
    for (const auto& c : side_choice_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        battle->suppress_expansion = side_choice_calls[c.first_call + 1].result.offset != 0;
        open_room(room, root, std::string_view(c.name) == "missing" ? missing : store, *battle);
        battle->info[c.slot].side = 3;
        OA_CHECK(press(room, named(root, "1"), "PlayerSide") == Action::changed);
        OA_CHECK(battle->info[c.slot].side == side_choice_changes[c.first_change].value);
        OA_CHECK(battle->expansion.checked == c.checked_after);
        OA_CHECK(battle->expansion.available == c.available_after);
    }
    std::filesystem::remove_all(path);
}

void unavailable_sides(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    for (const int32_t missing :
         {-1, static_cast<int32_t>(battle->game.side_count), std::numeric_limits<int32_t>::max()}) {
        battle->rules.side = missing;
        battle->rules.enemy_side = missing;
        open_room(room, root, store, *battle);
        OA_CHECK(battle->rules.side == 0 && battle->info[0].side == 0);
        OA_CHECK(battle->rules.enemy_side == 1 && battle->info[1].side == 1);
    }
}

void sides_and_colours(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& human = named(root, "0");
    auto& colour = named(human, "PlayerColor");
    OA_CHECK(!std::string_view(battle->game.players[0].name).empty());
    OA_CHECK(battle->info[1].side == 1);
    // A vacated record may retain an index and colour. It owns neither.
    battle->game.players[2].index = 2;
    battle->info[2].colour = 2;
    for (const auto& c : room_colour_cases) {
        OA_CHECK(battle->info[1].colour == c.computer_seat_colour);
        if (c.local_seat_colour != 255) {
            OA_CHECK(battle->info[c.slot].colour == c.local_seat_colour);
            OA_CHECK(room.click(colour, 0, 0) == Action::changed);
        }
        OA_CHECK(battle->info[c.slot].colour == c.result);
        OA_CHECK(colour.state == static_cast<int32_t>(c.result) + 2);
        const auto& face = colour.frames.at(static_cast<size_t>(colour.state));
        OA_CHECK(face.frame == static_cast<int32_t>(c.result) + 2);
        OA_CHECK(face.gaf.text == "teamlogos.gaf");
        OA_CHECK(face.sequence.text == "ARAteam");
    }
    // Mixed-case side labels from a replacement side table keep their
    // lower-case letters when the row is repainted.
    std::memcpy(battle->game.sides[0].name, "Aramon", sizeof("Aramon"));
    OA_CHECK(press(room, human, "PlayerTeam") == Action::changed);
    OA_CHECK(named(human, "PlayerSide").texts.at(2).text.text == "Aramon");
    constexpr std::string_view sequences[] = {
        "ARAteam", "TARteam", "VERteam", "ZONteam", "", "", "", "CREteam"
    };
    for (const auto& c : room_side_cases) {
        const auto before = room_side_calls[c.first_call].result.offset;
        const auto after = room_side_calls[c.first_call + c.call_count - 1].arguments[2].offset;
        OA_CHECK(battle->info[c.slot].side == before);
        OA_CHECK(press(room, human, "PlayerSide") == Action::changed);
        OA_CHECK(battle->info[c.slot].side == after);
        OA_CHECK(colour.frames.at(2).sequence.text == sequences[after]);
    }
}

void players(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& human = named(root, "0");
    auto& team = named(human, "PlayerTeam");
    OA_CHECK(team.state == 6);
    OA_CHECK(room.click(team, 0, 0) == Action::changed);
    for (const auto& c : room_player_cases) {
        const auto before = room_player_calls[c.first_call].result.offset;
        const auto& last = room_player_calls[c.first_call + c.call_count - 1];
        switch (last.called) {
        case room_player_calls_controller: {
            auto& row = named(root, before == 1 ? "0" : "2");
            const auto action = press(room, row, c.name);
            const auto requested = last.arguments[2].offset;
            OA_CHECK(action == (requested == 2 ? Action::none : Action::changed));
            OA_CHECK((named(row, "PlayerTeam").enabled != 0) == (requested != 4));
            break;
        }
        case room_player_calls_change_team:
            OA_CHECK(team.state == before + 2);
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(team.state == last.arguments[2].offset + 2);
            break;
        case room_player_calls_colour:
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(battle->info[0].colour == 2);
            break;
        case room_player_calls_side:
            OA_CHECK(press(room, human, c.name) == Action::changed);
            OA_CHECK(battle->info[0].side == 1);
            break;
        default:
            OA_CHECK(false);
        }
    }
    for (size_t i = 1; i < 8; ++i) {
        auto& group = named(root, std::to_string(i));
        if (i > 1) {
            OA_CHECK(press(room, group, "PlayerName") == Action::changed);
            OA_CHECK(battle->info[i].colour == 0);
        }
        for (const auto* name : {"PlayerColor", "PlayerTeam", "PlayerSide"})
            OA_CHECK(press(room, group, name) == Action::changed);
        OA_CHECK(press(room, group, "PlayerName") == Action::changed);
        OA_CHECK(std::string_view(battle->game.players[i].name) == "Empty");
        OA_CHECK(battle->info[i].colour == 255);
        for (const auto* name : {"PlayerColor", "PlayerTeam", "PlayerSide"})
            OA_CHECK(press(room, group, name) == Action::none);
    }
}

void drag(Room& room, Widget& slider, int32_t position) {
    auto& thumb = named(slider, "sbutton");
    OA_CHECK(room.press(thumb, thumb.x + thumb.width / 2));
    OA_CHECK(room.move(position));
    OA_CHECK(room.release());
    OA_CHECK(!room.move(500));
}

void rules(const oa::AssetStore& store) {
    for (const auto& c : room_rule_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto& control = named(root, c.name);
        auto& slider = named(root, "MaxUnits");
        auto& slow = named(root, "SlowGame");
        OA_CHECK(battle->rules.monarch_death == c.settings_monarch);
        OA_CHECK(battle->rules.los_on == c.settings_los);
        OA_CHECK(battle->rules.mapping_on == c.settings_mapping);
        OA_CHECK(battle->rules.random_start_locations == c.settings_random);
        OA_CHECK(slider.value == 130 && slider.maximum == 480);

        if (&control == &slow) {
            OA_CHECK(room.click(slow, 0, 0) == Action::none);
            slow.enabled = 1;
            drag(room, slider, 630);
        }
        if (c.control_state == 780) {
            slow.enabled = 1;
            OA_CHECK(room.click(slow, 0, 0) == Action::changed);
            OA_CHECK(slider.maximum == 780);
        }
        OA_CHECK(battle->rules.unit_modulus == c.settings_limit);
        auto settings = battle->rules;
        auto human = battle->info[0];
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = room_rule_changes[i];
            if (change.buffer == room_rule_settings)
                reinterpret_cast<uint8_t*>(&settings)[change.offset] = change.value;
            else if (change.buffer == room_rule_info)
                reinterpret_cast<uint8_t*>(&human)[change.offset] = change.value;
            else
                OA_CHECK(false);
        }
        if (&control == &slider) {
            const auto position = room_rule_calls[c.first_call].result.offset;
            if (position == 130) {
                OA_CHECK(press(room, slider, "decbutton") == Action::changed);
                OA_CHECK(slider.value == 129);
                OA_CHECK(press(room, slider, "incbutton") == Action::changed);
            } else {
                drag(room, slider, position ? 630 : 100);
            }
        } else {
            control.state = c.control_state == 3 ? 4 : 3;
            OA_CHECK(room.click(control, 0, 0) == Action::changed);
            OA_CHECK(control.state == c.control_state);
        }
        OA_CHECK(std::memcmp(&settings, &battle->rules, sizeof settings) == 0);
        OA_CHECK(std::memcmp(&human, &battle->info[0], sizeof human) == 0);
        OA_CHECK(slider.value == settings.unit_modulus - 20);
        OA_CHECK(
            named(root, "NumberOfUnits").texts.at(1).text.text ==
            std::to_string(settings.unit_modulus)
        );
    }
}

/// The slider ends at the unit limit in Settings, the original game's 500 among the limits a
/// player can choose there. Slow Game does not lengthen it, and a preference above it starts at it.
void unit_ceiling(const oa::AssetStore& store) {
    for (const int32_t ceiling : {200, 500, 800, 1500}) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        battle->unit_ceiling = ceiling;
        battle->rules.favorite_units = 1500;
        open_room(room, root, store, *battle);
        auto& slider = named(root, "MaxUnits");
        const auto shown = [&] { return named(root, "NumberOfUnits").texts.at(1).text.text; };
        OA_CHECK(slider.maximum == ceiling - 20 && slider.value == ceiling - 20);
        OA_CHECK(battle->rules.unit_modulus == ceiling && shown() == std::to_string(ceiling));

        auto& slow = named(root, "SlowGame");
        slow.enabled = 1;
        OA_CHECK(room.click(slow, 0, 0) == Action::changed);
        OA_CHECK(battle->rules.option_high == 1 && slider.maximum == ceiling - 20);

        drag(room, slider, 100);
        OA_CHECK(battle->rules.unit_modulus == 20 && slider.value == 0);
        drag(room, slider, 630);
        OA_CHECK(battle->rules.unit_modulus == ceiling && shown() == std::to_string(ceiling));
        OA_CHECK(press(room, slider, "decbutton") == Action::changed);
        OA_CHECK(battle->rules.unit_modulus == ceiling - 1);
    }
}

void play(const oa::AssetStore& store) {
    for (const auto& c : room_play_cases) {
        Room room;
        Widget root;
        auto battle = std::make_unique<Battle>();
        open_room(room, root, store, *battle);
        auto& second = named(root, "1");
        if (!c.game_computer_taken)
            OA_CHECK(press(room, second, "PlayerName") == Action::changed);
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = room_play_calls[i];
            if (call.called == room_play_calls_same && call.result.offset) {
                OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
                OA_CHECK(press(room, second, "PlayerTeam") == Action::changed);
            }
        }
        OA_CHECK(press(room, root, "Play") == (c.change_count ? Action::play : Action::changed));
        if (!c.game_computer_taken)
            OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        else if (!c.change_count)
            OA_CHECK(room.notice() == "Every player is on the same team, game will not start.");
        else
            OA_CHECK(room.notice().empty());
        std::array<uint8_t, 2> expected{};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = room_play_changes[i];
            expected[change.buffer == room_play_local_seat ? 0 : 1] = change.value;
        }
        OA_CHECK(battle->info[0].session_flags == expected[0]);
        OA_CHECK(battle->info[1].session_flags == expected[1]);
    }
}

// Play reads the map's capacity before it inspects the local player.
template <class Case>
void set_roster(Battle& battle, const Case& c) {
    battle.game.players[0].occupied = c.game_human_taken;
    battle.game.players[1].occupied = c.game_computer_taken;
    battle.game.players[0].status = c.game_human_status;
    battle.game.players[1].status = c.game_computer_status;
    battle.info[0].session_flags = c.local_seat_flags;
    battle.info[1].session_flags = c.computer_seat_flags;
}

template <class Case, class Changes>
void check_flags(const Battle& battle, const Case& c, const Changes& changes, int8_t local) {
    std::array<uint8_t, 2> expected{c.local_seat_flags, c.computer_seat_flags};
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        expected[change.buffer == local ? 0 : 1] = change.value;
    }
    OA_CHECK(battle.info[0].session_flags == expected[0]);
    OA_CHECK(battle.info[1].session_flags == expected[1]);
}

/// Applies the recorded writes to the initial total and both ready bytes.
void check_census(const Battle& battle, const RoomCensusCase& c) {
    auto count = c.game_count;
    auto bytes = std::as_writable_bytes(std::span(&count, 1));
    std::array<uint8_t, 2> flags{c.local_seat_flags, c.computer_seat_flags};
    for (const auto& change :
         std::span(room_census_changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == room_census_game) {
            const auto offset = change.offset - offsetof(oa::kingdoms::KingdomsGame, player_count);
            OA_CHECK(offset < bytes.size());
            if (offset < bytes.size())
                bytes[offset] = std::byte{change.value};
        } else {
            OA_CHECK(
                change.buffer == room_census_local_seat ||
                change.buffer == room_census_computer_seat
            );
            OA_CHECK(change.offset == offsetof(oa::kingdoms::KingdomsPlayerInfo, session_flags));
            flags[change.buffer == room_census_local_seat ? 0 : 1] = change.value;
        }
    }
    OA_CHECK(battle.game.player_count == count);
    OA_CHECK(battle.info[0].session_flags == flags[0]);
    OA_CHECK(battle.info[1].session_flags == flags[1]);
}

void capacity(const oa::AssetStore& store) {
    for (const auto& c : room_capacity_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        set_roster(*battle, c);
        battle->map = "Abnar's Terrace";
        const auto* calls = room_capacity_calls + c.first_call;
        battle->capacity = static_cast<int32_t>(calls[4].result.offset);
        const auto last = calls[c.call_count - 1].called;
        const auto result = press(room, root, "Play");
        if (last == room_capacity_calls_reset) {
            OA_CHECK(result == Action::changed);
            if (calls[5].called == room_capacity_calls_capacity) {
                OA_CHECK(room.notice() == "This map can only accommodate 1 players.");
            } else {
                OA_CHECK(room.notice() == "There are no human players in the battle room.");
            }
        } else {
            OA_CHECK(
                result == (last == room_capacity_calls_close ? Action::play : Action::changed)
            );
            check_flags(*battle, c, room_capacity_changes, room_capacity_local_seat);
            if (last == room_capacity_calls_allocate)
                OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        }
    }
    // Run Play with the live participant count and readiness reset. Watching,
    // unassigned or empty seats do not provide an opponent.
    for (const auto& c : room_census_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        set_roster(*battle, c);
        battle->map = "Abnar's Terrace";
        const auto* calls = room_census_calls + c.first_call;
        OA_CHECK(calls[3].called == room_census_calls_capacity);
        battle->capacity = static_cast<int32_t>(calls[3].result.offset);
        battle->game.player_count = c.game_count;
        battle->game.players[0].index = c.game_human_index;
        battle->game.players[1].index = c.game_index;
        battle->info[1].flags_hi = c.computer_seat_hi;
        battle->rules.enemy_side = 0;
        const auto last = calls[c.call_count - 1].called;
        const auto action = press(room, root, "Play");
        OA_CHECK(action == (last == room_census_calls_close ? Action::play : Action::changed));
        check_census(*battle, c);
        if (action == Action::play && battle->game.players[1].occupied)
            OA_CHECK(battle->rules.enemy_side == battle->info[1].side);
        if (last == room_census_calls_close)
            OA_CHECK(room.notice().empty());
        else if (calls[4].called == room_census_calls_capacity)
            OA_CHECK(
                room.notice() == (calls[4].result.offset == 0
                                      ? "This map can only accommodate 0 players."
                                      : "This map can only accommodate 1 players.")
            );
        else if (last == room_census_calls_allocate)
            OA_CHECK(room.notice() == "There are no opponents in the battle room.");
        else
            OA_CHECK(room.notice() == "There are no human players in the battle room.");
    }
}

void resets(const oa::AssetStore& store) {
    for (const auto& c : room_reset_cases) {
        auto battle = std::make_unique<Battle>();
        Room room;
        Widget root;
        open_room(room, root, store, *battle);
        if (c.game_third_taken)
            OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
        OA_CHECK(press(room, root, "Play") == Action::play);
        OA_CHECK(battle->info[0].session_flags == 0x20);
        OA_CHECK(battle->info[1].session_flags == 0x20);
        // Unrelated player flags must survive the change.
        set_roster(*battle, c);
        const auto& third = battle->game.players[2];
        OA_CHECK(third.status == c.game_third_status);
        OA_CHECK(third.occupied == c.game_third_taken);
        const auto* calls = room_reset_calls + c.first_call;
        const auto action = press(room, named(root, std::to_string(c.slot)), "PlayerName");
        if (calls[1].called == room_reset_calls_name) {
            OA_CHECK(action == Action::changed);
            OA_CHECK(third.occupied == 1);
            OA_CHECK(third.status == calls[2].arguments[1].offset);
        } else if (calls[1].called == room_reset_calls_remove) {
            OA_CHECK(action == Action::changed);
            OA_CHECK(!third.occupied);
        } else {
            OA_CHECK(battle->game.players[0].status == 1 && battle->game.players[0].occupied);
        }
        check_flags(*battle, c, room_reset_changes, room_reset_local_seat);
    }
}

/// Clearing the human's ready mark stops at the ten walked seats.
void spare_seat_ready(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    auto& spare = battle->game.players[OA_KINGDOMS_PLAYER_COUNT];
    spare.occupied = 1;
    spare.status = 2;
    battle->info[OA_KINGDOMS_PLAYER_COUNT].session_flags = 0x20;
    OA_CHECK(press(room, named(root, "0"), "PlayerName") == Action::none);
    OA_CHECK(battle->info[OA_KINGDOMS_PLAYER_COUNT].session_flags == 0x20);
}

/// An occupied seat with no controller is not a teammate. Play still starts.
void watcher_is_not_a_team(const oa::AssetStore& store) {
    namespace phases = oa::kingdoms::sim::core::phases;
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    battle->map = "Abnar's Terrace";
    battle->capacity = 4;
    OA_CHECK(press(room, named(root, "0"), "PlayerTeam") == Action::changed);
    OA_CHECK(press(room, named(root, "1"), "PlayerTeam") == Action::changed);
    OA_CHECK(press(room, named(root, "1"), "PlayerTeam") == Action::changed);
    auto& seat = battle->game.players[2];
    seat.occupied = 1;
    seat.status = 0;
    seat.index = 2;
    // An empty seat keeps the unused colour. Painting that index walks off the row.
    battle->info[2].colour = 0;
    const auto mark = phases::info_alliance_mark(battle->info[0]).mark;
    phases::info_alliance_mark(battle->info[2]).mark = mark;
    OA_CHECK(press(room, root, "Play") == Action::play);
    OA_CHECK(room.notice().empty());
}

/// A brain chosen for a computer player stays with that player: another player
/// of the row and a person start without it, and the room opens on it again.
void chosen_brains(const oa::AssetStore& store) {
    Room room;
    Widget root;
    auto battle = std::make_unique<Battle>();
    open_room(room, root, store, *battle);
    const oa::ui::brain_picker::Choice choice{
        .brain = "patrol", .level = "second", .options = {{"hold", "true"}}
    };
    const auto holds = [&](std::size_t seat, bool chosen) {
        const auto& kept = battle->brain_choices[seat];
        return battle->brains[seat] == (chosen ? "patrol" : "") &&
               kept.brain == battle->brains[seat] && kept.level == (chosen ? "second" : "") &&
               kept.options.size() == (chosen ? 1U : 0U);
    };
    OA_CHECK(!computer_seat(*battle, 0) && computer_seat(*battle, 1));
    OA_CHECK(!computer_seat(*battle, 2) && !computer_seat(*battle, -1));
    OA_CHECK(!computer_seat(*battle, OA_KINGDOMS_PLAYER_COUNT));

    choose_brain(*battle, 0, choice, false);
    choose_brain(*battle, 2, choice, false);
    OA_CHECK(holds(0, false) && holds(1, false) && holds(2, false));
    choose_brain(*battle, 1, choice, false);
    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(holds(1, true) && holds(2, false));
    choose_brain(*battle, 1, choice, true);
    OA_CHECK(holds(0, false) && holds(1, true) && holds(2, true));

    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(press(room, named(root, "2"), "PlayerName") == Action::changed);
    OA_CHECK(computer_seat(*battle, 2) && holds(1, true) && holds(2, false));

    Room again;
    Widget reopened;
    open_room(again, reopened, store, *battle);
    OA_CHECK(holds(1, true));

    // The original computer player is a choice of its own, with its level.
    choose_brain(*battle, 1, {.level = "easy"}, false);
    OA_CHECK(battle->brains[1] == "builtin");
    OA_CHECK(battle->brain_choices[1].brain.empty());
    OA_CHECK(battle->brain_choices[1].level == "easy");
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        oa::AssetStore store(oa::test::require_kingdoms_game_directory("the skirmish room"));
        store.discover(oa::kingdoms_discovery_plan());
        navigation(store);
        name_cycle(store);
        unavailable_sides(store);
        sides_and_colours(store);
        players(store);
        recorded_roster(store);
        expansion_sides(store);
        rules(store);
        unit_ceiling(store);
        play(store);
        capacity(store);
        resets(store);
        spare_seat_ready(store);
        watcher_is_not_a_team(store);
        chosen_brains(store);
    } else {
        const auto path = oa::test::make_scratch_directory("kingdoms-room");
        Room room;
        Widget root;
        OA_CHECK(room.click(root, 0, 0) == Action::none);
        auto battle = std::make_unique<Battle>();
        OA_CHECK(!room.open(oa::AssetStore(path), root, *battle));
        OA_CHECK(room.notice().empty());
        damaged_names(path);
        std::filesystem::remove_all(path);
    }
    return oa::test::check_exit_status();
}

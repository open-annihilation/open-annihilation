// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reference-case and behaviour checks for Kingdoms network match control:
// stall timeout and reason-6 drop, seat cleanup and host handover, 0x23/0x1A
// session notices, and 0x2E map transfer bindings.

#include "oa/kingdoms/netgame/control.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace control = oa::kingdoms::netgame::control;
namespace records = oa::kingdoms::netgame::records;
namespace frontend = oa::kingdoms::ui::frontend;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsNetSession;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsWindow;

// clang-format off
// Reference cases, generated: set zkvzpjmqyz, 9 cases. Do not edit by hand.
enum DropStalledPlayerBuffer : int8_t { drop_stalled_player_dialog, drop_stalled_player_player, drop_stalled_player_settings_table, drop_stalled_player_settings, drop_stalled_player_widget, drop_stalled_player_methods, drop_stalled_player_fmt };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropStalledPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DropStalledPlayerCase {
    const char* name{};
    DropStalledPlayerRef self{};
    uint8_t dialog_close{};
    uint32_t dialog_selected{};
    uint32_t player_occupied{};
    uint32_t player_directplay_id{};
    uint32_t player_clock_sample{};
    uint8_t player_status{};
    DropStalledPlayerRef settings_table_match_settings{};
    int32_t settings_multi_timeout_secs{};
    DropStalledPlayerRef widget_methods{};
    uint32_t methods_set_caption{};
    DropStalledPlayerRef settings_ptr{};
    /// Index into drop_stalled_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_stalled_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DropStalledPlayerCase drop_stalled_player_cases[] = {
    {"missing player", {drop_stalled_player_dialog, 0}, 0u, 42u, 0u, 0u, 0u, 0u, {drop_stalled_player_settings, 0}, 0, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 0, 1},
    {"unoccupied seat", {drop_stalled_player_dialog, 0}, 0u, 42u, 0u, 42u, 0u, 3u, {drop_stalled_player_settings, 0}, 0, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 1, 1},
    {"local seat ignored", {drop_stalled_player_dialog, 0}, 0u, 42u, 1u, 42u, 0u, 1u, {drop_stalled_player_settings, 0}, 0, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 2, 1},
    {"computer seat ignored", {drop_stalled_player_dialog, 0}, 0u, 42u, 1u, 42u, 0u, 2u, {drop_stalled_player_settings, 0}, 0, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 3, 1},
    {"twenty seconds remaining", {drop_stalled_player_dialog, 0}, 0u, 99u, 1u, 99u, 1000u, 3u, {drop_stalled_player_settings, 0}, 30, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 4, 5},
    {"one second remaining does not drop", {drop_stalled_player_dialog, 0}, 0u, 99u, 1u, 99u, 1000u, 3u, {drop_stalled_player_settings, 0}, 30, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 0, 9, 5},
    {"zero remaining drops with reason 6", {drop_stalled_player_dialog, 0}, 0u, 99u, 1u, 99u, 1000u, 3u, {drop_stalled_player_settings, 0}, 30, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 0, 1, 14, 6},
    {"negative remaining drops with reason 6", {drop_stalled_player_dialog, 0}, 0u, 77u, 1u, 77u, 500u, 3u, {drop_stalled_player_settings, 0}, 60, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 1, 1, 20, 6},
    {"clock behind sample uses signed division", {drop_stalled_player_dialog, 0}, 0u, 55u, 1u, 55u, 1000u, 3u, {drop_stalled_player_settings, 0}, 30, {drop_stalled_player_methods, 0}, 11743504u, {drop_stalled_player_settings_table, 0}, 2, 0, 26, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropStalledPlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DropStalledPlayerChange drop_stalled_player_changes[] = {
    {drop_stalled_player_dialog, 23, 0x01},
    {drop_stalled_player_dialog, 23, 0x01},
};
enum DropStalledPlayerCalled : uint8_t { drop_stalled_player_calls_find_player, drop_stalled_player_calls_scaled_clock, drop_stalled_player_calls_find_child, drop_stalled_player_calls_lookup_text, drop_stalled_player_calls_set_caption, drop_stalled_player_calls_send_reject };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropStalledPlayerCall {
    DropStalledPlayerCalled called{};
    uint8_t argument_count{};
    DropStalledPlayerRef arguments[3]{};
    DropStalledPlayerRef result{};
};
inline constexpr DropStalledPlayerCall drop_stalled_player_calls[] = {
    {drop_stalled_player_calls_find_player, 1, {{-1, 42}}, {-1, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 42}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 42}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 42}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 99}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_scaled_clock, 0, {}, {-1, 1900}},
    {drop_stalled_player_calls_find_child, 3, {{drop_stalled_player_dialog, 0}, {-3, 0}, {-3, 0}}, {drop_stalled_player_widget, 0}},
    {drop_stalled_player_calls_lookup_text, 1, {{-3, 0}}, {drop_stalled_player_fmt, 0}},
    {drop_stalled_player_calls_set_caption, 3, {{drop_stalled_player_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 99}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_scaled_clock, 0, {}, {-1, 2499}},
    {drop_stalled_player_calls_find_child, 3, {{drop_stalled_player_dialog, 0}, {-3, 0}, {-3, 0}}, {drop_stalled_player_widget, 0}},
    {drop_stalled_player_calls_lookup_text, 1, {{-3, 0}}, {drop_stalled_player_fmt, 0}},
    {drop_stalled_player_calls_set_caption, 3, {{drop_stalled_player_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 99}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_scaled_clock, 0, {}, {-1, 2500}},
    {drop_stalled_player_calls_find_child, 3, {{drop_stalled_player_dialog, 0}, {-3, 0}, {-3, 0}}, {drop_stalled_player_widget, 0}},
    {drop_stalled_player_calls_lookup_text, 1, {{-3, 0}}, {drop_stalled_player_fmt, 0}},
    {drop_stalled_player_calls_set_caption, 3, {{drop_stalled_player_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_stalled_player_calls_send_reject, 2, {{-1, 99}, {-1, 6}}, {-1, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 77}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_scaled_clock, 0, {}, {-1, 3100}},
    {drop_stalled_player_calls_find_child, 3, {{drop_stalled_player_dialog, 0}, {-3, 0}, {-3, 0}}, {drop_stalled_player_widget, 0}},
    {drop_stalled_player_calls_lookup_text, 1, {{-3, 0}}, {drop_stalled_player_fmt, 0}},
    {drop_stalled_player_calls_set_caption, 3, {{drop_stalled_player_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_stalled_player_calls_send_reject, 2, {{-1, 77}, {-1, 6}}, {-1, 0}},
    {drop_stalled_player_calls_find_player, 1, {{-1, 55}}, {drop_stalled_player_player, 0}},
    {drop_stalled_player_calls_scaled_clock, 0, {}, {-1, 940}},
    {drop_stalled_player_calls_find_child, 3, {{drop_stalled_player_dialog, 0}, {-3, 0}, {-3, 0}}, {drop_stalled_player_widget, 0}},
    {drop_stalled_player_calls_lookup_text, 1, {{-3, 0}}, {drop_stalled_player_fmt, 0}},
    {drop_stalled_player_calls_set_caption, 3, {{drop_stalled_player_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases zkvzpjmqyz.

// Reference cases, generated: set rttzqtwvxg, 10 cases. Do not edit by hand.
enum DropPlayerBuffer : int8_t { drop_player_game, drop_player_info, drop_player_mission_obj };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DropPlayerCase {
    const char* name{};
    uint32_t id{};
    uint32_t game_seat1_occupied{};
    uint32_t game_seat1_id{};
    uint32_t game_seat1_group{};
    DropPlayerRef game_seat1_info{};
    uint8_t game_seat1_status{};
    uint8_t game_seat1_index{};
    int16_t game_player_count{};
    DropPlayerRef game_mission{};
    int32_t game_match_phase{};
    uint8_t info_host{};
    DropPlayerRef game_ptr{};
    /// Index into drop_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DropPlayerCase drop_player_cases[] = {
    {"missing player", 42u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 2, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 0, 0, 0, 1},
    {"unoccupied seat", 42u, 0u, 42u, 0u, {drop_player_info, 0}, 3u, 1u, 2, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 0, 0, 1, 1},
    {"absent index 10", 42u, 1u, 42u, 0u, {drop_player_info, 0}, 3u, 10u, 2, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 0, 0, 2, 1},
    {"status 4 ignored", 42u, 1u, 42u, 0u, {drop_player_info, 0}, 4u, 1u, 2, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 0, 0, 3, 1},
    {"remote host in play migrates host", 200u, 1u, 200u, 2u, {drop_player_info, 0}, 3u, 1u, 3, {drop_player_mission_obj, 0}, 3, 1u, {drop_player_game, 0}, 0, 19, 4, 10},
    {"remote non-host in play does not migrate", 201u, 1u, 201u, 3u, {drop_player_info, 0}, 3u, 1u, 3, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 19, 18, 14, 9},
    {"local host in play keeps seat and migrates", 100u, 1u, 100u, 1u, {drop_player_info, 0}, 1u, 1u, 2, {drop_player_mission_obj, 0}, 3, 1u, {drop_player_game, 0}, 37, 13, 23, 9},
    {"computer seat in play keeps seat", 150u, 1u, 150u, 1u, {drop_player_info, 0}, 2u, 1u, 2, {drop_player_mission_obj, 0}, 3, 0u, {drop_player_game, 0}, 50, 1, 32, 7},
    {"local host in lobby removes transport player and releases colour", 100u, 1u, 100u, 1u, {drop_player_info, 0}, 1u, 1u, 2, {drop_player_mission_obj, 0}, 0, 1u, {drop_player_game, 0}, 51, 8, 39, 11},
    {"remote player in lobby clears seat and releases colour", 200u, 1u, 200u, 2u, {drop_player_info, 0}, 3u, 1u, 2, {drop_player_mission_obj, 0}, 1, 0u, {drop_player_game, 0}, 59, 7, 50, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropPlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DropPlayerChange drop_player_changes[] = {
    {drop_player_game, 9492, 0x00},
    {drop_player_game, 9496, 0xff},
    {drop_player_game, 9497, 0xff},
    {drop_player_game, 9498, 0xff},
    {drop_player_game, 9499, 0xff},
    {drop_player_game, 9504, 0x00},
    {drop_player_game, 9664, 0x00},
    {drop_player_game, 9665, 0x00},
    {drop_player_game, 9666, 0x00},
    {drop_player_game, 9667, 0x00},
    {drop_player_game, 9668, 0x00},
    {drop_player_game, 9669, 0x00},
    {drop_player_game, 9670, 0x00},
    {drop_player_game, 9671, 0x00},
    {drop_player_game, 9672, 0x00},
    {drop_player_game, 9673, 0x00},
    {drop_player_game, 9674, 0x00},
    {drop_player_game, 12392, 0x02},
    {drop_player_info, 135, 0x00},
    {drop_player_game, 9492, 0x00},
    {drop_player_game, 9496, 0xff},
    {drop_player_game, 9497, 0xff},
    {drop_player_game, 9498, 0xff},
    {drop_player_game, 9499, 0xff},
    {drop_player_game, 9504, 0x00},
    {drop_player_game, 9664, 0x00},
    {drop_player_game, 9665, 0x00},
    {drop_player_game, 9666, 0x00},
    {drop_player_game, 9667, 0x00},
    {drop_player_game, 9668, 0x00},
    {drop_player_game, 9669, 0x00},
    {drop_player_game, 9670, 0x00},
    {drop_player_game, 9671, 0x00},
    {drop_player_game, 9672, 0x00},
    {drop_player_game, 9673, 0x00},
    {drop_player_game, 9674, 0x00},
    {drop_player_game, 12392, 0x02},
    {drop_player_game, 9664, 0x00},
    {drop_player_game, 9665, 0x00},
    {drop_player_game, 9666, 0x00},
    {drop_player_game, 9667, 0x00},
    {drop_player_game, 9668, 0x00},
    {drop_player_game, 9669, 0x00},
    {drop_player_game, 9670, 0x00},
    {drop_player_game, 9671, 0x00},
    {drop_player_game, 9672, 0x00},
    {drop_player_game, 9673, 0x00},
    {drop_player_game, 9674, 0x00},
    {drop_player_game, 12392, 0x01},
    {drop_player_info, 135, 0x00},
    {drop_player_game, 12392, 0x01},
    {drop_player_game, 9492, 0x00},
    {drop_player_game, 9496, 0xff},
    {drop_player_game, 9497, 0xff},
    {drop_player_game, 9498, 0xff},
    {drop_player_game, 9499, 0xff},
    {drop_player_game, 9504, 0x00},
    {drop_player_game, 12392, 0x01},
    {drop_player_info, 135, 0x00},
    {drop_player_game, 9492, 0x00},
    {drop_player_game, 9496, 0xff},
    {drop_player_game, 9497, 0xff},
    {drop_player_game, 9498, 0xff},
    {drop_player_game, 9499, 0xff},
    {drop_player_game, 9504, 0x00},
    {drop_player_game, 12392, 0x01},
};
enum DropPlayerCalled : uint8_t { drop_player_calls_find_player, drop_player_calls_reset_alliances, drop_player_calls_clear_team, drop_player_calls_find_slot, drop_player_calls_destroy_units, drop_player_calls_set_status, drop_player_calls_remove_player, drop_player_calls_release_colour, drop_player_calls_mission_kind, drop_player_calls_submit_report, drop_player_calls_designate_host, drop_player_calls_finish_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropPlayerCall {
    DropPlayerCalled called{};
    uint8_t argument_count{};
    DropPlayerRef arguments[2]{};
    DropPlayerRef result{};
};
inline constexpr DropPlayerCall drop_player_calls[] = {
    {drop_player_calls_find_player, 1, {{-1, 42}}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 42}}, {drop_player_game, 9492}},
    {drop_player_calls_find_player, 1, {{-1, 42}}, {drop_player_game, 9492}},
    {drop_player_calls_find_player, 1, {{-1, 42}}, {drop_player_game, 9492}},
    {drop_player_calls_find_player, 1, {{-1, 200}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 200}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_set_status, 2, {{drop_player_game, 9492}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 3}},
    {drop_player_calls_submit_report, 2, {{-1, 3}, {-1, 3}}, {-1, 0}},
    {drop_player_calls_designate_host, 0, {}, {-1, 0}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 201}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 201}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_set_status, 2, {{drop_player_game, 9492}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 3}},
    {drop_player_calls_submit_report, 2, {{-1, 3}, {-1, 3}}, {-1, 0}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 100}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 100}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 3}},
    {drop_player_calls_submit_report, 2, {{-1, 3}, {-1, 3}}, {-1, 0}},
    {drop_player_calls_designate_host, 0, {}, {-1, 0}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 150}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 150}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 1}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 100}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 100}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_remove_player, 2, {{-1, 100}, {drop_player_game, 95848}}, {-1, 1}},
    {drop_player_calls_set_status, 2, {{drop_player_game, 9492}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_release_colour, 1, {{drop_player_game, 9492}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 3}},
    {drop_player_calls_submit_report, 2, {{-1, 3}, {-1, 3}}, {-1, 0}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
    {drop_player_calls_find_player, 1, {{-1, 200}}, {drop_player_game, 9492}},
    {drop_player_calls_reset_alliances, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_clear_team, 2, {{drop_player_game, 9492}, {-1, 4}}, {-1, 0}},
    {drop_player_calls_find_slot, 1, {{-1, 200}}, {-1, 1}},
    {drop_player_calls_destroy_units, 1, {{-1, 1}}, {-1, 0}},
    {drop_player_calls_set_status, 2, {{drop_player_game, 9492}, {-1, 0}}, {-1, 0}},
    {drop_player_calls_release_colour, 1, {{drop_player_game, 9492}}, {-1, 0}},
    {drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, 3}},
    {drop_player_calls_submit_report, 2, {{-1, 3}, {-1, 3}}, {-1, 0}},
    {drop_player_calls_finish_reset, 0, {}, {-1, 0}},
};
// End of reference cases rttzqtwvxg.
// clang-format on

void test_drop_stalled_player_reference_cases() {
    // Player names and expected formatted captions recorded by the reference run.
    constexpr const char* names[9] = {
        "",
        "",
        "",
        "",
        "Join",
        "Join",
        "Join",
        "Ada",
        "Bea",
    };
    constexpr const char* captions[9] = {
        "",
        "",
        "",
        "",
        "Join will be rejected in 20 seconds",
        "Join will be rejected in 1 seconds",
        "Join will be rejected in 0 seconds",
        "Ada will be rejected in -6 seconds",
        "Bea will be rejected in 52 seconds",
    };

    for (std::size_t idx = 0; idx < std::size(drop_stalled_player_cases); ++idx) {
        const auto& item = drop_stalled_player_cases[idx];
        frontend::RejectPlayer dialog{};
        dialog.window.close = item.dialog_close;
        dialog.selected = item.dialog_selected;
        const auto before_dialog = dialog;

        KingdomsPlayer player{};
        player.occupied = item.player_occupied;
        player.directplay_id = item.player_directplay_id;
        player.clock_sample = item.player_clock_sample;
        player.status = item.player_status;
        std::strncpy(player.name, names[idx], sizeof(player.name) - 1);

        KingdomsMatchSettings settings{};
        settings.multi_timeout_secs = item.settings_multi_timeout_secs;
        KingdomsWindow widget{};

        struct Harness {
            const DropStalledPlayerCase* item{};
            KingdomsPlayer* player{};
            KingdomsWindow* widget{};
            frontend::RejectPlayer* dialog{};
            std::vector<DropStalledPlayerCall> seen{};
            std::string caption{};
            std::string child_name{};
            std::string child_kind{};
            std::string lookup_key{};
            int32_t caption_style{-1};
        } h{&item, &player, &widget, &dialog};

        auto expected_result = [&](DropStalledPlayerCalled which) -> int64_t {
            for (uint32_t i = 0; i < item.call_count; ++i) {
                const auto& call = drop_stalled_player_calls[item.first_call + i];
                if (call.called == which)
                    return call.result.offset;
            }
            return 0;
        };

        const control::StallDropHooks hooks{
            .context = &h,
            .find_player = [](void* raw, uint32_t id) -> KingdomsPlayer* {
                auto& s = *static_cast<Harness*>(raw);
                const auto& first = drop_stalled_player_calls[s.item->first_call];
                const bool found = first.result.buffer == drop_stalled_player_player;
                s.seen.push_back(
                    {drop_stalled_player_calls_find_player,
                     1,
                     {{-1, static_cast<int64_t>(id)}},
                     found ? DropStalledPlayerRef{drop_stalled_player_player, 0}
                           : DropStalledPlayerRef{-1, 0}}
                );
                return found ? s.player : nullptr;
            },
            .scaled_clock = [](void* raw) -> uint32_t {
                auto& s = *static_cast<Harness*>(raw);
                int64_t val = 0;
                for (uint32_t i = 0; i < s.item->call_count; ++i) {
                    const auto& c = drop_stalled_player_calls[s.item->first_call + i];
                    if (c.called == drop_stalled_player_calls_scaled_clock)
                        val = c.result.offset;
                }
                s.seen.push_back({drop_stalled_player_calls_scaled_clock, 0, {}, {-1, val}});
                return static_cast<uint32_t>(val);
            },
            .find_child = [](void* raw,
                             frontend::RejectPlayer& dlg,
                             const char* name,
                             const char* kind) -> KingdomsWindow* {
                auto& s = *static_cast<Harness*>(raw);
                s.child_name = name ? name : "";
                s.child_kind = kind ? kind : "";
                s.seen.push_back(
                    {drop_stalled_player_calls_find_child,
                     3,
                     {{&dlg == s.dialog ? static_cast<int8_t>(drop_stalled_player_dialog)
                                        : int8_t{-1},
                       0},
                      {-3, 0},
                      {-3, 0}},
                     {drop_stalled_player_widget, 0}}
                );
                return s.widget;
            },
            .lookup_text = [](void* raw, const char* key) -> const char* {
                auto& s = *static_cast<Harness*>(raw);
                s.lookup_key = key ? key : "";
                s.seen.push_back(
                    {drop_stalled_player_calls_lookup_text,
                     1,
                     {{-3, 0}},
                     {drop_stalled_player_fmt, 0}}
                );
                return key;
            },
            .set_caption =
                [](void* raw, KingdomsWindow* w, const char* text, int32_t style) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.caption = text ? text : "";
                    s.caption_style = style;
                    s.seen.push_back(
                        {drop_stalled_player_calls_set_caption,
                         3,
                         {{w == s.widget ? static_cast<int8_t>(drop_stalled_player_widget)
                                         : int8_t{-1},
                           0},
                          {-2, 0},
                          {-1, style}},
                         {-1, 0}}
                    );
                },
            .send_reject =
                [](void* raw, uint32_t id, uint8_t reason) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back(
                        {drop_stalled_player_calls_send_reject,
                         2,
                         {{-1, static_cast<int64_t>(id)}, {-1, static_cast<int64_t>(reason)}},
                         {-1, 0}}
                    );
                },
        };
        (void)expected_result;

        control::net_drop_stalled_player(dialog, settings, hooks);

        OA_CHECK(h.seen.size() == item.call_count);
        for (std::size_t i = 0; i < h.seen.size() && i < item.call_count; ++i) {
            const auto& exp = drop_stalled_player_calls[item.first_call + i];
            const auto& got = h.seen[i];
            OA_CHECK(got.called == exp.called);
            OA_CHECK(got.argument_count == exp.argument_count);
            for (uint8_t a = 0; a < exp.argument_count; ++a) {
                OA_CHECK(got.arguments[a].buffer == exp.arguments[a].buffer);
                OA_CHECK(got.arguments[a].offset == exp.arguments[a].offset);
            }
        }
        if (item.call_count >= 5) {
            OA_CHECK(h.child_name == "Message");
            OA_CHECK(h.child_kind == "Static");
            OA_CHECK(h.lookup_key == "%s will be rejected in %d seconds");
            OA_CHECK(h.caption == captions[idx]);
            OA_CHECK(h.caption_style == 0);
        }

        auto expected_dialog = before_dialog;
        auto* exp_bytes = reinterpret_cast<uint8_t*>(&expected_dialog);
        for (uint32_t c = 0; c < item.change_count; ++c) {
            const auto& ch = drop_stalled_player_changes[item.first_change + c];
            OA_CHECK(ch.buffer == drop_stalled_player_dialog);
            exp_bytes[ch.offset] = ch.value;
        }
        OA_CHECK(std::memcmp(&dialog, &expected_dialog, sizeof(dialog)) == 0);
    }

    // Localized template replacement check.
    frontend::RejectPlayer dlg{};
    dlg.selected = 10;
    KingdomsPlayer p{};
    p.occupied = 1;
    p.directplay_id = 10;
    p.status = 3;
    p.clock_sample = 300;
    std::strcpy(p.name, "Cy");
    KingdomsMatchSettings s{};
    s.multi_timeout_secs = 30;
    std::string localized;
    KingdomsWindow msg{};

    struct Loc {
        KingdomsPlayer* p{};
        KingdomsWindow* w{};
        std::string* out{};
    } loc{&p, &msg, &localized};

    control::net_drop_stalled_player(
        dlg,
        s,
        {
            .context = &loc,
            .find_player = [](void* c, uint32_t) { return static_cast<Loc*>(c)->p; },
            .scaled_clock = [](void*) { return 1200u; },
            .find_child =
                [](void* c, frontend::RejectPlayer&, const char*, const char*) {
                    return static_cast<Loc*>(c)->w;
                },
            .lookup_text = [](void*, const char*) { return "%s wird in %d Sekunden abgelehnt"; },
            .set_caption = [](
                               void* c, KingdomsWindow*, const char* t, int32_t
                           ) { *static_cast<Loc*>(c)->out = t; },
            .send_reject = [](void*, uint32_t, uint8_t) {},
        }
    );
    OA_CHECK(localized == "Cy wird in 20 Sekunden abgelehnt");

    // Null template falls back to the built-in format.
    localized.clear();
    control::net_drop_stalled_player(
        dlg,
        s,
        {
            .context = &loc,
            .find_player = [](void* c, uint32_t) { return static_cast<Loc*>(c)->p; },
            .scaled_clock = [](void*) { return 1200u; },
            .find_child =
                [](void* c, frontend::RejectPlayer&, const char*, const char*) {
                    return static_cast<Loc*>(c)->w;
                },
            .lookup_text = [](void*, const char*) -> const char* { return nullptr; },
            .set_caption = [](
                               void* c, KingdomsWindow*, const char* t, int32_t
                           ) { *static_cast<Loc*>(c)->out = t; },
            .send_reject = [](void*, uint32_t, uint8_t) {},
        }
    );
    OA_CHECK(localized == "Cy will be rejected in 20 seconds");
}

void test_drop_player_reference_cases() {
    constexpr std::array<uint8_t, 11> allied_case4{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    constexpr std::array<uint8_t, 11> allied_case5{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    constexpr std::array<uint8_t, 11> allied_case6{
        0xff, 0xee, 0xdd, 0xcc, 0xbb, 0xaa, 0x99, 0x88, 0x77, 0x66, 0x55
    };

    for (std::size_t idx = 0; idx < std::size(drop_player_cases); ++idx) {
        const auto& item = drop_player_cases[idx];
        auto game = std::make_unique<KingdomsGame>();
        std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> infos{};

        game->players[1].occupied = item.game_seat1_occupied;
        game->players[1].directplay_id = item.game_seat1_id;
        game->players[1].group = item.game_seat1_group;
        game->players[1].status = item.game_seat1_status;
        game->players[1].index = item.game_seat1_index;
        game->player_count = static_cast<uint16_t>(item.game_player_count);
        game->match_phase = item.game_match_phase;
        infos[1].host = item.info_host;
        if (idx == 4)
            std::memcpy(game->players[1].allied, allied_case4.data(), allied_case4.size());
        else if (idx == 5)
            std::memcpy(game->players[1].allied, allied_case5.data(), allied_case5.size());
        else if (idx == 6)
            std::memcpy(game->players[1].allied, allied_case6.data(), allied_case6.size());

        auto before_game = std::make_unique<KingdomsGame>(*game);
        const auto before_infos = infos;

        struct Harness {
            const DropPlayerCase* item{};
            KingdomsGame* game{};
            std::vector<DropPlayerCall> seen{};
        } h{&item, game.get()};

        const control::DropPlayerHooks hooks{
            .context = &h,
            .find_player = [](void* raw, uint32_t id) -> KingdomsPlayer* {
                auto& s = *static_cast<Harness*>(raw);
                const auto& first = drop_player_calls[s.item->first_call];
                const bool found = first.result.buffer == drop_player_game;
                s.seen.push_back(
                    {drop_player_calls_find_player,
                     1,
                     {{-1, static_cast<int64_t>(id)}},
                     found ? DropPlayerRef{drop_player_game, 9492} : DropPlayerRef{-1, 0}}
                );
                return found ? &s.game->players[1] : nullptr;
            },
            .reset_alliances =
                [](void* raw, uint8_t full) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back(
                        {drop_player_calls_reset_alliances,
                         2,
                         {{-2, 0}, {-1, static_cast<int64_t>(full)}},
                         {-1, 0}}
                    );
                },
            .clear_team =
                [](void* raw, KingdomsPlayer& p, uint8_t team) {
                    auto& s = *static_cast<Harness*>(raw);
                    const int64_t off = reinterpret_cast<const uint8_t*>(&p) -
                                        reinterpret_cast<const uint8_t*>(s.game);
                    s.seen.push_back(
                        {drop_player_calls_clear_team,
                         2,
                         {{drop_player_game, off}, {-1, static_cast<int64_t>(team)}},
                         {-1, 0}}
                    );
                },
            .find_slot = [](void* raw, uint32_t id) -> uint8_t {
                auto& s = *static_cast<Harness*>(raw);
                s.seen.push_back(
                    {drop_player_calls_find_slot, 1, {{-1, static_cast<int64_t>(id)}}, {-1, 1}}
                );
                return 1;
            },
            .destroy_units =
                [](void* raw, uint8_t slot) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back(
                        {drop_player_calls_destroy_units,
                         1,
                         {{-1, static_cast<int64_t>(slot)}},
                         {-1, 0}}
                    );
                },
            .set_status =
                [](void* raw, KingdomsPlayer& p, uint8_t st) {
                    auto& s = *static_cast<Harness*>(raw);
                    const int64_t off = reinterpret_cast<const uint8_t*>(&p) -
                                        reinterpret_cast<const uint8_t*>(s.game);
                    s.seen.push_back(
                        {drop_player_calls_set_status,
                         2,
                         {{drop_player_game, off}, {-1, static_cast<int64_t>(st)}},
                         {-1, 0}}
                    );
                },
            .remove_player =
                [](void* raw, uint32_t id) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back(
                        {drop_player_calls_remove_player,
                         2,
                         {{-1, static_cast<int64_t>(id)}, {drop_player_game, 95848}},
                         {-1, 1}}
                    );
                },
            .release_colour =
                [](void* raw, KingdomsPlayer& p) {
                    auto& s = *static_cast<Harness*>(raw);
                    const int64_t off = reinterpret_cast<const uint8_t*>(&p) -
                                        reinterpret_cast<const uint8_t*>(s.game);
                    s.seen.push_back(
                        {drop_player_calls_release_colour, 1, {{drop_player_game, off}}, {-1, 0}}
                    );
                },
            .mission_kind = [](void* raw) -> int32_t {
                auto& s = *static_cast<Harness*>(raw);
                int64_t val = 3;
                for (uint32_t i = 0; i < s.item->call_count; ++i) {
                    const auto& c = drop_player_calls[s.item->first_call + i];
                    if (c.called == drop_player_calls_mission_kind)
                        val = c.result.offset;
                }
                s.seen.push_back({drop_player_calls_mission_kind, 1, {{-1, 0}}, {-1, val}});
                return static_cast<int32_t>(val);
            },
            .submit_report =
                [](void* raw, int32_t event, uint8_t routes) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back(
                        {drop_player_calls_submit_report,
                         2,
                         {{-1, static_cast<int64_t>(event)}, {-1, static_cast<int64_t>(routes)}},
                         {-1, 0}}
                    );
                },
            .designate_host =
                [](void* raw) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back({drop_player_calls_designate_host, 0, {}, {-1, 0}});
                },
            .finish_reset =
                [](void* raw) {
                    auto& s = *static_cast<Harness*>(raw);
                    s.seen.push_back({drop_player_calls_finish_reset, 0, {}, {-1, 0}});
                },
        };

        control::net_drop_player(*game, infos, item.id, hooks);

        OA_CHECK(h.seen.size() == item.call_count);
        for (std::size_t i = 0; i < h.seen.size() && i < item.call_count; ++i) {
            const auto& exp = drop_player_calls[item.first_call + i];
            const auto& got = h.seen[i];
            OA_CHECK(got.called == exp.called);
            OA_CHECK(got.argument_count == exp.argument_count);
            for (uint8_t a = 0; a < exp.argument_count; ++a) {
                OA_CHECK(got.arguments[a].buffer == exp.arguments[a].buffer);
                OA_CHECK(got.arguments[a].offset == exp.arguments[a].offset);
            }
        }

        auto exp_game = std::make_unique<KingdomsGame>(*before_game);
        auto exp_infos = before_infos;
        auto* gbytes = reinterpret_cast<uint8_t*>(exp_game.get());
        auto* ibytes = reinterpret_cast<uint8_t*>(&exp_infos[1]);
        for (uint32_t c = 0; c < item.change_count; ++c) {
            const auto& ch = drop_player_changes[item.first_change + c];
            if (ch.buffer == drop_player_game)
                gbytes[ch.offset] = ch.value;
            else if (ch.buffer == drop_player_info)
                ibytes[ch.offset] = ch.value;
        }
        OA_CHECK(std::memcmp(game.get(), exp_game.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(std::memcmp(infos.data(), exp_infos.data(), sizeof(infos)) == 0);
    }
}

void test_session_notices() {
    KingdomsPlayer seat{};
    std::strcpy(seat.name, "Join");
    std::array<char, 256> buf{};

    const auto mismatch = control::format_session_notice(seat, true, buf);
    OA_CHECK(mismatch == "Join has modified his executable.  Game integrity breached.");

    const auto left = control::format_session_notice(seat, false, buf);
    OA_CHECK(left == "Player Join has disconnected");

    // Full 32-byte non-null-terminated name is bounded to sizeof(seat.name).
    std::memset(seat.name, 'A', sizeof(seat.name));
    const auto bounded = control::format_session_notice(seat, false, buf);
    OA_CHECK(bounded == "Player AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA has disconnected");

    OA_CHECK(control::format_session_notice(seat, true, {}).empty());
}

void test_poll_stall_timeout() {
    auto game = std::make_unique<KingdomsGame>();
    KingdomsNetSession net{};
    oa::kingdoms::sim::core::units::UnitEnv env{.game = game.get()};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> infos{};
    std::array<uint8_t, 64> packet{};
    records::Session session{*game, net, env, infos, packet};

    game->players[0].occupied = 1;
    game->players[0].directplay_id = 10;
    game->players[0].status = 1;
    game->players[0].index = 0;
    game->players[1].occupied = 1;
    game->players[1].directplay_id = 20;
    game->players[1].status = 3;
    game->players[1].index = 1;
    game->players[1].clock_sample = 1000;
    std::strcpy(game->players[1].name, "Join");

    std::vector<std::vector<uint8_t>> broadcasts;
    std::vector<uint32_t> dropped;

    struct Log {
        std::vector<std::vector<uint8_t>>* broadcasts{};
        std::vector<uint32_t>* dropped{};
    } log{&broadcasts, &dropped};

    session.hooks.context = &log;
    session.hooks.broadcast =
        [](void* raw, uint32_t, std::span<const uint8_t> bytes, records::Delivery) -> uint32_t {
        static_cast<Log*>(raw)->broadcasts->emplace_back(bytes.begin(), bytes.end());
        return 1;
    };
    session.hooks.drop = [](void* raw, uint32_t id) {
        static_cast<Log*>(raw)->dropped->push_back(id);
    };

    KingdomsMatchSettings settings{};
    settings.can_drop_player = 1;
    settings.multi_timeout_secs = 30;
    control::StallMonitor monitor{};

    struct UiStub {
        std::unique_ptr<frontend::RejectPlayer> dialog{};
        KingdomsWindow message_child{};
        std::string caption{};
        std::string last_key{};
        std::string child_name{};
        std::string child_kind{};
        int open_count{};
        int close_count{};
    } ui_stub{};

    const control::StallUiHooks ui{
        .context = &ui_stub,
        .find_dialog = [](void* raw) -> frontend::RejectPlayer* {
            return static_cast<UiStub*>(raw)->dialog.get();
        },
        .open_dialog = [](void* raw, uint32_t id) -> frontend::RejectPlayer* {
            auto& s = *static_cast<UiStub*>(raw);
            s.dialog = std::make_unique<frontend::RejectPlayer>();
            s.dialog->selected = id;
            s.dialog->window.close = 0;
            ++s.open_count;
            return s.dialog.get();
        },
        .find_child = [](void* raw, frontend::RejectPlayer&, const char* name, const char* kind)
            -> KingdomsWindow* {
            auto& s = *static_cast<UiStub*>(raw);
            s.child_name = name ? name : "";
            s.child_kind = kind ? kind : "";
            return &s.message_child;
        },
        .lookup_text = [](void* raw, const char* key) -> const char* {
            auto& s = *static_cast<UiStub*>(raw);
            s.last_key = key ? key : "";
            if (s.last_key == "%s will be rejected in %d seconds")
                return "Dropping %s in %d s";
            return key;
        },
        .set_caption =
            [](void* raw, KingdomsWindow* w, const char* text, int32_t) {
                auto& s = *static_cast<UiStub*>(raw);
                OA_CHECK(w == &s.message_child);
                s.caption = text ? text : "";
            },
        .close_dialog =
            [](void* raw, frontend::RejectPlayer& dlg) {
                auto& s = *static_cast<UiStub*>(raw);
                OA_CHECK(&dlg == s.dialog.get());
                s.dialog.reset();
                ++s.close_count;
            },
    };

    // Paused updates reject_clock and does not open the dialogue.
    game->pause_bit = OA_KINGDOMS_PAUSE_BIT;
    control::poll_stall_timeout(monitor, settings, session, 1200, ui);
    OA_CHECK(!ui_stub.dialog);
    OA_CHECK(monitor.reject_clock == 1200);
    game->pause_bit = 0;

    // Not yet past multi_timeout_secs (30 * 30 = 900) from reject_clock (1200).
    control::poll_stall_timeout(monitor, settings, session, 2100, ui);
    OA_CHECK(!ui_stub.dialog);
    OA_CHECK(broadcasts.empty());

    // Past multi_timeout_secs: dialogue opens, looks up text and updates Message child, no drop yet.
    control::poll_stall_timeout(monitor, settings, session, 2101, ui);
    OA_CHECK(ui_stub.dialog != nullptr);
    OA_CHECK(ui_stub.open_count == 1);
    OA_CHECK(ui_stub.child_name == "Message");
    OA_CHECK(ui_stub.child_kind == "Static");
    OA_CHECK(ui_stub.last_key == "%s will be rejected in %d seconds");
    OA_CHECK(ui_stub.caption == "Dropping Join in 14 s");
    OA_CHECK(broadcasts.empty());

    // Remote speaks again before grace expires: dialogue closes cleanly.
    game->players[1].clock_sample = 2105;
    control::poll_stall_timeout(monitor, settings, session, 2110, ui);
    OA_CHECK(!ui_stub.dialog);
    OA_CHECK(ui_stub.close_count == 1);
    OA_CHECK(broadcasts.empty());

    // Silent past (multi_timeout_secs + 20) * 30 = 1500 ticks from 2105 -> 3605: drops with reason 6.
    control::poll_stall_timeout(monitor, settings, session, 3605, ui);
    OA_CHECK(!ui_stub.dialog);
    OA_CHECK(ui_stub.open_count == 2);
    OA_CHECK(ui_stub.close_count == 2);
    OA_CHECK(ui_stub.caption == "Dropping Join in 0 s");
    OA_CHECK(broadcasts.size() == 1);
    OA_CHECK(broadcasts[0] == (std::vector<uint8_t>{0x19, 20, 0, 0, 0, 6}));
    OA_CHECK(dropped == (std::vector<uint32_t>{20}));

    // When open_dialog refuses to open (returns null), poll_stall_timeout does not dereference it.
    control::StallMonitor missing_monitor{};
    ui_stub.caption.clear();
    const control::StallUiHooks failing_ui{
        .context = &ui_stub,
        .find_dialog = [](void*) -> frontend::RejectPlayer* { return nullptr; },
        .open_dialog = [](void*, uint32_t) -> frontend::RejectPlayer* { return nullptr; },
        .find_child = ui.find_child,
        .lookup_text = ui.lookup_text,
        .set_caption = ui.set_caption,
        .close_dialog = ui.close_dialog,
    };
    game->players[1].occupied = 1;
    control::poll_stall_timeout(missing_monitor, settings, session, 1200, failing_ui);
    OA_CHECK(ui_stub.caption.empty());
    OA_CHECK(broadcasts.size() == 1);
}

void test_map_transfer_store() {
    std::random_device rng;
    const auto tag = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                     "-" + std::to_string(rng());
    const auto temp_root =
        std::filesystem::temp_directory_path() / ("oa-kingdoms-netgame-control-test-" + tag);
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);
    const auto host_dir = temp_root / "host";
    const auto guest_dir = temp_root / "guest";
    std::filesystem::create_directories(host_dir / "MAPS", ec);
    std::filesystem::create_directories(guest_dir, ec);

    std::vector<uint8_t> map_bytes(1200);
    for (std::size_t i = 0; i < map_bytes.size(); ++i)
        map_bytes[i] = static_cast<uint8_t>((i * 37u + 11u) & 0xffu);
    {
        std::ofstream out(host_dir / "MAPS" / "demo.kmp", std::ios::binary);
        out.write(
            reinterpret_cast<const char*>(map_bytes.data()),
            static_cast<std::streamsize>(map_bytes.size())
        );
    }

    auto host_game = std::make_unique<KingdomsGame>();
    auto guest_game = std::make_unique<KingdomsGame>();
    host_game->players[0].occupied = 1;
    host_game->players[0].directplay_id = 10;
    host_game->players[0].status = 1;
    host_game->players[0].index = 0;
    host_game->players[1].occupied = 1;
    host_game->players[1].directplay_id = 20;
    host_game->players[1].status = 3;
    host_game->players[1].index = 1;

    guest_game->players[0].occupied = 1;
    guest_game->players[0].directplay_id = 20;
    guest_game->players[0].status = 1;
    guest_game->players[0].index = 0;
    guest_game->players[1].occupied = 1;
    guest_game->players[1].directplay_id = 10;
    guest_game->players[1].status = 3;
    guest_game->players[1].index = 1;

    records::RecordSession host_delivery{*host_game};
    records::RecordSession guest_delivery{*guest_game};
    std::vector<std::vector<uint8_t>> host_out, guest_out;
    host_delivery.hooks.context = &host_out;
    host_delivery.hooks.directed = [](void* c, uint32_t, uint32_t, std::span<const uint8_t> b) {
        static_cast<std::vector<std::vector<uint8_t>>*>(c)->emplace_back(b.begin(), b.end());
        return 1u;
    };
    guest_delivery.hooks.context = &guest_out;
    guest_delivery.hooks.directed = [](void* c, uint32_t, uint32_t, std::span<const uint8_t> b) {
        static_cast<std::vector<std::vector<uint8_t>>*>(c)->emplace_back(b.begin(), b.end());
        return 1u;
    };

    records::TransferSession host_transfer{host_delivery, 0, {}, {}};
    records::TransferSession guest_transfer{guest_delivery, 0, {}, {}};
    control::MapTransferStore host_store{};
    control::MapTransferStore guest_store{};
    control::bind_map_transfer(host_transfer, host_store, nullptr, host_dir);
    control::bind_map_transfer(guest_transfer, guest_store, nullptr, guest_dir);

    OA_CHECK(
        records::net_alloc_file_request_slot(
            guest_transfer, "MAPS\\demo.kmp", guest_game->players[1]
        )
    );
    OA_CHECK(records::net_any_file_slot_pending(guest_transfer.slots) == 1);
    OA_CHECK(guest_out.size() == 1);
    OA_CHECK(guest_out[0][0] == 0x2e && guest_out[0][3] == 1);

    OA_CHECK(
        records::net_handle_file_transfer(host_transfer, guest_out[0], 1) ==
        records::TransferResult::ok
    );
    while (records::net_any_file_slot_pending(host_transfer.slots))
        records::net_service_pending_file_slots(host_transfer);
    OA_CHECK(host_out.size() == 3);

    for (const auto& chunk : host_out) {
        OA_CHECK(
            records::net_handle_file_transfer(guest_transfer, chunk, 1) ==
            records::TransferResult::ok
        );
    }
    OA_CHECK(records::net_any_file_slot_pending(guest_transfer.slots) == 0);
    OA_CHECK(records::net_lowest_file_slot_progress(guest_transfer.slots) == 100);

    std::ifstream in(guest_dir / "MAPS" / "demo.kmp", std::ios::binary);
    std::vector<uint8_t> downloaded(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
    );
    OA_CHECK(downloaded == map_bytes);

    // Path traversal, drive prefix, invalid slots and dynamic slot growth past 16.
    OA_CHECK(control::max_transfer_file_bytes == 0xffffffffu);
    OA_CHECK(host_transfer.max_file_bytes == 0xffffffffu);
    OA_CHECK(host_store.open_read(nullptr) == 0);
    OA_CHECK(host_store.open_read("") == 0);
    OA_CHECK(host_store.open_read("MAPS") == 0);
    OA_CHECK(host_store.open_read("../escape.kmp") == 0);
    OA_CHECK(host_store.open_read("MAPS\\..\\escape.kmp") == 0);
    OA_CHECK(host_store.open_read("C:\\demo.kmp") == 0);
    OA_CHECK(host_store.open_read("\\abs.kmp") == 0);
    OA_CHECK(host_store.open_read("MAPS/missing.kmp") == 0);
    OA_CHECK(host_store.size(0) == 0);
    OA_CHECK(host_store.size(99) == 0);
    std::array<uint8_t, 8> tiny{};
    OA_CHECK(host_store.read(0, tiny) == 0);
    OA_CHECK(host_store.open_write(nullptr) == 0);
    OA_CHECK(host_store.open_write("") == 0);
    OA_CHECK(host_store.open_write("../bad.kmp") == 0);
    OA_CHECK(host_store.open_write("C:drive.kmp") == 0);
    OA_CHECK(host_store.open_write("/abs.kmp") == 0);
    OA_CHECK(host_store.open_write("\\abs.kmp") == 0);
    guest_store.create_directories(nullptr);
    guest_store.create_directories("../bad");

    // Open 20 simultaneous read slots (no artificial 16-file cap) and verify slot reuse.
    std::vector<oa::kingdoms::oa_ref32> handles;
    for (std::size_t i = 0; i < 20; ++i) {
        const auto h = host_store.open_read("MAPS/demo.kmp");
        OA_CHECK(h == static_cast<oa::kingdoms::oa_ref32>(i + 1));
        handles.push_back(h);
    }
    const auto last_slot = static_cast<oa::kingdoms::oa_ref32>(handles.size());
    OA_CHECK(host_store.size(last_slot) == map_bytes.size());
    OA_CHECK(host_store.read(last_slot, {}) == 0);
    OA_CHECK(host_store.read(last_slot, tiny) == tiny.size());
    host_store.close(0);
    host_store.close(last_slot + 1);
    host_store.close(last_slot);
    OA_CHECK(host_store.size(last_slot) == 0);
    OA_CHECK(host_store.read(last_slot, tiny) == 0);
    const auto reused_last = host_store.open_read("MAPS/demo.kmp");
    OA_CHECK(reused_last == last_slot);
    for (const auto h : handles)
        host_store.close(h);

    // Open 20 simultaneous write slots and verify writes and bounds.
    std::vector<oa::kingdoms::oa_ref32> whandles;
    for (std::size_t i = 0; i < 20; ++i) {
        const auto h = guest_store.open_write("MAPS/extra.kmp");
        OA_CHECK(h == static_cast<oa::kingdoms::oa_ref32>(i + 1));
        whandles.push_back(h);
    }
    const auto wlast = static_cast<oa::kingdoms::oa_ref32>(whandles.size());
    OA_CHECK(guest_store.size(wlast) == 0);
    OA_CHECK(guest_store.read(wlast, tiny) == 0);
    const std::array<uint8_t, 4> payload{1, 2, 3, 4};
    guest_store.write(0, payload);
    guest_store.write(wlast + 1, payload);
    guest_store.write(wlast, payload);
    {
        std::ifstream check_extra(guest_dir / "MAPS" / "extra.kmp", std::ios::binary);
        std::vector<uint8_t> written(
            (std::istreambuf_iterator<char>(check_extra)), std::istreambuf_iterator<char>()
        );
        OA_CHECK(written == (std::vector<uint8_t>{1, 2, 3, 4}));
    }
    for (const auto h : whandles)
        guest_store.close(h);

    // Exact file-size boundary on loose files, AssetStore reads and writes.
    const std::vector<uint8_t> exact16(16, 0x5a);
    const std::vector<uint8_t> over17(17, 0x7b);
    {
        std::ofstream f16(host_dir / "MAPS" / "exact.kmp", std::ios::binary);
        f16.write(reinterpret_cast<const char*>(exact16.data()), 16);
        std::ofstream f17(host_dir / "MAPS" / "over.kmp", std::ios::binary);
        f17.write(reinterpret_cast<const char*>(over17.data()), 17);
    }
    control::MapTransferStore capped_loose{};
    capped_loose.configure(nullptr, host_dir, 16);
    const auto h16 = capped_loose.open_read("MAPS/exact.kmp");
    OA_CHECK(h16 != 0);
    OA_CHECK(capped_loose.size(h16) == 16);
    // Re-configuring clears previously open slots.
    capped_loose.configure(nullptr, host_dir, 16);
    OA_CHECK(capped_loose.size(h16) == 0);
    OA_CHECK(capped_loose.open_read("MAPS/over.kmp") == 0);

    // Empty root rejects writes and does not create directories; AssetStore fallback bounds.
    oa::AssetStore assets(host_dir);
    control::MapTransferStore asset_store{};
    asset_store.configure(&assets, {}, 16);
    asset_store.create_directories("SHOULD_NOT_EXIST");
    OA_CHECK(asset_store.open_write("MAPS/blocked.kmp") == 0);
    OA_CHECK(asset_store.open_read("MAPS/missing.kmp") == 0);
    OA_CHECK(asset_store.open_read("MAPS/over.kmp") == 0);
    const auto ah = asset_store.open_read("MAPS/exact.kmp");
    OA_CHECK(ah != 0);
    OA_CHECK(asset_store.size(ah) == exact16.size());
    std::vector<uint8_t> from_assets(exact16.size());
    OA_CHECK(asset_store.read(ah, from_assets) == exact16.size());
    OA_CHECK(from_assets == exact16);
    asset_store.close(ah);

    // A signed installation hides its loose files, but its map packages can still be sent.
    const auto installed = temp_root / "installed";
    std::filesystem::create_directories(installed / "Maps");
    {
        std::ofstream package(installed / "Maps" / " Far Shore.kmp", std::ios::binary);
        package.write(reinterpret_cast<const char*>(exact16.data()), 16);
    }
    constexpr char key[] = "\x30\x0c\x02\x01\x17\x02\x01\x0b\x02\x01\x02\x02\x01\x08";
    std::ofstream(installed / "Kingdoms.key", std::ios::binary).write(key, sizeof key - 1);
    oa::AssetStore installation(installed);
    (void)installation.discover(oa::kingdoms_discovery_plan());
    OA_CHECK(!installation.read_if_present("maps/ far shore.kmp"));
    control::MapTransferStore package_store{};
    package_store.configure(&installation, {}, 16);
    const auto ph = package_store.open_read("MAPS\\ far shore.KMP");
    OA_CHECK(ph != 0);
    OA_CHECK(package_store.size(ph) == exact16.size());
    OA_CHECK(package_store.open_read("MAPS\\ far shor.KMP") == 0);
    package_store.close(ph);

    // Write size cap ignores oversized buffers.
    control::MapTransferStore capped_write{};
    capped_write.configure(nullptr, guest_dir, 16);
    const auto cw = capped_write.open_write("MAPS/capped.kmp");
    OA_CHECK(cw != 0);
    capped_write.write(cw, over17);
    OA_CHECK(!std::filesystem::exists(guest_dir / "MAPS" / "capped.kmp"));
    capped_write.write(cw, exact16);
    OA_CHECK(std::filesystem::exists(guest_dir / "MAPS" / "capped.kmp"));
    capped_write.close(cw);

    std::filesystem::remove_all(temp_root, ec);
}

} // namespace

int main() {
    OA_CHECK(control::not_implemented_routines().empty());
    test_drop_stalled_player_reference_cases();
    test_drop_player_reference_cases();
    test_session_notices();
    test_poll_stall_timeout();
    test_map_transfer_store();
    return oa::test::check_exit_status();
}

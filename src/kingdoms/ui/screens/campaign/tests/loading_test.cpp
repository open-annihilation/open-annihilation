// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match progress, stage text and visible player rows on the loading panel.
#include "oa/kingdoms/ui/screens_campaign/loading.hpp"

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
namespace frontend = oa::kingdoms::ui::frontend;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsNetPlayerSetup;
using oa::kingdoms::KingdomsProgress;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::ui::screens_campaign::fill_loading;

// Reference cases, generated: set yjthhvxkjg, 14 cases. Do not edit by hand.
enum LoadRowsBuffer : int8_t {
    load_rows_screen,
    load_rows_game,
    load_rows_details,
    load_rows_percent_widget,
    load_rows_table,
    load_rows_bar,
    load_rows_player_widget
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadRowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadRowsCase {
    const char* name{};
    LoadRowsRef screen_ref{};
    uint32_t game_mission{};
    uint32_t game_present{};
    uint8_t game_status{};
    LoadRowsRef game_info{};
    uint8_t game_progress{};
    uint8_t game_player_name[4]{};
    uint8_t details_mark{};
    LoadRowsRef percent_widget_methods{};
    int32_t bar_value{};
    int32_t bar_range{};
    LoadRowsRef player_widget_methods{};
    LoadRowsRef match_slot{};
    /// Index into load_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadRowsCase load_rows_cases[] = {
    {"live",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     37u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     0,
     4,
     0,
     13},
    {"ready",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     100u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     4,
     4,
     13,
     13},
    {"absent",
     {load_rows_screen, 0},
     8u,
     0u,
     3u,
     {load_rows_details, 0},
     100u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     8,
     0,
     26,
     1},
    {"unready",
     {load_rows_screen, 0},
     8u,
     1u,
     2u,
     {load_rows_details, 0},
     100u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     8,
     0,
     27,
     1},
    {"at limit",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     101u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     8,
     4,
     28,
     13},
    {"beyond",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     102u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     12,
     3,
     41,
     13},
    {"starting",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     0u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     15,
     3,
     54,
     13},
    {"solo",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     0,
     67,
     1},
    {"skirmish",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     0,
     68,
     1},
    {"unmarked",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     0u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     0,
     69,
     1},
    {"remote computer",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     2u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     0,
     70,
     1},
    {"high mark",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     255u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     0,
     71,
     1},
    {"full byte",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     255u,
     {0u, 0u, 0u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     18,
     3,
     72,
     13},
    {"named final seat",
     {load_rows_screen, 0},
     8u,
     1u,
     3u,
     {load_rows_details, 0},
     37u,
     {69u, 118u, 97u, 0u},
     1u,
     {load_rows_table, 0},
     0,
     0,
     {load_rows_table, 0},
     {load_rows_game, 0},
     21,
     5,
     85,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadRowsChange load_rows_changes[] = {
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 121, 0x25},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 121, 0x64},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 121, 0x65},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 129, 0x65},
    {load_rows_percent_widget, 20, 0x01},
    {load_rows_bar, 20, 0x01},
    {load_rows_bar, 121, 0x25},
    {load_rows_bar, 129, 0x65},
    {load_rows_player_widget, 20, 0x01},
};

enum LoadRowsCalled : uint8_t {
    load_rows_calls_kind,
    load_rows_calls_find,
    load_rows_calls_overflow,
    load_rows_calls_grow,
    load_rows_calls_append,
    load_rows_calls_flag,
    load_rows_calls_release,
    load_rows_calls_caption,
    load_rows_calls_assign,
    load_rows_calls_colour
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadRowsCall {
    LoadRowsCalled called{};
    uint8_t argument_count{};
    LoadRowsRef arguments[5]{};
    LoadRowsRef result{};
};

inline constexpr LoadRowsCall load_rows_calls[] = {
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 2}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
    {load_rows_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_rows_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-1, 0}},
     {load_rows_player_widget, 0}},
    {load_rows_calls_caption,
     3,
     {{load_rows_player_widget, 0}, {load_rows_game, 11752}, {-1, 1}},
     {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_find,
     3,
     {{load_rows_screen, 0}, {-3, 0}, {-3, 0}},
     {load_rows_percent_widget, 0}},
    {load_rows_calls_caption, 3, {{load_rows_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {load_rows_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {load_rows_calls_find, 3, {{load_rows_screen, 0}, {-3, 0}, {-3, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_flag, 1, {{load_rows_bar, 0}}, {load_rows_bar, 0}},
    {load_rows_calls_colour,
     5,
     {{load_rows_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}},
     {-1, 0}},
};
// End of reference cases yjthhvxkjg.

// Reference cases, generated: set kjmypvpsyg, 9 cases. Do not edit by hand.
enum LoadStatusBuffer : int8_t {
    load_status_screen,
    load_status_percent_widget,
    load_status_caption_table,
    load_status_label,
    load_status_game,
    load_status_waiting,
    load_status_bar
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadStatusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadStatusCase {
    const char* name{};
    LoadStatusRef screen_ref{};
    LoadStatusRef percent_widget_methods{};
    uint8_t game_start{};
    uint8_t game_textures{};
    uint8_t game_load{};
    uint8_t game_map{};
    uint8_t game_terrain{};
    uint8_t game_map_data{};
    uint8_t game_units{};
    uint8_t game_features{};
    uint8_t game_move_info{};
    uint32_t game_mission{};
    int32_t bar_value{};
    int32_t bar_range{};
    LoadStatusRef match_slot{};
    /// Index into load_status_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_status_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadStatusCase load_status_cases[] = {
    {"waiting player",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     8u,
     37,
     100,
     {load_status_game, 0},
     0,
     1,
     0,
     13},
    {"no waiter",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     8u,
     0,
     100,
     {load_status_game, 0},
     1,
     0,
     13,
     12},
    {"solo",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     8u,
     0,
     100,
     {load_status_game, 0},
     1,
     0,
     25,
     11},
    {"map",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     100u,
     50u,
     80u,
     37u,
     0u,
     0u,
     0u,
     0u,
     0u,
     8u,
     0,
     100,
     {load_status_game, 0},
     1,
     1,
     36,
     11},
    {"terrain",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     100u,
     50u,
     80u,
     37u,
     55u,
     0u,
     0u,
     0u,
     0u,
     8u,
     0,
     100,
     {load_status_game, 0},
     2,
     1,
     47,
     11},
    {"units",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     100u,
     50u,
     80u,
     37u,
     55u,
     100u,
     71u,
     0u,
     0u,
     8u,
     0,
     100,
     {load_status_game, 0},
     3,
     1,
     58,
     11},
    {"movement",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     100u,
     100u,
     100u,
     100u,
     100u,
     100u,
     100u,
     100u,
     100u,
     8u,
     0,
     100,
     {load_status_game, 0},
     4,
     1,
     69,
     11},
    {"missing stage",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     8u,
     0,
     100,
     {load_status_game, 0},
     5,
     1,
     80,
     11},
    {"beyond",
     {load_status_screen, 0},
     {load_status_caption_table, 0},
     255u,
     255u,
     255u,
     255u,
     255u,
     255u,
     255u,
     255u,
     255u,
     8u,
     37,
     100,
     {load_status_game, 0},
     6,
     0,
     91,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadStatusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadStatusChange load_status_changes[] = {
    {load_status_bar, 121, 0x00},
    {load_status_bar, 121, 0x16},
    {load_status_bar, 121, 0x24},
    {load_status_bar, 121, 0x38},
    {load_status_bar, 121, 0x64},
    {load_status_bar, 121, 0x05},
};

enum LoadStatusCalled : uint8_t {
    load_status_calls_find,
    load_status_calls_flag,
    load_status_calls_fill,
    load_status_calls_caption,
    load_status_calls_kind,
    load_status_calls_waiting_name,
    load_status_calls_lookup
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadStatusCall {
    LoadStatusCalled called{};
    uint8_t argument_count{};
    LoadStatusRef arguments[3]{};
    LoadStatusRef result{};
};

inline constexpr LoadStatusCall load_status_calls[] = {
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_status_calls_waiting_name, 0, {}, {load_status_waiting, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {load_status_calls_waiting_name, 0, {}, {-1, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_lookup, 1, {{-3, 0}}, {load_status_label, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {load_status_calls_find, 3, {{load_status_screen, 0}, {-3, 0}, {-3, 0}}, {load_status_bar, 0}},
    {load_status_calls_flag, 1, {{load_status_bar, 0}}, {load_status_bar, 0}},
    {load_status_calls_find,
     3,
     {{load_status_screen, 0}, {-3, 0}, {-1, 0}},
     {load_status_percent_widget, 0}},
    {load_status_calls_kind, 1, {{-1, 8}}, {-1, 1}},
    {load_status_calls_caption, 3, {{load_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_status_calls_fill, 1, {{load_status_screen, 0}}, {-1, 0}},
};
// End of reference cases kjmypvpsyg.

/// Builds a named caption or bar with the visible state selected.
Widget control(std::string name, Kind kind = Kind::static_widget) {
    Widget widget;
    widget.name.length = static_cast<int32_t>(name.size());
    widget.name.text = std::move(name);
    widget.kind = kind;
    widget.state = 1;
    widget.texts.resize(2);
    widget.texts[1].alignment = 2;
    widget.texts[1].text = {5, "stale"};
    widget.enabled = 1;
    return widget;
}

/// Checks active and inactive captions without changing the panel.
void check_caption(const Widget& widget, std::string_view expected) {
    OA_CHECK(widget.texts[1].text.text == expected);
    OA_CHECK(widget.texts[1].text.length == static_cast<int32_t>(expected.size()));
    OA_CHECK(widget.texts[1].alignment == 2);
    OA_CHECK(widget.texts[0].text.text.empty());
}

/// Supplies the mission and resolves the setup references used by the active match.
struct Session {
    int32_t kind = 3;
    std::array<KingdomsNetPlayerSetup, 11> setups{};
    const char* waiting{};
    const char* label{"Label"};
    std::vector<oa_ref32> missions{};
    std::vector<oa_ref32> requested{};
    std::vector<std::string> labels{};
    std::vector<LoadStatusCalled> calls{};

    frontend::DialogHooks hooks() {
        frontend::DialogHooks h{};
        h.context = this;
        h.mission_kind = [](void* context, oa_ref32 mission) {
            auto& self = *static_cast<Session*>(context);
            self.calls.push_back(load_status_calls_kind);
            self.missions.push_back(mission);
            return self.kind;
        };
        h.load_mark = [](void* context, oa_ref32 info) {
            auto& self = *static_cast<Session*>(context);
            self.requested.push_back(info);
            return self.setups.at(info).role;
        };
        h.lookup = [](void* context, const char* key) {
            auto& self = *static_cast<Session*>(context);
            self.calls.push_back(load_status_calls_lookup);
            self.labels.emplace_back(key);
            return self.label;
        };
        h.waiting_name = [](void* context) {
            auto& self = *static_cast<Session*>(context);
            self.calls.push_back(load_status_calls_waiting_name);
            return self.waiting;
        };
        return h;
    }
};

/// Checks the last seat, including progress at and beyond the bar limit.
void live_rows() {
    constexpr std::string_view captions[] = {
        "37%", "100%", "", "", "101%", "102%", "0%", "", "", "", "", "", "255%", "37%"
    };
    constexpr bool asked_for_mark[] = {
        true, true, false, false, true, true, true, false, false, true, true, true, true, true
    };
    std::size_t index{};
    for (const auto& item : load_rows_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->mission = item.game_mission;
        auto& last = game->players[9];
        last.occupied = item.game_present;
        last.status = item.game_status;
        last.player_info = static_cast<oa_ref32>(item.game_info.buffer);
        last.load_state = item.game_progress;
        std::memcpy(last.name, item.game_player_name, sizeof item.game_player_name);
        const auto& kind = load_rows_calls[item.first_call];
        OA_CHECK(kind.called == load_rows_calls_kind);
        Session owner;
        owner.kind = static_cast<int32_t>(kind.result.offset);
        owner.setups[load_rows_details].role = item.details_mark;
        Widget root;
        root.children = {control("PlayerPercent0"), control("PlayerProgress0", Kind::progress)};
        if (last.name[0])
            root.children.push_back(control("PlayerName0"));
        fill_loading(root, "Bay", *game, {}, owner.hooks());
        OA_CHECK(owner.missions.size() == 1);
        OA_CHECK(owner.missions.at(0) == kind.arguments[0].offset);
        OA_CHECK(owner.requested.size() == static_cast<std::size_t>(asked_for_mark[index]));
        if (asked_for_mark[index])
            OA_CHECK(owner.requested.at(0) == load_rows_details);
        const auto& percent = root.children[0];
        const auto& progress = root.children[1];
        KingdomsWindow label{}, name{};
        KingdomsProgress bar{};
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = load_rows_changes[item.first_change + i];
            if (change.buffer == load_rows_percent_widget)
                std::memcpy(reinterpret_cast<uint8_t*>(&label) + change.offset, &change.value, 1);
            else if (change.buffer == load_rows_player_widget)
                std::memcpy(reinterpret_cast<uint8_t*>(&name) + change.offset, &change.value, 1);
            else {
                OA_CHECK(change.buffer == load_rows_bar);
                std::memcpy(reinterpret_cast<uint8_t*>(&bar) + change.offset, &change.value, 1);
            }
        }
        OA_CHECK(percent.enabled == label.enabled);
        OA_CHECK(progress.enabled == bar.window.enabled);
        OA_CHECK(progress.range == bar.range);
        OA_CHECK(progress.value == bar.value);
        check_caption(percent, captions[index++]);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = load_rows_calls[item.first_call + i];
            if (call.called == load_rows_calls_caption) {
                if (call.arguments[0].buffer == load_rows_player_widget) {
                    OA_CHECK(root.children.at(2).enabled == name.enabled);
                    check_caption(root.children.at(2), "Eva");
                } else {
                    OA_CHECK(call.arguments[0].buffer == load_rows_percent_widget);
                    OA_CHECK(percent.enabled == 1);
                }
            }
            if (call.called == load_rows_calls_colour) {
                OA_CHECK(progress.colour.kind == 3);
                for (unsigned channel = 0; channel < 4; ++channel)
                    OA_CHECK(
                        progress.colour.component[channel] == call.arguments[channel + 1].offset
                    );
            }
        }
    }
}

/// Checks each stage, the weighted percentage and the waiting player's name.
void status_text() {
    struct Text {
        std::string_view label, status, percent, waiting;
    };

    constexpr Text captions[] = {
        {"LOAD_UNITLIST", "Label", "0%", "Label Ada"},
        {"LOAD_UNITLIST", "Label", "0%", ""},
        {"LOAD_UNITLIST", "Label", "0%", ""},
        {"LOAD_MAP", "Label:  37%", "22%", ""},
        {"LOAD_TERRAIN", "Label:  55%", "36%", ""},
        {"LOAD_UNITS", "Label:  71%", "56%", ""},
        {"LOAD_MOVEINFO", "Label:  100%", "100%", ""},
        {"LOAD_MOVEINFO", "Label:  9%", "5%", ""},
        {"LOAD_MOVEINFO", "Label:  255%", "255%", ""}
    };
    std::size_t index{};
    for (const auto& item : load_status_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->mission = item.game_mission;
        game->start_percent = item.game_start;
        game->load_percent = item.game_load;
        frontend::LoadStageMarks stages{
            item.game_textures,
            item.game_map,
            item.game_terrain,
            item.game_map_data,
            item.game_units,
            item.game_features,
            item.game_move_info
        };
        Session owner;
        std::vector<LoadStatusCalled> expected;
        std::vector<oa_ref32> missions;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = load_status_calls[item.first_call + i];
            switch (call.called) {
            case load_status_calls_kind:
                owner.kind = static_cast<int32_t>(call.result.offset);
                missions.push_back(static_cast<oa_ref32>(call.arguments[0].offset));
                expected.push_back(call.called);
                break;
            case load_status_calls_waiting_name:
                owner.waiting = call.result.buffer == load_status_waiting ? "Ada" : nullptr;
                expected.push_back(call.called);
                break;
            case load_status_calls_lookup:
                expected.push_back(call.called);
                break;
            case load_status_calls_fill:
                // The row fill starts by looking up the same mission.
                missions.push_back(item.game_mission);
                expected.push_back(load_status_calls_kind);
                break;
            default:
                break;
            }
        }
        Widget root;
        root.children = {
            control("LoadMap"),
            control("LoadText"),
            control("Percent"),
            control("MainProgress", Kind::progress),
            control("Multiplayer"),
            control("AnimatedControl")
        };
        root.children[3].value = item.bar_value;
        fill_loading(root, "Bay", *game, stages, owner.hooks());
        OA_CHECK(owner.calls == expected);
        OA_CHECK(owner.missions == missions);
        const auto& text = captions[index++];
        OA_CHECK(owner.labels.at(0) == text.label);
        if (!text.waiting.empty())
            OA_CHECK(owner.labels.at(1) == "UNIT_LIST_WAIT");
        const auto& controls = root.children;
        check_caption(controls[0], "Bay");
        check_caption(controls[1], text.status);
        check_caption(controls[2], text.percent);
        check_caption(controls[4], text.waiting);
        check_caption(controls[5], "stale");
        KingdomsProgress bar{};
        bar.value = item.bar_value;
        bar.range = item.bar_range;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = load_status_changes[item.first_change + i];
            OA_CHECK(change.buffer == load_status_bar);
            std::memcpy(reinterpret_cast<uint8_t*>(&bar) + change.offset, &change.value, 1);
        }
        OA_CHECK(controls[3].range == bar.range && controls[3].value == bar.value);
        OA_CHECK(controls[3].colour.kind == 3);
        OA_CHECK(controls[3].colour.component[0] == 13 && controls[3].colour.component[1] == 14);
        OA_CHECK(controls[3].colour.component[2] == 240 && controls[3].colour.component[3] == 75);
    }
}

/// Filters by the setup reference, including holes between players. The panel has seven rows.
void roster() {
    Widget root;
    for (int i = 0; i < 7; ++i) {
        const auto n = std::to_string(i);
        root.children.push_back(control("PlayerName" + n));
        root.children.push_back(control("PlayerPercent" + n));
        root.children.push_back(control("PlayerProgress" + n, Kind::progress));
    }
    root.children.push_back(control("Multiplayer"));
    Session owner;
    auto game = std::make_unique<KingdomsGame>();
    for (unsigned i = 0; i < 10; ++i) {
        auto& seat = game->players[i];
        seat.occupied = 1;
        seat.status = 3;
        seat.name[0] = static_cast<char>('A' + i);
        seat.player_info = 10 - i;
        seat.load_state = 37;
        owner.setups[10 - i].role = 1;
    }
    game->local_seat = 1;
    game->players[1].status = 1;
    game->players[2].occupied = 0;
    owner.setups[7].role = 2;
    game->players[9].load_state = 100;
    fill_loading(root, "Bay", *game, {}, owner.hooks());
    OA_CHECK(owner.requested == std::vector<oa_ref32>({10, 7, 6, 5, 4, 3, 2, 1}));
    OA_CHECK(root.children.size() == 22);
    check_caption(root.children.back(), "B");
    constexpr std::string_view names[] = {"A", "E", "F", "G", "H", "I", "J"};
    for (unsigned i = 0; i < 7; ++i) {
        check_caption(root.children[3 * i], names[i]);
        check_caption(root.children[3 * i + 1], i == 6 ? "100%" : "37%");
        OA_CHECK(root.children[3 * i].enabled == 1 && root.children[3 * i + 1].enabled == 1);
        const auto& bar = root.children[3 * i + 2];
        OA_CHECK(bar.enabled == 1 && bar.range == 101);
        OA_CHECK(bar.value == (i == 6 ? 100 : 37));
    }
    owner.kind = 1;
    owner.requested.clear();
    fill_loading(root, "Bay", *game, {}, owner.hooks());
    OA_CHECK(owner.requested.empty());
    check_caption(root.children.back(), "");
    for (unsigned i = 0; i < 21; ++i) {
        const auto& child = root.children[i];
        OA_CHECK(child.enabled == 0);
        if (child.kind == Kind::progress)
            OA_CHECK(child.value == 0);
        else
            check_caption(child, "");
    }
}

/// Handles missing or mismatched controls without exposing a previous row's text.
void incomplete_panel() {
    Widget root;
    root.children = {
        control("PlayerName0"),
        control("PlayerProgress0", Kind::progress),
        control("PlayerPercent0", Kind::button),
        control("PlayerName1"),
        control("PlayerProgress1", Kind::progress),
        control("PlayerPercent1"),
        control("PlayerProgress2"),
        control("PlayerName2")
    };
    auto& rows = root.children;
    rows[3].state = 2;
    rows[5].state = -1;
    rows[7].state = 0;
    auto game = std::make_unique<KingdomsGame>();
    Session owner;
    owner.setups[1].role = 1;
    for (unsigned i = 0; i < 3; ++i) {
        auto& player = game->players[i];
        player.occupied = 1;
        player.status = 3;
        player.player_info = 1;
    }
    auto& players = game->players;
    std::memset(players[0].name, 'a', sizeof players[0].name);
    players[0].load_state = 37;
    players[1].load_state = 102;
    std::memcpy(players[2].name, "Bo", 3);
    fill_loading(root, "Bay", *game, {}, owner.hooks());
    check_caption(rows[0], std::string(31, 'a'));
    OA_CHECK(players[0].name[31] == 'a');
    OA_CHECK(rows[1].value == 37 && rows[4].value == 0);
    OA_CHECK(rows[2].enabled == 0 && rows[6].enabled == 0);
    OA_CHECK(rows[3].texts[1].text.text == "stale");
    OA_CHECK(rows[5].texts[1].text.text == "stale");
    OA_CHECK(rows[7].texts[0].text.text == "Bo");
}
} // namespace

int main() {
    live_rows();
    status_text();
    {
        auto game = std::make_unique<KingdomsGame>();
        Session owner;
        owner.kind = 1;
        owner.label = "Preparing the landscape for the mission";
        Widget root;
        root.children = {control("LoadText")};
        frontend::LoadStageMarks stages{};
        stages.map = 100;
        fill_loading(root, "Bay", *game, stages, owner.hooks());
        check_caption(root.children.front(), "Preparing the landscape for the mission:  100%");
    }
    roster();
    incomplete_panel();
    return oa::test::check_exit_status();
}

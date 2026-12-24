// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Result panels, score rows, campaign progress and every shipped result control.
#include "oa/kingdoms/ui/screens_endgame.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/app/finish.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::screens_endgame;
namespace screens = frontend::screens;
namespace video = media::video;
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;
using namespace std::string_view_literals;

// Reference cases, generated: set ywxpzvjvzk, 14 cases. Do not edit by hand.
enum ScoreBuffer : int8_t { score_panel, score_game, score_info, score_widget, score_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScoreCase {
    ScoreRef self{};
    uint8_t panel_final_win{};
    int32_t panel_mission{};
    uint16_t game_flags{};
    uint8_t game_launch{};
    uint32_t game_prefix{};
    int32_t game_early{};
    ScoreRef game_first{};
    uint8_t game_local{};
    ScoreRef game_info{};
    int32_t game_units{};
    int16_t game_kills{};
    int16_t game_losses{};
    uint32_t game_ticks{};
    int32_t game_score{};
    int32_t game_skip{};
    uint8_t info_side{};
    uint8_t info_colour{};
    ScoreRef widget_table{};
    ScoreRef match_ref{};
    uint32_t launch_text{};
    bool launch_text_written{};
    uint32_t launch_text_after{};
    /// Index into score_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into score_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScoreCase score_cases[] = {
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     42,
     {score_info, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     107999u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     0,
     1,
     0,
     47},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     108000u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     1,
     1,
     47,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     1799u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     2,
     1,
     78,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     1800u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     3,
     1,
     109,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     29u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     4,
     1,
     140,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     30u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     5,
     1,
     171,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     17,
     -3,
     8,
     111690u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     6,
     1,
     202,
     31},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     7u,
     {score_info, 0},
     17,
     -3,
     8,
     4294967295u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     7,
     1,
     233,
     31},
    {{score_panel, 0},
     0u,
     0,
     4u,
     0u,
     6386241u,
     0,
     {-1, 0},
     2u,
     {score_info, 0},
     17,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     8,
     0,
     264,
     16},
    {{score_panel, 0},
     1u,
     0,
     4u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     0,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     8,
     0,
     280,
     15},
    {{score_panel, 0},
     0u,
     0,
     0u,
     1u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     0,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     8,
     0,
     295,
     17},
    {{score_panel, 0},
     0u,
     0,
     0u,
     2u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     0,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     88u,
     false,
     0,
     8,
     0,
     312,
     17},
    {{score_panel, 0},
     0u,
     0,
     0u,
     2u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     0,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     8,
     0,
     329,
     16},
    {{score_panel, 0},
     0u,
     0,
     0u,
     0u,
     6386241u,
     0,
     {-1, 0},
     0u,
     {score_info, 0},
     0,
     -3,
     8,
     0u,
     -21,
     30,
     1u,
     5u,
     {score_methods, 0},
     {score_game, 0},
     0u,
     false,
     0,
     8,
     0,
     345,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScoreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScoreChange score_changes[] = {
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
    {score_widget, 20, 0x01},
};

enum ScoreCalled : uint8_t {
    score_calls_lock,
    score_calls_acquire,
    score_calls_release,
    score_calls_find,
    score_calls_mode,
    score_calls_logo,
    score_calls_image,
    score_calls_caption,
    score_calls_online,
    score_calls_help
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScoreCall {
    ScoreCalled called{};
    uint8_t argument_count{};
    ScoreRef arguments[4]{};
    ScoreRef result{};
};

inline constexpr ScoreCall score_calls[] = {
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 9304}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_logo, 4, {{-3, 0}, {-2, 0}, {-1, 7}, {-1, 18}}, {-1, 42}},
    {score_calls_image, 3, {{score_widget, 0}, {-1, 1}, {-1, 42}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {score_game, 11208}, {-1, 1}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_widget, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_caption, 3, {{score_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {score_calls_online, 0, {}, {-1, 0}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {score_calls_online, 0, {}, {-1, 1}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {score_calls_online, 0, {}, {-1, 0}},
    {score_calls_help, 2, {{score_widget, 0}, {-3, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_acquire, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-2, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_find, 3, {{score_panel, 0}, {-3, 0}, {-3, 0}}, {score_widget, 0}},
    {score_calls_mode, 1, {{-1, 0}}, {-1, 0}},
    {score_calls_lock, 0, {}, {-1, 0}},
    {score_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases ywxpzvjvzk.

// Reference cases, generated: set vnhhvsxtpt, 10 cases. Do not edit by hand.
enum OutcomeBuffer : int8_t {
    outcome_panel,
    outcome_game,
    outcome_info,
    outcome_book,
    outcome_title,
    outcome_player
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutcomeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OutcomeCase {
    OutcomeRef self{};
    uint16_t game_flags{};
    OutcomeRef game_info{};
    uint8_t game_seat{};
    uint8_t info_side{};
    int32_t book_mark{};
    OutcomeRef book_title{};
    OutcomeRef match_ref{};
    OutcomeRef player_ref{};
    OutcomeRef result{};
    /// Index into outcome_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into outcome_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OutcomeCase outcome_cases[] = {
    {{outcome_panel, 0},
     0u,
     {outcome_info, 0},
     2u,
     1u,
     0,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     0,
     10,
     0,
     5},
    {{outcome_panel, 0},
     4u,
     {outcome_info, 0},
     2u,
     1u,
     0,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     10,
     10,
     5,
     6},
    {{outcome_panel, 0},
     4u,
     {outcome_info, 0},
     2u,
     1u,
     4,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     20,
     10,
     11,
     11},
    {{outcome_panel, 0},
     2u,
     {outcome_info, 0},
     2u,
     1u,
     4,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     30,
     10,
     22,
     8},
    {{outcome_panel, 0},
     2u,
     {outcome_info, 0},
     2u,
     1u,
     4,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     40,
     10,
     30,
     10},
    {{outcome_panel, 0},
     4u,
     {outcome_info, 0},
     2u,
     1u,
     4,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     50,
     10,
     40,
     13},
    {{outcome_panel, 0},
     4u,
     {outcome_info, 0},
     2u,
     1u,
     4,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     60,
     10,
     53,
     19},
    {{outcome_panel, 0},
     0u,
     {outcome_info, 0},
     2u,
     1u,
     2,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     70,
     11,
     72,
     14},
    {{outcome_panel, 0},
     0u,
     {outcome_info, 0},
     2u,
     1u,
     3,
     {outcome_title, 0},
     {outcome_game, 0},
     {outcome_player, 0},
     {outcome_panel, 0},
     81,
     11,
     86,
     15},
    {{outcome_panel, 0},
     4u,
     {outcome_info, 0},
     2u,
     1u,
     0,
     {outcome_title, 0},
     {outcome_game, 0},
     {-1, 0},
     {outcome_panel, 0},
     92,
     11,
     101,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OutcomeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OutcomeChange outcome_changes[] = {
    {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},
    {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x00}, {outcome_panel, 154, 0x00},
    {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x00},
    {outcome_panel, 158, 0x00}, {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},
    {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x00},
    {outcome_panel, 154, 0x00}, {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00},
    {outcome_panel, 157, 0x00}, {outcome_panel, 158, 0x00}, {outcome_panel, 0, 0x10},
    {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},
    {outcome_panel, 153, 0x04}, {outcome_panel, 154, 0x00}, {outcome_panel, 155, 0x00},
    {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x01}, {outcome_panel, 158, 0x00},
    {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},
    {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x04}, {outcome_panel, 154, 0x00},
    {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x00},
    {outcome_panel, 158, 0x01}, {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},
    {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x03},
    {outcome_panel, 154, 0x00}, {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00},
    {outcome_panel, 157, 0x00}, {outcome_panel, 158, 0x00}, {outcome_panel, 0, 0x10},
    {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},
    {outcome_panel, 153, 0x01}, {outcome_panel, 154, 0x00}, {outcome_panel, 155, 0x00},
    {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x00}, {outcome_panel, 158, 0x00},
    {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},
    {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x03}, {outcome_panel, 154, 0x00},
    {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x00},
    {outcome_panel, 158, 0x00}, {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},
    {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x03},
    {outcome_panel, 154, 0x00}, {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00},
    {outcome_panel, 157, 0x00}, {outcome_panel, 158, 0x00}, {outcome_book, 32, 0x04},
    {outcome_panel, 0, 0x10},   {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},
    {outcome_panel, 3, 0x00},   {outcome_panel, 153, 0x03}, {outcome_panel, 154, 0x00},
    {outcome_panel, 155, 0x00}, {outcome_panel, 156, 0x00}, {outcome_panel, 157, 0x00},
    {outcome_panel, 158, 0x00}, {outcome_book, 32, 0x04},   {outcome_panel, 0, 0x10},
    {outcome_panel, 1, 0x06},   {outcome_panel, 2, 0xdf},   {outcome_panel, 3, 0x00},
    {outcome_panel, 153, 0xff}, {outcome_panel, 154, 0xff}, {outcome_panel, 155, 0xff},
    {outcome_panel, 156, 0x7f}, {outcome_panel, 157, 0x00}, {outcome_panel, 158, 0x00},
    {outcome_book, 35, 0x80},
};

enum OutcomeCalled : uint8_t {
    outcome_calls_build,
    outcome_calls_phase,
    outcome_calls_mode,
    outcome_calls_movie,
    outcome_calls_play,
    outcome_calls_submit,
    outcome_calls_number,
    outcome_calls_count,
    outcome_calls_book,
    outcome_calls_directory,
    outcome_calls_path,
    outcome_calls_save,
    outcome_calls_fill
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OutcomeCall {
    OutcomeCalled called{};
    uint8_t argument_count{};
    OutcomeRef arguments[5]{};
    OutcomeRef result{};
};

inline constexpr OutcomeCall outcome_calls[] = {
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_movie, 2, {{-1, 0}, {-1, 8}}, {-1, 0}},
    {outcome_calls_play, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 4}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 4}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 4}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 4}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_movie, 2, {{-1, 0}, {-1, 8}}, {-1, 0}},
    {outcome_calls_play, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_movie, 2, {{-1, 0}, {-1, 8}}, {-1, 0}},
    {outcome_calls_play, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_directory, 1, {{-2, 0}}, {-1, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_path, 5, {{-1, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_save, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_directory, 1, {{-2, 0}}, {-1, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_path, 5, {{-1, 0}, {-2, 0}, {-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_save, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 3}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 5}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_directory, 1, {{-2, 0}}, {-1, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_path, 5, {{-1, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_save, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_build, 1, {{outcome_panel, 0}}, {-1, 0}},
    {outcome_calls_phase, 1, {{-1, 0}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_movie, 2, {{-1, 0}, {-1, 8}}, {-1, 0}},
    {outcome_calls_play, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_submit, 3, {{outcome_panel, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {outcome_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 2147483647}},
    {outcome_calls_number, 1, {{-1, 0}}, {-1, 2147483647}},
    {outcome_calls_count, 1, {{-1, 0}}, {-1, 31}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_directory, 1, {{-2, 0}}, {-1, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_book, 1, {{-3, 0}}, {outcome_book, 0}},
    {outcome_calls_path, 5, {{-1, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_save, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {outcome_calls_fill, 1, {{outcome_panel, 0}}, {-1, 0}},
};
// End of reference cases vnhhvsxtpt.

// Reference cases, generated: set hwvthphnpt, 17 cases. Do not edit by hand.
enum ClickBuffer : int8_t { click_panel, click_game, click_next, click_notice, click_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClickCase {
    const char* name{};
    ClickRef self{};
    ClickRef message{};
    uint8_t panel_final_win{};
    int32_t panel_mission{};
    uint16_t game_flags{};
    uint8_t game_launch{};
    ClickRef notice_sender{};
    uint8_t session_active{};
    int32_t session_kind{};
    uint8_t session_side{};
    uint32_t session_token{};
    ClickRef match_ref{};
    ClickRef service{};
    uint32_t service_flags{};
    bool service_flags_written{};
    uint32_t service_flags_after{};
    /// Index into click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClickCase click_cases[] = {
    {"ignored", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,        {click_game, 0},  {click_session, 0}, 0u, false, 0,  0,  0,       0,  2},
    {"menu", {click_panel, 0}, {click_notice, 0},  0u, 7,     4u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,     {click_game, 0},  {click_session, 0}, 0u, false, 0,  0,  1,       2,  5},
    {"replay", {click_panel, 0}, {click_notice, 0},  0u, 7,     2u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,       {click_game, 0},  {click_session, 0}, 0u, false, 0,  1,  1,       7,  4},
    {"advance", {click_panel, 0}, {click_notice, 0},  0u, 7,     6u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,        {click_game, 0},  {click_session, 0}, 0u, false, 0,  2,  1,       11, 5},
    {"credits", {click_panel, 0}, {click_notice, 0},  1u, 7,     4u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,        {click_game, 0},  {click_session, 0}, 0u, false, 0,  3,  1,       16, 9},
    {"interrupted",
     {click_panel, 0},
     {click_notice, 0},
     1u,
     7,
     4u,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     0u,
     {click_game, 0},
     {click_session, 0},
     0u,
     false,
     0,
     4,
     1,
     25,
     7},
    {"room", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,     {click_game, 0},  {click_session, 0}, 0u, false, 0,  5,  1,       32, 5},
    {"select", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 2u, {-1, 0}, 0u, 0, 0u,
     0u,       {click_game, 0},  {click_session, 0}, 0u, false, 0,  6,  1,       37, 7},
    {"leave", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 1u, {-1, 0}, 0u, 0, 0u,
     0u,      {click_game, 0},  {click_session, 0}, 0u, false, 0,  7,  1,       44, 6},
    {"unknown", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,        {click_game, 0},  {click_session, 0}, 0u, false, 0,  8,  1,       50, 3},
    {"failed", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 0u, {-1, 0}, 0u, 0, 0u,
     0u,       {click_game, 0},  {click_session, 0}, 0u, false, 0,  9,  1,       53, 3},
    {"no_list", {click_panel, 0}, {click_notice, 0},  0u, 7,     0u, 2u, {-1, 0}, 0u, 0, 0u,
     0u,        {click_game, 0},  {click_session, 0}, 0u, false, 0,  10, 1,       56, 6},
    {"logout", {click_panel, 0}, {click_notice, 0},  0u, 0,     0u, 0u, {-1, 0}, 1u, 1, 5u,
     18u,      {click_game, 0},  {click_session, 0}, 0u, false, 0,  11, 2,       62, 8},
    {"console", {click_panel, 0}, {click_notice, 0},  0u, 0,     0u, 0u, {-1, 0}, 1u, 2, 5u,
     18u,       {click_game, 0},  {click_session, 0}, 0u, false, 0,  13, 2,       70, 8},
    {"shields", {click_panel, 0}, {click_notice, 0},  0u,     0,     0u, 0u, {-1, 0}, 1u, 2, 5u,
     18u,       {click_game, 0},  {click_session, 0}, 66303u, false, 0,  15, 2,       78, 8},
    {"zero", {click_panel, 0}, {click_notice, 0},  0u, 0,     0u, 0u, {-1, 0}, 1u, 2, 5u,
     18u,    {click_game, 0},  {click_session, 0}, 1u, false, 0,  17, 2,       86, 8},
    {"room_failure",
     {click_panel, 0},
     {click_notice, 0},
     0u,
     7,
     0u,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     0u,
     {click_game, 0},
     {click_session, 0},
     0u,
     false,
     0,
     19,
     1,
     94,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClickChange click_changes[] = {
    {click_panel, 23, 0x01},   {click_panel, 23, 0x01},   {click_panel, 23, 0x01},
    {click_panel, 23, 0x01},   {click_panel, 23, 0x01},   {click_panel, 23, 0x01},
    {click_panel, 23, 0x01},   {click_panel, 23, 0x01},   {click_panel, 23, 0x01},
    {click_panel, 23, 0x01},   {click_panel, 23, 0x01},   {click_panel, 23, 0x01},
    {click_session, 61, 0x00}, {click_panel, 23, 0x01},   {click_session, 61, 0x00},
    {click_panel, 23, 0x01},   {click_session, 61, 0x00}, {click_panel, 23, 0x01},
    {click_session, 61, 0x00}, {click_panel, 23, 0x01},
};

enum ClickCalled : uint8_t {
    click_calls_named,
    click_calls_clear,
    click_calls_allocate,
    click_calls_menu,
    click_calls_prepare,
    click_calls_mode,
    click_calls_play,
    click_calls_replay,
    click_calls_next,
    click_calls_room,
    click_calls_online,
    click_calls_leave,
    click_calls_select,
    click_calls_post,
    click_calls_logout,
    click_calls_update,
    click_calls_console,
    click_calls_shields
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClickCall {
    ClickCalled called{};
    uint8_t argument_count{};
    ClickRef arguments[3]{};
    ClickRef result{};
};

inline constexpr ClickCall click_calls[] = {
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 153}}, {click_next, 0}},
    {click_calls_menu, 3, {{click_next, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {click_calls_prepare, 1, {{click_next, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {click_calls_replay, 2, {{click_panel, 0}, {-1, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {click_calls_allocate, 1, {{-1, 158}}, {click_next, 0}},
    {click_calls_next, 2, {{click_next, 0}, {-1, 1}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_allocate, 1, {{-1, 153}}, {click_next, 0}},
    {click_calls_menu, 3, {{click_next, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {click_calls_prepare, 1, {{click_next, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 1}},
    {click_calls_play, 2, {{-1, 0}, {-3, 0}}, {-1, 2}},
    {click_calls_allocate, 1, {{-1, 153}}, {click_next, 0}},
    {click_calls_menu, 3, {{click_next, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {click_calls_prepare, 1, {{click_next, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {click_calls_allocate, 1, {{-1, 436}}, {click_next, 0}},
    {click_calls_room, 3, {{click_next, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 333}}, {click_next, 0}},
    {click_calls_select, 1, {{click_next, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 0}},
    {click_calls_leave, 1, {{-1, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 4}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 153}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 333}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 1}},
    {click_calls_post, 2, {{-1, 18}, {-2, 0}}, {-1, 0}},
    {click_calls_logout, 0, {}, {-1, 0}},
    {click_calls_update, 0, {}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 1}},
    {click_calls_post, 2, {{-1, 18}, {-2, 0}}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 537}}, {click_next, 0}},
    {click_calls_console, 3, {{click_next, 0}, {click_session, 5}, {-1, 1}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 1}},
    {click_calls_post, 2, {{-1, 18}, {-2, 0}}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 288}}, {click_next, 0}},
    {click_calls_shields, 2, {{click_next, 0}, {-1, 33025}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {click_calls_clear, 0, {}, {-1, 0}},
    {click_calls_online, 0, {}, {-1, 1}},
    {click_calls_post, 2, {{-1, 18}, {-2, 0}}, {-1, 0}},
    {click_calls_allocate, 1, {{-1, 288}}, {click_next, 0}},
    {click_calls_shields, 2, {{click_next, 0}, {-1, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {click_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {click_calls_mode, 1, {{-1, 0}}, {-1, 2}},
    {click_calls_allocate, 1, {{-1, 436}}, {-1, 0}},
};
// End of reference cases hwvthphnpt.

// Reference cases, generated: set hzmxtwpxhg, 1 case. Do not edit by hand.
enum LeaveBuffer : int8_t { leave_panel, leave_game, leave_next, leave_notice, leave_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LeaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LeaveCase {
    LeaveRef self{};
    LeaveRef message{};
    uint16_t game_flags{};
    uint8_t game_launch{};
    LeaveRef notice_sender{};
    int32_t session_kind{};
    LeaveRef match_ref{};
    LeaveRef service{};
    uint32_t service_flags{};
    uint32_t lobbied{};
    bool service_flags_written{};
    uint32_t service_flags_after{};
    bool lobbied_written{};
    uint32_t lobbied_after{};
    /// Index into leave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LeaveCase leave_cases[] = {
    {{leave_panel, 0},
     {leave_notice, 0},
     0u,
     0u,
     {-1, 0},
     2,
     {leave_game, 0},
     {leave_session, 0},
     513u,
     1u,
     false,
     0,
     false,
     0,
     0,
     2,
     0,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LeaveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LeaveChange leave_changes[] = {
    {leave_panel, 23, 0x01},
    {leave_game, 106388, 0x02},
};

enum LeaveCalled : uint8_t {
    leave_calls_named,
    leave_calls_hold,
    leave_calls_restore,
    leave_calls_online,
    leave_calls_allocate,
    leave_calls_shields,
    leave_calls_apply
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LeaveCall {
    LeaveCalled called{};
    uint8_t argument_count{};
    LeaveRef arguments[2]{};
    LeaveRef result{};
};

inline constexpr LeaveCall leave_calls[] = {
    {leave_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {leave_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {leave_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {leave_calls_restore, 0, {}, {-1, 0}},
    {leave_calls_online, 0, {}, {-1, 0}},
    {leave_calls_allocate, 1, {{-1, 288}}, {leave_next, 0}},
    {leave_calls_shields, 2, {{leave_next, 0}, {-1, 256}}, {-1, 0}},
    {leave_calls_apply, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases hzmxtwpxhg.

// Reference cases, generated: set yqmyyxkwyq, 2 cases. Do not edit by hand.
enum RetryBuffer : int8_t { retry_panel, retry_game, retry_next, retry_notice, retry_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RetryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RetryCase {
    const char* name{};
    RetryRef self{};
    RetryRef message{};
    uint8_t panel_final_win{};
    int32_t panel_mission{};
    uint16_t game_flags{};
    uint8_t game_launch{};
    uint32_t game_mission{};
    RetryRef notice_sender{};
    uint8_t session_active{};
    int32_t session_kind{};
    uint8_t session_side{};
    uint32_t session_token{};
    RetryRef match_ref{};
    RetryRef service{};
    uint32_t service_flags{};
    bool service_flags_written{};
    uint32_t service_flags_after{};
    /// Index into retry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into retry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RetryCase retry_cases[] = {
    {"reread_7", {retry_panel, 0}, {retry_notice, 0},  0u, 7,     2u, 0u, 4369u, {-1, 0}, 0u, 0, 0u,
     0u,         {retry_game, 0},  {retry_session, 0}, 0u, false, 0,  0,  3,     0,       7},
    {"reread_40",
     {retry_panel, 0},
     {retry_notice, 0},
     0u,
     7,
     2u,
     0u,
     4369u,
     {-1, 0},
     0u,
     0,
     0u,
     0u,
     {retry_game, 0},
     {retry_session, 0},
     0u,
     false,
     0,
     3,
     3,
     7,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RetryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RetryChange retry_changes[] = {
    {retry_panel, 23, 0x01},
    {retry_game, 95708, 0x22},
    {retry_game, 95709, 0x22},
    {retry_panel, 23, 0x01},
    {retry_game, 95708, 0x22},
    {retry_game, 95709, 0x22},
};

enum RetryCalled : uint8_t {
    retry_calls_named,
    retry_calls_mode,
    retry_calls_select,
    retry_calls_number,
    retry_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RetryCall {
    RetryCalled called{};
    uint8_t argument_count{};
    RetryRef arguments[2]{};
    RetryRef result{};
};

inline constexpr RetryCall retry_calls[] = {
    {retry_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {retry_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {retry_calls_mode, 1, {{-1, 4369}}, {-1, 1}},
    {retry_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {retry_calls_number, 1, {{-1, 8738}}, {-1, 7}},
    {retry_calls_select, 2, {{-1, 8738}, {-1, 7}}, {-1, 0}},
    {retry_calls_play, 1, {{-1, 1}}, {-1, 0}},
    {retry_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {retry_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {retry_calls_mode, 1, {{-1, 4369}}, {-1, 1}},
    {retry_calls_select, 2, {{-1, 4369}, {-1, 7}}, {-1, 0}},
    {retry_calls_number, 1, {{-1, 8738}}, {-1, 40}},
    {retry_calls_select, 2, {{-1, 8738}, {-1, 40}}, {-1, 0}},
    {retry_calls_play, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases yqmyyxkwyq.

template <size_t N, size_t M>
void copy_literal(char (&dest)[N], const char (&source)[M]) {
    static_assert(M <= N);
    std::memcpy(dest, source, M);
}

struct Fixture {
    static constexpr oa_ref32 root_ref = 70000;
    KingdomsGame game{};
    sim::scenario::mission_state::Mission mission{};
    gui::DesktopRecords desktop{};
    screens::ScreenMenuState menu{};
    screens::ScreenHooks screens{};
    frontend::LeaveMatchScratch scratch{};
    frontend::BattleLeaveHooks lobby{};
    video::CampaignMovieHooks movies{};
    video::SideMovieHooks replay{};
    netgame::lobby::BattleMenuState room{};
    netgame::lobby::BattleMenuHooks room_hooks{};
    Results state{game, mission, desktop, menu, screens, scratch, lobby, replay, room, room_hooks};
    std::vector<oa_ref32> selections{};
    int32_t reread{};
    ResultPanel result{};
    frontend::LobbyBookNode book{};
    KingdomsPlayerInfo info{};
    screens::HelpPrefix main_page{};
    screens::SessionView session{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};
    std::array<uint8_t, 65536> bytes{};
    oa_ref32 used{4};
    std::vector<std::string> names{""};
    std::vector<std::string> types{""};
    std::vector<std::string> texts{};
    std::vector<int> styles{};
    std::vector<oa_ref32> controls{};
    std::vector<uint32_t> allocations{};
    std::vector<std::string> effects{};
    std::vector<std::string> lookups{};
    std::vector<std::string> paths{};
    std::vector<int32_t> selected{};
    std::string title{"Expansion.tdf"};
    std::string directory{};
    std::string file{};
    std::string sequence{};
    int32_t frame{};
    int32_t count{};
    int32_t movie_result{};
    uint8_t online{};
    bool fail{};
    int locks{};
    int holds{};
    int constructions{};
    const Widget* root{};
    oa_ref32 banner{};
    oa_ref32 parent{};

    static Fixture& from(void* context) { return *static_cast<Fixture*>(context); }

    oa_ref32 allocate(uint32_t size) {
        const auto ref = used;
        if (size > bytes.size() - used)
            std::abort();
        used += size;
        return ref;
    }

    gui::ToolkitAccess access() { return {desktop.store, desktop.hooks}; }

    KingdomsWindow& at(oa_ref32 ref) { return *access().resolve<KingdomsWindow>(ref); }

    KingdomsWindow& add(KingdomsWindow& owner, const std::string& name, const std::string& type) {
        const auto ref = allocate(sizeof(KingdomsWindow));
        auto& w = *new (bytes.data() + ref) KingdomsWindow{};
        controls.push_back(ref);
        w.name = static_cast<oa_ref32>(names.size());
        names.push_back(name);
        types.push_back(type);
        w.enabled = type == "GroupBox" ? 0 : 1;
        w.help_text = -1;
        w.state_count = 2;
        w.frame_begin = allocate(8);
        w.frame_cap = w.frame_end = w.frame_begin + 8;
        w.text_begin = allocate(8);
        w.text_cap = w.text_end = w.text_begin + 8;
        std::memset(bytes.data() + w.frame_begin, 0xff, 8);
        std::memset(bytes.data() + w.text_begin, 0xff, 8);
        access().insert_child(&owner, &w, -1);
        return w;
    }

    void bind(KingdomsWindow& parent_window, const Widget& widget) {
        for (const auto& child : widget.children) {
            auto& control =
                add(parent_window,
                    child.name.text,
                    child.kind == Kind::button      ? "Button"
                    : child.kind == Kind::group_box ? "GroupBox"
                                                    : "Static");
            control.enabled = static_cast<uint8_t>(child.enabled);
            control.parent = access().reference(&parent_window);
            control.state_index = child.state;
            bind(control, child);
        }
    }

    void make_controls(KingdomsWindow& panel) {
        if (root) {
            bind(panel, *root);
            return;
        }
        add(panel, "Proceed", "Button");
        add(panel, "MainMenu", "Button");
        for (int i = 0; i < 8; ++i) {
            auto& row = add(panel, std::to_string(i), "GroupBox");
            for (const auto* name :
                 {"Logo", "PlayerName", "UnitsBuilt", "Kills", "Losses", "Time", "Score"})
                add(row, name, "Static");
        }
    }

    KingdomsWindow& child(const char* name, KingdomsWindow* owner = nullptr) {
        auto* window = gui::toolkit_ops::window_find_named(
            owner ? owner : &result.panel.window, name, nullptr, access()
        );
        if (!window)
            std::abort();
        return *window;
    }

    std::string help() {
        const auto id = child("Proceed").help_text;
        return id < 0 ? "" : texts.at(static_cast<size_t>(id));
    }

    Fixture() {
        game.mission = 32;
        game.match_phase = 9;
        mission.header.kind = 2;
        state.panel_calls = 72;
        screens.menu_calls = 85;
        menu.service = 40;
        scratch.words[0] = 77;
        scratch.tail = 3;
        copy_literal(game.sides[1].nameprefix, "Ara");
        copy_literal(mission.strings[8], "ending.bik");
        desktop.store.context = this;
        desktop.store.bytes = [](void* c, oa_ref32 ref) {
            return ref == root_ref ? reinterpret_cast<uint8_t*>(&from(c).result.panel.window)
                                   : &from(c).bytes.at(ref);
        };
        desktop.store.reference_of = [](void* c, const void* ptr) {
            if (ptr == &from(c).result.panel.window)
                return root_ref;
            return static_cast<oa_ref32>(static_cast<const uint8_t*>(ptr) - from(c).bytes.data());
        };
        desktop.store.allocate = [](void* c, uint32_t size) { return from(c).allocate(size); };
        desktop.store.release = [](void*, oa_ref32) {};
        desktop.store.name_text = [](void* c, oa_ref32 ref) {
            return from(c).names.at(ref).data();
        };
        desktop.hooks.context = this;
        desktop.hooks.play_sound = [](void*, int32_t) {};
        desktop.hooks.notify = [](void* ctx, oa_ref32 target, const gui::WindowNotify* event) {
            auto& f = from(ctx);
            OA_CHECK(target == root_ref && event->code == 1);
            video_play_end_movie(f.result, *event, f.state);
        };
        desktop.hooks.desktop_remove = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == from(c).banner);
        };
        desktop.hooks.is_class = [](void* c, oa_ref32 ref, const char* type) {
            auto& f = from(c);
            auto id = f.at(ref).name;
            f.lookups.push_back(f.names.at(id));
            return f.types.at(id) == type;
        };
        desktop.hooks.create_text = [](void* c, const char* text, int32_t style) {
            auto& f = from(c);
            f.texts.emplace_back(text);
            f.styles.push_back(style);
            return static_cast<int32_t>(f.texts.size() - 1);
        };
        desktop.hooks.release_text = [](void*, int32_t) {};
        desktop.hooks.add_image = [](void*, int32_t image) { OA_CHECK(image == 42); };
        state.hooks.context = this;
        state.hooks.player_info = [](void* c, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            OA_CHECK(ref == 81);
            return from(c).info;
        };
        state.hooks.image =
            [](void* c, const char* name, const char* seq, int32_t frame, int32_t flags) {
                OA_CHECK(name == "teamlogos.gaf"sv);
                OA_CHECK(flags == 18);
                from(c).sequence = seq;
                from(c).frame = frame;
                return 42;
            };
        state.hooks.mission_count = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 32);
            return from(c).count;
        };
        state.hooks.book = [](void* c) -> frontend::LobbyBookNode& { return from(c).book; };
        state.hooks.make_directory = [](void* c, const char* path) { from(c).directory = path; };
        state.hooks.save_summary =
            [](void* c, const char* dir, const char* name, const char* desc, int32_t id) {
                OA_CHECK(from(c).directory == dir);
                OA_CHECK(desc == "No Description"sv && id == 0);
                from(c).file = name;
            };
        state.hooks.open_book = [](void* c, oa_ref32 ref, int32_t advance) {
            OA_CHECK(ref != 0 && advance == 1);
            from(c).effects.emplace_back("book");
        };
        state.hooks.leave_session = [](void* c, KingdomsGame& match) {
            OA_CHECK(&match == &from(c).game);
            from(c).effects.emplace_back("leave");
        };
        movies.context = this;
        movies.play = [](void* c, const char* path) {
            from(c).effects.emplace_back(path ? path : "");
            return from(c).movie_result;
        };
        movies.mode = [](void* c, oa_ref32) { return from(c).mission.header.kind; };
        movies.side = [](void*, oa_ref32) -> uint8_t { return 1; };
        movies.slot = [](void*, oa_ref32, int32_t) -> const char* { return nullptr; };
        replay.campaign = &movies;
        replay.context = this;
        replay.select_mission = [](void* c, oa_ref32 ref, int32_t number) {
            OA_CHECK(ref == 32);
            from(c).selected.push_back(number);
        };
        replay.mission_number = [](void* c, oa_ref32) { return from(c).selected.back(); };
        bind_screens();
        bind_lobby();
        room_hooks.context = this;
        room_hooks.desktop = desktop;
        room_hooks.screens = screens;
        room_hooks.menu_calls = 86;
        room_hooks.init_strings = [](void*, oa_ref32 block) { return block; };
        room_hooks.fill_options =
            [](void* c, netgame::lobby::BattleRoomMenu& page, std::iostream&) {
                auto& f = from(c);
                OA_CHECK(f.room.current == &page && f.room.active_lists == &page.lists);
                OA_CHECK(page.mode == 0 && page.list_live == 0 && page.panel.window.calls == 86);
                OA_CHECK(page.strings != 0 && page.lists.head != 0 && page.lists.nil != 0);
                OA_CHECK(f.paths.back() == "guis\\BattleMenuSingle.gui");
                f.effects.emplace_back("room");
            };
    }

    void bind_screens() {
        screens.context = this;
        screens.construct_panel = [](void* c, KingdomsWindow& w) {
            ++from(c).constructions;
            w = {};
        };
        screens.file_size = [](void* c, const char* path) -> uint32_t {
            from(c).paths.emplace_back(path);
            return 100;
        };
        screens.take_bytes = [](void* c, uint32_t size) -> oa_ref32 {
            auto& f = from(c);
            if (size != 4 && size != 100)
                f.allocations.push_back(size);
            if (size == 4)
                ++f.holds;
            return f.fail ? 0 : f.allocate(size);
        };
        screens.bytes_of = [](void* c, oa_ref32 ref) {
            return reinterpret_cast<char*>(&from(c).bytes.at(ref));
        };
        screens.read_file = [](void* c, const char* path, oa_ref32, uint32_t, uint32_t) {
            OA_CHECK(from(c).paths.back() == path);
        };
        screens.make_stream = [](void*, uint32_t) -> oa_ref32 { return 17; };
        screens.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        screens.finish_stream = [](void*, oa_ref32) {};
        screens.destroy_stream = [](void*, oa_ref32, int32_t) {};
        screens.release_bytes = [](void*, oa_ref32) {};
        screens.prepare_load = [](void*, oa_ref32, int32_t*) {};
        screens.load_panel = [](void* c, KingdomsWindow& w, oa_ref32) {
            if (&w == &from(c).result.panel.window)
                from(c).make_controls(w);
        };
        screens.build_widget = [](void* c, oa_ref32, oa_ref32& widget) { widget = from(c).banner; };
        screens.find_child =
            [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        screens.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        screens.text_lock = [](void*) -> oa_ref32 { return 11; };
        screens.text_acquire = [](void* c, oa_ref32 lock) {
            OA_CHECK(lock == 11);
            ++from(c).locks;
        };
        screens.text_release = [](void* c, oa_ref32 lock) {
            OA_CHECK(lock == 11);
            --from(c).locks;
        };
        screens.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) {
            return "enter#Proceed#esc#MainMenu";
        };
        screens.reserve_text = [](void* c, KingdomsStringObject& text, uint32_t n, int32_t) {
            text.characters = from(c).allocate(n + 1);
            return true;
        };
        screens.text_of = [](void* c, const KingdomsStringObject& text) {
            if (&text == &from(c).book.node.book.name)
                return from(c).title.data();
            return reinterpret_cast<char*>(&from(c).bytes.at(text.characters));
        };
        screens.release_caption = [](void*, const char*) {};
        screens.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        screens.apply_cursor = [](void*, oa_ref32) {};
        screens.free_object = [](void*, oa_ref32) {};
        screens.cursors = [](void* c) -> std::span<const oa_ref32> { return from(c).cursors; };
        screens.cursor.context = this;
        screens.cursor.interface.context = this;
        screens.cursor.interface.acquire = [](void* c) -> KingdomsUi& { return from(c).ui; };
        screens.cursor.interface.release = [](void*) {};
        screens.cursor.acquire = [](void* c) -> KingdomsDrawPrefix& { return from(c).draw; };
        screens.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        screens.cursor.cursor = [](void*, KingdomsUi&) { return 7; };
        screens.cursor.select = [](void*, oa_ref32) {};
        screens.cursor.release = [](void*) {};
        screens.make_menu = [](void* c, uint32_t size) -> screens::HelpPrefix* {
            from(c).allocations.push_back(size);
            return from(c).fail ? nullptr : &from(c).main_page;
        };
        screens.choose_skirmish = [](void* c, screens::HelpPrefix& page) {
            OA_CHECK(page.window.calls == 85);
            from(c).effects.emplace_back("menu");
        };
        screens.windows.context = this;
        screens.windows.panel = [](void* c, const char* name, const char*) {
            OA_CHECK(name == "InGameDesktop"sv);
            return &from(c).at(from(c).parent);
        };
        screens.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        screens.view_size = [](void*) { return frontend::profiles::ViewSize{640, 480}; };
    }

    void bind_lobby() {
        screens.launched_online = [](void* c) { return from(c).online; };
        screens.session = [](void* c, oa_ref32 ref) -> screens::SessionView& {
            OA_CHECK(ref == 40);
            return from(c).session;
        };
        screens.post_identity = [](void* c, uint32_t token, const uint8_t* identity) {
            OA_CHECK(token == 18 && identity[0] == 9 && identity[36] == 6);
            OA_CHECK(from(c).session.active == 1);
            from(c).effects.emplace_back("post");
        };
        screens.logout = [](void* c) { from(c).effects.emplace_back("logout"); };
        screens.open_update_console = [](void* c) { from(c).effects.emplace_back("update"); };
        screens.war_console = [](void* c, oa_ref32 page, uint8_t side, uint8_t high, int32_t flag) {
            OA_CHECK(page && side == 5 && high == 0 && flag == 1);
            from(c).effects.emplace_back("console");
        };
        screens.show_shields = [](void* c, oa_ref32 page, uint32_t word) {
            OA_CHECK(page != 0);
            from(c).effects.push_back(std::to_string(word));
        };
        auto& play = lobby.play;
        play.context = this;
        play.store.context = this;
        play.store.allocate = screens.take_bytes;
        play.store.bytes = desktop.store.bytes;
        play.open_file = [](void* c, const char* path, int32_t, int32_t, int32_t) {
            from(c).effects.emplace_back(path);
        };
        play.prepare = [](void*, int32_t) {};
        play.find_widget = [](void*, const char*, const char*) -> oa_ref32 { return 0; };
        play.read_template = [](void*, frontend::SelectGame*, KingdomsWindow*) {};
        play.lay_out = [](void*, KingdomsWindow*) {};
        play.mark_list = [](void*, frontend::SelectGame*, int32_t) {};
        play.tint_back = [](void*, int32_t, int32_t, int32_t, int32_t) {};
        play.tint_front = play.tint_back;
        play.apply_name = [](void*, frontend::SelectGame*, const char*) {};
        play.refresh_games = [](void*, frontend::SelectGame*) {};
        play.directplay_current = [](void*) -> uint8_t { return 0; };
        play.read_highlight = [](void*, const char*, char* value, int32_t) { value[0] = '1'; };
    }
};

void check_scores() {
    constexpr const char* clocks[] = {
        "00:59:59",
        "01:00:00",
        "00:00:59",
        "00:01:00",
        "00:00:00",
        "00:00:01",
        "01:02:03",
        "39768:12:56"
    };
    constexpr const char* help[] = {
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "SKIRMISH_BATTLE_ROOM",
        "REPLAY_MISSION",
        "PLAY_NEXT_MISSION",
        "PLAY_VICTORY_MOVIE",
        "GAME_LAUNCH",
        "X",
        "MULTI_GAME_SELECT",
        ""
    };
    for (size_t i = 0; i < std::size(score_cases); ++i) {
        const auto& c = score_cases[i];
        auto holder = std::make_unique<Fixture>();
        auto& f = *holder;
        f.make_controls(f.result.panel.window);
        f.game.link_flags = c.game_flags;
        f.game.local_seat = c.game_local;
        const char custom[] = {static_cast<char>(c.launch_text), 0};
        f.state.launch_text = custom;
        f.state.launch_flags = c.game_launch;
        f.result.final_win = c.panel_final_win;
        f.game.players[0].units_built = static_cast<uint32_t>(c.game_early);
        f.game.players[0].player_info = 81;
        auto& seat = f.game.players[7];
        seat.units_built = static_cast<uint32_t>(c.game_units);
        seat.kills = static_cast<uint16_t>(c.game_kills);
        seat.losses = static_cast<uint16_t>(c.game_losses);
        seat.score = static_cast<uint32_t>(c.game_score);
        seat.pos_tick = static_cast<int32_t>(c.game_ticks);
        seat.player_info = 81;
        copy_literal(seat.name, "Captain");
        f.info.side = c.info_side;
        f.info.colour = c.info_colour;
        f.game.players[8].units_built = static_cast<uint32_t>(c.game_skip);
        size_t finds = 0;
        for (const auto& call : std::span(score_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == score_calls_mode)
                f.mission.header.kind = static_cast<int32_t>(call.result.offset);
            if (call.called == score_calls_online)
                f.online = static_cast<uint8_t>(call.result.offset);
            if (call.called == score_calls_find)
                ++finds;
        }
        ui_fill_replay_score(f.result, f.state);
        OA_CHECK(f.locks == 0);
        OA_CHECK(f.lookups.size() == finds);
        OA_CHECK(f.help() == help[i]);
        OA_CHECK(f.child("MainMenu").enabled == (i == 10 || i == 11 ? 0 : 1));
        if (c.game_early) {
            auto& first = f.child("0");
            OA_CHECK(first.enabled == 1);
            const auto id = f.access().text_at(f.child("UnitsBuilt", &first), 1);
            OA_CHECK(f.texts.at(static_cast<size_t>(id)) == "42");
        }
        OA_CHECK(f.child(c.game_early ? "2" : "1").enabled == 0);
        auto& row = f.child(c.game_early ? "1" : "0");
        if (c.change_count == 0) {
            OA_CHECK(row.enabled == 0 && f.sequence.empty());
            continue;
        }
        OA_CHECK(row.enabled == score_changes[c.first_change].value);
        OA_CHECK(f.sequence == "Arateam" && f.frame == 7);
        auto& logo = f.child("Logo", &row);
        OA_CHECK(f.access().image_at(logo, 0) == -1);
        OA_CHECK(f.access().image_at(logo, 1) == 42);
        constexpr const char* names[] = {
            "PlayerName", "UnitsBuilt", "Kills", "Losses", "Time", "Score"
        };
        const char* expected[] = {"Captain", "17", "-3", "8", clocks[i], "-21"};
        for (size_t j = 0; j < 6; ++j) {
            auto& label = f.child(names[j], &row);
            for (int face : {0, 1}) {
                const auto id = static_cast<size_t>(f.access().text_at(label, face));
                OA_CHECK(f.texts.at(id) == expected[j]);
                OA_CHECK(f.styles.at(id) == (j == 0 ? 1 : 0));
            }
        }
    }
}

void check_outcomes() {
    for (const auto& c : outcome_cases) {
        auto holder = std::make_unique<Fixture>();
        auto& f = *holder;
        f.game.link_flags = c.game_flags;
        f.game.periodic_seat = c.game_seat;
        f.game.players[c.game_seat].player_info = 81;
        f.info.side = c.info_side;
        f.book.mission_total = c.book_mark;
        if (c.player_ref.buffer == outcome_player)
            f.state.player_name = "Steve";
        if (c.book_mark == 2)
            f.title = "Book of Darien.tdf";
        int builds = 0;
        bool saved = false;
        bool movie = false;
        bool victory = false;
        for (const auto& call : std::span(outcome_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case outcome_calls_build:
                ++builds;
                break;
            case outcome_calls_mode:
                f.mission.header.kind = static_cast<int32_t>(call.result.offset);
                break;
            case outcome_calls_number:
                f.mission.mission_index = static_cast<int32_t>(call.result.offset);
                break;
            case outcome_calls_count:
                f.count = static_cast<int32_t>(call.result.offset);
                break;
            case outcome_calls_movie:
                OA_CHECK(call.arguments[1].offset == 8);
                movie = true;
                break;
            case outcome_calls_submit:
                victory = call.arguments[1].buffer == -2;
                break;
            case outcome_calls_save:
                saved = true;
                break;
            default:
                break;
            }
        }
        f.result.mission = 0x55555555;
        f.result.final_win = 0x55;
        f.result.final_loss = 0x55;
        auto expected = f.result;
        auto expected_mark = c.book_mark;
        for (const auto& byte :
             std::span(outcome_changes).subspan(c.first_change, c.change_count)) {
            if (byte.buffer == outcome_book) {
                // The book buffer starts at the book, after the node's links.
                constexpr size_t mark = 32;
                const auto offset = byte.offset - mark;
                OA_CHECK(offset < sizeof expected_mark);
                if (offset < sizeof expected_mark)
                    reinterpret_cast<uint8_t*>(&expected_mark)[offset] = byte.value;
            } else if (byte.offset >= offsetof(ResultPanel, mission))
                reinterpret_cast<uint8_t*>(&expected)[byte.offset] = byte.value;
        }
        OA_CHECK(&tdf_load_campaign_outcome(f.result, f.state) == &f.result);
        OA_CHECK(f.constructions == builds);
        OA_CHECK(f.game.match_phase == 0 && f.result.panel.window.calls == 72);
        OA_CHECK(f.holds == 1 && f.locks == 0);
        OA_CHECK(f.result.panel.window.enabled == 1);
        OA_CHECK(f.paths.size() == 1);
        OA_CHECK(f.paths.at(0) == (victory ? "guis\\VictoryAra.gui" : "guis\\Defeat.gui"));
        OA_CHECK(f.result.mission == expected.mission);
        OA_CHECK(f.result.final_win == expected.final_win);
        OA_CHECK(f.result.final_loss == expected.final_loss);
        OA_CHECK(f.book.mission_total == expected_mark);
        OA_CHECK(f.effects.size() == (movie ? 1u : 0u));
        if (movie)
            OA_CHECK(f.effects.at(0) == "ending.bik");
        OA_CHECK(
            f.directory ==
            (saved ? (c.player_ref.buffer == outcome_player ? "SavedGames\\Steve" : "SavedGames\\")
                   : "")
        );
        OA_CHECK(
            f.file ==
            (saved ? (c.book_mark == 2 ? "highwater.tak" : "highwaterEXPExpansion.tdf.tak") : "")
        );
        OA_CHECK(!f.help().empty());
    }
}

void check_clicks() {
    for (const auto& c : click_cases) {
        auto holder = std::make_unique<Fixture>();
        auto& f = *holder;
        f.game.link_flags = c.game_flags;
        f.state.launch_flags = c.game_launch;
        f.result.mission = c.panel_mission;
        f.result.final_win = c.panel_final_win;
        f.session.active = c.session_active;
        f.session.kind = c.session_kind;
        f.session.token = c.session_token;
        f.session.side = c.session_side;
        f.session.identity[0] = 9;
        f.session.identity[36] = 6;
        f.menu.service_flags = c.service_flags;
        copy_literal(f.game.sides[1].name, "Aramon");
        std::vector<std::string> effects;
        std::vector<uint32_t> allocations;
        bool retry = false;
        bool room = false;
        bool cleared = false;
        bool menu = false;
        constexpr const char* movies[] = {
            "Movies\\Victory.bik", "Movies\\Credits.bik", "Movies\\PostTakCredits.bik"
        };
        size_t played = 0;
        size_t named = 0;
        std::string sender = "Static0";
        for (const auto& call : std::span(click_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case click_calls_named:
                if (call.result.offset != 0)
                    sender = named == 0 ? "MainMenu" : "Proceed";
                ++named;
                break;
            case click_calls_clear:
                cleared = true;
                break;
            case click_calls_mode:
                f.mission.header.kind = static_cast<int32_t>(call.result.offset);
                break;
            case click_calls_allocate:
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                f.fail = call.result.buffer == -1;
                break;
            case click_calls_menu:
                menu = true;
                break;
            case click_calls_prepare:
                effects.emplace_back("menu");
                break;
            case click_calls_play:
                effects.emplace_back(movies[played++]);
                f.movie_result = static_cast<int32_t>(call.result.offset);
                break;
            case click_calls_replay:
                retry = true;
                effects.emplace_back("Movies\\Aramon.bik");
                break;
            case click_calls_next:
                effects.emplace_back("book");
                break;
            case click_calls_room:
                room = true;
                effects.emplace_back("room");
                break;
            case click_calls_online:
                f.online = static_cast<uint8_t>(call.result.offset);
                break;
            case click_calls_leave:
                effects.emplace_back("leave");
                break;
            case click_calls_select:
                effects.emplace_back("SelectGame.gui");
                break;
            case click_calls_post:
                effects.emplace_back("post");
                break;
            case click_calls_logout:
                effects.emplace_back("logout");
                break;
            case click_calls_update:
                effects.emplace_back("update");
                break;
            case click_calls_console:
                effects.emplace_back("console");
                break;
            case click_calls_shields:
                effects.push_back(std::to_string(call.arguments[1].offset));
                break;
            }
        }
        f.add(f.result.panel.window, sender, "Button");
        auto expected = f.result;
        auto session = f.session;
        for (const auto& byte : std::span(click_changes).subspan(c.first_change, c.change_count)) {
            if (byte.buffer == click_session)
                reinterpret_cast<uint8_t*>(&session)[byte.offset] = byte.value;
            else
                reinterpret_cast<uint8_t*>(&expected)[byte.offset] = byte.value;
        }
        video_play_end_movie(f.result, {1, f.controls.front(), 0}, f.state);
        OA_CHECK(std::memcmp(&expected, &f.result, sizeof expected) == 0);
        OA_CHECK(std::memcmp(&session, &f.session, sizeof session) == 0);
        OA_CHECK(f.effects == effects);
        OA_CHECK(!f.selected.empty() == retry);
        OA_CHECK((f.room.current != nullptr) == room);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(f.scratch.words[0] == (cleared ? 0u : 77u));
        OA_CHECK(f.scratch.tail == (cleared ? 0 : 3));
        OA_CHECK(f.holds == (menu || room ? 1 : 0));
        if (menu)
            OA_CHECK(f.paths.at(0) == "guis\\MainMenu1.gui");
    }
}

void check_retries() {
    for (const auto& c : retry_cases) {
        auto holder = std::make_unique<Fixture>();
        auto& f = *holder;
        f.game.mission = c.game_mission;
        f.game.link_flags = c.game_flags;
        f.result.mission = c.panel_mission;
        copy_literal(f.game.sides[1].name, "Aramon");
        f.add(f.result.panel.window, "Proceed", "Button");
        std::vector<int32_t> numbers;
        std::vector<oa_ref32> refs;
        int32_t phase = -1;
        for (const auto& call : std::span(retry_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == retry_calls_mode)
                f.mission.header.kind = static_cast<int32_t>(call.result.offset);
            if (call.called == retry_calls_select || call.called == retry_calls_number)
                refs.push_back(static_cast<oa_ref32>(call.arguments[0].offset));
            if (call.called == retry_calls_select)
                numbers.push_back(static_cast<int32_t>(call.arguments[1].offset));
            if (call.called == retry_calls_number)
                f.reread = static_cast<int32_t>(call.result.offset);
            if (call.called == retry_calls_play)
                phase = static_cast<int32_t>(call.arguments[0].offset);
        }
        f.replay.select_mission = [](void* ctx, oa_ref32 ref, int32_t number) {
            auto& state = Fixture::from(ctx);
            state.selections.push_back(ref);
            state.selected.push_back(number);
            state.game.mission = 8738;
        };
        f.replay.mission_number = [](void* ctx, oa_ref32 ref) {
            auto& state = Fixture::from(ctx);
            state.selections.push_back(ref);
            return state.reread;
        };
        video_play_end_movie(f.result, {1, f.controls.front(), 0}, f.state);
        OA_CHECK(f.selections == refs && f.selected == numbers);
        OA_CHECK(f.game.match_phase == phase);
        OA_CHECK(f.result.panel.window.close == retry_changes[c.first_change].value);
    }
}

// Leaving a lobby battle and finishing one share the side selection screen.
void check_leave_for_shields() {
    for (const auto& c : leave_cases) {
        auto holder = std::make_unique<Fixture>();
        auto& f = *holder;
        f.menu.lobbied = static_cast<int32_t>(c.lobbied);
        f.menu.service_flags = c.service_flags;
        f.session.kind = c.session_kind;
        f.game.link_flags = c.game_flags;
        f.screens.widget_named = [](void*, oa_ref32, const char* name) -> uint8_t {
            return name == "ExitToMainMenu"sv;
        };
        f.screens.restore_display = [](void* ctx) {
            Fixture::from(ctx).effects.emplace_back("restore");
        };
        f.screens.apply_cursor = [](void* ctx, oa_ref32 ref) {
            OA_CHECK(ref == 0);
            Fixture::from(ctx).effects.emplace_back("apply");
        };
        screens::LeaveDialog dialog{};
        screens::ui_handle_leave_match_clicks(dialog, {}, f.game, f.menu, f.screens);
        OA_CHECK(dialog.dialog.help.window.close == leave_changes[c.first_change].value);
        OA_CHECK(f.game.link_flags == leave_changes[c.first_change + 1].value);
        std::vector<std::string> expected;
        std::vector<uint32_t> allocations;
        for (const auto& call : std::span(leave_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case leave_calls_restore:
                expected.emplace_back("restore");
                break;
            case leave_calls_allocate:
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            case leave_calls_shields:
                expected.push_back(std::to_string(call.arguments[1].offset));
                break;
            case leave_calls_apply:
                expected.emplace_back("apply");
                break;
            default:
                break;
            }
        }
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(f.effects == expected);
    }
}

void check_navigation(const Widget& root, const char* side) {
    auto holder = std::make_unique<Fixture>();
    auto& f = *holder;
    f.root = &root;
    f.info.side = 1;
    if (side) {
        f.game.link_flags = 4;
        auto& prefix = f.game.sides[1].nameprefix;
        const size_t length = std::strlen(side);
        OA_CHECK(length < sizeof prefix);
        if (length >= sizeof prefix)
            return;
        std::memcpy(prefix, side, length + 1);
    }
    for (int seat = 0; seat < 8; ++seat) {
        auto& player = f.game.players[seat];
        player.player_info = 81;
        player.units_built = static_cast<uint32_t>(seat + 1);
        std::snprintf(player.name, sizeof player.name, "Player %d", seat);
    }
    tdf_load_campaign_outcome(f.result, f.state);
    OA_CHECK(
        f.paths.front() ==
        (side ? "guis\\Victory" + std::string(side) + ".gui" : "guis\\Defeat.gui")
    );
    OA_CHECK(f.controls.size() == 74);
    OA_CHECK(f.help() == "SKIRMISH_BATTLE_ROOM");
    for (int row = 0; row < 8; ++row) {
        auto& group = f.child(std::to_string(row).c_str());
        OA_CHECK(group.enabled == 1);
        auto& label = f.child("PlayerName", &group);
        const auto handle = f.access().text_at(label, 1);
        OA_CHECK(f.texts.at(static_cast<size_t>(handle)) == "Player " + std::to_string(row));
    }
    int actions = 0;
    for (const auto ref : f.controls) {
        f.result.panel.window.close = 0;
        f.effects.clear();
        const auto name = f.names.at(f.at(ref).name);
        if (f.types.at(f.at(ref).name) == "Button") {
            const gui::WindowMessage enter{6, 13};
            OA_CHECK(
                gui::toolkit_ops::button_key_down(
                    &f.at(ref), &enter, gui::toolkit_rules::controls, f.access()
                )
            );
        } else {
            video_play_end_movie(f.result, {1, ref, 0}, f.state);
        }
        if (name == "MainMenu" || name == "Proceed") {
            ++actions;
            OA_CHECK(f.result.panel.window.close == 1);
            OA_CHECK(f.effects.size() == 1);
            OA_CHECK(f.effects.at(0) == (name == "MainMenu" ? "menu" : "room"));
        } else {
            OA_CHECK(f.result.panel.window.close == 0);
            OA_CHECK(f.effects.empty());
        }
    }
    OA_CHECK(actions == 2);
}

void check_banner(const Widget& root, bool victory) {
    auto holder = std::make_unique<Fixture>();
    auto& f = *holder;
    OA_CHECK(root.children.empty());
    f.parent = f.allocate(sizeof(KingdomsWindow));
    f.banner = f.allocate(sizeof(KingdomsWindow));
    new (f.bytes.data() + f.parent) KingdomsWindow{};
    auto& w = *new (f.bytes.data() + f.banner) KingdomsWindow{};
    w.width = root.width;
    w.height = root.height;
    hud::BattleDisplay display{};
    display.records = f.desktop;
    display.screens = f.screens;
    if (victory)
        hud::ui_hud_show_victory_text(display);
    else
        hud::ui_hud_show_defeat_text(display);
    OA_CHECK(f.paths.at(0) == (victory ? "guis\\VictoryText.gui" : "guis\\DefeatText.gui"));
    OA_CHECK(w.parent == f.parent);
    OA_CHECK(f.access().child_at(&f.at(f.parent), 0) == &w);
    OA_CHECK(display.saved_cursor != 0);
}

// Press the installed controls through the game's input queue. Opening the two
// destinations requires separate matches because each replaces the score panel.
void check_desktop(const Widget& root, const char* side) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-results");
    app::Launch launch;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.folder = oa::test::require_kingdoms_game_directory("Kingdoms results");
    launch.frame_limit = 96;
    launch.input_events = scratch / "events.json";
    launch.snapshot = scratch / "screen.ppm";
    for (int route = 0; route < (side ? 2 : 4); ++route) {
        const bool proceed = route == 1 || route == 3;
        const bool keyboard = route >= 2;
        std::ofstream events(launch.input_events);
        events << R"({"skirmish":{"side":")" << (side ? side : "Ara") << R"(","localUnits":)"
               << (side ? 1 : 0) << R"(,"enemyUnits":)" << (side ? 0 : 1)
               << R"(},"steps":[{"frame":94,"events":[)";
        int count = 0;
        auto click = [&](const Widget& control) {
            if (count++)
                events << ',';
            events << R"({"kind":"button_down","x":)" << control.x + control.width / 2 << R"(,"y":)"
                   << control.y + control.height / 2 << R"(},{"kind":"button_up"})";
        };
        const Widget* action = nullptr;
        for (const auto& child : root.children) {
            if (child.name.text == (proceed ? "Proceed" : "MainMenu"))
                action = &child;
            if (keyboard || proceed || child.kind == Kind::button)
                continue;
            click(child);
            for (const auto& label : child.children)
                click(label);
        }
        OA_CHECK(action && count == (keyboard || proceed ? 0 : 72));
        if (keyboard)
            events
                << (proceed ? R"({"kind":"key_down","scancode":40,"keycode":13})"
                            : R"({"kind":"key_down","scancode":41,"keycode":27})");
        else if (action)
            click(*action);
        events << "]}]}";
        events.close();
        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        const auto result = app::run(launch);
        std::cout.rdbuf(previous);
        OA_CHECK(result == 0);
        const auto log = report.str();
        const auto screen = side ? "guis/Victory" + std::string(side) + ".gui" : "guis/Defeat.gui";
        OA_CHECK(
            log.find(side ? "guis/VictoryText.gui" : "guis/DefeatText.gui") != std::string::npos
        );
        std::istringstream lines(log);
        std::string line;
        bool opened = false;
        while (std::getline(lines, line))
            if (oa::formats::tdf::compare_nocase(line.c_str(), ("Opened " + screen).c_str()) == 0)
                opened = true;
        OA_CHECK(opened);
        OA_CHECK((log.find("guis/MainMenu1.gui") != std::string::npos) == !proceed);
        OA_CHECK((log.find("guis/BattleMenuSingle.gui") != std::string::npos) == proceed);
        OA_CHECK((log.find("Opened the skirmish room.") != std::string::npos) == proceed);
        OA_CHECK(std::filesystem::exists(launch.snapshot));
        std::filesystem::remove(launch.snapshot);
    }
    std::filesystem::remove_all(scratch);
}

/// Three bytes per pixel after the header of the headless picture.
std::string picture(const app::Launch& launch, std::string_view input) {
    if (!launch.input_events.empty())
        std::ofstream(launch.input_events) << input;
    std::filesystem::remove(launch.snapshot);
    const int result = app::run(launch);
    OA_CHECK(result == 0);
    std::ifstream file(launch.snapshot, std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    constexpr std::string_view header = "P6\n640 480\n255\n";
    OA_CHECK(bytes.starts_with(header));
    OA_CHECK(bytes.size() == header.size() + 640 * 480 * 3);
    return bytes.substr(header.size());
}

/// Reads a rectangle independently of the controls used to draw it.
std::string region(const std::string& frame, int x, int y, int width, int height) {
    std::string area;
    for (int row = y; row < y + height; ++row)
        area.append(frame, static_cast<size_t>(row * 640 + x) * 3, static_cast<size_t>(width) * 3);
    return area;
}

int first_white(const std::string& frame, int x, int y, int width, int height) {
    for (int column = x; column < x + width; ++column)
        for (int row = y; row < y + height; ++row)
            if (frame.compare(static_cast<size_t>(row * 640 + column) * 3, 3, "\xff\xff\xff") == 0)
                return column;
    return -1;
}

void check_presentation(oa::AssetStore& store) {
    const auto scratch = oa::test::make_scratch_directory("kingdoms-finish");
    app::Launch launch;
    launch.folder = oa::test::require_kingdoms_game_directory("Kingdoms results");
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.frame_limit = 96;
    launch.input_events = scratch / "events.json";
    launch.snapshot = scratch / "frame.ppm";
    const auto clean = picture(launch, R"({"steps":[]})");
    const auto returned = picture(
        launch,
        R"({"menu":"mainmenu","skirmish":{"side":"Ara","localUnits":0,"enemyUnits":1},)"
        R"("steps":[{"frame":94,"events":[{"kind":"button_down","x":88,"y":432},{"kind":"button_up"}]}]})"
    );
    OA_CHECK(returned == clean);

    const std::string defeat =
        R"({"skirmish":{"side":"Ara","localUnits":0,"enemyUnits":1,"tick":1320,"players":[)"
        R"({"name":"Player","side":"Ara","colour":0,"built":1,"kills":0,"losses":1,"ticks":1170,"score":0},)"
        R"({"name":"AI Stephen","side":"Tar","colour":1,"built":3,"kills":0,"losses":0,"ticks":1320,"score":0}]},)"
        R"("steps":[{"frame":94,"events":[)";
    const std::string close = "]}]}";
    // The frozen field and defeat banner remain until the finish clock has passed.
    launch.frame_limit = 1;
    const auto first = picture(launch, defeat + close);
    launch.frame_limit = 92;
    const auto waiting = picture(launch, defeat + close);
    OA_CHECK(waiting == first);
    launch.frame_limit = 93;
    const auto rest = picture(launch, defeat + close);
    OA_CHECK(region(waiting, 106, 70, 131, 20) != region(rest, 106, 70, 131, 20));
    OA_CHECK(first_white(rest, 106, 70, 131, 20) == 106);
    launch.frame_limit = 96;
    const auto hover =
        picture(launch, defeat + R"({"kind":"pointer_move","x":552,"y":432})" + close);
    OA_CHECK(region(rest, 209, 454, 221, 25) != region(hover, 209, 454, 221, 25));
    OA_CHECK(first_white(hover, 209, 454, 221, 25) == 258);
    const auto changed = picture(
        launch,
        R"({"skirmish":{"side":"Ara","localUnits":0,"enemyUnits":1,"tick":2700,"players":[)"
        R"({"name":"West","side":"Ara","colour":0,"built":7,"kills":2,"losses":7,"ticks":2600,"score":41},)"
        R"({"name":"East","side":"Ver","colour":1,"built":3,"kills":7,"losses":2,"ticks":2700,"score":72}]},"steps":[]})"
    );
    for (int x : {106, 239, 314, 376, 438, 500})
        OA_CHECK(region(rest, x, 70, 60, 20) != region(changed, x, 70, 60, 20));

    // Exercise both room exits after starting from the earlier menu.
    const std::string earlier = R"({"menu":"mainmenu",)" + defeat.substr(1);
    const auto proceed = earlier + R"({"kind":"button_down","x":552,"y":432},{"kind":"button_up"})";
    const auto room = picture(launch, proceed + close);
    // The room opens its names as pressed buttons, whose words stand one dot further right.
    OA_CHECK(first_white(room, 70, 61, 125, 20) == 71);
    OA_CHECK(first_white(room, 70, 83, 125, 20) == 71);
    OA_CHECK(first_white(room, 216, 275, 339, 22) == 216);
    for (int row = 1; row < 5; ++row)
        OA_CHECK(first_white(room, 216, 275 + row * 22, 339, 22) >= 216);
    const auto options =
        proceed + R"(,{"kind":"button_down","x":500,"y":434},{"kind":"button_up"})";
    const auto dialog = picture(launch, options + close);
    OA_CHECK(region(room, 150, 130, 340, 180) != region(dialog, 150, 130, 340, 180));
    const std::string escape = R"(,{"kind":"key_down","scancode":41,"keycode":27})";
    const auto cancelled = picture(launch, options + escape + close);
    OA_CHECK(region(room, 64, 61, 510, 320) == region(cancelled, 64, 61, 510, 320));
    OA_CHECK(picture(launch, proceed + escape + close) == clean);
    // The pointer stays on the button that left the room; a fresh start has it in the corner.
    const auto left = picture(
        launch, proceed + R"(,{"kind":"button_down","x":78,"y":432},{"kind":"button_up"})" + close
    );
    OA_CHECK(region(left, 100, 0, 540, 480) == region(clean, 100, 0, 540, 480));
    OA_CHECK(region(left, 0, 30, 100, 400) == region(clean, 0, 30, 100, 400));
    OA_CHECK(region(left, 78, 432, 16, 24) != region(clean, 78, 432, 16, 24));

    // Use a match owner's records directly, with references that are not seat numbers.
    launch.input_events.clear();
    auto game = std::make_unique<KingdomsGame>();
    sim::scenario::mission_state::Mission mission{};
    mission.header.kind = 2;
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo info{};
    game->mission = 1;
    game->finish_clock = -1;
    game->side_count = 1;
    std::memcpy(game->sides[0].nameprefix, "ARA", sizeof("ARA"));
    auto& player = game->players[0];
    player.occupied = 1;
    player.player_info = 71;
    player.unit_limit = 1;
    player.pos_tick = 1204;
    player.units_built = 1;
    std::memcpy(player.name, "Host", sizeof("Host"));
    game->sim_tick = 1204;
    present::surface::Frame field(640, 480);
    std::fill_n(field.pixels(), 640 * 480, static_cast<uint16_t>(0x83e0));
    app::MatchFinish finish{
        *game,
        mission,
        rules,
        &info,
        [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            OA_CHECK(ref == 71);
            return *static_cast<KingdomsPlayerInfo*>(p);
        },
        app::open_battle_desktop(store, "Ara"),
        field,
        "Castle",
        true
    };
    launch.finish = &finish;
    launch.frame_limit = 1;
    const auto banner = picture(launch, {});
    OA_CHECK(region(banner, 600, 400, 1, 1) == "\x00\xff\x00"sv);
    OA_CHECK(region(banner, 160, 195, 180, 40) != region(banner, 160, 300, 180, 40));
    OA_CHECK(game->sim_tick == 1204);
    OA_CHECK((game->link_flags & OA_KINGDOMS_LINK_CLEARED) != 0);
    game->finish_clock = -1;
    launch.frame_limit = 96;
    const auto win = picture(launch, {});
    OA_CHECK(first_white(win, 106, 70, 131, 20) == 106);
    OA_CHECK(game->sim_tick == 1204);
    std::filesystem::remove_all(scratch);
}

/// Closing the battle room takes the same game-list route as Proceed.
void check_game_list() {
    auto holder = std::make_unique<Fixture>();
    auto& f = *holder;
    auto& hooks = f.lobby;
    hooks.blank = "";
    hooks.lock_screen = [](void*) {};
    hooks.unlock_screen = hooks.hide_layer = hooks.lock_screen;
    hooks.find_dialog = [](void*, const char*, const char*) -> KingdomsWindow* { return nullptr; };
    frontend::FrontendSession session{};
    frontend::ui_destroy_battle_menu(session, 0, hooks);
    OA_CHECK(f.effects == std::vector<std::string>{"SelectGame.gui"});
    OA_CHECK(f.allocations == std::vector<uint32_t>{333});
}

void check_installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("Kingdoms result panels"));
    store.discover(oa::kingdoms_discovery_plan());
    check_presentation(store);
    for (const char* side :
         std::array<const char*, 6>{nullptr, "Ara", "Cre", "Tar", "Ver", "Zon"}) {
        const auto asset =
            store.read(side ? "guis/Victory" + std::string(side) + ".gui" : "guis/Defeat.gui");
        const auto tree = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(asset.bytes.data()), asset.bytes.size()}
        );
        OA_CHECK(tree.ok() && tree.value->roots.size() == 1);
        if (tree.ok() && tree.value->roots.size() == 1) {
            check_navigation(tree.value->roots.front(), side);
            check_desktop(tree.value->roots.front(), side);
        }
    }
    for (bool victory : {true, false}) {
        const auto asset = store.read(victory ? "guis/VictoryText.gui" : "guis/DefeatText.gui");
        const auto tree = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(asset.bytes.data()), asset.bytes.size()}
        );
        OA_CHECK(tree.ok() && tree.value->roots.size() == 1);
        if (tree.ok() && tree.value->roots.size() == 1)
            check_banner(tree.value->roots.front(), victory);
    }
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        check_installed();
    else {
        check_scores();
        check_outcomes();
        check_clicks();
        check_retries();
        check_leave_for_shields();
        check_game_list();
    }
    return oa::test::check_exit_status();
}

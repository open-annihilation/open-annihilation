// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms War Room battles over Rover replays: the session keeps the
// area's battle list with Kingdoms' rules, the rows, forming panel and
// battle in progress panel the formatters give for it, the host and join
// requests as the service receives them, and the list's release when the
// session ends.

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/rover/profile.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards;
using namespace oa::boneyards::kingdoms_ui_screens_by_battles;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;

// Reference cases, generated: set xpnrrpwvrn, 19 cases. Do not edit by hand.
enum BattleNewsBuffer : int8_t {
    battle_news_console,
    battle_news_list,
    battle_news_row,
    battle_news_words,
    battle_news_session,
    battle_news_forming_panel,
    battle_news_progress_panel,
    battle_news_made
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleNewsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleNewsCase {
    const char* name{};
    int32_t event{};
    BattleNewsRef id{};
    BattleNewsRef name_text{};
    int32_t type{};
    int32_t forming{};
    uint32_t bag{};
    BattleNewsRef console_forming_panel{};
    BattleNewsRef console_progress_panel{};
    BattleNewsRef console_list{};
    int32_t row_forming{};
    uint32_t session_lobby{};
    BattleNewsRef open_console{};
    BattleNewsRef open_session{};
    /// Index into battle_news_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_news_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleNewsCase battle_news_cases[] = {
    {"new battle",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     0,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     0,
     16,
     0,
     10},
    {"new battle, long name",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     0,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     16,
     39,
     10,
     10},
    {"number 1",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     55,
     19,
     20,
     10},
    {"number 0",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     74,
     16,
     30,
     9},
    {"number 4",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     90,
     19,
     39,
     10},
    {"number -1",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     109,
     18,
     49,
     9},
    {"allegiance 1",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     127,
     17,
     58,
     9},
    {"allegiance 2",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     144,
     17,
     67,
     9},
    {"allegiance other",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     161,
     17,
     76,
     9},
    {"allegiance empty",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     178,
     17,
     85,
     9},
    {"shown battle starts",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     0,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     195,
     19,
     94,
     10},
    {"shown battle forms again",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {battle_news_progress_panel, 0},
     {battle_news_list, 0},
     0,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     214,
     19,
     104,
     10},
    {"another battle starts",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     0,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     233,
     16,
     114,
     8},
    {"shown battle unchanged",
     0,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     249,
     16,
     122,
     8},
    {"shown forming battle goes",
     1,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     265,
     2,
     130,
     4},
    {"shown running battle goes",
     1,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     0,
     99u,
     {-1, 0},
     {battle_news_progress_panel, 0},
     {battle_news_list, 0},
     0,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     267,
     2,
     134,
     4},
    {"another battle goes",
     1,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     269,
     2,
     138,
     4},
    {"battle goes, nothing shown",
     1,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {-1, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     271,
     0,
     142,
     2},
    {"unknown battle goes",
     1,
     {battle_news_words, 0},
     {battle_news_words, 40},
     4,
     1,
     99u,
     {battle_news_forming_panel, 0},
     {-1, 0},
     {battle_news_list, 0},
     1,
     77u,
     {battle_news_console, 0},
     {battle_news_session, 0},
     271,
     0,
     144,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleNewsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleNewsChange battle_news_changes[] = {
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_words, 120, 0x00},
    {battle_news_row, 126, 0x41},           {battle_news_row, 127, 0x62},
    {battle_news_row, 128, 0x63},           {battle_news_row, 129, 0x64},
    {battle_news_row, 130, 0x65},           {battle_news_row, 131, 0x66},
    {battle_news_row, 132, 0x67},           {battle_news_row, 133, 0x68},
    {battle_news_row, 134, 0x69},           {battle_news_row, 135, 0x6a},
    {battle_news_row, 136, 0x6b},           {battle_news_row, 137, 0x6c},
    {battle_news_row, 138, 0x6d},           {battle_news_row, 139, 0x6e},
    {battle_news_row, 140, 0x6f},           {battle_news_row, 141, 0x70},
    {battle_news_row, 142, 0x71},           {battle_news_row, 143, 0x72},
    {battle_news_row, 144, 0x73},           {battle_news_row, 145, 0x74},
    {battle_news_row, 146, 0x75},           {battle_news_row, 147, 0x76},
    {battle_news_row, 148, 0x77},           {battle_news_row, 149, 0x78},
    {battle_news_row, 150, 0x79},           {battle_news_row, 151, 0x7a},
    {battle_news_row, 152, 0x30},           {battle_news_row, 153, 0x31},
    {battle_news_row, 154, 0x32},           {battle_news_row, 155, 0x33},
    {battle_news_row, 156, 0x34},           {battle_news_row, 157, 0x35},
    {battle_news_row, 158, 0x36},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_words, 120, 0x00},         {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_row, 481, 0x01},           {battle_news_row, 569, 0x01},
    {battle_news_row, 1070, 0x01},          {battle_news_words, 120, 0x00},
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_words, 120, 0x00},
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_row, 481, 0x01},
    {battle_news_row, 569, 0x04},           {battle_news_row, 1070, 0x01},
    {battle_news_words, 120, 0x00},         {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_row, 481, 0x01},           {battle_news_row, 1070, 0x01},
    {battle_news_words, 120, 0x00},         {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_row, 477, 0x02},           {battle_news_words, 120, 0x00},
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_row, 477, 0x01},
    {battle_news_words, 120, 0x00},         {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_row, 477, 0x01},           {battle_news_words, 120, 0x00},
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_row, 477, 0x01},
    {battle_news_words, 120, 0x00},         {battle_news_console, 170, 0x20},
    {battle_news_console, 172, 0x38},       {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_words, 120, 0x00},         {battle_news_forming_panel, 23, 0x01},
    {battle_news_console, 166, 0x1f},       {battle_news_console, 168, 0x38},
    {battle_news_row, 126, 0x44},           {battle_news_row, 127, 0x61},
    {battle_news_row, 128, 0x77},           {battle_news_row, 129, 0x6e},
    {battle_news_row, 130, 0x20},           {battle_news_row, 131, 0x43},
    {battle_news_row, 132, 0x6c},           {battle_news_row, 133, 0x61},
    {battle_news_row, 134, 0x73},           {battle_news_row, 135, 0x68},
    {battle_news_row, 167, 0x4d},           {battle_news_row, 172, 0x04},
    {battle_news_row, 176, 0x41},           {battle_news_row, 177, 0x2d},
    {battle_news_row, 178, 0x31},           {battle_news_words, 120, 0x00},
    {battle_news_progress_panel, 23, 0x01}, {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_words, 120, 0x00},         {battle_news_row, 126, 0x44},
    {battle_news_row, 127, 0x61},           {battle_news_row, 128, 0x77},
    {battle_news_row, 129, 0x6e},           {battle_news_row, 130, 0x20},
    {battle_news_row, 131, 0x43},           {battle_news_row, 132, 0x6c},
    {battle_news_row, 133, 0x61},           {battle_news_row, 134, 0x73},
    {battle_news_row, 135, 0x68},           {battle_news_row, 167, 0x4d},
    {battle_news_row, 172, 0x04},           {battle_news_row, 176, 0x41},
    {battle_news_row, 177, 0x2d},           {battle_news_row, 178, 0x31},
    {battle_news_words, 120, 0x00},         {battle_news_console, 173, 0x00},
    {battle_news_forming_panel, 23, 0x01},  {battle_news_console, 173, 0x00},
    {battle_news_progress_panel, 23, 0x01}, {battle_news_console, 173, 0x00},
    {battle_news_forming_panel, 23, 0x01},
};

enum BattleNewsCalled : uint8_t {
    battle_news_calls_find_row,
    battle_news_calls_allocate,
    battle_news_calls_make_row,
    battle_news_calls_read_number,
    battle_news_calls_read_text,
    battle_news_calls_set_forming,
    battle_news_calls_tidy_text,
    battle_news_calls_room_text,
    battle_news_calls_redraw,
    battle_news_calls_make_forming_panel,
    battle_news_calls_make_progress_panel,
    battle_news_calls_remove_row,
    battle_news_calls_release,
    battle_news_calls_show_message
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleNewsCall {
    BattleNewsCalled called{};
    uint8_t argument_count{};
    BattleNewsRef arguments[6]{};
    BattleNewsRef result{};
};

inline constexpr BattleNewsCall battle_news_calls[] = {
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 1523}}, {battle_news_made, 0}},
    {battle_news_calls_make_row,
     4,
     {{battle_news_made, 0}, {battle_news_words, 40}, {battle_news_list, 0}, {-1, 1}},
     {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 1523}}, {battle_news_made, 0}},
    {battle_news_calls_make_row,
     4,
     {{battle_news_made, 0}, {battle_news_words, 40}, {battle_news_list, 0}, {-1, 1}},
     {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {battle_news_calls_redraw, 1, {{battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 506}}, {battle_news_made, 0}},
    {battle_news_calls_make_progress_panel,
     3,
     {{battle_news_made, 0}, {battle_news_console, 0}, {-1, 0}},
     {battle_news_progress_panel, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 237}}, {battle_news_made, 0}},
    {battle_news_calls_make_forming_panel,
     4,
     {{battle_news_made, 0}, {battle_news_console, 0}, {-1, 77}, {battle_news_session, 0}},
     {battle_news_forming_panel, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_set_forming, 2, {{battle_news_row, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {battle_news_calls_room_text, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {battle_news_calls_read_text, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_read_number, 3, {{-1, 99}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_remove_row, 2, {{battle_news_list, 0}, {battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 135}}, {battle_news_made, 0}},
    {battle_news_calls_show_message,
     6,
     {{battle_news_made, 0}, {-2, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_remove_row, 2, {{battle_news_list, 0}, {battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 135}}, {battle_news_made, 0}},
    {battle_news_calls_show_message,
     6,
     {{battle_news_made, 0}, {-2, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_remove_row, 2, {{battle_news_list, 0}, {battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_allocate, 1, {{-1, 135}}, {battle_news_made, 0}},
    {battle_news_calls_show_message,
     6,
     {{battle_news_made, 0}, {-2, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {battle_news_row, 0}},
    {battle_news_calls_remove_row, 2, {{battle_news_list, 0}, {battle_news_row, 0}}, {-1, 0}},
    {battle_news_calls_find_row, 1, {{battle_news_words, 0}}, {-1, 0}},
};
// End of reference cases xpnrrpwvrn.

constexpr const char* kBattlesReplay = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_battles.replay";

void pump(WarRoomSession& session, int frames) {
    for (int frame = 0; frame < frames; ++frame)
        session.pump(0);
}

/// The battle requests the replay received, as the service gets them.
std::vector<std::string> battle_requests() {
    std::vector<std::string> texts;
    ReplaySent sent{};
    for (std::size_t i = 0; rover_replay_sent(i, &sent); ++i)
        if (sent.request == ReplayRequest::record &&
            std::string_view(sent.text).find("GameManager") != std::string_view::npos)
            texts.emplace_back(sent.text);
    return texts;
}

std::string last_request() {
    const std::vector<std::string> texts = battle_requests();
    return texts.empty() ? std::string() : texts.back();
}

/// Checks a request's text, and shows it when it differs.
void check_request(const std::string& expected) {
    const std::string sent = last_request();
    OA_CHECK(sent == expected);
    if (sent != expected)
        std::fprintf(stderr, "  sent %s\n", sent.c_str());
}

/// One session over the checked-in replay, from the login to the list's end.
void check_session() {
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = kBattlesReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    pump(session, 8);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);

    // The battle list opens with the dossier, on the login's area.
    check_request("{[GameManager<U:area_id=7><S:command=enter_battles>]}");
    screens::BattleList& battles = session.battles();
    screens::battle_list_rebuild_rows(&battles);
    OA_CHECK(battles.row_count == 6);
    std::vector<BattleRowView> rows;
    std::vector<int32_t> types;
    for (std::size_t i = 0; i < battles.row_count; ++i) {
        const screens::BattleEntry* entry =
            screens::battle_list_entry(&battles, battles.rows[i].battle);
        OA_CHECK(entry != nullptr);
        if (entry == nullptr)
            continue;
        rows.push_back(battle_row_view(*entry, {}));
        types.push_back(entry->type);
    }
    const std::vector<BattleRowView> expected_rows = {
        {"Pistols At Dawn", 0, kListCaptionColor, false},
        {"Last One Standing", 0, kListCaptionColor, false},
        {"Dawn Clash", 0, kListCaptionColor, false},
        {"Unit Trial", 0, kListCaptionColor, false},
        {"Balance Trial", 0, kListCaptionColor, false},
        {"Night War", 3, kListCaptionColor, false},
    };
    OA_CHECK(rows == expected_rows);
    // A battle of each type a Kingdoms battle can have.
    OA_CHECK((types == std::vector<int32_t>{1, 2, 4, 6, 7, 0}));

    // The locked battle's forming panel, from its intel and reports.
    const int32_t dawn = screens::battle_list_find(&battles, "0c0ffee0d15ea504");
    OA_CHECK(dawn != screens::kNoBattle);
    screens::battle_list_request_intel(&battles, dawn);
    pump(session, 6);
    check_request("{[GameManager<U:area_id=7><S:command=get_battle><S:game_id=0c0ffee0d15ea504>]}");
    const screens::BattleEntry* dawn_entry = screens::battle_list_entry(&battles, dawn);
    OA_CHECK(dawn_entry != nullptr);
    if (dawn_entry != nullptr) {
        const FormingView forming{
            "Dawn Clash", "Clash of Nations", "Game Continues", "2", "Vex", "Required"
        };
        OA_CHECK(forming_view(*dawn_entry) == forming);
    }

    // The battle in progress, with each player's line.
    const int32_t night = screens::battle_list_find(&battles, "0c0ffee0d15ea500");
    OA_CHECK(night != screens::kNoBattle);
    screens::battle_list_request_intel(&battles, night);
    pump(session, 8);
    const screens::BattleEntry* night_entry = screens::battle_list_entry(&battles, night);
    OA_CHECK(night_entry != nullptr);
    if (night_entry != nullptr) {
        ProgressView progress{};
        progress.time = "45 Minutes";
        progress.name = "Night War";
        progress.rows[0] = {"Vex", "12", "3", -1};
        progress.rows[1] = {"Mor", "3", "12", -1};
        OA_CHECK(progress_view(*night_entry) == progress);
    }
    OA_CHECK(std::string(rank_pictures(false).name) == "BYPlayerRankIcons");

    // The list goes with the session.
    session.leave();
    OA_CHECK(session.battles().row_count == 0);
    OA_CHECK(session.battles().battles == nullptr);
    pump(session, 4);
    session.shutdown();
}

/// A login that names no area lists the first area's battles.
void check_first_area(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "login.replay";
    std::ofstream(path, std::ios::binary) << "progress 4 0 0 0\nprogress 7 0 0 0\n"
                                             "progress 8 0 1 0\ndossier USER_STATUS int 1\n"
                                             "dossier LOGINNAME string oa_check\n";
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = path.string();
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    pump(session, 8);
    check_request("{[GameManager<U:area_id=1><S:command=enter_battles>]}");
    session.shutdown();
}

/// The shared service over a replay, without a login: host and join
/// requests as sent, and the launch replies they bring.
void check_requests(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "requests.replay";
    std::ofstream(path, std::ios::binary)
        << "answer enter_battles {[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n"
           "then {[Rover<S:command=battle_info><U:area_id=7><S:game_id=B-2><S:name=Dawn Clash>"
           "<I:type=4><I:forming=1><I:players=3>]}\n"
           "answer join_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-2>"
           "<S:address=127.0.0.1><S:password=open sesame><S:session=B-2><I:result=5>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-9>"
           "<S:address=127.0.0.1><S:password=s3same><S:session=B-9><I:creator=1><I:result=0>"
           "<S:mission=Dawn><I:5th_race=1>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-10>"
           "<S:address=127.0.0.1><S:session=B-10><I:creator=1><I:result=0>]}\n";
    char error[0x200] = {};
    const bool installed = rover_replay_install(path.string().c_str(), error, sizeof error);
    OA_CHECK(installed);
    if (!installed)
        std::fprintf(stderr, "  %s\n", error);

    *rover_session() = RoverSession{};
    BoneyardsService service = rover_session_service(oa::rover::kingdoms_profile());
    screens::BattleList battles{};

    struct Requests {
        screens::BattleList* battles{};
        int32_t launch_result{-1};
    } requests{&battles, -1};

    int32_t& launch_result = requests.launch_result;
    ServiceEvents events{};
    events.user = &requests;
    events.battles_done = [](void* user, bool) {
        screens::battle_list_on_done(static_cast<Requests*>(user)->battles);
    };
    events.battle_listed = [](void* user, const BattleListing* battle) {
        auto* self = static_cast<Requests*>(user);
        screens::battle_list_on_battle_listed(self->battles, self->battles->area_id, battle);
    };
    events.battle_intel = [](void* user, const BattleIntel* intel) {
        screens::battle_list_on_battle_intel(static_cast<Requests*>(user)->battles, intel);
    };
    events.battle_report = [](void* user, const BattleReport* report) {
        screens::battle_list_on_battle_report(static_cast<Requests*>(user)->battles, report);
    };
    events.launch = [](void* user, const LaunchReport* launch) {
        static_cast<Requests*>(user)->launch_result = launch->result;
    };
    service.set_events(service.user, &events);
    OA_CHECK(service.activate(service.user) == ActivationResult::ok);

    screens::battle_list_init(&battles, &service, {}, battle_list_rules());
    screens::battle_list_open(&battles, 7);
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    screens::battle_list_rebuild_rows(&battles);
    OA_CHECK(battles.row_count == 1);

    // Joining the locked battle is refused, with the shared refusal text.
    OA_CHECK(service.join_game(service.user, 7, "B-2", "open sesame") == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<U:area_id=7><S:command=join_game><S:game_id=B-2>"
        "<S:password=open sesame>]}"
    );
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    OA_CHECK(launch_result == 5);
    OA_CHECK(std::string(launch_refusal_text(launch_result, false)) == "Wrong password for game");

    // Hosting carries every field, the fifth race included.
    HostGameRequest host{};
    host.area_id = 7;
    host.game_mode = 2;
    host.name = "Last Stand";
    host.password = "s3same";
    host.skill = 2;
    host.players = 2;
    host.commander_death = 2;
    host.fifth_race = true;
    OA_CHECK(service.host_game(service.user, &host) == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<I:5th_race=1><U:area_id=7><S:command=host_game><S:name=Last Stand>"
        "<I:on_death=2><S:password=s3same><I:players=4><I:skill=2><I:type=2>]}"
    );
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    OA_CHECK(launch_result == 0);

    // Without the fifth race the field is not sent.
    host.fifth_race = false;
    host.password = nullptr;
    OA_CHECK(service.host_game(service.user, &host) == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<U:area_id=7><S:command=host_game><S:name=Last Stand>"
        "<I:on_death=2><I:players=4><I:skill=2><I:type=2>]}"
    );
    screens::battle_list_release(&battles);
    service.close(service.user);
    service.pump(service.user);
    service.set_events(service.user, nullptr);
    rover_replay_uninstall();
}

std::string battle_record(
    const std::string& id, const std::string& name, int32_t forming, const std::string& more
) {
    return "{[Rover<S:command=battle_info><U:area_id=7><S:game_id=" + id + "><S:name=" + name +
           "><I:type=4>" + (forming == 1 ? "<I:forming=1>" : "") + more + "]}\n";
}

/// Battle news over a replay, through the session: a shown battle that starts
/// swaps its panel, and one that goes away closes the panel with the notice.
void check_news(const std::filesystem::path& folder) {
    for (const BattleNewsCase& c : battle_news_cases) {
        const std::string title = c.name;
        bool known = false;
        bool removed = false;
        bool message = false;
        bool forming_opens = false;
        bool progress_opens = false;
        for (std::size_t n = 0; n < c.call_count; ++n) {
            const BattleNewsCall& call = battle_news_calls[c.first_call + n];
            known = known || (call.called == battle_news_calls_find_row && call.result.buffer >= 0);
            removed = removed || call.called == battle_news_calls_remove_row;
            message = message || call.called == battle_news_calls_show_message;
            forming_opens = forming_opens || call.called == battle_news_calls_make_forming_panel;
            progress_opens = progress_opens || call.called == battle_news_calls_make_progress_panel;
        }
        // What the row's fields became; the rest stayed as made.
        int32_t locked = 0;
        int32_t players = 0;
        int32_t side = 0;
        int32_t fifth_race = 0;
        std::string written;
        for (std::size_t n = 0; n < c.change_count; ++n) {
            const BattleNewsChange& change = battle_news_changes[c.first_change + n];
            if (change.buffer != battle_news_row)
                continue;
            if (change.offset >= 126 && change.offset < 126 + 32)
                written += static_cast<char>(change.value);
            else if (change.offset == 481)
                locked = change.value;
            else if (change.offset == 569)
                players = change.value;
            else if (change.offset == 477)
                side = change.value;
            else if (change.offset == 1070)
                fifth_race = change.value;
        }

        // The event's optional fields, which the case names.
        std::string more;
        if (title.rfind("number ", 0) == 0) {
            const std::string number = title.substr(7);
            more = "<I:password_required=" + number + "><I:players=" + number +
                   "><I:5th_race=" + number + ">";
        } else if (title.rfind("allegiance ", 0) == 0) {
            const std::string which = title.substr(11);
            more = "<S:host_alleg=" +
                   std::string(
                       which == "other"   ? "x"
                       : which == "empty" ? ""
                                          : which
                   ) +
                   ">";
        }
        if (c.event == 1)
            more += "<S:change=delete>";
        const std::string name = title == "new battle, long name"
                                     ? "Abcdefghijklmnopqrstuvwxyz0123456789"
                                     : "Dawn Clash";
        const bool forming_shown = c.console_forming_panel.buffer >= 0;
        const bool progress_shown = c.console_progress_panel.buffer >= 0;
        const bool other_shown = title.rfind("another ", 0) == 0 || title.rfind("unknown ", 0) == 0;

        std::string replay = "delay 1\nprogress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 7\n"
                             "dossier USER_STATUS int 1\ndossier LOGINNAME string oa_check\n"
                             "answer enter_battles "
                             "{[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n";
        if (other_shown)
            replay += "then " + battle_record("B-2", "Other", forming_shown ? 1 : 0, "");
        if (known)
            replay += "then " + battle_record("A-1", "Dawn Clash", c.row_forming, "");
        replay += "delay 30\nthen " + battle_record("A-1", name, c.forming, more);

        const std::filesystem::path path = folder / "news.replay";
        std::ofstream(path, std::ios::binary) << replay;
        WarRoomSession session;
        SessionConfig config{};
        config.replay_file = path.string();
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
        pump(session, 8);
        screens::BattleList& battles = session.battles();
        if (forming_shown || progress_shown) {
            const int32_t shown = screens::battle_list_find(&battles, other_shown ? "B-2" : "A-1");
            OA_CHECK(shown != screens::kNoBattle);
            screens::battle_list_hold(
                &battles,
                forming_shown ? screens::BattlePanel::join : screens::BattlePanel::scoreboard,
                shown
            );
        }
        const bool panel_before =
            screens::battle_list_panel_shown(&battles, screens::BattlePanel::join) ||
            screens::battle_list_panel_shown(&battles, screens::BattlePanel::scoreboard);
        OA_CHECK(panel_before == (forming_shown || progress_shown));
        const uint32_t revision_before = session.battle_panels_revision();
        const std::size_t requests = battle_requests().size();
        pump(session, 40);
        OA_CHECK(battle_requests().size() == requests);
        if (message) {
            OA_CHECK(
                session.battle_notice() == "The game formerly known as 'Dawn Clash' went away"
            );
            OA_CHECK(!screens::battle_list_panel_shown(&battles, screens::BattlePanel::join));
            OA_CHECK(!screens::battle_list_panel_shown(&battles, screens::BattlePanel::scoreboard));
            OA_CHECK(session.battle_panels_revision() > revision_before);
        } else if (forming_opens) {
            OA_CHECK(screens::battle_list_panel_shown(&battles, screens::BattlePanel::join));
            OA_CHECK(session.battle_panels_revision() > revision_before);
        } else if (progress_opens) {
            OA_CHECK(screens::battle_list_panel_shown(&battles, screens::BattlePanel::scoreboard));
            OA_CHECK(session.battle_panels_revision() > revision_before);
        } else {
            OA_CHECK(
                screens::battle_list_panel_shown(&battles, screens::BattlePanel::join) ==
                forming_shown
            );
            OA_CHECK(
                screens::battle_list_panel_shown(&battles, screens::BattlePanel::scoreboard) ==
                progress_shown
            );
            OA_CHECK(session.battle_panels_revision() == revision_before);
        }
        if (!message)
            OA_CHECK(session.battle_notice().empty());
        const bool listed = (known || c.event == 0) && !removed;
        screens::battle_list_rebuild_rows(&battles);
        const screens::BattleEntry* row = nullptr;
        for (std::size_t i = 0; i < battles.row_count; ++i) {
            const screens::BattleEntry* entry =
                screens::battle_list_entry(&battles, battles.rows[i].battle);
            if (entry != nullptr && std::string(entry->game_id) == "A-1")
                row = entry;
        }
        OA_CHECK((row != nullptr) == listed);
        if (row != nullptr && c.event == 0) {
            const std::string caption = name.substr(0, 32);
            if (written.size() >= caption.size())
                OA_CHECK(written == caption);
            // In the Crusades, whose rows also show the players and the side.
            const BattleRowView shown = battle_row_view(*row, {true, false});
            OA_CHECK(shown.caption == caption);
            const bool forming = c.forming == 1;
            const int32_t icon = !forming ? 3 : players == 2 ? 1 : players == 4 ? 2 : 0;
            OA_CHECK(shown.icon == icon);
            const uint32_t side_color = !forming || side == 0 ? kListCaptionColor
                                        : side == 1           ? 0xa6775eu
                                                              : 0x9cad82u;
            OA_CHECK(
                shown.caption_color == (fifth_race != 0 && icon == 0 ? 0x999999u : side_color)
            );
            OA_CHECK(forming_view(*row).password == (locked != 0 ? "Required" : ""));
        }
        session.shutdown();
    }
}

/// Hosting through the shared host panel: the request as sent to the service.
void check_host_panel(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "host-panel.replay";
    std::ofstream(path, std::ios::binary)
        << "answer enter_battles {[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-9>"
           "<S:address=127.0.0.1><S:session=B-9><I:creator=1><I:result=0>]}\n";
    char error[0x200] = {};
    OA_CHECK(rover_replay_install(path.string().c_str(), error, sizeof error));
    *rover_session() = RoverSession{};
    BoneyardsService service = rover_session_service(oa::rover::kingdoms_profile());
    ServiceEvents events{};
    service.set_events(service.user, &events);
    OA_CHECK(service.activate(service.user) == ActivationResult::ok);
    screens::GameSetupPanel panel{};
    screens::game_setup_init(&panel, &service, nullptr, nullptr);
    screens::game_setup_use_rules(&panel, &host_rules());
    panel.area_id = 7;
    const std::string long_name(63, 'n');
    const std::string long_password(63, 'p');
    std::snprintf(panel.game_name, sizeof panel.game_name, "%s", long_name.c_str());
    std::snprintf(panel.password, sizeof panel.password, "%s", long_password.c_str());
    panel.fifth_race = true;
    screens::game_setup_select_type(&panel, 0);
    screens::radio_set_index(&panel.skill, 2);
    screens::radio_set_index(&panel.players, 2);
    screens::radio_set_index(&panel.commander_death, 1);
    OA_CHECK(screens::game_setup_start(&panel));
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<I:5th_race=1><U:area_id=7><S:command=host_game><S:name=" + long_name +
        "><I:on_death=2><S:password=" + long_password + "><I:players=4><I:skill=2><I:type=0>]}"
    );
    service.close(service.user);
    service.pump(service.user);
    service.set_events(service.user, nullptr);
    rover_replay_uninstall();
}

/// A refused launch does not carry into the next session on the same object.
void check_launch_reset() {
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = kBattlesReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    pump(session, 8);
    OA_CHECK(session.join_battle("0c0ffee0d15ea504", "joinpass") == ServiceResult::pending);
    pump(session, 4);
    check_request(
        "{[GameManager<U:area_id=7><S:command=join_game><S:game_id=0c0ffee0d15ea504>"
        "<S:password=joinpass>]}"
    );
    pump(session, 8);
    OA_CHECK(session.last_launch_result() == 5);
    OA_CHECK(session.last_launch_text() == "Wrong password for game");
    session.shutdown();
    OA_CHECK(session.open());
    OA_CHECK(session.last_launch_result() == 0);
    OA_CHECK(session.last_launch_text().empty());
    pump(session, 4);
    session.shutdown();
}

} // namespace

int main() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("kingdoms-battles");
    check_session();
    check_first_area(folder);
    check_requests(folder);
    check_news(folder);
    check_host_panel(folder);
    check_launch_reset();
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    return oa::test::check_exit_status();
}

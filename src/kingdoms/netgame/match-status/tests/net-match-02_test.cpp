// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Skipped ground paths, the radar marker and the score and chat service.
#include "oa/kingdoms/netgame/match_status.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;

// Reference cases, generated: set sppkstpvqk, 7 cases. Do not edit by hand.
enum DiscardBuffer : int8_t { discard_path, discard_cursor, discard_wire, discard_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DiscardRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DiscardCase {
    const char* name{};
    DiscardRef self{};
    DiscardRef input{};
    DiscardRef cursor_data{};
    uint32_t cursor_word{};
    uint32_t cursor_bit{};
    uint8_t wire_data[24]{};
    uint32_t game_x{};
    uint32_t game_z{};
    DiscardRef match{};
    DiscardRef result{};
    /// Index into discard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DiscardCase discard_cases[] = {
    {"empty",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     9u,
     11u,
     {discard_game, 0},
     {discard_path, 0},
     0,
     13},
    {"speed on boundary",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     30u,
     {0u, 0u, 0u, 192u, 205u, 171u, 52u, 18u, 252u, 7u, 0u, 0u,
      0u, 0u, 0u, 0u,   0u,   0u,   0u,  0u,  0u,   0u, 0u, 0u},
     9u,
     11u,
     {discard_game, 0},
     {discard_path, 0},
     13,
     14},
    {"single",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     31u,
     {0u, 0u, 0u, 128u, 82u, 223u, 255u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u,   0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u},
     9u,
     11u,
     {discard_game, 0},
     {discard_path, 0},
     27,
     18},
    {"three",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     1u,
     31u,
     {0u,  0u,   0u,   0u, 0u, 0u,   0u,   0u,   49u,  117u, 185u, 253u,
      87u, 223u, 255u, 2u, 0u, 254u, 255u, 119u, 224u, 255u, 255u, 96u},
     9u,
     11u,
     {discard_game, 0},
     {discard_path, 0},
     45,
     25},
    {"duplicates",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     28u,
     {0u,  0u, 0u, 144u, 1u, 0u, 255u, 255u, 7u, 0u, 252u, 255u,
      63u, 2u, 0u, 0u,   0u, 0u, 0u,   0u,   0u, 0u, 0u,   0u},
     9u,
     11u,
     {discard_game, 0},
     {discard_path, 0},
     70,
     22},
    {"compact wrap",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     27u,
     {0u, 0u, 0u, 32u, 255u, 223u, 0u, 4u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u},
     13u,
     14u,
     {discard_game, 0},
     {discard_path, 0},
     92,
     18},
    {"mixed",
     {discard_path, 0},
     {discard_cursor, 0},
     {discard_wire, 0},
     0u,
     11u,
     {0u, 56u, 0u, 0u, 0u, 192u, 239u, 255u, 200u, 216u, 95u, 127u,
      0u, 0u,  0u, 0u, 0u, 0u,   0u,   0u,   0u,   0u,   0u,  0u},
     5u,
     7u,
     {discard_game, 0},
     {discard_path, 0},
     110,
     22},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DiscardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DiscardChange discard_changes[] = {
    {discard_path, 4, 0x00},   {discard_path, 5, 0x00},   {discard_path, 6, 0x00},
    {discard_path, 7, 0x00},   {discard_path, 8, 0x00},   {discard_path, 9, 0x00},
    {discard_path, 10, 0x00},  {discard_path, 11, 0x00},  {discard_path, 24, 0x00},
    {discard_path, 25, 0x00},  {discard_path, 26, 0x00},  {discard_path, 27, 0x00},
    {discard_cursor, 8, 0x05}, {discard_path, 4, 0x00},   {discard_path, 5, 0x00},
    {discard_path, 6, 0x00},   {discard_path, 7, 0x00},   {discard_path, 8, 0x00},
    {discard_path, 9, 0x00},   {discard_path, 10, 0x00},  {discard_path, 11, 0x00},
    {discard_path, 24, 0x00},  {discard_path, 25, 0x00},  {discard_path, 26, 0x00},
    {discard_path, 27, 0x00},  {discard_cursor, 4, 0x02}, {discard_cursor, 8, 0x0b},
    {discard_path, 4, 0x00},   {discard_path, 5, 0x00},   {discard_path, 6, 0x00},
    {discard_path, 7, 0x00},   {discard_path, 8, 0x00},   {discard_path, 9, 0x00},
    {discard_path, 10, 0x00},  {discard_path, 11, 0x00},  {discard_path, 12, 0x50},
    {discard_path, 13, 0x1f},  {discard_path, 14, 0xf0},  {discard_path, 15, 0x3f},
    {discard_path, 24, 0x01},  {discard_path, 25, 0x00},  {discard_path, 26, 0x00},
    {discard_path, 27, 0x00},  {discard_cursor, 4, 0x01}, {discard_cursor, 8, 0x1a},
    {discard_path, 4, 0x00},   {discard_path, 5, 0x00},   {discard_path, 6, 0x00},
    {discard_path, 7, 0x00},   {discard_path, 8, 0x00},   {discard_path, 9, 0x00},
    {discard_path, 10, 0x00},  {discard_path, 11, 0x00},  {discard_path, 12, 0x50},
    {discard_path, 13, 0x1f},  {discard_path, 14, 0xf0},  {discard_path, 15, 0x3f},
    {discard_path, 16, 0x00},  {discard_path, 17, 0x80},  {discard_path, 18, 0xff},
    {discard_path, 19, 0xff},  {discard_path, 20, 0x70},  {discard_path, 21, 0x00},
    {discard_path, 22, 0xff},  {discard_path, 23, 0xff},  {discard_path, 24, 0x03},
    {discard_path, 25, 0x00},  {discard_path, 26, 0x00},  {discard_path, 27, 0x00},
    {discard_cursor, 4, 0x05}, {discard_path, 4, 0x00},   {discard_path, 5, 0x00},
    {discard_path, 6, 0x00},   {discard_path, 7, 0x00},   {discard_path, 8, 0x00},
    {discard_path, 9, 0x00},   {discard_path, 10, 0x00},  {discard_path, 11, 0x00},
    {discard_path, 12, 0x00},  {discard_path, 13, 0x80},  {discard_path, 14, 0xff},
    {discard_path, 15, 0xff},  {discard_path, 16, 0x00},  {discard_path, 17, 0x80},
    {discard_path, 18, 0xff},  {discard_path, 19, 0xff},  {discard_path, 24, 0x02},
    {discard_path, 25, 0x00},  {discard_path, 26, 0x00},  {discard_path, 27, 0x00},
    {discard_cursor, 4, 0x03}, {discard_cursor, 8, 0x0d}, {discard_path, 4, 0x00},
    {discard_path, 5, 0x00},   {discard_path, 6, 0x00},   {discard_path, 7, 0x00},
    {discard_path, 8, 0x00},   {discard_path, 9, 0x00},   {discard_path, 10, 0x00},
    {discard_path, 11, 0x00},  {discard_path, 12, 0xf0},  {discard_path, 13, 0xff},
    {discard_path, 14, 0x30},  {discard_path, 15, 0x00},  {discard_path, 24, 0x01},
    {discard_path, 25, 0x00},  {discard_path, 26, 0x00},  {discard_path, 27, 0x00},
    {discard_cursor, 4, 0x01}, {discard_cursor, 8, 0x1d}, {discard_path, 4, 0x00},
    {discard_path, 5, 0x00},   {discard_path, 6, 0x00},   {discard_path, 7, 0x00},
    {discard_path, 8, 0x00},   {discard_path, 9, 0x00},   {discard_path, 10, 0x00},
    {discard_path, 11, 0x00},  {discard_path, 12, 0xef},  {discard_path, 13, 0xff},
    {discard_path, 14, 0x40},  {discard_path, 15, 0x06},  {discard_path, 16, 0xc0},
    {discard_path, 17, 0x00},  {discard_path, 18, 0xbf},  {discard_path, 19, 0xfe},
    {discard_path, 24, 0x02},  {discard_path, 25, 0x00},  {discard_path, 26, 0x00},
    {discard_path, 27, 0x00},  {discard_cursor, 4, 0x03}, {discard_cursor, 8, 0x00},
};
// End of reference cases sppkstpvqk.

// Reference cases, generated: set grrxnpmwsz, 2 cases. Do not edit by hand.
enum RadarBuffer : int8_t { radar_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadarCase {
    RadarRef target{};
    uint32_t unit_flags{};
    uint8_t unit_seat{};
    /// Index into radar_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadarCase radar_cases[] = {
    {{radar_unit, 0}, 0u, 0u, 0, 0, 0, 1},
    {{radar_unit, 0}, 16777216u, 2u, 0, 1, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadarChange radar_changes[] = {
    {radar_unit, 305, 0x01},
};

enum RadarCalled : uint8_t { radar_calls_mark };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarCall {
    RadarCalled called{};
    uint8_t argument_count{};
    RadarRef arguments[1]{};
    RadarRef result{};
};

inline constexpr RadarCall radar_calls[] = {
    {radar_calls_mark, 1, {{radar_unit, 0}}, {-1, 0}},
    {radar_calls_mark, 1, {{radar_unit, 0}}, {-1, 0}},
};
// End of reference cases grrxnpmwsz.

// Reference cases, generated: set sthjkwyzkt, 12 cases. Do not edit by hand.
enum TablesBuffer : int8_t { tables_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TablesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TablesCase {
    const char* name{};
    TablesRef formatter{};
    uint32_t count{};
    uint32_t creator_number{};
    uint32_t map_number{};
    uint32_t last_number{};
    uint32_t result{};
    bool count_written{};
    uint32_t count_after{};
    bool creator_number_written{};
    uint32_t creator_number_after{};
    bool map_number_written{};
    uint32_t map_number_after{};
    bool last_number_written{};
    uint32_t last_number_after{};
    /// Index into tables_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TablesCase tables_cases[] = {
    {"complete",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     0u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     0,
     125},
    {"missing directory",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     125,
     6},
    {"missing player",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     131,
     8},
    {"missing allies",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     139,
     10},
    {"missing team",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     149,
     12},
    {"missing board",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     161,
     14},
    {"missing pointers",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     175,
     16},
    {"missing scores",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     true,
     22u,
     true,
     4294967295u,
     true,
     4294967295u,
     true,
     4294967295u,
     191,
     18},
    {"no players",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     209,
     6},
    {"no scores", {-1, 131088}, 0u, 0u, 0u, 0u, 1u, false, 0, false, 0, false, 0, false, 0, 215, 6},
    {"no settings",
     {-1, 131088},
     0u,
     0u,
     0u,
     0u,
     1u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     221,
     6},
    {"no text", {-1, 131088}, 0u, 0u, 0u, 0u, 1u, false, 0, false, 0, false, 0, false, 0, 227, 6},
};

enum TablesCalled : uint8_t { tables_calls_reserve, tables_calls_format, tables_calls_shutdown };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TablesCall {
    TablesCalled called{};
    uint8_t argument_count{};
    TablesRef arguments[3]{};
    TablesRef result{};
};

inline constexpr TablesCall tables_calls[] = {
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1828}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1868}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 1908}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1920}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 1956}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2028}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2064}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2104}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 2144}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2156}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 2192}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2264}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2300}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2340}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 2380}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2392}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 2}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 2428}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2500}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2536}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2576}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 2616}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2628}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 3}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 2664}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2736}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2772}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 2812}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 2852}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2864}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 2900}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 2972}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3008}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3048}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 3088}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3100}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 5}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 3136}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3208}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3244}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3284}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 3324}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3336}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 6}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 3372}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3444}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3480}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3520}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 3560}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3572}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 3608}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3680}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3716}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3756}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 3796}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3808}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 8}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 3844}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 3916}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3952}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 3992}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 4032}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 4044}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {tables_storage, 4080}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1828}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1828}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1868}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1828}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1868}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 1908}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1792}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1828}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 40}}, {tables_storage, 1868}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 12}}, {tables_storage, 1908}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 36}}, {tables_storage, 1920}},
    {tables_calls_format, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {tables_calls_reserve, 2, {{-2, 0}, {-1, 72}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {tables_storage, 384}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 0}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 40}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 40}}, {tables_storage, 80}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 264}}, {tables_storage, 120}},
    {tables_calls_reserve, 2, {{-3, 0}, {-1, 1408}}, {-1, 0}},
    {tables_calls_shutdown, 0, {}, {-1, 0}},
};
// End of reference cases sthjkwyzkt.

// Reference cases, generated: set rjvjnjtkvk, 10 cases. Do not edit by hand.
enum ChatBuffer : int8_t { chat_line, chat_game, chat_launch, chat_players, chat_people };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChatCase {
    const char* name{};
    ChatRef message{};
    uint8_t line_text[12]{};
    uint8_t game_seat{};
    uint8_t launch_online{};
    uint8_t launch_identifier[37]{};
    uint32_t launch_area{};
    ChatRef players_slots[10]{};
    uint32_t people_first{};
    uint32_t people_last{};
    ChatRef session{};
    uint32_t loaded{};
    uint32_t active{};
    uint32_t mask{};
    ChatRef world{};
    ChatRef directory{};
    ChatRef callback{};
    uint32_t result{};
    /// Index into chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChatCase chat_cases[] = {
    {"off",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     0u,
     0u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4u,
     0,
     0,
     0,
     0},
    {"other routes",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     9u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     0u,
     1u,
     247u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4u,
     0,
     0,
     0,
     0},
    {"library",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     9u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     0u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4275878552u,
     0,
     0,
     0,
     2},
    {"offline",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     0u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     0u,
     1u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     0u,
     0,
     0,
     2,
     2},
    {"upload",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     0u,
     2u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     0u,
     0,
     0,
     4,
     3},
    {"both",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     9u,
     2u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     1u,
     255u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4275878552u,
     0,
     0,
     7,
     4},
    {"disabled during fill",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     9u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     1u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4275878552u,
     0,
     0,
     11,
     2},
    {"enabled during fill",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     0u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4275878552u,
     0,
     0,
     13,
     4},
    {"library removed",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     1u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     0u,
     0,
     0,
     17,
     3},
    {"new seat",
     {chat_line, 0},
     {104u, 101u, 108u, 108u, 111u, 32u, 119u, 111u, 114u, 108u, 100u, 0u},
     0u,
     1u,
     {49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 45u, 49u,  50u, 51u, 52u,
      45u, 52u, 51u, 50u, 49u, 45u, 97u, 98u, 99u, 100u, 45u, 48u, 48u,
      48u, 48u, 49u, 49u, 49u, 49u, 50u, 50u, 50u, 50u,  0u},
     324508639u,
     {{chat_people, 0},
      {chat_people, 36},
      {chat_people, 72},
      {chat_people, 108},
      {chat_people, 144},
      {chat_people, 180},
      {chat_people, 216},
      {chat_people, 252},
      {chat_people, 288},
      {chat_people, 324}},
     123456789u,
     2271560481u,
     {chat_launch, 0},
     1u,
     1u,
     8u,
     {chat_game, 0},
     {chat_players, 0},
     {-1, 131088},
     4275878552u,
     0,
     1,
     20,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChatChange chat_changes[] = {
    {chat_game, 12398, 0x09},
};

enum ChatCalled : uint8_t {
    chat_calls_fill,
    chat_calls_online,
    chat_calls_upload,
    chat_calls_library
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChatCall {
    ChatCalled called{};
    uint8_t argument_count{};
    ChatRef arguments[4]{};
    ChatRef result{};
};

inline constexpr ChatCall chat_calls[] = {
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_library, 2, {{chat_people, 324}, {chat_line, 0}}, {-1, 4275878552}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4608}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4609}},
    {chat_calls_upload, 4, {{-1, 324508639}, {-2, 0}, {-1, 123456789}, {chat_line, 0}}, {-1, 256}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4610}},
    {chat_calls_upload, 4, {{-1, 324508639}, {-2, 0}, {-1, 2271560481}, {chat_line, 0}}, {-1, 256}},
    {chat_calls_library, 2, {{chat_people, 324}, {chat_line, 0}}, {-1, 4275878552}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_library, 2, {{chat_people, 324}, {chat_line, 0}}, {-1, 4275878552}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4609}},
    {chat_calls_upload, 4, {{-1, 324508639}, {-2, 0}, {-1, 123456789}, {chat_line, 0}}, {-1, 256}},
    {chat_calls_library, 2, {{chat_people, 0}, {chat_line, 0}}, {-1, 4275878552}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4609}},
    {chat_calls_upload, 4, {{-1, 324508639}, {-2, 0}, {-1, 123456789}, {chat_line, 0}}, {-1, 256}},
    {chat_calls_fill, 2, {{-1, 0}, {-1, 0}}, {-1, 2}},
    {chat_calls_online, 0, {}, {-1, 4609}},
    {chat_calls_upload, 4, {{-1, 324508639}, {-2, 0}, {-1, 123456789}, {chat_line, 0}}, {-1, 256}},
    {chat_calls_library, 2, {{chat_people, 324}, {chat_line, 0}}, {-1, 4275878552}},
};
// End of reference cases rjvjnjtkvk.

template <class T>
auto bytes_of(T& object) {
    return std::as_writable_bytes(std::span{&object, 1});
}

void check_discard() {
    for (const auto& c : discard_cases) {
        sim::movement::RemotePath path{};
        auto bytes = bytes_of(path);
        std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
        auto expected = path;
        expected.kind = 4;
        uint32_t cursor[3]{0, c.cursor_word, c.cursor_bit};
        for (auto change : std::span(discard_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == discard_path)
                bytes_of(expected)[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == discard_cursor);
                bytes_of(cursor)[change.offset] = std::byte{change.value};
            }
        }
        oa::netgame::BitReader reader{c.wire_data, sizeof c.wire_data, c.cursor_word, c.cursor_bit};
        const sim::core::remote::MapCoordBits widths{
            static_cast<int32_t>(c.game_x), static_cast<int32_t>(c.game_z)
        };
        auto& result = net_read_discarded_unit_delta(path, reader, widths);
        OA_CHECK(c.result.buffer == c.self.buffer && c.result.offset == 0 && &result == &path);
        OA_CHECK(std::memcmp(&path, &expected, sizeof path) == 0);
        OA_CHECK(reader.word_index == cursor[1] && reader.bit_position == cursor[2]);
        OA_CHECK(!oa::netgame::bit_reader_overrun(&reader));
        reader = {c.wire_data, 1, c.cursor_word, c.cursor_bit};
        net_read_discarded_unit_delta(path, reader, widths);
        if (cursor[1] || cursor[2] > 8)
            OA_CHECK(oa::netgame::bit_reader_overrun(&reader));
    }
    oa::netgame::BitReader empty{};
    sim::movement::RemotePath path{};
    net_read_discarded_unit_delta(path, empty, {9, 11});
    OA_CHECK(oa::netgame::bit_reader_overrun(&empty));
}

void check_radar() {
    for (const auto& c : radar_cases) {
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.seat_byte = c.unit_seat;
        auto expected = unit;
        for (auto change : std::span(radar_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == radar_unit);
            bytes_of(expected)[change.offset] = std::byte{change.value};
        }

        struct Sweep {
            KingdomsUnit* target{};
            uint32_t calls{};
        } sweep{&unit};

        RadarHooks hooks{&sweep, [](void* context, KingdomsUnit& target) {
                             auto& state = *static_cast<Sweep*>(context);
                             OA_CHECK(state.target == &target);
                             ++state.calls;
                             if ((target.flags & 16777216u) && target.seat_byte != 0 &&
                                 !(target.activity & 4))
                                 target.flags |= 256u;
                         }};
        net_mark_radar_unit(unit, hooks);
        OA_CHECK(sweep.calls == c.call_count);
        for (auto call : std::span(radar_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.called == radar_calls_mark && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == c.target.buffer && call.arguments[0].offset == 0);
        }
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

// FNV-1a over every block in reservation order, including the blocks left untouched
// after a failure. Storage starts at 1000, numbers at 6000 and map text at 8000.
constexpr uint64_t block_hashes[] = {
    0x4006292e135f6ca2ULL,
    0xa1f1d790da610fd5ULL,
    0x60c8855a41ebc3deULL,
    0x2f132a845a62b1c8ULL,
    0x3d904c5d5455015dULL,
    0x2a317d8fda6a8f20ULL,
    0x9ace7012300894d9ULL,
    0x5405f4178a70f01cULL,
    0x2c1525ec340600d5ULL,
    0xbb6f21c2acab2fd5ULL,
    0x58df51a2167a42c5ULL,
    0xdebb2525b2c53eedULL,
};

struct Storage {
    std::span<const TablesCall> calls{};
    std::array<std::span<std::byte>, 65> blocks{};
    size_t count{};
    size_t used{};
    bool stopped{};
    ReportTables tables{};

    explicit Storage(const TablesCase& c)
        : calls(std::span(tables_calls).subspan(c.first_call, c.call_count)) {
        tables.number_base = 6000;
        tables.directory_base = 7000;
        tables.map_name = 8000;
        add(tables.players);
        add(tables.boards);
        add(tables.scores);
        add(tables.settings);
        add(tables.text);
        for (auto& seat : tables.seats) {
            add(seat.player);
            add(seat.allies);
            add(seat.members);
            add(seat.board);
            add(seat.lines);
            add(seat.scores);
        }
    }

    void add(auto& object) {
        auto bytes = bytes_of(object);
        std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
        blocks[count++] = bytes;
    }

    uint64_t hash() const {
        uint64_t value = 14695981039346656037ULL;
        for (auto block : blocks)
            for (auto byte : block)
                value = (value ^ static_cast<uint8_t>(byte)) * 1099511628211ULL;
        return value;
    }

    TablesCall take(TablesCalled which) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto next = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(next.called == which);
        return next;
    }

    static oa_ref32 reserve(void* context, std::string_view label, std::span<std::byte> bytes) {
        auto& s = *static_cast<Storage*>(context);
        static constexpr const char* directories[] = {
            "PlayersArray",
            "ScoreBoardsArray",
            "ScoresArray",
            "SettingsArray",
            "SettingsTextValArray"
        };
        static constexpr const char* rows[] = {
            "PlayerInfo", "Allies", "TeamMembers", "ScoreBoard", "ppScores", "Scores"
        };
        const size_t index = s.used++;
        OA_CHECK(index < s.count);
        if (index >= s.count)
            return 0;
        OA_CHECK(bytes.data() == s.blocks[index].data());
        std::string name(label);
        if (index < 5)
            OA_CHECK(name == directories[index]);
        else {
            const auto format = s.take(tables_calls_format);
            OA_CHECK(
                format.argument_count == 3 && format.arguments[0].buffer == -2 &&
                format.arguments[1].buffer == -3
            );
            OA_CHECK(name == rows[(index - 5) % 6] + std::to_string(format.arguments[2].offset));
        }
        const auto call = s.take(tables_calls_reserve);
        OA_CHECK(call.argument_count == 2 && call.arguments[0].buffer == (index < 5 ? -3 : -2));
        OA_CHECK(call.arguments[1].offset == static_cast<int64_t>(bytes.size()));
        return call.result.buffer == tables_storage
                   ? 1000u + static_cast<oa_ref32>(call.result.offset)
                   : 0u;
    }

    static void shutdown(void* context, ReportTables& t) {
        auto& s = *static_cast<Storage*>(context);
        OA_CHECK(&t == &s.tables && !s.stopped);
        OA_CHECK(s.take(tables_calls_shutdown).argument_count == 0);
        s.stopped = true;
        t.active = 0;
        t.library_loaded = false;
        t.player_list = t.board_list = t.score_list = t.settings_base = t.text_base = 0;
        t.setting_count = t.setting_list = 0;
    }
};

void check_tables() {
    static_assert(std::size(tables_cases) == std::size(block_hashes));
    for (size_t i = 0; i < std::size(tables_cases); ++i) {
        const auto& c = tables_cases[i];
        Storage s(c);
        auto& t = s.tables;
        ReportHooks hooks{&s, Storage::reserve, Storage::shutdown};
        OA_CHECK(net_alloc_report_tables(t, hooks) == c.result);
        OA_CHECK(s.calls.empty() && s.stopped == (c.result != 0));
        OA_CHECK(s.hash() == block_hashes[i]);
        OA_CHECK(static_cast<uint32_t>(t.numbers[0]) == c.creator_number_after);
        OA_CHECK(static_cast<uint32_t>(t.numbers[6]) == c.map_number_after);
        OA_CHECK(static_cast<uint32_t>(t.numbers[21]) == c.last_number_after);
        if (c.count_written) {
            for (size_t k = 0; k < 22; ++k) {
                OA_CHECK(t.numbers[k] == -1);
                OA_CHECK(t.directory[k] == 1120 + 12 * k);
            }
        }
        if (!s.stopped) {
            OA_CHECK(t.setting_count == c.count_after && t.setting_list == 7000);
            OA_CHECK(t.player_list == 1000 && t.board_list == 1040 && t.score_list == 1080);
            OA_CHECK(t.settings_base == 1120 && t.text_base == 1384);
            OA_CHECK(t.settings[6].text == 8000 && t.settings[21].name == 0);
            OA_CHECK(t.seats[9].lines[8] == 5144);
            OA_CHECK(t.seats[9].board.count == -1515870811);
        }
    }
}

struct Delivery {
    const ChatCase& c;
    std::span<const ChatCall> calls{};
    ReportTables tables{};
    ReportLaunch launch{};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::string_view scenario{};
    std::string line{};

    explicit Delivery(const ChatCase& record)
        : c(record), calls(std::span(chat_calls).subspan(c.first_call, c.call_count)),
          scenario(c.name), line(reinterpret_cast<const char*>(c.line_text)) {
        game->local_seat = c.game_seat;
        tables.active = c.active;
        tables.sends = c.mask;
        tables.library_loaded = c.loaded != 0;
        tables.launch = &launch;
        launch.online = c.launch_online;
        launch.area = c.launch_area;
        std::memcpy(launch.game_id, c.launch_identifier, 37);
    }

    ChatCall take(ChatCalled which, uint8_t arguments) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == which && call.argument_count == arguments);
        return call;
    }

    static int32_t fill(void* context, ReportTables& t, uint8_t full, uint8_t last) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_fill, 2);
        OA_CHECK(
            &t == &d.tables && call.arguments[0].offset == full && call.arguments[1].offset == last
        );
        t.seats[0].player.net_id = d.c.people_first;
        t.seats[9].player.net_id = d.c.people_last;
        if (d.scenario == "disabled during fill")
            t.sends = 0;
        if (d.scenario == "enabled during fill")
            t.active = 1;
        return static_cast<int32_t>(call.result.offset);
    }

    static uint8_t online(void* context, const ReportLaunch* session) {
        auto& d = *static_cast<Delivery*>(context);
        OA_CHECK(session == &d.launch);
        auto result = static_cast<uint8_t>(d.take(chat_calls_online, 0).result.offset);
        OA_CHECK(result == d.launch.online);
        return result;
    }

    static uint8_t
    upload(void* context, uint32_t area, const char* id, uint32_t net_id, std::string_view line) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_upload, 4);
        OA_CHECK(area == call.arguments[0].offset && call.arguments[1].buffer == -2);
        OA_CHECK(id != d.launch.game_id);
        const std::string copy(id, 37);
        OA_CHECK(std::memcmp(copy.data(), d.c.launch_identifier, 37) == 0);
        OA_CHECK(
            net_id == call.arguments[2].offset && call.arguments[3].buffer == d.c.message.buffer
        );
        OA_CHECK(std::string(line) == d.line);
        if (d.scenario == "library removed")
            d.tables.library_loaded = false;
        if (d.scenario == "new seat")
            d.game->local_seat = 9;
        return static_cast<uint8_t>(call.result.offset);
    }

    static uint32_t library(void* context, const ReportPlayer& player, std::string_view line) {
        auto& d = *static_cast<Delivery*>(context);
        const auto call = d.take(chat_calls_library, 2);
        OA_CHECK(call.arguments[0].buffer == chat_people);
        const auto seat = call.arguments[0].offset / 36;
        OA_CHECK(seat >= 0 && seat < 10 && &player == &d.tables.seats[seat].player);
        OA_CHECK(call.arguments[1].buffer == d.c.message.buffer && std::string(line) == d.line);
        return static_cast<uint32_t>(call.result.offset);
    }
};

void check_chat() {
    for (const auto& c : chat_cases) {
        Delivery d(c);
        ReportHooks hooks{
            &d,
            nullptr,
            nullptr,
            Delivery::fill,
            Delivery::online,
            Delivery::upload,
            Delivery::library
        };
        const auto result = net_submit_chat_report(*d.game, d.tables, d.line, hooks);
        OA_CHECK(result == c.result && d.calls.empty());
        uint8_t seat = c.game_seat;
        for (auto change : std::span(chat_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(
                change.buffer == chat_game && change.offset == offsetof(KingdomsGame, local_seat)
            );
            seat = change.value;
        }
        OA_CHECK(d.game->local_seat == seat);
    }
}

#ifndef _WIN32
void check_unavailable_services() {
    for (bool invalid_seat : {false, true}) {
        int channel[2]{};
        if (pipe(channel) != 0) {
            OA_CHECK(false);
            return;
        }
        std::fflush(nullptr);
        const pid_t child = fork();
        if (child == 0) {
            close(channel[0]);
            dup2(channel[1], STDERR_FILENO);
            close(channel[1]);
            if (invalid_seat) {
                auto game = std::make_unique<KingdomsGame>();
                game->local_seat = 10;
                ReportTables tables{};
                tables.library_loaded = true;
                ReportHooks hooks{};
                hooks.fill = [](void*, ReportTables&, uint8_t, uint8_t) { return 0; };
                hooks.library_chat = [](void*, const ReportPlayer&, std::string_view) {
                    return 0u;
                };
                net_submit_chat_report(*game, tables, "line", hooks);
            } else {
                KingdomsUnit unit{};
                net_mark_radar_unit(unit, {});
            }
            _exit(0);
        }
        close(channel[1]);
        OA_CHECK(child > 0);
        if (child > 0) {
            char message[160]{};
            const auto n = read(channel[0], message, sizeof message - 1);
            OA_CHECK(n > 0);
            const char* expected = invalid_seat ? "not implemented: local report seat\n"
                                                : "not implemented: add_unit_to_radar\n";
            OA_CHECK(std::string_view(message) == expected);
            int status{};
            OA_CHECK(waitpid(child, &status, 0) == child);
            OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        }
        close(channel[0]);
    }
}
#endif

// clang-format off
// Reference cases, generated: set jzzjyztwnm, 11 cases. Do not edit by hand.
enum ReportTimerBuffer : int8_t { report_timer_session };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReportTimerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReportTimerCase {
    const char* name{};
    uint8_t session_online{};
    int32_t session_countdown{};
    ReportTimerRef launch{};
    uint32_t loaded{};
    ReportTimerRef timer{};
    bool loaded_written{};
    uint32_t loaded_after{};
    /// Index into report_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into report_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReportTimerCase report_timer_cases[] = {
    {"absent", 0u, 0, {-1, 0}, 0u, {-1, 131104}, false, 0, 0, 0, 0, 0},
    {"library only", 0u, 0, {-1, 0}, 1u, {-1, 131104}, false, 0, 0, 0, 0, 1},
    {"offline", 0u, 0, {report_timer_session, 0}, 0u, {-1, 131104}, false, 0, 0, 0, 1, 0},
    {"offline timer", 0u, 2, {report_timer_session, 0}, 1u, {-1, 131104}, false, 0, 0, 0, 1, 1},
    {"disabled", 1u, -1, {report_timer_session, 0}, 1u, {-1, 131104}, false, 0, 0, 0, 2, 1},
    {"negative", 1u, (-2147483647 - 1), {report_timer_session, 0}, 0u, {-1, 131104}, false, 0, 0, 0, 3, 0},
    {"tick", 1u, 2, {report_timer_session, 0}, 1u, {-1, 131104}, false, 0, 0, 1, 3, 1},
    {"last", 1u, 1, {report_timer_session, 0}, 0u, {-1, 131104}, false, 0, 1, 1, 4, 0},
    {"zero", 1u, 0, {report_timer_session, 0}, 0u, {-1, 131104}, false, 0, 2, 1, 4, 1},
    {"both", 255u, 0, {report_timer_session, 0}, 1u, {-1, 131104}, false, 0, 3, 1, 5, 2},
    {"maximum", 1u, 2147483647, {report_timer_session, 0}, 1u, {-1, 131104}, false, 0, 4, 1, 7, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReportTimerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReportTimerChange report_timer_changes[] = {
    {report_timer_session, 62, 0x01},
    {report_timer_session, 62, 0x00},
    {report_timer_session, 62, 0x3c},
    {report_timer_session, 62, 0x3c},
    {report_timer_session, 62, 0xfe},
};
enum ReportTimerCalled : uint8_t { report_timer_calls_interval, report_timer_calls_event };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReportTimerCall {
    ReportTimerCalled called{};
    uint8_t argument_count{};
    ReportTimerRef arguments[2]{};
    ReportTimerRef result{};
};
inline constexpr ReportTimerCall report_timer_calls[] = {
    {report_timer_calls_interval, 0, {}, {-1, 0}},
    {report_timer_calls_interval, 0, {}, {-1, 0}},
    {report_timer_calls_interval, 0, {}, {-1, 0}},
    {report_timer_calls_interval, 0, {}, {-1, 0}},
    {report_timer_calls_event, 2, {{-1, 99}, {-1, 3}}, {-1, 0}},
    {report_timer_calls_interval, 0, {}, {-1, 0}},
    {report_timer_calls_event, 2, {{-1, 99}, {-1, 3}}, {-1, 0}},
    {report_timer_calls_interval, 0, {}, {-1, 0}},
};
// End of reference cases jzzjyztwnm.
// clang-format on

void check_timer() {
    for (const auto& c : report_timer_cases) {
        ReportLaunch launch{};
        launch.online = c.session_online;
        launch.countdown = c.session_countdown;
        auto expected = launch;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = report_timer_changes[c.first_change + i];
            OA_CHECK(change.buffer == report_timer_session);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }

        struct Calls {
            uint32_t count{};
            std::array<ReportTimerCalled, 2> sequence{};
            int32_t event{};
            uint8_t routes{};
        } calls;

        ReportHooks hooks{};
        hooks.context = &calls;
        hooks.interval = [](void* ctx) {
            auto& log = *static_cast<Calls*>(ctx);
            log.sequence.at(log.count++) = report_timer_calls_interval;
        };
        hooks.submit = [](void* ctx, int32_t event, uint8_t routes) {
            auto& log = *static_cast<Calls*>(ctx);
            log.sequence.at(log.count++) = report_timer_calls_event;
            log.event = event;
            log.routes = routes;
            return 0u;
        };
        auto* session = c.launch.buffer == report_timer_session ? &launch : nullptr;
        core_step_countdown_timer(session, c.loaded != 0, hooks);
        OA_CHECK(std::memcmp(&launch, &expected, sizeof(launch)) == 0);
        OA_CHECK(calls.count == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = report_timer_calls[c.first_call + i];
            OA_CHECK(calls.sequence[i] == call.called);
            if (call.called == report_timer_calls_event) {
                OA_CHECK(calls.event == call.arguments[0].offset);
                OA_CHECK(calls.routes == call.arguments[1].offset);
            }
        }
    }
}

// clang-format off
// Reference cases, generated: set tvjxvzyszz, 3 cases. Do not edit by hand.
struct DirectEventCase {
    const char* name{};
    int32_t event{};
    uint8_t routes{};
    uint32_t library{};
    uint32_t active{};
    uint32_t result{};
    bool library_written{};
    uint32_t library_after{};
    bool active_written{};
    uint32_t active_after{};
};
inline constexpr DirectEventCase direct_event_cases[] = {
    {"room", 10, 3u, 0u, 0u, 4u, false, 0, false, 0},
    {"placed", 6, 3u, 0u, 0u, 4u, false, 0, false, 0},
    {"interval", 99, 3u, 0u, 0u, 4u, false, 0, false, 0},
};
// End of reference cases tvjxvzyszz.
// clang-format on

void check_direct_launch() {
    for (const auto& c : direct_event_cases) {
        ReportTables tables{};
        tables.library_loaded = c.library != 0;
        tables.active = c.active;
        OA_CHECK(net_submit_match_report(tables, c.event, c.routes, {}) == c.result);
    }
}

} // namespace

int main() {
    check_direct_launch();
    check_timer();
    check_discard();
    check_radar();
    check_tables();
    check_chat();
#ifndef _WIN32
    check_unavailable_services();
#endif
    return oa::test::check_exit_status();
}

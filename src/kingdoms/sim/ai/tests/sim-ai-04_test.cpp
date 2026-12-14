// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad state, roster changes and navigator notifications for one seat.

#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::ai::squads;

// Reference cases, generated: set jxgknjxzmk, 1 case. Do not edit by hand.
enum InitSquadBuffer : int8_t { init_squad_row };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitSquadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InitSquadCase {
    InitSquadRef target{};
    uint32_t seat{};
    int32_t index{};
    InitSquadRef result{};
    /// Index into init_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InitSquadCase init_squad_cases[] = {
    {{init_squad_row, 0}, 2277746769u, 99, {init_squad_row, 0}, 0, 193},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitSquadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InitSquadChange init_squad_changes[] = {
    {init_squad_row, 0, 0x51},   {init_squad_row, 1, 0xa8},   {init_squad_row, 2, 0xc3},
    {init_squad_row, 3, 0x87},   {init_squad_row, 4, 0x63},   {init_squad_row, 5, 0x00},
    {init_squad_row, 6, 0x00},   {init_squad_row, 7, 0x00},   {init_squad_row, 8, 0x00},
    {init_squad_row, 9, 0x00},   {init_squad_row, 10, 0x00},  {init_squad_row, 11, 0x00},
    {init_squad_row, 12, 0x00},  {init_squad_row, 13, 0x00},  {init_squad_row, 14, 0x00},
    {init_squad_row, 15, 0x00},  {init_squad_row, 16, 0x00},  {init_squad_row, 17, 0x00},
    {init_squad_row, 18, 0x00},  {init_squad_row, 19, 0x00},  {init_squad_row, 20, 0x00},
    {init_squad_row, 21, 0x00},  {init_squad_row, 22, 0x00},  {init_squad_row, 23, 0x00},
    {init_squad_row, 24, 0x00},  {init_squad_row, 25, 0x00},  {init_squad_row, 26, 0x00},
    {init_squad_row, 27, 0x00},  {init_squad_row, 28, 0x00},  {init_squad_row, 29, 0x00},
    {init_squad_row, 30, 0x00},  {init_squad_row, 31, 0x00},  {init_squad_row, 32, 0x00},
    {init_squad_row, 33, 0x00},  {init_squad_row, 34, 0x00},  {init_squad_row, 35, 0x00},
    {init_squad_row, 36, 0x00},  {init_squad_row, 37, 0x00},  {init_squad_row, 38, 0x00},
    {init_squad_row, 39, 0x00},  {init_squad_row, 40, 0x00},  {init_squad_row, 41, 0x00},
    {init_squad_row, 42, 0x00},  {init_squad_row, 43, 0x00},  {init_squad_row, 44, 0x00},
    {init_squad_row, 45, 0x00},  {init_squad_row, 46, 0x00},  {init_squad_row, 47, 0x00},
    {init_squad_row, 48, 0x00},  {init_squad_row, 49, 0x00},  {init_squad_row, 50, 0x00},
    {init_squad_row, 51, 0x00},  {init_squad_row, 52, 0x00},  {init_squad_row, 53, 0x00},
    {init_squad_row, 54, 0x00},  {init_squad_row, 55, 0x00},  {init_squad_row, 56, 0x00},
    {init_squad_row, 57, 0x00},  {init_squad_row, 58, 0x00},  {init_squad_row, 59, 0x00},
    {init_squad_row, 60, 0x00},  {init_squad_row, 61, 0x00},  {init_squad_row, 62, 0x00},
    {init_squad_row, 63, 0x00},  {init_squad_row, 64, 0x00},  {init_squad_row, 65, 0x00},
    {init_squad_row, 66, 0x00},  {init_squad_row, 67, 0x00},  {init_squad_row, 68, 0x00},
    {init_squad_row, 69, 0x00},  {init_squad_row, 70, 0x00},  {init_squad_row, 71, 0x00},
    {init_squad_row, 72, 0x00},  {init_squad_row, 73, 0x00},  {init_squad_row, 74, 0x00},
    {init_squad_row, 75, 0x00},  {init_squad_row, 76, 0x00},  {init_squad_row, 77, 0x00},
    {init_squad_row, 78, 0x00},  {init_squad_row, 79, 0x00},  {init_squad_row, 80, 0x00},
    {init_squad_row, 81, 0x00},  {init_squad_row, 82, 0x00},  {init_squad_row, 83, 0x00},
    {init_squad_row, 84, 0x00},  {init_squad_row, 85, 0x00},  {init_squad_row, 86, 0x00},
    {init_squad_row, 87, 0x00},  {init_squad_row, 88, 0x00},  {init_squad_row, 89, 0x00},
    {init_squad_row, 90, 0x00},  {init_squad_row, 91, 0x00},  {init_squad_row, 92, 0x00},
    {init_squad_row, 93, 0x00},  {init_squad_row, 94, 0x00},  {init_squad_row, 95, 0x00},
    {init_squad_row, 96, 0x00},  {init_squad_row, 97, 0x00},  {init_squad_row, 98, 0x00},
    {init_squad_row, 99, 0x00},  {init_squad_row, 100, 0x00}, {init_squad_row, 101, 0x00},
    {init_squad_row, 102, 0x00}, {init_squad_row, 103, 0x00}, {init_squad_row, 104, 0x00},
    {init_squad_row, 105, 0x00}, {init_squad_row, 106, 0x00}, {init_squad_row, 107, 0x00},
    {init_squad_row, 108, 0x00}, {init_squad_row, 109, 0x00}, {init_squad_row, 110, 0x00},
    {init_squad_row, 111, 0x00}, {init_squad_row, 112, 0x00}, {init_squad_row, 113, 0x00},
    {init_squad_row, 114, 0x00}, {init_squad_row, 115, 0x00}, {init_squad_row, 116, 0x00},
    {init_squad_row, 117, 0x00}, {init_squad_row, 118, 0x00}, {init_squad_row, 119, 0x00},
    {init_squad_row, 120, 0x00}, {init_squad_row, 121, 0x00}, {init_squad_row, 122, 0x00},
    {init_squad_row, 123, 0x00}, {init_squad_row, 124, 0x00}, {init_squad_row, 125, 0x00},
    {init_squad_row, 126, 0x00}, {init_squad_row, 127, 0x00}, {init_squad_row, 128, 0x00},
    {init_squad_row, 129, 0x00}, {init_squad_row, 130, 0x00}, {init_squad_row, 131, 0x00},
    {init_squad_row, 132, 0x00}, {init_squad_row, 133, 0x00}, {init_squad_row, 134, 0x00},
    {init_squad_row, 135, 0x00}, {init_squad_row, 136, 0x00}, {init_squad_row, 137, 0x00},
    {init_squad_row, 138, 0x00}, {init_squad_row, 139, 0x00}, {init_squad_row, 140, 0x00},
    {init_squad_row, 141, 0x00}, {init_squad_row, 142, 0x00}, {init_squad_row, 143, 0x00},
    {init_squad_row, 144, 0x00}, {init_squad_row, 145, 0x00}, {init_squad_row, 146, 0x00},
    {init_squad_row, 147, 0x00}, {init_squad_row, 148, 0x00}, {init_squad_row, 149, 0x00},
    {init_squad_row, 150, 0x00}, {init_squad_row, 151, 0x00}, {init_squad_row, 152, 0x00},
    {init_squad_row, 153, 0x00}, {init_squad_row, 154, 0x00}, {init_squad_row, 155, 0x00},
    {init_squad_row, 156, 0x00}, {init_squad_row, 157, 0x00}, {init_squad_row, 158, 0x00},
    {init_squad_row, 159, 0x00}, {init_squad_row, 160, 0x00}, {init_squad_row, 161, 0x00},
    {init_squad_row, 162, 0x00}, {init_squad_row, 163, 0x00}, {init_squad_row, 164, 0x00},
    {init_squad_row, 165, 0x00}, {init_squad_row, 166, 0x00}, {init_squad_row, 167, 0x00},
    {init_squad_row, 168, 0x00}, {init_squad_row, 169, 0x00}, {init_squad_row, 170, 0x00},
    {init_squad_row, 171, 0x00}, {init_squad_row, 172, 0x00}, {init_squad_row, 173, 0x00},
    {init_squad_row, 174, 0x00}, {init_squad_row, 175, 0x00}, {init_squad_row, 176, 0x00},
    {init_squad_row, 177, 0x00}, {init_squad_row, 178, 0x00}, {init_squad_row, 179, 0x00},
    {init_squad_row, 180, 0x87}, {init_squad_row, 184, 0x00}, {init_squad_row, 185, 0x00},
    {init_squad_row, 186, 0x00}, {init_squad_row, 187, 0x00}, {init_squad_row, 188, 0x00},
    {init_squad_row, 189, 0x00}, {init_squad_row, 190, 0x00}, {init_squad_row, 191, 0x00},
    {init_squad_row, 192, 0x00}, {init_squad_row, 193, 0x00}, {init_squad_row, 194, 0x00},
    {init_squad_row, 195, 0x00},
};

// End of reference cases jxgknjxzmk.
// Reference cases, generated: set xwkqrnksvv, 2 cases. Do not edit by hand.
enum FreeSquadsBuffer : int8_t { free_squads_seat, free_squads_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeSquadsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreeSquadsCase {
    FreeSquadsRef player{};
    FreeSquadsRef seat_table{};
    uint32_t table_first[3]{};
    uint32_t table_last[3]{};
    /// Index into free_squads_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_squads_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FreeSquadsCase free_squads_cases[] = {
    {{free_squads_seat, 0},
     {free_squads_table, 0},
     {256u, 264u, 272u},
     {544u, 552u, 576u},
     0,
     13,
     0,
     101},
    {{free_squads_seat, 0}, {-1, 0}, {0u, 0u, 0u}, {1024u, 1024u, 1032u}, 13, 0, 101, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreeSquadsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FreeSquadsChange free_squads_changes[] = {
    {free_squads_seat, 133, 0x00},
    {free_squads_seat, 135, 0x00},
    {free_squads_table, 185, 0x00},
    {free_squads_table, 188, 0x00},
    {free_squads_table, 189, 0x00},
    {free_squads_table, 192, 0x00},
    {free_squads_table, 193, 0x00},
    {free_squads_table, 19588, 0x00},
    {free_squads_table, 19589, 0x00},
    {free_squads_table, 19592, 0x00},
    {free_squads_table, 19593, 0x00},
    {free_squads_table, 19596, 0x00},
    {free_squads_table, 19597, 0x00},
};

enum FreeSquadsCalled : uint8_t { free_squads_calls_drop_list, free_squads_calls_drop_table };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreeSquadsCall {
    FreeSquadsCalled called{};
    uint8_t argument_count{};
    FreeSquadsRef arguments[1]{};
    FreeSquadsRef result{};
};

inline constexpr FreeSquadsCall free_squads_calls[] = {
    {free_squads_calls_drop_list, 1, {{-1, 256}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 0}}, {-1, 0}},
    {free_squads_calls_drop_list, 1, {{-1, 544}}, {-1, 0}},
    {free_squads_calls_drop_table, 1, {{free_squads_table, 0}}, {-1, 0}},
};

// End of reference cases xwkqrnksvv.
// Reference cases, generated: set jrmztktgkp, 7 cases. Do not edit by hand.
enum ReadFieldBuffer : int8_t { read_field_seat, read_field_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadFieldRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadFieldCase {
    ReadFieldRef player{};
    int32_t index{};
    ReadFieldRef seat_table{};
    int32_t table_first{};
    int32_t table_last{};
    int32_t result{};
};

inline constexpr ReadFieldCase read_field_cases[] = {
    {{read_field_seat, 0}, 1, {read_field_table, 0}, -2147483647, 1985229328, -2147483647},
    {{read_field_seat, 0}, 99, {read_field_table, 0}, -2147483647, 1985229328, 1985229328},
    {{read_field_seat, 0}, 0, {read_field_table, 0}, -2147483647, 1985229328, 0},
    {{read_field_seat, 0}, 100, {read_field_table, 0}, -2147483647, 1985229328, 0},
    {{read_field_seat, 0}, -1, {read_field_table, 0}, -2147483647, 1985229328, 0},
    {{-1, 0}, 1, {read_field_table, 0}, -2147483647, 1985229328, 0},
    {{read_field_seat, 0}, 1, {-1, 0}, -2147483647, 1985229328, 0},
};

// End of reference cases jrmztktgkp.
// Reference cases, generated: set gsngzpggrk, 10 cases. Do not edit by hand.
enum ReadValueBuffer : int8_t { read_value_seat, read_value_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadValueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadValueCase {
    ReadValueRef player{};
    int32_t index{};
    int32_t slot{};
    ReadValueRef seat_table{};
    int32_t table_first{};
    int32_t table_last{};
    int32_t result{};
};

inline constexpr ReadValueCase read_value_cases[] = {
    {{read_value_seat, 0}, 1, 0, {read_value_table, 0}, -2147483647, 1985229328, -2147483647},
    {{read_value_seat, 0}, 99, 7, {read_value_table, 0}, -2147483647, 1985229328, 1985229328},
    {{read_value_seat, 0}, 0, 0, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, 100, 0, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, -1, 0, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{-1, 0}, 1, 0, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, 1, 0, {-1, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, 1, 8, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, 1, -1, {read_value_table, 0}, -2147483647, 1985229328, 0},
    {{read_value_seat, 0}, 7, 4, {read_value_table, 0}, -2147483647, 1985229328, -1515870811},
};

// End of reference cases gsngzpggrk.
// Reference cases, generated: set hvyjprhxpm, 10 cases. Do not edit by hand.
enum WriteValueBuffer : int8_t { write_value_seat, write_value_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteValueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteValueCase {
    WriteValueRef player{};
    int32_t index{};
    int32_t slot{};
    int32_t value{};
    WriteValueRef seat_table{};
    /// Index into write_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WriteValueCase write_value_cases[] = {
    {{write_value_seat, 0}, 1, 0, -2128394905, {write_value_table, 0}, 0, 4},
    {{write_value_seat, 0}, 99, 7, 1985229328, {write_value_table, 0}, 4, 4},
    {{write_value_seat, 0}, 0, 0, -2128394905, {write_value_table, 0}, 8, 0},
    {{write_value_seat, 0}, 100, 0, -2128394905, {write_value_table, 0}, 8, 0},
    {{write_value_seat, 0}, -1, 0, -2128394905, {write_value_table, 0}, 8, 0},
    {{-1, 0}, 1, 0, -2128394905, {write_value_table, 0}, 8, 0},
    {{write_value_seat, 0}, 1, 0, -2128394905, {-1, 0}, 8, 0},
    {{write_value_seat, 0}, 1, 8, -2128394905, {write_value_table, 0}, 8, 0},
    {{write_value_seat, 0}, 1, -1, -2128394905, {write_value_table, 0}, 8, 0},
    {{write_value_seat, 0}, 7, 4, -2128394905, {write_value_table, 0}, 8, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WriteValueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WriteValueChange write_value_changes[] = {
    {write_value_table, 208, 0x67},
    {write_value_table, 209, 0x45},
    {write_value_table, 210, 0x23},
    {write_value_table, 211, 0x81},
    {write_value_table, 19444, 0x10},
    {write_value_table, 19445, 0x32},
    {write_value_table, 19446, 0x54},
    {write_value_table, 19447, 0x76},
    {write_value_table, 1400, 0x67},
    {write_value_table, 1401, 0x45},
    {write_value_table, 1402, 0x23},
    {write_value_table, 1403, 0x81},
};

// End of reference cases hvyjprhxpm.
// Reference cases, generated: set pwmzrjswjy, 8 cases. Do not edit by hand.
enum SetMarkBuffer : int8_t { set_mark_seat, set_mark_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetMarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetMarkCase {
    SetMarkRef player{};
    int32_t index{};
    int32_t value{};
    SetMarkRef seat_table{};
    /// Index into set_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetMarkCase set_mark_cases[] = {
    {{set_mark_seat, 0}, 1, -2128394905, {set_mark_table, 0}, 0, 8},
    {{set_mark_seat, 0}, 99, 1985229328, {set_mark_table, 0}, 8, 8},
    {{set_mark_seat, 0}, 0, -2128394905, {set_mark_table, 0}, 16, 0},
    {{set_mark_seat, 0}, 100, -2128394905, {set_mark_table, 0}, 16, 0},
    {{set_mark_seat, 0}, -1, -2128394905, {set_mark_table, 0}, 16, 0},
    {{-1, 0}, 1, -2128394905, {set_mark_table, 0}, 16, 0},
    {{set_mark_seat, 0}, 1, -2128394905, {-1, 0}, 16, 0},
    {{set_mark_seat, 0}, 1, -1515870811, {set_mark_table, 0}, 16, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetMarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetMarkChange set_mark_changes[] = {
    {set_mark_table, 240, 0x67},
    {set_mark_table, 241, 0x45},
    {set_mark_table, 242, 0x23},
    {set_mark_table, 243, 0x81},
    {set_mark_table, 372, 0x01},
    {set_mark_table, 373, 0x00},
    {set_mark_table, 374, 0x00},
    {set_mark_table, 375, 0x00},
    {set_mark_table, 19448, 0x10},
    {set_mark_table, 19449, 0x32},
    {set_mark_table, 19450, 0x54},
    {set_mark_table, 19451, 0x76},
    {set_mark_table, 19580, 0x01},
    {set_mark_table, 19581, 0x00},
    {set_mark_table, 19582, 0x00},
    {set_mark_table, 19583, 0x00},
};

// End of reference cases pwmzrjswjy.
// Reference cases, generated: set qztwythyng, 36 cases. Do not edit by hand.
enum AssignSquadBuffer : int8_t {
    assign_squad_unit,
    assign_squad_seat,
    assign_squad_table,
    assign_squad_old,
    assign_squad_next,
    assign_squad_motion,
    assign_squad_nav,
    assign_squad_methods,
    assign_squad_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AssignSquadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AssignSquadCase {
    const char* name{};
    AssignSquadRef target{};
    int32_t index{};
    AssignSquadRef unit_motion{};
    AssignSquadRef unit_seat{};
    int32_t unit_index{};
    uint32_t unit_flags{};
    uint32_t seat_occupied{};
    AssignSquadRef seat_table{};
    uint8_t seat_status{};
    AssignSquadRef table_zero[3]{};
    AssignSquadRef table_old[3]{};
    AssignSquadRef table_next[3]{};
    AssignSquadRef old_units[4]{};
    uint32_t next_units[4]{};
    AssignSquadRef motion_navigator{};
    AssignSquadRef nav_methods{};
    uint8_t nav_flags{};
    uint8_t game_send{};
    AssignSquadRef match{};
    /// Index into assign_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into assign_squad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AssignSquadCase assign_squad_cases[] = {
    {"change squad",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     0,
     9,
     0,
     1},
    {"leave while held",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     4096u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     9,
     8,
     1,
     0},
    {"active leave",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     17,
     8,
     1,
     0},
    {"held",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16781312u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     25,
     0,
     1,
     0},
    {"inactive",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     1u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     25,
     0,
     1,
     0},
    {"no change",
     {assign_squad_unit, 0},
     1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     25,
     0,
     1,
     0},
    {"slot zero",
     {assign_squad_unit, 0},
     0,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     256u,
     {assign_squad_table, 0},
     2u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     3u,
     {assign_squad_game, 0},
     25,
     5,
     1,
     1},
    {"unlisted",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 12}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 1}, {-1, 2}, {-1, 3}, {-1, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     30,
     5,
     2,
     1},
    {"first match",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{assign_squad_unit, 0}, {-1, 61}, {assign_squad_unit, 0}, {-1, 170}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     35,
     9,
     3,
     1},
    {"from zero",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     0,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     2u,
     {assign_squad_game, 0},
     44,
     5,
     4,
     0},
    {"from negative",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     -1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     3u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     49,
     8,
     4,
     0},
    {"negative",
     {assign_squad_unit, 0},
     -2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     57,
     8,
     4,
     0},
    {"held negative",
     {assign_squad_unit, 0},
     -2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     4096u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     65,
     0,
     4,
     0},
    {"no seat in use",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     0u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     65,
     9,
     4,
     0},
    {"no motion",
     {assign_squad_unit, 0},
     2,
     {-1, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     74,
     9,
     4,
     0},
    {"no navigator",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {-1, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     83,
     9,
     4,
     0},
    {"first member",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     92,
     16,
     4,
     3},
    {"fill last",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 12}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     108,
     9,
     7,
     1},
    {"only member",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 4}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{assign_squad_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     117,
     6,
     8,
     1},
    {"empty",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 0}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     123,
     5,
     9,
     1},
    {"status zero",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     0u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     128,
     9,
     10,
     0},
    {"grow",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 8}, {assign_squad_next, 8}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     137,
     10,
     10,
     3},
    {"last squad",
     {assign_squad_unit, 0},
     99,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     147,
     16,
     13,
     3},
    {"leave last squad",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     99,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 0}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     163,
     5,
     16,
     1},
    {"missing before end",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 1}, {-1, 2}, {-1, 3}, {assign_squad_unit, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     168,
     6,
     17,
     1},
    {"past end",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 12}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 31}, {-1, 32}, {-1, 33}, {assign_squad_unit, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     174,
     5,
     18,
     1},
    {"forced inactive",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     0u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     179,
     8,
     19,
     0},
    {"from zero to none",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     0,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     187,
     4,
     19,
     0},
    {"held zero",
     {assign_squad_unit, 0},
     0,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16781312u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     191,
     0,
     19,
     0},
    {"dead zero",
     {assign_squad_unit, 0},
     0,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     0u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     191,
     0,
     19,
     0},
    {"empty reserved",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 0}, {assign_squad_next, 4}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     191,
     9,
     19,
     1},
    {"first squad",
     {assign_squad_unit, 0},
     1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     2,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 4}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 44}, {-1, 0}, {-1, 0}, {-1, 0}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     200,
     4,
     20,
     1},
    {"no squad",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     -1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     204,
     0,
     21,
     0},
    {"held active removal",
     {assign_squad_unit, 0},
     -1,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16781312u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 0},
     145u,
     1u,
     {assign_squad_game, 0},
     204,
     8,
     21,
     0},
    {"waypoint path",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 60},
     145u,
     1u,
     {assign_squad_game, 0},
     212,
     10,
     21,
     0},
    {"silent waypoint",
     {assign_squad_unit, 0},
     2,
     {assign_squad_motion, 0},
     {assign_squad_seat, 0},
     1,
     16777216u,
     1u,
     {assign_squad_table, 0},
     1u,
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{assign_squad_old, 0}, {assign_squad_old, 16}, {assign_squad_old, 16}},
     {{assign_squad_next, 0}, {assign_squad_next, 4}, {assign_squad_next, 16}},
     {{-1, 120}, {assign_squad_unit, 0}, {-1, 320}, {-1, 440}},
     {98u, 99u, 100u, 101u},
     {assign_squad_nav, 0},
     {assign_squad_methods, 60},
     145u,
     0u,
     {assign_squad_game, 0},
     222,
     9,
     21,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AssignSquadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AssignSquadChange assign_squad_changes[] = {
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0xff},
    {assign_squad_unit, 201, 0xff},    {assign_squad_unit, 202, 0xff},
    {assign_squad_unit, 203, 0xff},    {assign_squad_table, 384, 0x0c},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_unit, 200, 0xff},
    {assign_squad_unit, 201, 0xff},    {assign_squad_unit, 202, 0xff},
    {assign_squad_unit, 203, 0xff},    {assign_squad_table, 384, 0x0c},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_unit, 200, 0x00},
    {assign_squad_table, 384, 0x0c},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 580, 0x08},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 580, 0x08},
    {assign_squad_old, 0, 0xaa},       {assign_squad_old, 1, 0x00},
    {assign_squad_old, 3, 0x00},       {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 580, 0x08},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_unit, 201, 0x00},    {assign_squad_unit, 202, 0x00},
    {assign_squad_unit, 203, 0x00},    {assign_squad_table, 580, 0x08},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0xfe},
    {assign_squad_unit, 201, 0xff},    {assign_squad_unit, 202, 0xff},
    {assign_squad_unit, 203, 0xff},    {assign_squad_table, 384, 0x0c},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 580, 0x08},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 580, 0x08},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 577, 0x62},   {assign_squad_table, 579, 0x38},
    {assign_squad_table, 580, 0x04},   {assign_squad_table, 581, 0x62},
    {assign_squad_table, 583, 0x38},   {assign_squad_table, 584, 0x04},
    {assign_squad_table, 585, 0x62},   {assign_squad_table, 587, 0x38},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_next, 0, 0x00},
    {assign_squad_next, 1, 0x10},      {assign_squad_next, 3, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x10},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 12, 0x00},     {assign_squad_next, 13, 0x10},
    {assign_squad_next, 15, 0x38},     {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x00},   {assign_squad_table, 580, 0x08},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 580, 0x08},   {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 580, 0x0c},
    {assign_squad_table, 584, 0x10},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 8, 0x00},      {assign_squad_next, 9, 0x10},
    {assign_squad_next, 11, 0x38},     {assign_squad_unit, 200, 0x63},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 19589, 0x62},
    {assign_squad_table, 19591, 0x38}, {assign_squad_table, 19592, 0x04},
    {assign_squad_table, 19593, 0x62}, {assign_squad_table, 19595, 0x38},
    {assign_squad_table, 19596, 0x04}, {assign_squad_table, 19597, 0x62},
    {assign_squad_table, 19599, 0x38}, {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 0, 0x00},      {assign_squad_next, 1, 0x10},
    {assign_squad_next, 3, 0x38},      {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 580, 0x08},   {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_next, 4, 0x00},
    {assign_squad_next, 5, 0x10},      {assign_squad_next, 7, 0x38},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 580, 0x08},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_unit, 200, 0xff},
    {assign_squad_unit, 201, 0xff},    {assign_squad_unit, 202, 0xff},
    {assign_squad_unit, 203, 0xff},    {assign_squad_table, 384, 0x0c},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_unit, 200, 0xff},
    {assign_squad_unit, 201, 0xff},    {assign_squad_unit, 202, 0xff},
    {assign_squad_unit, 203, 0xff},    {assign_squad_unit, 200, 0x02},
    {assign_squad_table, 384, 0x0c},   {assign_squad_table, 580, 0x04},
    {assign_squad_old, 4, 0xb8},       {assign_squad_old, 5, 0x01},
    {assign_squad_old, 7, 0x00},       {assign_squad_next, 0, 0x00},
    {assign_squad_next, 1, 0x10},      {assign_squad_next, 3, 0x38},
    {assign_squad_unit, 200, 0x01},    {assign_squad_table, 384, 0x08},
    {assign_squad_old, 5, 0x10},       {assign_squad_old, 7, 0x38},
    {assign_squad_unit, 200, 0xff},    {assign_squad_unit, 201, 0xff},
    {assign_squad_unit, 202, 0xff},    {assign_squad_unit, 203, 0xff},
    {assign_squad_table, 384, 0x0c},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},      {assign_squad_nav, 276, 0x99},
    {assign_squad_unit, 200, 0x02},    {assign_squad_table, 384, 0x0c},
    {assign_squad_table, 580, 0x08},   {assign_squad_old, 4, 0xb8},
    {assign_squad_old, 5, 0x01},       {assign_squad_old, 7, 0x00},
    {assign_squad_next, 4, 0x00},      {assign_squad_next, 5, 0x10},
    {assign_squad_next, 7, 0x38},
};

enum AssignSquadCalled : uint8_t {
    assign_squad_calls_notify,
    assign_squad_calls_reserve,
    assign_squad_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AssignSquadCall {
    AssignSquadCalled called{};
    uint8_t argument_count{};
    AssignSquadRef arguments[1]{};
    AssignSquadRef result{};
};

inline constexpr AssignSquadCall assign_squad_calls[] = {
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_reserve, 1, {{-1, 4}}, {assign_squad_next, 0}},
    {assign_squad_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_reserve, 1, {{-1, 16}}, {assign_squad_next, 0}},
    {assign_squad_calls_release, 1, {{assign_squad_next, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_reserve, 1, {{-1, 4}}, {assign_squad_next, 0}},
    {assign_squad_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
    {assign_squad_calls_notify, 1, {{assign_squad_nav, 0}}, {-1, 0}},
};
// End of reference cases qztwythyng.

/// Applies only the recorded changes, so the comparison covers untouched bytes too.
template <class Record>
void expect_bytes(
    const Record& before, const Record& after, int buffer, const auto& sample, const auto& changes
) {
    auto expected = before;
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change :
         std::span(changes).subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    OA_CHECK(std::memcmp(&after, &expected, sizeof expected) == 0);
}

/// Fills the fields and padding with a nonzero pattern.
void fill_record(auto& record) {
    std::memset(static_cast<void*>(&record), 0xa5, sizeof record);
}

void check_init() {
    for (const auto& c : init_squad_cases) {
        orders::SquadState row{};
        fill_record(row);
        const auto before = row;
        OA_CHECK(c.target.buffer == init_squad_row && c.target.offset == 0);
        auto& result = sim_init_squad_record(row, c.seat, c.index);
        OA_CHECK(c.result.buffer == init_squad_row && c.result.offset == 0 && &result == &row);
        expect_bytes(before, row, init_squad_row, c, init_squad_changes);
    }
}

/// The two buffers of a command are the player and its squad table, in that order.
struct Command {
    KingdomsPlayer seat{};
    SquadTable table{};

    const KingdomsPlayer* prepare(const auto& c) {
        fill_record(table);
        seat.squads = c.seat_table.buffer == 1 ? 0x38001200u : 0u;
        return c.player.buffer == 0 ? &seat : nullptr;
    }
};

void check_values() {
    Command state{};
    for (const auto& c : write_value_cases) {
        const auto* seat = state.prepare(c);
        const auto before = state.table;
        sim_set_squad_dword(seat, c.index, c.slot, c.value, state.table);
        expect_bytes(before, state.table, write_value_table, c, write_value_changes);
    }
    for (const auto& c : read_value_cases) {
        const auto* seat = state.prepare(c);
        state.table[1].values[0] = c.table_first;
        state.table[99].values[7] = c.table_last;
        OA_CHECK(sim_squad_dword(seat, c.index, c.slot, state.table) == c.result);
    }
    for (const auto& c : read_field_cases) {
        const auto* seat = state.prepare(c);
        state.table[1].formation = c.table_first;
        state.table[99].formation = c.table_last;
        OA_CHECK(sim_squad_field(seat, c.index, state.table) == c.result);
    }
    for (const auto& c : set_mark_cases) {
        const auto* seat = state.prepare(c);
        const auto before = state.table;
        sim_set_squad_mark(seat, c.index, c.value, state.table);
        expect_bytes(before, state.table, set_mark_table, c, set_mark_changes);
    }
}

void set_bounds(orders::SquadState& row, const uint32_t (&bounds)[3]) {
    row.units_begin = bounds[0];
    row.units_end = bounds[1];
    row.units_limit = bounds[2];
}

void check_free() {
    for (const auto& c : free_squads_cases) {
        KingdomsPlayer seat{};
        SquadTable table{};
        OA_CHECK(c.player.buffer == free_squads_seat);
        seat.squads = c.seat_table.buffer == free_squads_table ? 0x38001200u : 0u;
        set_bounds(table[0], c.table_first);
        set_bounds(table[99], c.table_last);
        const auto before = table;
        const auto owner = seat;
        sim_free_squads(seat, table);
        expect_bytes(owner, seat, free_squads_seat, c, free_squads_changes);
        expect_bytes(before, table, free_squads_table, c, free_squads_changes);

        // Each release removes the corresponding reference from the seat's storage.
        size_t index = 0;
        for (const auto& call : std::span(free_squads_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.argument_count == 1);
            if (call.called == free_squads_calls_drop_list) {
                OA_CHECK(index < 100);
                OA_CHECK(before[index].units_begin == call.arguments[0].offset);
                OA_CHECK(table[index].units_begin == 0);
                ++index;
            } else {
                OA_CHECK(index == 100);
                OA_CHECK(call.arguments[0].buffer == c.seat_table.buffer);
                OA_CHECK(seat.squads == 0);
            }
        }
    }
}

/// Resolves the fixture's 32-bit positions, including those in the recorded bytes.
constexpr oa_ref32 positions[] = {
    0x38001000u,
    0x38001200u,
    0x38001400u,
    0x38006100u,
    0x38006200u,
    0x38006300u,
    0x38006400u,
    0x38006600u,
    0x38006700u
};

oa_ref32 position(AssignSquadRef ref) {
    return (ref.buffer < 0 ? 0u : positions[ref.buffer]) + static_cast<uint32_t>(ref.offset);
}

void set_bounds(orders::SquadState& row, const AssignSquadRef (&bounds)[3]) {
    row.units_begin = position(bounds[0]);
    row.units_end = position(bounds[1]);
    row.units_limit = position(bounds[2]);
}

struct Notification {
    const KingdomsUnit& unit;
    movement::Navigator& path;
    oa_ref32 navigator{};
    uint32_t index{};
    unsigned count{};
};

void notify(void* context, oa_ref32 navigator) {
    auto& event = *static_cast<Notification*>(context);
    if (event.path.kind == movement::navigator_kind_waypoint_path) {
        OA_CHECK(navigator == positions[assign_squad_nav]);
        event.path.flags |= movement::path_mark_changed;
        return;
    }
    event.navigator = navigator;
    event.index = event.unit.squad_index;
    ++event.count;
}

void check_assignment() {
    for (const auto& c : assign_squad_cases) {
        std::printf("squad assignment: %s\n", c.name);
        KingdomsGame game{};
        game.send_enable = c.game_send;
        KingdomsPlayer seat{};
        seat.squads = position(c.seat_table);
        seat.occupied = c.seat_occupied;
        seat.status = c.seat_status;
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.motion = position(c.unit_motion);
        unit.seat = position(c.unit_seat);
        unit.squad_index = static_cast<uint32_t>(c.unit_index);
        movement::Motion motion{};
        motion.navigator = position(c.motion_navigator);
        OA_CHECK(c.match.buffer == assign_squad_game && c.unit_seat.buffer == assign_squad_seat);
        OA_CHECK(
            c.seat_table.buffer == assign_squad_table &&
            c.nav_methods.buffer == assign_squad_methods
        );
        SquadTable table{};
        set_bounds(table[0], c.table_zero);
        set_bounds(table[1], c.table_old);
        set_bounds(table[2], c.table_next);
        std::array<oa_ref32, 4> old{}, next{};
        for (size_t i = 0; i < 4; ++i) {
            old[i] = position(c.old_units[i]);
            next[i] = c.next_units[i];
        }
        SquadLists lists{};
        lists[0] = lists[1] = {positions[assign_squad_old], old};
        lists[2] = lists[99] = {positions[assign_squad_next], next};
        const auto before = unit;
        const auto table_before = table;
        const auto initial_old = old;
        const auto initial_next = next;
        movement::Navigator path{};
        path.kind = c.nav_methods.offset == 60 ? movement::navigator_kind_waypoint_path
                                               : movement::navigator_kind_base;
        path.flags = c.nav_flags;
        const auto path_before = path;
        Notification event{unit, path};
        sim_assign_unit_squad(
            unit,
            position(c.target),
            c.index,
            game,
            seat,
            table,
            lists,
            unit.motion ? &motion : nullptr,
            {&event, notify}
        );
        expect_bytes(path_before, path, assign_squad_nav, c, assign_squad_changes);
        expect_bytes(before, unit, assign_squad_unit, c, assign_squad_changes);
        expect_bytes(table_before, table, assign_squad_table, c, assign_squad_changes);
        expect_bytes(initial_old, old, assign_squad_old, c, assign_squad_changes);
        expect_bytes(initial_next, next, assign_squad_next, c, assign_squad_changes);

        unsigned notifications = 0;
        for (const auto& call : std::span(assign_squad_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.argument_count == 1);
            switch (call.called) {
            case assign_squad_calls_notify:
                OA_CHECK(event.navigator == position(call.arguments[0]));
                OA_CHECK(event.index == unit.squad_index);
                ++notifications;
                break;
            case assign_squad_calls_reserve:
                OA_CHECK(table[c.index].units_begin == position(call.result));
                OA_CHECK(
                    table[c.index].units_limit - table[c.index].units_begin ==
                    position(call.arguments[0])
                );
                break;
            case assign_squad_calls_release:
                OA_CHECK(table_before[c.index].units_begin == position(call.arguments[0]));
                break;
            }
        }
        OA_CHECK(event.count == notifications);
    }
}

#ifndef _WIN32
/// Checks the engine's diagnostics for exhausted storage and missing bindings.
void expect_stop(const char* diagnostic, auto run) {
    int fds[2]{};
    if (pipe(fds) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        close(fds[1]);
        run();
        _exit(0);
    }
    close(fds[1]);
    char message[128]{};
    const auto size = read(fds[0], message, sizeof message - 1);
    close(fds[0]);
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        OA_CHECK(size > 0 && std::strstr(message, diagnostic) != nullptr);
    }
}

void check_bindings() {
    KingdomsGame game{};
    KingdomsPlayer seat{};
    KingdomsUnit unit{};
    unit.flags = 0x01000000u;
    SquadTable table{};
    SquadLists lists{};
    movement::Motion motion{};
    auto assign = [&](int32_t index, const movement::Motion* resolved) {
        sim_assign_unit_squad(unit, 1, index, game, seat, table, lists, resolved, {});
    };
    expect_stop("squad unit list", [&] { assign(1, nullptr); });
    expect_stop("squad unit list", [&] { assign(100, nullptr); });
    unit.squad_index = 100;
    expect_stop("squad unit list", [&] { assign(-1, nullptr); });
    std::array<oa_ref32, 4> members{};
    lists[1] = {16, std::span(members).first(3)};
    unit.squad_index = 0;
    table[1].units_begin = 16;
    table[1].units_end = table[1].units_limit = 24;
    expect_stop("squad unit list", [&] { assign(1, nullptr); });
    unit.squad_index = 1;
    table[1].units_end = 32;
    expect_stop("squad unit list", [&] { assign(-1, nullptr); });
    unit.squad_index = 0;
    lists[2] = {16, members};
    game.send_enable = 1;
    seat.status = 1;
    seat.occupied = 1;
    unit.motion = 8;
    motion.navigator = 4;
    expect_stop("squad unit motion", [&] { assign(2, nullptr); });
    expect_stop("notify_navigator", [&] { assign(2, &motion); });
}
#endif

} // namespace

void check_squads() {
    OA_CHECK(not_implemented_routines().empty());
    check_init();
    check_free();
    check_values();
    check_assignment();
#ifndef _WIN32
    check_bindings();
#endif
}

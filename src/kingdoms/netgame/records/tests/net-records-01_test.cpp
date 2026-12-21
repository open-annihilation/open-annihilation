// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared bit packing, map changes, record layout and missing match services.

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/netgame/match_records/shaped.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <span>
#include <string_view>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

// Reference cases, generated: set zyzpgkwngw, 2 cases. Do not edit by hand.
enum GrowBuffer : int8_t { grow_writer, grow_words, grow_expanded };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GrowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GrowCase {
    const char* name{};
    GrowRef stream{};
    uint32_t writer_index{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    GrowRef writer_data{};
    uint32_t writer_storage{};
    uint32_t writer_first{};
    uint32_t words_low{};
    uint32_t words_high{};
    /// Index into grow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GrowCase grow_cases[] = {
    {"inline",
     {grow_writer, 0},
     1u,
     0u,
     1u,
     {grow_writer, 16},
     939528208u,
     2452903544u,
     0u,
     0u,
     0,
     7,
     0,
     1},
    {"external",
     {grow_writer, 0},
     2u,
     0u,
     2u,
     {grow_words, 0},
     939528448u,
     0u,
     305419896u,
     2882400018u,
     7,
     10,
     1,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GrowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GrowChange grow_changes[] = {
    {grow_writer, 8, 0x02},
    {grow_writer, 12, 0x00},
    {grow_writer, 13, 0x12},
    {grow_expanded, 0, 0x78},
    {grow_expanded, 1, 0x56},
    {grow_expanded, 2, 0x34},
    {grow_expanded, 3, 0x92},
    {grow_writer, 8, 0x04},
    {grow_writer, 13, 0x12},
    {grow_expanded, 0, 0x78},
    {grow_expanded, 1, 0x56},
    {grow_expanded, 2, 0x34},
    {grow_expanded, 3, 0x12},
    {grow_expanded, 4, 0x12},
    {grow_expanded, 5, 0xef},
    {grow_expanded, 6, 0xcd},
    {grow_expanded, 7, 0xab},
};

enum GrowCalled : uint8_t { grow_calls_allocate, grow_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GrowCall {
    GrowCalled called{};
    uint8_t argument_count{};
    GrowRef arguments[1]{};
    GrowRef result{};
};

inline constexpr GrowCall grow_calls[] = {
    {grow_calls_allocate, 1, {{-1, 4}}, {grow_expanded, 0}},
    {grow_calls_allocate, 1, {{-1, 4}}, {grow_expanded, 0}},
    {grow_calls_release, 1, {{grow_words, 0}}, {-1, 0}},
};
// End of reference cases zyzpgkwngw.

// Reference cases, generated: set mqtphxvyxs, 12 cases. Do not edit by hand.
enum PackBuffer : int8_t { pack_writer, pack_words, pack_expanded };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PackCase {
    const char* name{};
    PackRef stream{};
    uint32_t value{};
    uint32_t count{};
    uint32_t writer_index{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    PackRef writer_data{};
    uint32_t writer_storage{};
    uint32_t writer_first{};
    uint32_t words_low{};
    uint32_t words_high{};
    /// Index into pack_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pack_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PackCase pack_cases[] = {
    {"zero",
     {pack_writer, 0},
     65535u,
     0u,
     0u,
     13u,
     1u,
     {pack_writer, 16},
     939528208u,
     257u,
     0u,
     0u,
     0,
     0,
     0,
     0},
    {"masked",
     {pack_writer, 0},
     4294966955u,
     9u,
     0u,
     5u,
     1u,
     {pack_writer, 16},
     939528208u,
     21u,
     0u,
     0u,
     0,
     3,
     0,
     0},
    {"last bit free",
     {pack_writer, 0},
     4294967295u,
     31u,
     0u,
     0u,
     1u,
     {pack_writer, 16},
     939528208u,
     0u,
     0u,
     0u,
     3,
     5,
     0,
     0},
    {"aligned",
     {pack_writer, 0},
     2452903544u,
     32u,
     0u,
     0u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     4294967295u,
     3735928559u,
     8,
     9,
     0,
     0},
    {"exact",
     {pack_writer, 0},
     14u,
     3u,
     0u,
     29u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     1193046u,
     287454020u,
     17,
     7,
     0,
     0},
    {"split",
     {pack_writer, 0},
     4275878552u,
     19u,
     0u,
     27u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     17185u,
     4294967295u,
     24,
     7,
     0,
     0},
    {"full split",
     {pack_writer, 0},
     1985229329u,
     32u,
     0u,
     31u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     19088743u,
     4294967295u,
     31,
     6,
     0,
     0},
    {"last word",
     {pack_writer, 0},
     109u,
     7u,
     1u,
     3u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     305419896u,
     5u,
     37,
     3,
     0,
     0},
    {"grow inline",
     {pack_writer, 0},
     2452903544u,
     32u,
     0u,
     0u,
     1u,
     {pack_writer, 16},
     939528208u,
     0u,
     0u,
     0u,
     40,
     16,
     0,
     1},
    {"grow split",
     {pack_writer, 0},
     427u,
     9u,
     0u,
     30u,
     1u,
     {pack_writer, 16},
     939528208u,
     74565u,
     0u,
     0u,
     56,
     14,
     1,
     1},
    {"grow external",
     {pack_writer, 0},
     2882400018u,
     32u,
     1u,
     0u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     305419896u,
     0u,
     70,
     19,
     2,
     2},
    {"grow on exact fit",
     {pack_writer, 0},
     43981u,
     16u,
     1u,
     16u,
     2u,
     {pack_words, 0},
     939528448u,
     0u,
     305419896u,
     61202u,
     89,
     18,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PackChange pack_changes[] = {
    {pack_writer, 4, 0x0e},    {pack_writer, 16, 0x75},   {pack_writer, 17, 0x15},
    {pack_writer, 4, 0x1f},    {pack_writer, 16, 0xff},   {pack_writer, 17, 0xff},
    {pack_writer, 18, 0xff},   {pack_writer, 19, 0x7f},   {pack_writer, 0, 0x01},
    {pack_words, 0, 0x78},     {pack_words, 1, 0x56},     {pack_words, 2, 0x34},
    {pack_words, 3, 0x92},     {pack_words, 4, 0x00},     {pack_words, 5, 0x00},
    {pack_words, 6, 0x00},     {pack_words, 7, 0x00},     {pack_writer, 0, 0x01},
    {pack_writer, 4, 0x00},    {pack_words, 3, 0xc0},     {pack_words, 4, 0x00},
    {pack_words, 5, 0x00},     {pack_words, 6, 0x00},     {pack_words, 7, 0x00},
    {pack_writer, 0, 0x01},    {pack_writer, 4, 0x0e},    {pack_words, 3, 0xc0},
    {pack_words, 4, 0xd4},     {pack_words, 5, 0x25},     {pack_words, 6, 0x00},
    {pack_words, 7, 0x00},     {pack_writer, 0, 0x01},    {pack_words, 3, 0x81},
    {pack_words, 4, 0x08},     {pack_words, 5, 0x19},     {pack_words, 6, 0x2a},
    {pack_words, 7, 0x3b},     {pack_writer, 4, 0x0a},    {pack_words, 4, 0x6d},
    {pack_words, 5, 0x03},     {pack_writer, 0, 0x01},    {pack_writer, 8, 0x02},
    {pack_writer, 12, 0x00},   {pack_writer, 13, 0x12},   {pack_writer, 16, 0x78},
    {pack_writer, 17, 0x56},   {pack_writer, 18, 0x34},   {pack_writer, 19, 0x92},
    {pack_expanded, 0, 0x78},  {pack_expanded, 1, 0x56},  {pack_expanded, 2, 0x34},
    {pack_expanded, 3, 0x92},  {pack_expanded, 4, 0x00},  {pack_expanded, 5, 0x00},
    {pack_expanded, 6, 0x00},  {pack_expanded, 7, 0x00},  {pack_writer, 0, 0x01},
    {pack_writer, 4, 0x07},    {pack_writer, 8, 0x02},    {pack_writer, 12, 0x00},
    {pack_writer, 13, 0x12},   {pack_writer, 19, 0xc0},   {pack_expanded, 0, 0x45},
    {pack_expanded, 1, 0x23},  {pack_expanded, 2, 0x01},  {pack_expanded, 3, 0xc0},
    {pack_expanded, 4, 0x6a},  {pack_expanded, 5, 0x00},  {pack_expanded, 6, 0x00},
    {pack_expanded, 7, 0x00},  {pack_writer, 0, 0x02},    {pack_writer, 8, 0x04},
    {pack_writer, 13, 0x12},   {pack_words, 4, 0x12},     {pack_words, 5, 0xef},
    {pack_words, 6, 0xcd},     {pack_words, 7, 0xab},     {pack_expanded, 0, 0x78},
    {pack_expanded, 1, 0x56},  {pack_expanded, 2, 0x34},  {pack_expanded, 3, 0x12},
    {pack_expanded, 4, 0x12},  {pack_expanded, 5, 0xef},  {pack_expanded, 6, 0xcd},
    {pack_expanded, 7, 0xab},  {pack_expanded, 8, 0x00},  {pack_expanded, 9, 0x00},
    {pack_expanded, 10, 0x00}, {pack_expanded, 11, 0x00}, {pack_writer, 0, 0x02},
    {pack_writer, 4, 0x00},    {pack_writer, 8, 0x04},    {pack_writer, 13, 0x12},
    {pack_words, 6, 0xcd},     {pack_words, 7, 0xab},     {pack_expanded, 0, 0x78},
    {pack_expanded, 1, 0x56},  {pack_expanded, 2, 0x34},  {pack_expanded, 3, 0x12},
    {pack_expanded, 4, 0x12},  {pack_expanded, 5, 0xef},  {pack_expanded, 6, 0xcd},
    {pack_expanded, 7, 0xab},  {pack_expanded, 8, 0x00},  {pack_expanded, 9, 0x00},
    {pack_expanded, 10, 0x00}, {pack_expanded, 11, 0x00},
};

enum PackCalled : uint8_t { pack_calls_allocate, pack_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PackCall {
    PackCalled called{};
    uint8_t argument_count{};
    PackRef arguments[1]{};
    PackRef result{};
};

inline constexpr PackCall pack_calls[] = {
    {pack_calls_allocate, 1, {{-1, 4}}, {pack_expanded, 0}},
    {pack_calls_allocate, 1, {{-1, 4}}, {pack_expanded, 0}},
    {pack_calls_allocate, 1, {{-1, 4}}, {pack_expanded, 0}},
    {pack_calls_release, 1, {{pack_words, 0}}, {-1, 0}},
    {pack_calls_allocate, 1, {{-1, 4}}, {pack_expanded, 0}},
    {pack_calls_release, 1, {{pack_words, 0}}, {-1, 0}},
};
// End of reference cases mqtphxvyxs.

// Reference cases, generated: set pqghxsxtvw, 4 cases. Do not edit by hand.
enum BurnBuffer : int8_t {
    burn_game,
    burn_plots,
    burn_animations,
    burn_definitions,
    burn_mission,
    burn_sprite
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BurnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BurnCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t received{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    uint8_t game_status{};
    uint32_t game_other{};
    uint8_t game_role{};
    uint32_t game_second{};
    BurnRef game_animations{};
    BurnRef game_plots{};
    BurnRef game_definitions{};
    BurnRef game_session{};
    int16_t animations_next{};
    int16_t animations_prev{};
    BurnRef definitions_handle{};
    uint32_t definitions_sequence{};
    uint16_t definitions_spark{};
    uint32_t mission_kind{};
    uint16_t sprite_frames{};
    uint16_t sprite_repeat{};
    uint16_t sprite_duration{};
    BurnRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into burn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BurnCase burn_cases[] = {
    {"local",
     258,
     1,
     0,
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {burn_animations, 0},
     {burn_plots, 0},
     {burn_definitions, 0},
     {burn_mission, 0},
     -1,
     -1,
     {burn_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {burn_game, 0},
     7u,
     true,
     117649u,
     0,
     19,
     0,
     1},
    {"computer past remote",
     17,
     3,
     0,
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     3u,
     2882360952u,
     2u,
     1u,
     {burn_animations, 0},
     {burn_plots, 0},
     {burn_definitions, 0},
     {burn_mission, 0},
     -1,
     -1,
     {burn_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {burn_game, 0},
     7u,
     true,
     117649u,
     19,
     18,
     1,
     1},
    {"received",
     5,
     2,
     1,
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {burn_animations, 0},
     {burn_plots, 0},
     {burn_definitions, 0},
     {burn_mission, 0},
     -1,
     -1,
     {burn_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {burn_game, 0},
     7u,
     true,
     117649u,
     37,
     18,
     2,
     0},
    {"no echo",
     2,
     1,
     2,
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {burn_animations, 0},
     {burn_plots, 0},
     {burn_definitions, 0},
     {burn_mission, 0},
     -1,
     -1,
     {burn_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {burn_game, 0},
     7u,
     true,
     117649u,
     55,
     18,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BurnChange burn_changes[] = {
    {burn_game, 106108, 0x00},   {burn_game, 106109, 0x00},   {burn_game, 106110, 0x00},
    {burn_game, 106111, 0x00},   {burn_game, 106116, 0xff},   {burn_game, 106117, 0xff},
    {burn_game, 106118, 0xff},   {burn_game, 106119, 0xff},   {burn_plots, 7265, 0x08},
    {burn_animations, 6, 0x15},  {burn_animations, 8, 0x01},  {burn_animations, 13, 0xed},
    {burn_animations, 14, 0x01}, {burn_animations, 15, 0x38}, {burn_animations, 40, 0x02},
    {burn_animations, 41, 0x01}, {burn_animations, 42, 0x01}, {burn_animations, 68, 0x0a},
    {burn_animations, 93, 0x01}, {burn_game, 106108, 0x00},   {burn_game, 106109, 0x00},
    {burn_game, 106110, 0x00},   {burn_game, 106111, 0x00},   {burn_game, 106116, 0xff},
    {burn_game, 106117, 0xff},   {burn_game, 106118, 0xff},   {burn_game, 106119, 0xff},
    {burn_plots, 11171, 0x08},   {burn_animations, 6, 0x15},  {burn_animations, 8, 0x01},
    {burn_animations, 13, 0xed}, {burn_animations, 14, 0x01}, {burn_animations, 15, 0x38},
    {burn_animations, 40, 0x11}, {burn_animations, 42, 0x03}, {burn_animations, 68, 0x0a},
    {burn_animations, 93, 0x01}, {burn_game, 106108, 0x00},   {burn_game, 106109, 0x00},
    {burn_game, 106110, 0x00},   {burn_game, 106111, 0x00},   {burn_game, 106116, 0xff},
    {burn_game, 106117, 0xff},   {burn_game, 106118, 0xff},   {burn_game, 106119, 0xff},
    {burn_plots, 7363, 0x08},    {burn_animations, 6, 0x15},  {burn_animations, 8, 0x01},
    {burn_animations, 13, 0xed}, {burn_animations, 14, 0x01}, {burn_animations, 15, 0x38},
    {burn_animations, 40, 0x05}, {burn_animations, 42, 0x02}, {burn_animations, 68, 0x0a},
    {burn_animations, 93, 0x09}, {burn_game, 106108, 0x00},   {burn_game, 106109, 0x00},
    {burn_game, 106110, 0x00},   {burn_game, 106111, 0x00},   {burn_game, 106116, 0xff},
    {burn_game, 106117, 0xff},   {burn_game, 106118, 0xff},   {burn_game, 106119, 0xff},
    {burn_plots, 3681, 0x08},    {burn_animations, 6, 0x15},  {burn_animations, 8, 0x01},
    {burn_animations, 13, 0xed}, {burn_animations, 14, 0x01}, {burn_animations, 15, 0x38},
    {burn_animations, 40, 0x02}, {burn_animations, 42, 0x01}, {burn_animations, 68, 0x0a},
    {burn_animations, 93, 0x01},
};

enum BurnCalled : uint8_t { burn_calls_broadcast };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BurnCall {
    BurnCalled called{};
    uint8_t argument_count{};
    BurnRef arguments[3]{};
    BurnRef result{};
};

inline constexpr BurnCall burn_calls[] = {
    {burn_calls_broadcast, 3, {{-1, 305419896}, {-2, 0}, {-1, 6}}, {-1, 1}},
    {burn_calls_broadcast, 3, {{-1, 2882360952}, {-2, 0}, {-1, 6}}, {-1, 1}},
};
// End of reference cases pqghxsxtvw.

// Reference cases, generated: set xmjvhnzjmq, 3 cases. Do not edit by hand.
enum ReclaimBuffer : int8_t {
    reclaim_game,
    reclaim_plots,
    reclaim_animations,
    reclaim_definitions,
    reclaim_mission,
    reclaim_sprite,
    reclaim_unit,
    reclaim_point
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReclaimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReclaimCase {
    const char* name{};
    ReclaimRef actor{};
    ReclaimRef position{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    uint32_t game_occupied{};
    uint32_t game_sender{};
    uint8_t game_status{};
    uint32_t game_other{};
    uint8_t game_role{};
    uint32_t game_second{};
    ReclaimRef game_animations{};
    ReclaimRef game_plots{};
    ReclaimRef game_definitions{};
    ReclaimRef game_session{};
    int16_t animations_next{};
    int16_t animations_prev{};
    ReclaimRef definitions_handle{};
    uint32_t definitions_sequence{};
    uint16_t definitions_spark{};
    uint32_t mission_kind{};
    uint16_t sprite_frames{};
    uint16_t sprite_repeat{};
    uint16_t sprite_duration{};
    ReclaimRef unit_seat{};
    int32_t point_x{};
    int32_t point_z{};
    ReclaimRef match{};
    uint32_t seed{};
    uint32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reclaim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReclaimCase reclaim_cases[] = {
    {"owner",
     {reclaim_unit, 0},
     {reclaim_point, 0},
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {reclaim_animations, 0},
     {reclaim_plots, 0},
     {reclaim_definitions, 0},
     {reclaim_mission, 0},
     -1,
     -1,
     {reclaim_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {reclaim_game, 9492},
     269484087,
     3146504,
     {reclaim_game, 0},
     7u,
     1u,
     false,
     0,
     0,
     16,
     0,
     1},
    {"local match",
     {reclaim_unit, 0},
     {reclaim_point, 0},
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {reclaim_animations, 0},
     {reclaim_plots, 0},
     {reclaim_definitions, 0},
     {reclaim_mission, 0},
     -1,
     -1,
     {reclaim_sprite, 0},
     939650304u,
     19u,
     1u,
     1u,
     1u,
     21u,
     {reclaim_game, 9492},
     2097207,
     1049352,
     {reclaim_game, 0},
     7u,
     1u,
     false,
     0,
     16,
     15,
     1,
     0},
    {"off map",
     {reclaim_unit, 0},
     {reclaim_point, 0},
     -1,
     -1,
     260,
     4,
     1,
     1u,
     305419896u,
     1u,
     2882360952u,
     2u,
     1u,
     {reclaim_animations, 0},
     {reclaim_plots, 0},
     {reclaim_definitions, 0},
     {reclaim_mission, 0},
     -1,
     -1,
     {reclaim_sprite, 0},
     939650304u,
     19u,
     3u,
     1u,
     1u,
     21u,
     {reclaim_game, 9492},
     272629815,
     2097928,
     {reclaim_game, 0},
     7u,
     0u,
     false,
     0,
     31,
     0,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReclaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReclaimChange reclaim_changes[] = {
    {reclaim_game, 106108, 0x00},   {reclaim_game, 106109, 0x00},   {reclaim_game, 106110, 0x00},
    {reclaim_game, 106111, 0x00},   {reclaim_game, 106116, 0xff},   {reclaim_game, 106117, 0xff},
    {reclaim_game, 106118, 0xff},   {reclaim_game, 106119, 0xff},   {reclaim_plots, 14531, 0x08},
    {reclaim_animations, 40, 0x01}, {reclaim_animations, 41, 0x01}, {reclaim_animations, 42, 0x03},
    {reclaim_animations, 46, 0x01}, {reclaim_animations, 50, 0x80}, {reclaim_animations, 51, 0x3f},
    {reclaim_animations, 93, 0x02}, {reclaim_game, 106108, 0x00},   {reclaim_game, 106109, 0x00},
    {reclaim_game, 106110, 0x00},   {reclaim_game, 106111, 0x00},   {reclaim_game, 106116, 0xff},
    {reclaim_game, 106117, 0xff},   {reclaim_game, 106118, 0xff},   {reclaim_game, 106119, 0xff},
    {reclaim_plots, 3681, 0x08},    {reclaim_animations, 40, 0x02}, {reclaim_animations, 42, 0x01},
    {reclaim_animations, 46, 0x01}, {reclaim_animations, 50, 0x80}, {reclaim_animations, 51, 0x3f},
    {reclaim_animations, 93, 0x02},
};

enum ReclaimCalled : uint8_t { reclaim_calls_broadcast };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReclaimCall {
    ReclaimCalled called{};
    uint8_t argument_count{};
    ReclaimRef arguments[3]{};
    ReclaimRef result{};
};

inline constexpr ReclaimCall reclaim_calls[] = {
    {reclaim_calls_broadcast, 3, {{-1, 2882360952}, {-2, 0}, {-1, 6}}, {-1, 1}},
};
// End of reference cases xmjvhnzjmq.

using oa::kingdoms::oa_ref32;
namespace wire = oa::netgame;
namespace shared = oa::netgame::match_records;
namespace features = oa::kingdoms::sim::features;
namespace terrain = oa::kingdoms::sim::map;

template <class T>
void patch(T& buffer, uint32_t offset, uint8_t value) {
    OA_CHECK(offset < sizeof buffer);
    if (offset < sizeof buffer)
        std::memcpy(reinterpret_cast<unsigned char*>(&buffer) + offset, &value, 1);
}

/// Rebuild the changed bytes of the five writer words and the two stores.
/// A full last word is also tried with room already reserved for its successor.
template <class Case, class Changes, class Calls>
void check_writer(const Case& c, const Changes& changes, const Calls& calls) {
    std::array<uint32_t, 5> fields{
        c.writer_index, c.writer_bit, c.writer_capacity, c.writer_storage, c.writer_first
    };
    std::array<std::array<uint8_t, 4>, 5> bytes{};
    for (std::size_t i = 0; i < fields.size(); ++i)
        wire::store_u32(bytes[i].data(), fields[i]);
    std::array<uint8_t, 8> old{};
    wire::store_u32(old.data(), c.words_low);
    wire::store_u32(old.data() + 4, c.words_high);
    std::array<uint8_t, 16> expanded{};
    if constexpr (std::is_same_v<Case, PackCase>)
        expanded.fill(0xa5);
    const bool in_object = c.writer_data.buffer == pack_writer;
    auto initial = expanded;
    if (in_object)
        wire::store_u32(initial.data(), c.writer_first);
    else
        std::copy(old.begin(), old.end(), initial.begin());

    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case pack_writer:
            patch(bytes, change.offset, change.value);
            break;
        case pack_words:
            patch(old, change.offset, change.value);
            break;
        case pack_expanded:
            patch(expanded, change.offset, change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        fields[i] = wire::load_u32(bytes[i].data());
    const auto [index, bit, capacity, storage, first] = fields;
    const bool grew = c.call_count != 0;
    if (grew) {
        const auto& allocation = calls[c.first_call];
        OA_CHECK(allocation.argument_count == 1);
        if constexpr (std::is_same_v<Case, GrowCase>)
            OA_CHECK(allocation.called == grow_calls_allocate);
        else
            OA_CHECK(allocation.called == pack_calls_allocate);
        OA_CHECK(allocation.arguments[0].buffer == -1 && allocation.arguments[0].offset == 4);
        OA_CHECK(allocation.result.buffer == pack_expanded && allocation.result.offset == 0);
        OA_CHECK(c.call_count == (in_object ? 1u : 2u));
        if (c.call_count == 2) {
            const auto& release = calls[c.first_call + 1];
            OA_CHECK(release.argument_count == 1);
            if constexpr (std::is_same_v<Case, GrowCase>)
                OA_CHECK(release.called == grow_calls_release);
            else
                OA_CHECK(release.called == pack_calls_release);
            OA_CHECK(release.arguments[0].buffer == pack_words && release.arguments[0].offset == 0);
        }
        // The expanded store has the same reference in both sets.
        constexpr uint32_t expanded_ref = 939528704u;
        OA_CHECK(storage == expanded_ref);
        OA_CHECK(capacity == (in_object ? 2u : 4u));
    } else {
        OA_CHECK(storage == c.writer_storage);
        OA_CHECK(capacity == c.writer_capacity);
    }

    auto expected = initial;
    if (in_object)
        wire::store_u32(expected.data(), first);
    else
        std::copy(old.begin(), old.end(), expected.begin());

    // Growth alone starts with a complete word. Write that word again through
    // the shared writer to reach the same boundary with both storage sizes.
    const auto write = [&](auto& store, uint32_t limit) {
        wire::BitWriter writer{};
        if constexpr (std::is_same_v<Case, GrowCase>) {
            wire::bit_writer_attach(&writer, store.data(), limit, c.writer_index - 1, c.writer_bit);
            wire::bit_writer_write(&writer, in_object ? c.writer_first : c.words_high, 32);
        } else {
            wire::bit_writer_attach(&writer, store.data(), limit, c.writer_index, c.writer_bit);
            wire::bit_writer_write(&writer, c.value, c.count);
        }
        OA_CHECK(writer.word_index == index);
        OA_CHECK(writer.bit_position == bit);
        OA_CHECK(writer.capacity_words == limit);
        OA_CHECK(writer.storage == store.data());
        return writer.error;
    };
    auto bounded = initial;
    OA_CHECK(
        write(bounded, c.writer_capacity) ==
        (grew ? wire::WireError::overflow : wire::WireError::ok)
    );
    OA_CHECK(bounded == expected);
    if (grew) {
        auto reserved = initial;
        OA_CHECK(write(reserved, capacity) == wire::WireError::ok);
        OA_CHECK(reserved == expanded);
    }
}

void check_bit_streams() {
    for (const auto& c : grow_cases)
        check_writer(c, grow_changes, grow_calls);
    for (const auto& c : pack_cases)
        check_writer(c, pack_changes, pack_calls);
}

using Packet = std::array<uint8_t, 6>;

struct TileState {
    oa::kingdoms::KingdomsGame game{};
    std::array<terrain::MapPlot, 260 * 4> plots{};
    features::FeatureAnimation animation{};
    oa::kingdoms::KingdomsFeature definition{};

    template <class Case>
    explicit TileState(const Case& c) {
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.feature_index = c.game_active;
        game.feature_slot = c.game_settled;
        game.feature_def_count = c.game_count;
        game.feature_anim = static_cast<oa_ref32>(c.game_animations.buffer);
        game.feature_defs = static_cast<oa_ref32>(c.game_definitions.buffer);
        game.plot_memory = static_cast<oa_ref32>(c.game_plots.buffer);
        game.mission = static_cast<oa_ref32>(c.game_session.buffer);
        game.players[0].occupied = c.game_occupied;
        game.players[0].directplay_id = c.game_sender;
        game.players[0].status = c.game_status;
        game.players[1].occupied = c.game_second;
        game.players[1].directplay_id = c.game_other;
        game.players[1].status = c.game_role;
        definition.seq_name_burn = c.definitions_sequence;
        definition.spark_time = c.definitions_spark;
        animation.next = c.animations_next;
        animation.prev = c.animations_prev;
    }
};

/// Capture the bytes the match would send, including the type byte.
struct Broadcast {
    TileState& state;
    uint32_t kind{};
    oa::formats::gaf::Sequence sprite{};
    std::size_t count{};
    uint32_t sender{};
    Packet packet{};
    std::size_t length{};

    static void send(void* context, uint32_t from, const features::FeatureEvent& event) {
        auto& out = *static_cast<Broadcast*>(context);
        ++out.count;
        out.sender = from;
        namespace records = oa::kingdoms::netgame::records;
        oa::kingdoms::KingdomsNetSession network{};
        oa::kingdoms::sim::core::units::UnitEnv world{&out.state.game};
        std::array<oa::kingdoms::KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
        records::Session session{out.state.game, network, world, info, {}};
        session.hooks.context = context;
        session.hooks.broadcast = [](void* owner,
                                     uint32_t id,
                                     std::span<const uint8_t> bytes,
                                     records::Delivery) -> uint32_t {
            auto& sent = *static_cast<Broadcast*>(owner);
            OA_CHECK(id == sent.sender);
            OA_CHECK(bytes.size() == sent.packet.size());
            sent.length = std::min(bytes.size(), sent.packet.size());
            std::copy_n(bytes.begin(), sent.length, sent.packet.begin());
            return 1;
        };
        OA_CHECK(records::net_send_feature_event(session, from, event) == 1);
    }
};

template <class Case, class Changes, class Calls, class Packets>
void check_tile(const Case& c, const Changes& changes, const Calls& calls, const Packets& packets) {
    TileState state(c);
    auto expected = state;
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case burn_game:
            patch(expected.game, change.offset, change.value);
            break;
        case burn_plots:
            patch(expected.plots, change.offset, change.value);
            break;
        case burn_animations:
            patch(expected.animation, change.offset, change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }

    Broadcast out{state, c.mission_kind};
    out.sprite.frames.resize(c.sprite_frames);
    out.sprite.frames.front().duration = c.sprite_duration;
    out.sprite.repeat_flags = c.sprite_repeat;
    uint32_t seed = c.seed;
    features::FeatureObjects objects{
        state.game, state.plots, {&state.definition, 1}, {&state.animation, 1}
    };
    features::FeatureEvents events{objects, seed};
    events.context = &out;
    events.broadcast = Broadcast::send;
    events.sequence = [](void* context, oa_ref32 handle) -> const oa::formats::gaf::Sequence* {
        auto& capture = *static_cast<Broadcast*>(context);
        OA_CHECK(handle == capture.state.definition.seq_name_burn);
        return &capture.sprite;
    };
    events.session_kind = [](void* context, oa_ref32 mission) {
        auto& capture = *static_cast<Broadcast*>(context);
        OA_CHECK(mission == burn_mission);
        return capture.kind;
    };
    events.player = [](void* context, oa_ref32 seat) -> const oa::kingdoms::KingdomsPlayer* {
        auto& game = static_cast<Broadcast*>(context)->state.game;
        OA_CHECK(
            seat ==
            offsetof(oa::kingdoms::KingdomsGame, players) + sizeof(oa::kingdoms::KingdomsPlayer)
        );
        return &game.players[1];
    };

    if constexpr (std::is_same_v<Case, BurnCase>) {
        features::net_send_map_tile_action(events, c.x, c.z, c.received);
    } else {
        oa::kingdoms::KingdomsUnit unit{};
        unit.seat = static_cast<oa_ref32>(c.unit_seat.offset);
        const terrain::CellPoint point{c.point_x, 0, c.point_z};
        OA_CHECK(features::net_send_map_tile_followup(events, unit, point) == c.result);
    }
    OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(&state.game, &expected.game, sizeof state.game) == 0);
    OA_CHECK(std::memcmp(&state.plots, &expected.plots, sizeof state.plots) == 0);
    OA_CHECK(std::memcmp(&state.animation, &expected.animation, sizeof state.animation) == 0);
    OA_CHECK(std::memcmp(&state.definition, &expected.definition, sizeof state.definition) == 0);
    OA_CHECK(out.count == c.call_count);
    if (c.call_count) {
        const auto& call = calls[c.first_call];
        if constexpr (std::is_same_v<Case, BurnCase>)
            OA_CHECK(call.called == burn_calls_broadcast);
        else
            OA_CHECK(call.called == reclaim_calls_broadcast);
        OA_CHECK(call.argument_count == 3);
        OA_CHECK(out.sender == call.arguments[0].offset);
        OA_CHECK(call.arguments[1].buffer == -2);
        OA_CHECK(out.length == static_cast<std::size_t>(call.arguments[2].offset));
        OA_CHECK(out.packet == packets[c.first_call]);
    }
}

void check_tiles() {
    // The six bytes of each broadcast, in call order.
    constexpr Packet burns[] = {
        {0x0c, 0x02, 0x02, 0x01, 0x01, 0x00}, {0x0c, 0x02, 0x11, 0x00, 0x03, 0x00}
    };
    constexpr Packet reclaims[] = {{0x0c, 0x03, 0x01, 0x01, 0x03, 0x00}};
    for (const auto& c : burn_cases)
        check_tile(c, burn_changes, burn_calls, burns);
    for (const auto& c : reclaim_cases)
        check_tile(c, reclaim_changes, reclaim_calls, reclaims);
}

constexpr std::string_view k_expected[] = {
    "net_grow_bit_writer",
    "net_write_bits",
    "net_apply_send_pacing",
    // The fixed send channel lacks packet retention and uses another deadline.
    "net_grow_packet_pools",
    "net_log_outbound_frame",
    "net_log_buffer_full",
    "net_free_sent_packets",
    "net_note_reusable_buffer",
    "net_drop_pending_packet",
    // Directory searches precede the packet table in the combined list.
    "net_walk_directory",
    "net_sort_two_name_lists",
    "net_compare_file_times",
    "net_init_packet_field_table",
};

constexpr uint16_t k_lengths[] = {
    0, 0, 9, 3, 0,  299, 31,  7,  9, 11, 35, 14, 6,  8, 22, 6, 4, 4,  5, 21, 1, 2, 2, 2,
    3, 6, 5, 9, 51, 5,   157, 10, 6, 10, 5,  17, 26, 3, 3,  5, 6, 15, 2, 0,  3, 3, 4,
};
constexpr uint8_t k_phases[] = {
    0, 0, 3, 3, 0, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3,
    3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 1, 3, 3, 3, 3, 3, 2, 2, 2, 0, 2, 1, 1,
};

void check_names() {
    using oa::kingdoms::netgame::records::not_implemented_count;
    using oa::kingdoms::netgame::records::not_implemented_routines;
    const auto names = not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.size() == not_implemented_count);
    OA_CHECK(names.size() == std::size(k_expected));
    for (std::size_t i = 0; i < names.size() && i < std::size(k_expected); ++i) {
        std::fwrite(names[i].data(), 1, names[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(names[i] == k_expected[i]);
    }
}

void check_layout() {
    using oa::kingdoms::netgame::records::record_slot_count;
    const auto numbers = oa::kingdoms::netgame::records::kingdoms_record_layout();
    static_assert(std::size(k_lengths) == record_slot_count);
    static_assert(std::size(k_phases) == record_slot_count);
    std::printf(
        "layout first=%u last=%u self=%u..%u\n",
        numbers.first_type,
        numbers.last_type,
        numbers.self_sized_first,
        numbers.self_sized_last
    );
    OA_CHECK(numbers.first_type == 0x02);
    OA_CHECK(numbers.last_type == 0x2e);
    OA_CHECK(numbers.self_sized_first == 0x2c);
    OA_CHECK(numbers.self_sized_last == 0x2e);
    for (std::size_t type = 0; type < record_slot_count; ++type) {
        OA_CHECK(numbers.length[type] == k_lengths[type]);
        OA_CHECK(numbers.phase[type] == k_phases[type]);
    }
    OA_CHECK(numbers.length[0x05] == 299);
    OA_CHECK(numbers.length[0x1e] == 157);
    OA_CHECK(numbers.length[0x2c] == 3 && numbers.length[0x2d] == 3 && numbers.length[0x2e] == 4);
    OA_CHECK(numbers.phase[0x02] == 3 && numbers.phase[0x14] == 1 && numbers.phase[0x2c] == 2);
    OA_CHECK(numbers.phase[0x04] == 0 && numbers.phase[0x2b] == 0);
}

#ifndef _WIN32
void expect_not_implemented(const char* name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

/// Broken session bindings must stop before accessing a seat or a pool.
struct IncompleteSession {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsNetSession network{};
    oa::kingdoms::sim::core::units::UnitEnv world{};
    oa::kingdoms::KingdomsPlayerInfo info[11]{};
    uint8_t packet[31]{};
    oa::kingdoms::netgame::records::Session session{game, network, world, info, packet};
};

void missing_owner() {
    IncompleteSession f;
    oa::kingdoms::KingdomsUnit unit{};
    unit.seat = 12;
    net_send_unit_spawn(f.session, unit);
}

void missing_pool() {
    IncompleteSession f;
    oa::kingdoms::KingdomsPlayerPool pool{};
    f.world.pools = &pool;
    f.world.pool_count = 0;
    f.game.send_enable = 1;
    f.game.match_phase = 3;
    f.game.players[0].occupied = 1;
    f.game.players[0].status = 1;
    f.game.players[0].directplay_id = 12;
    f.game.players[9].occupied = 1;
    f.game.players[9].index = 9;
    f.game.players[9].status = 3;
    f.game.players[9].directplay_id = 42;
    f.network.receive_from = 42;
    f.network.receive_to = 12;
    f.session.hooks.receive = [](void*,
                                 std::span<uint8_t> packet,
                                 oa::kingdoms::KingdomsNetSession&,
                                 oa::kingdoms::netgame::records::SessionNotice&) -> size_t {
        if (packet[0])
            return 0;
        packet[0] = 40;
        return 6;
    };
    f.session.hooks.tick = [](void*) -> uint32_t { return 0; };
    (void)net_dispatch_records(f.session);
}

/// A valid team record requires guaranteed delivery.
void missing_guarantee() {
    IncompleteSession f;
    f.game.players[9].occupied = 1;
    f.game.players[9].status = 3;
    net_send_directed_byte(f.session, f.game.players[1], 9, 1, {});
}

/// Sending the changed setup requires a direct transport.
void missing_direct() {
    IncompleteSession f;
    f.game.send_enable = 1;
    f.game.players[0].occupied = 1;
    f.game.players[0].status = 1;
    f.info[0].colour = 9;
    f.game.players[9].occupied = 1;
    f.game.players[9].status = 3;
    net_send_player_setup(f.session);
}

/// A unit window past the pool must stop before the first sight update.
void missing_sight_unit() {
    IncompleteSession f;
    oa::kingdoms::KingdomsUnit unit{};
    f.world.units = &unit;
    f.world.unit_count = 1;
    auto& sender = f.game.players[9];
    sender.occupied = 1;
    sender.status = 3;
    sender.units_begin = 1;
    sender.units_end = 1;
    net_handle_directed_byte(f.session, f.game.players[1], 9, 1);
}

/// Chat without any recipients still needs its local services.
template <int Kind>
void missing_chat_service() {
    IncompleteSession f;
    const oa::kingdoms::sim::core::units::MissionHeader mission{Kind};
    if constexpr (Kind >= 0)
        f.world.mission = &mission;
    const uint8_t selected[10]{};
    net_send_selected_chat(f.session, 1, selected, "Hello", 4, nullptr, {});
}

void missing_resource_guarantee() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsPlayerInfo info[10]{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    oa::kingdoms::netgame::records::StatusSession status{delivery, info};
    net_send_shared_resource(status, 0, 9, 2.0f, 1);
}

void missing_delay() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::KingdomsPlayerInfo info[10]{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    oa::kingdoms::netgame::records::StatusSession status{delivery, info};
    status.hooks.delay = nullptr;
    net_send_status_handshake(status);
}

void missing_colour_delivery() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::netgame::records::RecordSession delivery{game};
    net_send_colour(delivery, &game.players[9], 4);
}

#endif

} // namespace

int main() {
    check_bit_streams();
    check_tiles();
    check_names();
    check_layout();
#ifndef _WIN32
    expect_not_implemented("net_send_directed_guaranteed", missing_guarantee);
    expect_not_implemented("team sight unit", missing_sight_unit);
    expect_not_implemented("sim_mission_first_dword", missing_chat_service<-1>);
    expect_not_implemented("net_submit_chat_report", missing_chat_service<3>);
    expect_not_implemented("net_handle_chat", missing_chat_service<2>);
    expect_not_implemented("unit seat", missing_owner);
    expect_not_implemented("player pool", missing_pool);
    expect_not_implemented("net_send_directed", missing_direct);
    expect_not_implemented("net_send_directed_guaranteed", missing_resource_guarantee);
    expect_not_implemented("net_send_directed", missing_colour_delivery);
    expect_not_implemented("sleep_ms", missing_delay);
#endif
    return oa::test::check_exit_status();
}

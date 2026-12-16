// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms datagram streams, including the byte that follows the end marker.

#include "oa/kingdoms/netgame/transport/compress.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/sqsh.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace {
namespace sqsh = oa::formats::sqsh;

// Reference cases, generated: set mxmzwxgzhv, 1 case. Do not edit by hand.
struct EnableCase {
    uint32_t enabled{};
    uint32_t result{};
    bool enabled_written{};
    uint32_t enabled_after{};
};

inline constexpr EnableCase enable_cases[] = {
    {0u, 0u, true, 1u},
};
// End of reference cases mxmzwxgzhv.

// Reference cases, generated: set msyjqpnwhq, 1 case. Do not edit by hand.
struct DisableCase {
    uint32_t enabled{};
    uint32_t result{};
    bool enabled_written{};
    uint32_t enabled_after{};
};

inline constexpr DisableCase disable_cases[] = {
    {1u, 0u, true, 0u},
};
// End of reference cases msyjqpnwhq.

// Reference cases, generated: set skrrsqghyt, 1 case. Do not edit by hand.
enum PresetBuffer : int8_t { preset_input, preset_window, preset_tree };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PresetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PresetCase {
    PresetRef source{};
    uint32_t length{};
    uint8_t input_text[4]{};
    uint32_t ready{};
    uint32_t seed{};
    uint16_t root{};
    uint16_t parent18{};
    uint16_t parent19{};
    uint16_t parent20{};
    uint16_t parent21{};
    uint16_t parent22{};
    uint16_t upper18{};
    uint16_t upper19{};
    uint16_t upper20{};
    uint16_t upper21{};
    uint32_t result{};
    bool ready_written{};
    uint32_t ready_after{};
    bool seed_written{};
    uint32_t seed_after{};
    bool root_written{};
    uint16_t root_after{};
    bool parent18_written{};
    uint16_t parent18_after{};
    bool parent19_written{};
    uint16_t parent19_after{};
    bool parent20_written{};
    uint16_t parent20_after{};
    bool parent21_written{};
    uint16_t parent21_after{};
    bool parent22_written{};
    uint16_t parent22_after{};
    bool upper18_written{};
    uint16_t upper18_after{};
    bool upper19_written{};
    uint16_t upper19_after{};
    bool upper20_written{};
    uint16_t upper20_after{};
    bool upper21_written{};
    uint16_t upper21_after{};
    /// Index into preset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PresetCase preset_cases[] = {
    {{preset_input, 0},
     4u,
     {65u, 66u, 67u, 68u},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     true,
     1u,
     true,
     1145258561u,
     true,
     18u,
     true,
     4096u,
     true,
     18u,
     true,
     19u,
     true,
     20u,
     true,
     21u,
     true,
     19u,
     true,
     20u,
     true,
     21u,
     true,
     22u,
     0,
     4},
};

enum PresetCalled : uint8_t { preset_calls_allocate, preset_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PresetCall {
    PresetCalled called{};
    uint8_t argument_count{};
    PresetRef arguments[2]{};
    PresetRef result{};
};

inline constexpr PresetCall preset_calls[] = {
    {preset_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {preset_window, 0}},
    {preset_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {preset_tree, 0}},
    {preset_calls_release, 1, {{preset_window, 0}}, {-1, 0}},
    {preset_calls_release, 1, {{preset_tree, 0}}, {-1, 0}},
};
// End of reference cases skrrsqghyt.

// Reference cases, generated: set wqgnttjjvn, 13 cases. Do not edit by hand.
enum CompressBuffer : int8_t { compress_output, compress_input, compress_window, compress_tree };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CompressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CompressCase {
    const char* name{};
    CompressRef dest{};
    CompressRef source{};
    uint32_t length{};
    uint8_t input_prefix[19]{};
    uint8_t input_tail[16]{};
    uint32_t thread_id{};
    uint32_t exchange{};
    uint32_t event{};
    uint32_t ready{};
    uint32_t enabled{};
    uint32_t seed{};
    uint16_t root{};
    uint16_t parent18{};
    uint16_t parent19{};
    uint16_t parent20{};
    uint16_t parent21{};
    uint16_t parent22{};
    uint16_t upper18{};
    uint16_t upper19{};
    uint16_t upper20{};
    uint16_t upper21{};
    uint32_t result{};
    /// Index into compress_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into compress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CompressCase compress_cases[] = {
    {"empty",
     {compress_output, 0},
     {compress_input, 0},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     4u,
     0,
     1,
     0,
     8},
    {"last flag bit",
     {compress_output, 0},
     {compress_input, 0},
     7u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     11u,
     1,
     8,
     8,
     8},
    {"next group",
     {compress_output, 0},
     {compress_input, 0},
     8u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     13u,
     9,
     10,
     16,
     8},
    {"saved literal after marker",
     {compress_output, 0},
     {compress_input, 0},
     9u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     14u,
     19,
     11,
     24,
     8},
    {"minimum match",
     {compress_output, 0},
     {compress_input, 0},
     4u,
     {88u, 89u, 88u, 89u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     8u,
     30,
     4,
     32,
     8},
    {"overlap",
     {compress_output, 0},
     {compress_input, 0},
     18u,
     {65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 65u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     7u,
     34,
     3,
     40,
     8},
    {"equal prefixes",
     {compress_output, 0},
     {compress_input, 0},
     17u,
     {97u,
      98u,
      128u,
      97u,
      98u,
      127u,
      97u,
      98u,
      255u,
      97u,
      98u,
      0u,
      97u,
      98u,
      129u,
      97u,
      98u,
      0u,
      0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     22u,
     37,
     13,
     48,
     8},
    {"replace full match",
     {compress_output, 0},
     {compress_input, 0},
     41u,
     {90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u,
      90u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     13u,
     50,
     8,
     56,
     8},
    {"disabled",
     {compress_output, 0},
     {compress_input, 0},
     4u,
     {88u, 89u, 88u, 89u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     0u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     8u,
     58,
     4,
     64,
     8},
    {"fresh window",
     {compress_output, 0},
     {compress_input, 0},
     5u,
     {33u, 65u, 66u, 67u, 68u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     9u,
     62,
     6,
     72,
     8},
    {"evict and wrap",
     {compress_output, 0},
     {compress_input, 0},
     4104u,
     {77u, 65u, 90u, 66u, 67u, 68u, 89u, 88u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 90u, 66u, 67u, 68u, 89u, 88u, 77u, 65u, 90u, 66u, 67u, 68u, 89u, 88u, 77u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     535u,
     68,
     530,
     80,
     8},
    {"stored window disabled",
     {compress_output, 0},
     {compress_input, 0},
     5u,
     {33u, 65u, 66u, 67u, 68u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     1u,
     0u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     9u,
     598,
     6,
     88,
     8},
    {"stored window enabled",
     {compress_output, 0},
     {compress_input, 0},
     5u,
     {33u, 65u, 66u, 67u, 68u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     1u,
     1u,
     1145258561u,
     18u,
     4096u,
     18u,
     19u,
     20u,
     21u,
     19u,
     20u,
     21u,
     22u,
     7u,
     604,
     4,
     96,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CompressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CompressChange compress_changes[] = {
    {compress_output, 0, 0x01},   {compress_output, 0, 0x80},   {compress_output, 1, 0x41},
    {compress_output, 2, 0x42},   {compress_output, 3, 0x43},   {compress_output, 4, 0x44},
    {compress_output, 5, 0x45},   {compress_output, 6, 0x46},   {compress_output, 7, 0x47},
    {compress_output, 1, 0x41},   {compress_output, 2, 0x42},   {compress_output, 3, 0x43},
    {compress_output, 4, 0x44},   {compress_output, 5, 0x45},   {compress_output, 6, 0x46},
    {compress_output, 7, 0x47},   {compress_output, 8, 0x48},   {compress_output, 9, 0x01},
    {compress_output, 12, 0x42},  {compress_output, 1, 0x41},   {compress_output, 2, 0x42},
    {compress_output, 3, 0x43},   {compress_output, 4, 0x44},   {compress_output, 5, 0x45},
    {compress_output, 6, 0x46},   {compress_output, 7, 0x47},   {compress_output, 8, 0x48},
    {compress_output, 9, 0x02},   {compress_output, 10, 0x49},  {compress_output, 13, 0x43},
    {compress_output, 0, 0x0c},   {compress_output, 1, 0x58},   {compress_output, 2, 0x59},
    {compress_output, 3, 0x10},   {compress_output, 0, 0x06},   {compress_output, 1, 0x41},
    {compress_output, 2, 0x1f},   {compress_output, 0, 0xa8},   {compress_output, 1, 0x61},
    {compress_output, 2, 0x62},   {compress_output, 3, 0x80},   {compress_output, 4, 0x10},
    {compress_output, 6, 0x7f},   {compress_output, 7, 0x40},   {compress_output, 9, 0xff},
    {compress_output, 10, 0x70},  {compress_output, 12, 0x1a},  {compress_output, 14, 0x70},
    {compress_output, 16, 0x81},  {compress_output, 17, 0xa0},  {compress_output, 0, 0x72},
    {compress_output, 1, 0x5a},   {compress_output, 2, 0x1f},   {compress_output, 4, 0x5a},
    {compress_output, 6, 0x4f},   {compress_output, 7, 0x01},   {compress_output, 8, 0x52},
    {compress_output, 9, 0x02},   {compress_output, 0, 0x0c},   {compress_output, 1, 0x58},
    {compress_output, 2, 0x59},   {compress_output, 3, 0x10},   {compress_output, 0, 0x20},
    {compress_output, 1, 0x21},   {compress_output, 2, 0x41},   {compress_output, 3, 0x42},
    {compress_output, 4, 0x43},   {compress_output, 5, 0x44},   {compress_output, 1, 0x4d},
    {compress_output, 2, 0x41},   {compress_output, 3, 0x5a},   {compress_output, 4, 0x42},
    {compress_output, 5, 0x43},   {compress_output, 6, 0x44},   {compress_output, 7, 0x59},
    {compress_output, 8, 0x58},   {compress_output, 9, 0xfe},   {compress_output, 11, 0x9f},
    {compress_output, 13, 0xaf},  {compress_output, 14, 0x01},  {compress_output, 15, 0xbf},
    {compress_output, 16, 0x02},  {compress_output, 17, 0xcf},  {compress_output, 18, 0x03},
    {compress_output, 19, 0xdf},  {compress_output, 20, 0x04},  {compress_output, 21, 0xef},
    {compress_output, 22, 0x05},  {compress_output, 23, 0xff},  {compress_output, 24, 0x06},
    {compress_output, 25, 0xff},  {compress_output, 26, 0x0f},  {compress_output, 27, 0x08},
    {compress_output, 28, 0x1f},  {compress_output, 29, 0x09},  {compress_output, 30, 0x2f},
    {compress_output, 31, 0x0a},  {compress_output, 32, 0x3f},  {compress_output, 33, 0x0b},
    {compress_output, 34, 0x4f},  {compress_output, 35, 0x0c},  {compress_output, 36, 0x5f},
    {compress_output, 37, 0x0d},  {compress_output, 38, 0x6f},  {compress_output, 39, 0x0e},
    {compress_output, 40, 0x7f},  {compress_output, 41, 0x0f},  {compress_output, 42, 0xff},
    {compress_output, 43, 0x8f},  {compress_output, 44, 0x10},  {compress_output, 45, 0x9f},
    {compress_output, 46, 0x11},  {compress_output, 47, 0xaf},  {compress_output, 48, 0x12},
    {compress_output, 49, 0xbf},  {compress_output, 50, 0x13},  {compress_output, 51, 0xcf},
    {compress_output, 52, 0x14},  {compress_output, 53, 0xdf},  {compress_output, 54, 0x15},
    {compress_output, 55, 0xef},  {compress_output, 56, 0x16},  {compress_output, 57, 0xff},
    {compress_output, 58, 0x17},  {compress_output, 59, 0xff},  {compress_output, 60, 0x0f},
    {compress_output, 61, 0x19},  {compress_output, 62, 0x1f},  {compress_output, 63, 0x1a},
    {compress_output, 64, 0x2f},  {compress_output, 65, 0x1b},  {compress_output, 66, 0x3f},
    {compress_output, 67, 0x1c},  {compress_output, 68, 0x4f},  {compress_output, 69, 0x1d},
    {compress_output, 70, 0x5f},  {compress_output, 71, 0x1e},  {compress_output, 72, 0x6f},
    {compress_output, 73, 0x1f},  {compress_output, 74, 0x7f},  {compress_output, 75, 0x20},
    {compress_output, 76, 0xff},  {compress_output, 77, 0x8f},  {compress_output, 78, 0x21},
    {compress_output, 79, 0x9f},  {compress_output, 80, 0x22},  {compress_output, 81, 0xaf},
    {compress_output, 82, 0x23},  {compress_output, 83, 0xbf},  {compress_output, 84, 0x24},
    {compress_output, 85, 0xcf},  {compress_output, 86, 0x25},  {compress_output, 87, 0xdf},
    {compress_output, 88, 0x26},  {compress_output, 89, 0xef},  {compress_output, 90, 0x27},
    {compress_output, 91, 0xff},  {compress_output, 92, 0x28},  {compress_output, 93, 0xff},
    {compress_output, 94, 0x0f},  {compress_output, 95, 0x2a},  {compress_output, 96, 0x1f},
    {compress_output, 97, 0x2b},  {compress_output, 98, 0x2f},  {compress_output, 99, 0x2c},
    {compress_output, 100, 0x3f}, {compress_output, 101, 0x2d}, {compress_output, 102, 0x4f},
    {compress_output, 103, 0x2e}, {compress_output, 104, 0x5f}, {compress_output, 105, 0x2f},
    {compress_output, 106, 0x6f}, {compress_output, 107, 0x30}, {compress_output, 108, 0x7f},
    {compress_output, 109, 0x31}, {compress_output, 110, 0xff}, {compress_output, 111, 0x8f},
    {compress_output, 112, 0x32}, {compress_output, 113, 0x9f}, {compress_output, 114, 0x33},
    {compress_output, 115, 0xaf}, {compress_output, 116, 0x34}, {compress_output, 117, 0xbf},
    {compress_output, 118, 0x35}, {compress_output, 119, 0xcf}, {compress_output, 120, 0x36},
    {compress_output, 121, 0xdf}, {compress_output, 122, 0x37}, {compress_output, 123, 0xef},
    {compress_output, 124, 0x38}, {compress_output, 125, 0xff}, {compress_output, 126, 0x39},
    {compress_output, 127, 0xff}, {compress_output, 128, 0x0f}, {compress_output, 129, 0x3b},
    {compress_output, 130, 0x1f}, {compress_output, 131, 0x3c}, {compress_output, 132, 0x2f},
    {compress_output, 133, 0x3d}, {compress_output, 134, 0x3f}, {compress_output, 135, 0x3e},
    {compress_output, 136, 0x4f}, {compress_output, 137, 0x3f}, {compress_output, 138, 0x5f},
    {compress_output, 139, 0x40}, {compress_output, 140, 0x6f}, {compress_output, 141, 0x41},
    {compress_output, 142, 0x7f}, {compress_output, 143, 0x42}, {compress_output, 144, 0xff},
    {compress_output, 145, 0x8f}, {compress_output, 146, 0x43}, {compress_output, 147, 0x9f},
    {compress_output, 148, 0x44}, {compress_output, 149, 0xaf}, {compress_output, 150, 0x45},
    {compress_output, 151, 0xbf}, {compress_output, 152, 0x46}, {compress_output, 153, 0xcf},
    {compress_output, 154, 0x47}, {compress_output, 155, 0xdf}, {compress_output, 156, 0x48},
    {compress_output, 157, 0xef}, {compress_output, 158, 0x49}, {compress_output, 159, 0xff},
    {compress_output, 160, 0x4a}, {compress_output, 161, 0xff}, {compress_output, 162, 0x0f},
    {compress_output, 163, 0x4c}, {compress_output, 164, 0x1f}, {compress_output, 165, 0x4d},
    {compress_output, 166, 0x2f}, {compress_output, 167, 0x4e}, {compress_output, 168, 0x3f},
    {compress_output, 169, 0x4f}, {compress_output, 170, 0x4f}, {compress_output, 171, 0x50},
    {compress_output, 172, 0x5f}, {compress_output, 173, 0x51}, {compress_output, 174, 0x6f},
    {compress_output, 175, 0x52}, {compress_output, 176, 0x7f}, {compress_output, 177, 0x53},
    {compress_output, 178, 0xff}, {compress_output, 179, 0x8f}, {compress_output, 180, 0x54},
    {compress_output, 181, 0x9f}, {compress_output, 182, 0x55}, {compress_output, 183, 0xaf},
    {compress_output, 184, 0x56}, {compress_output, 185, 0xbf}, {compress_output, 186, 0x57},
    {compress_output, 187, 0xcf}, {compress_output, 188, 0x58}, {compress_output, 189, 0xdf},
    {compress_output, 190, 0x59}, {compress_output, 191, 0xef}, {compress_output, 192, 0x5a},
    {compress_output, 193, 0xff}, {compress_output, 194, 0x5b}, {compress_output, 195, 0xff},
    {compress_output, 196, 0x0f}, {compress_output, 197, 0x5d}, {compress_output, 198, 0x1f},
    {compress_output, 199, 0x5e}, {compress_output, 200, 0x2f}, {compress_output, 201, 0x5f},
    {compress_output, 202, 0x3f}, {compress_output, 203, 0x60}, {compress_output, 204, 0x4f},
    {compress_output, 205, 0x61}, {compress_output, 206, 0x5f}, {compress_output, 207, 0x62},
    {compress_output, 208, 0x6f}, {compress_output, 209, 0x63}, {compress_output, 210, 0x7f},
    {compress_output, 211, 0x64}, {compress_output, 212, 0xff}, {compress_output, 213, 0x8f},
    {compress_output, 214, 0x65}, {compress_output, 215, 0x9f}, {compress_output, 216, 0x66},
    {compress_output, 217, 0xaf}, {compress_output, 218, 0x67}, {compress_output, 219, 0xbf},
    {compress_output, 220, 0x68}, {compress_output, 221, 0xcf}, {compress_output, 222, 0x69},
    {compress_output, 223, 0xdf}, {compress_output, 224, 0x6a}, {compress_output, 225, 0xef},
    {compress_output, 226, 0x6b}, {compress_output, 227, 0xff}, {compress_output, 228, 0x6c},
    {compress_output, 229, 0xff}, {compress_output, 230, 0x0f}, {compress_output, 231, 0x6e},
    {compress_output, 232, 0x1f}, {compress_output, 233, 0x6f}, {compress_output, 234, 0x2f},
    {compress_output, 235, 0x70}, {compress_output, 236, 0x3f}, {compress_output, 237, 0x71},
    {compress_output, 238, 0x4f}, {compress_output, 239, 0x72}, {compress_output, 240, 0x5f},
    {compress_output, 241, 0x73}, {compress_output, 242, 0x6f}, {compress_output, 243, 0x74},
    {compress_output, 244, 0x7f}, {compress_output, 245, 0x75}, {compress_output, 246, 0xff},
    {compress_output, 247, 0x8f}, {compress_output, 248, 0x76}, {compress_output, 249, 0x9f},
    {compress_output, 250, 0x77}, {compress_output, 251, 0xaf}, {compress_output, 252, 0x78},
    {compress_output, 253, 0xbf}, {compress_output, 254, 0x79}, {compress_output, 255, 0xcf},
    {compress_output, 256, 0x7a}, {compress_output, 257, 0xdf}, {compress_output, 258, 0x7b},
    {compress_output, 259, 0xef}, {compress_output, 260, 0x7c}, {compress_output, 261, 0xff},
    {compress_output, 262, 0x7d}, {compress_output, 263, 0xff}, {compress_output, 264, 0x0f},
    {compress_output, 265, 0x7f}, {compress_output, 266, 0x1f}, {compress_output, 267, 0x80},
    {compress_output, 268, 0x2f}, {compress_output, 269, 0x81}, {compress_output, 270, 0x3f},
    {compress_output, 271, 0x82}, {compress_output, 272, 0x4f}, {compress_output, 273, 0x83},
    {compress_output, 274, 0x5f}, {compress_output, 275, 0x84}, {compress_output, 276, 0x6f},
    {compress_output, 277, 0x85}, {compress_output, 278, 0x7f}, {compress_output, 279, 0x86},
    {compress_output, 280, 0xff}, {compress_output, 281, 0x8f}, {compress_output, 282, 0x87},
    {compress_output, 283, 0x9f}, {compress_output, 284, 0x88}, {compress_output, 285, 0xaf},
    {compress_output, 286, 0x89}, {compress_output, 287, 0xbf}, {compress_output, 288, 0x8a},
    {compress_output, 289, 0xcf}, {compress_output, 290, 0x8b}, {compress_output, 291, 0xdf},
    {compress_output, 292, 0x8c}, {compress_output, 293, 0xef}, {compress_output, 294, 0x8d},
    {compress_output, 295, 0xff}, {compress_output, 296, 0x8e}, {compress_output, 297, 0xff},
    {compress_output, 298, 0x0f}, {compress_output, 299, 0x90}, {compress_output, 300, 0x1f},
    {compress_output, 301, 0x91}, {compress_output, 302, 0x2f}, {compress_output, 303, 0x92},
    {compress_output, 304, 0x3f}, {compress_output, 305, 0x93}, {compress_output, 306, 0x4f},
    {compress_output, 307, 0x94}, {compress_output, 308, 0x5f}, {compress_output, 309, 0x95},
    {compress_output, 310, 0x6f}, {compress_output, 311, 0x96}, {compress_output, 312, 0x7f},
    {compress_output, 313, 0x97}, {compress_output, 314, 0xff}, {compress_output, 315, 0x8f},
    {compress_output, 316, 0x98}, {compress_output, 317, 0x9f}, {compress_output, 318, 0x99},
    {compress_output, 319, 0xaf}, {compress_output, 320, 0x9a}, {compress_output, 321, 0xbf},
    {compress_output, 322, 0x9b}, {compress_output, 323, 0xcf}, {compress_output, 324, 0x9c},
    {compress_output, 325, 0xdf}, {compress_output, 326, 0x9d}, {compress_output, 327, 0xef},
    {compress_output, 328, 0x9e}, {compress_output, 329, 0xff}, {compress_output, 330, 0x9f},
    {compress_output, 331, 0xff}, {compress_output, 332, 0x0f}, {compress_output, 333, 0xa1},
    {compress_output, 334, 0x1f}, {compress_output, 335, 0xa2}, {compress_output, 336, 0x2f},
    {compress_output, 337, 0xa3}, {compress_output, 338, 0x3f}, {compress_output, 339, 0xa4},
    {compress_output, 340, 0x4f}, {compress_output, 341, 0xa5}, {compress_output, 342, 0x5f},
    {compress_output, 343, 0xa6}, {compress_output, 344, 0x6f}, {compress_output, 345, 0xa7},
    {compress_output, 346, 0x7f}, {compress_output, 347, 0xa8}, {compress_output, 348, 0xff},
    {compress_output, 349, 0x8f}, {compress_output, 350, 0xa9}, {compress_output, 351, 0x9f},
    {compress_output, 352, 0xaa}, {compress_output, 353, 0xaf}, {compress_output, 354, 0xab},
    {compress_output, 355, 0xbf}, {compress_output, 356, 0xac}, {compress_output, 357, 0xcf},
    {compress_output, 358, 0xad}, {compress_output, 359, 0xdf}, {compress_output, 360, 0xae},
    {compress_output, 361, 0xef}, {compress_output, 362, 0xaf}, {compress_output, 363, 0xff},
    {compress_output, 364, 0xb0}, {compress_output, 365, 0xff}, {compress_output, 366, 0x0f},
    {compress_output, 367, 0xb2}, {compress_output, 368, 0x1f}, {compress_output, 369, 0xb3},
    {compress_output, 370, 0x2f}, {compress_output, 371, 0xb4}, {compress_output, 372, 0x3f},
    {compress_output, 373, 0xb5}, {compress_output, 374, 0x4f}, {compress_output, 375, 0xb6},
    {compress_output, 376, 0x5f}, {compress_output, 377, 0xb7}, {compress_output, 378, 0x6f},
    {compress_output, 379, 0xb8}, {compress_output, 380, 0x7f}, {compress_output, 381, 0xb9},
    {compress_output, 382, 0xff}, {compress_output, 383, 0x8f}, {compress_output, 384, 0xba},
    {compress_output, 385, 0x9f}, {compress_output, 386, 0xbb}, {compress_output, 387, 0xaf},
    {compress_output, 388, 0xbc}, {compress_output, 389, 0xbf}, {compress_output, 390, 0xbd},
    {compress_output, 391, 0xcf}, {compress_output, 392, 0xbe}, {compress_output, 393, 0xdf},
    {compress_output, 394, 0xbf}, {compress_output, 395, 0xef}, {compress_output, 396, 0xc0},
    {compress_output, 397, 0xff}, {compress_output, 398, 0xc1}, {compress_output, 399, 0xff},
    {compress_output, 400, 0x0f}, {compress_output, 401, 0xc3}, {compress_output, 402, 0x1f},
    {compress_output, 403, 0xc4}, {compress_output, 404, 0x2f}, {compress_output, 405, 0xc5},
    {compress_output, 406, 0x3f}, {compress_output, 407, 0xc6}, {compress_output, 408, 0x4f},
    {compress_output, 409, 0xc7}, {compress_output, 410, 0x5f}, {compress_output, 411, 0xc8},
    {compress_output, 412, 0x6f}, {compress_output, 413, 0xc9}, {compress_output, 414, 0x7f},
    {compress_output, 415, 0xca}, {compress_output, 416, 0xff}, {compress_output, 417, 0x8f},
    {compress_output, 418, 0xcb}, {compress_output, 419, 0x9f}, {compress_output, 420, 0xcc},
    {compress_output, 421, 0xaf}, {compress_output, 422, 0xcd}, {compress_output, 423, 0xbf},
    {compress_output, 424, 0xce}, {compress_output, 425, 0xcf}, {compress_output, 426, 0xcf},
    {compress_output, 427, 0xdf}, {compress_output, 428, 0xd0}, {compress_output, 429, 0xef},
    {compress_output, 430, 0xd1}, {compress_output, 431, 0xff}, {compress_output, 432, 0xd2},
    {compress_output, 433, 0xff}, {compress_output, 434, 0x0f}, {compress_output, 435, 0xd4},
    {compress_output, 436, 0x1f}, {compress_output, 437, 0xd5}, {compress_output, 438, 0x2f},
    {compress_output, 439, 0xd6}, {compress_output, 440, 0x3f}, {compress_output, 441, 0xd7},
    {compress_output, 442, 0x4f}, {compress_output, 443, 0xd8}, {compress_output, 444, 0x5f},
    {compress_output, 445, 0xd9}, {compress_output, 446, 0x6f}, {compress_output, 447, 0xda},
    {compress_output, 448, 0x7f}, {compress_output, 449, 0xdb}, {compress_output, 450, 0xff},
    {compress_output, 451, 0x8f}, {compress_output, 452, 0xdc}, {compress_output, 453, 0x9f},
    {compress_output, 454, 0xdd}, {compress_output, 455, 0xaf}, {compress_output, 456, 0xde},
    {compress_output, 457, 0xbf}, {compress_output, 458, 0xdf}, {compress_output, 459, 0xcf},
    {compress_output, 460, 0xe0}, {compress_output, 461, 0xdf}, {compress_output, 462, 0xe1},
    {compress_output, 463, 0xef}, {compress_output, 464, 0xe2}, {compress_output, 465, 0xff},
    {compress_output, 466, 0xe3}, {compress_output, 467, 0xff}, {compress_output, 468, 0x0f},
    {compress_output, 469, 0xe5}, {compress_output, 470, 0x1f}, {compress_output, 471, 0xe6},
    {compress_output, 472, 0x2f}, {compress_output, 473, 0xe7}, {compress_output, 474, 0x3f},
    {compress_output, 475, 0xe8}, {compress_output, 476, 0x4f}, {compress_output, 477, 0xe9},
    {compress_output, 478, 0x5f}, {compress_output, 479, 0xea}, {compress_output, 480, 0x6f},
    {compress_output, 481, 0xeb}, {compress_output, 482, 0x7f}, {compress_output, 483, 0xec},
    {compress_output, 484, 0xff}, {compress_output, 485, 0x8f}, {compress_output, 486, 0xed},
    {compress_output, 487, 0x9f}, {compress_output, 488, 0xee}, {compress_output, 489, 0xaf},
    {compress_output, 490, 0xef}, {compress_output, 491, 0xbf}, {compress_output, 492, 0xf0},
    {compress_output, 493, 0xcf}, {compress_output, 494, 0xf1}, {compress_output, 495, 0xdf},
    {compress_output, 496, 0xf2}, {compress_output, 497, 0xef}, {compress_output, 498, 0xf3},
    {compress_output, 499, 0xff}, {compress_output, 500, 0xf4}, {compress_output, 501, 0xff},
    {compress_output, 502, 0x0f}, {compress_output, 503, 0xf6}, {compress_output, 504, 0x1f},
    {compress_output, 505, 0xf7}, {compress_output, 506, 0x2f}, {compress_output, 507, 0xf8},
    {compress_output, 508, 0x3f}, {compress_output, 509, 0xf9}, {compress_output, 510, 0x4f},
    {compress_output, 511, 0xfa}, {compress_output, 512, 0x5f}, {compress_output, 513, 0xfb},
    {compress_output, 514, 0x6f}, {compress_output, 515, 0xfc}, {compress_output, 516, 0x7f},
    {compress_output, 517, 0xfd}, {compress_output, 518, 0x01}, {compress_output, 519, 0x8e},
    {compress_output, 520, 0xfe}, {compress_output, 521, 0x41}, {compress_output, 522, 0x5a},
    {compress_output, 523, 0x42}, {compress_output, 524, 0x43}, {compress_output, 525, 0x44},
    {compress_output, 526, 0x59}, {compress_output, 527, 0x58}, {compress_output, 528, 0x06},
    {compress_output, 529, 0x4d}, {compress_output, 530, 0x96}, {compress_output, 531, 0xff},
    {compress_output, 534, 0x42}, {compress_output, 0, 0x20},   {compress_output, 1, 0x21},
    {compress_output, 2, 0x41},   {compress_output, 3, 0x42},   {compress_output, 4, 0x43},
    {compress_output, 5, 0x44},   {compress_output, 0, 0x06},   {compress_output, 1, 0x21},
    {compress_output, 2, 0x32},   {compress_output, 3, 0x01},
};

enum CompressCalled : uint8_t {
    compress_calls_thread,
    compress_calls_swap,
    compress_calls_signal,
    compress_calls_allocate,
    compress_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CompressCall {
    CompressCalled called{};
    uint8_t argument_count{};
    CompressRef arguments[2]{};
    CompressRef result{};
};

inline constexpr CompressCall compress_calls[] = {
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {compress_calls_thread, 0, {}, {-1, 1}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {compress_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {compress_window, 0}},
    {compress_calls_allocate, 2, {{-1, 4097}, {-1, 6}}, {compress_tree, 0}},
    {compress_calls_release, 1, {{compress_tree, 0}}, {-1, 0}},
    {compress_calls_release, 1, {{compress_window, 0}}, {-1, 0}},
    {compress_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {compress_calls_signal, 1, {{-1, 0}}, {-1, 1}},
};
// End of reference cases wqgnttjjvn.

// Reference cases, generated: set zkwrjhvyxw, 7 cases. Do not edit by hand.
enum ExpandBuffer : int8_t { expand_output, expand_input, expand_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpandCase {
    const char* name{};
    ExpandRef dest{};
    ExpandRef source{};
    uint8_t input_stream[14]{};
    uint32_t thread_id{};
    uint32_t exchange{};
    uint32_t event{};
    uint32_t ready{};
    uint32_t enabled{};
    uint32_t seed{};
    uint32_t result{};
    /// Index into expand_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expand_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExpandCase expand_cases[] = {
    {"end with length bits",
     {expand_output, 0},
     {expand_input, 0},
     {1u, 15u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     0u,
     0,
     0,
     0,
     6},
    {"overlap",
     {expand_output, 0},
     {expand_input, 0},
     {6u, 97u, 31u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     18u,
     0,
     18,
     6,
     6},
    {"cross window end",
     {expand_output, 0},
     {expand_input, 0},
     {14u, 126u, 242u, 255u, 16u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     7u,
     18,
     7,
     12,
     6},
    {"next group",
     {expand_output, 0},
     {expand_input, 0},
     {0u, 128u, 1u, 2u, 3u, 4u, 5u, 6u, 255u, 3u, 22u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     16u,
     25,
     16,
     18,
     6},
    {"no preset",
     {expand_output, 0},
     {expand_input, 0},
     {3u, 50u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     0u,
     1u,
     1145258561u,
     4u,
     41,
     4,
     24,
     6},
    {"preset disabled",
     {expand_output, 0},
     {expand_input, 0},
     {3u, 50u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     1u,
     0u,
     1145258561u,
     4u,
     45,
     4,
     30,
     6},
    {"preset enabled",
     {expand_output, 0},
     {expand_input, 0},
     {3u, 50u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     196864u,
     196880u,
     196896u,
     1u,
     1u,
     1145258561u,
     4u,
     49,
     4,
     36,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExpandChange expand_changes[] = {
    {expand_output, 0, 0x61},  {expand_output, 1, 0x61},  {expand_output, 2, 0x61},
    {expand_output, 3, 0x61},  {expand_output, 4, 0x61},  {expand_output, 5, 0x61},
    {expand_output, 6, 0x61},  {expand_output, 7, 0x61},  {expand_output, 8, 0x61},
    {expand_output, 9, 0x61},  {expand_output, 10, 0x61}, {expand_output, 11, 0x61},
    {expand_output, 12, 0x61}, {expand_output, 13, 0x61}, {expand_output, 14, 0x61},
    {expand_output, 15, 0x61}, {expand_output, 16, 0x61}, {expand_output, 17, 0x61},
    {expand_output, 0, 0x7e},  {expand_output, 1, 0x00},  {expand_output, 2, 0x00},
    {expand_output, 3, 0x7e},  {expand_output, 4, 0x00},  {expand_output, 5, 0x7e},
    {expand_output, 6, 0x00},  {expand_output, 0, 0x80},  {expand_output, 1, 0x01},
    {expand_output, 2, 0x02},  {expand_output, 3, 0x03},  {expand_output, 4, 0x04},
    {expand_output, 5, 0x05},  {expand_output, 6, 0x06},  {expand_output, 7, 0xff},
    {expand_output, 8, 0x80},  {expand_output, 9, 0x01},  {expand_output, 10, 0x02},
    {expand_output, 11, 0x03}, {expand_output, 12, 0x04}, {expand_output, 13, 0x05},
    {expand_output, 14, 0x06}, {expand_output, 15, 0xff}, {expand_output, 0, 0x00},
    {expand_output, 1, 0x00},  {expand_output, 2, 0x00},  {expand_output, 3, 0x00},
    {expand_output, 0, 0x00},  {expand_output, 1, 0x00},  {expand_output, 2, 0x00},
    {expand_output, 3, 0x00},  {expand_output, 0, 0x41},  {expand_output, 1, 0x42},
    {expand_output, 2, 0x43},  {expand_output, 3, 0x44},
};

enum ExpandCalled : uint8_t {
    expand_calls_thread,
    expand_calls_swap,
    expand_calls_signal,
    expand_calls_allocate,
    expand_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExpandCall {
    ExpandCalled called{};
    uint8_t argument_count{};
    ExpandRef arguments[2]{};
    ExpandRef result{};
};

inline constexpr ExpandCall expand_calls[] = {
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
    {expand_calls_thread, 0, {}, {-1, 1}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {expand_calls_allocate, 2, {{-1, 1}, {-1, 4113}}, {expand_window, 0}},
    {expand_calls_release, 1, {{expand_window, 0}}, {-1, 0}},
    {expand_calls_swap, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {expand_calls_signal, 1, {{-1, 0}}, {-1, 1}},
};
// End of reference cases zkwrjhvyxw.

using Dictionary = std::array<uint8_t, 4096>;

/// Checks the window and lookahead against the storage requested for a stream.
void check_window(int64_t bytes) {
    constexpr int64_t window = sqsh::lz77::dictionary_bytes;
    constexpr int64_t lookahead = sqsh::lz77::minimum_match_bytes + sqsh::lz77::token_length_mask;
    OA_CHECK(bytes == window + lookahead);
}

/// Selects the saved window only while both switches are on.
std::span<const uint8_t> dictionary_for(const Dictionary& saved, uint32_t ready, uint32_t enabled) {
    if (ready != preset_cases[0].ready_after || enabled == disable_cases[0].enabled_after)
        return {};
    OA_CHECK(enabled == enable_cases[0].enabled_after);
    return saved;
}

/// Rebuilds a stream from the initial fill and all the bytes written to it.
template <class Case, class Change, size_t N>
std::vector<uint8_t> stream_bytes(const Case& item, const Change (&changes)[N], uint8_t fill) {
    std::vector<uint8_t> bytes(item.result, fill);
    for (const auto& change : std::span(changes).subspan(item.first_change, item.change_count)) {
        OA_CHECK(change.buffer == item.dest.buffer);
        bytes.at(change.offset) = change.value;
    }
    return bytes;
}

/// Checks each complete flag group and the final group, then expands the recorded stream.
void check_compression(const Dictionary& saved) {
    for (const auto& item : compress_cases) {
        const auto calls = std::span(compress_calls).subspan(item.first_call, item.call_count);
        check_window(calls[2].arguments[1].offset);
        OA_CHECK(calls[3].arguments[0].offset == sqsh::lz77::dictionary_bytes + 1);
        std::array<uint8_t, 4104> input{};
        std::ranges::copy(item.input_prefix, input.begin());
        std::ranges::copy(item.input_tail, input.end() - std::size(item.input_tail));
        const auto plain = std::span(input).first(item.length);
        const auto expected = stream_bytes(item, compress_changes, 0);
        const auto dictionary = dictionary_for(saved, item.ready, item.enabled);

        // The sender always starts fresh. Only the decoder takes a saved window.
        if (dictionary.empty()) {
            const auto encoded = sqsh::encode_lz77(plain, expected.size());
            OA_CHECK(encoded.ok());
            if (encoded.ok())
                OA_CHECK(*encoded.value == expected);
        }
        const auto decoded = sqsh::decode_lz77(expected, plain.size(), dictionary);
        OA_CHECK(decoded.ok());
        if (decoded.ok())
            OA_CHECK(std::ranges::equal(*decoded.value, plain));
    }
}

/// Checks overlapping copies, the window boundary and dictionary selection.
void check_expansion(const Dictionary& saved) {
    constexpr uint8_t untouched = 0xa5;
    for (const auto& item : expand_cases) {
        const auto calls = std::span(expand_calls).subspan(item.first_call, item.call_count);
        check_window(calls[2].arguments[1].offset);
        const auto dictionary = dictionary_for(saved, item.ready, item.enabled);
        auto expected = stream_bytes(item, expand_changes, untouched);
        const auto decoded = sqsh::decode_lz77(item.input_stream, expected.size(), dictionary);
        OA_CHECK(decoded.ok());
        if (decoded.ok())
            OA_CHECK(*decoded.value == expected);

        std::array<uint8_t, 32> output;
        output.fill(untouched);
        const auto result = sqsh::decode_lz77_into(item.input_stream, output, dictionary);
        OA_CHECK(result.status == sqsh::Lz77Status::ok);
        OA_CHECK(result.written == item.result);
        expected.resize(output.size(), untouched);
        OA_CHECK(std::ranges::equal(output, expected));
    }
}

/// Checks that the receiver rejects a match missing its second byte.
void check_short_token() {
    constexpr uint8_t incomplete[] = {0x01, 0x10};
    const auto decoded = sqsh::decode_lz77(incomplete, 32);
    OA_CHECK(!decoded.ok());
    OA_CHECK(decoded.error.code == oa::base::bytes::DecodeCode::truncated);
}
} // namespace

int main() {
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_compress().empty());
    const auto& preset = preset_cases[0];
    check_window(preset_calls[preset.first_call].arguments[1].offset);
    constexpr size_t first_seed_byte = 19;
    Dictionary saved{};
    oa::base::bytes::store_le32(saved.data() + first_seed_byte, preset.seed_after);
    check_compression(saved);
    check_expansion(saved);
    check_short_token();
    return oa::test::check_exit_status();
}

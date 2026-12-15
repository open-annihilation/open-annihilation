// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound table cleanup, warnings, weighted choices and interface channel lifetimes.
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::audio::sound;
namespace defs = oa::kingdoms::data::defs_sounds;

// Reference cases, generated: set kgwxmjtmxh, 7 cases. Do not edit by hand.
enum AlarmBuffer : int8_t { alarm_clock };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AlarmRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AlarmCase {
    int32_t unused{};
    uint32_t clock_ticks{};
    uint32_t clock_high{};
    uint32_t frequency_slot{};
    uint32_t counter_slot{};
    int32_t deadline{};
    bool deadline_written{};
    int32_t deadline_after{};
    /// Index into alarm_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AlarmCase alarm_cases[] = {
    {22, 12509u, 0u, 196864u, 197120u, 1251, false, 0, 0, 2},
    {22, 12509u, 0u, 196864u, 197120u, 1250, true, 16250, 2, 3},
    {22, 12509u, 0u, 196864u, 197120u, 1249, true, 16250, 5, 3},
    {22, 4294967286u, 4u, 196864u, 197120u, 0, true, -2147468649, 8, 3},
    {22, 12509u, 0u, 196864u, 197120u, 0, true, 16250, 11, 3},
    {22, 0u, 5u, 196864u, 197120u, (-2147483647 - 1), true, -2147468648, 14, 3},
    {22, 9u, 0u, 196864u, 197120u, 0, true, 15000, 17, 3},
};

enum AlarmCalled : uint8_t { alarm_calls_frequency, alarm_calls_counter, alarm_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AlarmCall {
    AlarmCalled called{};
    uint8_t argument_count{};
    AlarmRef arguments[4]{};
    AlarmRef result{};
};

inline constexpr AlarmCall alarm_calls[] = {
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {alarm_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {alarm_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases kgwxmjtmxh.
// Reference cases, generated: set hzjststztv, 4 cases. Do not edit by hand.
enum CategoryBuffer : int8_t { category_names, category_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CategoryCase {
    CategoryRef key{};
    CategoryRef table_first{};
    CategoryRef table_second{};
    int32_t stored{};
    int32_t count{};
    CategoryRef classes{};
    bool stored_written{};
    int32_t stored_after{};
};

inline constexpr CategoryCase category_cases[] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, 73, 2, {category_table, 0}, true, -1},
    {{category_names, 10},
     {category_names, 0},
     {category_names, 5},
     73,
     2,
     {category_table, 0},
     true,
     1},
    {{category_names, 15},
     {category_names, 0},
     {category_names, 5},
     73,
     2,
     {category_table, 0},
     true,
     -1},
    {{category_names, 17},
     {category_names, 0},
     {category_names, 5},
     73,
     2,
     {category_table, 0},
     true,
     0},
};

// End of reference cases hzjststztv.
// Reference cases, generated: set hwqtzqxwhj, 13 cases. Do not edit by hand.
enum ChannelPlayBuffer : int8_t { channel_play_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChannelPlayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChannelPlayCase {
    ChannelPlayRef self{};
    int32_t slot{};
    int32_t handler_first{};
    int32_t handler_last{};
    uint32_t handler_sample{};
    uint32_t handler_final_sample{};
    uint32_t handler_loader{};
    /// Index into channel_play_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChannelPlayCase channel_play_cases[] = {
    {{channel_play_handler, 0}, -2, 1, 1, 35u, 59u, 17u, 0, 0},
    {{channel_play_handler, 0}, -1, 1, 1, 35u, 59u, 17u, 0, 0},
    {{channel_play_handler, 0}, 0, 0, 0, 35u, 59u, 17u, 0, 0},
    {{channel_play_handler, 0}, 0, 1, 1, 35u, 59u, 17u, 0, 1},
    {{channel_play_handler, 0}, 0, 2, 2, 35u, 59u, 17u, 1, 1},
    {{channel_play_handler, 0}, 0, -1, -1, 35u, 59u, 17u, 2, 1},
    {{channel_play_handler, 0}, 0, (-2147483647 - 1), (-2147483647 - 1), 35u, 59u, 17u, 3, 1},
    {{channel_play_handler, 0}, 0, 2147483647, 2147483647, 35u, 59u, 0u, 4, 0},
    {{channel_play_handler, 0}, 0, 1, 1, 35u, 59u, 0u, 4, 0},
    {{channel_play_handler, 0}, 1, 0, 0, 35u, 59u, 17u, 4, 0},
    {{channel_play_handler, 0}, 127, 1, 1, 35u, 59u, 17u, 4, 1},
    {{channel_play_handler, 0}, 127, 2, 2, 35u, 59u, 0u, 5, 0},
    {{channel_play_handler, 0}, 128, 1, 1, 35u, 59u, 17u, 5, 0},
};

enum ChannelPlayCalled : uint8_t { channel_play_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChannelPlayCall {
    ChannelPlayCalled called{};
    uint8_t argument_count{};
    ChannelPlayRef arguments[6]{};
    ChannelPlayRef result{};
};

inline constexpr ChannelPlayCall channel_play_calls[] = {
    {channel_play_calls_play,
     6,
     {{-1, 17}, {-1, 35}, {-1, 85}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {channel_play_calls_play,
     6,
     {{-1, 17}, {-1, 35}, {-1, 85}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {channel_play_calls_play,
     6,
     {{-1, 17}, {-1, 35}, {-1, 85}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {channel_play_calls_play,
     6,
     {{-1, 17}, {-1, 35}, {-1, 85}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 1}},
    {channel_play_calls_play,
     6,
     {{-1, 17}, {-1, 59}, {-1, 85}, {-1, 4}, {-1, 64}, {-1, 0}},
     {-1, 1}},
};

// End of reference cases hwqtzqxwhj.
// Reference cases, generated: set pxntgqmmxv, 8 cases. Do not edit by hand.
enum ClaimBuffer : int8_t {
    claim_handler,
    claim_memory,
    claim_key,
    claim_joined,
    claim_saved,
    claim_key_info
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimCase {
    const char* name{};
    ClaimRef self{};
    ClaimRef query{};
    uint32_t handler_loader{};
    uint8_t key_first{};
    int32_t key_info_occupied{};
    int32_t result{};
    /// Index into claim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into claim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClaimCase claim_cases[] = {
    {"Horn", {claim_handler, 0}, {claim_key, 0}, 8u, 72u, -1, 127, 0, 1, 0, 0},
    {"empty", {claim_handler, 0}, {claim_key, 0}, 7u, 0u, 0, 0, 1, 1, 0, 0},
    {"Horn", {claim_handler, 0}, {claim_key, 0}, 7u, 72u, 0, 0, 2, 20, 0, 5},
    {"hOrN", {claim_handler, 0}, {claim_key, 0}, 7u, 104u, 1, 0, 22, 1, 5, 0},
    {"Bell", {claim_handler, 0}, {claim_key, 0}, 0u, 66u, 1, 1, 23, 8, 5, 2},
    {"Bell", {claim_handler, 0}, {claim_key, 0}, 9u, 66u, 127, 127, 31, 20, 7, 5},
    {"Bell", {claim_handler, 0}, {claim_key, 0}, 7u, 66u, 128, -1, 51, 0, 12, 0},
    {"horn", {claim_handler, 0}, {claim_key, 0}, 0u, 104u, 128, 0, 51, 1, 12, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimChange claim_changes[] = {
    {claim_handler, 1536, 0x02}, {claim_handler, 12, 0x01},   {claim_handler, 8, 0x00},
    {claim_handler, 9, 0x1a},    {claim_handler, 12, 0x01},   {claim_handler, 16, 0x3a},
    {claim_handler, 17, 0x01},   {claim_joined, 0, 0x53},     {claim_joined, 1, 0x6f},
    {claim_joined, 2, 0x75},     {claim_joined, 3, 0x6e},     {claim_joined, 4, 0x64},
    {claim_joined, 5, 0x73},     {claim_joined, 6, 0x5c},     {claim_joined, 7, 0x48},
    {claim_joined, 8, 0x6f},     {claim_joined, 9, 0x72},     {claim_joined, 10, 0x6e},
    {claim_saved, 0, 0x48},      {claim_saved, 1, 0x6f},      {claim_saved, 2, 0x72},
    {claim_saved, 3, 0x6e},      {claim_handler, 12, 0x02},   {claim_handler, 20, 0x00},
    {claim_handler, 21, 0x19},   {claim_handler, 24, 0x01},   {claim_handler, 28, 0x00},
    {claim_joined, 0, 0x42},     {claim_joined, 1, 0x65},     {claim_joined, 2, 0x6c},
    {claim_joined, 3, 0x6c},     {claim_handler, 1532, 0x00}, {claim_handler, 1533, 0x1a},
    {claim_handler, 1536, 0x01}, {claim_handler, 1540, 0x3a}, {claim_handler, 1541, 0x01},
    {claim_joined, 0, 0x53},     {claim_joined, 1, 0x6f},     {claim_joined, 2, 0x75},
    {claim_joined, 3, 0x6e},     {claim_joined, 4, 0x64},     {claim_joined, 5, 0x73},
    {claim_joined, 6, 0x5c},     {claim_joined, 7, 0x42},     {claim_joined, 8, 0x65},
    {claim_joined, 9, 0x6c},     {claim_joined, 10, 0x6c},    {claim_saved, 0, 0x42},
    {claim_saved, 1, 0x65},      {claim_saved, 2, 0x6c},      {claim_saved, 3, 0x6c},
    {claim_handler, 12, 0x02},
};

enum ClaimCalled : uint8_t { claim_calls_allocate, claim_calls_load, claim_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClaimCall {
    ClaimCalled called{};
    uint8_t argument_count{};
    ClaimRef arguments[2]{};
    ClaimRef result{};
};

inline constexpr ClaimCall claim_calls[] = {
    {claim_calls_allocate, 1, {{-1, 12}}, {claim_joined, 0}},
    {claim_calls_load, 2, {{-1, 7}, {claim_joined, 0}}, {-1, 314}},
    {claim_calls_free, 1, {{claim_joined, 0}}, {-1, 0}},
    {claim_calls_free, 1, {{claim_memory, 7}}, {-1, 0}},
    {claim_calls_allocate, 1, {{-1, 5}}, {claim_saved, 0}},
    {claim_calls_free, 1, {{claim_memory, 7}}, {-1, 0}},
    {claim_calls_allocate, 1, {{-1, 5}}, {claim_joined, 0}},
    {claim_calls_allocate, 1, {{-1, 12}}, {claim_joined, 0}},
    {claim_calls_load, 2, {{-1, 9}, {claim_joined, 0}}, {-1, 314}},
    {claim_calls_free, 1, {{claim_joined, 0}}, {-1, 0}},
    {claim_calls_free, 1, {{claim_memory, 7}}, {-1, 0}},
    {claim_calls_allocate, 1, {{-1, 5}}, {claim_saved, 0}},
};

// End of reference cases pxntgqmmxv.
// Reference cases, generated: set nhqmwxhptr, 1 case. Do not edit by hand.
enum CreateBuffer : int8_t { create_handler, create_memory };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreateCase {
    CreateRef self{};
    CreateRef result{};
    /// Index into create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreateCase create_cases[] = {
    {{create_handler, 0}, {create_handler, 0}, 0, 132, 0, 129},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CreateChange create_changes[] = {
    {create_handler, 12, 0x00}, {create_handler, 1540, 0x00}, {create_handler, 1544, 0x00},
    {create_memory, 0, 0x00},   {create_memory, 1, 0x00},     {create_memory, 2, 0x00},
    {create_memory, 3, 0x00},   {create_memory, 4, 0x00},     {create_memory, 5, 0x00},
    {create_memory, 6, 0x00},   {create_memory, 7, 0x00},     {create_memory, 8, 0x00},
    {create_memory, 9, 0x00},   {create_memory, 10, 0x00},    {create_memory, 11, 0x00},
    {create_memory, 12, 0x00},  {create_memory, 13, 0x00},    {create_memory, 14, 0x00},
    {create_memory, 15, 0x00},  {create_memory, 16, 0x00},    {create_memory, 17, 0x00},
    {create_memory, 18, 0x00},  {create_memory, 19, 0x00},    {create_memory, 20, 0x00},
    {create_memory, 21, 0x00},  {create_memory, 22, 0x00},    {create_memory, 23, 0x00},
    {create_memory, 24, 0x00},  {create_memory, 25, 0x00},    {create_memory, 26, 0x00},
    {create_memory, 27, 0x00},  {create_memory, 28, 0x00},    {create_memory, 29, 0x00},
    {create_memory, 30, 0x00},  {create_memory, 31, 0x00},    {create_memory, 32, 0x00},
    {create_memory, 33, 0x00},  {create_memory, 34, 0x00},    {create_memory, 35, 0x00},
    {create_memory, 36, 0x00},  {create_memory, 37, 0x00},    {create_memory, 38, 0x00},
    {create_memory, 39, 0x00},  {create_memory, 40, 0x00},    {create_memory, 41, 0x00},
    {create_memory, 42, 0x00},  {create_memory, 43, 0x00},    {create_memory, 44, 0x00},
    {create_memory, 45, 0x00},  {create_memory, 46, 0x00},    {create_memory, 47, 0x00},
    {create_memory, 48, 0x00},  {create_memory, 49, 0x00},    {create_memory, 50, 0x00},
    {create_memory, 51, 0x00},  {create_memory, 52, 0x00},    {create_memory, 53, 0x00},
    {create_memory, 54, 0x00},  {create_memory, 55, 0x00},    {create_memory, 56, 0x00},
    {create_memory, 57, 0x00},  {create_memory, 58, 0x00},    {create_memory, 59, 0x00},
    {create_memory, 60, 0x00},  {create_memory, 61, 0x00},    {create_memory, 62, 0x00},
    {create_memory, 63, 0x00},  {create_memory, 64, 0x00},    {create_memory, 65, 0x00},
    {create_memory, 66, 0x00},  {create_memory, 67, 0x00},    {create_memory, 68, 0x00},
    {create_memory, 69, 0x00},  {create_memory, 70, 0x00},    {create_memory, 71, 0x00},
    {create_memory, 72, 0x00},  {create_memory, 73, 0x00},    {create_memory, 74, 0x00},
    {create_memory, 75, 0x00},  {create_memory, 76, 0x00},    {create_memory, 77, 0x00},
    {create_memory, 78, 0x00},  {create_memory, 79, 0x00},    {create_memory, 80, 0x00},
    {create_memory, 81, 0x00},  {create_memory, 82, 0x00},    {create_memory, 83, 0x00},
    {create_memory, 84, 0x00},  {create_memory, 85, 0x00},    {create_memory, 86, 0x00},
    {create_memory, 87, 0x00},  {create_memory, 88, 0x00},    {create_memory, 89, 0x00},
    {create_memory, 90, 0x00},  {create_memory, 91, 0x00},    {create_memory, 92, 0x00},
    {create_memory, 93, 0x00},  {create_memory, 94, 0x00},    {create_memory, 95, 0x00},
    {create_memory, 96, 0x00},  {create_memory, 97, 0x00},    {create_memory, 98, 0x00},
    {create_memory, 99, 0x00},  {create_memory, 100, 0x00},   {create_memory, 101, 0x00},
    {create_memory, 102, 0x00}, {create_memory, 103, 0x00},   {create_memory, 104, 0x00},
    {create_memory, 105, 0x00}, {create_memory, 106, 0x00},   {create_memory, 107, 0x00},
    {create_memory, 108, 0x00}, {create_memory, 109, 0x00},   {create_memory, 110, 0x00},
    {create_memory, 111, 0x00}, {create_memory, 112, 0x00},   {create_memory, 113, 0x00},
    {create_memory, 114, 0x00}, {create_memory, 115, 0x00},   {create_memory, 116, 0x00},
    {create_memory, 117, 0x00}, {create_memory, 118, 0x00},   {create_memory, 119, 0x00},
    {create_memory, 120, 0x00}, {create_memory, 121, 0x00},   {create_memory, 122, 0x00},
    {create_memory, 123, 0x00}, {create_memory, 124, 0x00},   {create_memory, 125, 0x00},
    {create_memory, 126, 0x00}, {create_memory, 127, 0x00},   {create_memory, 128, 0x00},
};

enum CreateCalled : uint8_t { create_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateCall {
    CreateCalled called{};
    uint8_t argument_count{};
    CreateRef arguments[1]{};
    CreateRef result{};
};

inline constexpr CreateCall create_calls[] = {
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 0}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 1}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 2}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 3}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 4}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 5}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 6}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 7}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 8}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 9}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 10}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 11}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 12}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 13}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 14}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 15}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 16}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 17}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 18}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 19}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 20}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 21}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 22}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 23}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 24}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 25}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 26}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 27}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 28}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 29}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 30}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 31}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 32}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 33}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 34}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 35}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 36}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 37}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 38}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 39}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 40}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 41}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 42}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 43}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 44}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 45}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 46}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 47}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 48}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 49}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 50}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 51}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 52}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 53}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 54}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 55}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 56}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 57}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 58}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 59}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 60}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 61}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 62}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 63}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 64}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 65}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 66}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 67}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 68}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 69}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 70}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 71}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 72}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 73}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 74}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 75}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 76}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 77}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 78}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 79}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 80}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 81}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 82}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 83}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 84}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 85}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 86}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 87}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 88}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 89}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 90}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 91}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 92}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 93}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 94}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 95}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 96}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 97}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 98}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 99}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 100}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 101}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 102}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 103}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 104}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 105}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 106}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 107}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 108}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 109}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 110}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 111}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 112}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 113}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 114}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 115}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 116}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 117}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 118}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 119}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 120}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 121}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 122}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 123}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 124}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 125}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 126}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 127}},
    {create_calls_allocate, 1, {{-1, 1}}, {create_memory, 128}},
};

// End of reference cases nhqmwxhptr.
// Reference cases, generated: set rxrxrkszxr, 2 cases. Do not edit by hand.
enum DestroyBuffer : int8_t { destroy_handler, destroy_memory };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    DestroyRef self{};
    uint32_t handler_loader{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {{destroy_handler, 0}, 14u, 0, 384, 0, 131},
    {{destroy_handler, 0}, 0u, 384, 384, 131, 129},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyChange destroy_changes[] = {
    {destroy_handler, 8, 0x00},    {destroy_handler, 9, 0x00},    {destroy_handler, 11, 0x00},
    {destroy_handler, 20, 0x00},   {destroy_handler, 21, 0x00},   {destroy_handler, 23, 0x00},
    {destroy_handler, 32, 0x00},   {destroy_handler, 33, 0x00},   {destroy_handler, 35, 0x00},
    {destroy_handler, 44, 0x00},   {destroy_handler, 45, 0x00},   {destroy_handler, 47, 0x00},
    {destroy_handler, 56, 0x00},   {destroy_handler, 57, 0x00},   {destroy_handler, 59, 0x00},
    {destroy_handler, 68, 0x00},   {destroy_handler, 69, 0x00},   {destroy_handler, 71, 0x00},
    {destroy_handler, 80, 0x00},   {destroy_handler, 81, 0x00},   {destroy_handler, 83, 0x00},
    {destroy_handler, 92, 0x00},   {destroy_handler, 93, 0x00},   {destroy_handler, 95, 0x00},
    {destroy_handler, 104, 0x00},  {destroy_handler, 105, 0x00},  {destroy_handler, 107, 0x00},
    {destroy_handler, 116, 0x00},  {destroy_handler, 117, 0x00},  {destroy_handler, 119, 0x00},
    {destroy_handler, 128, 0x00},  {destroy_handler, 129, 0x00},  {destroy_handler, 131, 0x00},
    {destroy_handler, 140, 0x00},  {destroy_handler, 141, 0x00},  {destroy_handler, 143, 0x00},
    {destroy_handler, 152, 0x00},  {destroy_handler, 153, 0x00},  {destroy_handler, 155, 0x00},
    {destroy_handler, 164, 0x00},  {destroy_handler, 165, 0x00},  {destroy_handler, 167, 0x00},
    {destroy_handler, 176, 0x00},  {destroy_handler, 177, 0x00},  {destroy_handler, 179, 0x00},
    {destroy_handler, 188, 0x00},  {destroy_handler, 189, 0x00},  {destroy_handler, 191, 0x00},
    {destroy_handler, 200, 0x00},  {destroy_handler, 201, 0x00},  {destroy_handler, 203, 0x00},
    {destroy_handler, 212, 0x00},  {destroy_handler, 213, 0x00},  {destroy_handler, 215, 0x00},
    {destroy_handler, 224, 0x00},  {destroy_handler, 225, 0x00},  {destroy_handler, 227, 0x00},
    {destroy_handler, 236, 0x00},  {destroy_handler, 237, 0x00},  {destroy_handler, 239, 0x00},
    {destroy_handler, 248, 0x00},  {destroy_handler, 249, 0x00},  {destroy_handler, 251, 0x00},
    {destroy_handler, 260, 0x00},  {destroy_handler, 261, 0x00},  {destroy_handler, 263, 0x00},
    {destroy_handler, 272, 0x00},  {destroy_handler, 273, 0x00},  {destroy_handler, 275, 0x00},
    {destroy_handler, 284, 0x00},  {destroy_handler, 285, 0x00},  {destroy_handler, 287, 0x00},
    {destroy_handler, 296, 0x00},  {destroy_handler, 297, 0x00},  {destroy_handler, 299, 0x00},
    {destroy_handler, 308, 0x00},  {destroy_handler, 309, 0x00},  {destroy_handler, 311, 0x00},
    {destroy_handler, 320, 0x00},  {destroy_handler, 321, 0x00},  {destroy_handler, 323, 0x00},
    {destroy_handler, 332, 0x00},  {destroy_handler, 333, 0x00},  {destroy_handler, 335, 0x00},
    {destroy_handler, 344, 0x00},  {destroy_handler, 345, 0x00},  {destroy_handler, 347, 0x00},
    {destroy_handler, 356, 0x00},  {destroy_handler, 357, 0x00},  {destroy_handler, 359, 0x00},
    {destroy_handler, 368, 0x00},  {destroy_handler, 369, 0x00},  {destroy_handler, 371, 0x00},
    {destroy_handler, 380, 0x00},  {destroy_handler, 381, 0x00},  {destroy_handler, 383, 0x00},
    {destroy_handler, 392, 0x00},  {destroy_handler, 393, 0x00},  {destroy_handler, 395, 0x00},
    {destroy_handler, 404, 0x00},  {destroy_handler, 405, 0x00},  {destroy_handler, 407, 0x00},
    {destroy_handler, 416, 0x00},  {destroy_handler, 417, 0x00},  {destroy_handler, 419, 0x00},
    {destroy_handler, 428, 0x00},  {destroy_handler, 429, 0x00},  {destroy_handler, 431, 0x00},
    {destroy_handler, 440, 0x00},  {destroy_handler, 441, 0x00},  {destroy_handler, 443, 0x00},
    {destroy_handler, 452, 0x00},  {destroy_handler, 453, 0x00},  {destroy_handler, 455, 0x00},
    {destroy_handler, 464, 0x00},  {destroy_handler, 465, 0x00},  {destroy_handler, 467, 0x00},
    {destroy_handler, 476, 0x00},  {destroy_handler, 477, 0x00},  {destroy_handler, 479, 0x00},
    {destroy_handler, 488, 0x00},  {destroy_handler, 489, 0x00},  {destroy_handler, 491, 0x00},
    {destroy_handler, 500, 0x00},  {destroy_handler, 501, 0x00},  {destroy_handler, 503, 0x00},
    {destroy_handler, 512, 0x00},  {destroy_handler, 513, 0x00},  {destroy_handler, 515, 0x00},
    {destroy_handler, 524, 0x00},  {destroy_handler, 525, 0x00},  {destroy_handler, 527, 0x00},
    {destroy_handler, 536, 0x00},  {destroy_handler, 537, 0x00},  {destroy_handler, 539, 0x00},
    {destroy_handler, 548, 0x00},  {destroy_handler, 549, 0x00},  {destroy_handler, 551, 0x00},
    {destroy_handler, 560, 0x00},  {destroy_handler, 561, 0x00},  {destroy_handler, 563, 0x00},
    {destroy_handler, 572, 0x00},  {destroy_handler, 573, 0x00},  {destroy_handler, 575, 0x00},
    {destroy_handler, 584, 0x00},  {destroy_handler, 585, 0x00},  {destroy_handler, 587, 0x00},
    {destroy_handler, 596, 0x00},  {destroy_handler, 597, 0x00},  {destroy_handler, 599, 0x00},
    {destroy_handler, 608, 0x00},  {destroy_handler, 609, 0x00},  {destroy_handler, 611, 0x00},
    {destroy_handler, 620, 0x00},  {destroy_handler, 621, 0x00},  {destroy_handler, 623, 0x00},
    {destroy_handler, 632, 0x00},  {destroy_handler, 633, 0x00},  {destroy_handler, 635, 0x00},
    {destroy_handler, 644, 0x00},  {destroy_handler, 645, 0x00},  {destroy_handler, 647, 0x00},
    {destroy_handler, 656, 0x00},  {destroy_handler, 657, 0x00},  {destroy_handler, 659, 0x00},
    {destroy_handler, 668, 0x00},  {destroy_handler, 669, 0x00},  {destroy_handler, 671, 0x00},
    {destroy_handler, 680, 0x00},  {destroy_handler, 681, 0x00},  {destroy_handler, 683, 0x00},
    {destroy_handler, 692, 0x00},  {destroy_handler, 693, 0x00},  {destroy_handler, 695, 0x00},
    {destroy_handler, 704, 0x00},  {destroy_handler, 705, 0x00},  {destroy_handler, 707, 0x00},
    {destroy_handler, 716, 0x00},  {destroy_handler, 717, 0x00},  {destroy_handler, 719, 0x00},
    {destroy_handler, 728, 0x00},  {destroy_handler, 729, 0x00},  {destroy_handler, 731, 0x00},
    {destroy_handler, 740, 0x00},  {destroy_handler, 741, 0x00},  {destroy_handler, 743, 0x00},
    {destroy_handler, 752, 0x00},  {destroy_handler, 753, 0x00},  {destroy_handler, 755, 0x00},
    {destroy_handler, 764, 0x00},  {destroy_handler, 765, 0x00},  {destroy_handler, 767, 0x00},
    {destroy_handler, 776, 0x00},  {destroy_handler, 777, 0x00},  {destroy_handler, 779, 0x00},
    {destroy_handler, 788, 0x00},  {destroy_handler, 789, 0x00},  {destroy_handler, 791, 0x00},
    {destroy_handler, 800, 0x00},  {destroy_handler, 801, 0x00},  {destroy_handler, 803, 0x00},
    {destroy_handler, 812, 0x00},  {destroy_handler, 813, 0x00},  {destroy_handler, 815, 0x00},
    {destroy_handler, 824, 0x00},  {destroy_handler, 825, 0x00},  {destroy_handler, 827, 0x00},
    {destroy_handler, 836, 0x00},  {destroy_handler, 837, 0x00},  {destroy_handler, 839, 0x00},
    {destroy_handler, 848, 0x00},  {destroy_handler, 849, 0x00},  {destroy_handler, 851, 0x00},
    {destroy_handler, 860, 0x00},  {destroy_handler, 861, 0x00},  {destroy_handler, 863, 0x00},
    {destroy_handler, 872, 0x00},  {destroy_handler, 873, 0x00},  {destroy_handler, 875, 0x00},
    {destroy_handler, 884, 0x00},  {destroy_handler, 885, 0x00},  {destroy_handler, 887, 0x00},
    {destroy_handler, 896, 0x00},  {destroy_handler, 897, 0x00},  {destroy_handler, 899, 0x00},
    {destroy_handler, 908, 0x00},  {destroy_handler, 909, 0x00},  {destroy_handler, 911, 0x00},
    {destroy_handler, 920, 0x00},  {destroy_handler, 921, 0x00},  {destroy_handler, 923, 0x00},
    {destroy_handler, 932, 0x00},  {destroy_handler, 933, 0x00},  {destroy_handler, 935, 0x00},
    {destroy_handler, 944, 0x00},  {destroy_handler, 945, 0x00},  {destroy_handler, 947, 0x00},
    {destroy_handler, 956, 0x00},  {destroy_handler, 957, 0x00},  {destroy_handler, 959, 0x00},
    {destroy_handler, 968, 0x00},  {destroy_handler, 969, 0x00},  {destroy_handler, 971, 0x00},
    {destroy_handler, 980, 0x00},  {destroy_handler, 981, 0x00},  {destroy_handler, 983, 0x00},
    {destroy_handler, 992, 0x00},  {destroy_handler, 993, 0x00},  {destroy_handler, 995, 0x00},
    {destroy_handler, 1004, 0x00}, {destroy_handler, 1005, 0x00}, {destroy_handler, 1007, 0x00},
    {destroy_handler, 1016, 0x00}, {destroy_handler, 1017, 0x00}, {destroy_handler, 1019, 0x00},
    {destroy_handler, 1028, 0x00}, {destroy_handler, 1029, 0x00}, {destroy_handler, 1031, 0x00},
    {destroy_handler, 1040, 0x00}, {destroy_handler, 1041, 0x00}, {destroy_handler, 1043, 0x00},
    {destroy_handler, 1052, 0x00}, {destroy_handler, 1053, 0x00}, {destroy_handler, 1055, 0x00},
    {destroy_handler, 1064, 0x00}, {destroy_handler, 1065, 0x00}, {destroy_handler, 1067, 0x00},
    {destroy_handler, 1076, 0x00}, {destroy_handler, 1077, 0x00}, {destroy_handler, 1079, 0x00},
    {destroy_handler, 1088, 0x00}, {destroy_handler, 1089, 0x00}, {destroy_handler, 1091, 0x00},
    {destroy_handler, 1100, 0x00}, {destroy_handler, 1101, 0x00}, {destroy_handler, 1103, 0x00},
    {destroy_handler, 1112, 0x00}, {destroy_handler, 1113, 0x00}, {destroy_handler, 1115, 0x00},
    {destroy_handler, 1124, 0x00}, {destroy_handler, 1125, 0x00}, {destroy_handler, 1127, 0x00},
    {destroy_handler, 1136, 0x00}, {destroy_handler, 1137, 0x00}, {destroy_handler, 1139, 0x00},
    {destroy_handler, 1148, 0x00}, {destroy_handler, 1149, 0x00}, {destroy_handler, 1151, 0x00},
    {destroy_handler, 1160, 0x00}, {destroy_handler, 1161, 0x00}, {destroy_handler, 1163, 0x00},
    {destroy_handler, 1172, 0x00}, {destroy_handler, 1173, 0x00}, {destroy_handler, 1175, 0x00},
    {destroy_handler, 1184, 0x00}, {destroy_handler, 1185, 0x00}, {destroy_handler, 1187, 0x00},
    {destroy_handler, 1196, 0x00}, {destroy_handler, 1197, 0x00}, {destroy_handler, 1199, 0x00},
    {destroy_handler, 1208, 0x00}, {destroy_handler, 1209, 0x00}, {destroy_handler, 1211, 0x00},
    {destroy_handler, 1220, 0x00}, {destroy_handler, 1221, 0x00}, {destroy_handler, 1223, 0x00},
    {destroy_handler, 1232, 0x00}, {destroy_handler, 1233, 0x00}, {destroy_handler, 1235, 0x00},
    {destroy_handler, 1244, 0x00}, {destroy_handler, 1245, 0x00}, {destroy_handler, 1247, 0x00},
    {destroy_handler, 1256, 0x00}, {destroy_handler, 1257, 0x00}, {destroy_handler, 1259, 0x00},
    {destroy_handler, 1268, 0x00}, {destroy_handler, 1269, 0x00}, {destroy_handler, 1271, 0x00},
    {destroy_handler, 1280, 0x00}, {destroy_handler, 1281, 0x00}, {destroy_handler, 1283, 0x00},
    {destroy_handler, 1292, 0x00}, {destroy_handler, 1293, 0x00}, {destroy_handler, 1295, 0x00},
    {destroy_handler, 1304, 0x00}, {destroy_handler, 1305, 0x00}, {destroy_handler, 1307, 0x00},
    {destroy_handler, 1316, 0x00}, {destroy_handler, 1317, 0x00}, {destroy_handler, 1319, 0x00},
    {destroy_handler, 1328, 0x00}, {destroy_handler, 1329, 0x00}, {destroy_handler, 1331, 0x00},
    {destroy_handler, 1340, 0x00}, {destroy_handler, 1341, 0x00}, {destroy_handler, 1343, 0x00},
    {destroy_handler, 1352, 0x00}, {destroy_handler, 1353, 0x00}, {destroy_handler, 1355, 0x00},
    {destroy_handler, 1364, 0x00}, {destroy_handler, 1365, 0x00}, {destroy_handler, 1367, 0x00},
    {destroy_handler, 1376, 0x00}, {destroy_handler, 1377, 0x00}, {destroy_handler, 1379, 0x00},
    {destroy_handler, 1388, 0x00}, {destroy_handler, 1389, 0x00}, {destroy_handler, 1391, 0x00},
    {destroy_handler, 1400, 0x00}, {destroy_handler, 1401, 0x00}, {destroy_handler, 1403, 0x00},
    {destroy_handler, 1412, 0x00}, {destroy_handler, 1413, 0x00}, {destroy_handler, 1415, 0x00},
    {destroy_handler, 1424, 0x00}, {destroy_handler, 1425, 0x00}, {destroy_handler, 1427, 0x00},
    {destroy_handler, 1436, 0x00}, {destroy_handler, 1437, 0x00}, {destroy_handler, 1439, 0x00},
    {destroy_handler, 1448, 0x00}, {destroy_handler, 1449, 0x00}, {destroy_handler, 1451, 0x00},
    {destroy_handler, 1460, 0x00}, {destroy_handler, 1461, 0x00}, {destroy_handler, 1463, 0x00},
    {destroy_handler, 1472, 0x00}, {destroy_handler, 1473, 0x00}, {destroy_handler, 1475, 0x00},
    {destroy_handler, 1484, 0x00}, {destroy_handler, 1485, 0x00}, {destroy_handler, 1487, 0x00},
    {destroy_handler, 1496, 0x00}, {destroy_handler, 1497, 0x00}, {destroy_handler, 1499, 0x00},
    {destroy_handler, 1508, 0x00}, {destroy_handler, 1509, 0x00}, {destroy_handler, 1511, 0x00},
    {destroy_handler, 1520, 0x00}, {destroy_handler, 1521, 0x00}, {destroy_handler, 1523, 0x00},
    {destroy_handler, 1532, 0x00}, {destroy_handler, 1533, 0x00}, {destroy_handler, 1535, 0x00},
    {destroy_handler, 8, 0x00},    {destroy_handler, 9, 0x00},    {destroy_handler, 11, 0x00},
    {destroy_handler, 20, 0x00},   {destroy_handler, 21, 0x00},   {destroy_handler, 23, 0x00},
    {destroy_handler, 32, 0x00},   {destroy_handler, 33, 0x00},   {destroy_handler, 35, 0x00},
    {destroy_handler, 44, 0x00},   {destroy_handler, 45, 0x00},   {destroy_handler, 47, 0x00},
    {destroy_handler, 56, 0x00},   {destroy_handler, 57, 0x00},   {destroy_handler, 59, 0x00},
    {destroy_handler, 68, 0x00},   {destroy_handler, 69, 0x00},   {destroy_handler, 71, 0x00},
    {destroy_handler, 80, 0x00},   {destroy_handler, 81, 0x00},   {destroy_handler, 83, 0x00},
    {destroy_handler, 92, 0x00},   {destroy_handler, 93, 0x00},   {destroy_handler, 95, 0x00},
    {destroy_handler, 104, 0x00},  {destroy_handler, 105, 0x00},  {destroy_handler, 107, 0x00},
    {destroy_handler, 116, 0x00},  {destroy_handler, 117, 0x00},  {destroy_handler, 119, 0x00},
    {destroy_handler, 128, 0x00},  {destroy_handler, 129, 0x00},  {destroy_handler, 131, 0x00},
    {destroy_handler, 140, 0x00},  {destroy_handler, 141, 0x00},  {destroy_handler, 143, 0x00},
    {destroy_handler, 152, 0x00},  {destroy_handler, 153, 0x00},  {destroy_handler, 155, 0x00},
    {destroy_handler, 164, 0x00},  {destroy_handler, 165, 0x00},  {destroy_handler, 167, 0x00},
    {destroy_handler, 176, 0x00},  {destroy_handler, 177, 0x00},  {destroy_handler, 179, 0x00},
    {destroy_handler, 188, 0x00},  {destroy_handler, 189, 0x00},  {destroy_handler, 191, 0x00},
    {destroy_handler, 200, 0x00},  {destroy_handler, 201, 0x00},  {destroy_handler, 203, 0x00},
    {destroy_handler, 212, 0x00},  {destroy_handler, 213, 0x00},  {destroy_handler, 215, 0x00},
    {destroy_handler, 224, 0x00},  {destroy_handler, 225, 0x00},  {destroy_handler, 227, 0x00},
    {destroy_handler, 236, 0x00},  {destroy_handler, 237, 0x00},  {destroy_handler, 239, 0x00},
    {destroy_handler, 248, 0x00},  {destroy_handler, 249, 0x00},  {destroy_handler, 251, 0x00},
    {destroy_handler, 260, 0x00},  {destroy_handler, 261, 0x00},  {destroy_handler, 263, 0x00},
    {destroy_handler, 272, 0x00},  {destroy_handler, 273, 0x00},  {destroy_handler, 275, 0x00},
    {destroy_handler, 284, 0x00},  {destroy_handler, 285, 0x00},  {destroy_handler, 287, 0x00},
    {destroy_handler, 296, 0x00},  {destroy_handler, 297, 0x00},  {destroy_handler, 299, 0x00},
    {destroy_handler, 308, 0x00},  {destroy_handler, 309, 0x00},  {destroy_handler, 311, 0x00},
    {destroy_handler, 320, 0x00},  {destroy_handler, 321, 0x00},  {destroy_handler, 323, 0x00},
    {destroy_handler, 332, 0x00},  {destroy_handler, 333, 0x00},  {destroy_handler, 335, 0x00},
    {destroy_handler, 344, 0x00},  {destroy_handler, 345, 0x00},  {destroy_handler, 347, 0x00},
    {destroy_handler, 356, 0x00},  {destroy_handler, 357, 0x00},  {destroy_handler, 359, 0x00},
    {destroy_handler, 368, 0x00},  {destroy_handler, 369, 0x00},  {destroy_handler, 371, 0x00},
    {destroy_handler, 380, 0x00},  {destroy_handler, 381, 0x00},  {destroy_handler, 383, 0x00},
    {destroy_handler, 392, 0x00},  {destroy_handler, 393, 0x00},  {destroy_handler, 395, 0x00},
    {destroy_handler, 404, 0x00},  {destroy_handler, 405, 0x00},  {destroy_handler, 407, 0x00},
    {destroy_handler, 416, 0x00},  {destroy_handler, 417, 0x00},  {destroy_handler, 419, 0x00},
    {destroy_handler, 428, 0x00},  {destroy_handler, 429, 0x00},  {destroy_handler, 431, 0x00},
    {destroy_handler, 440, 0x00},  {destroy_handler, 441, 0x00},  {destroy_handler, 443, 0x00},
    {destroy_handler, 452, 0x00},  {destroy_handler, 453, 0x00},  {destroy_handler, 455, 0x00},
    {destroy_handler, 464, 0x00},  {destroy_handler, 465, 0x00},  {destroy_handler, 467, 0x00},
    {destroy_handler, 476, 0x00},  {destroy_handler, 477, 0x00},  {destroy_handler, 479, 0x00},
    {destroy_handler, 488, 0x00},  {destroy_handler, 489, 0x00},  {destroy_handler, 491, 0x00},
    {destroy_handler, 500, 0x00},  {destroy_handler, 501, 0x00},  {destroy_handler, 503, 0x00},
    {destroy_handler, 512, 0x00},  {destroy_handler, 513, 0x00},  {destroy_handler, 515, 0x00},
    {destroy_handler, 524, 0x00},  {destroy_handler, 525, 0x00},  {destroy_handler, 527, 0x00},
    {destroy_handler, 536, 0x00},  {destroy_handler, 537, 0x00},  {destroy_handler, 539, 0x00},
    {destroy_handler, 548, 0x00},  {destroy_handler, 549, 0x00},  {destroy_handler, 551, 0x00},
    {destroy_handler, 560, 0x00},  {destroy_handler, 561, 0x00},  {destroy_handler, 563, 0x00},
    {destroy_handler, 572, 0x00},  {destroy_handler, 573, 0x00},  {destroy_handler, 575, 0x00},
    {destroy_handler, 584, 0x00},  {destroy_handler, 585, 0x00},  {destroy_handler, 587, 0x00},
    {destroy_handler, 596, 0x00},  {destroy_handler, 597, 0x00},  {destroy_handler, 599, 0x00},
    {destroy_handler, 608, 0x00},  {destroy_handler, 609, 0x00},  {destroy_handler, 611, 0x00},
    {destroy_handler, 620, 0x00},  {destroy_handler, 621, 0x00},  {destroy_handler, 623, 0x00},
    {destroy_handler, 632, 0x00},  {destroy_handler, 633, 0x00},  {destroy_handler, 635, 0x00},
    {destroy_handler, 644, 0x00},  {destroy_handler, 645, 0x00},  {destroy_handler, 647, 0x00},
    {destroy_handler, 656, 0x00},  {destroy_handler, 657, 0x00},  {destroy_handler, 659, 0x00},
    {destroy_handler, 668, 0x00},  {destroy_handler, 669, 0x00},  {destroy_handler, 671, 0x00},
    {destroy_handler, 680, 0x00},  {destroy_handler, 681, 0x00},  {destroy_handler, 683, 0x00},
    {destroy_handler, 692, 0x00},  {destroy_handler, 693, 0x00},  {destroy_handler, 695, 0x00},
    {destroy_handler, 704, 0x00},  {destroy_handler, 705, 0x00},  {destroy_handler, 707, 0x00},
    {destroy_handler, 716, 0x00},  {destroy_handler, 717, 0x00},  {destroy_handler, 719, 0x00},
    {destroy_handler, 728, 0x00},  {destroy_handler, 729, 0x00},  {destroy_handler, 731, 0x00},
    {destroy_handler, 740, 0x00},  {destroy_handler, 741, 0x00},  {destroy_handler, 743, 0x00},
    {destroy_handler, 752, 0x00},  {destroy_handler, 753, 0x00},  {destroy_handler, 755, 0x00},
    {destroy_handler, 764, 0x00},  {destroy_handler, 765, 0x00},  {destroy_handler, 767, 0x00},
    {destroy_handler, 776, 0x00},  {destroy_handler, 777, 0x00},  {destroy_handler, 779, 0x00},
    {destroy_handler, 788, 0x00},  {destroy_handler, 789, 0x00},  {destroy_handler, 791, 0x00},
    {destroy_handler, 800, 0x00},  {destroy_handler, 801, 0x00},  {destroy_handler, 803, 0x00},
    {destroy_handler, 812, 0x00},  {destroy_handler, 813, 0x00},  {destroy_handler, 815, 0x00},
    {destroy_handler, 824, 0x00},  {destroy_handler, 825, 0x00},  {destroy_handler, 827, 0x00},
    {destroy_handler, 836, 0x00},  {destroy_handler, 837, 0x00},  {destroy_handler, 839, 0x00},
    {destroy_handler, 848, 0x00},  {destroy_handler, 849, 0x00},  {destroy_handler, 851, 0x00},
    {destroy_handler, 860, 0x00},  {destroy_handler, 861, 0x00},  {destroy_handler, 863, 0x00},
    {destroy_handler, 872, 0x00},  {destroy_handler, 873, 0x00},  {destroy_handler, 875, 0x00},
    {destroy_handler, 884, 0x00},  {destroy_handler, 885, 0x00},  {destroy_handler, 887, 0x00},
    {destroy_handler, 896, 0x00},  {destroy_handler, 897, 0x00},  {destroy_handler, 899, 0x00},
    {destroy_handler, 908, 0x00},  {destroy_handler, 909, 0x00},  {destroy_handler, 911, 0x00},
    {destroy_handler, 920, 0x00},  {destroy_handler, 921, 0x00},  {destroy_handler, 923, 0x00},
    {destroy_handler, 932, 0x00},  {destroy_handler, 933, 0x00},  {destroy_handler, 935, 0x00},
    {destroy_handler, 944, 0x00},  {destroy_handler, 945, 0x00},  {destroy_handler, 947, 0x00},
    {destroy_handler, 956, 0x00},  {destroy_handler, 957, 0x00},  {destroy_handler, 959, 0x00},
    {destroy_handler, 968, 0x00},  {destroy_handler, 969, 0x00},  {destroy_handler, 971, 0x00},
    {destroy_handler, 980, 0x00},  {destroy_handler, 981, 0x00},  {destroy_handler, 983, 0x00},
    {destroy_handler, 992, 0x00},  {destroy_handler, 993, 0x00},  {destroy_handler, 995, 0x00},
    {destroy_handler, 1004, 0x00}, {destroy_handler, 1005, 0x00}, {destroy_handler, 1007, 0x00},
    {destroy_handler, 1016, 0x00}, {destroy_handler, 1017, 0x00}, {destroy_handler, 1019, 0x00},
    {destroy_handler, 1028, 0x00}, {destroy_handler, 1029, 0x00}, {destroy_handler, 1031, 0x00},
    {destroy_handler, 1040, 0x00}, {destroy_handler, 1041, 0x00}, {destroy_handler, 1043, 0x00},
    {destroy_handler, 1052, 0x00}, {destroy_handler, 1053, 0x00}, {destroy_handler, 1055, 0x00},
    {destroy_handler, 1064, 0x00}, {destroy_handler, 1065, 0x00}, {destroy_handler, 1067, 0x00},
    {destroy_handler, 1076, 0x00}, {destroy_handler, 1077, 0x00}, {destroy_handler, 1079, 0x00},
    {destroy_handler, 1088, 0x00}, {destroy_handler, 1089, 0x00}, {destroy_handler, 1091, 0x00},
    {destroy_handler, 1100, 0x00}, {destroy_handler, 1101, 0x00}, {destroy_handler, 1103, 0x00},
    {destroy_handler, 1112, 0x00}, {destroy_handler, 1113, 0x00}, {destroy_handler, 1115, 0x00},
    {destroy_handler, 1124, 0x00}, {destroy_handler, 1125, 0x00}, {destroy_handler, 1127, 0x00},
    {destroy_handler, 1136, 0x00}, {destroy_handler, 1137, 0x00}, {destroy_handler, 1139, 0x00},
    {destroy_handler, 1148, 0x00}, {destroy_handler, 1149, 0x00}, {destroy_handler, 1151, 0x00},
    {destroy_handler, 1160, 0x00}, {destroy_handler, 1161, 0x00}, {destroy_handler, 1163, 0x00},
    {destroy_handler, 1172, 0x00}, {destroy_handler, 1173, 0x00}, {destroy_handler, 1175, 0x00},
    {destroy_handler, 1184, 0x00}, {destroy_handler, 1185, 0x00}, {destroy_handler, 1187, 0x00},
    {destroy_handler, 1196, 0x00}, {destroy_handler, 1197, 0x00}, {destroy_handler, 1199, 0x00},
    {destroy_handler, 1208, 0x00}, {destroy_handler, 1209, 0x00}, {destroy_handler, 1211, 0x00},
    {destroy_handler, 1220, 0x00}, {destroy_handler, 1221, 0x00}, {destroy_handler, 1223, 0x00},
    {destroy_handler, 1232, 0x00}, {destroy_handler, 1233, 0x00}, {destroy_handler, 1235, 0x00},
    {destroy_handler, 1244, 0x00}, {destroy_handler, 1245, 0x00}, {destroy_handler, 1247, 0x00},
    {destroy_handler, 1256, 0x00}, {destroy_handler, 1257, 0x00}, {destroy_handler, 1259, 0x00},
    {destroy_handler, 1268, 0x00}, {destroy_handler, 1269, 0x00}, {destroy_handler, 1271, 0x00},
    {destroy_handler, 1280, 0x00}, {destroy_handler, 1281, 0x00}, {destroy_handler, 1283, 0x00},
    {destroy_handler, 1292, 0x00}, {destroy_handler, 1293, 0x00}, {destroy_handler, 1295, 0x00},
    {destroy_handler, 1304, 0x00}, {destroy_handler, 1305, 0x00}, {destroy_handler, 1307, 0x00},
    {destroy_handler, 1316, 0x00}, {destroy_handler, 1317, 0x00}, {destroy_handler, 1319, 0x00},
    {destroy_handler, 1328, 0x00}, {destroy_handler, 1329, 0x00}, {destroy_handler, 1331, 0x00},
    {destroy_handler, 1340, 0x00}, {destroy_handler, 1341, 0x00}, {destroy_handler, 1343, 0x00},
    {destroy_handler, 1352, 0x00}, {destroy_handler, 1353, 0x00}, {destroy_handler, 1355, 0x00},
    {destroy_handler, 1364, 0x00}, {destroy_handler, 1365, 0x00}, {destroy_handler, 1367, 0x00},
    {destroy_handler, 1376, 0x00}, {destroy_handler, 1377, 0x00}, {destroy_handler, 1379, 0x00},
    {destroy_handler, 1388, 0x00}, {destroy_handler, 1389, 0x00}, {destroy_handler, 1391, 0x00},
    {destroy_handler, 1400, 0x00}, {destroy_handler, 1401, 0x00}, {destroy_handler, 1403, 0x00},
    {destroy_handler, 1412, 0x00}, {destroy_handler, 1413, 0x00}, {destroy_handler, 1415, 0x00},
    {destroy_handler, 1424, 0x00}, {destroy_handler, 1425, 0x00}, {destroy_handler, 1427, 0x00},
    {destroy_handler, 1436, 0x00}, {destroy_handler, 1437, 0x00}, {destroy_handler, 1439, 0x00},
    {destroy_handler, 1448, 0x00}, {destroy_handler, 1449, 0x00}, {destroy_handler, 1451, 0x00},
    {destroy_handler, 1460, 0x00}, {destroy_handler, 1461, 0x00}, {destroy_handler, 1463, 0x00},
    {destroy_handler, 1472, 0x00}, {destroy_handler, 1473, 0x00}, {destroy_handler, 1475, 0x00},
    {destroy_handler, 1484, 0x00}, {destroy_handler, 1485, 0x00}, {destroy_handler, 1487, 0x00},
    {destroy_handler, 1496, 0x00}, {destroy_handler, 1497, 0x00}, {destroy_handler, 1499, 0x00},
    {destroy_handler, 1508, 0x00}, {destroy_handler, 1509, 0x00}, {destroy_handler, 1511, 0x00},
    {destroy_handler, 1520, 0x00}, {destroy_handler, 1521, 0x00}, {destroy_handler, 1523, 0x00},
    {destroy_handler, 1532, 0x00}, {destroy_handler, 1533, 0x00}, {destroy_handler, 1535, 0x00},
};

enum DestroyCalled : uint8_t { destroy_calls_free, destroy_calls_unload };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[2]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_unload, 2, {{-1, 14}, {-1, 33}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 1}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 2}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 3}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 4}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 5}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 6}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 7}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 8}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 9}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 10}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 11}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 12}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 13}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 14}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 15}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 16}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 17}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 18}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 19}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 20}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 21}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 22}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 23}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 24}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 25}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 26}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 27}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 28}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 29}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 30}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 31}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 32}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 33}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 34}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 35}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 36}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 37}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 38}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 39}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 40}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 41}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 42}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 43}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 44}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 45}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 46}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 47}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 48}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 49}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 50}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 51}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 52}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 53}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 54}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 55}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 56}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 57}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 58}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 59}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 60}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 61}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 62}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 63}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 64}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 65}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 66}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 67}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 68}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 69}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 70}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 71}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 72}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 73}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 74}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 75}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 76}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 77}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 78}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 79}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 80}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 81}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 82}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 83}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 84}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 85}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 86}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 87}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 88}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 89}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 90}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 91}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 92}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 93}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 94}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 95}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 96}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 97}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 98}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 99}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 100}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 101}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 102}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 103}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 104}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 105}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 106}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 107}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 108}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 109}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 110}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 111}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 112}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 113}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 114}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 115}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 116}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 117}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 118}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 119}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 120}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 121}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 122}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 123}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 124}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 125}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 126}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 127}}, {-1, 0}},
    {destroy_calls_unload, 2, {{-1, 14}, {-1, 77}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 128}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 0}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 1}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 2}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 3}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 4}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 5}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 6}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 7}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 8}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 9}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 10}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 11}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 12}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 13}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 14}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 15}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 16}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 17}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 18}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 19}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 20}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 21}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 22}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 23}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 24}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 25}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 26}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 27}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 28}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 29}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 30}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 31}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 32}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 33}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 34}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 35}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 36}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 37}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 38}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 39}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 40}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 41}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 42}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 43}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 44}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 45}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 46}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 47}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 48}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 49}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 50}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 51}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 52}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 53}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 54}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 55}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 56}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 57}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 58}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 59}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 60}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 61}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 62}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 63}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 64}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 65}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 66}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 67}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 68}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 69}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 70}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 71}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 72}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 73}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 74}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 75}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 76}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 77}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 78}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 79}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 80}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 81}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 82}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 83}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 84}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 85}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 86}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 87}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 88}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 89}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 90}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 91}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 92}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 93}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 94}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 95}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 96}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 97}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 98}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 99}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 100}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 101}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 102}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 103}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 104}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 105}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 106}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 107}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 108}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 109}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 110}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 111}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 112}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 113}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 114}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 115}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 116}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 117}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 118}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 119}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 120}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 121}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 122}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 123}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 124}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 125}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 126}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 127}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 128}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_memory, 0}}, {-1, 0}},
};

// End of reference cases rxrxrkszxr.
// Reference cases, generated: set trqprhxyty, 6 cases. Do not edit by hand.
enum FreeHandlesBuffer : int8_t { free_handles_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeHandlesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreeHandlesCase {
    const char* name{};
    int32_t game_count{};
    uint32_t game_slots[4]{};
    FreeHandlesRef match_ref{};
    /// Index into free_handles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_handles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FreeHandlesCase free_handles_cases[] = {
    {"case 0", -2, {87u, 0u, 55u, 99u}, {free_handles_game, 0}, 0, 4, 0, 0},
    {"case 1", 0, {87u, 0u, 55u, 99u}, {free_handles_game, 0}, 4, 0, 0, 0},
    {"case 2", 1, {87u, 0u, 55u, 99u}, {free_handles_game, 0}, 4, 1, 0, 1},
    {"case 3", 3, {87u, 0u, 55u, 99u}, {free_handles_game, 0}, 5, 1, 1, 3},
    {"case 4", 4, {87u, 0u, 55u, 99u}, {free_handles_game, 0}, 6, 1, 4, 4},
    {"shrink during release", 4, {44u, 53u, 52u, 51u}, {free_handles_game, 0}, 7, 1, 8, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreeHandlesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FreeHandlesChange free_handles_changes[] = {
    {free_handles_game, 15992, 0x00},
    {free_handles_game, 15993, 0x00},
    {free_handles_game, 15994, 0x00},
    {free_handles_game, 15995, 0x00},
    {free_handles_game, 15992, 0x00},
    {free_handles_game, 15992, 0x00},
    {free_handles_game, 15992, 0x00},
    {free_handles_game, 15992, 0x00},
};

enum FreeHandlesCalled : uint8_t { free_handles_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreeHandlesCall {
    FreeHandlesCalled called{};
    uint8_t argument_count{};
    FreeHandlesRef arguments[1]{};
    FreeHandlesRef result{};
};

inline constexpr FreeHandlesCall free_handles_calls[] = {
    {free_handles_calls_free, 1, {{-1, 87}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 87}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 55}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 87}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 55}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 99}}, {-1, 0}},
    {free_handles_calls_free, 1, {{-1, 44}}, {-1, 0}},
};

// End of reference cases trqprhxyty.
// Reference cases, generated: set mtqrvnjrss, 6 cases. Do not edit by hand.
enum ReadSoundBuffer : int8_t { read_sound_handler, read_sound_dispatch, read_sound_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadSoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadSoundCase {
    const char* name{};
    ReadSoundRef self{};
    ReadSoundRef input{};
    ReadSoundRef handler_dispatch_table{};
    int32_t result{};
    /// Index into read_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadSoundCase read_sound_cases[] = {
    {"empty", {read_sound_handler, 0}, {read_sound_stream, 0}, {read_sound_dispatch, 0}, -1, 0, 4},
    {"Q", {read_sound_handler, 0}, {read_sound_stream, 0}, {read_sound_dispatch, 0}, 0, 4, 5},
    {"Horn", {read_sound_handler, 0}, {read_sound_stream, 0}, {read_sound_dispatch, 0}, 0, 9, 5},
    {"embedded zero",
     {read_sound_handler, 0},
     {read_sound_stream, 0},
     {read_sound_dispatch, 0},
     -1,
     14,
     4},
    {"two bells",
     {read_sound_handler, 0},
     {read_sound_stream, 0},
     {read_sound_dispatch, 0},
     0,
     18,
     5},
    {"long", {read_sound_handler, 0}, {read_sound_stream, 0}, {read_sound_dispatch, 0}, 0, 23, 5},
};

enum ReadSoundCalled : uint8_t {
    read_sound_calls_integer,
    read_sound_calls_ignore,
    read_sound_calls_read,
    read_sound_calls_claim
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadSoundCall {
    ReadSoundCalled called{};
    uint8_t argument_count{};
    ReadSoundRef arguments[3]{};
    ReadSoundRef result{};
};

inline constexpr ReadSoundCall read_sound_calls[] = {
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read, 3, {{read_sound_stream, 0}, {-2, 0}, {-1, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read, 3, {{read_sound_stream, 0}, {-2, 0}, {-1, 1}}, {read_sound_stream, 0}},
    {read_sound_calls_claim, 2, {{read_sound_handler, 0}, {-2, 0}}, {-1, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read, 3, {{read_sound_stream, 0}, {-2, 0}, {-1, 4}}, {read_sound_stream, 0}},
    {read_sound_calls_claim, 2, {{read_sound_handler, 0}, {-2, 0}}, {-1, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read, 3, {{read_sound_stream, 0}, {-2, 0}, {-1, 5}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read, 3, {{read_sound_stream, 0}, {-2, 0}, {-1, 9}}, {read_sound_stream, 0}},
    {read_sound_calls_claim, 2, {{read_sound_handler, 0}, {-2, 0}}, {-1, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_integer, 2, {{read_sound_stream, 0}, {-2, 0}}, {read_sound_stream, 0}},
    {read_sound_calls_ignore,
     3,
     {{read_sound_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {read_sound_stream, 0}},
    {read_sound_calls_read,
     3,
     {{read_sound_stream, 0}, {-2, 0}, {-1, 255}},
     {read_sound_stream, 0}},
    {read_sound_calls_claim, 2, {{read_sound_handler, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases mtqrvnjrss.
// Reference cases, generated: set qyjztgrqvq, 13 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_handler, release_memory };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    ReleaseRef self{};
    int32_t slot{};
    int32_t handler_first{};
    int32_t handler_last{};
    uint32_t handler_sample{};
    uint32_t handler_final_sample{};
    uint32_t handler_loader{};
    ReleaseRef handler_first_name{};
    ReleaseRef handler_last_name{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {{release_handler, 0},
     -2,
     1,
     1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     0,
     0,
     0,
     0},
    {{release_handler, 0},
     -1,
     1,
     1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     0,
     0,
     0,
     0},
    {{release_handler, 0},
     0,
     0,
     0,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     0,
     0,
     0,
     0},
    {{release_handler, 0},
     0,
     1,
     1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     0,
     4,
     0,
     3},
    {{release_handler, 0},
     0,
     2,
     2,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     4,
     1,
     3,
     0},
    {{release_handler, 0},
     0,
     -1,
     -1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     5,
     1,
     3,
     0},
    {{release_handler, 0},
     0,
     (-2147483647 - 1),
     (-2147483647 - 1),
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     6,
     4,
     3,
     0},
    {{release_handler, 0},
     0,
     2147483647,
     2147483647,
     35u,
     59u,
     0u,
     {release_memory, 2},
     {release_memory, 5},
     10,
     1,
     3,
     0},
    {{release_handler, 0},
     0,
     1,
     1,
     35u,
     59u,
     0u,
     {release_memory, 2},
     {release_memory, 5},
     11,
     4,
     3,
     2},
    {{release_handler, 0},
     1,
     0,
     0,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     15,
     0,
     5,
     0},
    {{release_handler, 0},
     127,
     1,
     1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     15,
     4,
     5,
     3},
    {{release_handler, 0},
     127,
     2,
     2,
     35u,
     59u,
     0u,
     {release_memory, 2},
     {release_memory, 5},
     19,
     1,
     8,
     0},
    {{release_handler, 0},
     128,
     1,
     1,
     35u,
     59u,
     17u,
     {release_memory, 2},
     {release_memory, 5},
     20,
     0,
     8,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseChange release_changes[] = {
    {release_handler, 8, 0x00},    {release_handler, 12, 0x00},   {release_handler, 16, 0x00},
    {release_memory, 0, 0x00},     {release_handler, 12, 0x01},   {release_handler, 12, 0xfe},
    {release_handler, 12, 0xff},   {release_handler, 13, 0xff},   {release_handler, 14, 0xff},
    {release_handler, 15, 0x7f},   {release_handler, 12, 0xfe},   {release_handler, 8, 0x00},
    {release_handler, 12, 0x00},   {release_handler, 16, 0x00},   {release_memory, 0, 0x00},
    {release_handler, 1532, 0x00}, {release_handler, 1536, 0x00}, {release_handler, 1540, 0x00},
    {release_memory, 0, 0x00},     {release_handler, 1536, 0x01},
};

enum ReleaseCalled : uint8_t { release_calls_free, release_calls_allocate, release_calls_unload };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[2]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_free, 1, {{release_memory, 2}}, {-1, 0}},
    {release_calls_allocate, 1, {{-1, 1}}, {release_memory, 0}},
    {release_calls_unload, 2, {{-1, 17}, {-1, 35}}, {-1, 0}},
    {release_calls_free, 1, {{release_memory, 2}}, {-1, 0}},
    {release_calls_allocate, 1, {{-1, 1}}, {release_memory, 0}},
    {release_calls_free, 1, {{release_memory, 5}}, {-1, 0}},
    {release_calls_allocate, 1, {{-1, 1}}, {release_memory, 0}},
    {release_calls_unload, 2, {{-1, 17}, {-1, 59}}, {-1, 0}},
};

// End of reference cases qyjztgrqvq.
// Reference cases, generated: set wztnphtjsg, 13 cases. Do not edit by hand.
enum RetainBuffer : int8_t { retain_handler };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RetainRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RetainCase {
    RetainRef self{};
    int32_t slot{};
    int32_t handler_first{};
    int32_t handler_last{};
    uint32_t handler_sample{};
    uint32_t handler_final_sample{};
    uint32_t handler_loader{};
    /// Index into retain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RetainCase retain_cases[] = {
    {{retain_handler, 0}, -2, 1, 1, 35u, 59u, 17u, 0, 0},
    {{retain_handler, 0}, -1, 1, 1, 35u, 59u, 17u, 0, 0},
    {{retain_handler, 0}, 0, 0, 0, 35u, 59u, 17u, 0, 0},
    {{retain_handler, 0}, 0, 1, 1, 35u, 59u, 17u, 0, 1},
    {{retain_handler, 0}, 0, 2, 2, 35u, 59u, 17u, 1, 1},
    {{retain_handler, 0}, 0, -1, -1, 35u, 59u, 17u, 2, 4},
    {{retain_handler, 0}, 0, (-2147483647 - 1), (-2147483647 - 1), 35u, 59u, 17u, 6, 1},
    {{retain_handler, 0}, 0, 2147483647, 2147483647, 35u, 59u, 0u, 7, 4},
    {{retain_handler, 0}, 0, 1, 1, 35u, 59u, 0u, 11, 1},
    {{retain_handler, 0}, 1, 0, 0, 35u, 59u, 17u, 12, 0},
    {{retain_handler, 0}, 127, 1, 1, 35u, 59u, 17u, 12, 1},
    {{retain_handler, 0}, 127, 2, 2, 35u, 59u, 0u, 13, 1},
    {{retain_handler, 0}, 128, 1, 1, 35u, 59u, 17u, 14, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RetainChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RetainChange retain_changes[] = {
    {retain_handler, 12, 0x02},
    {retain_handler, 12, 0x03},
    {retain_handler, 12, 0x00},
    {retain_handler, 13, 0x00},
    {retain_handler, 14, 0x00},
    {retain_handler, 15, 0x00},
    {retain_handler, 12, 0x01},
    {retain_handler, 12, 0x00},
    {retain_handler, 13, 0x00},
    {retain_handler, 14, 0x00},
    {retain_handler, 15, 0x80},
    {retain_handler, 12, 0x02},
    {retain_handler, 1536, 0x02},
    {retain_handler, 1536, 0x03},
};

// End of reference cases wztnphtjsg.
// Reference cases, generated: set znpmznwwvq, 3 cases. Do not edit by hand.
enum StopAllBuffer : int8_t { stop_all_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopAllRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopAllCase {
    uint32_t game_device{};
    StopAllRef match_ref{};
    uint8_t failed{};
    /// Index into stop_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopAllCase stop_all_cases[] = {
    {329u, {stop_all_game, 0}, 0u, 0, 1},
    {329u, {stop_all_game, 0}, 1u, 1, 0},
    {329u, {stop_all_game, 0}, 128u, 1, 0},
};

enum StopAllCalled : uint8_t { stop_all_calls_stop };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopAllCall {
    StopAllCalled called{};
    uint8_t argument_count{};
    StopAllRef arguments[1]{};
    StopAllRef result{};
};

inline constexpr StopAllCall stop_all_calls[] = {
    {stop_all_calls_stop, 1, {{-1, 329}}, {-1, 0}},
};

// End of reference cases znpmznwwvq.
// Reference cases, generated: set pqwjrxvxrv, 7 cases. Do not edit by hand.
enum UnitAlertBuffer : int8_t {
    unit_alert_unit,
    unit_alert_definition,
    unit_alert_side,
    unit_alert_clock
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitAlertRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitAlertCase {
    UnitAlertRef actor{};
    UnitAlertRef unit_definition{};
    UnitAlertRef definition_side{};
    /// Bit pattern.
    uint32_t side_delay{};
    uint8_t side_initial{};
    uint32_t clock_ticks{};
    uint32_t clock_high{};
    uint32_t frequency_slot{};
    uint32_t counter_slot{};
    int32_t deadline{};
    bool deadline_written{};
    int32_t deadline_after{};
    /// Index into unit_alert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnitAlertCase unit_alert_cases[] = {
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x3f000000u,
     72u,
     12509u,
     0u,
     196864u,
     197120u,
     1251,
     false,
     0,
     0,
     2},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x3e008312u,
     72u,
     12509u,
     0u,
     196864u,
     197120u,
     1250,
     true,
     1375,
     2,
     3},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x00000000u,
     0u,
     12509u,
     0u,
     196864u,
     197120u,
     1249,
     false,
     0,
     5,
     2},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x3f800000u,
     90u,
     4294967286u,
     4u,
     196864u,
     197120u,
     0,
     true,
     -2147482649,
     7,
     3},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0xbe008312u,
     76u,
     12509u,
     0u,
     196864u,
     197120u,
     0,
     true,
     1124,
     10,
     3},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x3e4ccccdu,
     77u,
     0u,
     5u,
     196864u,
     197120u,
     (-2147483647 - 1),
     true,
     -2147483447,
     13,
     3},
    {{unit_alert_unit, 0},
     {unit_alert_definition, 0},
     {unit_alert_side, 0},
     0x3fa00000u,
     78u,
     9u,
     0u,
     196864u,
     197120u,
     0,
     true,
     1250,
     16,
     3},
};

enum UnitAlertCalled : uint8_t {
    unit_alert_calls_frequency,
    unit_alert_calls_counter,
    unit_alert_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitAlertCall {
    UnitAlertCalled called{};
    uint8_t argument_count{};
    UnitAlertRef arguments[4]{};
    UnitAlertRef result{};
};

inline constexpr UnitAlertCall unit_alert_calls[] = {
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_play, 4, {{unit_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_play, 4, {{unit_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_play, 4, {{unit_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_play, 4, {{unit_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {unit_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {unit_alert_calls_play, 4, {{unit_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases pqwjrxvxrv.
// Reference cases, generated: set hhnvmnvyxt, 13 cases. Do not edit by hand.
enum WeightedBuffer : int8_t {
    weighted_classes,
    weighted_names,
    weighted_pools,
    weighted_weights,
    weighted_choices,
    weighted_thread
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeightedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WeightedCase {
    int32_t group{};
    WeightedRef event{};
    int32_t priority{};
    int32_t volume{};
    int32_t classes_count{};
    WeightedRef classes_pools{};
    int32_t pools_count{};
    WeightedRef pools_first_name{};
    /// Bit pattern.
    uint32_t weights_first{};
    /// Bit pattern.
    uint32_t weights_second{};
    WeightedRef choices_lazy{};
    uint32_t choices_index{};
    uint32_t thread_seed{};
    WeightedRef bank{};
    /// Index into weighted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into weighted_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WeightedCase weighted_cases[] = {
    {-1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     0,
     0,
     0,
     0},
    {1,
     {-1, 0},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     0,
     3,
     0,
     2},
    {1,
     {weighted_names, 10},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     3,
     3,
     2,
     2},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     0,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     6,
     0,
     4,
     0},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     6,
     3,
     4,
     2},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     10000u,
     {weighted_classes, 0},
     9,
     8,
     6,
     4},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {-1, 0},
     25u,
     10000u,
     {weighted_classes, 0},
     17,
     4,
     10,
     2},
    {1,
     {weighted_names, 0},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     10000u,
     {weighted_classes, 0},
     21,
     4,
     12,
     2},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3e800000u,
     0x3fe00000u,
     {weighted_names, 15},
     25u,
     5500u,
     {weighted_classes, 0},
     25,
     8,
     14,
     4},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     1,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     10000u,
     {weighted_classes, 0},
     33,
     4,
     18,
     2},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     0u,
     {weighted_classes, 0},
     37,
     3,
     20,
     2},
    {0,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 0},
     0x3f800000u,
     0x3f800000u,
     {-1, 0},
     25u,
     1u,
     {weighted_classes, 0},
     40,
     3,
     22,
     2},
    {1,
     {weighted_names, 5},
     6,
     113,
     2,
     {weighted_pools, 0},
     2,
     {weighted_names, 5},
     0x3f800000u,
     0x3f800000u,
     {weighted_names, 15},
     25u,
     1u,
     {weighted_classes, 0},
     43,
     3,
     24,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WeightedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WeightedChange weighted_changes[] = {
    {weighted_thread, 20, 0xc0},  {weighted_thread, 21, 0xe2},  {weighted_thread, 22, 0x29},
    {weighted_thread, 20, 0xc0},  {weighted_thread, 21, 0xe2},  {weighted_thread, 22, 0x29},
    {weighted_thread, 20, 0xc0},  {weighted_thread, 21, 0xe2},  {weighted_thread, 22, 0x29},
    {weighted_choices, 16, 0x00}, {weighted_choices, 17, 0x00}, {weighted_choices, 19, 0x00},
    {weighted_choices, 20, 0x51}, {weighted_thread, 20, 0x93},  {weighted_thread, 21, 0x69},
    {weighted_thread, 22, 0xb6},  {weighted_thread, 23, 0x7f},  {weighted_thread, 20, 0x93},
    {weighted_thread, 21, 0x69},  {weighted_thread, 22, 0xb6},  {weighted_thread, 23, 0x7f},
    {weighted_thread, 20, 0x93},  {weighted_thread, 21, 0x69},  {weighted_thread, 22, 0xb6},
    {weighted_thread, 23, 0x7f},  {weighted_choices, 16, 0x00}, {weighted_choices, 17, 0x00},
    {weighted_choices, 19, 0x00}, {weighted_choices, 20, 0x00}, {weighted_thread, 20, 0x4f},
    {weighted_thread, 21, 0x4e},  {weighted_thread, 22, 0x4f},  {weighted_thread, 23, 0x46},
    {weighted_thread, 20, 0x93},  {weighted_thread, 21, 0x69},  {weighted_thread, 22, 0xb6},
    {weighted_thread, 23, 0x7f},  {weighted_thread, 20, 0xc3},  {weighted_thread, 21, 0x9e},
    {weighted_thread, 22, 0x26},  {weighted_thread, 20, 0xc0},  {weighted_thread, 21, 0xe2},
    {weighted_thread, 22, 0x29},  {weighted_thread, 20, 0xc0},  {weighted_thread, 21, 0xe2},
    {weighted_thread, 22, 0x29},
};

enum WeightedCalled : uint8_t {
    weighted_calls_runtime,
    weighted_calls_resolve,
    weighted_calls_release,
    weighted_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeightedCall {
    WeightedCalled called{};
    uint8_t argument_count{};
    WeightedRef arguments[4]{};
    WeightedRef result{};
};

inline constexpr WeightedCall weighted_calls[] = {
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 11}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 11}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 71}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_resolve, 2, {{-1, 0}, {weighted_names, 15}}, {-1, 81}},
    {weighted_calls_release, 1, {{weighted_names, 15}}, {-1, 0}},
    {weighted_calls_play, 4, {{-1, 81}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 25}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 11}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_resolve, 2, {{-1, 0}, {weighted_names, 15}}, {-1, 0}},
    {weighted_calls_release, 1, {{weighted_names, 15}}, {-1, 0}},
    {weighted_calls_play, 4, {{-1, 0}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 71}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 71}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 71}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
    {weighted_calls_runtime, 0, {}, {weighted_thread, 0}},
    {weighted_calls_play, 4, {{-1, 11}, {-1, 6}, {-1, 0}, {-1, 113}}, {-1, 1}},
};

// End of reference cases hhnvmnvyxt.
// Reference cases, generated: set hvzwxxrsrm, 5 cases. Do not edit by hand.
enum WriteSoundBuffer : int8_t {
    write_sound_handler,
    write_sound_text,
    write_sound_stream,
    write_sound_sink,
    write_sound_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteSoundRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteSoundCase {
    WriteSoundRef self{};
    WriteSoundRef output{};
    int32_t slot{};
    int32_t handler_first{};
    int32_t handler_last{};
    WriteSoundRef handler_start{};
    WriteSoundRef handler_end{};
    WriteSoundRef stream_table{};
    WriteSoundRef stream_sink{};
    WriteSoundRef sink_table{};
    /// Index into write_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteSoundCase write_sound_cases[] = {
    {{write_sound_handler, 0},
     {write_sound_stream, 0},
     -1,
     1,
     1,
     {write_sound_text, 0},
     {write_sound_text, 5},
     {write_sound_table, 0},
     {write_sound_sink, 0},
     {write_sound_table, 0},
     0,
     6},
    {{write_sound_handler, 0},
     {write_sound_stream, 0},
     0,
     0,
     0,
     {write_sound_text, 0},
     {write_sound_text, 5},
     {write_sound_table, 0},
     {write_sound_sink, 0},
     {write_sound_table, 0},
     6,
     6},
    {{write_sound_handler, 0},
     {write_sound_stream, 0},
     0,
     1,
     1,
     {write_sound_text, 0},
     {write_sound_text, 5},
     {write_sound_table, 0},
     {write_sound_sink, 0},
     {write_sound_table, 0},
     12,
     8},
    {{write_sound_handler, 0},
     {write_sound_stream, 0},
     127,
     2,
     2,
     {write_sound_text, 0},
     {write_sound_text, 5},
     {write_sound_table, 0},
     {write_sound_sink, 0},
     {write_sound_table, 0},
     20,
     8},
    {{write_sound_handler, 0},
     {write_sound_stream, 0},
     128,
     1,
     1,
     {write_sound_text, 0},
     {write_sound_text, 5},
     {write_sound_table, 0},
     {write_sound_sink, 0},
     {write_sound_table, 0},
     28,
     6},
};

enum WriteSoundCalled : uint8_t {
    write_sound_calls_integer,
    write_sound_calls_space,
    write_sound_calls_size,
    write_sound_calls_text,
    write_sound_calls_newline,
    write_sound_calls_sync
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteSoundCall {
    WriteSoundCalled called{};
    uint8_t argument_count{};
    WriteSoundRef arguments[2]{};
    WriteSoundRef result{};
};

inline constexpr WriteSoundCall write_sound_calls[] = {
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 1}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 0}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_newline, 2, {{write_sound_stream, 0}, {-1, 10}}, {write_sound_stream, 0}},
    {write_sound_calls_sync, 1, {{write_sound_sink, 0}}, {-1, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 1}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 0}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_newline, 2, {{write_sound_stream, 0}, {-1, 10}}, {write_sound_stream, 0}},
    {write_sound_calls_sync, 1, {{write_sound_sink, 0}}, {-1, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 1}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_size, 2, {{write_sound_stream, 0}, {-1, 4}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_text,
     2,
     {{write_sound_stream, 0}, {write_sound_text, 0}},
     {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_newline, 2, {{write_sound_stream, 0}, {-1, 10}}, {write_sound_stream, 0}},
    {write_sound_calls_sync, 1, {{write_sound_sink, 0}}, {-1, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 1}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_size, 2, {{write_sound_stream, 0}, {-1, 9}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_text,
     2,
     {{write_sound_stream, 0}, {write_sound_text, 5}},
     {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_newline, 2, {{write_sound_stream, 0}, {-1, 10}}, {write_sound_stream, 0}},
    {write_sound_calls_sync, 1, {{write_sound_sink, 0}}, {-1, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 1}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_integer, 2, {{write_sound_stream, 0}, {-1, 0}}, {write_sound_stream, 0}},
    {write_sound_calls_space, 2, {{write_sound_stream, 0}, {-1, 32}}, {write_sound_stream, 0}},
    {write_sound_calls_newline, 2, {{write_sound_stream, 0}, {-1, 10}}, {write_sound_stream, 0}},
    {write_sound_calls_sync, 1, {{write_sound_sink, 0}}, {-1, 0}},
};

// End of reference cases hvzwxxrsrm.
template <class Case, class Change, size_t N>
auto changes(const Case& c, const Change (&rows)[N]) {
    return std::span<const Change>(rows).subspan(c.first_change, c.change_count);
}

template <class Case, class Call, size_t N>
auto calls(const Case& c, const Call (&rows)[N]) {
    return std::span<const Call>(rows).subspan(c.first_call, c.call_count);
}

// Apply the changed bytes to a copy of the input, leaving every other byte intact.
template <class T, class Changes>
void apply_changes(T& expected, Changes rows, int buffer) {
    auto bytes = std::as_writable_bytes(std::span<T>(&expected, 1));
    for (const auto& change : rows) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = std::byte{change.value};
        }
    }
}

struct Device {
    std::vector<uint32_t> freed;
    std::vector<uint32_t> stopped;
    std::vector<std::pair<uint32_t, int32_t>> unloaded;
    std::vector<std::array<int64_t, 6>> plays;
    std::vector<std::string> keys;
    std::vector<std::array<int64_t, 4>> sounds;
    std::vector<std::string> registered;
    std::vector<std::pair<uint32_t, std::string>> loaded;
    KingdomsGame* shrink{};
    KingdomsUnitDef definition{};
    KingdomsSide side{};
    int lookups{};
    uint32_t index{81};
    defs::SoundChoice* deferred{};

    SoundHooks services() {
        SoundHooks h{};
        h.context = this;
        h.free_sample = [](void* p, uint32_t sample) {
            auto& d = *static_cast<Device*>(p);
            d.freed.push_back(sample);
            if (d.shrink)
                d.shrink->sound_count = 1;
        };
        h.stop = [](void* p, uint32_t device) {
            static_cast<Device*>(p)->stopped.push_back(device);
        };
        h.definition = [](void* p, uint32_t def) -> const KingdomsUnitDef& {
            OA_CHECK(def == 11);
            auto& d = *static_cast<Device*>(p);
            ++d.lookups;
            return d.definition;
        };
        h.side = [](void* p, uint32_t side) -> const KingdomsSide& {
            OA_CHECK(side == 15);
            auto& d = *static_cast<Device*>(p);
            ++d.lookups;
            return d.side;
        };
        h.named = [](void* p, const char* key, int32_t priority, uint8_t repeat, int32_t volume) {
            auto& d = *static_cast<Device*>(p);
            d.keys.emplace_back(key);
            d.sounds.push_back({0, priority, repeat, volume});
        };
        h.register_file = [](void* p, const char* file) {
            auto& d = *static_cast<Device*>(p);
            d.registered.emplace_back(file);
            return d.index;
        };
        h.world = [](
                      void* p, uint32_t index, int32_t priority, uint8_t repeat, int32_t volume
                  ) -> int32_t {
            auto& d = *static_cast<Device*>(p);
            if (!d.registered.empty()) {
                OA_CHECK(d.deferred->deferred_name == nullptr);
                OA_CHECK(d.deferred->sound_id == index);
            }
            d.sounds.push_back({index, priority, repeat, volume});
            return 1;
        };
        h.load = [](void* p, uint32_t loader, const char* file) -> int32_t {
            static_cast<Device*>(p)->loaded.emplace_back(loader, file);
            return 314;
        };
        h.unload = [](void* p, uint32_t loader, int32_t sample) {
            static_cast<Device*>(p)->unloaded.emplace_back(loader, sample);
        };
        h.play = [](void* p,
                    uint32_t loader,
                    int32_t sample,
                    int32_t level,
                    int32_t priority,
                    int32_t pan,
                    uint8_t repeat) -> int32_t {
            static_cast<Device*>(p)->plays.push_back(
                {loader, sample, level, priority, pan, repeat}
            );
            return 1;
        };
        return h;
    }
};

void test_handles() {
    for (const auto& c : free_handles_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->sound_count = c.game_count;
        for (size_t i = 0; i < 4; ++i)
            game->sound_handle[i] = c.game_slots[i];
        auto expected = std::make_unique<KingdomsGame>(*game);
        apply_changes(*expected, changes(c, free_handles_changes), free_handles_game);
        Device d;
        if (std::string_view(c.name) == "shrink during release")
            d.shrink = game.get();
        audio_free_sound_handles(*game, d.services());
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
        std::vector<uint32_t> wanted;
        for (const auto& call : calls(c, free_handles_calls))
            wanted.push_back(static_cast<uint32_t>(call.arguments[0].offset));
        OA_CHECK(d.freed == wanted);
    }
    for (const auto& c : stop_all_cases) {
        Device d;
        auto game = std::make_unique<KingdomsGame>();
        game->mission_object = c.game_device;
        audio_stop_all_samples(*game, {c.failed}, d.services());
        std::vector<uint32_t> wanted;
        for (const auto& call : calls(c, stop_all_calls))
            wanted.push_back(static_cast<uint32_t>(call.arguments[0].offset));
        OA_CHECK(d.stopped == wanted);
    }
}

template <class Case>
double seconds(const Case& c) {
    const uint64_t ticks = (uint64_t{c.clock_high} << 32) | c.clock_ticks;
    return static_cast<double>(ticks) / 10000.0;
}

template <class Case, class Calls>
void check_alert(const Device& d, const Case& c, int32_t deadline, Calls trace, const char* key) {
    OA_CHECK(deadline == (c.deadline_written ? c.deadline_after : c.deadline));
    OA_CHECK(trace.size() >= 2);
    OA_CHECK(trace[0].result.offset == 1 && trace[1].result.offset == 1);
    OA_CHECK(d.keys.size() == trace.size() - 2);
    OA_CHECK(d.sounds.size() == trace.size() - 2);
    if (trace.size() == 3 && !d.sounds.empty()) {
        OA_CHECK(d.keys.front() == key);
        for (size_t i = 1; i < 4; ++i)
            OA_CHECK(d.sounds.front()[i] == trace[2].arguments[i].offset);
    }
}

void test_alerts() {
    for (const auto& c : alarm_cases) {
        Device d;
        int32_t deadline = c.deadline;
        audio_alarm_monitor(seconds(c), deadline, d.services());
        check_alert(d, c, deadline, calls(c, alarm_calls), "AlarmMon");
    }
    for (const auto& c : unit_alert_cases) {
        Device d;
        KingdomsUnit unit{};
        unit.def = 11;
        d.definition.side = 15;
        d.side.underattack_delay = std::bit_cast<float>(c.side_delay);
        d.side.underattack_sound[0] = static_cast<char>(c.side_initial);
        int32_t deadline = c.deadline;
        audio_play_unit_sound(unit, seconds(c), deadline, d.services());
        OA_CHECK(d.lookups == (c.side_initial == 0 || c.deadline_written ? 2 : 0));
        check_alert(d, c, deadline, calls(c, unit_alert_calls), d.side.underattack_sound);
    }
}

void test_categories() {
    char names[] = "Wind\0RAIN\0rAiN\0x\0wind";
    for (const auto& c : category_cases) {
        defs::SoundClass classes[2]{};
        classes[0].name = names + c.table_first.offset;
        classes[1].name = names + c.table_second.offset;
        int32_t selected = c.stored;
        audio_store_sound_category(
            {classes, c.count},
            c.key.buffer == category_names ? names + c.key.offset : nullptr,
            selected
        );
        OA_CHECK(selected == c.stored_after);
    }
}

void test_weighted() {
    char names[] = "Wind\0Rain\0rain\0Horn";
    for (const auto& c : weighted_cases) {
        Device d;
        if (c.thread_seed == 5500)
            d.index = 0;
        defs::SoundChoice choices[] = {
            {std::bit_cast<float>(c.weights_first), 11, nullptr},
            {std::bit_cast<float>(c.weights_first), 71, nullptr},
            {std::bit_cast<float>(c.weights_second), c.choices_index, nullptr}
        };
        d.deferred = &choices[2];
        if (c.choices_lazy.buffer == weighted_names) {
            choices[2].deferred_name = static_cast<char*>(std::malloc(5));
            std::memcpy(choices[2].deferred_name, names + c.choices_lazy.offset, 5);
        }
        defs::SoundPool pools[] = {
            {names + c.pools_first_name.offset, 1, 1.0f, choices},
            {names + 5, c.pools_count, static_cast<float>(c.pools_count), choices + 1}
        };
        defs::SoundClass classes[] = {
            {nullptr, c.classes_count, pools}, {nullptr, c.classes_count, pools}
        };
        defs::SoundClassTable table{classes, 2};
        uint32_t seed = c.thread_seed;
        float weights[3]{-1.0f, -1.0f, -1.0f};
        audio_play_weighted_category_sound(
            table,
            c.group,
            c.event.buffer == weighted_names ? names + c.event.offset : nullptr,
            c.priority,
            c.volume,
            seed,
            std::span<float>(weights, 2),
            d.services()
        );
        if (c.call_count > 0) {
            OA_CHECK(weights[0] == std::bit_cast<float>(c.weights_first));
            if (c.event.offset == 5 && c.pools_first_name.offset == 0 && c.pools_count == 2)
                OA_CHECK(weights[1] == std::bit_cast<float>(c.weights_second));
            else
                OA_CHECK(weights[1] == -1.0f);
        }
        OA_CHECK(weights[2] == -1.0f);
        std::array<uint32_t, 6> thread{};
        thread.back() = c.thread_seed;
        apply_changes(thread, changes(c, weighted_changes), weighted_thread);
        OA_CHECK(seed == thread.back());
        std::array<uint32_t, 6> slots{0, 11, 0, 71, 0, c.choices_index};
        apply_changes(slots, changes(c, weighted_changes), weighted_choices);
        for (size_t i = 0; i < 3; ++i)
            OA_CHECK(choices[i].sound_id == slots[i * 2 + 1]);
        bool released = false;
        std::vector<std::array<int64_t, 4>> expected;
        std::vector<std::string> registered;
        for (const auto& call : calls(c, weighted_calls)) {
            const auto& a = call.arguments;
            switch (call.called) {
            case weighted_calls_runtime:
                OA_CHECK(seed != c.thread_seed);
                break;
            case weighted_calls_resolve:
                OA_CHECK(a[0].offset == 0 && call.result.offset == d.index);
                registered.emplace_back(names + a[1].offset);
                break;
            case weighted_calls_release:
                OA_CHECK(a[0].offset == c.choices_lazy.offset);
                released = true;
                break;
            case weighted_calls_play:
                expected.push_back({a[0].offset, a[1].offset, a[2].offset, a[3].offset});
                break;
            }
        }
        OA_CHECK(d.sounds == expected);
        OA_CHECK(d.registered == registered);
        OA_CHECK((choices[2].deferred_name == nullptr) == (released || c.choices_lazy.buffer < 0));
        if (choices[2].deferred_name)
            OA_CHECK(std::strcmp(choices[2].deferred_name, "Horn") == 0);
        std::free(choices[2].deferred_name);
    }
}

struct Scene {
    Device device{};
    SoundHooks hooks{device.services()};
    KingdomsSoundHandler record{};
    SoundHandler handler{record, hooks};

    Scene() { handler.construct(48); }

    std::string& key(int32_t index) { return handler.names[record.channels[index].name]; }

    void set_counts(const auto& c) {
        record.channels[0].use_count = c.handler_first;
        record.channels[0].loaded = static_cast<int32_t>(c.handler_sample);
        record.channels[127].use_count = c.handler_last;
        record.channels[127].loaded = static_cast<int32_t>(c.handler_final_sample);
        record.loader = c.handler_loader;
    }
};

void test_create() {
    for (const auto& c : create_cases) {
        Scene s;
        s.record.channels[0].use_count = 2;
        s.record.channels[127].loaded = 1;
        s.record.loader = 19;
        for (auto& name : s.handler.names)
            name = "w";
        auto expected = s.record;
        apply_changes(expected, changes(c, create_changes), create_handler);
        std::array<char, 129> empty{};
        empty.fill('w');
        apply_changes(empty, changes(c, create_changes), create_memory);
        auto& result = s.handler.construct(48);
        OA_CHECK(c.result.buffer == c.self.buffer && &result == &s.record);
        OA_CHECK(result.calls == 48 && result.prefix == 1);
        OA_CHECK(s.handler.names.size() == 130);
        OA_CHECK(std::memcmp(&expected, &result, sizeof(result)) == 0);
        size_t index = 0;
        for (const auto& call : calls(c, create_calls)) {
            OA_CHECK(call.arguments[0].offset == 1);
            const auto slot = index == 0 ? result.prefix : result.channels[index - 1].name;
            OA_CHECK(slot == index + 1);
            OA_CHECK(
                s.handler.names[slot].c_str()[0] == empty[static_cast<size_t>(call.result.offset)]
            );
            ++index;
        }
    }
}

void test_destroy() {
    for (const auto& c : destroy_cases) {
        Scene s;
        s.record.loader = c.handler_loader;
        s.record.channels[0].use_count = 2;
        s.record.channels[0].loaded = 33;
        s.record.channels[127].use_count = 1;
        s.record.channels[127].loaded = 77;
        s.handler.names[s.record.prefix] = "Sounds";
        s.key(0) = "first";
        s.key(127) = "last";
        auto expected = s.record;
        expected.calls = 29;
        apply_changes(expected, changes(c, destroy_changes), destroy_handler);
        s.handler.destroy(29);
        OA_CHECK(std::memcmp(&s.record, &expected, sizeof(expected)) == 0);
        std::vector<std::pair<uint32_t, int32_t>> unloaded;
        size_t index = 0;
        for (const auto& call : calls(c, destroy_calls)) {
            if (call.called == destroy_calls_unload) {
                const auto loader = static_cast<uint32_t>(call.arguments[0].offset);
                const auto sample = static_cast<int32_t>(call.arguments[1].offset);
                unloaded.emplace_back(loader, sample);
            } else {
                const auto slot = static_cast<size_t>(call.arguments[0].offset);
                OA_CHECK(slot == (index == 128 ? 0 : index + 1));
                OA_CHECK(s.handler.names[slot + 1].empty());
                ++index;
            }
        }
        OA_CHECK(s.device.unloaded == unloaded);
    }
}

void test_claim() {
    for (const auto& c : claim_cases) {
        Scene s;
        s.record.loader = c.handler_loader;
        s.handler.names[s.record.prefix] = "Sounds\\";
        for (int32_t i = 0; i < 128; ++i) {
            if (i < c.key_info_occupied || (c.key_info_occupied == -1 && i == 127)) {
                s.record.channels[i].use_count = 1;
                s.key(i) = "Horn";
            }
            s.record.channels[i].loaded = 99;
        }
        auto expected = s.record;
        const auto previous_names = s.handler.names;
        const auto delta = changes(c, claim_changes);
        apply_changes(expected, delta, claim_handler);
        std::array<char, 32> joined{};
        std::array<char, 16> saved{};
        apply_changes(joined, delta, claim_joined);
        apply_changes(saved, delta, claim_saved);
        const auto result = s.handler.find_or_claim_channel(c.key_first ? c.name : "");
        OA_CHECK(result == c.result);
        std::vector<std::pair<uint32_t, std::string>> loaded;
        const char* replacement = nullptr;
        for (const auto& call : calls(c, claim_calls)) {
            if (call.called == claim_calls_load) {
                const auto loader = static_cast<uint32_t>(call.arguments[0].offset);
                loaded.emplace_back(loader, joined.data());
            } else if (call.called == claim_calls_allocate) {
                replacement = call.result.buffer == claim_joined ? joined.data() : saved.data();
                OA_CHECK(
                    std::strlen(replacement) + 1 == static_cast<size_t>(call.arguments[0].offset)
                );
            }
        }
        OA_CHECK(s.device.loaded == loaded);
        for (int32_t i = 0; i < 128; ++i) {
            // The engine keeps the string slot when it replaces the text.
            if (i == c.result && replacement) {
                expected.channels[i].name = static_cast<uint32_t>(i + 2);
                OA_CHECK(s.key(i) == replacement);
            } else {
                OA_CHECK(s.key(i) == previous_names[static_cast<size_t>(i + 2)]);
            }
        }
        OA_CHECK(std::memcmp(&expected, &s.record, sizeof(expected)) == 0);
    }
}

void test_references() {
    for (const auto& c : retain_cases) {
        Scene s;
        s.set_counts(c);
        auto expected = s.record;
        apply_changes(expected, changes(c, retain_changes), retain_handler);
        s.handler.retain(c.slot);
        OA_CHECK(std::memcmp(&s.record, &expected, sizeof(expected)) == 0);
    }
    for (const auto& c : release_cases) {
        Scene s;
        s.set_counts(c);
        s.key(0) = "hi";
        s.key(127) = "on";
        auto expected = s.record;
        const auto delta = changes(c, release_changes);
        apply_changes(expected, delta, release_handler);
        char text[] = "!\0hi\0on";
        apply_changes(text, delta, release_memory);
        s.handler.release_channel(c.slot);
        std::vector<std::pair<uint32_t, int32_t>> unloaded;
        const char* first = text + c.handler_first_name.offset;
        const char* last = text + c.handler_last_name.offset;
        for (const auto& call : calls(c, release_calls)) {
            if (call.called == release_calls_unload) {
                const auto loader = static_cast<uint32_t>(call.arguments[0].offset);
                const auto sample = static_cast<int32_t>(call.arguments[1].offset);
                unloaded.emplace_back(loader, sample);
            } else if (call.called == release_calls_allocate) {
                expected.channels[c.slot].name = static_cast<uint32_t>(c.slot + 2);
                (c.slot == 0 ? first : last) = text + call.result.offset;
            }
        }
        OA_CHECK(s.device.unloaded == unloaded);
        OA_CHECK(s.key(0) == first && s.key(127) == last);
        OA_CHECK(std::memcmp(&s.record, &expected, sizeof(expected)) == 0);
    }
    for (const auto& c : channel_play_cases) {
        Scene s;
        s.set_counts(c);
        const KingdomsSoundHandler before_play = s.record;
        s.handler.play(c.slot);
        std::vector<std::array<int64_t, 6>> expected;
        for (const auto& call : calls(c, channel_play_calls)) {
            const auto& a = call.arguments;
            expected.push_back(
                {a[0].offset, a[1].offset, a[2].offset, a[3].offset, a[4].offset, a[5].offset}
            );
        }
        OA_CHECK(s.device.plays == expected);
        OA_CHECK(std::memcmp(&s.record, &before_play, sizeof(before_play)) == 0);
    }
}

struct Output : std::stringbuf {
    int flushes{};

    int sync() override {
        ++flushes;
        return 0;
    }
};

void test_streams() {
    for (const auto& c : write_sound_cases) {
        Scene s;
        const char text[] = "Horn\0two bells";
        s.record.channels[0].use_count = c.handler_first;
        s.record.channels[127].use_count = c.handler_last;
        s.key(0) = text + c.handler_start.offset;
        s.key(127) = text + c.handler_end.offset;
        Output buffer;
        std::ostream output(&buffer);
        s.handler.write(output, c.slot);
        std::string expected;
        int flushes = 0;
        for (const auto& call : calls(c, write_sound_calls)) {
            const auto arg = call.arguments[1].offset;
            switch (call.called) {
            case write_sound_calls_integer:
            case write_sound_calls_size:
                expected += std::to_string(arg);
                break;
            case write_sound_calls_space:
            case write_sound_calls_newline:
                expected += static_cast<char>(arg);
                break;
            case write_sound_calls_text:
                expected += text + arg;
                break;
            case write_sound_calls_sync:
                ++flushes;
                break;
            }
        }
        OA_CHECK(buffer.str() == expected);
        OA_CHECK(buffer.flushes == flushes);
    }
    for (const auto& c : read_sound_cases) {
        Scene s;
        const auto trace = calls(c, read_sound_calls);
        const auto length = static_cast<size_t>(trace[3].arguments[2].offset);
        std::string key = c.name;
        if (length == 255)
            key.assign(255, 'z');
        else if (length == 5)
            key = std::string("\0Bell", 5);
        else if (length == 0)
            key.clear();
        const auto delimiter = static_cast<char>(trace[2].arguments[2].offset);
        std::istringstream input("9 " + std::to_string(length) + "skip" + delimiter + key + " end");
        OA_CHECK(s.handler.load_from_stream(input) == c.result);
        OA_CHECK(input.peek() == ' ');
        OA_CHECK(s.record.channels[0].use_count == (trace.size() == 5 ? 1 : 0));
        OA_CHECK(s.key(0) == key.c_str());
    }
    Scene invalid;
    std::istringstream negative("1 -1 unread");
    OA_CHECK(invalid.handler.load_from_stream(negative) == -1);
    OA_CHECK(negative.fail());
    negative.clear();
    OA_CHECK(negative.peek() == ' ');
    const std::string too_long = "1 256 " + std::string(256, 'z');
    for (const auto* malformed : {"1 -1 ", too_long.c_str(), "1 4 ab", "?"}) {
        Scene s;
        std::istringstream input(malformed);
        OA_CHECK(s.handler.load_from_stream(input) == -1);
        OA_CHECK(input.fail());
        OA_CHECK(s.record.channels[0].use_count == 0);
    }
}

#ifndef _WIN32
// Isolate fatal storage errors so a signal other than the expected abort fails the check.
void check_storage_error(auto operation) {
    const auto child = fork();
    if (child == 0) {
        std::signal(SIGABRT, [](int code) { _exit(code); });
        operation();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
    }
}

void test_storage_limits() {
    Device d;
    auto game = std::make_unique<KingdomsGame>();
    game->sound_count = 1025;
    check_storage_error([&] { audio_free_sound_handles(*game, d.services()); });
    defs::SoundClass groups[2]{};
    defs::SoundClassTable table{groups, 1};
    uint32_t seed = 1;
    check_storage_error([&] {
        audio_play_weighted_category_sound(table, 1, nullptr, 4, 127, seed, {}, d.services());
    });
    defs::SoundPool pool{};
    pool.count = 1;
    groups[0].pools = &pool;
    groups[0].pool_count = 1;
    check_storage_error([&] {
        audio_play_weighted_category_sound(table, 0, nullptr, 4, 127, seed, {}, d.services());
    });
}
#endif

} // namespace

int main() {
#ifndef _WIN32
    test_storage_limits();
#endif
    test_handles();
    test_alerts();
    test_categories();
    test_weighted();
    test_create();
    test_destroy();
    test_claim();
    test_references();
    test_streams();
    return oa::test::check_exit_status();
}

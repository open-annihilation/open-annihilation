// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint tests, order targets, command rectangles, reclaim points and squad slots.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <string>
#include <type_traits>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;

// Reference cases, generated: set vtwhnmmjyg, 2 cases. Do not edit by hand.
enum KeepSeekBuffer : int8_t { keep_seek_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeepSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KeepSeekCase {
    const char* name{};
    KeepSeekRef self{};
    uint16_t goal_flags{};
    int32_t result{};
};

inline constexpr KeepSeekCase keep_seek_cases[] = {
    {"free", {keep_seek_goal, 0}, 0u, 1},
    {"turning", {keep_seek_goal, 0}, 2u, 1},
};
// End of reference cases vtwhnmmjyg.

// Reference cases, generated: set mkpxmhrhnj, 2 cases. Do not edit by hand.
enum BaseGoalBuffer : int8_t { base_goal_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BaseGoalRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BaseGoalCase {
    BaseGoalRef goal_ref{};
    uint32_t order{};
    BaseGoalRef result{};
    /// Index into base_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BaseGoalCase base_goal_cases[] = {
    {{base_goal_goal, 0}, 0u, {base_goal_goal, 0}, 0, 4},
    {{base_goal_goal, 0}, 305419896u, {base_goal_goal, 0}, 4, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BaseGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BaseGoalChange base_goal_changes[] = {
    {base_goal_goal, 4, 0x00},
    {base_goal_goal, 5, 0x00},
    {base_goal_goal, 6, 0x00},
    {base_goal_goal, 7, 0x00},
    {base_goal_goal, 4, 0x78},
    {base_goal_goal, 5, 0x56},
    {base_goal_goal, 6, 0x34},
    {base_goal_goal, 7, 0x12},
};
// End of reference cases mkpxmhrhnj.

// Reference cases, generated: set sjnpzpkrvw, 2 cases. Do not edit by hand.
enum BindSeekBuffer : int8_t { bind_seek_goal, bind_seek_sink };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindSeekCase {
    BindSeekRef goal_ref{};
    uint32_t unit{};
    BindSeekRef sink_ref{};
    BindSeekRef result{};
    /// Index into bind_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BindSeekCase bind_seek_cases[] = {
    {{bind_seek_goal, 0}, 124076833u, {bind_seek_sink, 0}, {bind_seek_goal, 0}, 0, 36, 0, 8},
    {{bind_seek_goal, 0}, 124076833u, {bind_seek_sink, 0}, {bind_seek_goal, 0}, 36, 34, 8, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindSeekChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindSeekChange bind_seek_changes[] = {
    {bind_seek_goal, 4, 0x00},  {bind_seek_goal, 5, 0x00},  {bind_seek_goal, 6, 0x00},
    {bind_seek_goal, 7, 0x00},  {bind_seek_goal, 8, 0x01},  {bind_seek_goal, 9, 0xac},
    {bind_seek_goal, 10, 0x7b}, {bind_seek_goal, 11, 0x00}, {bind_seek_goal, 12, 0x00},
    {bind_seek_goal, 13, 0x00}, {bind_seek_goal, 14, 0xff}, {bind_seek_goal, 15, 0xff},
    {bind_seek_goal, 16, 0xff}, {bind_seek_goal, 17, 0xff}, {bind_seek_goal, 18, 0x00},
    {bind_seek_goal, 19, 0x00}, {bind_seek_goal, 20, 0x00}, {bind_seek_goal, 21, 0x80},
    {bind_seek_goal, 22, 0x78}, {bind_seek_goal, 23, 0x03}, {bind_seek_goal, 24, 0x00},
    {bind_seek_goal, 25, 0x00}, {bind_seek_goal, 26, 0x1e}, {bind_seek_goal, 27, 0x00},
    {bind_seek_goal, 28, 0x00}, {bind_seek_goal, 29, 0x00}, {bind_seek_goal, 30, 0xd1},
    {bind_seek_goal, 31, 0x2f}, {bind_seek_goal, 32, 0x01}, {bind_seek_goal, 33, 0x00},
    {bind_seek_goal, 36, 0xde}, {bind_seek_goal, 37, 0xbc}, {bind_seek_goal, 40, 0x21},
    {bind_seek_goal, 41, 0x43}, {bind_seek_goal, 42, 0x65}, {bind_seek_goal, 43, 0x07},
    {bind_seek_goal, 4, 0x00},  {bind_seek_goal, 5, 0x00},  {bind_seek_goal, 6, 0x00},
    {bind_seek_goal, 7, 0x00},  {bind_seek_goal, 8, 0x02},  {bind_seek_goal, 9, 0x00},
    {bind_seek_goal, 10, 0x7b}, {bind_seek_goal, 11, 0x00}, {bind_seek_goal, 12, 0x00},
    {bind_seek_goal, 13, 0x00}, {bind_seek_goal, 14, 0xff}, {bind_seek_goal, 15, 0xff},
    {bind_seek_goal, 16, 0xff}, {bind_seek_goal, 17, 0xff}, {bind_seek_goal, 18, 0x00},
    {bind_seek_goal, 19, 0x00}, {bind_seek_goal, 20, 0x00}, {bind_seek_goal, 21, 0x80},
    {bind_seek_goal, 22, 0x78}, {bind_seek_goal, 23, 0x03}, {bind_seek_goal, 24, 0x00},
    {bind_seek_goal, 25, 0x00}, {bind_seek_goal, 26, 0x1e}, {bind_seek_goal, 27, 0x00},
    {bind_seek_goal, 28, 0x00}, {bind_seek_goal, 29, 0x00}, {bind_seek_goal, 30, 0xd1},
    {bind_seek_goal, 31, 0x2f}, {bind_seek_goal, 32, 0x01}, {bind_seek_goal, 33, 0x00},
    {bind_seek_goal, 40, 0x21}, {bind_seek_goal, 41, 0x43}, {bind_seek_goal, 42, 0x65},
    {bind_seek_goal, 43, 0x07},
};

enum BindSeekCalled : uint8_t { bind_seek_calls_get };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindSeekCall {
    BindSeekCalled called{};
    uint8_t argument_count{};
    BindSeekRef arguments[2]{};
    BindSeekRef result{};
};

inline constexpr BindSeekCall bind_seek_calls[] = {
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 1}}, {-1, 4294945793}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 123}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 4294967295}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 2147483648}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 888}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 30}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 77777}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 16}}, {-1, 113886}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 1}}, {-1, 65538}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 123}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 4294967295}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 2147483648}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 888}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 30}},
    {bind_seek_calls_get, 2, {{bind_seek_sink, 0}, {-1, 32}}, {-1, 77777}},
};
// End of reference cases sjnpzpkrvw.

// Reference cases, generated: set zqntgyswwx, 12 cases. Do not edit by hand.
enum CommandAreaBuffer : int8_t { command_area_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CommandAreaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CommandAreaCase {
    CommandAreaRef rect_ref{};
    int32_t x{};
    int32_t y{};
    int32_t rect_origin[2]{};
    int32_t rect_pad[2]{};
    int32_t rect_extent[2]{};
    uint32_t result{};
};

inline constexpr CommandAreaCase command_area_cases[] = {
    {{command_area_rect, 0}, 9, 0, {-300, 700}, {310, -720}, {30, 80}, 256u},
    {{command_area_rect, 0}, 10, -21, {-300, 700}, {310, -720}, {30, 80}, 4294966528u},
    {{command_area_rect, 0}, 10, -20, {-300, 700}, {310, -720}, {30, 80}, 4294966529u},
    {{command_area_rect, 0}, 39, 59, {-300, 700}, {310, -720}, {30, 80}, 4294966529u},
    {{command_area_rect, 0}, 40, 59, {-300, 700}, {310, -720}, {30, 80}, 256u},
    {{command_area_rect, 0}, 39, 60, {-300, 700}, {310, -720}, {30, 80}, 4294966528u},
    {{command_area_rect, 0}, 41, 61, {-300, 700}, {310, -720}, {30, 80}, 256u},
    {{command_area_rect, 0}, 20, 1, {-300, 700}, {310, -720}, {30, 80}, 4294966529u},
    {{command_area_rect, 0}, 20, 61, {-300, 700}, {310, -720}, {30, 80}, 4294966528u},
    {{command_area_rect, 0}, -2147483640, 5, {2147483640, 0}, {14, 0}, {10, 10}, 1u},
    {{command_area_rect, 0}, 258, 516, {0, 0}, {259, 513}, {5, 6}, 256u},
    {{command_area_rect, 0}, 261, 519, {0, 0}, {259, 513}, {5, 6}, 512u},
};
// End of reference cases zqntgyswwx.

// Reference cases, generated: set qjskrvjzgz, 2 cases. Do not edit by hand.
enum FreeSeekBuffer : int8_t { free_seek_goal, free_seek_sink };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreeSeekCase {
    FreeSeekRef goal_ref{};
    FreeSeekRef sink_ref{};
    FreeSeekRef result{};
    /// Index into free_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FreeSeekCase free_seek_cases[] = {
    {{free_seek_goal, 0}, {free_seek_sink, 0}, {free_seek_goal, 0}, 0, 32, 0, 8},
    {{free_seek_goal, 0}, {free_seek_sink, 0}, {free_seek_goal, 0}, 32, 30, 8, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreeSeekChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FreeSeekChange free_seek_changes[] = {
    {free_seek_goal, 4, 0x00},  {free_seek_goal, 5, 0x00},  {free_seek_goal, 6, 0x00},
    {free_seek_goal, 7, 0x00},  {free_seek_goal, 8, 0x01},  {free_seek_goal, 9, 0xac},
    {free_seek_goal, 10, 0x7b}, {free_seek_goal, 11, 0x00}, {free_seek_goal, 12, 0x00},
    {free_seek_goal, 13, 0x00}, {free_seek_goal, 14, 0xff}, {free_seek_goal, 15, 0xff},
    {free_seek_goal, 16, 0xff}, {free_seek_goal, 17, 0xff}, {free_seek_goal, 18, 0x00},
    {free_seek_goal, 19, 0x00}, {free_seek_goal, 20, 0x00}, {free_seek_goal, 21, 0x80},
    {free_seek_goal, 22, 0x78}, {free_seek_goal, 23, 0x03}, {free_seek_goal, 24, 0x00},
    {free_seek_goal, 25, 0x00}, {free_seek_goal, 26, 0x1e}, {free_seek_goal, 27, 0x00},
    {free_seek_goal, 28, 0x00}, {free_seek_goal, 29, 0x00}, {free_seek_goal, 30, 0xd1},
    {free_seek_goal, 31, 0x2f}, {free_seek_goal, 32, 0x01}, {free_seek_goal, 33, 0x00},
    {free_seek_goal, 36, 0xde}, {free_seek_goal, 37, 0xbc}, {free_seek_goal, 4, 0x00},
    {free_seek_goal, 5, 0x00},  {free_seek_goal, 6, 0x00},  {free_seek_goal, 7, 0x00},
    {free_seek_goal, 8, 0x02},  {free_seek_goal, 9, 0x00},  {free_seek_goal, 10, 0x7b},
    {free_seek_goal, 11, 0x00}, {free_seek_goal, 12, 0x00}, {free_seek_goal, 13, 0x00},
    {free_seek_goal, 14, 0xff}, {free_seek_goal, 15, 0xff}, {free_seek_goal, 16, 0xff},
    {free_seek_goal, 17, 0xff}, {free_seek_goal, 18, 0x00}, {free_seek_goal, 19, 0x00},
    {free_seek_goal, 20, 0x00}, {free_seek_goal, 21, 0x80}, {free_seek_goal, 22, 0x78},
    {free_seek_goal, 23, 0x03}, {free_seek_goal, 24, 0x00}, {free_seek_goal, 25, 0x00},
    {free_seek_goal, 26, 0x1e}, {free_seek_goal, 27, 0x00}, {free_seek_goal, 28, 0x00},
    {free_seek_goal, 29, 0x00}, {free_seek_goal, 30, 0xd1}, {free_seek_goal, 31, 0x2f},
    {free_seek_goal, 32, 0x01}, {free_seek_goal, 33, 0x00},
};

enum FreeSeekCalled : uint8_t { free_seek_calls_get };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreeSeekCall {
    FreeSeekCalled called{};
    uint8_t argument_count{};
    FreeSeekRef arguments[2]{};
    FreeSeekRef result{};
};

inline constexpr FreeSeekCall free_seek_calls[] = {
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 1}}, {-1, 4294945793}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 123}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 4294967295}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 2147483648}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 888}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 30}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 77777}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 16}}, {-1, 113886}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 1}}, {-1, 65538}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 123}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 4294967295}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 2147483648}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 888}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 30}},
    {free_seek_calls_get, 2, {{free_seek_sink, 0}, {-1, 32}}, {-1, 77777}},
};
// End of reference cases qjskrvjzgz.

// Reference cases, generated: set tpwmwsyztg, 4 cases. Do not edit by hand.
enum LoadSeekBuffer : int8_t { load_seek_goal, load_seek_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadSeekCase {
    LoadSeekRef goal_ref{};
    uint32_t order{};
    LoadSeekRef stream_ref{};
    uint32_t key{};
    LoadSeekRef result{};
    /// Index into load_seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadSeekCase load_seek_cases[] = {
    {{load_seek_goal, 0}, 1789u, {load_seek_stream, 0}, 31u, {load_seek_goal, 0}, 0, 40, 0, 4},
    {{load_seek_goal, 0}, 1789u, {load_seek_stream, 0}, 31u, {load_seek_goal, 0}, 40, 40, 4, 4},
    {{load_seek_goal, 0}, 1789u, {load_seek_stream, 0}, 31u, {load_seek_goal, 0}, 80, 4, 8, 3},
    {{load_seek_goal, 0}, 1789u, {load_seek_stream, 0}, 31u, {load_seek_goal, 0}, 84, 4, 11, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadSeekChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadSeekChange load_seek_changes[] = {
    {load_seek_goal, 4, 0xfd},  {load_seek_goal, 5, 0x06},  {load_seek_goal, 6, 0x00},
    {load_seek_goal, 7, 0x00},  {load_seek_goal, 8, 0x57},  {load_seek_goal, 9, 0x34},
    {load_seek_goal, 10, 0x6f}, {load_seek_goal, 11, 0x00}, {load_seek_goal, 12, 0x00},
    {load_seek_goal, 13, 0x00}, {load_seek_goal, 14, 0x22}, {load_seek_goal, 15, 0xff},
    {load_seek_goal, 16, 0xff}, {load_seek_goal, 17, 0xff}, {load_seek_goal, 18, 0x4d},
    {load_seek_goal, 19, 0x01}, {load_seek_goal, 20, 0x00}, {load_seek_goal, 21, 0x00},
    {load_seek_goal, 22, 0xbc}, {load_seek_goal, 23, 0x01}, {load_seek_goal, 24, 0x00},
    {load_seek_goal, 25, 0x00}, {load_seek_goal, 26, 0x2b}, {load_seek_goal, 27, 0x02},
    {load_seek_goal, 28, 0x00}, {load_seek_goal, 29, 0x00}, {load_seek_goal, 30, 0x66},
    {load_seek_goal, 31, 0xfd}, {load_seek_goal, 32, 0xff}, {load_seek_goal, 33, 0xff},
    {load_seek_goal, 34, 0x32}, {load_seek_goal, 35, 0x32}, {load_seek_goal, 36, 0xcd},
    {load_seek_goal, 37, 0xab}, {load_seek_goal, 38, 0xba}, {load_seek_goal, 39, 0xdc},
    {load_seek_goal, 40, 0xbc}, {load_seek_goal, 41, 0x3a}, {load_seek_goal, 42, 0x12},
    {load_seek_goal, 43, 0x00}, {load_seek_goal, 4, 0xfd},  {load_seek_goal, 5, 0x06},
    {load_seek_goal, 6, 0x00},  {load_seek_goal, 7, 0x00},  {load_seek_goal, 8, 0x57},
    {load_seek_goal, 9, 0x34},  {load_seek_goal, 10, 0x6f}, {load_seek_goal, 11, 0x00},
    {load_seek_goal, 12, 0x00}, {load_seek_goal, 13, 0x00}, {load_seek_goal, 14, 0x22},
    {load_seek_goal, 15, 0xff}, {load_seek_goal, 16, 0xff}, {load_seek_goal, 17, 0xff},
    {load_seek_goal, 18, 0x4d}, {load_seek_goal, 19, 0x01}, {load_seek_goal, 20, 0x00},
    {load_seek_goal, 21, 0x00}, {load_seek_goal, 22, 0xbc}, {load_seek_goal, 23, 0x01},
    {load_seek_goal, 24, 0x00}, {load_seek_goal, 25, 0x00}, {load_seek_goal, 26, 0x2b},
    {load_seek_goal, 27, 0x02}, {load_seek_goal, 28, 0x00}, {load_seek_goal, 29, 0x00},
    {load_seek_goal, 30, 0x66}, {load_seek_goal, 31, 0xfd}, {load_seek_goal, 32, 0xff},
    {load_seek_goal, 33, 0xff}, {load_seek_goal, 34, 0x32}, {load_seek_goal, 35, 0x32},
    {load_seek_goal, 36, 0xcd}, {load_seek_goal, 37, 0xab}, {load_seek_goal, 38, 0xba},
    {load_seek_goal, 39, 0xdc}, {load_seek_goal, 40, 0x00}, {load_seek_goal, 41, 0x00},
    {load_seek_goal, 42, 0x00}, {load_seek_goal, 43, 0x00}, {load_seek_goal, 4, 0xfd},
    {load_seek_goal, 5, 0x06},  {load_seek_goal, 6, 0x00},  {load_seek_goal, 7, 0x00},
    {load_seek_goal, 4, 0xfd},  {load_seek_goal, 5, 0x06},  {load_seek_goal, 6, 0x00},
    {load_seek_goal, 7, 0x00},
};

enum LoadSeekCalled : uint8_t {
    load_seek_calls_open,
    load_seek_calls_mark,
    load_seek_calls_read,
    load_seek_calls_resolve
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadSeekCall {
    LoadSeekCalled called{};
    uint8_t argument_count{};
    LoadSeekRef arguments[3]{};
    LoadSeekRef result{};
};

inline constexpr LoadSeekCall load_seek_calls[] = {
    {load_seek_calls_open, 2, {{load_seek_stream, 0}, {-1, 31}}, {-1, 0}},
    {load_seek_calls_mark, 2, {{load_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {load_seek_calls_read, 3, {{load_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 42}},
    {load_seek_calls_resolve, 2, {{-1, 878117063}, {load_seek_stream, 0}}, {-1, 1194684}},
    {load_seek_calls_open, 2, {{load_seek_stream, 0}, {-1, 31}}, {-1, 0}},
    {load_seek_calls_mark, 2, {{load_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {load_seek_calls_read, 3, {{load_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 42}},
    {load_seek_calls_resolve, 2, {{-1, 878117063}, {load_seek_stream, 0}}, {-1, 0}},
    {load_seek_calls_open, 2, {{load_seek_stream, 0}, {-1, 31}}, {-1, 0}},
    {load_seek_calls_mark, 2, {{load_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {load_seek_calls_read, 3, {{load_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 41}},
    {load_seek_calls_open, 2, {{load_seek_stream, 0}, {-1, 31}}, {-1, 0}},
    {load_seek_calls_mark, 2, {{load_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {load_seek_calls_read, 3, {{load_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 0}},
};
// End of reference cases tpwmwsyztg.

// Reference cases, generated: set yhhyjhrnnh, 2 cases. Do not edit by hand.
enum PackSeekBuffer : int8_t { pack_seek_goal, pack_seek_sink };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PackSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PackSeekCase {
    PackSeekRef goal_ref{};
    PackSeekRef sink_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    /// Index into pack_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PackSeekCase pack_seek_cases[] = {
    {{pack_seek_goal, 0},
     {pack_seek_sink, 0},
     23131u,
     {100, -700, 800},
     {-45678, 0, 12345678},
     45555u,
     0,
     8},
    {{pack_seek_goal, 0},
     {pack_seek_sink, 0},
     65534u,
     {100, -700, 800},
     {-45678, 0, 12345678},
     45555u,
     8,
     7},
};

enum PackSeekCalled : uint8_t { pack_seek_calls_put };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PackSeekCall {
    PackSeekCalled called{};
    uint8_t argument_count{};
    PackSeekRef arguments[3]{};
    PackSeekRef result{};
};

inline constexpr PackSeekCall pack_seek_calls[] = {
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 23131}, {-1, 1}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 100}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 4294966596}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 800}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 4294921618}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 0}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 12345678}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 45555}, {-1, 16}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 65534}, {-1, 1}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 100}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 4294966596}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 800}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 4294921618}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 0}, {-1, 32}}, {-1, 0}},
    {pack_seek_calls_put, 3, {{pack_seek_sink, 0}, {-1, 12345678}, {-1, 32}}, {-1, 0}},
};
// End of reference cases yhhyjhrnnh.

// Reference cases, generated: set txptsyypsv, 3 cases. Do not edit by hand.
enum RequestHeadingBuffer : int8_t { request_heading_goal };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RequestHeadingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RequestHeadingCase {
    RequestHeadingRef goal_ref{};
    uint16_t angle{};
    uint16_t goal_flags{};
    uint16_t goal_heading{};
    /// Index into request_heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RequestHeadingCase request_heading_cases[] = {
    {{request_heading_goal, 0}, 0u, 32766u, 65535u, 0, 3},
    {{request_heading_goal, 0}, 65534u, 1u, 65535u, 3, 1},
    {{request_heading_goal, 0}, 31234u, 32768u, 65535u, 4, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RequestHeadingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RequestHeadingChange request_heading_changes[] = {
    {request_heading_goal, 8, 0xff},
    {request_heading_goal, 36, 0x00},
    {request_heading_goal, 37, 0x00},
    {request_heading_goal, 36, 0xfe},
    {request_heading_goal, 8, 0x01},
    {request_heading_goal, 36, 0x02},
    {request_heading_goal, 37, 0x7a},
};
// End of reference cases txptsyypsv.

// Reference cases, generated: set yhwgypkmpq, 3 cases. Do not edit by hand.
enum SaveSeekBuffer : int8_t { save_seek_goal, save_seek_stream, save_seek_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveSeekRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveSeekCase {
    SaveSeekRef goal_ref{};
    uint32_t unused{};
    SaveSeekRef stream_ref{};
    uint32_t key{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    uint16_t goal_hold{};
    uint16_t goal_tail{};
    SaveSeekRef goal_unit{};
    uint16_t unit_slot{};
    uint32_t unit_flags{};
    uint32_t result{};
    /// Index into save_seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveSeekCase save_seek_cases[] = {
    {{save_seek_goal, 0},
     0u,
     {save_seek_stream, 0},
     77u,
     23131u,
     {100, -700, 800},
     {-45678, 0, 12345678},
     45555u,
     321u,
     65534u,
     {save_seek_unit, 0},
     455u,
     16777216u,
     1u,
     0,
     3},
    {{save_seek_goal, 0},
     0u,
     {save_seek_stream, 0},
     77u,
     23131u,
     {100, -700, 800},
     {-45678, 0, 12345678},
     45555u,
     321u,
     65534u,
     {save_seek_unit, 0},
     455u,
     4278190079u,
     1u,
     3,
     3},
    {{save_seek_goal, 0},
     0u,
     {save_seek_stream, 0},
     77u,
     23131u,
     {100, -700, 800},
     {-45678, 0, 12345678},
     45555u,
     321u,
     65534u,
     {-1, 0},
     455u,
     16777216u,
     1u,
     6,
     3},
};

enum SaveSeekCalled : uint8_t { save_seek_calls_open, save_seek_calls_mark, save_seek_calls_write };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveSeekCall {
    SaveSeekCalled called{};
    uint8_t argument_count{};
    SaveSeekRef arguments[3]{};
    SaveSeekRef result{};
};

inline constexpr SaveSeekCall save_seek_calls[] = {
    {save_seek_calls_open, 2, {{save_seek_stream, 0}, {-1, 77}}, {-1, 0}},
    {save_seek_calls_mark, 2, {{save_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {save_seek_calls_write, 3, {{save_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 0}},
    {save_seek_calls_open, 2, {{save_seek_stream, 0}, {-1, 77}}, {-1, 0}},
    {save_seek_calls_mark, 2, {{save_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {save_seek_calls_write, 3, {{save_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 0}},
    {save_seek_calls_open, 2, {{save_seek_stream, 0}, {-1, 77}}, {-1, 0}},
    {save_seek_calls_mark, 2, {{save_seek_stream, 0}, {-1, 0}}, {-1, 0}},
    {save_seek_calls_write, 3, {{save_seek_stream, 0}, {-2, 0}, {-1, 42}}, {-1, 0}},
};
// End of reference cases yhwgypkmpq.

// Reference cases, generated: set rgzgzjrjwg, 2 cases. Do not edit by hand.
enum TurnStepBuffer : int8_t {
    turn_step_goal,
    turn_step_out,
    turn_step_unit,
    turn_step_motion,
    turn_step_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TurnStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TurnStepCase {
    TurnStepRef goal_ref{};
    TurnStepRef out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    TurnStepRef goal_unit{};
    TurnStepRef unit_motion{};
    TurnStepRef unit_definition{};
    uint16_t definition_rate{};
    int32_t result{};
    /// Index into turn_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TurnStepCase turn_step_cases[] = {
    {{turn_step_goal, 0},
     {turn_step_out, 0},
     1u,
     {100, -700, 800},
     {100000, 19, -300000},
     17111u,
     {turn_step_unit, 0},
     {turn_step_motion, 0},
     {turn_step_definition, 0},
     8192u,
     1,
     0,
     19},
    {{turn_step_goal, 0},
     {turn_step_out, 0},
     1u,
     {100, -700, 800},
     {100000, 19, -300000},
     17111u,
     {turn_step_unit, 0},
     {turn_step_motion, 0},
     {turn_step_definition, 0},
     0u,
     1,
     19,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TurnStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TurnStepChange turn_step_changes[] = {
    {turn_step_goal, 10, 0x04}, {turn_step_goal, 11, 0x87}, {turn_step_goal, 12, 0x01},
    {turn_step_goal, 18, 0x40}, {turn_step_goal, 19, 0x6f}, {turn_step_goal, 20, 0xfb},
    {turn_step_goal, 21, 0xff}, {turn_step_goal, 22, 0xe1}, {turn_step_goal, 23, 0x11},
    {turn_step_goal, 26, 0x00}, {turn_step_goal, 30, 0x7b}, {turn_step_goal, 31, 0x4b},
    {turn_step_out, 0, 0x64},   {turn_step_out, 4, 0x44},   {turn_step_out, 5, 0xfd},
    {turn_step_out, 6, 0xff},   {turn_step_out, 7, 0xff},   {turn_step_out, 8, 0x20},
    {turn_step_out, 9, 0x03},   {turn_step_goal, 10, 0x04}, {turn_step_goal, 11, 0x87},
    {turn_step_goal, 12, 0x01}, {turn_step_goal, 18, 0x40}, {turn_step_goal, 19, 0x6f},
    {turn_step_goal, 20, 0xfb}, {turn_step_goal, 21, 0xff}, {turn_step_goal, 26, 0x00},
    {turn_step_out, 0, 0x64},   {turn_step_out, 4, 0x44},   {turn_step_out, 5, 0xfd},
    {turn_step_out, 6, 0xff},   {turn_step_out, 7, 0xff},   {turn_step_out, 8, 0x20},
    {turn_step_out, 9, 0x03},
};
// End of reference cases rgzgzjrjwg.

namespace bank = oa::data::save_bank;
namespace movement = oa::kingdoms::sim::movement;

template <class T>
auto bytes_of(const T& value) {
    return std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);
}

template <class T, class Case, class Changes>
void check_record(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    auto expected = bytes_of(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(bytes_of(after) == expected);
}

struct GuardedSeek {
    SeekGoal goal{};
    uint32_t guard{};
};

GuardedSeek initial_seek() {
    std::array<uint8_t, 48> bytes{};
    bytes.fill(0xa5);
    auto record = std::bit_cast<GuardedSeek>(bytes);
    record.goal.owner.kind = 3;
    return record;
}

map::CellPoint coordinates(const int32_t (&v)[3]) {
    return {v[0], v[1], v[2]};
}

void test_goal_fields() {
    for (const auto& c : base_goal_cases) {
        std::array<uint8_t, 54> bytes{};
        bytes.fill(0xa5);
        auto goal = std::bit_cast<OrderTarget>(bytes);
        auto before = goal;
        before.owner.kind = 1;
        auto& result = order_target_base(goal.owner, c.order);
        OA_CHECK(c.result.buffer == base_goal_goal && &result == &goal.owner);
        check_record(before, goal, c, base_goal_changes, base_goal_goal);
    }
    for (const auto& c : request_heading_cases) {
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.heading = c.goal_heading;
        const auto before = goal;
        seek_goal_set_heading(goal, c.angle);
        check_record(before, goal, c, request_heading_changes, request_heading_goal);
    }
    for (const auto& c : command_area_cases) {
        CommandArea rect{};
        rect.origin_x = c.rect_origin[0];
        rect.origin_y = c.rect_origin[1];
        rect.pad_x = c.rect_pad[0];
        rect.pad_y = c.rect_pad[1];
        rect.extent_x = c.rect_extent[0];
        rect.extent_y = c.rect_extent[1];
        OA_CHECK(command_rect_contains(rect, c.x, c.y) == c.result);
    }
}

void test_turns() {
    struct Flight {
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        movement::Motion motion{};
    };

    for (const auto& c : turn_step_cases) {
        Flight flight{};
        flight.unit.def = c.unit_definition.buffer;
        flight.unit.motion = c.unit_motion.buffer;
        flight.def.turn_rate = c.definition_rate;
        FlyingGoalHooks tables{};
        tables.context = &flight;
        tables.unit = [](void* ctx, oa_ref32 ref) -> KingdomsUnit& {
            OA_CHECK(ref == turn_step_unit);
            return static_cast<Flight*>(ctx)->unit;
        };
        tables.definition = [](void* ctx, oa_ref32 ref) -> const KingdomsUnitDef& {
            OA_CHECK(ref == turn_step_definition);
            return static_cast<Flight*>(ctx)->def;
        };
        tables.motion = [](void* ctx, oa_ref32 ref) -> const movement::Motion& {
            OA_CHECK(ref == turn_step_motion);
            return static_cast<Flight*>(ctx)->motion;
        };
        KingdomsOrder order{};
        order.bound = c.goal_unit.buffer;
        SeekGoal goal{};
        air_goal_seek(goal, order, coordinates(c.goal_point), coordinates(c.goal_step));
        seek_goal_set_heading(goal, c.goal_heading);
        OA_CHECK(goal.flags == c.goal_flags && goal.point.x == 100);
        const auto before = goal;
        map::CellPoint out{};
        OA_CHECK(air_goal_step(goal, out, tables) == c.result);
        check_record(before, goal, c, turn_step_changes, turn_step_goal);
        check_record(map::CellPoint{}, out, c, turn_step_changes, turn_step_out);
        OA_CHECK(goal.step.y == 0);
        if (c.definition_rate == 0)
            OA_CHECK(goal.step.x == 100000 && goal.step.z == -300000);
        else
            OA_CHECK(goal.step.x == 70113 && goal.step.z == -308357);
    }
}

struct Account {
    bank::Bank saved{};

    Account() {
        bank::bank_init(&saved);
        OA_CHECK(bank::bank_reset(&saved));
        OA_CHECK(!bank::bank_open_account(&saved, "goals"));
    }

    ~Account() { bank::bank_destroy(&saved); }

    Account(const Account&) = delete;
    Account& operator=(const Account&) = delete;
};

void test_saved_goals() {
    for (const auto& c : load_seek_cases) {
        Account account;
        auto& saved = account.saved;
        const auto* calls = load_seek_calls + c.first_call;
        OA_CHECK(calls[0].called == load_seek_calls_open && calls[0].arguments[1].offset == c.key);
        OA_CHECK(calls[1].called == load_seek_calls_mark && calls[1].arguments[1].offset == 0);
        OA_CHECK(calls[2].called == load_seek_calls_read && calls[2].arguments[2].offset == 42);
        const auto count = static_cast<uint32_t>(calls[2].result.offset);
        const auto name = std::to_string(c.key);
        const SeekGoalImage image{
            {'i', 'g', 'n', 'o', 'r', 'e', 'd', '!'},
            199,
            0x3457,
            {111, -222, 333},
            {444, 555, -666},
            0x3232,
            0xabcd,
            0xdcba
        };
        bank::bank_open_blob_name(&saved, name.c_str());
        if (count != 0)
            OA_CHECK(bank::bank_blob_write(&saved, &image, count) == count);
        bank::bank_open_blob_name(&saved, "other");

        struct Lookup {
            bank::Bank* saved{};
            const LoadSeekCall* resolve{};
            uint32_t seen{};
        } lookup{&saved, c.call_count == 4 ? calls + 3 : nullptr};

        PlacementHooks hooks{};
        hooks.context = &lookup;
        hooks.unit_from_word = [](void* ctx, uint32_t word, bank::Bank& source) -> oa_ref32 {
            auto& state = *static_cast<Lookup*>(ctx);
            ++state.seen;
            OA_CHECK(state.saved == &source && state.resolve != nullptr);
            if (!state.resolve)
                return 0;
            const auto& call = *state.resolve;
            OA_CHECK(call.called == load_seek_calls_resolve && call.arguments[0].offset == word);
            OA_CHECK(call.arguments[1].buffer == load_seek_stream);
            return static_cast<oa_ref32>(call.result.offset);
        };
        KingdomsOrder order{};
        order.self = c.order;
        auto record = initial_seek();
        const auto before = record;
        record.goal.owner.kind = 0;
        auto& result = seek_goal_read(record.goal, order, saved, name.c_str(), hooks);
        OA_CHECK(&result == &record.goal && c.result.buffer == load_seek_goal);
        OA_CHECK(lookup.seen + 3 == c.call_count);
        check_record(before, record, c, load_seek_changes, load_seek_goal);
    }

    // Complete images written to the bank, including the zero prefix.
    using Image = std::array<uint8_t, 42>;
    constexpr Image written[] = {
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0xc7, 0x1, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff},
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0x0,  0x0, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff},
        {0x0, 0x0, 0x0,  0x0,  0x0,  0x0,  0x0,  0x0, 0x0,  0x0, 0x5b, 0x5a, 0x64, 0x0,
         0x0, 0x0, 0x44, 0xfd, 0xff, 0xff, 0x20, 0x3, 0x0,  0x0, 0x92, 0x4d, 0xff, 0xff,
         0x0, 0x0, 0x0,  0x0,  0x4e, 0x61, 0xbc, 0x0, 0x41, 0x1, 0xf3, 0xb1, 0xfe, 0xff}
    };
    for (const auto& c : save_seek_cases) {
        Account account;
        auto& saved = account.saved;
        const auto* calls = save_seek_calls + c.first_call;
        OA_CHECK(
            c.call_count == 3 && calls[0].called == save_seek_calls_open &&
            calls[0].arguments[1].offset == c.key
        );
        OA_CHECK(calls[1].called == save_seek_calls_mark && calls[1].arguments[1].offset == 0);
        OA_CHECK(calls[2].called == save_seek_calls_write && calls[2].arguments[2].offset == 42);
        const auto name = std::to_string(c.key);
        bank::bank_open_blob_name(&saved, name.c_str());
        const uint8_t old = 0x55;
        OA_CHECK(bank::bank_blob_write(&saved, &old, 1) == 1);
        bank::bank_open_blob_name(&saved, "other");
        KingdomsUnit unit{};
        unit.slot_index = c.unit_slot;
        unit.flags = c.unit_flags;
        PlacementHooks hooks{};
        hooks.context = &unit;
        hooks.unit = [](void* ctx, oa_ref32 ref) -> const KingdomsUnit& {
            OA_CHECK(ref == save_seek_unit);
            return *static_cast<KingdomsUnit*>(ctx);
        };
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.point = coordinates(c.goal_point);
        goal.step = coordinates(c.goal_step);
        goal.heading = c.goal_heading;
        goal.hold = c.goal_hold;
        goal.carried_after_heading = c.goal_tail;
        goal.unit = c.goal_unit.buffer == save_seek_unit ? save_seek_unit : 0;
        const auto before = bytes_of(goal);
        OA_CHECK(seek_goal_write(goal, saved, name.c_str(), hooks) == c.result);
        OA_CHECK(bytes_of(goal) == before);
        OA_CHECK(bank::bank_open_blob_name(&saved, name.c_str()));
        OA_CHECK(bank::bank_blob_size(&saved) == 42);
        bank::bank_blob_seek(&saved, 0);
        Image image{};
        OA_CHECK(bank::bank_blob_read(&saved, image.data(), 42) == 42);
        OA_CHECK(image == written[&c - save_seek_cases]);
    }
}

template <class Call>
struct BitCalls {
    const Call* next{};
    const Call* end{};

    static uint32_t read(void* ctx, void* reader, int32_t width) {
        auto& fixture = *static_cast<BitCalls*>(ctx);
        OA_CHECK(reader == ctx && fixture.next < fixture.end);
        if (fixture.next == fixture.end)
            return 0;
        const auto& call = *fixture.next++;
        OA_CHECK(call.arguments[1].offset == width);
        return static_cast<uint32_t>(call.result.offset);
    }
};

template <class Case, class Call, class Changes>
void test_unpack(const Case& c, const Call* calls, const Changes& changes) {
    auto record = initial_seek();
    const auto before = record;
    record.goal.owner.kind = 0;
    BitCalls<Call> fixture{calls + c.first_call, calls + c.first_call + c.call_count};
    PlacementHooks hooks{};
    hooks.context = &fixture;
    hooks.read_bits = BitCalls<Call>::read;
    SeekGoal* result{};
    if constexpr (requires { c.unit; })
        result = &seek_goal_unpack(record.goal, c.unit, &fixture, hooks);
    else
        result = &seek_goal_unpack_free(record.goal, &fixture, hooks);
    OA_CHECK(result == &record.goal && c.result.buffer == c.goal_ref.buffer);
    OA_CHECK(fixture.next == fixture.end);
    check_record(before, record, c, changes, c.goal_ref.buffer);
}

void test_goal_bits() {
    for (const auto& c : pack_seek_cases) {
        SeekGoal goal{};
        goal.flags = c.goal_flags;
        goal.point = coordinates(c.goal_point);
        goal.step = coordinates(c.goal_step);
        goal.heading = c.goal_heading;
        const auto before = bytes_of(goal);
        BitCalls<PackSeekCall> fixture{
            pack_seek_calls + c.first_call, pack_seek_calls + c.first_call + c.call_count
        };
        PlacementHooks hooks{};
        hooks.context = &fixture;
        hooks.write_bits = [](void* ctx, void* writer, uint32_t value, int32_t width) {
            auto& output = *static_cast<BitCalls<PackSeekCall>*>(ctx);
            OA_CHECK(writer == ctx && output.next < output.end);
            if (output.next == output.end)
                return;
            const auto& call = *output.next++;
            OA_CHECK(
                call.called == pack_seek_calls_put && call.arguments[0].buffer == pack_seek_sink
            );
            OA_CHECK(call.arguments[1].offset == value);
            OA_CHECK(call.arguments[2].offset == width);
        };
        seek_goal_pack(goal, &fixture, hooks);
        OA_CHECK(fixture.next == fixture.end);
        OA_CHECK(bytes_of(goal) == before);
    }
    for (const auto& c : bind_seek_cases)
        test_unpack(c, bind_seek_calls, bind_seek_changes);
    for (const auto& c : free_seek_cases)
        test_unpack(c, free_seek_calls, free_seek_changes);
}

// Reference cases, generated: set qqhsxzjtqv, 18 cases. Do not edit by hand.
struct InsideSpanCase {
    uint32_t point{};
    uint32_t origin{};
    uint32_t span{};
    uint8_t result{};
};

inline constexpr InsideSpanCase inside_span_cases[] = {
    {4294967294u, 4294967294u, 196611u, 1u},
    {65536u, 4294967294u, 196611u, 1u},
    {4294901761u, 4294967294u, 196611u, 0u},
    {196606u, 4294967294u, 196611u, 0u},
    {4294967293u, 4294967294u, 196611u, 0u},
    {4294901758u, 4294967294u, 196611u, 0u},
    {2147385341u, 2147385341u, 196612u, 1u},
    {2147516416u, 2147385341u, 196612u, 0u},
    {2147385345u, 2147385341u, 196612u, 0u},
    {2147581949u, 2147385341u, 196612u, 0u},
    {2147385340u, 2147385341u, 196612u, 0u},
    {2147319805u, 2147385341u, 196612u, 0u},
    {0u, 0u, 65536u, 0u},
    {0u, 0u, 1u, 0u},
    {0u, 0u, 131071u, 0u},
    {0u, 0u, 4294901761u, 0u},
    {2147450879u, 2147385341u, 196612u, 1u},
    {2147516416u, 2147516416u, 65537u, 1u},
};
// End of reference cases qqhsxzjtqv.

// Reference cases, generated: set hnrshrjjzw, 48 cases. Do not edit by hand.
enum FootprintBuffer : int8_t { footprint_yard, footprint_tiles, footprint_cells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FootprintCase {
    const char* name{};
    FootprintRef grid{};
    uint32_t origin{};
    uint32_t span{};
    uint32_t other{};
    uint32_t rect{};
    uint32_t mode{};
    uint32_t limit{};
    int32_t yard_width{};
    int32_t yard_height{};
    FootprintRef yard_data{};
    uint32_t tiles_words[8]{};
    uint8_t result{};
    /// Index into footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into footprint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FootprintCase footprint_cases[] = {
    {"east",
     {footprint_yard, 0},
     0u,
     65537u,
     3u,
     65537u,
     0u,
     1u,
     4,
     3,
     {footprint_tiles, 0},
     {1092u, 1092u, 1092u, 1092u, 0u, 0u, 0u, 0u},
     1u,
     0,
     4,
     0,
     3},
    {"west",
     {footprint_yard, 0},
     131075u,
     65537u,
     131072u,
     65537u,
     0u,
     1u,
     4,
     3,
     {footprint_tiles, 0},
     {1092u, 1092u, 1092u, 1092u, 0u, 0u, 0u, 0u},
     1u,
     4,
     4,
     3,
     3},
    {"north",
     {footprint_yard, 0},
     131075u,
     65537u,
     3u,
     65537u,
     0u,
     1u,
     4,
     3,
     {footprint_tiles, 0},
     {1092u, 1092u, 1092u, 1092u, 0u, 0u, 0u, 0u},
     1u,
     8,
     4,
     6,
     3},
    {"south",
     {footprint_yard, 0},
     0u,
     65537u,
     131072u,
     65537u,
     0u,
     1u,
     4,
     3,
     {footprint_tiles, 0},
     {1092u, 1092u, 1092u, 1092u, 0u, 0u, 0u, 0u},
     1u,
     12,
     4,
     9,
     3},
    {"border",
     {footprint_yard, 0},
     65537u,
     196611u,
     262148u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     1u,
     16,
     32,
     12,
     9},
    {"touch",
     {footprint_yard, 0},
     65537u,
     131074u,
     131074u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     1u,
     48,
     0,
     21,
     0},
    {"contains",
     {footprint_yard, 0},
     65537u,
     65537u,
     0u,
     131074u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     1u,
     48,
     0,
     21,
     0},
    {"empty",
     {footprint_yard, 0},
     65537u,
     1u,
     262148u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     0u,
     48,
     0,
     21,
     1},
    {"empty width",
     {footprint_yard, 0},
     65537u,
     65536u,
     262148u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     0u,
     48,
     0,
     22,
     1},
    {"blocked",
     {footprint_yard, 0},
     65537u,
     131074u,
     262148u,
     65537u,
     256u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {209715u, 209715u, 209715u, 209715u, 209715u, 209715u, 209715u, 209715u},
     0u,
     48,
     0,
     23,
     1},
    {"high bit",
     {footprint_yard, 0},
     65537u,
     131074u,
     262148u,
     65537u,
     1u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {559240u, 559240u, 559240u, 559240u, 559240u, 559240u, 559240u, 559240u},
     0u,
     48,
     0,
     24,
     1},
    {"next word",
     {footprint_yard, 0},
     524288u,
     65537u,
     589824u,
     65537u,
     0u,
     1u,
     3,
     10,
     {footprint_tiles, 0},
     {0u, 0u, 0u, 68u, 0u, 0u, 0u, 0u},
     1u,
     48,
     4,
     25,
     3},
    {"past x",
     {footprint_yard, 0},
     196611u,
     65537u,
     131074u,
     65537u,
     0u,
     1u,
     3,
     6,
     {footprint_tiles, 0},
     {4473924u, 4473924u, 4473924u, 4473924u, 4473924u, 4473924u, 4473924u, 4473924u},
     0u,
     52,
     0,
     28,
     1},
    {"past z",
     {footprint_yard, 0},
     393218u,
     65537u,
     131074u,
     65537u,
     0u,
     1u,
     3,
     6,
     {footprint_tiles, 0},
     {71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u},
     0u,
     52,
     0,
     29,
     1},
    {"negative x",
     {footprint_yard, 0},
     262143u,
     65538u,
     196610u,
     65537u,
     0u,
     1u,
     3,
     6,
     {footprint_tiles, 0},
     {71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u},
     1u,
     52,
     4,
     30,
     3},
    {"negative z",
     {footprint_yard, 0},
     4294901762u,
     131073u,
     196610u,
     65537u,
     0u,
     1u,
     3,
     6,
     {footprint_tiles, 0},
     {71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u, 71582788u},
     1u,
     56,
     4,
     33,
     3},
    {"diagonal",
     {footprint_yard, 0},
     131073u,
     65537u,
     131076u,
     65537u,
     0u,
     1u,
     6,
     6,
     {footprint_tiles, 0},
     {4473924u, 4473924u, 4473668u, 4473924u, 4473924u, 4473924u, 4473924u, 4473924u},
     1u,
     60,
     4,
     36,
     3},
    {"mask",
     {footprint_yard, 0},
     0u,
     65537u,
     3u,
     65537u,
     128u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u},
     1u,
     64,
     4,
     39,
     3},
    {"single",
     {footprint_yard, 0},
     0u,
     65537u,
     3u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     68,
     4,
     42,
     3},
    {"starts inside",
     {footprint_yard, 0},
     65537u,
     196611u,
     196608u,
     65540u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     1u,
     72,
     32,
     45,
     9},
    {"misses",
     {footprint_yard, 0},
     65537u,
     196611u,
     131076u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {279620u, 279620u, 279620u, 279620u, 279620u, 0u, 0u, 0u},
     1u,
     104,
     32,
     54,
     9},
    {"cap bypass",
     {footprint_yard, 0},
     196610u,
     65537u,
     65538u,
     65537u,
     0u,
     256u,
     7,
     7,
     {footprint_tiles, 0},
     {71582788u, 71581764u, 71581764u, 71581764u, 71582788u, 71582788u, 71582788u, 71582788u},
     1u,
     136,
     4,
     63,
     3},
    {"cap cutoff",
     {footprint_yard, 0},
     196610u,
     65537u,
     65538u,
     65537u,
     0u,
     1u,
     7,
     7,
     {footprint_tiles, 0},
     {71582788u, 71581764u, 71581764u, 71581764u, 71582788u, 71582788u, 71582788u, 71582788u},
     0u,
     140,
     4,
     66,
     3},
    {"walk 639",
     {footprint_yard, 0},
     65538u,
     65537u,
     458755u,
     65537u,
     128u,
     1u,
     4,
     10,
     {footprint_tiles, 0},
     {1191671157u,
      1150901140u,
      1958036487u,
      2073392500u,
      2605156724u,
      1426540552u,
      3020183408u,
      2231829575u},
     1u,
     144,
     4,
     69,
     3},
    {"walk 1774",
     {footprint_yard, 0},
     65541u,
     196609u,
     65542u,
     65537u,
     128u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1198999640u,
      1484084229u,
      77026309u,
      2339831816u,
      1996949896u,
      1416975541u,
      2504002384u,
      2332525744u},
     0u,
     148,
     8,
     72,
     5},
    {"walk 846",
     {footprint_yard, 0},
     196609u,
     65539u,
     4u,
     131074u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1093090385u,
      1970063495u,
      573844519u,
      1952481735u,
      1969689916u,
      1276641826u,
      1137058572u,
      1885699136u},
     1u,
     156,
     4,
     77,
     3},
    {"walk 3366",
     {footprint_yard, 0},
     3u,
     196611u,
     458754u,
     131074u,
     128u,
     1u,
     4,
     10,
     {footprint_tiles, 0},
     {88708229u,
      1195423624u,
      2014017543u,
      2286504325u,
      2574629785u,
      1216917680u,
      2344121609u,
      3143203719u},
     1u,
     160,
     4,
     80,
     3},
    {"walk 3220",
     {footprint_yard, 0},
     589826u,
     65539u,
     393216u,
     65537u,
     128u,
     1u,
     4,
     10,
     {footprint_tiles, 0},
     {3025864516u,
      3092748692u,
      71333259u,
      158943643u,
      1199282955u,
      2072278164u,
      2557840304u,
      2427827207u},
     0u,
     164,
     4,
     83,
     3},
    {"walk 2903",
     {footprint_yard, 0},
     1u,
     65538u,
     131072u,
     65537u,
     128u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {1268012373u,
      155223449u,
      3075832192u,
      3048691540u,
      3147270229u,
      3082029977u,
      1166572372u,
      3080407161u},
     1u,
     168,
     4,
     86,
     3},
    {"walk 4991",
     {footprint_yard, 0},
     327681u,
     131073u,
     262144u,
     65537u,
     0u,
     1u,
     4,
     10,
     {footprint_tiles, 0},
     {1114096945u,
      1819723110u,
      1548184694u,
      1447396172u,
      1422132308u,
      2271548492u,
      2018952485u,
      1278563526u},
     1u,
     172,
     8,
     89,
     5},
    {"walk 291",
     {footprint_yard, 0},
     589827u,
     131074u,
     65537u,
     65537u,
     0u,
     0u,
     4,
     10,
     {footprint_tiles, 0},
     {1376239666u,
      1008482144u,
      1900811376u,
      1630939187u,
      1982093416u,
      906179345u,
      3425894916u,
      2166900834u},
     1u,
     180,
     4,
     94,
     3},
    {"walk 2679",
     {footprint_yard, 0},
     196609u,
     65539u,
     131073u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {3291833958u,
      3329541468u,
      96797796u,
      1730432194u,
      1275552358u,
      3292989204u,
      2352247876u,
      1164468544u},
     1u,
     184,
     8,
     97,
     5},
    {"walk 107",
     {footprint_yard, 0},
     458755u,
     65537u,
     196609u,
     65537u,
     128u,
     256u,
     4,
     10,
     {footprint_tiles, 0},
     {1351042904u,
      1200075897u,
      1884308544u,
      127206408u,
      2022987147u,
      2272790416u,
      1415136261u,
      2420461680u},
     0u,
     192,
     4,
     102,
     3},
    {"walk 1855",
     {footprint_yard, 0},
     65537u,
     196611u,
     1u,
     65537u,
     0u,
     1u,
     5,
     5,
     {footprint_tiles, 0},
     {1969325420u,
      1665541827u,
      1992320716u,
      1812755510u,
      1154221606u,
      2080801093u,
      894859124u,
      369448545u},
     0u,
     196,
     24,
     105,
     9},
    {"walk 4642",
     {footprint_yard, 0},
     65537u,
     65537u,
     65541u,
     65537u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1816400838u,
      1619543622u,
      1707638849u,
      1281897676u,
      1383559699u,
      1975805900u,
      3428210630u,
      3357963892u},
     1u,
     220,
     4,
     114,
     3},
    {"walk 4502",
     {footprint_yard, 0},
     327683u,
     65539u,
     458756u,
     65537u,
     128u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {2270451899u,
      2008331669u,
      1467257860u,
      1476725124u,
      188772443u,
      2555052213u,
      2545387348u,
      3109796760u},
     1u,
     224,
     12,
     117,
     7},
    {"walk 3154",
     {footprint_yard, 0},
     262150u,
     196611u,
     262149u,
     65537u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1969447804u,
      3363273796u,
      3422959462u,
      1447390292u,
      1934390391u,
      1986817137u,
      391431748u,
      3343141990u},
     1u,
     236,
     20,
     124,
     9},
    {"walk extra 2663",
     {footprint_yard, 0},
     327682u,
     196609u,
     196613u,
     65537u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1388806676u,
      1131763298u,
      1380466759u,
      56899366u,
      1125632102u,
      3259136101u,
      590771315u,
      1090854019u},
     1u,
     256,
     8,
     133,
     5},
    {"walk extra 3682",
     {footprint_yard, 0},
     65538u,
     196611u,
     327681u,
     131074u,
     0u,
     256u,
     4,
     10,
     {footprint_tiles, 0},
     {406283528u,
      2181836883u,
      2203091062u,
      1196998689u,
      572791810u,
      202142563u,
      12857412u,
      1097877552u},
     1u,
     264,
     8,
     138,
     5},
    {"walk extra 8510",
     {footprint_yard, 0},
     262147u,
     196611u,
     458753u,
     131074u,
     0u,
     0u,
     8,
     8,
     {footprint_tiles, 0},
     {285459269u,
      323013670u,
      1897334312u,
      655433989u,
      2149868818u,
      37994546u,
      1965540180u,
      1929938976u},
     1u,
     272,
     12,
     143,
     7},
    {"stop at perimeter limit",
     {footprint_yard, 0},
     131078u,
     196611u,
     65539u,
     131074u,
     0u,
     0u,
     8,
     8,
     {footprint_tiles, 0},
     {4194304u,
      67371012u,
      1077937220u,
      67125248u,
      1073742912u,
      1073742916u,
      1141113924u,
      1077936128u},
     0u,
     284,
     8,
     150,
     5},
    {"detour north",
     {footprint_yard, 0},
     327683u,
     327681u,
     131073u,
     131074u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {1141130308u,
      1141129284u,
      1145308224u,
      1145062468u,
      1141113856u,
      71304260u,
      1145324608u,
      1145307200u},
     1u,
     292,
     12,
     155,
     7},
    {"offset destination",
     {footprint_yard, 0},
     6u,
     131076u,
     393222u,
     65537u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {67108864u, 0u, 1024u, 1074020356u, 64u, 67108868u, 1088u, 16448u},
     0u,
     304,
     8,
     162,
     5},
    {"first side enters destination",
     {footprint_yard, 0},
     1u,
     196609u,
     327680u,
     131074u,
     0u,
     0u,
     8,
     8,
     {footprint_tiles, 0},
     {1073742916u,
      1145324612u,
      1145323588u,
      1078215748u,
      1145061444u,
      1141129284u,
      1145062464u,
      1145324612u},
     1u,
     312,
     12,
     167,
     7},
    {"direct step over limit",
     {footprint_yard, 0},
     393219u,
     262148u,
     196608u,
     131074u,
     0u,
     0u,
     8,
     8,
     {footprint_tiles, 0},
     {1145045060u,
      1145323588u,
      1145308160u,
      1078199296u,
      1145045060u,
      262212u,
      1141112896u,
      1145061440u},
     1u,
     324,
     16,
     174,
     7},
    {"arrival on direct step",
     {footprint_yard, 0},
     131076u,
     327681u,
     196615u,
     131074u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {71319552u, 1078198272u, 1077936192u, 4473860u, 71565380u, 67372100u, 279552u, 71566404u},
     1u,
     340,
     12,
     181,
     7},
    {"edge reaches destination",
     {footprint_yard, 0},
     196610u,
     262146u,
     458756u,
     131074u,
     0u,
     0u,
     8,
     8,
     {footprint_tiles, 0},
     {1077952580u,
      1078199360u,
      1145308224u,
      1145324608u,
      4473924u,
      71581700u,
      1078199364u,
      71582788u},
     0u,
     352,
     28,
     188,
     9},
    {"stop after the direct step",
     {footprint_yard, 0},
     65536u,
     262146u,
     0u,
     65539u,
     0u,
     1u,
     8,
     8,
     {footprint_tiles, 0},
     {4473924u, 71582720u, 1077953540u, 1141130308u, 1145062404u, 4457536u, 71319556u, 1078199360u},
     0u,
     380,
     28,
     197,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FootprintChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FootprintChange footprint_changes[] = {
    {footprint_cells, 0, 0x00},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x02},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x03},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x02},  {footprint_cells, 3, 0x00},
    {footprint_cells, 0, 0x00},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x01},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x02},  {footprint_cells, 7, 0x00},
    {footprint_cells, 8, 0x01},  {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x03},
    {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x02}, {footprint_cells, 13, 0x00},
    {footprint_cells, 14, 0x01}, {footprint_cells, 15, 0x00}, {footprint_cells, 16, 0x02},
    {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x03}, {footprint_cells, 19, 0x00},
    {footprint_cells, 20, 0x03}, {footprint_cells, 21, 0x00}, {footprint_cells, 22, 0x01},
    {footprint_cells, 23, 0x00}, {footprint_cells, 24, 0x03}, {footprint_cells, 25, 0x00},
    {footprint_cells, 26, 0x02}, {footprint_cells, 27, 0x00}, {footprint_cells, 28, 0x03},
    {footprint_cells, 29, 0x00}, {footprint_cells, 30, 0x03}, {footprint_cells, 31, 0x00},
    {footprint_cells, 0, 0x00},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x08},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x00},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x03},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x02},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},  {footprint_cells, 3, 0x00},
    {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x02},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x00},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x00},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x00},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},  {footprint_cells, 3, 0x00},
    {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x01},
    {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x01},  {footprint_cells, 5, 0x00},
    {footprint_cells, 6, 0x02},  {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x01},
    {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x03}, {footprint_cells, 11, 0x00},
    {footprint_cells, 12, 0x02}, {footprint_cells, 13, 0x00}, {footprint_cells, 14, 0x01},
    {footprint_cells, 15, 0x00}, {footprint_cells, 16, 0x02}, {footprint_cells, 17, 0x00},
    {footprint_cells, 18, 0x03}, {footprint_cells, 19, 0x00}, {footprint_cells, 20, 0x03},
    {footprint_cells, 21, 0x00}, {footprint_cells, 22, 0x01}, {footprint_cells, 23, 0x00},
    {footprint_cells, 24, 0x03}, {footprint_cells, 25, 0x00}, {footprint_cells, 26, 0x02},
    {footprint_cells, 27, 0x00}, {footprint_cells, 28, 0x03}, {footprint_cells, 29, 0x00},
    {footprint_cells, 30, 0x03}, {footprint_cells, 31, 0x00}, {footprint_cells, 0, 0x01},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x01},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x02},
    {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x01},  {footprint_cells, 9, 0x00},
    {footprint_cells, 10, 0x03}, {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x02},
    {footprint_cells, 13, 0x00}, {footprint_cells, 14, 0x01}, {footprint_cells, 15, 0x00},
    {footprint_cells, 16, 0x02}, {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x03},
    {footprint_cells, 19, 0x00}, {footprint_cells, 20, 0x03}, {footprint_cells, 21, 0x00},
    {footprint_cells, 22, 0x01}, {footprint_cells, 23, 0x00}, {footprint_cells, 24, 0x03},
    {footprint_cells, 25, 0x00}, {footprint_cells, 26, 0x02}, {footprint_cells, 27, 0x00},
    {footprint_cells, 28, 0x03}, {footprint_cells, 29, 0x00}, {footprint_cells, 30, 0x03},
    {footprint_cells, 31, 0x00}, {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x03},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x02},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x03},  {footprint_cells, 3, 0x00},
    {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x01},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x05},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x02},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x05},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x03},  {footprint_cells, 7, 0x00},
    {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x03},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x00},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x03},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x09},  {footprint_cells, 3, 0x00},
    {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x05},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x01},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x06},  {footprint_cells, 7, 0x00},
    {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x09},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x03},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x03},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x03},  {footprint_cells, 7, 0x00},
    {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x07},
    {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x01},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x02},  {footprint_cells, 7, 0x00},
    {footprint_cells, 8, 0x02},  {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x01},
    {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x02}, {footprint_cells, 13, 0x00},
    {footprint_cells, 14, 0x03}, {footprint_cells, 15, 0x00}, {footprint_cells, 16, 0x03},
    {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x02}, {footprint_cells, 19, 0x00},
    {footprint_cells, 20, 0x03}, {footprint_cells, 21, 0x00}, {footprint_cells, 22, 0x03},
    {footprint_cells, 23, 0x00}, {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},  {footprint_cells, 0, 0x03},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x05},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x04},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x05},
    {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x05},  {footprint_cells, 9, 0x00},
    {footprint_cells, 10, 0x05}, {footprint_cells, 11, 0x00}, {footprint_cells, 0, 0x06},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x04},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x06},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x05},
    {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x06},  {footprint_cells, 9, 0x00},
    {footprint_cells, 10, 0x06}, {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x07},
    {footprint_cells, 13, 0x00}, {footprint_cells, 14, 0x04}, {footprint_cells, 15, 0x00},
    {footprint_cells, 16, 0x07}, {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x06},
    {footprint_cells, 19, 0x00}, {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x05},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x02},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x07},  {footprint_cells, 7, 0x00},
    {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x01},
    {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x03},  {footprint_cells, 5, 0x00},
    {footprint_cells, 6, 0x03},  {footprint_cells, 7, 0x00},  {footprint_cells, 0, 0x03},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x06},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x04},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x04},
    {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x05},  {footprint_cells, 9, 0x00},
    {footprint_cells, 10, 0x05}, {footprint_cells, 11, 0x00}, {footprint_cells, 0, 0x06},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x02},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x06},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x04},
    {footprint_cells, 7, 0x00},  {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x05},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x03},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x06},  {footprint_cells, 7, 0x00},
    {footprint_cells, 8, 0x03},  {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x07},
    {footprint_cells, 11, 0x00}, {footprint_cells, 0, 0x06},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x07},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x01},  {footprint_cells, 7, 0x00},
    {footprint_cells, 0, 0x01},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x00},
    {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x01},  {footprint_cells, 5, 0x00},
    {footprint_cells, 6, 0x01},  {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x01},
    {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x02}, {footprint_cells, 11, 0x00},
    {footprint_cells, 0, 0x03},  {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x07},
    {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x04},  {footprint_cells, 5, 0x00},
    {footprint_cells, 6, 0x06},  {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x06},
    {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x06}, {footprint_cells, 11, 0x00},
    {footprint_cells, 12, 0x06}, {footprint_cells, 13, 0x00}, {footprint_cells, 14, 0x07},
    {footprint_cells, 15, 0x00}, {footprint_cells, 0, 0x04},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x04},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x04},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x05},  {footprint_cells, 7, 0x00},
    {footprint_cells, 8, 0x04},  {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x06},
    {footprint_cells, 11, 0x00}, {footprint_cells, 0, 0x02},  {footprint_cells, 1, 0x00},
    {footprint_cells, 2, 0x04},  {footprint_cells, 3, 0x00},  {footprint_cells, 4, 0x02},
    {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x05},  {footprint_cells, 7, 0x00},
    {footprint_cells, 8, 0x02},  {footprint_cells, 9, 0x00},  {footprint_cells, 10, 0x06},
    {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x03}, {footprint_cells, 13, 0x00},
    {footprint_cells, 14, 0x03}, {footprint_cells, 15, 0x00}, {footprint_cells, 16, 0x03},
    {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x04}, {footprint_cells, 19, 0x00},
    {footprint_cells, 20, 0x03}, {footprint_cells, 21, 0x00}, {footprint_cells, 22, 0x05},
    {footprint_cells, 23, 0x00}, {footprint_cells, 24, 0x03}, {footprint_cells, 25, 0x00},
    {footprint_cells, 26, 0x06}, {footprint_cells, 27, 0x00}, {footprint_cells, 0, 0x00},
    {footprint_cells, 1, 0x00},  {footprint_cells, 2, 0x01},  {footprint_cells, 3, 0x00},
    {footprint_cells, 4, 0x00},  {footprint_cells, 5, 0x00},  {footprint_cells, 6, 0x02},
    {footprint_cells, 7, 0x00},  {footprint_cells, 8, 0x00},  {footprint_cells, 9, 0x00},
    {footprint_cells, 10, 0x03}, {footprint_cells, 11, 0x00}, {footprint_cells, 12, 0x00},
    {footprint_cells, 13, 0x00}, {footprint_cells, 14, 0x04}, {footprint_cells, 15, 0x00},
    {footprint_cells, 16, 0x01}, {footprint_cells, 17, 0x00}, {footprint_cells, 18, 0x02},
    {footprint_cells, 19, 0x00}, {footprint_cells, 20, 0x01}, {footprint_cells, 21, 0x00},
    {footprint_cells, 22, 0x03}, {footprint_cells, 23, 0x00}, {footprint_cells, 24, 0x01},
    {footprint_cells, 25, 0x00}, {footprint_cells, 26, 0x04}, {footprint_cells, 27, 0x00},
};

enum FootprintCalled : uint8_t { footprint_calls_reserve, footprint_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FootprintCall {
    FootprintCalled called{};
    uint8_t argument_count{};
    FootprintRef arguments[1]{};
    FootprintRef result{};
};

inline constexpr FootprintCall footprint_calls[] = {
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 4}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 8}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 16}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_reserve, 1, {{-1, 32}}, {footprint_cells, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
    {footprint_calls_release, 1, {{footprint_cells, 0}}, {-1, 0}},
};
// End of reference cases hnrshrjjzw.

// The caller provides the full allocation up front. Use the final allocation's
// size for each walk so that exact fits and exhausted stores both matter.
int32_t footprint_capacity(const FootprintCase& c) {
    int32_t capacity = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = footprint_calls[c.first_call + i];
        if (call.called == footprint_calls_reserve)
            capacity = static_cast<int32_t>(call.arguments[0].offset / 4);
    }
    return capacity;
}

uint8_t run_walk(const FootprintCase& c, PlacementCells& cells) {
    const YardGrid yard{c.yard_width, c.yard_height, c.tiles_words};
    return sim_probe_placement(yard, c.origin, c.span, c.other, c.rect, c.mode, c.limit, cells);
}

void check_walk(const FootprintCase& c) {
    uint32_t border[16];
    for (auto& cell : border)
        cell = 0xa5a5a5a5u;
    const int32_t capacity = footprint_capacity(c);
    PlacementCells cells{border, capacity};
    OA_CHECK(run_walk(c, cells) == c.result);
    if (capacity == 0) {
        OA_CHECK(cells.begin == nullptr && cells.end == nullptr && cells.cap == nullptr);
    } else {
        OA_CHECK(cells.begin == border);
        OA_CHECK(cells.cap == border + capacity);
        OA_CHECK(cells.end >= border && cells.end <= border + capacity);
    }

    // A popped cell remains in the store beyond the new end.
    uint8_t expected[64];
    for (auto& byte : expected)
        byte = 0xa5;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = footprint_changes[c.first_change + i];
        OA_CHECK(change.buffer == footprint_cells);
        expected[change.offset] = change.value;
    }
    for (uint32_t i = 0; i < 64; ++i)
        OA_CHECK(static_cast<uint8_t>(border[i / 4] >> (8 * (i % 4))) == expected[i]);
}

#ifndef _WIN32
void expect_abort(const char* text, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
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
    char got[160] = {};
    const ssize_t n = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(n > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void test_probe() {
    for (const auto& c : inside_span_cases)
        OA_CHECK(cell_inside(c.point, c.origin, c.span) == c.result);
    for (const auto& c : footprint_cases)
        check_walk(c);

    // Leave one cell free at the largest perimeter, then try appending again.
    static uint32_t border[131065]{};
    PlacementCells last{border, 131065, border, border + 131063, border + 131065};
    OA_CHECK(run_walk(footprint_cases[0], last) == footprint_cases[0].result);
    OA_CHECK(last.end == border + 131064);
#ifndef _WIN32
    expect_abort("not implemented: placement cells\n", [] {
        PlacementCells full{border, 131065, border, border + 131064, border + 131065};
        run_walk(footprint_cases[0], full);
    });
    expect_abort("not implemented: placement cells\n", [] {
        uint32_t pair[2]{};
        PlacementCells small{pair, 1, pair, pair + 1, pair + 1};
        run_walk(footprint_cases[0], small);
    });
    expect_abort("not implemented: placement cells\n", [] {
        uint32_t one[1]{};
        PlacementCells zero{one, 0};
        run_walk(footprint_cases[0], zero);
    });
    expect_abort("not implemented: placement cells\n", [] {
        PlacementCells absent{nullptr, 1};
        run_walk(footprint_cases[0], absent);
    });
#endif
}

// Reference cases, generated: set rvzkpktphx, 60 cases. Do not edit by hand.
enum ReclaimBuffer : int8_t {
    reclaim_actor,
    reclaim_first,
    reclaim_last,
    reclaim_result_point,
    reclaim_def,
    reclaim_player,
    reclaim_game,
    reclaim_features,
    reclaim_options,
    reclaim_settings,
    reclaim_plots,
    reclaim_words,
    reclaim_los,
    reclaim_anims
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReclaimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReclaimCase {
    const char* name{};
    ReclaimRef unit{};
    ReclaimRef from{};
    ReclaimRef to{};
    ReclaimRef out{};
    int32_t actor_x{};
    int32_t actor_z{};
    ReclaimRef actor_definition{};
    ReclaimRef actor_seat{};
    int32_t first_x{};
    int32_t first_y{};
    int32_t first_z{};
    int32_t last_x{};
    int32_t last_y{};
    int32_t last_z{};
    uint32_t def_caps{};
    ReclaimRef player_los{};
    uint32_t player_pitch{};
    uint32_t player_rows{};
    uint8_t game_periodic{};
    int32_t game_width{};
    int32_t game_height{};
    ReclaimRef game_defs{};
    ReclaimRef game_sight{};
    ReclaimRef game_plots{};
    ReclaimRef game_animations{};
    int32_t game_definition_count{};
    uint32_t features_flags{};
    ReclaimRef options_settings{};
    uint8_t settings_grid{};
    uint16_t plots_anchor{};
    uint16_t plots_second{};
    uint8_t plots_back{};
    uint8_t plots_metal{};
    uint16_t plots_far{};
    uint16_t plots_next_row{};
    uint16_t plots_corner{};
    uint16_t plots_raised{};
    uint8_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t words_bits[10]{};
    uint8_t los_visible[10]{};
    uint8_t anims_first_allow{};
    uint8_t anims_second_allow{};
    ReclaimRef match{};
    ReclaimRef options_ptr{};
    int32_t result{};
    /// Index into reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReclaimCase reclaim_cases[] = {
    {"off map",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     -1048576,
     4,
     0,
     -1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     0,
     0},
    {"no traits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     0u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     6336u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     0,
     0},
    {"resurrect",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     0,
     12},
    {"animate",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     12,
     12},
    {"reclaim needs plot permission",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     128u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     24,
     0},
    {"reclaim",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     24,
     12},
    {"rejected by plot",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     0u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     36,
     0},
    {"missing flag",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     127u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     36,
     0},
    {"flag beside mask",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     1u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     36,
     0},
    {"animate only",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536870912u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     36,
     12},
    {"resurrect only",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     4096u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     48,
     12},
    {"no reclaim",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536875008u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     60,
     0},
    {"different flag",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     193u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     60,
     0},
    {"continuation",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     1048576,
     4,
     0,
     1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     60,
     12},
    {"round midpoint",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     -3,
     0,
     0,
     -4,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     72,
     12},
    {"wrap midpoint",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     2147483647,
     0,
     0,
     2147483644,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     84,
     12},
    {"scan",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     1048576,
     1048576,
     {reclaim_def, 0},
     {reclaim_player, 0},
     -1048576,
     4,
     -1048576,
     1048576,
     6,
     1048576,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     96,
     12},
    {"tie",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     524288,
     524288,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     1048576,
     6,
     1048576,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     108,
     12},
    {"closer on x",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     1048576,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     1048576,
     6,
     1048576,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     120,
     12},
    {"closer on z",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     1048576,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     1048576,
     6,
     1048576,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     132,
     12},
    {"signed key",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     -2146435072,
     (-2147483647 - 1),
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     144,
     12},
    {"empty x",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     -1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     156,
     0},
    {"empty z",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     -1048576,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     156,
     0},
    {"grid last column",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     2u,
     3u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     156,
     12},
    {"grid last row",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     2u,
     3u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     168,
     12},
    {"column out",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     1u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     180,
     0},
    {"row out",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     2u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     180,
     0},
    {"grid visible",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 128u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     180,
     12},
    {"wrong metal",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     192,
     0},
    {"wrapped seat",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     32u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     192,
     12},
    {"other seat",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     1u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     204,
     12},
    {"wrong bit",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     1u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     216,
     0},
    {"top bit",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     15u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32768u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     216,
     12},
    {"empty byte",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     10u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     228,
     0},
    {"column out byte",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     1u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     228,
     0},
    {"row out byte",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     2097152,
     4,
     4194304,
     2097152,
     6,
     4194304,
     2048u,
     {reclaim_los, 0},
     4u,
     2u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     9u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     228,
     0},
    {"whole unit height",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     65536,
     2097152,
     0,
     65536,
     2097152,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     228,
     12},
    {"raised on boundary",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     131072,
     2097152,
     0,
     131072,
     2097152,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     240,
     12},
    {"raised above boundary",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     131072,
     2162688,
     0,
     131072,
     2162688,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     1u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     252,
     12},
    {"flight animation permits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     4096u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     80u,
     32u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     264,
     12},
    {"flight animation denies",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     4096u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     175u,
     223u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     276,
     0},
    {"flight requires trait",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536872960u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     80u,
     32u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     276,
     0},
    {"flight unknown definition",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     4096u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     1,
     2048u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     80u,
     32u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     276,
     0},
    {"wide animation permits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536870912u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     48u,
     64u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     276,
     12},
    {"wide animation denies",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536870912u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     207u,
     191u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     288,
     0},
    {"wide requires trait",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     6144u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     48u,
     64u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     288,
     0},
    {"wide unknown definition",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536870912u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     1,
     4096u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     48u,
     64u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     288,
     0},
    {"reclaim animation permits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     96u,
     16u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     288,
     12},
    {"reclaim animation denies",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     159u,
     239u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     300,
     0},
    {"reclaim requires trait",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536875008u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     96u,
     16u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     300,
     0},
    {"reclaim unknown definition",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     1,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     96u,
     16u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     300,
     0},
    {"animation absent",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1024u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     300,
     12},
    {"anchor denies continuation",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     1048576,
     4,
     0,
     1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     312,
     0},
    {"anchor permits continuation",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     1048576,
     4,
     0,
     1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     96u,
     16u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     312,
     12},
    {"continuation uses first animation",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     1048576,
     4,
     0,
     1048576,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     192u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     0u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     324,
     12},
    {"sentinel",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     6336u,
     {reclaim_settings, 0},
     0u,
     65530u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     336,
     0},
    {"flight denied then wide",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     6336u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     48u,
     64u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     336,
     12},
    {"only low byte permits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     6336u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     96u,
     16u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     1,
     348,
     12},
    {"neither animation nor definition permits",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     536877056u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     6336u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     2048u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     240u,
     128u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     360,
     0},
    {"low byte alone",
     {reclaim_actor, 0},
     {reclaim_first, 0},
     {reclaim_last, 0},
     {reclaim_result_point, 0},
     0,
     0,
     {reclaim_def, 0},
     {reclaim_player, 0},
     0,
     4,
     0,
     0,
     6,
     0,
     2048u,
     {reclaim_los, 0},
     4u,
     4u,
     0u,
     4,
     5,
     {reclaim_features, 0},
     {reclaim_words, 0},
     {reclaim_plots, 0},
     {reclaim_anims, 0},
     2,
     64u,
     {reclaim_settings, 0},
     0u,
     1u,
     65534u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     112u,
     0u,
     {reclaim_game, 0},
     {reclaim_options, 0},
     0,
     360,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReclaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReclaimChange reclaim_changes[] = {
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0xfd},  {reclaim_result_point, 5, 0xff},
    {reclaim_result_point, 6, 0xff},  {reclaim_result_point, 7, 0xff},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0xfe},  {reclaim_result_point, 5, 0xff},
    {reclaim_result_point, 6, 0xff},  {reclaim_result_point, 7, 0xff},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x10}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x10}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x20},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x40}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x00},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x01},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x20}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x00},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x02},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x20}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x00},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x02},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x21}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x10},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
    {reclaim_result_point, 0, 0x00},  {reclaim_result_point, 1, 0x00},
    {reclaim_result_point, 2, 0x00},  {reclaim_result_point, 3, 0x00},
    {reclaim_result_point, 4, 0x05},  {reclaim_result_point, 5, 0x00},
    {reclaim_result_point, 6, 0x00},  {reclaim_result_point, 7, 0x00},
    {reclaim_result_point, 8, 0x00},  {reclaim_result_point, 9, 0x00},
    {reclaim_result_point, 10, 0x00}, {reclaim_result_point, 11, 0x00},
};
// End of reference cases rvzkpktphx.

// Reference cases, generated: set qpqrwwvnmr, 19 cases. Do not edit by hand.
enum IssueBuffer : int8_t {
    issue_window,
    issue_units,
    issue_position,
    issue_definition,
    issue_player,
    issue_game,
    issue_words,
    issue_feature,
    issue_cell,
    issue_options,
    issue_mode,
    issue_scripts,
    issue_names
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IssueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IssueCase {
    const char* name{};
    IssueRef span{};
    uint32_t squad{};
    uint32_t command{};
    int32_t drop_gate{};
    IssueRef target{};
    IssueRef point{};
    int32_t count{};
    int32_t extra{};
    IssueRef window_first{};
    IssueRef window_last{};
    uint32_t units_motion{};
    uint32_t units_squad0{};
    uint32_t units_flags0{};
    IssueRef units_def0{};
    IssueRef units_seat0{};
    uint32_t units_squad1{};
    uint32_t units_flags1{};
    IssueRef units_def1{};
    IssueRef units_seat1{};
    uint32_t units_squad2{};
    uint32_t units_flags2{};
    IssueRef units_def2{};
    IssueRef units_seat2{};
    uint32_t units_squad3{};
    uint32_t units_flags3{};
    IssueRef units_def3{};
    IssueRef units_seat3{};
    uint32_t units_squad4{};
    uint32_t units_flags4{};
    IssueRef units_def4{};
    IssueRef units_seat4{};
    int32_t position_coords[3]{};
    uint32_t definition_flags{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint32_t player_pitch{};
    uint32_t player_rows{};
    int32_t game_width{};
    int32_t game_height{};
    IssueRef game_plots{};
    int32_t game_feature_count{};
    IssueRef game_features{};
    IssueRef game_sight{};
    uint16_t words_sight{};
    uint32_t feature_flags{};
    uint16_t cell_marks{};
    IssueRef options_click{};
    uint8_t mode_assist{};
    IssueRef scripts_name0{};
    uint32_t scripts_marks0{};
    IssueRef scripts_name1{};
    uint32_t scripts_marks1{};
    IssueRef scripts_name2{};
    uint32_t scripts_marks2{};
    IssueRef scripts_name3{};
    uint32_t scripts_marks3{};
    IssueRef scripts_name4{};
    uint32_t scripts_marks4{};
    uint8_t names_text[33]{};
    IssueRef match{};
    IssueRef options_ptr{};
    IssueRef first_script{};
    IssueRef script_end{};
    /// Index into issue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into issue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr IssueCase issue_cases[] = {
    {"invalid command",
     {issue_window, 0},
     4u,
     1898066756u,
     0,
     {-1, 0},
     {-1, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 624},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     0,
     0,
     0,
     0},
    {"filter",
     {issue_window, 0},
     4u,
     1898066698u,
     45,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     0u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16781312u,
     {issue_definition, 0},
     {issue_player, 0},
     5u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     0,
     0,
     0,
     2},
    {"all members",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     0,
     0,
     2,
     5},
    {"shrink",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     0,
     2,
     7,
     1},
    {"grow",
     {issue_window, 0},
     4u,
     1898066690u,
     0,
     {-1, 0},
     {-1, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     1u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     2,
     2,
     8,
     3},
    {"empty",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 312},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     11,
     0},
    {"subrange",
     {issue_window, 0},
     4u,
     1898066698u,
     1,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 624},
     {issue_units, 936},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     11,
     2},
    {"target only",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {-1, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     13,
     1},
    {"point only",
     {issue_window, 0},
     4u,
     1898066690u,
     0,
     {-1, 0},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     14,
     1},
    {"target dead",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     0u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     0},
    {"target held",
     {issue_window, 0},
     4u,
     1898066698u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16781312u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     0},
    {"cannot move",
     {issue_window, 0},
     4u,
     1898066690u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 1248},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     0u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     0},
    {"script absent",
     {issue_window, 0},
     4u,
     1898066697u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     128u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     0},
    {"assist refuses builder",
     {issue_window, 0},
     4u,
     1898066689u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     1u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777248u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     1u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     0},
    {"assist moves",
     {issue_window, 0},
     4u,
     1898066689u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     1u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     1u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     15,
     1},
    {"marked plot",
     {issue_window, 0},
     4u,
     1898066690u,
     0,
     {issue_units, 312},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     1u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     256u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     8192u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     16,
     1},
    {"hidden reclaim",
     {issue_window, 0},
     4u,
     1898066700u,
     0,
     {-1, 0},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     2048u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     0u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     17,
     0},
    {"visible reclaim",
     {issue_window, 0},
     4u,
     1898066700u,
     0,
     {-1, 0},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     2048u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     1u,
     64u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     17,
     1},
    {"forbidden reclaim",
     {issue_window, 0},
     4u,
     1898066700u,
     0,
     {-1, 0},
     {issue_position, 0},
     -55,
     1432778632,
     {issue_units, 0},
     {issue_units, 0},
     0u,
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     4u,
     16777216u,
     {issue_definition, 0},
     {issue_player, 0},
     {2, -5, 8},
     2048u,
     1u,
     1u,
     1u,
     1u,
     1,
     1,
     {issue_cell, 0},
     1,
     {issue_feature, 0},
     {issue_words, 0},
     1u,
     0u,
     0u,
     {issue_mode, 0},
     0u,
     {issue_names, 0},
     1536u,
     {issue_names, 2},
     1536u,
     {issue_names, 14},
     1536u,
     {issue_names, 20},
     1536u,
     {issue_names, 28},
     1536u,
     {65u, 0u,  77u, 79u, 86u, 69u, 95u, 71u, 82u, 79u, 85u, 78u, 68u, 0u,  81u, 77u, 79u,
      86u, 69u, 0u,  82u, 69u, 67u, 76u, 65u, 73u, 77u, 0u,  83u, 84u, 79u, 80u, 0u},
     {issue_game, 0},
     {issue_options, 0},
     {issue_scripts, 0},
     {issue_scripts, 125},
     4,
     0,
     18,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IssueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr IssueChange issue_changes[] = {
    {issue_window, 120, 0x00},
    {issue_window, 121, 0x11},
    {issue_window, 120, 0x70},
    {issue_window, 121, 0x13},
};

enum IssueCalled : uint8_t { issue_calls_queue };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IssueCall {
    IssueCalled called{};
    uint8_t argument_count{};
    IssueRef arguments[11]{};
    IssueRef result{};
};

inline constexpr IssueCall issue_calls[] = {
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 45},
      {issue_units, 312},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 45},
      {issue_units, 1248},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 0},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 312},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 624},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 936},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 1248},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 0},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{-1, 1},
      {-1, 0},
      {issue_units, 0},
      {-1, 0},
      {-1, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{-1, 2},
      {-1, 0},
      {issue_units, 312},
      {-1, 0},
      {-1, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{-1, 2},
      {-1, 0},
      {issue_units, 624},
      {-1, 0},
      {-1, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 1},
      {issue_units, 624},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 1},
      {issue_units, 936},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 260},
      {-1, 0},
      {issue_units, 0},
      {issue_units, 312},
      {-1, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{-1, 2},
      {-1, 0},
      {issue_units, 0},
      {-1, 0},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 257},
      {-1, 0},
      {issue_units, 0},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{issue_units, 257},
      {-1, 0},
      {issue_units, 0},
      {issue_units, 312},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {issue_calls_queue,
     11,
     {{-1, 3},
      {-1, 0},
      {issue_units, 0},
      {-1, 0},
      {issue_position, 0},
      {-1, 4294967241},
      {-1, 1432778632},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
};
// End of reference cases qpqrwwvnmr.

void test_reclaim(const ReclaimCase& c) {
    static KingdomsGame game{};
    game.feature_def_count = c.game_definition_count;
    game.periodic_seat = c.game_periodic;
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    KingdomsUnit unit{};
    unit.pos_x = c.actor_x;
    unit.pos_z = c.actor_z;
    KingdomsPlayer seat{};
    seat.los_pitch = c.player_pitch;
    seat.los_rows = c.player_rows;
    KingdomsMatchSettings settings{};
    settings.los_on = c.settings_grid;
    KingdomsUnitDef def{};
    def.capability_flags = c.def_caps;
    sim::features::FeatureAnimation animations[2]{};
    animations[0].allow = c.anims_first_allow;
    animations[1].allow = c.anims_second_allow;
    KingdomsFeature features[2]{};
    features[1].flags = c.features_flags;
    map::MapPlot plots[20]{};
    plots[0].feature = c.plots_anchor;
    plots[0].back_z = c.plots_slot;
    plots[0].marks = c.plots_marks;
    plots[1].feature = c.plots_second;
    plots[1].back_x = c.plots_back;
    plots[4].feature = c.plots_next_row;
    plots[5].feature = c.plots_corner;
    plots[8].feature = c.plots_raised;
    plots[18].feature = c.plots_far;
    plots[18].metal = c.plots_metal;
    const map::CellPoint from{c.first_x, c.first_y, c.first_z};
    const map::CellPoint to{c.last_x, c.last_y, c.last_z};
    map::CellPoint out{0x5a5a5a5a, 0x5a5a5a5a, 0x5a5a5a5a};
    uint8_t expected[12]{};
    std::memcpy(expected, &out, sizeof expected);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = reclaim_changes[c.first_change + i];
        OA_CHECK(change.buffer == reclaim_result_point);
        expected[change.offset] = change.value;
    }
    const int32_t result = nearest_reclaim_point(
        unit,
        def,
        seat,
        c.los_visible,
        c.words_bits,
        features,
        animations,
        game,
        plots,
        settings,
        from,
        to,
        out
    );
    OA_CHECK(result == c.result);
    OA_CHECK(std::memcmp(&out, expected, sizeof expected) == 0);
}

struct IssueQueue {
    const IssueCase& sample;
    KingdomsUnit* units{};
    const KingdomsGame& game;
    map::UnitWindow window{};
    OrderPoint point{};
    ScriptKind scripts[5]{};
    KingdomsPlayer player{};
    KingdomsUnitDef definition{};
    KingdomsFeature feature{};
    uint32_t next{};
    uint32_t end{};
    uint32_t drops{};

    KingdomsUnit* resolve(IssueRef ref) const {
        if (ref.buffer == -1)
            return nullptr;
        OA_CHECK(ref.buffer == issue_units);
        return units + ref.offset / 312;
    }

    static uint8_t script_index(void* context, const char* name) {
        const auto& fixture = *static_cast<IssueQueue*>(context);
        const auto& names = fixture.sample.names_text;
        const auto length = std::strlen(name) + 1;
        for (uint8_t i = 0; i < 5; ++i) {
            const uint32_t offset = fixture.scripts[i].name;
            if (offset + length <= sizeof(names) && std::memcmp(names + offset, name, length) == 0)
                return i;
        }
        return 0;
    }

    // The queue reads only the low byte of its first argument.
    static const ScriptKind* script_at(void* context, uint8_t kind) {
        auto& fixture = *static_cast<IssueQueue*>(context);
        OA_CHECK(fixture.next < fixture.end);
        if (fixture.next < fixture.end) {
            const IssueCall& call = issue_calls[fixture.next++];
            OA_CHECK(call.called == issue_calls_queue && call.argument_count == 11);
            OA_CHECK(static_cast<uint8_t>(call.arguments[0].offset) == kind);
        }

        // Queuing the first order can change the last unit of the live window.
        const auto& c = fixture.sample;
        if (c.change_count != 0 && fixture.next == c.first_call + 1) {
            OA_CHECK(c.change_count == 2);
            const auto& low = issue_changes[c.first_change];
            const auto& high = issue_changes[c.first_change + 1];
            OA_CHECK(low.buffer == issue_window && high.buffer == issue_window);
            OA_CHECK(low.offset == 120 && high.offset == 121);
            const uint32_t last = (static_cast<uint32_t>(high.value) << 8) | low.value;
            const uint32_t offset = last - fixture.game.unit_array_begin;
            OA_CHECK(offset % 312 == 0 && offset / 312 < 5);
            if (offset % 312 == 0 && offset / 312 < 5)
                fixture.window.end = fixture.units + offset / 312;
        }
        OA_CHECK(kind < 5);
        return &fixture.scripts[kind < 5 ? kind : 0];
    }

    static void drop(void* context, KingdomsUnit& unit, int32_t flag) {
        auto& fixture = *static_cast<IssueQueue*>(context);
        if (fixture.next > fixture.sample.first_call) {
            const auto& call = issue_calls[fixture.next - 1];
            OA_CHECK(fixture.resolve(call.arguments[2]) == &unit);
        }
        OA_CHECK(flag == 0);
        ++fixture.drops;
    }
};

void test_issue(const IssueCase& c) {
    static KingdomsGame game{};
    game.unit_array_begin = 0x1100;
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    game.feature_def_count = c.game_feature_count;
    KingdomsUnit units[5]{};
    const uint32_t squads[] = {
        c.units_squad0, c.units_squad1, c.units_squad2, c.units_squad3, c.units_squad4
    };
    const uint32_t flags[] = {
        c.units_flags0, c.units_flags1, c.units_flags2, c.units_flags3, c.units_flags4
    };
    const IssueRef definitions[] = {
        c.units_def0, c.units_def1, c.units_def2, c.units_def3, c.units_def4
    };
    const IssueRef seats[] = {
        c.units_seat0, c.units_seat1, c.units_seat2, c.units_seat3, c.units_seat4
    };
    const IssueRef names[] = {
        c.scripts_name0, c.scripts_name1, c.scripts_name2, c.scripts_name3, c.scripts_name4
    };
    const uint32_t marks[] = {
        c.scripts_marks0, c.scripts_marks1, c.scripts_marks2, c.scripts_marks3, c.scripts_marks4
    };
    IssueQueue fixture{c, units, game};
    for (int i = 0; i < 5; ++i) {
        units[i].squad_index = squads[i];
        units[i].flags = flags[i];
        units[i].def = definitions[i].buffer;
        units[i].seat = seats[i].buffer;
        OA_CHECK(names[i].buffer == issue_names);
        fixture.scripts[i].name = static_cast<uint32_t>(names[i].offset);
        fixture.scripts[i].marks = marks[i];
    }
    units[0].motion = c.units_motion;
    fixture.window = {fixture.resolve(c.window_first), fixture.resolve(c.window_last)};
    fixture.point = {c.position_coords[0], c.position_coords[1], c.position_coords[2]};
    fixture.definition.capability_flags = c.definition_flags;
    fixture.feature.flags = c.feature_flags;
    fixture.player.occupied = c.player_occupied;
    fixture.player.status = c.player_status;
    fixture.player.los_pitch = c.player_pitch;
    fixture.player.los_rows = c.player_rows;
    fixture.next = c.first_call;
    fixture.end = c.first_call + c.call_count;
    map::MapPlot plots[1]{};
    plots[0].marks = c.cell_marks;
    const OrderChoiceView view{&c.words_sight, &fixture.feature, plots};
    OrderChoiceHooks choice{};
    choice.context = &fixture;
    choice.script_index = IssueQueue::script_index;
    choice.seat_of = [](void* context, const KingdomsUnit& unit) {
        OA_CHECK(unit.seat == issue_player);
        return &static_cast<IssueQueue*>(context)->player;
    };
    choice.definition_of = [](void* context, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        OA_CHECK(unit.def == issue_definition);
        return &static_cast<IssueQueue*>(context)->definition;
    };
    choice.feature_can_reclaim = [](void* context, const map::MapPlot* plot) {
        auto& state = *static_cast<IssueQueue*>(context);
        return static_cast<uint32_t>(
            feature_low_byte_mark(plot, state.game, &state.feature, nullptr)
        );
    };
    KingdomsOrder orders[6]{};
    uint8_t used[6]{};
    OrderStore store{orders, used, 6, 0};
    OrderQueueEnv env{};
    env.units = units;
    env.unit_count = 5;
    env.game = &game;
    env.orders = &store;
    env.choice_hooks = &choice;
    env.choice_view = &view;
    env.assist_mode = c.mode_assist;
    env.hooks.context = &fixture;
    env.hooks.script_at = IssueQueue::script_at;
    env.hooks.drop_marked_orders = IssueQueue::drop;
    env.hooks.player_from_ref = [](void* context, oa_ref32 seat) {
        OA_CHECK(seat == issue_player);
        return &static_cast<IssueQueue*>(context)->player;
    };
    SquadIssue issue{
        c.command,
        c.drop_gate,
        fixture.resolve(c.target),
        c.point.buffer == issue_position ? &fixture.point : nullptr,
        c.count,
        c.extra
    };
    issue_squad_order(fixture.window, c.squad, issue, env);
    OA_CHECK(fixture.next == fixture.end);
    uint32_t queued = 0;
    uint32_t drops = 0;
    for (uint32_t i = c.first_call; i < fixture.end; ++i) {
        const auto& call = issue_calls[i];
        if (call.called != issue_calls_queue)
            continue;
        const auto& args = call.arguments;
        const auto& order = orders[++queued];
        OA_CHECK(order.kind == static_cast<uint8_t>(args[0].offset));
        if (args[1].offset == 0)
            ++drops;
        OA_CHECK(fixture.resolve(args[2])->node_list == queued);
        OA_CHECK(order.bound == game.unit_array_begin + args[2].offset);
        OA_CHECK(
            order.target ==
            (args[3].buffer == issue_units ? game.unit_array_begin + args[3].offset : 0)
        );
        const bool placed = args[4].buffer == issue_position;
        OA_CHECK(order.pos_x == (placed ? fixture.point.x : 0));
        OA_CHECK(order.pos_y == (placed ? fixture.point.y : 0));
        OA_CHECK(order.pos_z == (placed ? fixture.point.z : 0));
        OA_CHECK(order.count == static_cast<int32_t>(args[5].offset));
        OA_CHECK(order.extra == static_cast<int32_t>(args[6].offset));
        OA_CHECK(((order.marks & 0x1000u) != 0) == (args[7].offset == 0));
        OA_CHECK(((order.marks & 0x800000u) != 0) == (args[8].offset != 0));
        OA_CHECK(order.span_a == args[9].offset && order.span_d == args[10].offset);
    }
    OA_CHECK(queued == store.cursor);
    OA_CHECK(drops == fixture.drops);
}

void test_map() {
    for (const auto& sample : reclaim_cases)
        test_reclaim(sample);
    for (const auto& sample : issue_cases)
        test_issue(sample);
}

using SlotReader = int32_t (*)(const KingdomsPlayer*, int32_t, const SquadSlot*);
static_assert(std::is_same_v<decltype(&sim_slot_occupied), SlotReader>);
static_assert(std::is_same_v<decltype(&sim_ground_listed), SlotReader>);
static_assert(std::is_same_v<decltype(&sim_ground_listed_footprint), SlotReader>);

// Reference cases, generated: set gjqzwvvmyp, 8 cases. Do not edit by hand.
enum SetWatchedBuffer : int8_t { set_watched_seat, set_watched_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetWatchedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetWatchedCase {
    SetWatchedRef player{};
    int32_t slot{};
    int32_t value{};
    SetWatchedRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t slots_dirty{};
    /// Index into set_watched_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetWatchedCase set_watched_cases[] = {
    {{set_watched_seat, 0},
     1,
     -456,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     0,
     4},
    {{set_watched_seat, 0},
     99,
     153,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     4,
     5},
    {{set_watched_seat, 0},
     100,
     -456,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     9,
     0},
    {{set_watched_seat, 0},
     0,
     -456,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     9,
     0},
    {{set_watched_seat, 0},
     -1,
     -456,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     9,
     0},
    {{-1, 0},
     1,
     -456,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     9,
     0},
    {{set_watched_seat, 0}, 1, -456, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 17, 9, 0},
    {{set_watched_seat, 0},
     1,
     -12345678,
     {set_watched_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     17,
     9,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetWatchedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetWatchedChange set_watched_changes[] = {
    {set_watched_slots, 204, 0x38},
    {set_watched_slots, 205, 0xfe},
    {set_watched_slots, 206, 0xff},
    {set_watched_slots, 372, 0x01},
    {set_watched_slots, 19412, 0x99},
    {set_watched_slots, 19413, 0x00},
    {set_watched_slots, 19414, 0x00},
    {set_watched_slots, 19415, 0x00},
    {set_watched_slots, 19580, 0x01},
};

// End of reference cases gjqzwvvmyp.
// Reference cases, generated: set mprxtvpqrn, 7 cases. Do not edit by hand.
enum SlotOccupiedBuffer : int8_t { slot_occupied_seat, slot_occupied_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotOccupiedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SlotOccupiedCase {
    SlotOccupiedRef player{};
    int32_t slot{};
    SlotOccupiedRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline constexpr SlotOccupiedCase slot_occupied_cases[] = {
    {{slot_occupied_seat, 0},
     1,
     {slot_occupied_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     -12345678},
    {{slot_occupied_seat, 0},
     99,
     {slot_occupied_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     305419879},
    {{slot_occupied_seat, 0},
     100,
     {slot_occupied_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{slot_occupied_seat, 0},
     0,
     {slot_occupied_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{slot_occupied_seat, 0},
     -1,
     {slot_occupied_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{-1, 0}, 1, {slot_occupied_slots, 0}, 305419780, -12345678, 305419879, 305419880, 0},
    {{slot_occupied_seat, 0}, 1, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 0},
};

// End of reference cases mprxtvpqrn.
// Reference cases, generated: set nqyypmjgyp, 7 cases. Do not edit by hand.
enum SetGroundRosterBuffer : int8_t { set_ground_roster_seat, set_ground_roster_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundRosterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundRosterCase {
    SetGroundRosterRef player{};
    int32_t slot{};
    int32_t value{};
    SetGroundRosterRef seat_squads{};
    /// Index into set_ground_roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundRosterCase set_ground_roster_cases[] = {
    {{set_ground_roster_seat, 0}, 1, -456, {set_ground_roster_slots, 0}, 0, 4},
    {{set_ground_roster_seat, 0}, 99, 153, {set_ground_roster_slots, 0}, 4, 1},
    {{set_ground_roster_seat, 0}, 100, -456, {set_ground_roster_slots, 0}, 5, 0},
    {{set_ground_roster_seat, 0}, 0, -456, {set_ground_roster_slots, 0}, 5, 0},
    {{set_ground_roster_seat, 0}, -1, -456, {set_ground_roster_slots, 0}, 5, 0},
    {{-1, 0}, 1, -456, {set_ground_roster_slots, 0}, 5, 0},
    {{set_ground_roster_seat, 0}, 1, -456, {-1, 0}, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundRosterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundRosterChange set_ground_roster_changes[] = {
    {set_ground_roster_slots, 244, 0x38},
    {set_ground_roster_slots, 245, 0xfe},
    {set_ground_roster_slots, 246, 0xff},
    {set_ground_roster_slots, 247, 0xff},
    {set_ground_roster_slots, 19452, 0x99},
};

// End of reference cases nqyypmjgyp.
// Reference cases, generated: set pvvmjnpjst, 7 cases. Do not edit by hand.
enum GroundRosterBuffer : int8_t { ground_roster_seat, ground_roster_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRosterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundRosterCase {
    GroundRosterRef player{};
    int32_t slot{};
    GroundRosterRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline constexpr GroundRosterCase ground_roster_cases[] = {
    {{ground_roster_seat, 0},
     1,
     {ground_roster_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     -12345678},
    {{ground_roster_seat, 0},
     99,
     {ground_roster_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     305419879},
    {{ground_roster_seat, 0},
     100,
     {ground_roster_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_roster_seat, 0},
     0,
     {ground_roster_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_roster_seat, 0},
     -1,
     {ground_roster_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{-1, 0}, 1, {ground_roster_slots, 0}, 305419780, -12345678, 305419879, 305419880, 0},
    {{ground_roster_seat, 0}, 1, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 0},
};

// End of reference cases pvvmjnpjst.
// Reference cases, generated: set pgrpwvwryp, 7 cases. Do not edit by hand.
enum SetGroundListedBuffer : int8_t { set_ground_listed_seat, set_ground_listed_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundListedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundListedCase {
    SetGroundListedRef player{};
    int32_t slot{};
    int32_t value{};
    SetGroundListedRef seat_squads{};
    /// Index into set_ground_listed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundListedCase set_ground_listed_cases[] = {
    {{set_ground_listed_seat, 0}, 1, -456, {set_ground_listed_slots, 0}, 0, 4},
    {{set_ground_listed_seat, 0}, 99, 153, {set_ground_listed_slots, 0}, 4, 1},
    {{set_ground_listed_seat, 0}, 100, -456, {set_ground_listed_slots, 0}, 5, 0},
    {{set_ground_listed_seat, 0}, 0, -456, {set_ground_listed_slots, 0}, 5, 0},
    {{set_ground_listed_seat, 0}, -1, -456, {set_ground_listed_slots, 0}, 5, 0},
    {{-1, 0}, 1, -456, {set_ground_listed_slots, 0}, 5, 0},
    {{set_ground_listed_seat, 0}, 1, -456, {-1, 0}, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundListedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundListedChange set_ground_listed_changes[] = {
    {set_ground_listed_slots, 248, 0x38},
    {set_ground_listed_slots, 249, 0xfe},
    {set_ground_listed_slots, 250, 0xff},
    {set_ground_listed_slots, 251, 0xff},
    {set_ground_listed_slots, 19456, 0x99},
};

// End of reference cases pgrpwvwryp.
// Reference cases, generated: set zppqkvvspk, 7 cases. Do not edit by hand.
enum GroundListedBuffer : int8_t { ground_listed_seat, ground_listed_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundListedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundListedCase {
    GroundListedRef player{};
    int32_t slot{};
    GroundListedRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline constexpr GroundListedCase ground_listed_cases[] = {
    {{ground_listed_seat, 0},
     1,
     {ground_listed_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     -12345678},
    {{ground_listed_seat, 0},
     99,
     {ground_listed_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     305419879},
    {{ground_listed_seat, 0},
     100,
     {ground_listed_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_listed_seat, 0},
     0,
     {ground_listed_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_listed_seat, 0},
     -1,
     {ground_listed_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{-1, 0}, 1, {ground_listed_slots, 0}, 305419780, -12345678, 305419879, 305419880, 0},
    {{ground_listed_seat, 0}, 1, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 0},
};

// End of reference cases zppqkvvspk.
// Reference cases, generated: set tsqjppmkhx, 7 cases. Do not edit by hand.
enum SetGroundRosterFootprintBuffer : int8_t {
    set_ground_roster_footprint_seat,
    set_ground_roster_footprint_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundRosterFootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundRosterFootprintCase {
    SetGroundRosterFootprintRef player{};
    int32_t slot{};
    int32_t value{};
    SetGroundRosterFootprintRef seat_squads{};
    /// Index into set_ground_roster_footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundRosterFootprintCase set_ground_roster_footprint_cases[] = {
    {{set_ground_roster_footprint_seat, 0}, 1, -456, {set_ground_roster_footprint_slots, 0}, 0, 4},
    {{set_ground_roster_footprint_seat, 0}, 99, 153, {set_ground_roster_footprint_slots, 0}, 4, 1},
    {{set_ground_roster_footprint_seat, 0},
     100,
     -456,
     {set_ground_roster_footprint_slots, 0},
     5,
     0},
    {{set_ground_roster_footprint_seat, 0}, 0, -456, {set_ground_roster_footprint_slots, 0}, 5, 0},
    {{set_ground_roster_footprint_seat, 0}, -1, -456, {set_ground_roster_footprint_slots, 0}, 5, 0},
    {{-1, 0}, 1, -456, {set_ground_roster_footprint_slots, 0}, 5, 0},
    {{set_ground_roster_footprint_seat, 0}, 1, -456, {-1, 0}, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundRosterFootprintChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundRosterFootprintChange set_ground_roster_footprint_changes[] = {
    {set_ground_roster_footprint_slots, 252, 0x38},
    {set_ground_roster_footprint_slots, 253, 0xfe},
    {set_ground_roster_footprint_slots, 254, 0xff},
    {set_ground_roster_footprint_slots, 255, 0xff},
    {set_ground_roster_footprint_slots, 19460, 0x99},
};

// End of reference cases tsqjppmkhx.
// Reference cases, generated: set jghnhzxzzg, 7 cases. Do not edit by hand.
enum GroundRosterFootprintBuffer : int8_t {
    ground_roster_footprint_seat,
    ground_roster_footprint_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRosterFootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundRosterFootprintCase {
    GroundRosterFootprintRef player{};
    int32_t slot{};
    GroundRosterFootprintRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline constexpr GroundRosterFootprintCase ground_roster_footprint_cases[] = {
    {{ground_roster_footprint_seat, 0},
     1,
     {ground_roster_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     -12345678},
    {{ground_roster_footprint_seat, 0},
     99,
     {ground_roster_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     305419879},
    {{ground_roster_footprint_seat, 0},
     100,
     {ground_roster_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_roster_footprint_seat, 0},
     0,
     {ground_roster_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_roster_footprint_seat, 0},
     -1,
     {ground_roster_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{-1, 0}, 1, {ground_roster_footprint_slots, 0}, 305419780, -12345678, 305419879, 305419880, 0},
    {{ground_roster_footprint_seat, 0}, 1, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 0},
};

// End of reference cases jghnhzxzzg.
// Reference cases, generated: set wmhjvpwmyj, 7 cases. Do not edit by hand.
enum SetGroundListedFootprintBuffer : int8_t {
    set_ground_listed_footprint_seat,
    set_ground_listed_footprint_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundListedFootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundListedFootprintCase {
    SetGroundListedFootprintRef player{};
    int32_t slot{};
    int32_t value{};
    SetGroundListedFootprintRef seat_squads{};
    /// Index into set_ground_listed_footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundListedFootprintCase set_ground_listed_footprint_cases[] = {
    {{set_ground_listed_footprint_seat, 0}, 1, -456, {set_ground_listed_footprint_slots, 0}, 0, 4},
    {{set_ground_listed_footprint_seat, 0}, 99, 153, {set_ground_listed_footprint_slots, 0}, 4, 1},
    {{set_ground_listed_footprint_seat, 0},
     100,
     -456,
     {set_ground_listed_footprint_slots, 0},
     5,
     0},
    {{set_ground_listed_footprint_seat, 0}, 0, -456, {set_ground_listed_footprint_slots, 0}, 5, 0},
    {{set_ground_listed_footprint_seat, 0}, -1, -456, {set_ground_listed_footprint_slots, 0}, 5, 0},
    {{-1, 0}, 1, -456, {set_ground_listed_footprint_slots, 0}, 5, 0},
    {{set_ground_listed_footprint_seat, 0}, 1, -456, {-1, 0}, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundListedFootprintChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundListedFootprintChange set_ground_listed_footprint_changes[] = {
    {set_ground_listed_footprint_slots, 256, 0x38},
    {set_ground_listed_footprint_slots, 257, 0xfe},
    {set_ground_listed_footprint_slots, 258, 0xff},
    {set_ground_listed_footprint_slots, 259, 0xff},
    {set_ground_listed_footprint_slots, 19464, 0x99},
};

// End of reference cases wmhjvpwmyj.
// Reference cases, generated: set kgnhghzywk, 7 cases. Do not edit by hand.
enum GroundListedFootprintBuffer : int8_t {
    ground_listed_footprint_seat,
    ground_listed_footprint_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundListedFootprintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroundListedFootprintCase {
    GroundListedFootprintRef player{};
    int32_t slot{};
    GroundListedFootprintRef seat_squads{};
    int32_t slots_row0{};
    int32_t slots_row1{};
    int32_t slots_row99{};
    int32_t slots_row100{};
    int32_t result{};
};

inline constexpr GroundListedFootprintCase ground_listed_footprint_cases[] = {
    {{ground_listed_footprint_seat, 0},
     1,
     {ground_listed_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     -12345678},
    {{ground_listed_footprint_seat, 0},
     99,
     {ground_listed_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     305419879},
    {{ground_listed_footprint_seat, 0},
     100,
     {ground_listed_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_listed_footprint_seat, 0},
     0,
     {ground_listed_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{ground_listed_footprint_seat, 0},
     -1,
     {ground_listed_footprint_slots, 0},
     305419780,
     -12345678,
     305419879,
     305419880,
     0},
    {{-1, 0}, 1, {ground_listed_footprint_slots, 0}, 305419780, -12345678, 305419879, 305419880, 0},
    {{ground_listed_footprint_seat, 0}, 1, {-1, 0}, 305419780, -12345678, 305419879, 305419880, 0},
};

// End of reference cases kgnhghzywk.
// Reference cases, generated: set zkppnggtgg, 7 cases. Do not edit by hand.
enum SetGroundRosterAverageBuffer : int8_t {
    set_ground_roster_average_seat,
    set_ground_roster_average_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundRosterAverageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundRosterAverageCase {
    SetGroundRosterAverageRef player{};
    int32_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    SetGroundRosterAverageRef seat_squads{};
    /// Index into set_ground_roster_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundRosterAverageCase set_ground_roster_average_cases[] = {
    {{set_ground_roster_average_seat, 0},
     1,
     14,
     -321,
     88888,
     {set_ground_roster_average_slots, 0},
     0,
     8},
    {{set_ground_roster_average_seat, 0},
     99,
     14,
     -321,
     88888,
     {set_ground_roster_average_slots, 0},
     8,
     8},
    {{set_ground_roster_average_seat, 0},
     100,
     14,
     -321,
     88888,
     {set_ground_roster_average_slots, 0},
     16,
     0},
    {{set_ground_roster_average_seat, 0},
     0,
     14,
     -321,
     88888,
     {set_ground_roster_average_slots, 0},
     16,
     0},
    {{set_ground_roster_average_seat, 0},
     -1,
     14,
     -321,
     88888,
     {set_ground_roster_average_slots, 0},
     16,
     0},
    {{-1, 0}, 1, 14, -321, 88888, {set_ground_roster_average_slots, 0}, 16, 0},
    {{set_ground_roster_average_seat, 0}, 1, 14, -321, 88888, {-1, 0}, 16, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundRosterAverageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundRosterAverageChange set_ground_roster_average_changes[] = {
    {set_ground_roster_average_slots, 260, 0x0e},
    {set_ground_roster_average_slots, 264, 0xbf},
    {set_ground_roster_average_slots, 265, 0xfe},
    {set_ground_roster_average_slots, 266, 0xff},
    {set_ground_roster_average_slots, 267, 0xff},
    {set_ground_roster_average_slots, 268, 0x38},
    {set_ground_roster_average_slots, 269, 0x5b},
    {set_ground_roster_average_slots, 270, 0x01},
    {set_ground_roster_average_slots, 19468, 0x0e},
    {set_ground_roster_average_slots, 19472, 0xbf},
    {set_ground_roster_average_slots, 19473, 0xfe},
    {set_ground_roster_average_slots, 19474, 0xff},
    {set_ground_roster_average_slots, 19475, 0xff},
    {set_ground_roster_average_slots, 19476, 0x38},
    {set_ground_roster_average_slots, 19477, 0x5b},
    {set_ground_roster_average_slots, 19478, 0x01},
};

// End of reference cases zkppnggtgg.
// Reference cases, generated: set vthxmwtvzn, 7 cases. Do not edit by hand.
enum CopyGroundRosterAverageBuffer : int8_t {
    copy_ground_roster_average_seat,
    copy_ground_roster_average_slots,
    copy_ground_roster_average_out
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyGroundRosterAverageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyGroundRosterAverageCase {
    CopyGroundRosterAverageRef point{};
    CopyGroundRosterAverageRef player{};
    int32_t slot{};
    CopyGroundRosterAverageRef seat_squads{};
    int32_t slots_row0[3]{};
    int32_t slots_row1[3]{};
    int32_t slots_row99[3]{};
    int32_t slots_row100[3]{};
    int32_t out_coordinates[3]{};
    CopyGroundRosterAverageRef result{};
    /// Index into copy_ground_roster_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CopyGroundRosterAverageCase copy_ground_roster_average_cases[] = {
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     1,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     0,
     9},
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     99,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     9,
     6},
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     100,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     15,
     3},
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     0,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     18,
     3},
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     -1,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     21,
     3},
    {{copy_ground_roster_average_out, 0},
     {-1, 0},
     1,
     {copy_ground_roster_average_slots, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     24,
     3},
    {{copy_ground_roster_average_out, 0},
     {copy_ground_roster_average_seat, 0},
     1,
     {-1, 0},
     {32, -94, 4},
     {-123, 77, -91},
     {32, -94, 103},
     {32, -94, 104},
     {14, 15, 16},
     {copy_ground_roster_average_out, 0},
     27,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyGroundRosterAverageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyGroundRosterAverageChange copy_ground_roster_average_changes[] = {
    {copy_ground_roster_average_out, 0, 0x85},  {copy_ground_roster_average_out, 1, 0xff},
    {copy_ground_roster_average_out, 2, 0xff},  {copy_ground_roster_average_out, 3, 0xff},
    {copy_ground_roster_average_out, 4, 0x4d},  {copy_ground_roster_average_out, 8, 0xa5},
    {copy_ground_roster_average_out, 9, 0xff},  {copy_ground_roster_average_out, 10, 0xff},
    {copy_ground_roster_average_out, 11, 0xff}, {copy_ground_roster_average_out, 0, 0x20},
    {copy_ground_roster_average_out, 4, 0xa2},  {copy_ground_roster_average_out, 5, 0xff},
    {copy_ground_roster_average_out, 6, 0xff},  {copy_ground_roster_average_out, 7, 0xff},
    {copy_ground_roster_average_out, 8, 0x67},  {copy_ground_roster_average_out, 0, 0x00},
    {copy_ground_roster_average_out, 4, 0x00},  {copy_ground_roster_average_out, 8, 0x00},
    {copy_ground_roster_average_out, 0, 0x00},  {copy_ground_roster_average_out, 4, 0x00},
    {copy_ground_roster_average_out, 8, 0x00},  {copy_ground_roster_average_out, 0, 0x00},
    {copy_ground_roster_average_out, 4, 0x00},  {copy_ground_roster_average_out, 8, 0x00},
    {copy_ground_roster_average_out, 0, 0x00},  {copy_ground_roster_average_out, 4, 0x00},
    {copy_ground_roster_average_out, 8, 0x00},  {copy_ground_roster_average_out, 0, 0x00},
    {copy_ground_roster_average_out, 4, 0x00},  {copy_ground_roster_average_out, 8, 0x00},
};

// End of reference cases vthxmwtvzn.
// Reference cases, generated: set hvrkxghprq, 7 cases. Do not edit by hand.
enum SetGroundListedAverageBuffer : int8_t {
    set_ground_listed_average_seat,
    set_ground_listed_average_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetGroundListedAverageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetGroundListedAverageCase {
    SetGroundListedAverageRef player{};
    int32_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    SetGroundListedAverageRef seat_squads{};
    /// Index into set_ground_listed_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetGroundListedAverageCase set_ground_listed_average_cases[] = {
    {{set_ground_listed_average_seat, 0},
     1,
     14,
     -321,
     88888,
     {set_ground_listed_average_slots, 0},
     0,
     8},
    {{set_ground_listed_average_seat, 0},
     99,
     14,
     -321,
     88888,
     {set_ground_listed_average_slots, 0},
     8,
     8},
    {{set_ground_listed_average_seat, 0},
     100,
     14,
     -321,
     88888,
     {set_ground_listed_average_slots, 0},
     16,
     0},
    {{set_ground_listed_average_seat, 0},
     0,
     14,
     -321,
     88888,
     {set_ground_listed_average_slots, 0},
     16,
     0},
    {{set_ground_listed_average_seat, 0},
     -1,
     14,
     -321,
     88888,
     {set_ground_listed_average_slots, 0},
     16,
     0},
    {{-1, 0}, 1, 14, -321, 88888, {set_ground_listed_average_slots, 0}, 16, 0},
    {{set_ground_listed_average_seat, 0}, 1, 14, -321, 88888, {-1, 0}, 16, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetGroundListedAverageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetGroundListedAverageChange set_ground_listed_average_changes[] = {
    {set_ground_listed_average_slots, 272, 0x0e},
    {set_ground_listed_average_slots, 276, 0xbf},
    {set_ground_listed_average_slots, 277, 0xfe},
    {set_ground_listed_average_slots, 278, 0xff},
    {set_ground_listed_average_slots, 279, 0xff},
    {set_ground_listed_average_slots, 280, 0x38},
    {set_ground_listed_average_slots, 281, 0x5b},
    {set_ground_listed_average_slots, 282, 0x01},
    {set_ground_listed_average_slots, 19480, 0x0e},
    {set_ground_listed_average_slots, 19484, 0xbf},
    {set_ground_listed_average_slots, 19485, 0xfe},
    {set_ground_listed_average_slots, 19486, 0xff},
    {set_ground_listed_average_slots, 19487, 0xff},
    {set_ground_listed_average_slots, 19488, 0x38},
    {set_ground_listed_average_slots, 19489, 0x5b},
    {set_ground_listed_average_slots, 19490, 0x01},
};
// End of reference cases hvrkxghprq.

/// Includes a guard row so a store to the first invalid high index is visible.
using SlotTable = std::array<SquadSlot, 101>;

/// Supplies a table even in the no-seat and missing-table cases.
template <class Case>
const KingdomsPlayer* slot_player(KingdomsPlayer& seat, const Case& c) {
    seat.squads = c.seat_squads.buffer < 0 ? 0u : 1u;
    return c.player.buffer < 0 ? nullptr : &seat;
}

/// Checks each reader with distinct values on either side of both boundaries.
template <class Cases, class Store>
void check_slot_read(const Cases& cases, SlotReader read_slot, Store store) {
    for (const auto& c : cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        store(table[0], c.slots_row0);
        store(table[1], c.slots_row1);
        store(table[99], c.slots_row99);
        store(table[100], c.slots_row100);
        OA_CHECK(read_slot(slot_player(seat, c), c.slot, table.data()) == c.result);
    }
}

/// Compares the complete table or point, including bytes that must stay put.
template <class T, class Case, class Changes>
void check_slot_bytes(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    using Bytes = std::array<uint8_t, sizeof(T)>;
    auto expected = std::bit_cast<Bytes>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::bit_cast<Bytes>(after) == expected);
}

/// Exercises count, area and average stores with the same slot bounds.
template <class Cases, class Changes, class Write>
void check_slot_write(const Cases& cases, const Changes& changes, int buffer, Write write_slot) {
    for (const auto& c : cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        const KingdomsPlayer* player = slot_player(seat, c);
        if constexpr (requires { c.x; })
            write_slot(player, c.slot, c.x, c.y, c.z, table.data());
        else
            write_slot(player, c.slot, c.value, table.data());
        check_slot_bytes(SlotTable{}, table, c, changes, buffer);
    }
}

/// Checks reads, stores, dirty marking and both average-copy paths.
void test_slots() {
    for (const auto& c : set_watched_cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        table[0].watched = c.slots_row0;
        table[1].watched = c.slots_row1;
        table[1].dirty = c.slots_dirty;
        table[99].watched = c.slots_row99;
        table[100].watched = c.slots_row100;
        const auto before = table;
        sim_set_slot_watched(slot_player(seat, c), c.slot, c.value, table.data());
        check_slot_bytes(before, table, c, set_watched_changes, set_watched_slots);
    }
    check_slot_read(slot_occupied_cases, sim_slot_occupied, [](SquadSlot& row, int32_t v) {
        row.occupied = v;
    });
    check_slot_read(ground_roster_cases, sim_ground_roster, [](SquadSlot& row, int32_t v) {
        row.ground_roster = v;
    });
    check_slot_read(ground_listed_cases, sim_ground_listed, [](SquadSlot& row, int32_t v) {
        row.ground_listed = v;
    });
    check_slot_read(
        ground_roster_footprint_cases, sim_ground_roster_footprint, [](SquadSlot& row, int32_t v) {
            row.ground_roster_footprint = v;
        }
    );
    check_slot_read(
        ground_listed_footprint_cases, sim_ground_listed_footprint, [](SquadSlot& row, int32_t v) {
            row.ground_listed_footprint = v;
        }
    );
    check_slot_write(
        set_ground_roster_cases,
        set_ground_roster_changes,
        set_ground_roster_slots,
        sim_set_ground_roster
    );
    check_slot_write(
        set_ground_listed_cases,
        set_ground_listed_changes,
        set_ground_listed_slots,
        sim_set_ground_listed
    );
    check_slot_write(
        set_ground_roster_footprint_cases,
        set_ground_roster_footprint_changes,
        set_ground_roster_footprint_slots,
        sim_set_ground_roster_footprint
    );
    check_slot_write(
        set_ground_listed_footprint_cases,
        set_ground_listed_footprint_changes,
        set_ground_listed_footprint_slots,
        sim_set_ground_listed_footprint
    );
    check_slot_write(
        set_ground_roster_average_cases,
        set_ground_roster_average_changes,
        set_ground_roster_average_slots,
        sim_set_ground_roster_average
    );
    check_slot_write(
        set_ground_listed_average_cases,
        set_ground_listed_average_changes,
        set_ground_listed_average_slots,
        sim_set_ground_listed_average
    );

    const auto position = [](const int32_t (&v)[3]) { return SquadPoint{v[0], v[1], v[2]}; };
    for (const auto& c : copy_ground_roster_average_cases) {
        KingdomsPlayer seat{};
        SlotTable table{};
        table[0].ground_roster_average = position(c.slots_row0);
        table[1].ground_roster_average = position(c.slots_row1);
        table[99].ground_roster_average = position(c.slots_row99);
        table[100].ground_roster_average = position(c.slots_row100);
        const auto before = position(c.out_coordinates);
        auto out = before;
        OA_CHECK(c.point.buffer == copy_ground_roster_average_out && c.point.offset == 0);
        auto* result =
            sim_copy_ground_roster_average(&out, slot_player(seat, c), c.slot, table.data());
        OA_CHECK(c.result.buffer == copy_ground_roster_average_out && c.result.offset == 0);
        OA_CHECK(result == &out);
        check_slot_bytes(
            before, out, c, copy_ground_roster_average_changes, copy_ground_roster_average_out
        );
    }
}

} // namespace

int main() {
    OA_CHECK(placement_not_implemented.empty());
    for (const auto& c : keep_seek_cases)
        OA_CHECK(keep_sliding_goal == c.result);
    test_goal_fields();
    test_turns();
    test_saved_goals();
    test_goal_bits();
    test_probe();
    test_map();
    test_slots();
    return oa::test::check_exit_status();
}

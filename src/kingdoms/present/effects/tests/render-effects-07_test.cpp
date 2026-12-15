// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model emitter creation, draw order, steam blending and lightning displacement.

#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;
namespace picture = oa::kingdoms::present::core;

// Reference cases, generated: set jjgsztqgyw, 4 cases. Do not edit by hand.
enum BatchBuffer : int8_t {
    batch_list,
    batch_nodes,
    batch_lock,
    batch_device,
    batch_game,
    batch_methods,
    batch_vertices
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BatchCase {
    BatchRef emitter{};
    BatchRef list_head{};
    BatchRef list_begin{};
    BatchRef nodes_links[2]{};
    BatchRef nodes_red[2]{};
    BatchRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_point[4]{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_point[4]{};
    BatchRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    BatchRef world{};
    /// Index into batch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into batch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BatchCase batch_cases[] = {
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 0}, {batch_nodes, 0}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 500, 500},
     {batch_game, 0},
     0,
     0,
     0,
     4},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 500, 500},
     {batch_game, 0},
     0,
     62,
     4,
     6},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 10, 500},
     {batch_game, 0},
     62,
     34,
     10,
     6},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {400, 500, 800, 1024},
     {batch_game, 0},
     96,
     6,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BatchChange batch_changes[] = {
    {batch_nodes, 68, 0xf2},    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},
    {batch_nodes, 129, 0x00},   {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},
    {batch_vertices, 0, 0x00},  {batch_vertices, 1, 0x00},  {batch_vertices, 2, 0xb8},
    {batch_vertices, 3, 0x41},  {batch_vertices, 4, 0x00},  {batch_vertices, 5, 0x00},
    {batch_vertices, 6, 0x20},  {batch_vertices, 7, 0xc1},  {batch_vertices, 8, 0x02},
    {batch_vertices, 9, 0x00},  {batch_vertices, 10, 0x80}, {batch_vertices, 11, 0x4b},
    {batch_vertices, 12, 0x00}, {batch_vertices, 13, 0x00}, {batch_vertices, 14, 0x80},
    {batch_vertices, 15, 0x3f}, {batch_vertices, 16, 0x79}, {batch_vertices, 17, 0xb8},
    {batch_vertices, 18, 0xea}, {batch_vertices, 19, 0xff}, {batch_vertices, 24, 0x00},
    {batch_vertices, 25, 0x00}, {batch_vertices, 26, 0x00}, {batch_vertices, 27, 0x00},
    {batch_vertices, 28, 0x00}, {batch_vertices, 29, 0x00}, {batch_vertices, 30, 0x00},
    {batch_vertices, 31, 0x00}, {batch_vertices, 32, 0x00}, {batch_vertices, 33, 0x00},
    {batch_vertices, 34, 0x60}, {batch_vertices, 35, 0xc1}, {batch_vertices, 36, 0x00},
    {batch_vertices, 37, 0x00}, {batch_vertices, 38, 0x98}, {batch_vertices, 39, 0x41},
    {batch_vertices, 40, 0x00}, {batch_vertices, 41, 0x00}, {batch_vertices, 42, 0xe8},
    {batch_vertices, 43, 0x41}, {batch_vertices, 44, 0x00}, {batch_vertices, 45, 0x00},
    {batch_vertices, 46, 0x80}, {batch_vertices, 47, 0x3f}, {batch_vertices, 48, 0x58},
    {batch_vertices, 49, 0x46}, {batch_vertices, 50, 0x17}, {batch_vertices, 51, 0x00},
    {batch_vertices, 56, 0x00}, {batch_vertices, 57, 0x00}, {batch_vertices, 58, 0x00},
    {batch_vertices, 59, 0x00}, {batch_vertices, 60, 0x00}, {batch_vertices, 61, 0x00},
    {batch_vertices, 62, 0x00}, {batch_vertices, 63, 0x00}, {batch_nodes, 68, 0xf2},
    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},   {batch_nodes, 129, 0x00},
    {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},   {batch_vertices, 0, 0x00},
    {batch_vertices, 1, 0x00},  {batch_vertices, 2, 0x60},  {batch_vertices, 3, 0xc1},
    {batch_vertices, 4, 0x00},  {batch_vertices, 5, 0x00},  {batch_vertices, 6, 0x98},
    {batch_vertices, 7, 0x41},  {batch_vertices, 8, 0x00},  {batch_vertices, 9, 0x00},
    {batch_vertices, 10, 0xe8}, {batch_vertices, 11, 0x41}, {batch_vertices, 12, 0x00},
    {batch_vertices, 13, 0x00}, {batch_vertices, 14, 0x80}, {batch_vertices, 15, 0x3f},
    {batch_vertices, 16, 0x58}, {batch_vertices, 17, 0x46}, {batch_vertices, 18, 0x17},
    {batch_vertices, 19, 0x00}, {batch_vertices, 24, 0x00}, {batch_vertices, 25, 0x00},
    {batch_vertices, 26, 0x00}, {batch_vertices, 27, 0x00}, {batch_vertices, 28, 0x00},
    {batch_vertices, 29, 0x00}, {batch_vertices, 30, 0x00}, {batch_vertices, 31, 0x00},
    {batch_nodes, 68, 0xf2},    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},
    {batch_nodes, 129, 0x00},   {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},
};

enum BatchCalled : uint8_t {
    batch_calls_holder,
    batch_calls_enter,
    batch_calls_leave,
    batch_calls_mode,
    batch_calls_submit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BatchCall {
    BatchCalled called{};
    uint8_t argument_count{};
    BatchRef arguments[4]{};
    BatchRef result{};
};

inline constexpr BatchCall batch_calls[] = {
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_mode, 3, {{batch_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {batch_calls_submit, 4, {{batch_device, 0}, {-1, 1}, {batch_vertices, 0}, {-1, 2}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_mode, 3, {{batch_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {batch_calls_submit, 4, {{batch_device, 0}, {-1, 1}, {batch_vertices, 0}, {-1, 1}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
};
// End of reference cases jjgsztqgyw.

// Reference cases, generated: set nxxwnwswsw, 11 cases. Do not edit by hand.
enum BoltBuffer : int8_t { bolt_points, bolt_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoltRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoltCase {
    BoltRef line{};
    int32_t low{};
    int32_t high{};
    int32_t amplitude{};
    int32_t points_xy[18]{};
    uint32_t stream_seed{};
    /// Index into bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoltCase bolt_cases[] = {
    {{bolt_points, 0},
     0,
     8,
     2,
     {9, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 71, 22},
     421u,
     0,
     18,
     0,
     7},
    {{bolt_points, 0},
     0,
     1,
     3,
     {1, 2, 12, 13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     1u,
     18,
     0,
     7,
     0},
    {{bolt_points, 0},
     0,
     8,
     5,
     {18, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -10, 12},
     47u,
     18,
     30,
     7,
     7},
    {{bolt_points, 0},
     1,
     6,
     1,
     {0, 0, -41, 22, 0, 0, 0, 0, 0, 0, 0, 0, 103, -17, 0, 0, 0, 0},
     8u,
     48,
     21,
     14,
     4},
    {{bolt_points, 0},
     0,
     2,
     7,
     {-10, 25, 0, 0, 10, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     12u,
     69,
     4,
     18,
     1},
    {{bolt_points, 0},
     1,
     3,
     6,
     {0, 0, 20, -43, 0, 0, 41, -65, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     9u,
     73,
     8,
     19,
     1},
    {{bolt_points, 0},
     0,
     5,
     0,
     {5, 2, 0, 0, 0, 0, 0, 0, 0, 0, 12, 8, 0, 0, 0, 0, 0, 0},
     1u,
     81,
     12,
     20,
     4},
    {{bolt_points, 0},
     0,
     4,
     -4,
     {2, -8, 0, 0, 0, 0, 0, 0, -7, 3, 0, 0, 0, 0, 0, 0, 0, 0},
     42u,
     93,
     18,
     24,
     3},
    {{bolt_points, 0},
     0,
     3,
     150000,
     {2147483647, (-2147483647 - 1), 0, 0, 0, 0, 100, -10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     9u,
     111,
     20,
     27,
     2},
    {{bolt_points, 0},
     0,
     2,
     16384,
     {0, 0, 0, 0, 1, (-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     1u,
     131,
     7,
     29,
     1},
    {{bolt_points, 0},
     0,
     2,
     6,
     {1, 4, 0, 0, 8, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     123u,
     138,
     9,
     30,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoltChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoltChange bolt_changes[] = {
    {bolt_points, 8, 0x10},  {bolt_points, 12, 0x0d}, {bolt_points, 16, 0x18},
    {bolt_points, 20, 0x0e}, {bolt_points, 24, 0x20}, {bolt_points, 28, 0x0e},
    {bolt_points, 32, 0x28}, {bolt_points, 36, 0x10}, {bolt_points, 40, 0x2f},
    {bolt_points, 44, 0x11}, {bolt_points, 48, 0x37}, {bolt_points, 52, 0x13},
    {bolt_points, 56, 0x3f}, {bolt_points, 60, 0x13}, {bolt_stream, 20, 0x12},
    {bolt_stream, 21, 0x76}, {bolt_stream, 22, 0x33}, {bolt_stream, 23, 0x1f},
    {bolt_points, 8, 0x0b},  {bolt_points, 12, 0x0d}, {bolt_points, 16, 0x09},
    {bolt_points, 20, 0x0d}, {bolt_points, 24, 0x04}, {bolt_points, 28, 0x0d},
    {bolt_points, 32, 0xff}, {bolt_points, 33, 0xff}, {bolt_points, 34, 0xff},
    {bolt_points, 35, 0xff}, {bolt_points, 36, 0x0d}, {bolt_points, 40, 0xfd},
    {bolt_points, 41, 0xff}, {bolt_points, 42, 0xff}, {bolt_points, 43, 0xff},
    {bolt_points, 44, 0x0c}, {bolt_points, 48, 0xf7}, {bolt_points, 49, 0xff},
    {bolt_points, 50, 0xff}, {bolt_points, 51, 0xff}, {bolt_points, 52, 0x0c},
    {bolt_points, 56, 0xf8}, {bolt_points, 57, 0xff}, {bolt_points, 58, 0xff},
    {bolt_points, 59, 0xff}, {bolt_points, 60, 0x0c}, {bolt_stream, 20, 0x24},
    {bolt_stream, 21, 0xc9}, {bolt_stream, 22, 0x1a}, {bolt_stream, 23, 0x5c},
    {bolt_points, 16, 0xfb}, {bolt_points, 17, 0xff}, {bolt_points, 18, 0xff},
    {bolt_points, 19, 0xff}, {bolt_points, 20, 0x0b}, {bolt_points, 24, 0x1f},
    {bolt_points, 28, 0x01}, {bolt_points, 32, 0x43}, {bolt_points, 36, 0xf7},
    {bolt_points, 37, 0xff}, {bolt_points, 38, 0xff}, {bolt_points, 39, 0xff},
    {bolt_points, 40, 0x55}, {bolt_points, 44, 0xf3}, {bolt_points, 45, 0xff},
    {bolt_points, 46, 0xff}, {bolt_points, 47, 0xff}, {bolt_stream, 20, 0x4c},
    {bolt_stream, 21, 0xa3}, {bolt_stream, 22, 0x7f}, {bolt_stream, 23, 0xf9},
    {bolt_points, 12, 0x08}, {bolt_stream, 20, 0x9f}, {bolt_stream, 21, 0xce},
    {bolt_stream, 22, 0x4d}, {bolt_points, 16, 0x18}, {bolt_points, 20, 0xca},
    {bolt_points, 21, 0xff}, {bolt_points, 22, 0xff}, {bolt_points, 23, 0xff},
    {bolt_stream, 20, 0xa8}, {bolt_stream, 21, 0x02}, {bolt_stream, 22, 0x44},
    {bolt_points, 8, 0x06},  {bolt_points, 12, 0x03}, {bolt_points, 16, 0x08},
    {bolt_points, 20, 0x05}, {bolt_points, 24, 0x0a}, {bolt_points, 28, 0x06},
    {bolt_points, 32, 0x0b}, {bolt_points, 36, 0x07}, {bolt_stream, 20, 0x15},
    {bolt_stream, 21, 0x71}, {bolt_stream, 22, 0x84}, {bolt_stream, 23, 0xe7},
    {bolt_points, 8, 0x06},  {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0xff}, {bolt_points, 16, 0x02},
    {bolt_points, 20, 0xfe}, {bolt_points, 21, 0xff}, {bolt_points, 22, 0xff},
    {bolt_points, 23, 0xff}, {bolt_points, 24, 0xfe}, {bolt_points, 25, 0xff},
    {bolt_points, 26, 0xff}, {bolt_points, 27, 0xff}, {bolt_stream, 20, 0xe7},
    {bolt_stream, 21, 0x8e}, {bolt_stream, 22, 0xcd}, {bolt_stream, 23, 0x45},
    {bolt_points, 8, 0xb0},  {bolt_points, 9, 0xb8},  {bolt_points, 10, 0xfd},
    {bolt_points, 11, 0xbf}, {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0x3f}, {bolt_points, 16, 0x8a},
    {bolt_points, 17, 0xdc}, {bolt_points, 18, 0xfe}, {bolt_points, 19, 0xdf},
    {bolt_points, 20, 0x02}, {bolt_points, 21, 0x92}, {bolt_points, 22, 0xfe},
    {bolt_points, 23, 0x1f}, {bolt_stream, 20, 0xcb}, {bolt_stream, 21, 0x36},
    {bolt_stream, 22, 0x07}, {bolt_stream, 23, 0x18}, {bolt_points, 12, 0x29},
    {bolt_points, 13, 0xc0}, {bolt_points, 14, 0xff}, {bolt_points, 15, 0xbf},
    {bolt_stream, 20, 0xc0}, {bolt_stream, 21, 0xe2}, {bolt_stream, 22, 0x29},
    {bolt_points, 8, 0x04},  {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0xff}, {bolt_stream, 20, 0x52},
    {bolt_stream, 21, 0x49}, {bolt_stream, 22, 0xb8}, {bolt_stream, 23, 0x01},
};

enum BoltCalled : uint8_t { bolt_calls_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoltCall {
    BoltCalled called{};
    uint8_t argument_count{};
    BoltRef arguments[1]{};
    BoltRef result{};
};

inline constexpr BoltCall bolt_calls[] = {
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}},
};
// End of reference cases nxxwnwswsw.

// Reference cases, generated: set tmptxzqjst, 1 case. Do not edit by hand.
enum BubblesBuffer : int8_t { bubbles_a, bubbles_b };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BubblesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BubblesCase {
    BubblesRef start{};
    BubblesRef end{};
    int32_t life{};
    int32_t layer{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
};

inline constexpr BubblesCase bubbles_cases[] = {
    {{bubbles_a, 0}, {bubbles_b, 0}, 8, 7, {-8, 49, 67}, {-8, 1310720, 67}},
};
// End of reference cases tmptxzqjst.

// Reference cases, generated: set hsyqhwxxjn, 4 cases. Do not edit by hand.
enum CircleBuffer : int8_t {
    circle_list,
    circle_nodes,
    circle_lock,
    circle_device,
    circle_game,
    circle_seq,
    circle_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CircleCase {
    CircleRef emitter{};
    CircleRef list_head{};
    CircleRef list_begin{};
    CircleRef nodes_links[2]{};
    CircleRef nodes_red[2]{};
    CircleRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    CircleRef nodes_red_seq{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    CircleRef nodes_blue_seq{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    CircleRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    CircleRef seq_frame0{};
    CircleRef seq_frame1{};
    CircleRef seq_frame2{};
    CircleRef seq_frame3{};
    CircleRef world{};
    /// Index into circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CircleCase circle_cases[] = {
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 0}, {circle_nodes, 0}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     0,
     4},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     4,
     6},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     10,
     5},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     15,
     4},
};

enum CircleCalled : uint8_t {
    circle_calls_holder,
    circle_calls_enter,
    circle_calls_leave,
    circle_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CircleCall {
    CircleCalled called{};
    uint8_t argument_count{};
    CircleRef arguments[6]{};
    CircleRef result{};
};

inline constexpr CircleCall circle_calls[] = {
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
};
// End of reference cases hsyqhwxxjn.

// Reference cases, generated: set vnjvtxkgsk, 4 cases. Do not edit by hand.
enum DarkBuffer : int8_t { dark_a, dark_model, dark_emitter, dark_head, dark_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DarkCase {
    DarkRef point{};
    DarkRef owner{};
    int32_t a_xyz[3]{};
    DarkRef model_smoke{};
    DarkRef world{};
    DarkRef shared_smoke{};
    DarkRef free_node{};
    /// Index into dark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dark_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DarkCase dark_cases[] = {
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     0,
     22,
     0,
     2},
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 1310720, 67},
     {dark_emitter, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     2,
     1},
    {{dark_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     3,
     1},
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DarkChange dark_changes[] = {
    {dark_model, 381, 0x13},  {dark_model, 383, 0x38},  {dark_emitter, 0, 0xa4},
    {dark_emitter, 1, 0x03},  {dark_emitter, 2, 0x5f},  {dark_emitter, 3, 0x00},
    {dark_emitter, 8, 0x00},  {dark_emitter, 9, 0x14},  {dark_emitter, 10, 0x00},
    {dark_emitter, 11, 0x38}, {dark_emitter, 12, 0x00}, {dark_emitter, 13, 0x00},
    {dark_emitter, 14, 0x00}, {dark_emitter, 15, 0x00}, {dark_emitter, 16, 0x0a},
    {dark_emitter, 17, 0x00}, {dark_emitter, 18, 0x00}, {dark_emitter, 19, 0x00},
    {dark_head, 1, 0x14},     {dark_head, 3, 0x38},     {dark_head, 5, 0x14},
    {dark_head, 7, 0x38},
};

enum DarkCalled : uint8_t { dark_calls_allocate, dark_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DarkCall {
    DarkCalled called{};
    uint8_t argument_count{};
    DarkRef arguments[6]{};
    DarkRef result{};
};

inline constexpr DarkCall dark_calls[] = {
    {dark_calls_allocate, 1, {{-1, 20}}, {dark_emitter, 0}},
    {dark_calls_spawn,
     6,
     {{dark_emitter, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_spawn,
     6,
     {{dark_emitter, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_spawn,
     6,
     {{dark_game, 80}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {dark_calls_spawn, 6, {{-1, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases vnjvtxkgsk.

// Reference cases, generated: set hthsvkjrkg, 4 cases. Do not edit by hand.
enum FireBuffer : int8_t {
    fire_list,
    fire_nodes,
    fire_lock,
    fire_device,
    fire_game,
    fire_seq,
    fire_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FireRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FireCase {
    FireRef emitter{};
    FireRef list_head{};
    FireRef list_begin{};
    FireRef nodes_links[2]{};
    FireRef nodes_red[2]{};
    FireRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_kind{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_kind{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    FireRef device_ops{};
    int32_t game_view[2]{};
    FireRef game_flame{};
    FireRef game_blue{};
    FireRef game_diesel{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    FireRef seq_frame0{};
    FireRef seq_frame1{};
    FireRef seq_frame2{};
    FireRef seq_frame3{};
    FireRef world{};
    /// Index into fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FireCase fire_cases[] = {
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 0}, {fire_nodes, 0}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     0,
     4,
     8,
     {2097152, -196608, -524288},
     1,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 500, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     0,
     4},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     1,
     4,
     8,
     {2097152, -196608, -524288},
     2,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 500, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     4,
     6},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     2,
     4,
     8,
     {2097152, -196608, -524288},
     0,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 10, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     10,
     5},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     0,
     4,
     8,
     {2097152, -196608, -524288},
     1,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {400, 500, 800, 1024},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     15,
     4},
};

enum FireCalled : uint8_t {
    fire_calls_holder,
    fire_calls_enter,
    fire_calls_leave,
    fire_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FireCall {
    FireCalled called{};
    uint8_t argument_count{};
    FireRef arguments[6]{};
    FireRef result{};
};

inline constexpr FireCall fire_calls[] = {
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
};
// End of reference cases hthsvkjrkg.

// Reference cases, generated: set qpskgxppwr, 4 cases. Do not edit by hand.
enum HailBuffer : int8_t {
    hail_list,
    hail_nodes,
    hail_lock,
    hail_device,
    hail_game,
    hail_seq,
    hail_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HailRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HailCase {
    HailRef emitter{};
    HailRef list_head{};
    HailRef list_begin{};
    HailRef nodes_links[2]{};
    HailRef nodes_red[2]{};
    HailRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    HailRef nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    HailRef nodes_blue_seq{};
    HailRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    HailRef seq_frame0{};
    HailRef seq_frame1{};
    HailRef seq_frame2{};
    HailRef seq_frame3{};
    HailRef world{};
    /// Index into hail_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HailCase hail_cases[] = {
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 0}, {hail_nodes, 0}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     0,
     4},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     4,
     6},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     10,
     5},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     15,
     4},
};

enum HailCalled : uint8_t {
    hail_calls_holder,
    hail_calls_enter,
    hail_calls_leave,
    hail_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HailCall {
    HailCalled called{};
    uint8_t argument_count{};
    HailRef arguments[6]{};
    HailRef result{};
};

inline constexpr HailCall hail_calls[] = {
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
};
// End of reference cases qpskgxppwr.

// Reference cases, generated: set pxjpxtmskm, 4 cases. Do not edit by hand.
enum LargeBuffer : int8_t { large_a, large_model, large_emitter, large_head, large_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LargeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LargeCase {
    LargeRef point{};
    LargeRef owner{};
    int32_t a_xyz[3]{};
    LargeRef model_smoke{};
    LargeRef world{};
    LargeRef shared_smoke{};
    LargeRef free_node{};
    /// Index into large_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into large_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LargeCase large_cases[] = {
    {{large_a, 0},
     {large_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     0,
     22,
     0,
     2},
    {{large_a, 0},
     {large_model, 0},
     {-8, 1310720, 67},
     {large_emitter, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     2,
     1},
    {{large_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     3,
     1},
    {{large_a, 0},
     {large_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LargeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LargeChange large_changes[] = {
    {large_model, 381, 0x13},  {large_model, 383, 0x38},  {large_emitter, 0, 0xa4},
    {large_emitter, 1, 0x03},  {large_emitter, 2, 0x5f},  {large_emitter, 3, 0x00},
    {large_emitter, 8, 0x00},  {large_emitter, 9, 0x14},  {large_emitter, 10, 0x00},
    {large_emitter, 11, 0x38}, {large_emitter, 12, 0x00}, {large_emitter, 13, 0x00},
    {large_emitter, 14, 0x00}, {large_emitter, 15, 0x00}, {large_emitter, 16, 0x0a},
    {large_emitter, 17, 0x00}, {large_emitter, 18, 0x00}, {large_emitter, 19, 0x00},
    {large_head, 1, 0x14},     {large_head, 3, 0x38},     {large_head, 5, 0x14},
    {large_head, 7, 0x38},
};

enum LargeCalled : uint8_t { large_calls_allocate, large_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LargeCall {
    LargeCalled called{};
    uint8_t argument_count{};
    LargeRef arguments[6]{};
    LargeRef result{};
};

inline constexpr LargeCall large_calls[] = {
    {large_calls_allocate, 1, {{-1, 20}}, {large_emitter, 0}},
    {large_calls_spawn,
     6,
     {{large_emitter, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_spawn,
     6,
     {{large_emitter, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_spawn,
     6,
     {{large_game, 80}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {large_calls_spawn, 6, {{-1, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pxjpxtmskm.

// Reference cases, generated: set zqtrywzzwm, 5 cases. Do not edit by hand.
enum PuffBuffer : int8_t {
    puff_steam,
    puff_surface,
    puff_sequence,
    puff_picture,
    puff_display,
    puff_dest,
    puff_source,
    puff_alpha
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PuffRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PuffCase {
    PuffRef particle{};
    PuffRef target{};
    int16_t view_x{};
    int16_t view_y{};
    PuffRef steam_sequence{};
    int32_t steam_xyz[3]{};
    int32_t steam_index{};
    int32_t surface_size[3]{};
    PuffRef surface_pixels{};
    int32_t surface_clip[4]{};
    int16_t picture_dims[4]{};
    PuffRef picture_data{};
    PuffRef display_alpha{};
    uint8_t source_pixel{};
    uint8_t alpha_blend{};
    /// Index into puff_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into puff_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PuffCase puff_cases[] = {
    {{puff_steam, 0},
     {puff_surface, 0},
     10,
     8,
     {puff_sequence, 0},
     {851967, -196485, 459352},
     2,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     0,
     1,
     0,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     32767,
     32765,
     {puff_sequence, 0},
     {-2147418113, 327803, -2147483048},
     0,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     1,
     1,
     2,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     -32767,
     -16386,
     {puff_sequence, 0},
     {2147483647, -2147417989, 2147418712},
     4,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, -6, -2},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     2,
     1,
     4,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     80,
     61,
     {puff_sequence, 0},
     {-720897, 65659, -523688},
     1,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, -94, -72},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     3,
     1,
     6,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     9,
     6,
     {puff_sequence, 0},
     {851967, 196731, 393816},
     2,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     4,
     0,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PuffChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PuffChange puff_changes[] = {
    {puff_dest, 10, 0xa5},
    {puff_dest, 9, 0xa5},
    {puff_dest, 28, 0xa5},
    {puff_dest, 26, 0xa5},
};

enum PuffCalled : uint8_t { puff_calls_frame, puff_calls_display };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PuffCall {
    PuffCalled called{};
    uint8_t argument_count{};
    PuffRef arguments[2]{};
    PuffRef result{};
};

inline constexpr PuffCall puff_calls[] = {
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 2}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 0}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 4}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 1}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 2}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
};
// End of reference cases zqtrywzzwm.

// Reference cases, generated: set mzwsgzwmrh, 4 cases. Do not edit by hand.
enum SpriteBuffer : int8_t {
    sprite_list,
    sprite_nodes,
    sprite_lock,
    sprite_device,
    sprite_game,
    sprite_seq,
    sprite_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpriteCase {
    SpriteRef emitter{};
    SpriteRef list_head{};
    SpriteRef list_begin{};
    SpriteRef nodes_links[2]{};
    SpriteRef nodes_red[2]{};
    SpriteRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    SpriteRef nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    SpriteRef nodes_blue_seq{};
    SpriteRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    SpriteRef seq_frame0{};
    SpriteRef seq_frame1{};
    SpriteRef seq_frame2{};
    SpriteRef seq_frame3{};
    SpriteRef world{};
    /// Index into sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpriteCase sprite_cases[] = {
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 0}, {sprite_nodes, 0}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     0,
     4},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     4,
     6},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     10,
     5},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     15,
     4},
};

enum SpriteCalled : uint8_t {
    sprite_calls_holder,
    sprite_calls_enter,
    sprite_calls_leave,
    sprite_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpriteCall {
    SpriteCalled called{};
    uint8_t argument_count{};
    SpriteRef arguments[6]{};
    SpriteRef result{};
};

inline constexpr SpriteCall sprite_calls[] = {
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
};
// End of reference cases mzwsgzwmrh.

// Reference cases, generated: set vhqnmrgjwg, 4 cases. Do not edit by hand.
enum VapourBuffer : int8_t { vapour_a, vapour_model, vapour_emitter, vapour_head, vapour_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VapourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VapourCase {
    VapourRef point{};
    VapourRef owner{};
    int32_t a_xyz[3]{};
    VapourRef model_smoke{};
    VapourRef world{};
    VapourRef shared_smoke{};
    VapourRef free_node{};
    /// Index into vapour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vapour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VapourCase vapour_cases[] = {
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     0,
     22,
     0,
     2},
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 1310720, 67},
     {vapour_emitter, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     2,
     1},
    {{vapour_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     3,
     1},
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VapourChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr VapourChange vapour_changes[] = {
    {vapour_model, 381, 0x13},  {vapour_model, 383, 0x38},  {vapour_emitter, 0, 0xa4},
    {vapour_emitter, 1, 0x03},  {vapour_emitter, 2, 0x5f},  {vapour_emitter, 3, 0x00},
    {vapour_emitter, 8, 0x00},  {vapour_emitter, 9, 0x14},  {vapour_emitter, 10, 0x00},
    {vapour_emitter, 11, 0x38}, {vapour_emitter, 12, 0x00}, {vapour_emitter, 13, 0x00},
    {vapour_emitter, 14, 0x00}, {vapour_emitter, 15, 0x00}, {vapour_emitter, 16, 0x0a},
    {vapour_emitter, 17, 0x00}, {vapour_emitter, 18, 0x00}, {vapour_emitter, 19, 0x00},
    {vapour_head, 1, 0x14},     {vapour_head, 3, 0x38},     {vapour_head, 5, 0x14},
    {vapour_head, 7, 0x38},
};

enum VapourCalled : uint8_t { vapour_calls_allocate, vapour_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VapourCall {
    VapourCalled called{};
    uint8_t argument_count{};
    VapourRef arguments[6]{};
    VapourRef result{};
};

inline constexpr VapourCall vapour_calls[] = {
    {vapour_calls_allocate, 1, {{-1, 20}}, {vapour_emitter, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_emitter, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_emitter, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_game, 80}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {vapour_calls_spawn, 6, {{-1, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases vhqnmrgjwg.

// Reference cases, generated: set pspqpkvsnq, 3 cases. Do not edit by hand.
enum WakeBuffer : int8_t { wake_a, wake_b, wake_model, wake_emitter, wake_head, wake_batch };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WakeCase {
    WakeRef start{};
    WakeRef end{};
    int32_t life{};
    WakeRef owner{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
    WakeRef model_wake{};
    /// Index into wake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WakeCase wake_cases[] = {
    {{wake_a, 0},
     {wake_b, 0},
     8,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {-1, 0},
     0,
     35,
     0,
     5},
    {{wake_a, 0},
     {wake_b, 0},
     16,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {wake_emitter, 0},
     35,
     0,
     5,
     1},
    {{wake_a, 0},
     {wake_b, 0},
     8,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {-1, 0},
     35,
     0,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WakeChange wake_changes[] = {
    {wake_model, 377, 0x14},  {wake_model, 379, 0x38},  {wake_emitter, 0, 0xd4},
    {wake_emitter, 1, 0x2e},  {wake_emitter, 2, 0x5f},  {wake_emitter, 3, 0x00},
    {wake_emitter, 8, 0x00},  {wake_emitter, 9, 0x15},  {wake_emitter, 10, 0x00},
    {wake_emitter, 11, 0x38}, {wake_emitter, 12, 0x00}, {wake_emitter, 13, 0x00},
    {wake_emitter, 14, 0x00}, {wake_emitter, 15, 0x00}, {wake_emitter, 16, 0x64},
    {wake_emitter, 17, 0x00}, {wake_emitter, 18, 0x00}, {wake_emitter, 19, 0x00},
    {wake_emitter, 20, 0x38}, {wake_emitter, 24, 0x00}, {wake_emitter, 25, 0x16},
    {wake_emitter, 26, 0x00}, {wake_emitter, 27, 0x38}, {wake_emitter, 28, 0x00},
    {wake_emitter, 29, 0x16}, {wake_emitter, 30, 0x00}, {wake_emitter, 31, 0x38},
    {wake_emitter, 32, 0x80}, {wake_emitter, 33, 0x22}, {wake_emitter, 34, 0x00},
    {wake_emitter, 35, 0x38}, {wake_head, 1, 0x15},     {wake_head, 3, 0x38},
    {wake_head, 5, 0x15},     {wake_head, 7, 0x38},
};

enum WakeCalled : uint8_t {
    wake_calls_allocate,
    wake_calls_node,
    wake_calls_release,
    wake_calls_spawn
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WakeCall {
    WakeCalled called{};
    uint8_t argument_count{};
    WakeRef arguments[5]{};
    WakeRef result{};
};

inline constexpr WakeCall wake_calls[] = {
    {wake_calls_allocate, 1, {{-1, 36}}, {wake_emitter, 0}},
    {wake_calls_node, 2, {{wake_emitter, 4}, {-1, 60}}, {wake_head, 0}},
    {wake_calls_allocate, 1, {{-1, 3200}}, {wake_batch, 0}},
    {wake_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {wake_calls_spawn, 5, {{wake_emitter, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 8}}, {-1, 0}},
    {wake_calls_spawn,
     5,
     {{wake_emitter, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 16}},
     {-1, 0}},
    {wake_calls_allocate, 1, {{-1, 36}}, {-1, 0}},
    {wake_calls_spawn, 5, {{-1, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 8}}, {-1, 0}},
};
// End of reference cases pspqpkvsnq.

/// Applies the changed bytes to a copy of the initial record, including all untouched fields.
template <class Record, class Case, class Changes>
Record after(Record initial, const Case& c, const Changes& changes, int buffer, size_t base = 0) {
    auto bytes = std::as_writable_bytes(std::span(&initial, 1));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        const size_t i = change.offset - base;
        OA_CHECK(i < bytes.size());
        if (i < bytes.size())
            bytes[i] = static_cast<std::byte>(change.value);
    }
    return initial;
}

template <class Record>
void fill_record(Record& value) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
}

template <class Record>
void check_record(const Record& actual, const Record& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

KingdomsPoint point(const int32_t* values) {
    return {values[0], values[1], values[2]};
}

void check_lightning() {
    for (const auto& c : bolt_cases) {
        std::array<picture::PicturePoint, 9> points{};
        for (size_t i = 0; i < points.size(); ++i)
            points[i] = {c.points_xy[2 * i], c.points_xy[2 * i + 1]};
        auto seed = c.stream_seed;
        const auto expected = after(points, c, bolt_changes, bolt_points);
        const auto final_seed = after(seed, c, bolt_changes, bolt_stream, 20);
        render_subdivide_lightning(points, c.low, c.high, c.amplitude, seed);
        check_record(points, expected);
        OA_CHECK(seed == final_seed);
        for (const auto& call : std::span(bolt_calls).subspan(c.first_call, c.call_count))
            OA_CHECK(call.result.buffer == bolt_stream);
    }
}

void check_bubbles() {
    for (const auto& c : bubbles_cases) {
        auto a = point(c.a_xyz);
        auto b = point(c.b_xyz);
        render_submerged_bubbles(a, b, c.life, c.layer);
        check_record(a, point(c.a_xyz));
        check_record(b, point(c.b_xyz));
    }
}

struct Spawn {
    uint32_t calls{};
    oa_ref32 emitter{};
    uint32_t count{};
    const KingdomsPoint* start{};
    const KingdomsPoint* end{};
    int32_t ticks{};
    bool dark{};
    bool steam{};
};

void check_wakes() {
    for (const auto& c : wake_cases) {
        const auto calls = std::span(wake_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        // References into the case buffers. The operations token belongs to the owner.
        constexpr oa_ref32 emitter = 0x38001400;
        model.wake_emitter = c.model_wake.buffer == wake_emitter ? emitter : 0;
        WakeStorage storage{};
        storage.owner = 0x38001200;
        storage.buffer = 0x38001600;
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == wake_emitter ? emitter : 0;
        slot.head = 0x38001500;
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, wake_changes, wake_emitter);
        slot.operations =
            after(WakeEmitter{}, wake_cases[0], wake_changes, wake_emitter).list.calls;
        const auto links = after(slot.sentinel, c, wake_changes, wake_head);
        const auto owner = after(model, c, wake_changes, wake_model);
        if (calls.front().called == wake_calls_allocate) {
            OA_CHECK(calls.front().arguments[0].offset == sizeof(WakeEmitter));
            if (slot.reference) {
                OA_CHECK(calls[1].called == wake_calls_node);
                OA_CHECK(calls[1].arguments[1].offset == sizeof(sim::map::SprayNode));
                OA_CHECK(calls[2].arguments[0].offset == sizeof(storage.vertices));
                OA_CHECK(
                    calls[3].called == wake_calls_release && calls[3].arguments[0].offset == 0
                );
            }
        }
        const auto a = point(c.a_xyz);
        const auto b = point(c.b_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.wake = [](void* p,
                        oa_ref32 ref,
                        uint32_t count,
                        const KingdomsPoint& from,
                        const KingdomsPoint& to,
                        int32_t life) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, &to, life};
        };
        render_make_fx_list(a, b, c.life, model, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        OA_CHECK(got.calls == 1);
        OA_CHECK(spawn.called == wake_calls_spawn);
        OA_CHECK(got.emitter == (spawn.arguments[0].buffer == wake_emitter ? emitter : 0));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.start.buffer);
        OA_CHECK(got.end == &b && spawn.arguments[3].buffer == c.end.buffer);
        OA_CHECK(got.ticks == spawn.arguments[4].offset);
    }
}

template <class Cases, class Calls, class Changes, class Emit>
void check_smoke(const Cases& cases, const Calls& all_calls, const Changes& changes, Emit emit) {
    // All three puff sets use the same five buffers.
    constexpr oa_ref32 emitter = 0x38001300;
    for (const auto& c : cases) {
        const auto calls = std::span(all_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        model.smoke_emitter = c.model_smoke.buffer == large_emitter ? emitter : 0;
        SmokeStorage storage{};
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == large_emitter ? emitter : 0;
        slot.head = 0x38001400;
        slot.operations = after(ParticleChain{}, cases[0], changes, large_emitter).calls;
        storage.shared = static_cast<oa_ref32>(c.shared_smoke.offset);
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, changes, large_emitter);
        const auto links = after(slot.sentinel, c, changes, large_head);
        const auto owner = after(model, c, changes, large_model);
        if (calls.size() > 1)
            OA_CHECK(calls.front().arguments[0].offset == sizeof(ParticleChain));
        const auto a = point(c.a_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.smoke = [](void* p,
                         oa_ref32 ref,
                         uint32_t count,
                         const KingdomsPoint& from,
                         int32_t hold,
                         bool dark,
                         bool steam) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, nullptr, hold, dark, steam};
        };
        emit(a, c.owner.buffer == large_model ? &model : nullptr, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        const auto object = spawn.arguments[0];
        OA_CHECK(got.calls == 1);
        OA_CHECK(got.emitter == (object.buffer == large_emitter ? emitter : object.offset));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.point.buffer);
        OA_CHECK(got.ticks == spawn.arguments[3].offset);
        OA_CHECK(static_cast<int64_t>(got.dark) == spawn.arguments[4].offset);
        OA_CHECK(static_cast<int64_t>(got.steam) == spawn.arguments[5].offset);
    }
}

struct DrawEvent {
    int kind{};
    std::vector<int64_t> arguments{};
};

namespace gaf = oa::formats::gaf;
namespace view = oa::kingdoms::present::view;

struct Draw {
    std::vector<DrawEvent> events{};
    const ParticleVertex* vertices{};
    int depth{};
    gaf::Sequence sequence{};
    std::array<int64_t, 4> offsets{};

    ParticleDrawHooks hooks() {
        ParticleDrawHooks h{this};
        h.holder = [](void* p) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            d.events.push_back({sprite_calls_holder, {}});
            return sprite_lock;
        };
        h.enter = [](void* p, oa_ref32 lock) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            ++d.depth;
            d.events.push_back({sprite_calls_enter, {lock}});
            return sprite_device;
        };
        h.leave = [](void* p, oa_ref32 lock) {
            auto& d = *static_cast<Draw*>(p);
            --d.depth;
            d.events.push_back({sprite_calls_leave, {lock}});
        };
        h.mode = [](void* p, oa_ref32 device, uint32_t state, uint32_t value) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            d.events.push_back({batch_calls_mode, {device, state, value}});
        };
        h.submit = [](void* p,
                      oa_ref32 device,
                      uint32_t primitive,
                      std::span<const ParticleVertex> vertices) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            OA_CHECK(d.vertices == vertices.data());
            d.events.push_back(
                {batch_calls_submit,
                 {device, primitive, batch_vertices, static_cast<int64_t>(vertices.size())}}
            );
        };
        return h;
    }

    view::SpriteHooks sprites() {
        return {
            this,
            [](void* p, oa_ref32 slot) -> const gaf::Sequence& {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(slot == sprite_seq);
                return d.sequence;
            },
            [](void* p,
               const gaf::Frame* frame,
               int32_t x,
               int32_t y,
               uint8_t blend,
               int32_t mode,
               uint32_t alpha) {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(frame != nullptr);
                if (!frame)
                    return;
                const size_t index = static_cast<size_t>(frame - d.sequence.frames.data());
                d.events.push_back(
                    {sprite_calls_draw,
                     {d.offsets.at(index),
                      static_cast<uint32_t>(x),
                      static_cast<uint32_t>(y),
                      blend,
                      mode,
                      alpha}}
                );
            }
        };
    }

    template <class Call>
    void check(std::span<const Call> expected) const {
        OA_CHECK(depth == 0);
        OA_CHECK(events.size() == expected.size());
        for (size_t i = 0; i < std::min(expected.size(), events.size()); ++i) {
            const auto& got = events[i];
            const auto& want = expected[i];
            const int kind = want.called;
            OA_CHECK(got.kind == kind);
            OA_CHECK(got.arguments.size() == want.argument_count);
            if (got.arguments.size() == want.argument_count) {
                for (size_t j = 0; j < got.arguments.size(); ++j) {
                    const auto arg = want.arguments[j];
                    const auto value = arg.buffer < 0 || (kind == sprite_calls_draw &&
                                                          !std::is_same_v<Call, BatchCall>)
                                           ? arg.offset
                                           : arg.buffer;
                    OA_CHECK(got.arguments[j] == value);
                }
            }
        }
    }
};

template <class Node>
oa_ref32 node_link(int64_t offset, oa_ref32 first) {
    if constexpr (std::is_same_v<Node, ParticleNode<HailParticle>>)
        return first + static_cast<oa_ref32>(offset);
    else
        return first + static_cast<oa_ref32>(offset) / static_cast<uint32_t>(sizeof(Node));
}

template <class Node, class Case>
auto make_nodes(const Case& c, oa_ref32 first) {
    std::array<Node, 3> nodes{};
    const auto links = [first](const auto& pair) {
        return Node{node_link<Node>(pair[0].offset, first), node_link<Node>(pair[1].offset, first)};
    };
    nodes[0] = links(c.nodes_links);
    nodes[1] = links(c.nodes_red);
    nodes[2] = links(c.nodes_blue);
    return nodes;
}

oa::Rect32 camera(KingdomsGame& game, const auto& c) {
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    return {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
}

template <class Particle, class Cases, class Calls, class Render>
void check_sprites(const Cases& cases, const Calls& calls, Render render) {
    for (const auto& c : cases) {
        using Node = ParticleNode<Particle>;
        constexpr oa_ref32 first = std::is_same_v<Particle, HailParticle> ? 0x1000 : 1;
        auto nodes = make_nodes<Node>(c, first);
        auto& red = nodes[1].particle;
        auto& blue = nodes[2].particle;
        KingdomsGame game{};
        if constexpr (std::is_same_v<Particle, FlameParticle>) {
            game.fx_flame = static_cast<oa_ref32>(c.game_flame.buffer);
            game.fx_blue_fire = static_cast<oa_ref32>(c.game_blue.buffer);
            game.fx_diesel_flame = static_cast<oa_ref32>(c.game_diesel.buffer);
            red = {
                point(c.nodes_red_pos),
                {},
                c.nodes_red_remaining,
                c.nodes_red_total,
                c.nodes_red_kind
            };
            blue = {
                point(c.nodes_blue_pos),
                {},
                c.nodes_blue_remaining,
                c.nodes_blue_total,
                c.nodes_blue_kind
            };
        } else if constexpr (std::is_same_v<Particle, CircleParticle>) {
            red.position = point(c.nodes_red_pos);
            red.sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            red.life = c.nodes_red_remaining;
            red.total = c.nodes_red_total;
            blue.position = point(c.nodes_blue_pos);
            blue.sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
            blue.life = c.nodes_blue_remaining;
            blue.total = c.nodes_blue_total;
        } else {
            const auto cursor = [](auto& particle) -> auto& {
                if constexpr (std::is_same_v<Particle, DamageFlame>)
                    return particle.cursor;
                else
                    return particle.animation;
            };
            red.position = point(c.nodes_red_pos);
            cursor(red).frame = c.nodes_red_frame;
            cursor(red).sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            blue.position = point(c.nodes_blue_pos);
            cursor(blue).frame = c.nodes_blue_frame;
            cursor(blue).sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
        }
        ParticleChain emitter{};
        emitter.sentinel = node_link<Node>(c.list_head.offset, first);
        Draw draw{};
        draw.sequence.frames.resize(c.seq_count);
        draw.offsets = {
            c.seq_frame0.offset, c.seq_frame1.offset, c.seq_frame2.offset, c.seq_frame3.offset
        };
        const ParticleView projection{game, camera(game, c), draw.sprites()};
        if constexpr (std::is_same_v<Particle, HailParticle>)
            render(emitter, EffectNodeStore<HailParticle>{first, nodes}, projection, draw.hooks());
        else
            render(emitter, nodes, projection, draw.hooks());
        draw.check(std::span(calls).subspan(c.first_call, c.call_count));
    }
}

void check_batch() {
    for (const auto& c : batch_cases) {
        auto nodes = make_nodes<sim::map::SprayNode>(c, 0);
        nodes[1].drop.x = c.nodes_red_pos[0];
        nodes[1].drop.y = c.nodes_red_pos[1];
        nodes[1].drop.z = c.nodes_red_pos[2];
        nodes[2].drop.x = c.nodes_blue_pos[0];
        nodes[2].drop.y = c.nodes_blue_pos[1];
        nodes[2].drop.z = c.nodes_blue_pos[2];
        std::memcpy(
            static_cast<void*>(&nodes[1].drop), c.nodes_red_point, sizeof(c.nodes_red_point)
        );
        std::memcpy(
            static_cast<void*>(&nodes[2].drop), c.nodes_blue_point, sizeof(c.nodes_blue_point)
        );
        const auto projected = after(nodes, c, batch_changes, batch_nodes);
        WakeStorage storage{};
        storage.slot.emitter.list.sentinel = node_link<sim::map::SprayNode>(c.list_head.offset, 0);
        storage.slot.sentinel = {nodes[0].next, nodes[0].prev};
        storage.slot.emitter.begin = static_cast<oa_ref32>(c.list_begin.buffer);
        fill_record(storage.vertices);
        const auto expected = after(storage.vertices, c, batch_changes, batch_vertices);
        Draw draw{};
        draw.vertices = storage.vertices.data();
        KingdomsGame game{};
        const ParticleView projection{game, camera(game, c), {}};
        render_submit_point_batch(storage, nodes, projection, draw.hooks());
        draw.check(std::span(batch_calls).subspan(c.first_call, c.call_count));
        check_record(storage.vertices, expected);
        check_record(nodes, projected);
    }
}

struct SteamScene {
    picture::Picture frame{};
    std::array<uint8_t, 64> pixels{};
    std::array<uint8_t, 65536> blend{};
    uint8_t pixel{};
    oa_ref32 sequence{};
    int32_t index{};
    int lookups{};
};

void check_steam() {
    for (const auto& c : puff_cases) {
        SteamScene scene{};
        picture::PictureSurface target{};
        target.width = c.surface_size[0];
        target.height = c.surface_size[1];
        target.pitch = c.surface_size[2];
        target.clip = {c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]};
        target.pixels = static_cast<oa_ref32>(c.surface_pixels.buffer);
        scene.frame.width = static_cast<uint16_t>(c.picture_dims[0]);
        scene.frame.height = static_cast<uint16_t>(c.picture_dims[1]);
        scene.frame.origin_x = c.picture_dims[2];
        scene.frame.origin_y = c.picture_dims[3];
        scene.frame.data = static_cast<oa_ref32>(c.picture_data.buffer);
        scene.pixel = c.source_pixel;
        scene.blend[256] = c.alpha_blend;
        picture::CursorDisplay display{};
        display.alpha = static_cast<oa_ref32>(c.display_alpha.buffer);
        picture::PictureAccess access{&scene};
        access.resolve = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<SteamScene*>(p);
            OA_CHECK(s.lookups == 1);
            switch (ref) {
            case puff_dest:
                return s.pixels.data();
            case puff_alpha:
                return s.blend.data();
            case puff_source:
                return &s.pixel;
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        SteamHooks hooks{&scene};
        hooks.frame = [](void* p, oa_ref32 sequence, int32_t index) -> const picture::Picture* {
            auto& s = *static_cast<SteamScene*>(p);
            s.sequence = sequence;
            s.index = index;
            ++s.lookups;
            return &s.frame;
        };
        SteamPuff puff{};
        puff.position = point(c.steam_xyz);
        puff.sequence = static_cast<oa_ref32>(c.steam_sequence.buffer);
        puff.frame = c.steam_index;
        const auto expected = after(scene.pixels, c, puff_changes, puff_dest);
        render_blit_particle_frame(puff, target, c.view_x, c.view_y, access, display, hooks);
        const auto calls = std::span(puff_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(scene.lookups == 1);
        OA_CHECK(scene.sequence == static_cast<oa_ref32>(calls[0].arguments[0].buffer));
        OA_CHECK(scene.index == calls[0].arguments[1].offset);
        OA_CHECK(calls[1].called == puff_calls_display);
        check_record(scene.pixels, expected);
    }
}
} // namespace

int main() {
    const auto pending = not_implemented_render_effects_07();
    OA_CHECK(pending.size() == 1 && pending.front() == "render_emit_piece_fx");
    check_lightning();
    check_bubbles();
    check_wakes();
    check_smoke(large_cases, large_calls, large_changes, render_construct_particle_emitter);
    check_smoke(dark_cases, dark_calls, dark_changes, render_emit_dark_smoke);
    check_smoke(vapour_cases, vapour_calls, vapour_changes, render_emit_steam);
    check_sprites<DamageFlame>(sprite_cases, sprite_calls, render_draw_sprite_list);
    check_sprites<FlameParticle>(fire_cases, fire_calls, render_draw_flame_frames);
    check_sprites<HailParticle>(hail_cases, hail_calls, render_draw_list_frames);
    check_sprites<CircleParticle>(circle_cases, circle_calls, render_draw_sequence_frames);
    check_batch();
    check_steam();
    return oa::test::check_exit_status();
}

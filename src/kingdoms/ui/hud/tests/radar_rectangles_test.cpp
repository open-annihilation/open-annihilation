// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::KingdomsDrawHolder;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set hyvyrxtjvk, 10 cases. Do not edit by hand.
enum RadarModeBuffer : int8_t { radar_mode_game, radar_mode_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarModeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarModeCase {
    const char* name{};
    RadarModeRef radar_ref{};
    int32_t game_origin[2]{};
    int32_t game_divisor[2]{};
    int32_t game_size[2]{};
    int32_t radar_origin[2]{};
    int32_t radar_inset[2]{};
    int32_t radar_map[2]{};
    uint8_t radar_mode{};
    RadarModeRef world{};
    /// Index into radar_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_mode_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarModeCase radar_mode_cases[] = {
    {"layout 0", {radar_mode_radar, 0}, {336, 2824}, {4608, 3584}, {32, 27}, {513, 1}, {0, 15}, {126, 96}, 0u, {radar_mode_game, 0}, 0, 0, 0, 1},
    {"layout 1", {radar_mode_radar, 0}, {363, 2734}, {4608, 3584}, {33, 28}, {513, 1}, {0, 15}, {143, 100}, 1u, {radar_mode_game, 0}, 0, 5, 1, 5},
    {"layout 2", {radar_mode_radar, 0}, {390, 2644}, {4608, 3584}, {34, 29}, {513, 1}, {0, 15}, {160, 104}, 0u, {radar_mode_game, 0}, 5, 0, 6, 1},
    {"layout 3", {radar_mode_radar, 0}, {417, 2554}, {4608, 3584}, {35, 30}, {513, 1}, {0, 15}, {177, 108}, 1u, {radar_mode_game, 0}, 5, 5, 7, 5},
    {"layout 4", {radar_mode_radar, 0}, {444, 2464}, {4608, 3584}, {36, 31}, {513, 1}, {0, 15}, {194, 112}, 2u, {radar_mode_game, 0}, 10, 6, 12, 5},
    {"layout 5", {radar_mode_radar, 0}, {471, 2374}, {4608, 3584}, {37, 32}, {513, 1}, {0, 15}, {211, 116}, 0u, {radar_mode_game, 0}, 16, 0, 17, 1},
    {"layout 6", {radar_mode_radar, 0}, {498, 2284}, {4608, 3584}, {38, 33}, {513, 1}, {0, 15}, {228, 120}, 1u, {radar_mode_game, 0}, 16, 5, 18, 5},
    {"layout 7", {radar_mode_radar, 0}, {525, 2194}, {4608, 3584}, {39, 34}, {513, 1}, {0, 15}, {245, 124}, 0u, {radar_mode_game, 0}, 21, 0, 23, 1},
    {"layout 8", {radar_mode_radar, 0}, {552, 2104}, {4608, 3584}, {40, 35}, {513, 1}, {0, 15}, {262, 128}, 1u, {radar_mode_game, 0}, 21, 5, 24, 5},
    {"layout 9", {radar_mode_radar, 0}, {579, 2014}, {4608, 3584}, {41, 36}, {513, 1}, {0, 15}, {279, 132}, 1u, {radar_mode_game, 0}, 26, 5, 29, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarModeChange radar_mode_changes[] = {
    {radar_mode_radar, 56, 0x0c},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5c},
    {radar_mode_radar, 64, 0x10},
    {radar_mode_radar, 68, 0x0c},
    {radar_mode_radar, 56, 0x11},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5c},
    {radar_mode_radar, 64, 0x15},
    {radar_mode_radar, 68, 0x0e},
    {radar_mode_radar, 56, 0x13},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5d},
    {radar_mode_radar, 64, 0x18},
    {radar_mode_radar, 68, 0x0f},
    {radar_mode_radar, 78, 0x01},
    {radar_mode_radar, 56, 0x19},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5c},
    {radar_mode_radar, 64, 0x1e},
    {radar_mode_radar, 68, 0x11},
    {radar_mode_radar, 56, 0x20},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5b},
    {radar_mode_radar, 64, 0x24},
    {radar_mode_radar, 68, 0x14},
    {radar_mode_radar, 56, 0x24},
    {radar_mode_radar, 57, 0x02},
    {radar_mode_radar, 60, 0x5a},
    {radar_mode_radar, 64, 0x27},
    {radar_mode_radar, 68, 0x15},
};
enum RadarModeCalled : uint8_t { radar_mode_calls_cancel, radar_mode_calls_rectangles, radar_mode_calls_pictures, radar_mode_calls_mapped, radar_mode_calls_markers };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarModeCall {
    RadarModeCalled called{};
    uint8_t argument_count{};
    RadarModeRef arguments[1]{};
    RadarModeRef result{};
};
inline constexpr RadarModeCall radar_mode_calls[] = {
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_cancel, 0, {}, {-1, 0}},
    {radar_mode_calls_rectangles, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_pictures, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_mapped, 1, {{radar_mode_radar, 0}}, {-1, 0}},
    {radar_mode_calls_markers, 1, {{radar_mode_radar, 0}}, {-1, 0}},
};
// End of reference cases hyvyrxtjvk.

// Reference cases, generated: set rkjmzvwrzq, 10 cases. Do not edit by hand.
enum RadarSwitchBuffer : int8_t { radar_switch_game, radar_switch_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarSwitchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarSwitchCase {
    const char* name{};
    RadarSwitchRef radar_ref{};
    uint8_t mode{};
    int32_t game_origin[2]{};
    int32_t game_divisor[2]{};
    int32_t game_size[2]{};
    int32_t radar_origin[2]{};
    int32_t radar_inset[2]{};
    int32_t radar_map[2]{};
    uint8_t radar_mode{};
    RadarSwitchRef world{};
    /// Index into radar_switch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_switch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarSwitchCase radar_switch_cases[] = {
    {"layout 0", {radar_switch_radar, 0}, 1u, {336, 2824}, {4608, 3584}, {32, 27}, {513, 1}, {0, 15}, {126, 96}, 0u, {radar_switch_game, 0}, 0, 6, 0, 5},
    {"layout 1", {radar_switch_radar, 0}, 0u, {363, 2734}, {4608, 3584}, {33, 28}, {513, 1}, {0, 15}, {143, 100}, 1u, {radar_switch_game, 0}, 6, 6, 5, 5},
    {"layout 2", {radar_switch_radar, 0}, 0u, {390, 2644}, {4608, 3584}, {34, 29}, {513, 1}, {0, 15}, {160, 104}, 0u, {radar_switch_game, 0}, 12, 0, 10, 0},
    {"layout 3", {radar_switch_radar, 0}, 1u, {417, 2554}, {4608, 3584}, {35, 30}, {513, 1}, {0, 15}, {177, 108}, 1u, {radar_switch_game, 0}, 12, 0, 10, 0},
    {"layout 4", {radar_switch_radar, 0}, 1u, {444, 2464}, {4608, 3584}, {36, 31}, {513, 1}, {0, 15}, {194, 112}, 2u, {radar_switch_game, 0}, 12, 6, 10, 5},
    {"layout 5", {radar_switch_radar, 0}, 1u, {471, 2374}, {4608, 3584}, {37, 32}, {513, 1}, {0, 15}, {211, 116}, 0u, {radar_switch_game, 0}, 18, 6, 15, 5},
    {"layout 6", {radar_switch_radar, 0}, 0u, {498, 2284}, {4608, 3584}, {38, 33}, {513, 1}, {0, 15}, {228, 120}, 1u, {radar_switch_game, 0}, 24, 6, 20, 5},
    {"layout 7", {radar_switch_radar, 0}, 1u, {525, 2194}, {4608, 3584}, {39, 34}, {513, 1}, {0, 15}, {245, 124}, 0u, {radar_switch_game, 0}, 30, 6, 25, 5},
    {"layout 8", {radar_switch_radar, 0}, 0u, {552, 2104}, {4608, 3584}, {40, 35}, {513, 1}, {0, 15}, {262, 128}, 1u, {radar_switch_game, 0}, 36, 6, 30, 5},
    {"layout 9", {radar_switch_radar, 0}, 1u, {579, 2014}, {4608, 3584}, {41, 36}, {513, 1}, {0, 15}, {279, 132}, 1u, {radar_switch_game, 0}, 42, 0, 35, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarSwitchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarSwitchChange radar_switch_changes[] = {
    {radar_switch_radar, 56, 0x0a},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5b},
    {radar_switch_radar, 64, 0x0e},
    {radar_switch_radar, 68, 0x0b},
    {radar_switch_radar, 78, 0x01},
    {radar_switch_radar, 56, 0x0c},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5c},
    {radar_switch_radar, 64, 0x10},
    {radar_switch_radar, 68, 0x0c},
    {radar_switch_radar, 78, 0x00},
    {radar_switch_radar, 56, 0x13},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5d},
    {radar_switch_radar, 64, 0x18},
    {radar_switch_radar, 68, 0x0f},
    {radar_switch_radar, 78, 0x01},
    {radar_switch_radar, 56, 0x16},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5c},
    {radar_switch_radar, 64, 0x1b},
    {radar_switch_radar, 68, 0x10},
    {radar_switch_radar, 78, 0x01},
    {radar_switch_radar, 56, 0x19},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5c},
    {radar_switch_radar, 64, 0x1e},
    {radar_switch_radar, 68, 0x11},
    {radar_switch_radar, 78, 0x00},
    {radar_switch_radar, 56, 0x1c},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5b},
    {radar_switch_radar, 64, 0x21},
    {radar_switch_radar, 68, 0x12},
    {radar_switch_radar, 78, 0x01},
    {radar_switch_radar, 56, 0x20},
    {radar_switch_radar, 57, 0x02},
    {radar_switch_radar, 60, 0x5b},
    {radar_switch_radar, 64, 0x24},
    {radar_switch_radar, 68, 0x14},
    {radar_switch_radar, 78, 0x00},
};
enum RadarSwitchCalled : uint8_t { radar_switch_calls_cancel, radar_switch_calls_rectangles, radar_switch_calls_pictures, radar_switch_calls_mapped, radar_switch_calls_markers };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarSwitchCall {
    RadarSwitchCalled called{};
    uint8_t argument_count{};
    RadarSwitchRef arguments[1]{};
    RadarSwitchRef result{};
};
inline constexpr RadarSwitchCall radar_switch_calls[] = {
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_cancel, 0, {}, {-1, 0}},
    {radar_switch_calls_rectangles, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_pictures, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_mapped, 1, {{radar_switch_radar, 0}}, {-1, 0}},
    {radar_switch_calls_markers, 1, {{radar_switch_radar, 0}}, {-1, 0}},
};
// End of reference cases rkjmzvwrzq.

// Reference cases, generated: set nqzhxgpmqp, 8 cases. Do not edit by hand.
enum RadarRectBuffer : int8_t { radar_rect_radar, radar_rect_match, radar_rect_display, radar_rect_window, radar_rect_holder, radar_rect_device };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarRectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarRectCase {
    RadarRectRef self{};
    int32_t radar_inset_x{};
    int32_t radar_inset_y{};
    int32_t radar_map_width{};
    int32_t radar_map_height{};
    uint8_t radar_expanded{};
    int32_t match_origin_x{};
    int32_t match_origin_y{};
    int32_t match_limit_x{};
    int32_t match_limit_y{};
    int32_t match_columns{};
    int32_t match_rows{};
    int32_t window_width{};
    int32_t window_height{};
    RadarRectRef game{};
    RadarRectRef video{};
    /// Index into radar_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarRectCase radar_rect_cases[] = {
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 0u, 11, 30, 1280, 2000, 20, 30, 640, 480, {radar_rect_match, 0}, {radar_rect_display, 0}, 0, 56, 0, 13},
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 0u, 11, 30, 1280, 2000, 20, 30, 800, 600, {radar_rect_match, 0}, {radar_rect_display, 0}, 56, 56, 13, 13},
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 1u, 11, 30, 1280, 2000, 20, 30, 640, 480, {radar_rect_match, 0}, {radar_rect_display, 0}, 112, 56, 26, 13},
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 1u, 11, 30, 1280, 2000, 20, 30, 321, 200, {radar_rect_match, 0}, {radar_rect_display, 0}, 168, 56, 39, 13},
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 1u, 11, 30, 1280, 2000, 20, 30, 512, 810, {radar_rect_match, 0}, {radar_rect_display, 0}, 224, 56, 52, 13},
    {{radar_rect_radar, 0}, 18, 0, 89, 126, 255u, 11, 30, 1280, 2000, 20, 30, 1280, 1024, {radar_rect_match, 0}, {radar_rect_display, 0}, 280, 56, 65, 13},
    {{radar_rect_radar, 0}, 0, 32, 126, 62, 1u, -99, 115, 2500, 1090, 31, 35, 652, 290, {radar_rect_match, 0}, {radar_rect_display, 0}, 336, 56, 78, 13},
    {{radar_rect_radar, 0}, 0, 0, 0, 0, 1u, 0, 0, 88, 17, 1, 1, 140, 110, {radar_rect_match, 0}, {radar_rect_display, 0}, 392, 56, 91, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarRectChange radar_rect_changes[] = {
    {radar_rect_radar, 0, 0x01},
    {radar_rect_radar, 1, 0x02},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x01},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x7e},
    {radar_rect_radar, 9, 0x00},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0x7e},
    {radar_rect_radar, 13, 0x00},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x01},
    {radar_rect_radar, 17, 0x02},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x7e},
    {radar_rect_radar, 33, 0x00},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x7e},
    {radar_rect_radar, 37, 0x00},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x13},
    {radar_rect_radar, 57, 0x02},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x02},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0xa1},
    {radar_rect_radar, 1, 0x02},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x01},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x7e},
    {radar_rect_radar, 9, 0x00},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0x7e},
    {radar_rect_radar, 13, 0x00},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0xa1},
    {radar_rect_radar, 17, 0x02},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x80},
    {radar_rect_radar, 33, 0x00},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x80},
    {radar_rect_radar, 37, 0x00},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0xb3},
    {radar_rect_radar, 57, 0x02},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x02},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x00},
    {radar_rect_radar, 9, 0x02},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0xb0},
    {radar_rect_radar, 13, 0x01},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x01},
    {radar_rect_radar, 17, 0x02},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x00},
    {radar_rect_radar, 33, 0x02},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x00},
    {radar_rect_radar, 37, 0x02},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x12},
    {radar_rect_radar, 57, 0x00},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x01},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0xc1},
    {radar_rect_radar, 9, 0x00},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0x98},
    {radar_rect_radar, 13, 0x00},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0xc2},
    {radar_rect_radar, 17, 0x00},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x00},
    {radar_rect_radar, 33, 0x01},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x00},
    {radar_rect_radar, 37, 0x01},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x12},
    {radar_rect_radar, 57, 0x00},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x01},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x80},
    {radar_rect_radar, 9, 0x01},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0xfa},
    {radar_rect_radar, 13, 0x02},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x81},
    {radar_rect_radar, 17, 0x01},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x80},
    {radar_rect_radar, 33, 0x01},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x00},
    {radar_rect_radar, 37, 0x02},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x12},
    {radar_rect_radar, 57, 0x00},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x01},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x80},
    {radar_rect_radar, 9, 0x04},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0xd0},
    {radar_rect_radar, 13, 0x03},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x81},
    {radar_rect_radar, 17, 0x04},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x00},
    {radar_rect_radar, 33, 0x02},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x00},
    {radar_rect_radar, 37, 0x02},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x12},
    {radar_rect_radar, 57, 0x00},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x01},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x16},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1e},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x0c},
    {radar_rect_radar, 9, 0x02},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0xf2},
    {radar_rect_radar, 13, 0x00},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x0d},
    {radar_rect_radar, 17, 0x02},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x00},
    {radar_rect_radar, 33, 0x02},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x00},
    {radar_rect_radar, 37, 0x02},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0xfc},
    {radar_rect_radar, 57, 0xff},
    {radar_rect_radar, 58, 0xff},
    {radar_rect_radar, 59, 0xff},
    {radar_rect_radar, 60, 0x26},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x18},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x1f},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
    {radar_rect_radar, 0, 0x00},
    {radar_rect_radar, 1, 0x00},
    {radar_rect_radar, 2, 0x00},
    {radar_rect_radar, 3, 0x00},
    {radar_rect_radar, 4, 0x00},
    {radar_rect_radar, 5, 0x00},
    {radar_rect_radar, 6, 0x00},
    {radar_rect_radar, 7, 0x00},
    {radar_rect_radar, 8, 0x0c},
    {radar_rect_radar, 9, 0x00},
    {radar_rect_radar, 10, 0x00},
    {radar_rect_radar, 11, 0x00},
    {radar_rect_radar, 12, 0x3e},
    {radar_rect_radar, 13, 0x00},
    {radar_rect_radar, 14, 0x00},
    {radar_rect_radar, 15, 0x00},
    {radar_rect_radar, 16, 0x0d},
    {radar_rect_radar, 17, 0x00},
    {radar_rect_radar, 18, 0x00},
    {radar_rect_radar, 19, 0x00},
    {radar_rect_radar, 20, 0x01},
    {radar_rect_radar, 21, 0x00},
    {radar_rect_radar, 22, 0x00},
    {radar_rect_radar, 23, 0x00},
    {radar_rect_radar, 24, 0x7e},
    {radar_rect_radar, 25, 0x00},
    {radar_rect_radar, 26, 0x00},
    {radar_rect_radar, 27, 0x00},
    {radar_rect_radar, 28, 0x7e},
    {radar_rect_radar, 29, 0x00},
    {radar_rect_radar, 30, 0x00},
    {radar_rect_radar, 31, 0x00},
    {radar_rect_radar, 32, 0x0c},
    {radar_rect_radar, 33, 0x00},
    {radar_rect_radar, 34, 0x00},
    {radar_rect_radar, 35, 0x00},
    {radar_rect_radar, 36, 0x3e},
    {radar_rect_radar, 37, 0x00},
    {radar_rect_radar, 38, 0x00},
    {radar_rect_radar, 39, 0x00},
    {radar_rect_radar, 56, 0x00},
    {radar_rect_radar, 57, 0x00},
    {radar_rect_radar, 58, 0x00},
    {radar_rect_radar, 59, 0x00},
    {radar_rect_radar, 60, 0x00},
    {radar_rect_radar, 61, 0x00},
    {radar_rect_radar, 62, 0x00},
    {radar_rect_radar, 63, 0x00},
    {radar_rect_radar, 64, 0x00},
    {radar_rect_radar, 65, 0x00},
    {radar_rect_radar, 66, 0x00},
    {radar_rect_radar, 67, 0x00},
    {radar_rect_radar, 68, 0x00},
    {radar_rect_radar, 69, 0x00},
    {radar_rect_radar, 70, 0x00},
    {radar_rect_radar, 71, 0x00},
};
enum RadarRectCalled : uint8_t { radar_rect_calls_holder, radar_rect_calls_acquire, radar_rect_calls_query, radar_rect_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarRectCall {
    RadarRectCalled called{};
    uint8_t argument_count{};
    RadarRectRef arguments[2]{};
    RadarRectRef result{};
};
inline constexpr RadarRectCall radar_rect_calls[] = {
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_acquire, 1, {{radar_rect_holder, 0}}, {radar_rect_device, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 1}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 2}}, {-1, 0}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 9}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 10}}, {-1, 1}},
    {radar_rect_calls_query, 2, {{radar_rect_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {radar_rect_calls_holder, 0, {}, {radar_rect_holder, 0}},
    {radar_rect_calls_leave, 1, {{radar_rect_holder, 0}}, {-1, 0}},
};
// End of reference cases nqzhxgpmqp.
// clang-format on

struct Renderer {
    std::span<const RadarRectCall> calls;
    KingdomsDrawHolder holder{};

    /// Take one expected device operation.
    RadarRectCall next(RadarRectCalled name) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == name);
        return call;
    }

    /// Bind the display to the recorded sequence of texture queries.
    core::HandlerDrawHooks bind() {
        core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_holder);
            OA_CHECK(call.argument_count == 0 && call.result.buffer == radar_rect_holder);
            return self.holder;
        };
        draw.acquire = [](void* context, KingdomsDrawHolder& object) -> oa_ref32 {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_acquire);
            OA_CHECK(&object == &self.holder && call.arguments[0].buffer == radar_rect_holder);
            OA_CHECK(call.result.buffer == radar_rect_device);
            return radar_rect_device;
        };
        draw.query_value = [](void* context, oa_ref32 device, int32_t selector) {
            const auto call = static_cast<Renderer*>(context)->next(radar_rect_calls_query);
            OA_CHECK(device == radar_rect_device && call.arguments[0].buffer == radar_rect_device);
            OA_CHECK(call.arguments[1].offset == selector && call.result.buffer == -1);
            return static_cast<int32_t>(call.result.offset);
        };
        draw.leave = [](void* context, KingdomsDrawHolder& object) {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_leave);
            OA_CHECK(&object == &self.holder && call.arguments[0].buffer == radar_rect_holder);
        };
        return draw;
    }
};

/// Compare the entire widget, including the previous fit and blink state.
void run(const RadarRectCase& row) {
    Renderer renderer{std::span{radar_rect_calls}.subspan(row.first_call, row.call_count)};
    KingdomsGame game{};
    game.view_x = row.match_origin_x;
    game.view_y = row.match_origin_y;
    game.screen_div_x = row.match_limit_x;
    game.screen_div_y = row.match_limit_y;
    game.view_columns = row.match_columns;
    game.view_rows = row.match_rows;
    hud::Radar radar{};
    std::fill_n(reinterpret_cast<uint8_t*>(&radar), sizeof(radar), 0x5a);
    radar.expanded = row.radar_expanded;
    radar.blink.panel.map_width = row.radar_map_width;
    radar.blink.panel.map_height = row.radar_map_height;
    radar.blink.panel.inset_x = row.radar_inset_x;
    radar.blink.panel.inset_y = row.radar_inset_y;
    auto expected = radar;
    for (auto change : std::span{radar_rect_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == radar_rect_radar && change.offset < sizeof(expected));
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    hud::render_radar_rectangles(game, radar, row.window_width, row.window_height, renderer.bind());
    OA_CHECK(renderer.calls.empty());
    OA_CHECK(std::memcmp(&radar, &expected, sizeof(radar)) == 0);
}

/// Captures the widget and callback order across a layout change.
struct LayoutLog {
    hud::Radar& radar;
    std::vector<RadarSwitchCalled> calls{};

    /// Verify every receiver as well as the operation.
    void add(RadarSwitchCalled name, hud::Radar& receiver) {
        OA_CHECK(&receiver == &radar);
        calls.push_back(name);
    }
};

/// Compare the complete widget after switching modes or resizing the display.
template <class Row, class Changes, class Calls>
void check_layout(const Row& row, const Changes& changes, const Calls& calls, int widget) {
    KingdomsGame game{};
    game.view_x = row.game_origin[0];
    game.view_y = row.game_origin[1];
    game.screen_div_x = row.game_divisor[0];
    game.screen_div_y = row.game_divisor[1];
    game.view_columns = row.game_size[0];
    game.view_rows = row.game_size[1];
    hud::Radar radar{};
    auto& panel = radar.blink.panel;
    panel.x = row.radar_origin[0];
    panel.y = row.radar_origin[1];
    panel.inset_x = row.radar_inset[0];
    panel.inset_y = row.radar_inset[1];
    panel.map_width = row.radar_map[0];
    panel.map_height = row.radar_map[1];
    radar.expanded = row.radar_mode;
    auto expected = radar;
    for (auto change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == widget && change.offset < sizeof(expected));
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    LayoutLog log{radar};
    hud::RadarLoad load{};
    load.context = &log;
    load.rectangles = [](void* p, hud::Radar& r) {
        static_cast<LayoutLog*>(p)->add(radar_switch_calls_rectangles, r);
    };
    load.pictures = [](void* p, hud::Radar& r) {
        static_cast<LayoutLog*>(p)->add(radar_switch_calls_pictures, r);
    };
    using Slot = oa::kingdoms::sim::core::tick::EffectSlot;
    const hud::RadarLayout layout{
        load,
        [](void* p) { static_cast<LayoutLog*>(p)->calls.push_back(radar_switch_calls_cancel); },
        [](void* p, Slot& blink) {
            auto& target = *static_cast<LayoutLog*>(p);
            OA_CHECK(&blink == &target.radar.blink);
            target.calls.push_back(radar_switch_calls_mapped);
        },
        [](void* p, Slot& blink) {
            auto& target = *static_cast<LayoutLog*>(p);
            OA_CHECK(&blink == &target.radar.blink);
            target.calls.push_back(radar_switch_calls_markers);
        }
    };
    if constexpr (requires { row.mode; })
        hud::set_radar_expanded(game, radar, row.mode, layout);
    else
        hud::render_set_radar_view_mode(game, radar, layout);
    OA_CHECK(std::memcmp(&radar, &expected, sizeof(radar)) == 0);
    OA_CHECK(log.calls.size() == row.call_count);
    for (size_t index = 0; index < std::min<size_t>(row.call_count, log.calls.size()); ++index) {
        const auto& call = calls[row.first_call + index];
        OA_CHECK(static_cast<int>(call.called) == log.calls[index]);
        if (log.calls[index] == radar_switch_calls_cancel)
            OA_CHECK(call.argument_count == 0);
        else
            OA_CHECK(
                call.argument_count == 1 && call.arguments[0].buffer == widget &&
                call.arguments[0].offset == 0
            );
    }
}
} // namespace

int main() {
    for (const auto& row : radar_switch_cases)
        check_layout(row, radar_switch_changes, radar_switch_calls, radar_switch_radar);
    for (const auto& row : radar_mode_cases)
        check_layout(row, radar_mode_changes, radar_mode_calls, radar_mode_radar);
    for (const auto& row : radar_rect_cases)
        run(row);
    return oa::test::check_exit_status();
}

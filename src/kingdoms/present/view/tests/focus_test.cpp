// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Camera tracking, glide, shake and final radar position.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;

// clang-format off
// Reference cases, generated: set gpnhynggwq, 2 cases. Do not edit by hand.
enum FocusClearBuffer : int8_t { focus_clear_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusClearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FocusClearCase {
    FocusClearRef game_unit{};
    FocusClearRef game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    FocusClearRef match{};
    /// Index into focus_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr FocusClearCase focus_clear_cases[] = {
    {{-1, 1435074832}, {-1, 292590507}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, -10, 0u, 511, 415, 4096, 8192, {focus_clear_game, 0}, 0, 10},
    {{-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, {focus_clear_game, 0}, 10, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FocusClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FocusClearChange focus_clear_changes[] = {
    {focus_clear_game, 85668, 0x00},
    {focus_clear_game, 85669, 0x00},
    {focus_clear_game, 85670, 0x00},
    {focus_clear_game, 85671, 0x00},
    {focus_clear_game, 85672, 0x00},
    {focus_clear_game, 85673, 0x00},
    {focus_clear_game, 85674, 0x00},
    {focus_clear_game, 85675, 0x00},
    {focus_clear_game, 85752, 0x00},
    {focus_clear_game, 85753, 0x00},
};
// End of reference cases gpnhynggwq.
// Reference cases, generated: set jtmsvwmtkn, 4 cases. Do not edit by hand.
enum FocusCenterBuffer : int8_t { focus_center_game, focus_center_point, focus_center_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusCenterRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FocusCenterCase {
    FocusCenterRef position{};
    int32_t glide{};
    FocusCenterRef game_unit{};
    FocusCenterRef game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    FocusCenterRef match{};
    /// Index into focus_center_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_center_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FocusCenterCase focus_center_cases[] = {
    {{focus_center_point, 0}, 1, {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 78643200, 2097152, 61603840, {focus_center_game, 0}, 0, 3, 0, 0},
    {{focus_center_point, 0}, 0, {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 137625600, -1, 61800447, {focus_center_game, 0}, 3, 8, 0, 2},
    {{focus_center_point, 0}, -3, {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, (-2147483647 - 1), 1, 0, {focus_center_game, 0}, 11, 4, 2, 0},
    {{focus_center_point, 0}, 0, {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, -1, 2147483647, (-2147483647 - 1), {focus_center_game, 0}, 15, 8, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FocusCenterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FocusCenterChange focus_center_changes[] = {
    {focus_center_game, 85720, 0xb1},
    {focus_center_game, 85724, 0xcd},
    {focus_center_game, 85725, 0x02},
    {focus_center_game, 85712, 0x35},
    {focus_center_game, 85713, 0x07},
    {focus_center_game, 85716, 0xe0},
    {focus_center_game, 85717, 0x02},
    {focus_center_game, 85720, 0x35},
    {focus_center_game, 85721, 0x07},
    {focus_center_game, 85724, 0xe0},
    {focus_center_game, 85725, 0x02},
    {focus_center_game, 85720, 0x00},
    {focus_center_game, 85721, 0x00},
    {focus_center_game, 85724, 0x00},
    {focus_center_game, 85725, 0x00},
    {focus_center_game, 85712, 0x00},
    {focus_center_game, 85713, 0x00},
    {focus_center_game, 85716, 0x61},
    {focus_center_game, 85717, 0x1e},
    {focus_center_game, 85720, 0x00},
    {focus_center_game, 85721, 0x00},
    {focus_center_game, 85724, 0x61},
    {focus_center_game, 85725, 0x1e},
};
enum FocusCenterCalled : uint8_t { focus_center_calls_radar, focus_center_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FocusCenterCall {
    FocusCenterCalled called{};
    uint8_t argument_count{};
    FocusCenterRef arguments[1]{};
    FocusCenterRef result{};
};
inline constexpr FocusCenterCall focus_center_calls[] = {
    {focus_center_calls_radar, 0, {}, {focus_center_widget, 0}},
    {focus_center_calls_refresh, 1, {{focus_center_widget, 0}}, {-1, 0}},
    {focus_center_calls_radar, 0, {}, {focus_center_widget, 0}},
    {focus_center_calls_refresh, 1, {{focus_center_widget, 0}}, {-1, 0}},
};
// End of reference cases jtmsvwmtkn.
// Reference cases, generated: set xnvmqpvnnr, 9 cases. Do not edit by hand.
enum FocusShakeBuffer : int8_t { focus_shake_game, focus_shake_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusShakeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FocusShakeCase {
    FocusShakeRef game_unit{};
    FocusShakeRef game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    uint32_t stream_seed{};
    FocusShakeRef match{};
    /// Index into focus_shake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_shake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FocusShakeCase focus_shake_cases[] = {
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 10, 9, 77, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 5u, {focus_shake_game, 0}, 0, 0, 0, 0},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 0, 0, 10, 91684864, -1507327, 106987519, 0, 2u, 511, 415, 4096, 8192, 10u, {focus_shake_game, 0}, 0, 1, 0, 0},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 8, -1, 15, 91684864, -1507327, 106987519, 0, 255u, 511, 415, 4096, 8192, 37u, {focus_shake_game, 0}, 1, 1, 0, 0},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 8, 5, 37, 91684864, -1507327, 106987519, 0, 1u, 511, 415, 4096, 8192, 1u, {focus_shake_game, 0}, 2, 7, 0, 2},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 8, 5, -37, 91684864, -1507327, 106987519, 0, 128u, 511, 415, 4096, 8192, 1809u, {focus_shake_game, 0}, 9, 7, 2, 2},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 1, 1, 0, 91684864, -1507327, 106987519, 0, 1u, 511, 415, 4096, 8192, 909u, {focus_shake_game, 0}, 16, 5, 4, 2},
    {{-1, 0}, {-1, 0}, 2147483647, (-2147483647 - 1), 840, 1220, 1, 1, 2147483647, 91684864, -1507327, 106987519, 0, 1u, 511, 415, 4096, 8192, 42u, {focus_shake_game, 0}, 21, 9, 6, 2},
    {{-1, 0}, {-1, 0}, (-2147483647 - 1), 2147483647, 840, 1220, 9, 9, 2147483647, 91684864, -1507327, 106987519, 0, 1u, 511, 415, 4096, 8192, 78u, {focus_shake_game, 0}, 30, 13, 8, 2},
    {{-1, 0}, {-1, 0}, 50, 80, 840, 1220, 33, 1, 65537, 91684864, -1507327, 106987519, 0, 1u, 511, 415, 4096, 8192, 0u, {focus_shake_game, 0}, 43, 13, 10, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FocusShakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FocusShakeChange focus_shake_changes[] = {
    {focus_shake_game, 85754, 0x00},
    {focus_shake_game, 85754, 0x00},
    {focus_shake_game, 85712, 0x27},
    {focus_shake_game, 85716, 0x51},
    {focus_shake_game, 85732, 0x04},
    {focus_shake_stream, 20, 0x83},
    {focus_shake_stream, 21, 0xf6},
    {focus_shake_stream, 22, 0x23},
    {focus_shake_stream, 23, 0xc8},
    {focus_shake_game, 85712, 0x39},
    {focus_shake_game, 85716, 0x4d},
    {focus_shake_game, 85732, 0x04},
    {focus_shake_stream, 20, 0x13},
    {focus_shake_stream, 21, 0xb6},
    {focus_shake_stream, 22, 0xc2},
    {focus_shake_stream, 23, 0x4e},
    {focus_shake_game, 85732, 0x00},
    {focus_shake_stream, 20, 0x6f},
    {focus_shake_stream, 21, 0xf6},
    {focus_shake_stream, 22, 0x64},
    {focus_shake_stream, 23, 0xb3},
    {focus_shake_game, 85714, 0xae},
    {focus_shake_game, 85715, 0x40},
    {focus_shake_game, 85718, 0x90},
    {focus_shake_game, 85719, 0x41},
    {focus_shake_game, 85732, 0x00},
    {focus_shake_stream, 20, 0xf4},
    {focus_shake_stream, 21, 0x9f},
    {focus_shake_stream, 22, 0x90},
    {focus_shake_stream, 23, 0x01},
    {focus_shake_game, 85712, 0x72},
    {focus_shake_game, 85713, 0x1c},
    {focus_shake_game, 85714, 0x04},
    {focus_shake_game, 85715, 0x79},
    {focus_shake_game, 85716, 0x8d},
    {focus_shake_game, 85717, 0xe3},
    {focus_shake_game, 85718, 0x8f},
    {focus_shake_game, 85719, 0x84},
    {focus_shake_game, 85732, 0x08},
    {focus_shake_stream, 20, 0x38},
    {focus_shake_stream, 21, 0x41},
    {focus_shake_stream, 22, 0x0f},
    {focus_shake_stream, 23, 0xe9},
    {focus_shake_game, 85712, 0x54},
    {focus_shake_game, 85713, 0xfc},
    {focus_shake_game, 85714, 0xff},
    {focus_shake_game, 85715, 0xff},
    {focus_shake_game, 85716, 0x43},
    {focus_shake_game, 85717, 0xfe},
    {focus_shake_game, 85718, 0xff},
    {focus_shake_game, 85719, 0xff},
    {focus_shake_game, 85732, 0x00},
    {focus_shake_stream, 20, 0x7a},
    {focus_shake_stream, 21, 0x8e},
    {focus_shake_stream, 22, 0x27},
    {focus_shake_stream, 23, 0x1e},
};
enum FocusShakeCalled : uint8_t { focus_shake_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FocusShakeCall {
    FocusShakeCalled called{};
    uint8_t argument_count{};
    FocusShakeRef arguments[1]{};
    FocusShakeRef result{};
};
inline constexpr FocusShakeCall focus_shake_calls[] = {
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
    {focus_shake_calls_draw, 0, {}, {focus_shake_stream, 0}},
};
// End of reference cases xnvmqpvnnr.
// Reference cases, generated: set yvxqgynxnz, 17 cases. Do not edit by hand.
enum FocusChaseBuffer : int8_t { focus_chase_game, focus_chase_unit, focus_chase_shot, focus_chase_stream, focus_chase_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusChaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FocusChaseCase {
    const char* name{};
    FocusChaseRef game_unit{};
    FocusChaseRef game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t unit_flags{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t stream_seed{};
    FocusChaseRef match{};
    /// Index into focus_chase_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_chase_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FocusChaseCase focus_chase_cases[] = {
    {"idle", {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 0, 0, 0, 2},
    {"hold before both links", {focus_chase_unit, 312}, {focus_chase_shot, 220}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 1, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 0, 8, 2, 2},
    {"signed countdown", {focus_chase_unit, 312}, {focus_chase_shot, 220}, 840, 1220, 840, 1220, 0, 0, 0, -6553600, 2147483647, (-2147483647 - 1), (-32767 - 1), 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 8, 10, 4, 2},
    {"shot before unit", {focus_chase_unit, 312}, {focus_chase_shot, 220}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 18, 5, 6, 2},
    {"unit", {focus_chase_unit, 312}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 23, 6, 8, 2},
    {"stale unit", {focus_chase_unit, 312}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 4278190079u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 29, 4, 10, 2},
    {"exact boundaries", {-1, 0}, {-1, 0}, 1320, 680, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 33, 4, 12, 2},
    {"opposite boundaries", {-1, 0}, {-1, 0}, 680, 1320, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 37, 4, 14, 2},
    {"over limit", {-1, 0}, {-1, 0}, 1321, 679, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 41, 4, 16, 2},
    {"opposite over limit", {-1, 0}, {-1, 0}, 679, 1321, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 45, 4, 18, 2},
    {"odd gaps", {-1, 0}, {-1, 0}, 1099, 901, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 49, 2, 20, 2},
    {"one pixel apart", {-1, 0}, {-1, 0}, 999, 1001, 1000, 1000, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 51, 0, 22, 2},
    {"clamp last", {-1, 0}, {-1, 0}, 2, 8180, 1, 8179, 5, 5, 100, 91684864, -1507327, 106987519, 0, 2u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 51, 8, 24, 4},
    {"active shake with focus", {focus_chase_unit, 312}, {-1, 0}, 840, 1220, 840, 1220, 17, 11, 149, 91684864, -1507327, 106987519, 0, 128u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 3434u, {focus_chase_game, 0}, 59, 11, 28, 4},
    {"expired shake", {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, -3, 0, 91684864, -1507327, 106987519, 0, 255u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 70, 1, 32, 2},
    {"wrapped gap", {-1, 0}, {-1, 0}, 2147483647, (-2147483647 - 1), (-2147483647 - 1), 2147483647, 0, 0, 0, 91684864, -1507327, 106987519, 0, 0u, 511, 415, 4096, 8192, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 71, 5, 34, 2},
    {"small map", {-1, 0}, {-1, 0}, 840, 1220, 840, 1220, 0, 0, 0, 91684864, -1507327, 106987519, 3, 0u, 511, 415, 256, 128, 73400320, 1769472, 102694935, 16777216u, 84738048, -1, 88342527, 1u, {focus_chase_game, 0}, 76, 17, 36, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FocusChaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FocusChaseChange focus_chase_changes[] = {
    {focus_chase_game, 85712, 0xe0},
    {focus_chase_game, 85716, 0x30},
    {focus_chase_game, 85717, 0x05},
    {focus_chase_game, 85720, 0x78},
    {focus_chase_game, 85721, 0x04},
    {focus_chase_game, 85724, 0x9c},
    {focus_chase_game, 85725, 0x05},
    {focus_chase_game, 85752, 0x00},
    {focus_chase_game, 85712, 0x08},
    {focus_chase_game, 85713, 0x02},
    {focus_chase_game, 85716, 0x04},
    {focus_chase_game, 85717, 0x06},
    {focus_chase_game, 85720, 0x00},
    {focus_chase_game, 85721, 0x00},
    {focus_chase_game, 85724, 0x61},
    {focus_chase_game, 85725, 0x1e},
    {focus_chase_game, 85752, 0xff},
    {focus_chase_game, 85753, 0x7f},
    {focus_chase_game, 85712, 0xab},
    {focus_chase_game, 85716, 0x9d},
    {focus_chase_game, 85720, 0x0e},
    {focus_chase_game, 85721, 0x04},
    {focus_chase_game, 85724, 0x75},
    {focus_chase_game, 85712, 0x54},
    {focus_chase_game, 85716, 0x03},
    {focus_chase_game, 85717, 0x05},
    {focus_chase_game, 85720, 0x61},
    {focus_chase_game, 85724, 0x42},
    {focus_chase_game, 85725, 0x05},
    {focus_chase_game, 85668, 0x00},
    {focus_chase_game, 85669, 0x00},
    {focus_chase_game, 85670, 0x00},
    {focus_chase_game, 85671, 0x00},
    {focus_chase_game, 85712, 0x88},
    {focus_chase_game, 85713, 0x04},
    {focus_chase_game, 85716, 0x48},
    {focus_chase_game, 85717, 0x03},
    {focus_chase_game, 85712, 0x48},
    {focus_chase_game, 85713, 0x03},
    {focus_chase_game, 85716, 0x88},
    {focus_chase_game, 85717, 0x04},
    {focus_chase_game, 85712, 0xe9},
    {focus_chase_game, 85713, 0x03},
    {focus_chase_game, 85716, 0xe7},
    {focus_chase_game, 85717, 0x03},
    {focus_chase_game, 85712, 0xe7},
    {focus_chase_game, 85713, 0x03},
    {focus_chase_game, 85716, 0xe9},
    {focus_chase_game, 85717, 0x03},
    {focus_chase_game, 85712, 0x1a},
    {focus_chase_game, 85716, 0xb6},
    {focus_chase_game, 85712, 0x00},
    {focus_chase_game, 85716, 0x61},
    {focus_chase_game, 85717, 0x1e},
    {focus_chase_game, 85732, 0x04},
    {focus_chase_stream, 20, 0x83},
    {focus_chase_stream, 21, 0xf6},
    {focus_chase_stream, 22, 0x23},
    {focus_chase_stream, 23, 0xc8},
    {focus_chase_game, 85712, 0x44},
    {focus_chase_game, 85716, 0x10},
    {focus_chase_game, 85717, 0x05},
    {focus_chase_game, 85720, 0x61},
    {focus_chase_game, 85724, 0x42},
    {focus_chase_game, 85725, 0x05},
    {focus_chase_game, 85732, 0x0a},
    {focus_chase_stream, 20, 0x34},
    {focus_chase_stream, 21, 0x17},
    {focus_chase_stream, 22, 0xf3},
    {focus_chase_stream, 23, 0x51},
    {focus_chase_game, 85754, 0x00},
    {focus_chase_game, 85712, 0x01},
    {focus_chase_game, 85713, 0x0e},
    {focus_chase_game, 85714, 0x00},
    {focus_chase_game, 85715, 0x00},
    {focus_chase_game, 85719, 0x00},
    {focus_chase_game, 85712, 0x01},
    {focus_chase_game, 85713, 0xff},
    {focus_chase_game, 85714, 0xff},
    {focus_chase_game, 85715, 0xff},
    {focus_chase_game, 85716, 0xe1},
    {focus_chase_game, 85717, 0xfe},
    {focus_chase_game, 85718, 0xff},
    {focus_chase_game, 85719, 0xff},
    {focus_chase_game, 85720, 0x01},
    {focus_chase_game, 85721, 0xff},
    {focus_chase_game, 85722, 0xff},
    {focus_chase_game, 85723, 0xff},
    {focus_chase_game, 85724, 0xe1},
    {focus_chase_game, 85725, 0xfe},
    {focus_chase_game, 85726, 0xff},
    {focus_chase_game, 85727, 0xff},
    {focus_chase_game, 85752, 0x02},
};
enum FocusChaseCalled : uint8_t { focus_chase_calls_draw, focus_chase_calls_radar, focus_chase_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FocusChaseCall {
    FocusChaseCalled called{};
    uint8_t argument_count{};
    FocusChaseRef arguments[1]{};
    FocusChaseRef result{};
};
inline constexpr FocusChaseCall focus_chase_calls[] = {
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_draw, 0, {}, {focus_chase_stream, 0}},
    {focus_chase_calls_draw, 0, {}, {focus_chase_stream, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_draw, 0, {}, {focus_chase_stream, 0}},
    {focus_chase_calls_draw, 0, {}, {focus_chase_stream, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
    {focus_chase_calls_radar, 0, {}, {focus_chase_widget, 0}},
    {focus_chase_calls_refresh, 1, {{focus_chase_widget, 0}}, {-1, 0}},
};
// End of reference cases yvxqgynxnz.
// clang-format on

/// Converts a shot reference into a one-based slot, or keeps a plain value.
template <class Ref>
uint32_t shot_slot(Ref ref) {
    constexpr uint32_t stride = 220;
    if (ref.buffer < 0)
        return static_cast<uint32_t>(ref.offset);
    OA_CHECK(ref.offset % stride == 0);
    return static_cast<uint32_t>(ref.offset / stride) + 1;
}

/// Restores the camera fields, leaving the rest of the match zeroed.
template <class Case>
KingdomsGame start(const Case& row, uint32_t unit_base) {
    KingdomsGame game{};
    game.unit_array_begin = unit_base;
    game.focus_unit = static_cast<uint32_t>(row.game_unit.offset);
    if (row.game_unit.buffer >= 0)
        game.focus_unit += unit_base;
    game.focus_object = shot_slot(row.game_object);
    game.view_x = row.game_x;
    game.view_y = row.game_y;
    game.view_target_x = row.game_target_x;
    game.view_target_y = row.game_target_y;
    game.shake_duration = row.game_duration;
    game.shake_remaining = row.game_remaining;
    game.shake_amplitude = row.game_amplitude;
    game.hold_x = static_cast<uint32_t>(row.game_hold_x);
    game.hold_y = row.game_hold_y;
    game.hold_z = static_cast<uint32_t>(row.game_hold_z);
    game.view_hold = row.game_ticks;
    game.shake_enabled = row.game_enabled;
    game.map_x = std::bit_cast<float>(row.game_width);
    game.map_y = std::bit_cast<float>(row.game_height);
    game.screen_div_x = row.game_max_x;
    game.screen_div_y = row.game_max_y;
    return game;
}

/// Compares the entire match and the four bytes of the generator state.
struct Camera {
    KingdomsGame game{};
    KingdomsGame expected{};
    uint32_t seed{};
    uint32_t expected_seed{};
    int32_t target_x{};
    int32_t target_y{};
    int refreshes{};

    /// Replays changes to the match and the runtime's random state.
    template <class Case, class Changes>
    Camera(
        const Case& row,
        const Changes& changes,
        int stream = -1,
        uint32_t initial = 0,
        uint32_t unit_base = 0
    )
        : game(start(row, unit_base)), expected(game), seed(initial), expected_seed(initial) {
        OA_CHECK(row.match.offset == 0);
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == row.match.buffer) {
                OA_CHECK(change.offset < sizeof expected);
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == stream && change.offset >= 20 && change.offset < 24);
                reinterpret_cast<uint8_t*>(&expected_seed)[change.offset - 20] = change.value;
            }
        }
        target_x = expected.view_target_x;
        target_y = expected.view_target_y;
    }

    /// Checks the clamped position, shake and target at the instant the radar sees them.
    static void refresh(void* context, const KingdomsGame& current) {
        auto& self = *static_cast<Camera*>(context);
        ++self.refreshes;
        OA_CHECK(&current == &self.game);
        OA_CHECK(self.seed == self.expected_seed);
        OA_CHECK(current.view_x == self.expected.view_x && current.view_y == self.expected.view_y);
        OA_CHECK(current.view_target_x == self.target_x && current.view_target_y == self.target_y);
    }

    /// Checks untouched fields too.
    void check() const {
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
        OA_CHECK(seed == expected_seed);
    }
};

/// Checks the two state lookups before radar acquisition, if shake was active.
template <class Calls, class Code>
void check_draws(Calls calls, Code draw, int stream, uint32_t initial, uint32_t final) {
    OA_CHECK(calls.size() == (initial == final ? 0u : 2u));
    for (const auto& call : calls) {
        OA_CHECK(call.called == draw && call.argument_count == 0);
        OA_CHECK(call.result.buffer == stream && call.result.offset == 0);
    }
}

/// Checks the lookup and projection served together by the radar callback.
template <class Calls, class Code>
void check_radar(Calls calls, Code radar, Code project, int widget, int count) {
    OA_CHECK(calls.size() == static_cast<std::size_t>(count) * 2);
    if (calls.empty())
        return;
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0].called == radar && calls[0].argument_count == 0);
    OA_CHECK(calls[0].result.buffer == widget && calls[0].result.offset == 0);
    OA_CHECK(calls[1].called == project && calls[1].argument_count == 1);
    OA_CHECK(calls[1].arguments[0].buffer == widget && calls[1].arguments[0].offset == 0);
}

/// Runs the full step with both kinds of tracked objects in the second slots.
void check_chase(const FocusChaseCase& row, uint32_t unit_base) {
    Camera state(row, focus_chase_changes, focus_chase_stream, row.stream_seed, unit_base);
    std::array<KingdomsUnit, 2> units{};
    std::array<KingdomsShot, 2> shots{};
    units[1].pos_x = row.unit_x;
    units[1].pos_y = row.unit_y;
    units[1].pos_z = row.unit_z;
    units[1].flags = row.unit_flags;
    shots[1].live_x = row.shot_x;
    shots[1].live_y = row.shot_y;
    shots[1].live_z = row.shot_z;
    view::render_chase_focus(state.game, units, shots, state.seed, {&state, Camera::refresh});
    state.check();
    const auto calls = std::span{focus_chase_calls}.subspan(row.first_call, row.call_count);
    OA_CHECK(calls.size() >= 2);
    check_draws(
        calls.first(calls.size() - 2),
        focus_chase_calls_draw,
        focus_chase_stream,
        row.stream_seed,
        state.seed
    );
    check_radar(
        calls.last(2),
        focus_chase_calls_radar,
        focus_chase_calls_refresh,
        focus_chase_widget,
        state.refreshes
    );
}

} // namespace

int main() {
    for (const auto& row : focus_clear_cases) {
        Camera state(row, focus_clear_changes);
        view::render_clear_view_focus(state.game);
        state.check();
    }
    for (const auto& row : focus_center_cases) {
        Camera state(row, focus_center_changes);
        state.target_x = state.game.view_target_x;
        state.target_y = state.game.view_target_y;
        OA_CHECK(row.position.buffer == focus_center_point && row.position.offset == 0);
        view::render_center_view_on_point(
            state.game,
            {row.point_x, row.point_y, row.point_z},
            row.glide,
            {&state, Camera::refresh}
        );
        state.check();
        check_radar(
            std::span{focus_center_calls}.subspan(row.first_call, row.call_count),
            focus_center_calls_radar,
            focus_center_calls_refresh,
            focus_center_widget,
            state.refreshes
        );
    }
    for (const auto& row : focus_shake_cases) {
        Camera state(row, focus_shake_changes, focus_shake_stream, row.stream_seed);
        view::render_shake_view(state.game, state.seed);
        state.check();
        check_draws(
            std::span{focus_shake_calls}.subspan(row.first_call, row.call_count),
            focus_shake_calls_draw,
            focus_shake_stream,
            row.stream_seed,
            state.seed
        );
    }
    for (const auto& row : focus_chase_cases) {
        check_chase(row, 1);
        check_chase(row, 4097);
    }
    return oa::test::check_exit_status();
}

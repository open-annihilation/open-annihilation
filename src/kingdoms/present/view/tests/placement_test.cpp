// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the whole match before and after placement, including when the radar is updated.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
using oa::kingdoms::KingdomsGame;
namespace view = oa::kingdoms::present::view;

// clang-format off
// Reference cases, generated: set wrkktjzthq, 18 cases. Do not edit by hand.
enum ViewPlaceBuffer : int8_t { view_place_game, view_place_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewPlaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewPlaceCase {
    int32_t x{};
    int32_t y{};
    int32_t glide{};
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    ViewPlaceRef match{};
    /// Index into view_place_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into view_place_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ViewPlaceCase view_place_cases[] = {
    {-1, 9999, 0, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 0, 11, 0, 2},
    {7552, 3616, 0, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 11, 12, 2, 2},
    {7553, (-2147483647 - 1), 0, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 23, 11, 4, 2},
    {0, -1, 0, -77, 88, 99, -100, 700, 630, 512, 300, {view_place_game, 0}, 34, 10, 6, 2},
    {1, 1, 0, -77, 88, 99, -100, 0, 0, 0, 0, {view_place_game, 0}, 44, 10, 8, 2},
    {-55, 0, 0, -77, 88, 99, -100, 1, 1, 0, 0, {view_place_game, 0}, 54, 10, 10, 2},
    {2147483647, 2147483647, 0, -77, 88, 99, -100, 1, -1, (-2147483647 - 1), 2147483647, {view_place_game, 0}, 64, 12, 12, 2},
    {3, 240, 0, -77, 88, 99, -100, 700, 100, 1024, 800, {view_place_game, 0}, 76, 10, 14, 2},
    {2147483647, (-2147483647 - 1), 0, -77, 88, 99, -100, -1, -10, 2147483647, 2147483647, {view_place_game, 0}, 86, 11, 16, 2},
    {-1, 9999, 1, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 97, 5, 18, 0},
    {7552, 3616, -1, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 102, 6, 18, 0},
    {7553, (-2147483647 - 1), 2, -77, 88, 99, -100, 640, 480, 8192, 4096, {view_place_game, 0}, 108, 6, 18, 0},
    {0, -1, 2147483647, -77, 88, 99, -100, 700, 630, 512, 300, {view_place_game, 0}, 114, 8, 18, 0},
    {1, 1, (-2147483647 - 1), -77, 88, 99, -100, 0, 0, 0, 0, {view_place_game, 0}, 122, 5, 18, 0},
    {-55, 0, 7, -77, 88, 99, -100, 1, 1, 0, 0, {view_place_game, 0}, 127, 2, 18, 0},
    {2147483647, 2147483647, 10, -77, 88, 99, -100, 1, -1, (-2147483647 - 1), 2147483647, {view_place_game, 0}, 129, 8, 18, 0},
    {3, 240, -5, -77, 88, 99, -100, 700, 100, 1024, 800, {view_place_game, 0}, 137, 5, 18, 0},
    {2147483647, (-2147483647 - 1), 1, -77, 88, 99, -100, -1, -10, 2147483647, 2147483647, {view_place_game, 0}, 142, 6, 18, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewPlaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewPlaceChange view_place_changes[] = {
    {view_place_game, 85712, 0x00},
    {view_place_game, 85713, 0x00},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0x20},
    {view_place_game, 85717, 0x0e},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0x20},
    {view_place_game, 85725, 0x0e},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x80},
    {view_place_game, 85713, 0x1d},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0x20},
    {view_place_game, 85717, 0x0e},
    {view_place_game, 85720, 0x80},
    {view_place_game, 85721, 0x1d},
    {view_place_game, 85724, 0x20},
    {view_place_game, 85725, 0x0e},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x80},
    {view_place_game, 85713, 0x1d},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0x00},
    {view_place_game, 85720, 0x80},
    {view_place_game, 85721, 0x1d},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x44},
    {view_place_game, 85716, 0x00},
    {view_place_game, 85720, 0x44},
    {view_place_game, 85721, 0xff},
    {view_place_game, 85722, 0xff},
    {view_place_game, 85723, 0xff},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x00},
    {view_place_game, 85713, 0x00},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x00},
    {view_place_game, 85713, 0x00},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0xff},
    {view_place_game, 85717, 0xff},
    {view_place_game, 85718, 0xff},
    {view_place_game, 85719, 0xff},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0xff},
    {view_place_game, 85712, 0xff},
    {view_place_game, 85715, 0x7f},
    {view_place_game, 85716, 0x00},
    {view_place_game, 85719, 0x80},
    {view_place_game, 85720, 0xff},
    {view_place_game, 85721, 0xff},
    {view_place_game, 85722, 0xff},
    {view_place_game, 85723, 0x7f},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x80},
    {view_place_game, 85712, 0x03},
    {view_place_game, 85713, 0x00},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x00},
    {view_place_game, 85716, 0xf0},
    {view_place_game, 85720, 0x03},
    {view_place_game, 85724, 0xf0},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85712, 0x00},
    {view_place_game, 85713, 0x00},
    {view_place_game, 85714, 0x00},
    {view_place_game, 85715, 0x80},
    {view_place_game, 85716, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85723, 0x80},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0x20},
    {view_place_game, 85725, 0x0e},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x80},
    {view_place_game, 85721, 0x1d},
    {view_place_game, 85724, 0x20},
    {view_place_game, 85725, 0x0e},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x80},
    {view_place_game, 85721, 0x1d},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x44},
    {view_place_game, 85721, 0xff},
    {view_place_game, 85722, 0xff},
    {view_place_game, 85723, 0xff},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85724, 0xff},
    {view_place_game, 85720, 0xff},
    {view_place_game, 85721, 0xff},
    {view_place_game, 85722, 0xff},
    {view_place_game, 85723, 0x7f},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x80},
    {view_place_game, 85720, 0x03},
    {view_place_game, 85724, 0xf0},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
    {view_place_game, 85720, 0x00},
    {view_place_game, 85723, 0x80},
    {view_place_game, 85724, 0x00},
    {view_place_game, 85725, 0x00},
    {view_place_game, 85726, 0x00},
    {view_place_game, 85727, 0x00},
};
enum ViewPlaceCalled : uint8_t { view_place_calls_radar, view_place_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ViewPlaceCall {
    ViewPlaceCalled called{};
    uint8_t argument_count{};
    ViewPlaceRef arguments[1]{};
    ViewPlaceRef result{};
};
inline constexpr ViewPlaceCall view_place_calls[] = {
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
    {view_place_calls_radar, 0, {}, {view_place_widget, 0}},
    {view_place_calls_refresh, 1, {{view_place_widget, 0}}, {-1, 0}},
};
// End of reference cases wrkktjzthq.
// Reference cases, generated: set skqmtzkkpx, 9 cases. Do not edit by hand.
enum ViewOriginBuffer : int8_t { view_origin_game, view_origin_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewOriginRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewOriginCase {
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    ViewOriginRef match{};
    /// Index into view_origin_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into view_origin_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ViewOriginCase view_origin_cases[] = {
    {-1, 9999, 99, -100, 640, 480, 8192, 4096, {view_origin_game, 0}, 0, 6, 0, 2},
    {7552, 3616, 99, -100, 640, 480, 8192, 4096, {view_origin_game, 0}, 6, 0, 2, 2},
    {7553, (-2147483647 - 1), 99, -100, 640, 480, 8192, 4096, {view_origin_game, 0}, 6, 2, 4, 2},
    {0, -1, 99, -100, 700, 630, 512, 300, {view_origin_game, 0}, 8, 8, 6, 2},
    {1, 1, 99, -100, 0, 0, 0, 0, {view_origin_game, 0}, 16, 2, 8, 2},
    {-55, 0, 99, -100, 1, 1, 0, 0, {view_origin_game, 0}, 18, 8, 10, 2},
    {2147483647, 2147483647, 99, -100, 1, -1, (-2147483647 - 1), 2147483647, {view_origin_game, 0}, 26, 4, 12, 2},
    {3, 240, 99, -100, 700, 100, 1024, 800, {view_origin_game, 0}, 30, 0, 14, 2},
    {2147483647, (-2147483647 - 1), 99, -100, -1, -10, 2147483647, 2147483647, {view_origin_game, 0}, 30, 5, 16, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewOriginChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewOriginChange view_origin_changes[] = {
    {view_origin_game, 85712, 0x00},
    {view_origin_game, 85713, 0x00},
    {view_origin_game, 85714, 0x00},
    {view_origin_game, 85715, 0x00},
    {view_origin_game, 85716, 0x20},
    {view_origin_game, 85717, 0x0e},
    {view_origin_game, 85712, 0x80},
    {view_origin_game, 85719, 0x00},
    {view_origin_game, 85712, 0x44},
    {view_origin_game, 85713, 0xff},
    {view_origin_game, 85714, 0xff},
    {view_origin_game, 85715, 0xff},
    {view_origin_game, 85716, 0x00},
    {view_origin_game, 85717, 0x00},
    {view_origin_game, 85718, 0x00},
    {view_origin_game, 85719, 0x00},
    {view_origin_game, 85712, 0x00},
    {view_origin_game, 85716, 0x00},
    {view_origin_game, 85712, 0x00},
    {view_origin_game, 85713, 0x00},
    {view_origin_game, 85714, 0x00},
    {view_origin_game, 85715, 0x00},
    {view_origin_game, 85716, 0xff},
    {view_origin_game, 85717, 0xff},
    {view_origin_game, 85718, 0xff},
    {view_origin_game, 85719, 0xff},
    {view_origin_game, 85716, 0x00},
    {view_origin_game, 85717, 0x00},
    {view_origin_game, 85718, 0x00},
    {view_origin_game, 85719, 0x80},
    {view_origin_game, 85712, 0x00},
    {view_origin_game, 85713, 0x00},
    {view_origin_game, 85714, 0x00},
    {view_origin_game, 85715, 0x80},
    {view_origin_game, 85719, 0x00},
};
enum ViewOriginCalled : uint8_t { view_origin_calls_radar, view_origin_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ViewOriginCall {
    ViewOriginCalled called{};
    uint8_t argument_count{};
    ViewOriginRef arguments[1]{};
    ViewOriginRef result{};
};
inline constexpr ViewOriginCall view_origin_calls[] = {
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
    {view_origin_calls_radar, 0, {}, {view_origin_widget, 0}},
    {view_origin_calls_refresh, 1, {{view_origin_widget, 0}}, {-1, 0}},
};
// End of reference cases skqmtzkkpx.
// Reference cases, generated: set swvkthtjgw, 9 cases. Do not edit by hand.
enum ViewTargetBuffer : int8_t { view_target_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewTargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewTargetCase {
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    ViewTargetRef match{};
    /// Index into view_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ViewTargetCase view_target_cases[] = {
    {-77, 88, -1, 9999, 640, 480, 8192, 4096, {view_target_game, 0}, 0, 6},
    {-77, 88, 7552, 3616, 640, 480, 8192, 4096, {view_target_game, 0}, 6, 0},
    {-77, 88, 7553, (-2147483647 - 1), 640, 480, 8192, 4096, {view_target_game, 0}, 6, 2},
    {-77, 88, 0, -1, 700, 630, 512, 300, {view_target_game, 0}, 8, 8},
    {-77, 88, 1, 1, 0, 0, 0, 0, {view_target_game, 0}, 16, 2},
    {-77, 88, -55, 0, 1, 1, 0, 0, {view_target_game, 0}, 18, 8},
    {-77, 88, 2147483647, 2147483647, 1, -1, (-2147483647 - 1), 2147483647, {view_target_game, 0}, 26, 4},
    {-77, 88, 3, 240, 700, 100, 1024, 800, {view_target_game, 0}, 30, 0},
    {-77, 88, 2147483647, (-2147483647 - 1), -1, -10, 2147483647, 2147483647, {view_target_game, 0}, 30, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewTargetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewTargetChange view_target_changes[] = {
    {view_target_game, 85720, 0x00},
    {view_target_game, 85721, 0x00},
    {view_target_game, 85722, 0x00},
    {view_target_game, 85723, 0x00},
    {view_target_game, 85724, 0x20},
    {view_target_game, 85725, 0x0e},
    {view_target_game, 85720, 0x80},
    {view_target_game, 85727, 0x00},
    {view_target_game, 85720, 0x44},
    {view_target_game, 85721, 0xff},
    {view_target_game, 85722, 0xff},
    {view_target_game, 85723, 0xff},
    {view_target_game, 85724, 0x00},
    {view_target_game, 85725, 0x00},
    {view_target_game, 85726, 0x00},
    {view_target_game, 85727, 0x00},
    {view_target_game, 85720, 0x00},
    {view_target_game, 85724, 0x00},
    {view_target_game, 85720, 0x00},
    {view_target_game, 85721, 0x00},
    {view_target_game, 85722, 0x00},
    {view_target_game, 85723, 0x00},
    {view_target_game, 85724, 0xff},
    {view_target_game, 85725, 0xff},
    {view_target_game, 85726, 0xff},
    {view_target_game, 85727, 0xff},
    {view_target_game, 85724, 0x00},
    {view_target_game, 85725, 0x00},
    {view_target_game, 85726, 0x00},
    {view_target_game, 85727, 0x80},
    {view_target_game, 85720, 0x00},
    {view_target_game, 85721, 0x00},
    {view_target_game, 85722, 0x00},
    {view_target_game, 85723, 0x80},
    {view_target_game, 85727, 0x00},
};
// End of reference cases swvkthtjgw.
// clang-format on

/// The visible map has moved at this point, but the target has yet to catch up.
struct Refresh {
    int32_t x{};
    int32_t y{};
    int32_t target_x{};
    int32_t target_y{};
    unsigned count{};

    /// Checks the clamped origin and previous target as seen by the radar.
    static void project(void* context, const KingdomsGame& game) {
        auto& state = *static_cast<Refresh*>(context);
        ++state.count;
        OA_CHECK(game.view_x == state.x && game.view_y == state.y);
        OA_CHECK(game.view_target_x == state.target_x && game.view_target_y == state.target_y);
    }
};

/// Checks that each refresh obtains the widget before projecting onto that same widget.
template <class Case, class Calls, class Called>
void check_refresh(
    const Case& sample, const Calls& calls, Called radar, Called project, int widget, unsigned count
) {
    const auto steps = std::span{calls}.subspan(sample.first_call, sample.call_count);
    OA_CHECK(steps.size() == 2 * count);
    if (steps.empty())
        return;
    OA_CHECK(steps.size() == 2);
    OA_CHECK(steps[0].called == radar && steps[0].argument_count == 0);
    OA_CHECK(steps[0].result.buffer == widget && steps[0].result.offset == 0);
    OA_CHECK(steps[1].called == project && steps[1].argument_count == 1);
    OA_CHECK(steps[1].arguments[0].buffer == widget && steps[1].arguments[0].offset == 0);
}

/// Compares all bytes, including untouched camera state and neighbouring match fields.
template <class Case, class Changes, class Run>
void check_match(const Case& sample, const Changes& changes, Run run) {
    KingdomsGame actual{};
    std::memset(static_cast<void*>(&actual), 0x5a, sizeof actual);
    actual.view_x = sample.game_origin_x;
    actual.view_y = sample.game_origin_y;
    actual.view_target_x = sample.game_target_x;
    actual.view_target_y = sample.game_target_y;
    actual.map_x = std::bit_cast<float>(sample.game_width);
    actual.map_y = std::bit_cast<float>(sample.game_height);
    actual.screen_div_x = sample.game_limit_x;
    actual.screen_div_y = sample.game_limit_y;

    auto expected = actual;
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == sample.match.buffer);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    Refresh refresh{expected.view_x, expected.view_y, actual.view_target_x, actual.view_target_y};
    run(actual, refresh);
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

} // namespace

int main() {
    for (const auto& sample : view_place_cases) {
        check_match(sample, view_place_changes, [&](KingdomsGame& game, Refresh& refresh) {
            view::ViewRadarHooks hooks{};
            if (sample.call_count > 0)
                hooks = {&refresh, Refresh::project};
            view::render_set_view_or_target(game, sample.x, sample.y, sample.glide, hooks);
            check_refresh(
                sample,
                view_place_calls,
                view_place_calls_radar,
                view_place_calls_refresh,
                view_place_widget,
                refresh.count
            );
        });
    }
    for (const auto& sample : view_origin_cases) {
        check_match(sample, view_origin_changes, [&](KingdomsGame& game, Refresh& refresh) {
            view::render_clamp_view_origin(game, {&refresh, Refresh::project});
            check_refresh(
                sample,
                view_origin_calls,
                view_origin_calls_radar,
                view_origin_calls_refresh,
                view_origin_widget,
                refresh.count
            );
        });
    }
    for (const auto& sample : view_target_cases) {
        check_match(sample, view_target_changes, [](KingdomsGame& game, Refresh&) {
            view::render_clamp_view_target(game);
        });
    }
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The meta console's map window: the territory under a press, the window a
// press on the small map brings, the small map's pixels, and the window's
// moves, flash and tint, each against the cases recorded for it.

#include "map_move_cases.hpp"
#include "map_view.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_ui_screens_by_meta;
using oa::boneyards::kingdoms_crusades::ColourPicture;
using oa::boneyards::kingdoms_crusades::Owner;
using oa::boneyards::kingdoms_crusades::PaintedMap;
using oa::boneyards::kingdoms_crusades::Territory;

// clang-format off
// Reference cases, generated: set vzmvtswgyy, 18 cases. Do not edit by hand.
enum AimViewBuffer : int8_t { aim_view_console, aim_view_border, aim_view_grid };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AimViewCase {
    const char* name{};
    AimViewRef object{};
    uint32_t x{};
    uint32_t y{};
    AimViewRef console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    AimViewRef console_border{};
    int32_t border_width{};
    int32_t border_height{};
    AimViewRef shown{};
    uint8_t result{};
    /// Index into aim_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into aim_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AimViewCase aim_view_cases[] = {
    {"press 0 0", {aim_view_console, 0}, 450u, 112u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 0, 2, 0, 2},
    {"press 80 51", {aim_view_console, 0}, 530u, 163u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 2, 4, 2, 2},
    {"press 160 103", {aim_view_console, 0}, 610u, 215u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 6, 4, 4, 2},
    {"press 21 15", {aim_view_console, 0}, 471u, 127u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 10, 2, 6, 2},
    {"press 22 16", {aim_view_console, 0}, 472u, 128u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 12, 2, 8, 2},
    {"press 23 17", {aim_view_console, 0}, 473u, 129u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 14, 2, 10, 2},
    {"press 137 87", {aim_view_console, 0}, 587u, 199u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 16, 4, 12, 2},
    {"press 138 87", {aim_view_console, 0}, 588u, 199u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 20, 4, 14, 2},
    {"press 139 88", {aim_view_console, 0}, 589u, 200u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 24, 4, 16, 2},
    {"press 138 89", {aim_view_console, 0}, 588u, 201u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 28, 4, 18, 2},
    {"press 50 28", {aim_view_console, 0}, 500u, 140u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 32, 3, 20, 2},
    {"press -1 0", {aim_view_console, 0}, 449u, 112u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 0u, 35, 0, 22, 0},
    {"press 0 -1", {aim_view_console, 0}, 450u, 111u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 0u, 35, 0, 22, 0},
    {"press 161 38", {aim_view_console, 0}, 611u, 150u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 0u, 35, 0, 22, 0},
    {"press 50 104", {aim_view_console, 0}, 500u, 216u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 0u, 35, 0, 22, 0},
    {"press 87 68", {aim_view_console, 0}, 537u, 180u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 35, 4, 22, 2},
    {"press 111 21", {aim_view_console, 0}, 561u, 133u, {aim_view_grid, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 1u, 39, 3, 24, 2},
    {"no map", {aim_view_console, 0}, 500u, 150u, {-1, 0}, 1672u, 1083u, 160u, 103u, 412u, 262u, 3u, 4u, {aim_view_border, 0}, 44, 31, {aim_view_console, 0}, 0u, 42, 0, 26, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AimViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AimViewChange aim_view_changes[] = {
    {aim_view_console, 5995, 0x00},
    {aim_view_console, 5999, 0x00},
    {aim_view_console, 5995, 0x5e},
    {aim_view_console, 5996, 0x02},
    {aim_view_console, 5999, 0x7a},
    {aim_view_console, 6000, 0x01},
    {aim_view_console, 5995, 0xec},
    {aim_view_console, 5996, 0x04},
    {aim_view_console, 5999, 0x30},
    {aim_view_console, 6000, 0x03},
    {aim_view_console, 5995, 0x00},
    {aim_view_console, 5999, 0x00},
    {aim_view_console, 5995, 0x00},
    {aim_view_console, 5999, 0x0a},
    {aim_view_console, 5995, 0x0a},
    {aim_view_console, 5999, 0x15},
    {aim_view_console, 5995, 0xb1},
    {aim_view_console, 5996, 0x04},
    {aim_view_console, 5999, 0xf5},
    {aim_view_console, 6000, 0x02},
    {aim_view_console, 5995, 0xbc},
    {aim_view_console, 5996, 0x04},
    {aim_view_console, 5999, 0xf5},
    {aim_view_console, 6000, 0x02},
    {aim_view_console, 5995, 0xec},
    {aim_view_console, 5996, 0x04},
    {aim_view_console, 5999, 0x30},
    {aim_view_console, 6000, 0x03},
    {aim_view_console, 5995, 0xbc},
    {aim_view_console, 5996, 0x04},
    {aim_view_console, 5999, 0x30},
    {aim_view_console, 6000, 0x03},
    {aim_view_console, 5995, 0x24},
    {aim_view_console, 5996, 0x01},
    {aim_view_console, 5999, 0x88},
    {aim_view_console, 5995, 0xa7},
    {aim_view_console, 5996, 0x02},
    {aim_view_console, 5999, 0x2d},
    {aim_view_console, 6000, 0x02},
    {aim_view_console, 5995, 0xa2},
    {aim_view_console, 5996, 0x03},
    {aim_view_console, 5999, 0x3f},
};
enum AimViewCalled : uint8_t { aim_view_calls_redraw, aim_view_calls_move_border };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AimViewCall {
    AimViewCalled called{};
    uint8_t argument_count{};
    AimViewRef arguments[3]{};
    AimViewRef result{};
};
inline constexpr AimViewCall aim_view_calls[] = {
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 450}, {-1, 112}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 507}, {-1, 147}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 570}, {-1, 189}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 450}, {-1, 112}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 450}, {-1, 112}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 450}, {-1, 113}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 564}, {-1, 183}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 565}, {-1, 183}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 570}, {-1, 189}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 565}, {-1, 189}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 477}, {-1, 124}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 514}, {-1, 164}}, {-1, 0}},
    {aim_view_calls_redraw, 2, {{aim_view_console, 0}, {-1, 1}}, {-1, 1}},
    {aim_view_calls_move_border, 3, {{aim_view_border, 0}, {-1, 538}, {-1, 117}}, {-1, 0}},
};
// End of reference cases vzmvtswgyy.

// Reference cases, generated: set jkhgvzvqkg, 14 cases. Do not edit by hand.
enum TerritoryPressBuffer : int8_t { territory_press_console, territory_press_window, territory_press_territory, territory_press_list, territory_press_grid };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TerritoryPressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TerritoryPressCase {
    const char* name{};
    TerritoryPressRef object{};
    uint32_t x{};
    uint32_t y{};
    uint32_t kind{};
    TerritoryPressRef console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    uint32_t console_view_width{};
    uint32_t console_view_height{};
    uint32_t console_view_x{};
    uint32_t console_view_y{};
    TerritoryPressRef console_window{};
    uint8_t console_told_contested{};
    uint8_t console_told_held{};
    uint32_t window_x{};
    uint32_t window_y{};
    int32_t territory_owner{};
    TerritoryPressRef list_territories[4]{};
    TerritoryPressRef territories{};
    uint8_t result{};
    /// Index into territory_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TerritoryPressCase territory_press_cases[] = {
    {"corner", {territory_press_console, 0}, 28u, 114u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 0, 1},
    {"beside the corner cell", {territory_press_console, 0}, 30u, 114u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 1, 0},
    {"second pixel of a cell", {territory_press_console, 0}, 29u, 115u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 1, 1},
    {"odd row pair", {territory_press_console, 0}, 40u, 120u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 2, 1},
    {"moved view", {territory_press_console, 0}, 100u, 200u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 7u, 5u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 3, 1},
    {"moved view, next column", {territory_press_console, 0}, 101u, 200u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 7u, 5u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 4, 0},
    {"right edge", {territory_press_console, 0}, 440u, 150u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 9u, 3u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 4, 1},
    {"past the right edge", {territory_press_console, 0}, 441u, 150u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 9u, 3u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 5, 0},
    {"bottom edge", {territory_press_console, 0}, 60u, 376u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 3u, 2u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 5, 1},
    {"past the bottom", {territory_press_console, 0}, 60u, 377u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 3u, 2u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 6, 0},
    {"left of the window", {territory_press_console, 0}, 27u, 120u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 6, 0},
    {"above the window", {territory_press_console, 0}, 40u, 113u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 0u, 6, 0},
    {"held territory", {territory_press_console, 0}, 40u, 120u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 1, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 6, 0},
    {"held by the other side", {territory_press_console, 0}, 40u, 120u, 0u, {territory_press_grid, 0}, 431u, 300u, 160u, 103u, 412u, 262u, 0u, 0u, {territory_press_window, 0}, 1u, 1u, 28u, 114u, 2, {{-1, 0}, {-1, 0}, {-1, 0}, {territory_press_territory, 0}}, {territory_press_list, 0}, 1u, 6, 0},
};
enum TerritoryPressCalled : uint8_t { territory_press_calls_select };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TerritoryPressCall {
    TerritoryPressCalled called{};
    uint8_t argument_count{};
    TerritoryPressRef arguments[2]{};
    TerritoryPressRef result{};
};
inline constexpr TerritoryPressCall territory_press_calls[] = {
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
    {territory_press_calls_select, 2, {{territory_press_console, 0}, {-1, 3}}, {-1, 1}},
};
// End of reference cases jkhgvzvqkg.

// Reference cases, generated: set vpwrrrxjgw, 4 cases. Do not edit by hand.
enum SmallMapBuffer : int8_t { small_map_console, small_map_rows, small_map_pixels, small_map_grid, small_map_small };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmallMapRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SmallMapCase {
    const char* name{};
    SmallMapRef object{};
    uint32_t make{};
    SmallMapRef console_grid{};
    uint32_t console_map_width{};
    uint32_t console_map_height{};
    uint32_t console_small_width{};
    uint32_t console_small_height{};
    SmallMapRef console_rows{};
    SmallMapRef console_small{};
    int32_t console_selected{};
    SmallMapRef rows_row[13]{};
    /// Index into small_map_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SmallMapCase small_map_cases[] = {
    {"selected", {small_map_console, 0}, 1u, {small_map_grid, 0}, 21u, 13u, 4u, 3u, {small_map_rows, 0}, {small_map_small, 0}, 1, {{small_map_pixels, 0}, {small_map_pixels, 42}, {small_map_pixels, 84}, {small_map_pixels, 126}, {small_map_pixels, 168}, {small_map_pixels, 210}, {small_map_pixels, 252}, {small_map_pixels, 294}, {small_map_pixels, 336}, {small_map_pixels, 378}, {small_map_pixels, 420}, {small_map_pixels, 462}, {small_map_pixels, 504}}, 0, 24},
    {"none selected", {small_map_console, 0}, 1u, {small_map_grid, 0}, 21u, 13u, 4u, 3u, {small_map_rows, 0}, {small_map_small, 0}, -1, {{small_map_pixels, 0}, {small_map_pixels, 42}, {small_map_pixels, 84}, {small_map_pixels, 126}, {small_map_pixels, 168}, {small_map_pixels, 210}, {small_map_pixels, 252}, {small_map_pixels, 294}, {small_map_pixels, 336}, {small_map_pixels, 378}, {small_map_pixels, 420}, {small_map_pixels, 462}, {small_map_pixels, 504}}, 24, 23},
    {"whole steps", {small_map_console, 0}, 1u, {small_map_grid, 0}, 16u, 12u, 4u, 3u, {small_map_rows, 0}, {small_map_small, 0}, 0, {{small_map_pixels, 0}, {small_map_pixels, 32}, {small_map_pixels, 64}, {small_map_pixels, 96}, {small_map_pixels, 128}, {small_map_pixels, 160}, {small_map_pixels, 192}, {small_map_pixels, 224}, {small_map_pixels, 256}, {small_map_pixels, 288}, {small_map_pixels, 320}, {small_map_pixels, 352}, {-1, 0}}, 47, 22},
    {"one to one", {small_map_console, 0}, 1u, {small_map_grid, 0}, 5u, 4u, 5u, 4u, {small_map_rows, 0}, {small_map_small, 0}, 2, {{small_map_pixels, 0}, {small_map_pixels, 10}, {small_map_pixels, 20}, {small_map_pixels, 30}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 69, 40},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SmallMapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SmallMapChange small_map_changes[] = {
    {small_map_small, 0, 0x2f},
    {small_map_small, 1, 0xba},
    {small_map_small, 2, 0xec},
    {small_map_small, 3, 0xc5},
    {small_map_small, 4, 0x52},
    {small_map_small, 5, 0xc2},
    {small_map_small, 6, 0xb0},
    {small_map_small, 7, 0xd1},
    {small_map_small, 8, 0x73},
    {small_map_small, 9, 0xba},
    {small_map_small, 10, 0x17},
    {small_map_small, 11, 0xba},
    {small_map_small, 12, 0x52},
    {small_map_small, 13, 0xba},
    {small_map_small, 14, 0x0d},
    {small_map_small, 15, 0xc6},
    {small_map_small, 16, 0x5a},
    {small_map_small, 17, 0xce},
    {small_map_small, 18, 0xf5},
    {small_map_small, 19, 0xb9},
    {small_map_small, 20, 0x16},
    {small_map_small, 21, 0xde},
    {small_map_small, 22, 0xd0},
    {small_map_small, 23, 0xc1},
    {small_map_small, 0, 0x91},
    {small_map_small, 1, 0xbd},
    {small_map_small, 2, 0xcd},
    {small_map_small, 3, 0xc5},
    {small_map_small, 4, 0x2d},
    {small_map_small, 5, 0xc2},
    {small_map_small, 6, 0xae},
    {small_map_small, 7, 0xc1},
    {small_map_small, 8, 0x11},
    {small_map_small, 9, 0xba},
    {small_map_small, 10, 0x14},
    {small_map_small, 11, 0xc6},
    {small_map_small, 12, 0x11},
    {small_map_small, 13, 0xc2},
    {small_map_small, 14, 0xad},
    {small_map_small, 15, 0xc1},
    {small_map_small, 16, 0xf0},
    {small_map_small, 17, 0xbd},
    {small_map_small, 18, 0xce},
    {small_map_small, 19, 0xc5},
    {small_map_small, 21, 0xbd},
    {small_map_small, 22, 0xce},
    {small_map_small, 23, 0xc5},
    {small_map_small, 0, 0xd1},
    {small_map_small, 1, 0xb5},
    {small_map_small, 3, 0xad},
    {small_map_small, 4, 0xb9},
    {small_map_small, 5, 0xd1},
    {small_map_small, 6, 0xce},
    {small_map_small, 7, 0xbd},
    {small_map_small, 8, 0x30},
    {small_map_small, 9, 0xca},
    {small_map_small, 11, 0xc9},
    {small_map_small, 12, 0x3b},
    {small_map_small, 13, 0xe2},
    {small_map_small, 14, 0xd0},
    {small_map_small, 15, 0xc9},
    {small_map_small, 16, 0x3c},
    {small_map_small, 17, 0xce},
    {small_map_small, 18, 0xfb},
    {small_map_small, 19, 0xc5},
    {small_map_small, 20, 0xb6},
    {small_map_small, 21, 0xb9},
    {small_map_small, 22, 0xd6},
    {small_map_small, 23, 0xc9},
    {small_map_small, 0, 0x7d},
    {small_map_small, 1, 0xd9},
    {small_map_small, 2, 0xc8},
    {small_map_small, 3, 0xf0},
    {small_map_small, 4, 0x15},
    {small_map_small, 5, 0xbd},
    {small_map_small, 6, 0xc7},
    {small_map_small, 7, 0xb5},
    {small_map_small, 8, 0x17},
    {small_map_small, 9, 0xa4},
    {small_map_small, 10, 0xc7},
    {small_map_small, 11, 0xdc},
    {small_map_small, 12, 0xc3},
    {small_map_small, 13, 0xb6},
    {small_map_small, 14, 0xf8},
    {small_map_small, 15, 0xdd},
    {small_map_small, 16, 0x58},
    {small_map_small, 17, 0xfe},
    {small_map_small, 18, 0x67},
    {small_map_small, 19, 0x8d},
    {small_map_small, 20, 0x2e},
    {small_map_small, 21, 0x8b},
    {small_map_small, 22, 0x20},
    {small_map_small, 23, 0xc9},
    {small_map_small, 24, 0xd3},
    {small_map_small, 25, 0xc3},
    {small_map_small, 26, 0xff},
    {small_map_small, 27, 0x97},
    {small_map_small, 28, 0xd0},
    {small_map_small, 29, 0xd5},
    {small_map_small, 30, 0x20},
    {small_map_small, 31, 0x81},
    {small_map_small, 32, 0xda},
    {small_map_small, 33, 0xd4},
    {small_map_small, 34, 0x22},
    {small_map_small, 35, 0xbb},
    {small_map_small, 36, 0x28},
    {small_map_small, 37, 0xf6},
    {small_map_small, 38, 0x33},
    {small_map_small, 39, 0x95},
};
// End of reference cases vpwrrrxjgw.

/// The cell of the territory grid that holds territory 3 in each press case.
constexpr std::size_t kMarkedCell[] = {0, 0, 0, 652, 9736, 9736, 4304, 4305, 28463, 28463, 646, 6, 652, 652};
/// The painted pixels and the territory grid of each small map case, two
/// hexadecimal digits a byte, low byte first.
constexpr const char* kPixels[] = {
    "0ca569fdc8cafaadbfaab9c216a88b88f8eeb8f87799a1b2a2ce93a2d09f54fbd7955dd36fd9c0fd4e9613fc7fae7180f8bd71dba9cde38674def1f083ea5fe226ca9de4c8c0d08693da89cccc9cb9be69ccb58b82b653812edba39f769250d6d5864ee7c2e9a5800bcde9da78b2ec97edf561ed638684994ae8bdded4fbc49345d739930eea29f2aae482e02ada858ba5fbd1dd2abe3d95fc8bc0e398f10bd769b0e6ac8bed30efbba39dd87dc778a943b2d4c1d6f51db812e4d9a5339797bf489618d5e0fc00cac9a3c3d428af37f0bce3ecfbb2c902bb5c9d8d93fdb43cc134dbd18f2aafb7a499c93e8a67d7ffc721ee31c994e4acee4eba6de4568a4386e29b4bb57ff269a66f821fa3c9cdf694b48c58f8d7dcf69bbe9011bd11c0e78642ed2a876ee4e0c2b88d0eb6179e27ff17db47a64a9c3eb7179fe5caa4efc7b7038fe8b2faa76ad674e3258772f1aa942dbf97ed7bff45e7fa9d34985e90d3c774b74dea57b620c5f3dacd84d3c5189471ff23c01d8a2dd2c4c71c86f0a9948823d55ce332cc2d902792fdb94bb64eff15cea0f449d30ab183820493589a26e4c6b21ce9e9e3e7af3b90deefec8c8784be8955d9938300eb30dcf3ce74f6bfb219ec6bd87ff9f0a9f8de3cb5d5f42ccaddba4bacd3d81dd353efd2c85adb0abd449241d164f9a5f72cdadb9659bfa1f303af00f83ac8b6c9b1f6489c21a4c6e0128ace907bb68afd4b801dea80ac4ba109959cbad19b1c9e2d94418153e7d58d45ef",
    "36ebb3e461a9998137e639f660fd59aa0aff38f60183bedec19544d768aa58d509ae25a96cee809effc635f43af930a415de6ab24ae08ad8f2ff49c8e0885dfa3bdea7a2449baeb96bf8d9d152ddedb46799fac5489d7ab3748237c81cce62ad47bdecb52cb969816cf58eba0dccacf303c3a5be1584c9a4f18251f89e879bb0e2ea20cfaab44c84d1e1aeb77abfd99dd4aaf6adf995b0f936c96bb10bec12c7ec83ffeed2f361ffda9cbeb10fe4cdb3c9bc8bfc57a8ddb4a3c559a8b3d7d7a324fd78fb13e002b518b8f59846ea1cfe989a6cb3deadf3899ac6ead65dfeff8a5cda11c79dd4b9c6c4daa5dcb1b637d70fe7ba9daff4c38673f64080d7f28a8d9bca76b514d43d97b5a9eacf8ffa76fb0fbc549241cb5adc5fb982dc08d271cdaadfd19e82d192dbcc86e8d5e1936cf9e6be8bcfafdc76e3de9d2dd566a7718ab7cf3f90be9e08b0e08687f0cba82d8b48c432e93fe62baa71aaf8f961bfca9293da2cebe2a308be3194f8e65a81d2a471c45af1b8f134e8fdadb9ce32b8d8b160dff8e176e848d121df0be216c835e133e5838a79d191fce2e9e1e487cfcd9c7d9bc0a558e987aa1788e1fb3e9699e42dfef6ad15d8c7a001a646a3e8e94bde40a9efe4f5ed7cb7a4e5b2ffbcb5d4ee02ae898d88b2168b949f20be749debc35898b4c1199a8fc22ebfbdee0eaa90b653aca28a62a7c6f98efc279e18c00bbd06c698d7bce3e1a9c9fe24ccf4ca8bf41ec16db776e590e276fa91f9cea72aac7e87",
    "defff3d48280ad9da9ae0fe871affc8983c075fd5efb5abe59fb8dc70bed66bb4ac724b25e9515ce9b94029231bbc6be7cbe24d5f4a625dbb0987becca9672a37792ed9b66a04099e2cda890dbcf6fa033c42ef22cc6de9c0ea313b80bafc3c472c64a956fd585c03adfc5b1fe9465b29c9d06e837a5ef8040a08d865aecf3f17593b6cee7c359e2a2dca983b19c47c6dbf810ff9ef15fae11d5ccc2d5beb8fe53b81bf3eec979bfdb93bd9cf6c7baf2d2c4d0bebbffeab6c0f626c100c5c9c523d157ffb9a1319883ec08e12be72ae6b2e538ff0ee57ab9889d4795cb9dd08de7f9e6e942ea568d67dc31e18afe7b9d6ea4d99d0ee7c3ef5bd6238eb5edb3f8718bfc9f50cc1af45ed133c2c894e8c94e9079dee5b04fc44dc45efb2d909dae52d80dcbe6b118d94ac24ac291aa4ea63d88759fbf8c81f4fdeeaeb8dcc503a93dddc9a11ae37cf183c0b3b41b976986fac7f5de2399d9816dc980995ed1d6aa5a9fa7c3988fdec816a89cbf2bb8a6b2decdcdde78d84c871cd161cdf6b296ea",
    "7dd9c8f015bdc7b5c787c7dcc3b6f8dd58fe17f1feeed0ac83a7affbd0d5d0e48ab8f29ed8d93395",
};
constexpr const char* kGrid[] = {
    "020000000000ff7f0200010000000200020001000000000002000200ff7f00000000ff7f020002000100ff7fff7f020002000100000002000200000000000200010000000000ff7fff7f00000100020002000200000001000000010002000100010001000000000001000200010000000000ff7fff7f0200ff7fff7f01000100010001000000010001000100ff7f0000010001000100ff7f0200",
    "0200020000000100000002000100ff7f000001000100020000000000000002000100020000000100000002000100ff7f020000000000000000000000010000000100010000000000000001000000ff7fff7f000002000200010001000200ff7f0000020002000100ff7f02000200000002000000ff7f02000100ff7fff7fff7f02000000010001000000010002000200020002000000ff7f0000",
    "ff7f0200ff7f0100010000000200020002000000020001000000ff7f0100ff7f020001000200020000000000000001000200020002000100ff7f0200ff7fff7f00000000000002000200010002000000ff7f010000000000000001000100ff7f01000000ff7fff7f0000ff7f0000",
    "0100ff7f02000200010001000000",
};
// clang-format on

/// The painted map of the tint cases with a shape, as its rows, in the form of
/// kPixels: 20 columns of a territory between borders, with one white pixel.
constexpr const char* kShape[] = {
    "73a953f94f9389b251d32e8645891fe997c40c8cceae98ca6c8771f4f3c07b9bcc84008b81b786b5",
    "f18820ff20ff20ff20ff20ff20ffce9e9c8b88c656b69087d6e960c8d88f46f9939cb8d04fd09fca",
    "4ef920ffeb87dec9f3cac6b220ff5886f5fc4c9cf68540c7e2ed20ff20ff20ff20ff20ff0b9111a5",
    "a6b520ff7692ffff35c5138f20ff20ff20ff20ff20ff13c920ff7ca7b6c776e84bd720ff2297308d",
    "71ca20ff1dc9c7d10c98aaaf788c1cc626db098820ff3dc820ffa18720ff20ff3bcf20ff5c9a8abf",
    "17d720ff20ff20ff20ff0fc4bbb67ce335a898bb20ff20ff20fff3ca20ff20ff33f620ff01ba48ae",
    "5ea6cc9faee5029720ff78d9d1e33e9f7a8a86c96ea639c35fbf04f0f7ab5edd73b920ffdba4f2cd",
    "76fd5e8920ff20ff20ff1c8f87c185b51d95e9e0c8ab749375f720ff20ff20ff20ff20ff96befab5",
    "048523fb20ff88d5ef89dde16fc758c901e50ff0bfe828a889ab20ffffd8d2ac14cc93bf3aca00e6",
    "64bacd8820ff20ff84ebfa8bebf88da2afbc38d902d55188c48720ff20ff96ddcad9a1a7d5d2fac9",
    "1dff32d734e920ff0ab96da4badb61b18af196d56aace38267f818bb20ff7fad829532cefc8e31bf",
    "8b87ee9b55e220ffcaa48e9082deb19feeb20ab25af58aef8dbf508a20ff4b957eb969b354c690a3",
    "12f18691dee820ff1bb797ee6dc6a3a36bda28b544feecad63d72df120ffb2b096fa899d51939f8a",
    "8e965d93b09d20ff20ff20ff20ff20ff20ff20ff20ff20ff20ff20ff20ff4ad4dd9d8b8113be61ea",
};

/// The small map's corner on the screen in the cases.
constexpr int32_t kSmallX = 450, kSmallY = 112;
constexpr uint32_t kViewXOffset = 0x176b, kViewYOffset = 0x176f;

std::vector<uint16_t> words(std::string_view hex) {
    const auto digit = [](char c) {
        return static_cast<unsigned>(c <= '9' ? c - '0' : c - 'a' + 10);
    };
    std::vector<uint16_t> out;
    for (std::size_t i = 0; i + 3 < hex.size(); i += 4)
        out.push_back(
            static_cast<uint16_t>(
                digit(hex[i]) << 4 | digit(hex[i + 1]) | digit(hex[i + 2]) << 12 |
                digit(hex[i + 3]) << 8
            )
        );
    return out;
}

void check_aim() {
    for (const AimViewCase& c : aim_view_cases) {
        if (c.console_grid.buffer < 0)
            continue; // The console asks for no window before its map is painted.
        PaintedMap map;
        map.width = static_cast<int32_t>(c.console_map_width);
        map.height = static_cast<int32_t>(c.console_map_height);
        const auto got = aim_view(
            map,
            {c.border_width, c.border_height},
            {static_cast<int32_t>(c.x) - kSmallX, static_cast<int32_t>(c.y) - kSmallY}
        );
        OA_CHECK(got.has_value() == (c.result != 0));
        if (!got)
            continue;
        uint32_t view[2] = {c.console_view_x, c.console_view_y};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const AimViewChange& changed = aim_view_changes[i];
            const bool down = changed.offset >= kViewYOffset;
            const uint32_t shift = 8 * (changed.offset - (down ? kViewYOffset : kViewXOffset));
            view[down] = (view[down] & ~(0xffu << shift)) | uint32_t{changed.value} << shift;
        }
        const MapPlace wanted{static_cast<int32_t>(view[0]), static_cast<int32_t>(view[1])};
        if (*got != wanted)
            std::fprintf(stderr, "%s: %d %d\n", c.name, got->x, got->y);
        OA_CHECK(*got == wanted);
        const AimViewCall& moved = aim_view_calls[c.first_call + c.call_count - 1];
        const MapPlace border = on_small_map(map, *got);
        OA_CHECK(border.x + kSmallX == moved.arguments[1].offset);
        OA_CHECK(border.y + kSmallY == moved.arguments[2].offset);
    }
}

void check_press() {
    for (std::size_t i = 0; i < std::size(territory_press_cases); ++i) {
        const TerritoryPressCase& c = territory_press_cases[i];
        PaintedMap map;
        map.width = static_cast<int32_t>(c.console_map_width);
        map.height = static_cast<int32_t>(c.console_map_height);
        map.territories.assign(
            static_cast<std::size_t>((map.width + 1) * (map.height + 1) / 4), 0xffff
        );
        map.territories[kMarkedCell[i]] = 3;
        const auto got = territory_at(
            map,
            {static_cast<int32_t>(c.console_view_x), static_cast<int32_t>(c.console_view_y)},
            {static_cast<int32_t>(c.x - c.window_x), static_cast<int32_t>(c.y - c.window_y)}
        );
        if (got.has_value() != (c.result != 0))
            std::fprintf(stderr, "%s\n", c.name);
        OA_CHECK(got.has_value() == (c.result != 0));
        // Only a contested territory is chosen.
        const bool chosen = got && static_cast<Owner>(c.territory_owner) == Owner::contested;
        OA_CHECK(chosen == (c.call_count != 0));
        if (chosen && c.call_count != 0)
            OA_CHECK(*got == territory_press_calls[c.first_call].arguments[1].offset);
    }
}

void check_small_map() {
    for (std::size_t i = 0; i < std::size(small_map_cases); ++i) {
        const SmallMapCase& c = small_map_cases[i];
        PaintedMap map;
        map.width = static_cast<int32_t>(c.console_map_width);
        map.height = static_cast<int32_t>(c.console_map_height);
        map.pixels = words(kPixels[i]);
        map.territories = words(kGrid[i]);
        const auto got = small_map(
            map,
            c.console_selected,
            static_cast<int32_t>(c.console_small_width),
            static_cast<int32_t>(c.console_small_height)
        );
        // Bytes the call left as they were keep the buffer's fill.
        std::vector<uint8_t> wanted(got.pixels.size() * 2, 0xee);
        OA_CHECK(got.pixels.size() == c.console_small_width * c.console_small_height);
        for (uint32_t k = c.first_change; k < c.first_change + c.change_count; ++k)
            if (small_map_changes[k].offset < wanted.size())
                wanted[small_map_changes[k].offset] = small_map_changes[k].value;
        for (std::size_t k = 0; k < got.pixels.size(); ++k)
            OA_CHECK(got.pixels[k] == (wanted[2 * k] | wanted[2 * k + 1] << 8));
    }
}

/// Applies a case's changed bytes to a value at a place of its first buffer.
template <typename Changes, typename Case>
uint32_t after(const Changes& changes, const Case& c, uint32_t offset, uint32_t value) {
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& changed = changes[i];
        if (changed.buffer != 0 || changed.offset < offset || changed.offset >= offset + 4)
            continue;
        const uint32_t shift = 8 * (changed.offset - offset);
        value = (value & ~(0xffu << shift)) | uint32_t{changed.value} << shift;
    }
    return value;
}

/// Makes a painted map of a case's size without pixels.
template <typename Case>
PaintedMap sized(const Case& c) {
    PaintedMap map;
    map.width = static_cast<int32_t>(c.console_map_width);
    map.height = static_cast<int32_t>(c.console_map_height);
    return map;
}

template <typename Case>
MapPlace seen_from(const Case& c) {
    return {static_cast<int32_t>(c.console_view_x), static_cast<int32_t>(c.console_view_y)};
}

/// Checks a move against a case: the window's place, and where its frame went.
template <typename Changes, typename Calls, typename Case>
void check_move(
    const Changes& changes, const Calls& calls, const Case& c, MapPlace view, bool moved
) {
    const MapPlace wanted{
        static_cast<int32_t>(after(changes, c, kViewXOffset, c.console_view_x)),
        static_cast<int32_t>(after(changes, c, kViewYOffset, c.console_view_y))
    };
    if (view != wanted)
        std::fprintf(stderr, "%s: %d %d\n", c.name, view.x, view.y);
    OA_CHECK(view == wanted);
    const auto& last = calls[c.first_call + c.call_count - 1];
    const bool frame_moved = c.call_count >= 2;
    OA_CHECK(moved == frame_moved);
    if (!frame_moved)
        return;
    const MapPlace frame = on_small_map(sized(c), view);
    OA_CHECK(frame.x + kSmallX == last.arguments[1].offset);
    OA_CHECK(frame.y + kSmallY == last.arguments[2].offset);
}

/// The pointer at each edge and corner, in the order the cases count them.
constexpr MapPlace kEdges[] = {
    {0, 240}, {320, 0}, {639, 240}, {320, 479}, {0, 0}, {639, 0}, {0, 479}, {639, 479}
};

void check_pan() {
    using namespace oa::test::map_move;
    constexpr uint32_t speed_offset = 0x177b;
    for (const PanViewCase& c : pan_view_cases) {
        const MapPlace pointer = c.desk_under_pointer.buffer < 0
                                     ? MapPlace{320, 240}
                                     : kEdges[c.desk_under_pointer.offset / 4];
        MapPlace view = seen_from(c);
        auto speed = std::bit_cast<float>(c.console_speed);
        const bool moved = pan_view(sized(c), view, pointer, speed);
        check_move(pan_view_changes, pan_view_calls, c, view, moved);
        OA_CHECK(
            std::bit_cast<uint32_t>(speed) ==
            after(pan_view_changes, c, speed_offset, c.console_speed)
        );
    }
    // Twenty pixels at each side move the window, and no more.
    PaintedMap map;
    map.width = 1672;
    map.height = 1083;
    const auto moves = [&](MapPlace pointer) {
        MapPlace view{300, 200};
        float speed = kFirstPanSpeed;
        (void)pan_view(map, view, pointer, speed);
        return MapPlace{view.x - 300, view.y - 200};
    };
    OA_CHECK(moves({19, 20}) == (MapPlace{-1, 0}) && moves({20, 19}) == (MapPlace{0, -1}));
    OA_CHECK(moves({619, 460}) == (MapPlace{0, 1}) && moves({620, 459}) == (MapPlace{1, 0}));
    OA_CHECK(moves({20, 20}) == MapPlace{} && moves({619, 459}) == MapPlace{});
}

void check_flash() {
    using namespace oa::test::map_move;
    constexpr uint32_t blue_offset = 0x15f6, left_offset = 0x15f7, wait_offset = 0x15fb;
    for (const StepFlashCase& c : step_flash_cases) {
        MapFlash flash;
        flash.kept = c.console_keep_tint != 0;
        flash.lit = c.console_blue != 0;
        flash.left = static_cast<int32_t>(c.console_changes_left);
        flash.wait = static_cast<int32_t>(c.console_wait);
        const bool changed = step_flash(flash);
        const auto now = [&](uint32_t offset, uint32_t value) {
            return after(step_flash_changes, c, offset, value);
        };
        const uint32_t blue = now(blue_offset, c.console_blue) & 0xff;
        OA_CHECK(blue == (flash.lit ? kLitTint.blue : 0U));
        OA_CHECK(static_cast<uint32_t>(flash.left) == now(left_offset, c.console_changes_left));
        OA_CHECK(static_cast<uint32_t>(flash.wait) == now(wait_offset, c.console_wait));
        // The window is painted again with each change.
        OA_CHECK(changed == (c.call_count == 2));
    }
}

void check_keys() {
    using namespace oa::test::map_move;
    constexpr uint32_t left = 0x193, up = 0x194, right = 0x195, down = 0x196;
    std::size_t arrows = 0;
    for (const MapKeyCase& c : map_key_cases) {
        const uint32_t key = c.event_code;
        if (key == 'C' || key == 'c')
            continue; // meta_dialogue_test has those
        MapPlace view = seen_from(c);
        const bool moved = step_view(
            sized(c),
            view,
            (key == right) - (key == left),
            (key == down) - (key == up),
            std::bit_cast<float>(c.console_speed)
        );
        ++arrows;
        OA_CHECK(moved == (c.call_count != 0));
        if (moved)
            check_move(map_key_changes, map_key_calls, c, view, moved);
        else
            OA_CHECK(view == seen_from(c));
    }
    OA_CHECK(arrows == 80);
}

/// Checks one tint case: the window's picture after it, over the window's own fill.
template <typename Case, typename Changes>
void check_tint(const Case& c, const Changes& changes, int8_t window_buffer) {
    PaintedMap map = sized(c);
    const std::string_view name = c.name;
    if (map.width == 20)
        for (const char* row : kShape)
            for (const uint16_t pixel : words(row))
                map.pixels.push_back(pixel);
    else
        map.pixels.assign(static_cast<std::size_t>(map.width) * map.height, 0x8484);
    if (name.find("left") != std::string_view::npos)
        map.pixels[415] = 0xff20;
    constexpr uint16_t untouched = 0xeeee;
    ColourPicture window;
    window.width = static_cast<int32_t>(c.console_view_width);
    window.height = static_cast<int32_t>(c.console_view_height);
    window.pixels.assign(static_cast<std::size_t>(window.width) * window.height, untouched);
    std::vector<uint16_t> wanted = window.pixels;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& changed = changes[i];
        OA_CHECK(changed.buffer == window_buffer);
        const uint32_t shift = 8 * (changed.offset % 2);
        uint16_t& pixel = wanted[changed.offset / 2];
        pixel = static_cast<uint16_t>((pixel & ~(0xff << shift)) | changed.value << shift);
    }
    Territory territory;
    territory.fire_x = static_cast<int32_t>(c.territory_fire_x);
    territory.fire_y = static_cast<int32_t>(c.territory_fire_y);
    tint_territory(
        window, map, seen_from(c), territory, {c.console_red, c.console_green, c.console_blue}
    );
    if (window.pixels != wanted)
        std::fprintf(stderr, "%s\n", c.name);
    OA_CHECK(window.pixels == wanted);
}

} // namespace

int main() {
    using namespace oa::test::map_move;
    for (const TintTerritoryCase& c : tint_territory_cases)
        check_tint(c, tint_territory_changes, tint_territory_window);
    for (const TintBelowCase& c : tint_below_cases)
        check_tint(c, tint_below_changes, tint_below_window);
    check_pan();
    check_flash();
    check_keys();
    check_aim();
    check_press();
    check_small_map();
    return oa::test::check_exit_status();
}

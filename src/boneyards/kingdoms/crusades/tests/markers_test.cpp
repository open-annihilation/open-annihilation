// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map's three marker sets, their order, positions, clipping and frames on
// the large and small maps, against recorded cases.

#include "oa/boneyards/kingdoms_crusades_markers.hpp"
#include "oa/boneyards/kingdoms_meta_map.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_crusades;
namespace meta = oa::boneyards::kingdoms_ui_screens_by_meta;

// clang-format off
// Reference cases, generated: set kzjrwzzjyp, 9 cases. Do not edit by hand.
enum FiresBuffer : int8_t { fires_console, fires_parcel, fires_panel, fires_list };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FiresRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FiresCase {
    const char* name{};
    FiresRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    FiresRef console_panel{};
    FiresRef console_pieces[4]{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_step{};
    FiresRef panel_frames{};
    int32_t panel_handle{};
    FiresRef list_land{};
    FiresRef first{};
    FiresRef last{};
    uint8_t result{};
    /// Index into fires_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FiresCase fires_cases[] = {
    {"low", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 520, 338, 0, 3u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 0, 5},
    {"high clipped left and above", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 299, 201, 0, 5u, 5, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 5, 5},
    {"maximum clipped right and below", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 709, 468, 0, 10u, 15, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 10, 5},
    {"level three", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 490, 320, 0, 15u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 15, 5},
    {"idle", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 520, 338, 0, 0u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 20, 0},
    {"held", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 520, 338, 1, 3u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 20, 0},
    {"selected", {fires_console, 0}, 300, 200, 0, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 520, 338, 0, 3u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 20, 0},
    {"touches left", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 284, 338, 0, 3u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 20, 0},
    {"touches bottom", {fires_console, 0}, 300, 200, -1, {fires_panel, 0}, {{fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}, {fires_panel, 0}}, 520, 478, 0, 3u, 7, {fires_panel, 80}, -1, {fires_parcel, 0}, {fires_list, 0}, {fires_list, 4}, 1u, 20, 0},
};
enum FiresCalled : uint8_t { fires_calls_place, fires_calls_activity };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FiresCall {
    FiresCalled called{};
    uint8_t argument_count{};
    FiresRef arguments[4]{};
    FiresRef result{};
};
inline constexpr FiresCall fires_calls[] = {
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 204}, {-1, 122}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 220}, {-1, 122}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 204}, {-1, 154}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 220}, {-1, 154}}, {-1, 0}},
    {fires_calls_activity, 4, {{fires_console, 0}, {-1, 0}, {-1, 7}, {-2, 0}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 4294967279}, {-1, 4294967281}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 4294967295}, {-1, 4294967281}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 4294967279}, {-1, 17}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 4294967295}, {-1, 17}}, {-1, 0}},
    {fires_calls_activity, 4, {{fires_console, 0}, {-1, 1}, {-1, 5}, {-2, 0}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 393}, {-1, 252}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 409}, {-1, 252}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 393}, {-1, 284}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 409}, {-1, 284}}, {-1, 0}},
    {fires_calls_activity, 4, {{fires_console, 0}, {-1, 2}, {-1, 15}, {-2, 0}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 174}, {-1, 104}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 190}, {-1, 104}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 174}, {-1, 136}}, {-1, 0}},
    {fires_calls_place, 3, {{fires_panel, 0}, {-1, 190}, {-1, 136}}, {-1, 0}},
    {fires_calls_activity, 4, {{fires_console, 0}, {-1, 3}, {-1, 7}, {-2, 0}}, {-1, 0}},
};
// End of reference cases kzjrwzzjyp.

// Reference cases, generated: set xhqkhgyjxg, 4 cases. Do not edit by hand.
enum BadgesBuffer : int8_t { badges_console, badges_parcel, badges_panel, badges_list, badges_picks, badges_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BadgesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BadgesCase {
    const char* name{};
    BadgesRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    BadgesRef console_panel{};
    BadgesRef console_pieces[4]{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_small_width{};
    int32_t console_small_height{};
    BadgesRef console_first{};
    BadgesRef console_last{};
    uint32_t console_tick{};
    BadgesRef console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_step{};
    BadgesRef panel_frames{};
    int32_t panel_handle{};
    BadgesRef list_land{};
    int32_t picks_index{};
    int32_t picks_side{};
    uint16_t frames_count{};
    BadgesRef first{};
    BadgesRef last{};
    BadgesRef shown{};
    uint8_t result{};
    /// Index into badges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BadgesCase badges_cases[] = {
    {"project selected", {badges_console, 0}, 300, 200, 0, {badges_panel, 0}, {{badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}}, 1672, 1083, 160, 103, {badges_picks, 0}, {badges_picks, 4}, 31u, {badges_frames, 0}, 520, 338, 7, {badges_panel, 80}, -1, {badges_parcel, 0}, 0, 0, 5u, {badges_list, 0}, {badges_list, 4}, {badges_console, 0}, 0u, 0, 6},
    {"outside large view", {badges_console, 0}, 300, 200, -1, {badges_panel, 0}, {{badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}}, 1672, 1083, 160, 103, {badges_picks, 0}, {badges_picks, 4}, 109u, {badges_frames, 0}, 1598, 1043, 5, {badges_panel, 80}, -1, {badges_parcel, 0}, 0, 0, 5u, {badges_list, 0}, {badges_list, 4}, {badges_console, 0}, 0u, 6, 6},
    {"first frame", {badges_console, 0}, 300, 200, -1, {badges_panel, 0}, {{badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}}, 1672, 1083, 160, 103, {badges_picks, 0}, {badges_picks, 4}, 1u, {badges_frames, 0}, 0, 0, 7, {badges_panel, 80}, -1, {badges_parcel, 0}, 0, 0, 5u, {badges_list, 0}, {badges_list, 4}, {badges_console, 0}, 0u, 12, 6},
    {"not a territory", {badges_console, 0}, 300, 200, -1, {badges_panel, 0}, {{badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}, {badges_panel, 0}}, 1672, 1083, 160, 103, {badges_picks, 0}, {badges_picks, 4}, 31u, {badges_frames, 0}, 720, 560, 7, {badges_panel, 80}, -1, {badges_parcel, 0}, 1, 0, 5u, {badges_list, 0}, {badges_list, 4}, {badges_console, 0}, 0u, 18, 0},
};
enum BadgesCalled : uint8_t { badges_calls_place, badges_calls_frame, badges_calls_compose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BadgesCall {
    BadgesCalled called{};
    uint8_t argument_count{};
    BadgesRef arguments[3]{};
    BadgesRef result{};
};
inline constexpr BadgesCall badges_calls[] = {
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 483}, {-1, 128}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 499}, {-1, 128}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 483}, {-1, 160}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 499}, {-1, 160}}, {-1, 0}},
    {badges_calls_frame, 2, {{badges_console, 6083}, {-1, 4}}, {-1, 0}},
    {badges_calls_compose, 3, {{badges_console, 5635}, {badges_console, 6083}, {-2, 0}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 586}, {-1, 195}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 602}, {-1, 195}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 586}, {-1, 227}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 602}, {-1, 227}}, {-1, 0}},
    {badges_calls_frame, 2, {{badges_console, 6083}, {-1, 1}}, {-1, 0}},
    {badges_calls_compose, 3, {{badges_console, 5635}, {badges_console, 6083}, {-2, 0}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 434}, {-1, 96}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 450}, {-1, 96}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 434}, {-1, 128}}, {-1, 0}},
    {badges_calls_place, 3, {{badges_panel, 0}, {-1, 450}, {-1, 128}}, {-1, 0}},
    {badges_calls_frame, 2, {{badges_console, 6083}, {-1, 0}}, {-1, 0}},
    {badges_calls_compose, 3, {{badges_console, 5635}, {badges_console, 6083}, {-2, 0}}, {-1, 0}},
};
// End of reference cases xhqkhgyjxg.

// Reference cases, generated: set zmwrwkyqgq, 8 cases. Do not edit by hand.
enum BarsBuffer : int8_t { bars_console, bars_parcel, bars_panel, bars_list };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BarsCase {
    const char* name{};
    BarsRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    BarsRef console_panel{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_handles[4]{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_side{};
    /// Bit pattern.
    uint32_t parcel_scale{};
    BarsRef panel_frames{};
    int32_t panel_handle{};
    BarsRef list_land{};
    BarsRef first{};
    BarsRef last{};
    uint8_t result{};
    /// Index into bars_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bars_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BarsCase bars_cases[] = {
    {"low", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 520, 338, 0, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 0, 3, 0, 2},
    {"high", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 311, 203, 0, 14u, 1, 0x3f600000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 3, 4, 2, 2},
    {"zero", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 696, 456, 0, 0u, 0, 0x00000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 4, 2},
    {"held", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 520, 338, 2, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 6, 0},
    {"touches left", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 310, 338, 0, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 6, 0},
    {"touches right", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 697, 338, 0, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 6, 0},
    {"touches top", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 520, 202, 0, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 6, 0},
    {"touches bottom", {bars_console, 0}, 300, 200, -1, {bars_panel, 0}, 25, 7, {9, -1, -1, -1}, 520, 457, 0, 3u, 2, 0x3f000000u, {bars_panel, 80}, -1, {bars_parcel, 0}, {bars_list, 0}, {bars_list, 4}, 1u, 7, 0, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BarsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BarsChange bars_changes[] = {
    {bars_console, 5418, 0x02},
    {bars_console, 5422, 0x03},
    {bars_console, 5426, 0x3f},
    {bars_console, 5418, 0x01},
    {bars_console, 5422, 0x06},
    {bars_console, 5425, 0x60},
    {bars_console, 5426, 0x3f},
};
enum BarsCalled : uint8_t { bars_calls_paint, bars_calls_place };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BarsCall {
    BarsCalled called{};
    uint8_t argument_count{};
    BarsRef arguments[5]{};
    BarsRef result{};
};
inline constexpr BarsCall bars_calls[] = {
    {bars_calls_paint, 2, {{bars_console, 325}, {bars_console, 5771}}, {-1, 0}},
    {bars_calls_place, 5, {{-1, 210}, {-1, 136}, {-1, 0}, {-1, 0}, {-1, 9}}, {-1, 0}},
    {bars_calls_paint, 2, {{bars_console, 325}, {bars_console, 5771}}, {-1, 0}},
    {bars_calls_place, 5, {{-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 9}}, {-1, 0}},
    {bars_calls_paint, 2, {{bars_console, 325}, {bars_console, 5771}}, {-1, 0}},
    {bars_calls_place, 5, {{-1, 386}, {-1, 254}, {-1, 0}, {-1, 0}, {-1, 9}}, {-1, 0}},
};
// End of reference cases zmwrwkyqgq.

// Reference cases, generated: set khhymxwxxj, 5 cases. Do not edit by hand.
enum PointsBuffer : int8_t { points_console, points_parcel, points_panel, points_list, points_picks };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PointsCase {
    const char* name{};
    PointsRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    PointsRef console_panel{};
    PointsRef console_pieces[4]{};
    int32_t console_width{};
    int32_t console_height{};
    int32_t console_small_width{};
    int32_t console_small_height{};
    PointsRef console_first{};
    PointsRef console_last{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    PointsRef panel_frames{};
    int32_t panel_handle{};
    PointsRef list_land{};
    int32_t picks_index{};
    int32_t picks_side{};
    PointsRef first{};
    PointsRef last{};
    PointsRef shown{};
    uint8_t result{};
    /// Index into points_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PointsCase points_cases[] = {
    {"both", {points_console, 0}, 300, 200, -1, {points_panel, 0}, {{points_panel, 0}, {points_panel, 0}, {points_panel, 0}, {points_panel, 0}}, 1672, 1083, 160, 103, {points_picks, 0}, {points_picks, 8}, 520, 338, {points_panel, 80}, -1, {points_parcel, 0}, 0, 0, {points_list, 0}, {points_list, 4}, {points_console, 0}, 0u, 0, 14},
    {"honor clipped", {points_console, 0}, 300, 200, -1, {points_panel, 0}, {{points_panel, 0}, {points_panel, 0}, {points_panel, 0}, {points_panel, 0}}, 1672, 1083, 160, 103, {points_picks, 0}, {points_picks, 8}, 285, 185, {points_panel, 80}, -1, {points_parcel, 0}, 0, 1, {points_list, 0}, {points_list, 4}, {points_console, 0}, 0u, 14, 14},
    {"terror clipped", {points_console, 0}, 300, 200, -1, {points_panel, 0}, {{points_panel, 0}, {points_panel, 0}, {points_panel, 0}, {points_panel, 0}}, 1672, 1083, 160, 103, {points_picks, 0}, {points_picks, 8}, 727, 477, {points_panel, 80}, -1, {points_parcel, 0}, 0, 2, {points_list, 0}, {points_list, 4}, {points_console, 0}, 0u, 28, 14},
    {"small only", {points_console, 0}, 300, 200, -1, {points_panel, 0}, {{points_panel, 0}, {points_panel, 0}, {points_panel, 0}, {points_panel, 0}}, 1672, 1083, 160, 103, {points_picks, 0}, {points_picks, 8}, 1200, 970, {points_panel, 80}, -1, {points_parcel, 0}, 0, 1, {points_list, 0}, {points_list, 4}, {points_console, 0}, 0u, 42, 7},
    {"not a territory", {points_console, 0}, 300, 200, -1, {points_panel, 0}, {{points_panel, 0}, {points_panel, 0}, {points_panel, 0}, {points_panel, 0}}, 1672, 1083, 160, 103, {points_picks, 0}, {points_picks, 8}, 520, 338, {points_panel, 80}, -1, {points_parcel, 0}, 1, 0, {points_list, 0}, {points_list, 4}, {points_console, 0}, 0u, 49, 0},
};
enum PointsCalled : uint8_t { points_calls_place, points_calls_choose, points_calls_frame, points_calls_compose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PointsCall {
    PointsCalled called{};
    uint8_t argument_count{};
    PointsRef arguments[3]{};
    PointsRef result{};
};
inline constexpr PointsCall points_calls[] = {
    {points_calls_place, 3, {{points_panel, 0}, {-1, 204}, {-1, 122}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 220}, {-1, 122}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 204}, {-1, 154}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 220}, {-1, 154}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 483}, {-1, 128}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 499}, {-1, 128}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 483}, {-1, 160}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 499}, {-1, 160}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 4294967265}, {-1, 4294967265}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 4294967281}, {-1, 4294967265}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 4294967265}, {-1, 1}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 4294967281}, {-1, 1}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 461}, {-1, 113}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 477}, {-1, 113}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 461}, {-1, 145}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 477}, {-1, 145}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 411}, {-1, 261}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 427}, {-1, 261}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 411}, {-1, 293}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 427}, {-1, 293}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 503}, {-1, 141}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 519}, {-1, 141}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 503}, {-1, 173}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 519}, {-1, 173}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 548}, {-1, 188}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 564}, {-1, 188}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 548}, {-1, 220}}, {-1, 0}},
    {points_calls_place, 3, {{points_panel, 0}, {-1, 564}, {-1, 220}}, {-1, 0}},
    {points_calls_choose, 2, {{points_console, 6043}, {-3, 0}}, {-1, 0}},
    {points_calls_frame, 2, {{points_console, 6043}, {-1, 0}}, {-1, 0}},
    {points_calls_compose, 3, {{points_console, 5635}, {points_console, 6043}, {-2, 0}}, {-1, 0}},
};
// End of reference cases khhymxwxxj.

// Reference cases, generated: set ngwwmzzkjq, 6 cases. Do not edit by hand.
enum CaptionsBuffer : int8_t { captions_console, captions_parcel, captions_panel, captions_list, captions_text, captions_scratch };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaptionsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CaptionsCase {
    const char* name{};
    CaptionsRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    CaptionsRef console_panel{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    CaptionsRef parcel_name{};
    CaptionsRef panel_frames{};
    int32_t panel_handle{};
    CaptionsRef list_land{};
    CaptionsRef first{};
    CaptionsRef last{};
    uint8_t result{};
    /// Index into captions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CaptionsCase captions_cases[] = {
    {"centre", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 520, 338, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 0, 4},
    {"first column", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 312, 206, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 4, 4},
    {"touches left", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 311, 338, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 8, 3},
    {"touches right", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 700, 338, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 11, 3},
    {"touches top", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 520, 205, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 14, 3},
    {"touches bottom", {captions_console, 0}, 300, 200, -1, {captions_panel, 0}, 520, 456, {captions_text, 0}, {captions_panel, 80}, -1, {captions_parcel, 0}, {captions_list, 0}, {captions_list, 4}, 1u, 17, 3},
};
enum CaptionsCalled : uint8_t { captions_calls_allocate, captions_calls_release, captions_calls_measure, captions_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CaptionsCall {
    CaptionsCalled called{};
    uint8_t argument_count{};
    CaptionsRef arguments[7]{};
    CaptionsRef result{};
};
inline constexpr CaptionsCall captions_calls[] = {
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_draw, 7, {{-1, 0}, {-1, 209}, {-1, 133}, {-1, 23}, {-1, 11}, {captions_scratch, 1}, {-1, 5}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_draw, 7, {{-1, 0}, {-1, 1}, {-1, 1}, {-1, 23}, {-1, 11}, {captions_scratch, 1}, {-1, 5}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
    {captions_calls_allocate, 1, {{-1, 33}}, {captions_scratch, 0}},
    {captions_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {captions_scratch, 1}}, {-1, 0}},
    {captions_calls_release, 1, {{captions_scratch, 0}}, {-1, 0}},
};
// End of reference cases ngwwmzzkjq.

// Reference cases, generated: set sjprzjwhwj, 6 cases. Do not edit by hand.
enum SelectionBuffer : int8_t { selection_console, selection_parcel, selection_panel, selection_list, selection_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectionCase {
    const char* name{};
    SelectionRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    SelectionRef console_panel{};
    SelectionRef console_pieces[4]{};
    uint32_t console_tick{};
    SelectionRef console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    SelectionRef panel_frames{};
    int32_t panel_handle{};
    SelectionRef list_land{};
    uint16_t frames_count{};
    SelectionRef first{};
    SelectionRef last{};
    uint8_t result{};
    /// Index into selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectionCase selection_cases[] = {
    {"first", {selection_console, 0}, 300, 200, 0, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 1u, {selection_frames, 0}, 520, 338, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 0, 6},
    {"last clipped left and above", {selection_console, 0}, 300, 200, 0, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 99u, {selection_frames, 0}, 304, 205, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 6, 6},
    {"wrap clipped right and below", {selection_console, 0}, 300, 200, 0, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 110u, {selection_frames, 0}, 711, 460, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 12, 6},
    {"no selection", {selection_console, 0}, 300, 200, -1, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 31u, {selection_frames, 0}, 520, 338, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 18, 0},
    {"touches right", {selection_console, 0}, 300, 200, 0, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 31u, {selection_frames, 0}, 728, 338, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 18, 0},
    {"touches top", {selection_console, 0}, 300, 200, 0, {selection_panel, 0}, {{selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}, {selection_panel, 0}}, 31u, {selection_frames, 0}, 520, 184, {selection_panel, 80}, -1, {selection_parcel, 0}, 10u, {selection_list, 0}, {selection_list, 4}, 1u, 18, 0},
};
enum SelectionCalled : uint8_t { selection_calls_place, selection_calls_frame, selection_calls_compose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionCall {
    SelectionCalled called{};
    uint8_t argument_count{};
    SelectionRef arguments[3]{};
    SelectionRef result{};
};
inline constexpr SelectionCall selection_calls[] = {
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 204}, {-1, 122}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 220}, {-1, 122}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 204}, {-1, 154}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 220}, {-1, 154}}, {-1, 0}},
    {selection_calls_frame, 2, {{selection_console, 5564}, {-1, 0}}, {-1, 0}},
    {selection_calls_compose, 3, {{selection_console, 5635}, {selection_console, 5564}, {-2, 0}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 4294967284}, {-1, 4294967285}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 4}, {-1, 4294967285}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 4294967284}, {-1, 21}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 4}, {-1, 21}}, {-1, 0}},
    {selection_calls_frame, 2, {{selection_console, 5564}, {-1, 9}}, {-1, 0}},
    {selection_calls_compose, 3, {{selection_console, 5635}, {selection_console, 5564}, {-2, 0}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 395}, {-1, 244}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 411}, {-1, 244}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 395}, {-1, 276}}, {-1, 0}},
    {selection_calls_place, 3, {{selection_panel, 0}, {-1, 411}, {-1, 276}}, {-1, 0}},
    {selection_calls_frame, 2, {{selection_console, 5564}, {-1, 1}}, {-1, 0}},
    {selection_calls_compose, 3, {{selection_console, 5635}, {selection_console, 5564}, {-2, 0}}, {-1, 0}},
};
// End of reference cases sjprzjwhwj.

// Reference cases, generated: set ggqtymhmzt, 3 cases. Do not edit by hand.
enum LayersBuffer : int8_t { layers_console, layers_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LayersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LayersCase {
    const char* name{};
    LayersRef object{};
    int32_t console_mode{};
    LayersRef console_grid{};
    int32_t console_selected{};
    LayersRef console_thumb{};
    LayersRef console_border{};
    LayersRef panel_thumb{};
    LayersRef panel_border{};
    /// Index into layers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LayersCase layers_cases[] = {
    {"mode 0", {layers_console, 0}, 0, {layers_panel, 0}, 1, {layers_panel, 0}, {layers_panel, 80}, {layers_panel, 4}, {layers_panel, 84}, 0, 7},
    {"mode 3", {layers_console, 0}, 3, {layers_panel, 0}, 1, {layers_panel, 0}, {layers_panel, 80}, {layers_panel, 4}, {layers_panel, 84}, 7, 6},
    {"mode 5", {layers_console, 0}, 5, {layers_panel, 0}, 1, {layers_panel, 0}, {layers_panel, 80}, {layers_panel, 4}, {layers_panel, 84}, 13, 7},
};
enum LayersCalled : uint8_t { layers_calls_base, layers_calls_thumb, layers_calls_scale, layers_calls_fires, layers_calls_badges, layers_calls_bars, layers_calls_points, layers_calls_captions, layers_calls_border, layers_calls_highlight };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LayersCall {
    LayersCalled called{};
    uint8_t argument_count{};
    LayersRef arguments[1]{};
    LayersRef result{};
};
inline constexpr LayersCall layers_calls[] = {
    {layers_calls_base, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_thumb, 1, {{layers_panel, 0}}, {-1, 0}},
    {layers_calls_scale, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_fires, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_badges, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_border, 1, {{layers_panel, 80}}, {-1, 0}},
    {layers_calls_highlight, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_base, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_thumb, 1, {{layers_panel, 0}}, {-1, 0}},
    {layers_calls_scale, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_bars, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_border, 1, {{layers_panel, 80}}, {-1, 0}},
    {layers_calls_highlight, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_base, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_thumb, 1, {{layers_panel, 0}}, {-1, 0}},
    {layers_calls_scale, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_points, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_captions, 1, {{layers_console, 0}}, {-1, 0}},
    {layers_calls_border, 1, {{layers_panel, 80}}, {-1, 0}},
    {layers_calls_highlight, 1, {{layers_console, 0}}, {-1, 0}},
};
// End of reference cases ggqtymhmzt.

// Reference cases, generated: set wrvskyykgy, 4 cases. Do not edit by hand.
enum FireFramesBuffer : int8_t { fire_frames_console, fire_frames_parcel, fire_frames_panel, fire_frames_list, fire_frames_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FireFramesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FireFramesCase {
    const char* name{};
    FireFramesRef object{};
    int32_t console_x{};
    int32_t console_y{};
    int32_t console_selected{};
    FireFramesRef console_panel{};
    FireFramesRef console_pieces[4]{};
    uint32_t console_tick{};
    FireFramesRef console_sequence{};
    int32_t parcel_x{};
    int32_t parcel_y{};
    int32_t parcel_owner{};
    uint8_t parcel_count{};
    int32_t parcel_step{};
    FireFramesRef panel_frames{};
    int32_t panel_handle{};
    FireFramesRef list_land{};
    uint16_t frames_count{};
    FireFramesRef first{};
    FireFramesRef last{};
    uint8_t result{};
    /// Index into fire_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FireFramesCase fire_frames_cases[] = {
    {"low", {fire_frames_console, 0}, 300, 200, -1, {fire_frames_panel, 0}, {{fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}}, 111u, {fire_frames_frames, 0}, 520, 338, 0, 3u, 7, {fire_frames_panel, 80}, -1, {fire_frames_parcel, 0}, 15u, {fire_frames_list, 0}, {fire_frames_list, 4}, 1u, 0, 7},
    {"high clipped left and above", {fire_frames_console, 0}, 300, 200, -1, {fire_frames_panel, 0}, {{fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}}, 138u, {fire_frames_frames, 0}, 299, 201, 0, 5u, 5, {fire_frames_panel, 80}, -1, {fire_frames_parcel, 0}, 17u, {fire_frames_list, 0}, {fire_frames_list, 4}, 1u, 7, 7},
    {"maximum clipped right and below", {fire_frames_console, 0}, 300, 200, -1, {fire_frames_panel, 0}, {{fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}}, 294u, {fire_frames_frames, 0}, 709, 468, 0, 10u, 15, {fire_frames_panel, 80}, -1, {fire_frames_parcel, 0}, 18u, {fire_frames_list, 0}, {fire_frames_list, 4}, 1u, 14, 7},
    {"level three", {fire_frames_console, 0}, 300, 200, -1, {fire_frames_panel, 0}, {{fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}, {fire_frames_panel, 0}}, 99u, {fire_frames_frames, 0}, 490, 320, 0, 15u, 7, {fire_frames_panel, 80}, -1, {fire_frames_parcel, 0}, 15u, {fire_frames_list, 0}, {fire_frames_list, 4}, 1u, 21, 4},
};
enum FireFramesCalled : uint8_t { fire_frames_calls_place, fire_frames_calls_choose, fire_frames_calls_frame, fire_frames_calls_compose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FireFramesCall {
    FireFramesCalled called{};
    uint8_t argument_count{};
    FireFramesRef arguments[3]{};
    FireFramesRef result{};
};
inline constexpr FireFramesCall fire_frames_calls[] = {
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 204}, {-1, 122}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 220}, {-1, 122}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 204}, {-1, 154}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 220}, {-1, 154}}, {-1, 0}},
    {fire_frames_calls_choose, 2, {{fire_frames_console, 5540}, {-3, 0}}, {-1, 0}},
    {fire_frames_calls_frame, 2, {{fire_frames_console, 5540}, {-1, 0}}, {-1, 0}},
    {fire_frames_calls_compose, 3, {{fire_frames_console, 5635}, {fire_frames_console, 5540}, {-2, 0}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 4294967279}, {-1, 4294967281}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 4294967295}, {-1, 4294967281}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 4294967279}, {-1, 17}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 4294967295}, {-1, 17}}, {-1, 0}},
    {fire_frames_calls_choose, 2, {{fire_frames_console, 5540}, {-3, 0}}, {-1, 0}},
    {fire_frames_calls_frame, 2, {{fire_frames_console, 5540}, {-1, 10}}, {-1, 0}},
    {fire_frames_calls_compose, 3, {{fire_frames_console, 5635}, {fire_frames_console, 5540}, {-2, 0}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 393}, {-1, 252}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 409}, {-1, 252}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 393}, {-1, 284}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 409}, {-1, 284}}, {-1, 0}},
    {fire_frames_calls_choose, 2, {{fire_frames_console, 5540}, {-3, 0}}, {-1, 0}},
    {fire_frames_calls_frame, 2, {{fire_frames_console, 5540}, {-1, 1}}, {-1, 0}},
    {fire_frames_calls_compose, 3, {{fire_frames_console, 5635}, {fire_frames_console, 5540}, {-2, 0}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 174}, {-1, 104}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 190}, {-1, 104}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 174}, {-1, 136}}, {-1, 0}},
    {fire_frames_calls_place, 3, {{fire_frames_panel, 0}, {-1, 190}, {-1, 136}}, {-1, 0}},
};
// End of reference cases wrvskyykgy.

// Reference cases, generated: set rwwtpnqzpg, 6 cases. Do not edit by hand.
enum MarkerKeysBuffer : int8_t { marker_keys_console, marker_keys_event };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkerKeysRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MarkerKeysCase {
    const char* name{};
    MarkerKeysRef object{};
    MarkerKeysRef key{};
    int32_t console_mode{};
    int32_t event_code{};
    uint8_t result{};
    /// Index into marker_keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MarkerKeysCase marker_keys_cases[] = {
    {"~ from 0", {marker_keys_console, 0}, {marker_keys_event, 0}, 0, 126, 1u, 0, 1},
    {"~ from 3", {marker_keys_console, 0}, {marker_keys_event, 0}, 3, 126, 1u, 1, 1},
    {"~ from 5", {marker_keys_console, 0}, {marker_keys_event, 0}, 5, 126, 1u, 2, 1},
    {"` from 0", {marker_keys_console, 0}, {marker_keys_event, 0}, 0, 96, 1u, 3, 1},
    {"` from 3", {marker_keys_console, 0}, {marker_keys_event, 0}, 3, 96, 1u, 4, 1},
    {"` from 5", {marker_keys_console, 0}, {marker_keys_event, 0}, 5, 96, 1u, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkerKeysChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MarkerKeysChange marker_keys_changes[] = {
    {marker_keys_console, 5612, 0x03},
    {marker_keys_console, 5612, 0x05},
    {marker_keys_console, 5612, 0x00},
    {marker_keys_console, 5612, 0x03},
    {marker_keys_console, 5612, 0x05},
    {marker_keys_console, 5612, 0x00},
};
// End of reference cases rwwtpnqzpg.

// clang-format on

// The recorded calls above give a stack reference for each clip. Here are
// the four words at each reference, in call order.
constexpr MarkerClip fires_clips[] = {
    {0, 0, 32, 32}, {17, 15, 32, 32}, {0, 0, 18, 9}, {0, 0, 32, 32}
};
constexpr MarkerClip badges_clips[] = {{0, 0, 32, 32}, {0, 0, 32, 32}, {0, 0, 32, 32}};
constexpr MarkerClip points_clips[] = {
    {0, 0, 32, 32},
    {0, 0, 32, 32},
    {31, 31, 32, 32},
    {0, 0, 32, 32},
    {0, 0, 0, 0},
    {0, 0, 32, 32},
    {0, 0, 32, 32}
};
constexpr MarkerClip selection_clips[] = {{0, 0, 32, 32}, {12, 11, 32, 32}, {0, 0, 16, 17}};

/// One territory and its window. Use the console's own projection, with
/// the same word and font metrics as the recorded captions.
struct Example {
    CrusadesData data{};
    MarkerView view{};

    /// Use the recorded view and one territory at the given anchor.
    explicit Example(const auto& c, MarkerMode mode) {
        data.painted.width = 1672;
        data.painted.height = 1083;
        data.markers.attack.frames.resize(10);
        data.markers.mini_fire.frames.resize(5);
        auto& parcel = data.map.territories.emplace_back();
        parcel.name = "Arx";
        parcel.fire_x = c.parcel_x;
        parcel.fire_y = c.parcel_y;
        view.x = c.console_x;
        view.y = c.console_y;
        view.selected = c.console_selected;
        view.mode = mode;
        view.project = [this](MarkerPoint p) {
            const auto point = meta::on_small_map(data.painted, {p.x, p.y});
            return MarkerPoint{point.x, point.y};
        };
        view.measure = [](std::string_view text) {
            OA_CHECK(text == "Arx");
            return MarkerPoint{21, 11};
        };
    }
};

/// The recorded positions are words, including negative places at the
/// window's upper and left edges.
int32_t coordinate(int64_t value) {
    return static_cast<int32_t>(static_cast<uint32_t>(value));
}

/// The first of the four pieces gives the whole box's top left. Small
/// boxes are placed against the outer corner of the small map's frame.
void check_sprite(const MapMarker& marker, const auto& place, MarkerKind kind, MarkerClip clip) {
    const bool small = kind == MarkerKind::small_point || kind == MarkerKind::badge;
    OA_CHECK(marker.kind == kind);
    OA_CHECK(marker.territory == 0);
    OA_CHECK(marker.x + (small ? 450 : 0) == coordinate(place.arguments[1].offset));
    OA_CHECK(marker.y + (small ? 112 : 0) == coordinate(place.arguments[2].offset));
    OA_CHECK(marker.clip == clip);
}

/// The selected territory has no large fire. Held and idle ones have none either.
void check_fires() {
    std::size_t clip = 0;
    for (const auto& c : fires_cases) {
        Example example(c, MarkerMode::fires);
        auto& parcel = example.data.map.territories.front();
        parcel.owner = static_cast<Owner>(c.parcel_owner);
        parcel.activity_count = c.parcel_count;
        parcel.fire_step = c.parcel_step;
        auto markers = map_markers(example.data, example.view);
        std::erase_if(markers, [](const auto& marker) {
            return marker.kind == MarkerKind::highlight;
        });
        OA_CHECK(markers.size() == c.call_count / 5);
        if (c.call_count == 0)
            continue;
        const auto& activity = fires_calls[c.first_call + 4];
        OA_CHECK(activity.called == fires_calls_activity);
        if (!markers.empty()) {
            check_sprite(
                markers.front(), fires_calls[c.first_call], MarkerKind::fire, fires_clips[clip]
            );
            OA_CHECK(markers.front().level == activity.arguments[1].offset);
        }
        ++clip;
    }
    OA_CHECK(clip == std::size(fires_clips));
}

/// Only the recorded frame has ink in these three sheets. A fourth level
/// asks for no frame at all, even though the territory is in view.
void check_fire_frames() {
    for (std::size_t i = 0; i < std::size(fire_frames_cases); ++i) {
        const auto& c = fire_frames_cases[i];
        Example example(c, MarkerMode::fires);
        example.view.tick = c.console_tick;
        auto& parcel = example.data.map.territories.front();
        parcel.activity_count = c.parcel_count;
        const auto& activity = fires_cases[i];
        parcel.fire_step = coordinate(fires_calls[activity.first_call + 4].arguments[2].offset);
        const auto level =
            static_cast<std::size_t>(fires_calls[activity.first_call + 4].arguments[1].offset);
        const auto* calls = fire_frames_calls + c.first_call;
        const bool drawn = c.call_count > 4;
        for (auto& sheet : example.data.markers.activity) {
            sheet.frames.resize(c.frames_count, {32, 32, 15, 16, std::vector<uint8_t>(1024, 9)});
        }
        if (drawn) {
            OA_CHECK(calls[5].called == fire_frames_calls_frame);
            const auto frame = static_cast<std::size_t>(calls[5].arguments[1].offset);
            auto& sheet = example.data.markers.activity[level];
            sheet.frames.at(frame).pixels.assign(1024, 1);
        } else {
            for (auto& sheet : example.data.markers.activity)
                for (auto& frame : sheet.frames)
                    frame.pixels.assign(1024, 1);
        }
        ColourPicture window{412, 262, std::vector<uint16_t>(412 * 262)};
        ColourPicture small{160, 103, std::vector<uint16_t>(160 * 103)};
        meta::draw_markers(example.data, example.view, window, small);
        const auto painted =
            std::count_if(window.pixels.begin(), window.pixels.end(), [](uint16_t pixel) {
                return pixel != 0;
            });
        if (!drawn) {
            OA_CHECK(painted == 0);
            continue;
        }
        const auto& clip = fires_clips[i];
        const auto x = coordinate(calls[0].arguments[1].offset) + clip.left;
        const auto y = coordinate(calls[0].arguments[2].offset) + clip.top;
        OA_CHECK(window.pixels.at(static_cast<std::size_t>(y * 412 + x)) != 0);
        OA_CHECK(
            painted ==
            (std::min(31, clip.right) - clip.left + 1) * (std::min(31, clip.bottom) - clip.top + 1)
        );
    }
}

/// A small fire follows the territory on the whole map, even outside the view.
void check_badges() {
    std::size_t clip = 0;
    for (const auto& c : badges_cases) {
        Example example(c, MarkerMode::fires);
        example.data.map.mini_fires.push_back(c.picks_index);
        example.data.map.territories.front().fire_step = c.parcel_step;
        example.data.markers.mini_fire.frames.resize(c.frames_count);
        example.view.tick = c.console_tick;
        auto markers = map_markers(example.data, example.view);
        std::erase_if(markers, [](const auto& marker) {
            return marker.kind == MarkerKind::highlight;
        });
        OA_CHECK(markers.size() == c.call_count / 6);
        if (c.call_count == 0)
            continue;
        const auto* calls = badges_calls + c.first_call;
        if (!markers.empty()) {
            check_sprite(markers.front(), calls[0], MarkerKind::badge, badges_clips[clip]);
            OA_CHECK(markers.front().frame == calls[4].arguments[1].offset);
        }
        ++clip;
    }
    OA_CHECK(clip == std::size(badges_clips));
}

/// The scale's inputs are the four bytes of side, one of count and four
/// of fraction. The case starts with nine zero bytes.
void check_bars() {
    for (const auto& c : bars_cases) {
        Example example(c, MarkerMode::bars);
        auto& parcel = example.data.map.territories.front();
        parcel.activity_count = c.parcel_count;
        parcel.owner = static_cast<Owner>(c.parcel_owner);
        parcel.activity_side = c.parcel_side;
        parcel.activity_scale = std::bit_cast<float>(c.parcel_scale);
        const auto markers = map_markers(example.data, example.view);
        OA_CHECK(markers.size() == c.call_count / 2);
        if (c.call_count == 0 || markers.empty())
            continue;
        const auto& place = bars_calls[c.first_call + 1];
        const auto& bar = markers.front();
        OA_CHECK(bar.kind == MarkerKind::bar);
        OA_CHECK(bar.territory == 0);
        OA_CHECK(bar.x == place.arguments[0].offset);
        OA_CHECK(bar.y == place.arguments[1].offset);
        uint8_t scale[9]{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = bars_changes[c.first_change + i];
            scale[change.offset - 5418] = change.value;
        }
        OA_CHECK(bar.count == scale[4]);
        const auto side = static_cast<uint32_t>(bar.side);
        const auto fraction = std::bit_cast<uint32_t>(bar.fraction);
        for (unsigned i = 0; i < 4; ++i) {
            OA_CHECK(static_cast<uint8_t>(side >> (8 * i)) == scale[i]);
            OA_CHECK(static_cast<uint8_t>(fraction >> (8 * i)) == scale[5 + i]);
        }
    }
}

/// A point in view is drawn before its small counterpart. Out of view
/// only the small one remains, for any side.
void check_points() {
    std::size_t clip = 0;
    for (const auto& c : points_cases) {
        Example example(c, MarkerMode::points);
        const auto side = static_cast<Owner>(c.picks_side);
        example.data.map.needed.push_back({c.picks_index, side});
        const auto markers = map_markers(example.data, example.view);
        const auto count = c.call_count / 7;
        OA_CHECK(markers.size() == count);
        for (uint32_t i = 0; i < count; ++i) {
            const auto* calls = points_calls + c.first_call + 7 * i;
            const auto kind = i + 1 == count ? MarkerKind::small_point : MarkerKind::point;
            if (i < markers.size()) {
                check_sprite(markers[i], calls[0], kind, points_clips[clip]);
                OA_CHECK(markers[i].side == side);
                OA_CHECK(markers[i].frame == calls[5].arguments[1].offset);
            }
            ++clip;
        }
    }
    OA_CHECK(clip == std::size(points_clips));
}

/// Caption positions are independent of the fire anchor.
void check_captions() {
    for (const auto& c : captions_cases) {
        Example example(c, MarkerMode::points);
        auto& parcel = example.data.map.territories.front();
        parcel.text_x = c.parcel_x;
        parcel.text_y = c.parcel_y;
        parcel.fire_x = parcel.fire_y = 0;
        const auto markers = map_markers(example.data, example.view);
        const auto& call = captions_calls[c.first_call + 2];
        const bool drawn = call.called == captions_calls_draw;
        OA_CHECK(markers.size() == (drawn ? 1u : 0u));
        if (!drawn || markers.empty())
            continue;
        const auto& caption = markers.front();
        OA_CHECK(caption.kind == MarkerKind::caption);
        OA_CHECK(caption.territory == 0);
        OA_CHECK(caption.x == call.arguments[1].offset);
        OA_CHECK(caption.y == call.arguments[2].offset);
    }
}

/// Every set ends in the same clipped, animated selection.
void check_selection() {
    std::size_t clip = 0;
    for (const auto& c : selection_cases) {
        for (const auto mode : {MarkerMode::fires, MarkerMode::bars, MarkerMode::points}) {
            Example example(c, mode);
            example.data.map.territories.front().owner = Owner::honor;
            example.data.markers.attack.frames.resize(c.frames_count);
            example.view.tick = c.console_tick;
            const auto markers = map_markers(example.data, example.view);
            OA_CHECK(markers.size() == c.call_count / 6);
            if (c.call_count == 0 || markers.empty())
                continue;
            const auto* calls = selection_calls + c.first_call;
            check_sprite(markers.front(), calls[0], MarkerKind::highlight, selection_clips[clip]);
            OA_CHECK(markers.front().frame == calls[4].arguments[1].offset);
        }
        if (c.call_count != 0)
            ++clip;
    }
    OA_CHECK(clip == std::size(selection_clips));
}

/// One unselected active point and one selected held territory make every
/// marker pass visible once. Compare the order, leaving panel pictures out.
void check_layers() {
    for (const auto& c : layers_cases) {
        Example example(fires_cases[0], static_cast<MarkerMode>(c.console_mode));
        example.view.selected = c.console_selected;
        auto& map = example.data.map;
        auto& active = map.territories.front();
        active.activity_count = 3;
        active.fire_step = 7;
        active.text_x = active.fire_x;
        active.text_y = active.fire_y;
        map.needed.push_back({0, Owner::honor});
        map.mini_fires.push_back(0);
        auto& selected = map.territories.emplace_back();
        selected.name = "Arx";
        selected.owner = Owner::honor;
        selected.fire_x = 530;
        selected.fire_y = 355;
        std::vector<MarkerKind> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            switch (layers_calls[c.first_call + i].called) {
            case layers_calls_fires:
                expected.push_back(MarkerKind::fire);
                break;
            case layers_calls_badges:
                expected.push_back(MarkerKind::badge);
                break;
            case layers_calls_bars:
                expected.push_back(MarkerKind::bar);
                break;
            case layers_calls_points:
                expected.push_back(MarkerKind::point);
                expected.push_back(MarkerKind::small_point);
                break;
            case layers_calls_captions:
                expected.push_back(MarkerKind::caption);
                break;
            case layers_calls_highlight:
                expected.push_back(MarkerKind::highlight);
                break;
            default:
                break;
            }
        }
        std::vector<MarkerKind> actual;
        for (const auto& marker : map_markers(example.data, example.view))
            actual.push_back(marker.kind);
        OA_CHECK(actual == expected);
    }
}

/// Both keys change the same map in place. A red fire and a green point
/// occupy one pixel, and only the bar reaches the column to its left.
void check_keys() {
    CrusadesData data;
    data.map.entered = true;
    data.map.owners_known = true;
    data.painted.width = 412;
    data.painted.height = 262;
    data.painted.pixels.assign(412 * 262, 0xffff);
    data.map.territories.resize(2);
    auto& t = data.map.territories[1];
    t.fire_x = 150;
    t.fire_y = 130;
    t.activity_count = 3;
    data.map.needed.push_back({1, Owner::honor});
    auto& fire = data.markers.activity[0];
    auto& point = data.markers.strategic[1];
    fire.frames.push_back({1, 1, 0, 0, {1}});
    point.frames.push_back({1, 1, 0, 0, {1}});
    fire.palette[1][0] = 255;
    point.palette[1][1] = 255;
    meta::MetaConsole console;
    oa::formats::gui::Widget panel;
    console.open(data, {});
    OA_CHECK(console.refresh_under("bymetaconsole", panel));
    const auto check_mode = [&](int32_t mode) {
        const auto pictures = console.pictures();
        OA_CHECK(!pictures.empty());
        if (pictures.empty())
            return;
        const auto map = pictures.front().samples;
        const auto centre = map[130 * 412 + 149];
        OA_CHECK((centre == 0xfc00) == (mode == 0));
        OA_CHECK((centre == 0x83e0) == (mode == 5));
        OA_CHECK((map[130 * 412 + 140] != 0xffff) == (mode == 3));
    };
    for (const auto& c : marker_keys_cases) {
        check_mode(c.console_mode);
        OA_CHECK(console.key(panel, c.event_code) == (c.result != 0));
        OA_CHECK(console.refresh_under("bymetaconsole", panel));
        OA_CHECK(c.change_count == 1);
        check_mode(marker_keys_changes[c.first_change].value);
    }
}

} // namespace

int main() {
    check_keys();
    check_fires();
    check_fire_frames();
    check_badges();
    check_bars();
    check_points();
    check_captions();
    check_selection();
    check_layers();
    return oa::test::check_exit_status();
}

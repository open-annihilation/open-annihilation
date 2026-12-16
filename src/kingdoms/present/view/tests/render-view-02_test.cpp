// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check camera reset, saved views, screenshot requests and clipped order rectangles.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;
namespace bank = oa::data::save_bank;
using Vertex = present::core::HandlerVertex;
using Command = sim::ai::profile::ProfileTokens;
using Point = sim::map::CellPoint;

// Reference cases, generated: set nqnnygtvhs, 1 case. Do not edit by hand.
enum ResetBuffer : int8_t { reset_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResetCase {
    ResetRef match{};
    /// Index into reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ResetCase reset_cases[] = {
    {{reset_game, 0}, 0, 88},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ResetChange reset_changes[] = {
    {reset_game, 85668, 0x00}, {reset_game, 85669, 0x00}, {reset_game, 85670, 0x00},
    {reset_game, 85671, 0x00}, {reset_game, 85672, 0x00}, {reset_game, 85673, 0x00},
    {reset_game, 85674, 0x00}, {reset_game, 85675, 0x00}, {reset_game, 85676, 0x00},
    {reset_game, 85677, 0x00}, {reset_game, 85678, 0x00}, {reset_game, 85679, 0x00},
    {reset_game, 85680, 0x00}, {reset_game, 85681, 0x00}, {reset_game, 85682, 0x00},
    {reset_game, 85683, 0x00}, {reset_game, 85684, 0x00}, {reset_game, 85685, 0x00},
    {reset_game, 85686, 0x00}, {reset_game, 85687, 0x00}, {reset_game, 85688, 0x00},
    {reset_game, 85689, 0x00}, {reset_game, 85690, 0x00}, {reset_game, 85691, 0x00},
    {reset_game, 85692, 0x00}, {reset_game, 85693, 0x00}, {reset_game, 85694, 0x00},
    {reset_game, 85695, 0x00}, {reset_game, 85696, 0x00}, {reset_game, 85697, 0x00},
    {reset_game, 85698, 0x00}, {reset_game, 85699, 0x00}, {reset_game, 85700, 0x00},
    {reset_game, 85701, 0x00}, {reset_game, 85702, 0x00}, {reset_game, 85703, 0x00},
    {reset_game, 85704, 0x00}, {reset_game, 85705, 0x00}, {reset_game, 85706, 0x00},
    {reset_game, 85707, 0x00}, {reset_game, 85708, 0x00}, {reset_game, 85709, 0x00},
    {reset_game, 85710, 0x00}, {reset_game, 85711, 0x00}, {reset_game, 85712, 0x00},
    {reset_game, 85713, 0x00}, {reset_game, 85714, 0x00}, {reset_game, 85715, 0x00},
    {reset_game, 85716, 0x00}, {reset_game, 85717, 0x00}, {reset_game, 85718, 0x00},
    {reset_game, 85719, 0x00}, {reset_game, 85720, 0x00}, {reset_game, 85721, 0x00},
    {reset_game, 85722, 0x00}, {reset_game, 85723, 0x00}, {reset_game, 85724, 0x00},
    {reset_game, 85725, 0x00}, {reset_game, 85726, 0x00}, {reset_game, 85727, 0x00},
    {reset_game, 85728, 0x00}, {reset_game, 85729, 0x00}, {reset_game, 85730, 0x00},
    {reset_game, 85731, 0x00}, {reset_game, 85732, 0x00}, {reset_game, 85733, 0x00},
    {reset_game, 85734, 0x00}, {reset_game, 85735, 0x00}, {reset_game, 85736, 0x00},
    {reset_game, 85737, 0x00}, {reset_game, 85738, 0x00}, {reset_game, 85739, 0x00},
    {reset_game, 85740, 0x00}, {reset_game, 85741, 0x00}, {reset_game, 85742, 0x00},
    {reset_game, 85743, 0x00}, {reset_game, 85744, 0x00}, {reset_game, 85745, 0x00},
    {reset_game, 85746, 0x00}, {reset_game, 85747, 0x00}, {reset_game, 85748, 0x00},
    {reset_game, 85749, 0x00}, {reset_game, 85750, 0x00}, {reset_game, 85751, 0x00},
    {reset_game, 85752, 0x00}, {reset_game, 85753, 0x00}, {reset_game, 85754, 0x00},
    {reset_game, 85755, 0x00},
};
// End of reference cases nqnnygtvhs.

// Reference cases, generated: set qmzttnpwpv, 3 cases. Do not edit by hand.
enum LoadBuffer : int8_t { load_game, load_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCase {
    LoadRef bank_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    LoadRef match{};
    /// Index into load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCase load_cases[] = {
    {{load_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {128u, 0u, 1u, 255u},
     {load_game, 0},
     0,
     3,
     0,
     8},
    {{load_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {128u, 0u, 1u, 255u},
     {load_game, 0},
     3,
     21,
     8,
     14},
    {{load_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {128u, 0u, 1u, 255u},
     {load_game, 0},
     24,
     17,
     22,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadChange load_changes[] = {
    {load_game, 85708, 0x00}, {load_game, 85710, 0x00}, {load_game, 85711, 0x00},
    {load_game, 85676, 0xed}, {load_game, 85677, 0xff}, {load_game, 85678, 0xff},
    {load_game, 85679, 0xff}, {load_game, 85684, 0x08}, {load_game, 85685, 0x00},
    {load_game, 85686, 0x00}, {load_game, 85687, 0x00}, {load_game, 85688, 0x64},
    {load_game, 85692, 0x23}, {load_game, 85693, 0x00}, {load_game, 85694, 0x00},
    {load_game, 85695, 0x00}, {load_game, 85700, 0xf7}, {load_game, 85701, 0xff},
    {load_game, 85702, 0xff}, {load_game, 85703, 0xff}, {load_game, 85704, 0xf4},
    {load_game, 85705, 0x01}, {load_game, 85708, 0x01}, {load_game, 85710, 0x80},
    {load_game, 85676, 0x00}, {load_game, 85680, 0x0c}, {load_game, 85684, 0x0e},
    {load_game, 85685, 0x00}, {load_game, 85686, 0x00}, {load_game, 85687, 0x00},
    {load_game, 85688, 0x10}, {load_game, 85692, 0x00}, {load_game, 85693, 0x00},
    {load_game, 85694, 0x00}, {load_game, 85695, 0x00}, {load_game, 85696, 0x0d},
    {load_game, 85700, 0x0f}, {load_game, 85704, 0x11}, {load_game, 85708, 0x01},
    {load_game, 85709, 0x01}, {load_game, 85711, 0x01},
};

enum LoadCalled : uint8_t { load_calls_select, load_calls_read, load_calls_place };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCall {
    LoadCalled called{};
    uint8_t argument_count{};
    LoadRef arguments[3]{};
    LoadRef result{};
};

inline constexpr LoadCall load_calls[] = {
    {load_calls_select, 2, {{load_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 4294966840}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 123}},
    {load_calls_place, 3, {{-1, 123}, {-1, 4294966840}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_select, 2, {{load_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 321}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 800}},
    {load_calls_place, 3, {{-1, 800}, {-1, 321}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 257}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 4294967277}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 35}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 256}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 128}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 8}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 4294967287}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 4294967295}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 100}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 500}},
    {load_calls_select, 2, {{load_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 700}},
    {load_calls_read, 3, {{load_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 200}},
    {load_calls_place, 3, {{-1, 200}, {-1, 700}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 12}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 13}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 14}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 15}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 16}},
    {load_calls_read, 3, {{load_bank, 0}, {-2, 0}, {-1, 0}}, {-1, 17}},
};
// End of reference cases qmzttnpwpv.

// Reference cases, generated: set nknhhwjspr, 3 cases. Do not edit by hand.
enum SaveBuffer : int8_t { save_game, save_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveCase {
    SaveRef bank_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    SaveRef match{};
    /// Index into save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveCase save_cases[] = {
    {{save_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {128u, 0u, 1u, 255u},
     {save_game, 0},
     0,
     12},
    {{save_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {0u, 0u, 0u, 0u},
     {save_game, 0},
     12,
     3},
    {{save_bank, 0},
     123,
     -456,
     {1, 2, -3, 4},
     {-10, 20, 30, 40},
     {1u, 2u, 3u, 4u},
     {save_game, 0},
     15,
     15},
};

enum SaveCalled : uint8_t { save_calls_select, save_calls_write };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveCall {
    SaveCalled called{};
    uint8_t argument_count{};
    SaveRef arguments[3]{};
    SaveRef result{};
};

inline constexpr SaveCall save_calls[] = {
    {save_calls_select, 2, {{save_bank, 0}, {-3, 0}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 128}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4294967286}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4294967293}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 30}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 255}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 40}}, {-1, 1}},
    {save_calls_select, 2, {{save_bank, 0}, {-3, 0}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 1}},
    {save_calls_select, 2, {{save_bank, 0}, {-3, 0}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 123}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-3, 0}, {-1, 4294966840}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4294967286}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 2}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 2}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 20}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 3}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4294967293}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 30}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 4}}, {-1, 1}},
    {save_calls_write, 3, {{save_bank, 0}, {-2, 0}, {-1, 40}}, {-1, 1}},
};
// End of reference cases nknhhwjspr.

// Reference cases, generated: set tjpjpjpggz, 10 cases. Do not edit by hand.
enum LargeScreenshotBuffer : int8_t {
    large_screenshot_game,
    large_screenshot_command,
    large_screenshot_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LargeScreenshotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LargeScreenshotCase {
    LargeScreenshotRef command_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_columns{};
    int32_t game_rows{};
    int32_t command_count{};
    uint8_t text_first[16]{};
    LargeScreenshotRef match{};
    /// Index into large_screenshot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into large_screenshot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LargeScreenshotCase large_screenshot_cases[] = {
    {{large_screenshot_command, 0},
     2500,
     1800,
     7000,
     5000,
     51,
     39,
     1,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     0,
     2,
     0,
     4},
    {{large_screenshot_command, 0},
     1,
     7000,
     5000,
     6000,
     40,
     30,
     2,
     {49u, 57u, 48u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     2,
     2,
     4,
     5},
    {{large_screenshot_command, 0},
     2500,
     1500,
     5000,
     4000,
     59,
     41,
     3,
     {45u, 50u, 48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     4,
     2,
     9,
     6},
    {{large_screenshot_command, 0},
     2970,
     1990,
     4000,
     3000,
     40,
     30,
     3,
     {50u, 48u, 48u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     6,
     2,
     15,
     6},
    {{large_screenshot_command, 0},
     1300,
     3000,
     5000,
     4000,
     40,
     30,
     3,
     {57u, 48u, 48u, 48u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     8,
     2,
     21,
     6},
    {{large_screenshot_command, 0},
     250,
     456,
     4097,
     3409,
     40,
     30,
     3,
     {97u, 76u, 76u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     10,
     2,
     27,
     6},
    {{large_screenshot_command, 0},
     20,
     50,
     710,
     420,
     60,
     46,
     3,
     {49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     12,
     2,
     33,
     6},
    {{large_screenshot_command, 0},
     1600,
     1750,
     4900,
     3600,
     43,
     31,
     3,
     {49u, 51u, 53u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     14,
     2,
     39,
     6},
    {{large_screenshot_command, 0},
     2147483640,
     -2147483600,
     4800,
     2300,
     40,
     30,
     3,
     {49u, 53u, 48u, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     16,
     2,
     45,
     6},
    {{large_screenshot_command, 0},
     800,
     1200,
     5000,
     4000,
     40,
     30,
     3,
     {97u, 108u, 108u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {large_screenshot_game, 0},
     18,
     2,
     51,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LargeScreenshotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LargeScreenshotChange large_screenshot_changes[] = {
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
    {large_screenshot_game, 106292, 0xa4}, {large_screenshot_game, 106293, 0x09},
};

enum LargeScreenshotCalled : uint8_t {
    large_screenshot_calls_integer,
    large_screenshot_calls_text_arg,
    large_screenshot_calls_mkdir,
    large_screenshot_calls_write,
    large_screenshot_calls_stamp
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LargeScreenshotCall {
    LargeScreenshotCalled called{};
    uint8_t argument_count{};
    LargeScreenshotRef arguments[6]{};
    LargeScreenshotRef result{};
};

inline constexpr LargeScreenshotCall large_screenshot_calls[] = {
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 1308}, {-1, 912}, {-1, 3200}, {-1, 2400}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 1901}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 3600}, {-1, 1901}, {-1, 2400}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967276}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 259}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 2500}, {-1, 1500}, {-1, 944}, {-1, 656}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 2001}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 1503}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 1999}, {-1, 1479}, {-1, 2001}, {-1, 1503}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 9000}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 801}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 2840}, {-1, 5000}, {-1, 801}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer, 3, {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 800}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4097}, {-1, 3409}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer, 3, {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {large_screenshot_calls_integer, 3, {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}}, {-1, 2}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 710}, {-1, 420}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 1351}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 1803}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 1269}, {-1, 1097}, {-1, 1351}, {-1, 1803}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}},
     {-1, 1501}},
    {large_screenshot_calls_integer,
     3,
     {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}},
     {-1, 981}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 3299}, {-1, 1319}, {-1, 1501}, {-1, 981}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
    {large_screenshot_calls_integer, 3, {{large_screenshot_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {large_screenshot_calls_integer, 3, {{large_screenshot_command, 0}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {large_screenshot_calls_text_arg,
     3,
     {{large_screenshot_command, 0}, {-1, 1}, {-3, 0}},
     {large_screenshot_text, 0}},
    {large_screenshot_calls_mkdir, 1, {{-2, 0}}, {-1, 0}},
    {large_screenshot_calls_write,
     6,
     {{-2, 0}, {-3, 0}, {-1, 800}, {-1, 1200}, {-1, 640}, {-1, 480}},
     {-1, 0}},
    {large_screenshot_calls_stamp, 0, {}, {-1, 2468}},
};
// End of reference cases tjpjpjpggz.

// Reference cases, generated: set xtkygjjvzz, 12 cases. Do not edit by hand.
enum OutlineBuffer : int8_t {
    outline_game,
    outline_frame,
    outline_order,
    outline_owner,
    outline_middle,
    outline_holder,
    outline_backend,
    outline_table,
    outline_unused
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OutlineCase {
    OutlineRef frame_ref{};
    OutlineRef order_ref{};
    OutlineRef middle_ref{};
    OutlineRef unused_ref{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t frame_x{};
    int32_t frame_z{};
    OutlineRef order_bound{};
    int32_t order_points[6]{};
    uint32_t owner_flags{};
    OutlineRef match{};
    /// Index into outline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OutlineCase outline_cases[] = {
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {983040, 327681, 1966082, 4980739, -196604, 3932165},
     16u,
     {outline_game, 0},
     0,
     12,
     0,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {6291456, -458751, 5439490, 1310723, 458756, 1310725},
     239u,
     {outline_game, 0},
     12,
     12,
     11,
     12},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {327680, 458753, 196610, 6619139, 589828, 2293765},
     0u,
     {outline_game, 0},
     24,
     12,
     23,
     12},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {1900544, 196609, 917506, 8192003, 131076, 6422533},
     16u,
     {outline_game, 0},
     36,
     12,
     35,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {-131072, -196607, 6029314, 8323075, 655364, -1310715},
     16u,
     {outline_game, 0},
     48,
     12,
     46,
     10},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {-196608, -262143, 851970, 589827, 524292, 3932165},
     16u,
     {outline_game, 0},
     60,
     12,
     56,
     10},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {1966080, 1, 3276802, 1966083, 4, 3276805},
     0u,
     {outline_game, 0},
     72,
     12,
     66,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {2147483647, (-2147483647 - 1), -16, 12, -1, -3},
     16u,
     {outline_game, 0},
     84,
     12,
     77,
     2},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     100,
     80,
     10,
     5,
     {outline_owner, 0},
     {655360, 1, 327682, 7208963, 4, 5570565},
     0u,
     {outline_game, 0},
     96,
     12,
     79,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     -1,
     80,
     10,
     5,
     {outline_owner, 0},
     {589824, 1, 1310722, 655363, 4, 2359301},
     16u,
     {outline_game, 0},
     108,
     12,
     90,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     (-2147483647 - 1),
     80,
     10,
     5,
     {outline_owner, 0},
     {589824, 1, 1310722, 655363, 4, 2359301},
     16u,
     {outline_game, 0},
     120,
     12,
     101,
     11},
    {{outline_frame, 0},
     {outline_order, 0},
     {outline_middle, 0},
     {outline_unused, 0},
     2147483647,
     80,
     -2147483647,
     5,
     {outline_owner, 0},
     {0, 1, 1310722, 65539, 4, 2359301},
     16u,
     {outline_game, 0},
     132,
     12,
     112,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OutlineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OutlineChange outline_changes[] = {
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x80},  {outline_middle, 2, 0x2d},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x01}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x2d}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x3a},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x80}, {outline_middle, 10, 0x33}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x35},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x08}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x13}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x4d},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x80},
    {outline_middle, 6, 0x02}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x38}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x80},  {outline_middle, 2, 0x3e},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x80},
    {outline_middle, 6, 0x03}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x24}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x03},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x02}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x80}, {outline_middle, 10, 0x24}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x1e},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x32}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x06}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x00},
    {outline_middle, 3, 0xc0}, {outline_middle, 4, 0xff},  {outline_middle, 5, 0xff},
    {outline_middle, 6, 0xff}, {outline_middle, 7, 0x3f},  {outline_middle, 8, 0xf7},
    {outline_middle, 9, 0xff}, {outline_middle, 10, 0xff}, {outline_middle, 11, 0xff},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x00},  {outline_middle, 2, 0x3c},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x2d}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x80},  {outline_middle, 2, 0x09},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x1c}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x80},  {outline_middle, 2, 0x09},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x1c}, {outline_middle, 11, 0x00},
    {outline_middle, 0, 0x01}, {outline_middle, 1, 0x80},  {outline_middle, 2, 0x00},
    {outline_middle, 3, 0x00}, {outline_middle, 4, 0x02},  {outline_middle, 5, 0x00},
    {outline_middle, 6, 0x00}, {outline_middle, 7, 0x00},  {outline_middle, 8, 0x03},
    {outline_middle, 9, 0x00}, {outline_middle, 10, 0x1c}, {outline_middle, 11, 0x00},
};

enum OutlineCalled : uint8_t {
    outline_calls_visible,
    outline_calls_holder,
    outline_calls_acquire,
    outline_calls_state,
    outline_calls_draw,
    outline_calls_leave,
    outline_calls_code
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OutlineCall {
    OutlineCalled called{};
    uint8_t argument_count{};
    OutlineRef arguments[4]{};
    OutlineRef result{};
};

inline constexpr OutlineCall outline_calls[] = {
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 5}, {-1, 23}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 66}, {-1, 23}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 66}, {-1, 57}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 5}, {-1, 57}}, {-1, 0}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 66}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 10}, {-1, 12}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 86}, {-1, 12}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 86}, {-1, 82}}, {-1, 8}},
    {outline_calls_code, 2, {{-1, 10}, {-1, 82}}, {-1, 8}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 12}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 66}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967291}, {-1, 4294967291}}, {-1, 5}},
    {outline_calls_code, 2, {{-1, 91}, {-1, 4294967291}}, {-1, 4}},
    {outline_calls_code, 2, {{-1, 91}, {-1, 26}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967291}, {-1, 26}}, {-1, 1}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 19}, {-1, 8}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 115}, {-1, 8}}, {-1, 2}},
    {outline_calls_code, 2, {{-1, 115}, {-1, 92}}, {-1, 10}},
    {outline_calls_code, 2, {{-1, 19}, {-1, 92}}, {-1, 8}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967284}, {-1, 4294967266}}, {-1, 5}},
    {outline_calls_code, 2, {{-1, 117}, {-1, 4294967266}}, {-1, 6}},
    {outline_calls_code, 2, {{-1, 117}, {-1, 89}}, {-1, 10}},
    {outline_calls_code, 2, {{-1, 4294967284}, {-1, 89}}, {-1, 9}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967283}, {-1, 10}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 10}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 51}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 4294967283}, {-1, 51}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 20}, {-1, 45}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 20}, {-1, 45}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 20}, {-1, 45}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 20}, {-1, 45}}, {-1, 0}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 66}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 100}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 100}, {-1, 80}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 80}}, {-1, 0}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 15}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 15}}, {-1, 2}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 31}}, {-1, 2}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 31}}, {-1, 1}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 15}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 15}}, {-1, 2}},
    {outline_calls_code, 2, {{-1, 0}, {-1, 31}}, {-1, 2}},
    {outline_calls_code, 2, {{-1, 4294967295}, {-1, 31}}, {-1, 1}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
    {outline_calls_visible, 1, {{outline_order, 54}}, {-1, 1}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_acquire, 1, {{outline_holder, 0}}, {outline_backend, 0}},
    {outline_calls_state, 3, {{outline_backend, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 2147483648}, {-1, 15}}, {-1, 1}},
    {outline_calls_code, 2, {{-1, 2147483647}, {-1, 15}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 2147483647}, {-1, 31}}, {-1, 0}},
    {outline_calls_code, 2, {{-1, 2147483648}, {-1, 31}}, {-1, 1}},
    {outline_calls_draw, 4, {{outline_backend, 0}, {-1, 2}, {-2, 0}, {-1, 12}}, {-1, 0}},
    {outline_calls_holder, 0, {}, {outline_holder, 0}},
    {outline_calls_leave, 1, {{outline_holder, 0}}, {-1, 0}},
};
// End of reference cases xtkygjjvzz.

constexpr const char* load_keys[] = {
    "Camera",      "Z Position",  "X Position",  nullptr,       "PresetUsed0", "PresetUsed1",
    "PresetUsed2", "PresetUsed3", "Camera",      "Z Position",  "X Position",  nullptr,
    "PresetUsed0", "PresetX0",    "PresetZ0",    "PresetUsed1", "PresetUsed2", "PresetX2",
    "PresetZ2",    "PresetUsed3", "PresetX3",    "PresetZ3",    "Camera",      "Z Position",
    "X Position",  nullptr,       "PresetUsed0", "PresetX0",    "PresetZ0",    "PresetUsed1",
    "PresetX1",    "PresetZ1",    "PresetUsed2", "PresetX2",    "PresetZ2",    "PresetUsed3",
    "PresetX3",    "PresetZ3",
};
constexpr const char* save_keys[] = {
    "Camera",      "X Position", "Z Position", "PresetUsed0", "PresetX0",   "PresetZ0",
    "PresetUsed2", "PresetX2",   "PresetZ2",   "PresetUsed3", "PresetX3",   "PresetZ3",
    "Camera",      "X Position", "Z Position", "Camera",      "X Position", "Z Position",
    "PresetUsed0", "PresetX0",   "PresetZ0",   "PresetUsed1", "PresetX1",   "PresetZ1",
    "PresetUsed2", "PresetX2",   "PresetZ2",   "PresetUsed3", "PresetX3",   "PresetZ3",
};
constexpr Vertex submitted[] = {
    {5, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {10, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {10, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {10, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {100, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {99, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {19, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {19, 80, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 79, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {-1, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {-1, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
};

/// Apply only the bytes that changed, so a write to either neighbour fails too.
template <class Record, class Case, class Change, size_t N>
void check_changes(
    const Record& actual,
    Record expected,
    const Case& sample,
    const Change (&changes)[N],
    int buffer
) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change :
         std::span(changes).subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == buffer);
        bytes[change.offset] = std::byte{change.value};
    }
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(Record)) == 0);
}

/// Fill the neighbours with the same marker as the region being cleared.
void check_reset() {
    for (const auto& sample : reset_cases) {
        KingdomsGame game{};
        std::memset(&game, 0xad, sizeof(game));
        const auto before = game;
        view::render_zero_camera_block(game);
        check_changes(game, before, sample, reset_changes, reset_game);
    }
}

/// Give the camera a mixture of occupied and stale coordinates.
template <class Case>
void set_camera(KingdomsGame& game, const Case& sample) {
    game.view_x = sample.game_x;
    game.view_y = sample.game_z;
    view::CameraPresets slots{};
    for (size_t i = 0; i < 4; ++i) {
        slots.x[i] = sample.game_px[i];
        slots.z[i] = sample.game_pz[i];
        slots.used[i] = sample.game_used[i];
    }
    std::memcpy(game.block_after_focus_object, &slots, sizeof(slots));
}

/// Check the position request separately from the bank's writes to the bookmarks.
void check_load() {
    for (const auto& sample : load_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        const auto before = game;
        bank::Bank saved{};
        OA_CHECK(bank::bank_reset(&saved));
        bank::bank_open_account(&saved, load_keys[sample.first_call]);
        for (auto i = sample.first_call; i < sample.first_call + sample.call_count; ++i) {
            const auto& call = load_calls[i];
            if (call.called == load_calls_read && call.result.offset != call.arguments[2].offset)
                OA_CHECK(
                    bank::bank_set_int(
                        &saved, load_keys[i], static_cast<int32_t>(call.result.offset)
                    )
                );
        }
        bank::bank_open_account(&saved, "Units");

        struct Placement {
            const LoadCase& row;
            const KingdomsGame& before;
            int calls{};
        } placement{sample, before};

        sim::map::ViewShiftHooks hooks{};
        hooks.context = &placement;
        hooks.place_view =
            [](void* context, KingdomsGame& match, int32_t x, int32_t z, int32_t glide) {
                auto& p = *static_cast<Placement*>(context);
                ++p.calls;
                OA_CHECK(std::memcmp(&p.before, &match, sizeof(match)) == 0);
                const auto& call = load_calls[p.row.first_call + 3];
                OA_CHECK(call.called == load_calls_place);
                OA_CHECK(x == static_cast<int32_t>(call.arguments[0].offset));
                OA_CHECK(z == static_cast<int32_t>(call.arguments[1].offset));
                OA_CHECK(glide == call.arguments[2].offset);
            };
        view::render_load_camera_presets(game, saved, hooks);
        OA_CHECK(placement.calls == 1);
        OA_CHECK(saved.accounts->open == 0);
        check_changes(game, before, sample, load_changes, load_game);
        bank::bank_destroy(&saved);
    }
}

/// Inspect the fields in insertion order, including the unsigned used bytes.
void check_save() {
    for (const auto& sample : save_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        bank::Bank saved{};
        OA_CHECK(bank::bank_reset(&saved));
        view::render_save_camera_presets(game, saved);
        OA_CHECK(saved.accounts->open == 0);
        if (saved.accounts->open == 0) {
            const auto& account = saved.accounts->items[0];
            OA_CHECK(std::string_view(account.name) == save_keys[sample.first_call]);
            OA_CHECK(account.field_count == static_cast<int32_t>(sample.call_count) - 1);
            for (int32_t j = 0;
                 j < account.field_count && j + 1 < static_cast<int32_t>(sample.call_count);
                 ++j) {
                const auto i = sample.first_call + 1 + static_cast<uint32_t>(j);
                const auto& field = account.fields[j];
                OA_CHECK(save_calls[i].called == save_calls_write);
                OA_CHECK(std::string_view(field.name) == save_keys[i]);
                OA_CHECK(field.type == bank::BankFieldType::integer);
                OA_CHECK(field.integer == static_cast<int32_t>(save_calls[i].arguments[2].offset));
            }
        }
        bank::bank_destroy(&saved);
    }
}

/// Consume one expected operation, failing even when an extra call follows the last one.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    const Call& take(int operation) {
        if (remaining.empty()) {
            OA_CHECK(false);
            static const Call empty{};
            return empty;
        }
        const auto& call = remaining.front();
        OA_CHECK(call.called == operation);
        remaining = remaining.subspan(1);
        return call;
    }
};

struct ShotRun {
    Calls<LargeScreenshotCall> calls;
    Command command{};
};

/// Check both command arguments, the bounded crop and the clock read after writing.
void check_screenshots() {
    for (const auto& sample : large_screenshot_cases) {
        KingdomsGame game{};
        game.view_x = sample.game_x;
        game.view_y = sample.game_z;
        game.screen_div_x = sample.game_width;
        game.screen_div_y = sample.game_height;
        std::memcpy(game.base_dir, "C:\\Test", 8);
        const auto before = game;
        ShotRun run{
            {std::span(large_screenshot_calls).subspan(sample.first_call, sample.call_count)}
        };
        run.command.count = sample.command_count;
        std::memcpy(run.command.text, sample.text_first, sizeof(sample.text_first));
        view::ScreenshotHooks hooks{};
        hooks.context = &run;
        hooks.integer = [](void* context, const Command& command, int32_t index, int32_t fallback) {
            auto& r = *static_cast<ShotRun*>(context);
            const auto& call = r.calls.take(large_screenshot_calls_integer);
            OA_CHECK(&command == &r.command);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(fallback == call.arguments[2].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.word =
            [](void* context, const Command& command, int32_t index, const char* fallback) {
                auto& r = *static_cast<ShotRun*>(context);
                const auto& call = r.calls.take(large_screenshot_calls_text_arg);
                OA_CHECK(&command == &r.command);
                OA_CHECK(index == call.arguments[1].offset);
                OA_CHECK(std::string_view(fallback).empty());
                return command.count > index ? command.text : fallback;
            };
        hooks.create_directories = [](void* context, const char* path) {
            static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_mkdir);
            OA_CHECK(std::string_view(path) == "C:\\Test\\screenshots");
        };
        hooks.write_tiled_bmp = [](void* context,
                                   const char* path,
                                   const char* prefix,
                                   int32_t x,
                                   int32_t z,
                                   int32_t width,
                                   int32_t height) {
            const auto& call =
                static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_write);
            OA_CHECK(std::string_view(path) == "C:\\Test\\screenshots");
            OA_CHECK(std::string_view(prefix) == "BIGSHOT");
            OA_CHECK(x == call.arguments[2].offset);
            OA_CHECK(z == call.arguments[3].offset);
            OA_CHECK(width == call.arguments[4].offset);
            OA_CHECK(height == call.arguments[5].offset);
        };
        media::video::DisplayTables display{};
        display.time_scale = 1234;
        media::video::ClockHooks clock{};
        clock.context = &run;
        clock.seconds = [](void* context) {
            static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_stamp);
            return 2.0;
        };
        view::render_write_screenshot(
            game, run.command, sample.game_columns, sample.game_rows, display, clock, hooks
        );
        OA_CHECK(run.calls.remaining.empty());
        check_changes(game, before, sample, large_screenshot_changes, large_screenshot_game);
    }
}

struct OutlineRun {
    Calls<OutlineCall> calls;
    const OutlineCase& sample;
    const Point& middle;
    Point expected{};
    std::span<const Vertex> vertices;
    KingdomsDrawHolder holder{};
    KingdomsUnit owner{};
};

/// Compare the midpoint before the visibility check, then every corner and emitted line pair.
void check_outlines() {
    std::span<const Vertex> vertices = submitted;
    for (const auto& sample : outline_cases) {
        view::OrderFrame frame{};
        frame.x = sample.frame_x;
        frame.z = sample.frame_z;
        sim::orders::KingdomsOrder order{};
        order.bound = outline_owner;
        order.span_a = sample.order_points[0];
        order.span_b = sample.order_points[1];
        order.span_c = sample.order_points[2];
        order.span_d = sample.order_points[3];
        order.span_e = sample.order_points[4];
        order.span_f = sample.order_points[5];
        Point middle{0x66666666, 0x66666666, 0x66666666};
        OutlineRun run{
            {std::span(outline_calls).subspan(sample.first_call, sample.call_count)},
            sample,
            middle,
            middle,
            vertices
        };
        const auto before = middle;
        for (const auto& change :
             std::span(outline_changes).subspan(sample.first_change, sample.change_count))
            std::as_writable_bytes(std::span(&run.expected, 1))[change.offset] =
                std::byte{change.value};
        run.owner.flags = sample.owner_flags;
        run.holder.backend = outline_backend;
        view::OutlineHooks hooks{};
        hooks.context = &run;
        hooks.draw.context = &run;
        hooks.visible = [](void* context, const Point& point) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_visible);
            OA_CHECK(std::memcmp(&r.middle, &r.expected, sizeof(Point)) == 0);
            OA_CHECK(call.arguments[0].buffer == outline_order);
            const auto i = call.arguments[0].offset == 54 ? 0 : 3;
            OA_CHECK(point.x == r.sample.order_points[i]);
            OA_CHECK(point.y == r.sample.order_points[i + 1]);
            OA_CHECK(point.z == r.sample.order_points[i + 2]);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.unit = [](void* context, oa_ref32 ref) -> const KingdomsUnit& {
            auto& r = *static_cast<OutlineRun*>(context);
            OA_CHECK(ref == static_cast<uint32_t>(r.sample.order_bound.buffer));
            return r.owner;
        };
        hooks.draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_holder);
            OA_CHECK(call.result.buffer == outline_holder);
            return r.holder;
        };
        hooks.draw.acquire = [](void* context, KingdomsDrawHolder& holder) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_acquire);
            OA_CHECK(&holder == &r.holder);
            OA_CHECK(holder.backend == static_cast<uint32_t>(call.result.buffer));
            if (!holder.use_count++)
                holder.flag = 1;
            return holder.backend;
        };
        hooks.state = [](void* context, oa_ref32 backend, uint32_t mode, uint32_t value) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_state);
            OA_CHECK(backend == static_cast<uint32_t>(call.arguments[0].buffer));
            OA_CHECK(mode == call.arguments[1].offset);
            OA_CHECK(value == call.arguments[2].offset);
            OA_CHECK(r.holder.use_count == 1);
        };
        hooks.outcode = [](void* context, int32_t x, int32_t y) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_code);
            OA_CHECK(x == static_cast<int32_t>(call.arguments[0].offset));
            OA_CHECK(y == static_cast<int32_t>(call.arguments[1].offset));
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.submit =
            [](void* context, oa_ref32 backend, uint32_t mode, std::span<const Vertex> points) {
                auto& r = *static_cast<OutlineRun*>(context);
                const auto& call = r.calls.take(outline_calls_draw);
                OA_CHECK(r.holder.flag == 1);
                OA_CHECK(backend == static_cast<uint32_t>(call.arguments[0].buffer));
                OA_CHECK(mode == call.arguments[1].offset);
                const auto count = static_cast<size_t>(call.arguments[3].offset);
                OA_CHECK(points.size() == count);
                OA_CHECK(r.vertices.size() >= count);
                if (count <= r.vertices.size()) {
                    if (points.size() == count)
                        OA_CHECK(
                            std::memcmp(points.data(), r.vertices.data(), points.size_bytes()) == 0
                        );
                    r.vertices = r.vertices.subspan(count);
                }
            };
        hooks.draw.leave = [](void* context, KingdomsDrawHolder& holder) {
            auto& r = *static_cast<OutlineRun*>(context);
            r.calls.take(outline_calls_leave);
            OA_CHECK(&holder == &r.holder);
            if (!--holder.use_count)
                holder.flag = 0;
        };
        view::render_draw_clipped_beam(
            frame, order, middle, sample.game_width, sample.game_height, hooks
        );
        check_changes(middle, before, sample, outline_changes, outline_middle);
        OA_CHECK(run.calls.remaining.empty());
        OA_CHECK(run.holder.use_count == 0 && run.holder.flag == 0);
        vertices = run.vertices;
    }
    OA_CHECK(vertices.empty());
}

// clang-format off
// Reference cases, generated: set whsmxwvxyw, 20 cases. Do not edit by hand.
enum PointInViewBuffer : int8_t { point_in_view_game, point_in_view_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointInViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PointInViewCase {
    const char* name{};
    PointInViewRef at{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t point_position[3]{};
    PointInViewRef match{};
    uint32_t result{};
};
inline constexpr PointInViewCase point_in_view_cases[] = {
    {"edge 0", {point_in_view_point, 0}, 20, 30, 40, 50, {1310720, 0, 1966080}, {point_in_view_game, 0}, 1u},
    {"edge 1", {point_in_view_point, 0}, 20, 30, 40, 50, {3932160, 0, 5242880}, {point_in_view_game, 0}, 1u},
    {"edge 2", {point_in_view_point, 0}, 20, 30, 40, 50, {3964928, 0, 5275648}, {point_in_view_game, 0}, 1u},
    {"edge 3", {point_in_view_point, 0}, 20, 30, 40, 50, {1310065, 0, 2097152}, {point_in_view_game, 0}, 0u},
    {"edge 4", {point_in_view_point, 0}, 20, 30, 40, 50, {3997696, 0, 2359296}, {point_in_view_game, 0}, 0u},
    {"edge 5", {point_in_view_point, 0}, 20, 30, 40, 50, {1376256, 0, 1965425}, {point_in_view_game, 0}, 0u},
    {"edge 6", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, 0, 5308416}, {point_in_view_game, 0}, 0u},
    {"edge 7", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, 65536, 1966080}, {point_in_view_game, 0}, 0u},
    {"edge 8", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, 65536, 1998848}, {point_in_view_game, 0}, 1u},
    {"edge 9", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, -65536, 1933312}, {point_in_view_game, 0}, 1u},
    {"edge 10", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, 229376, 5357568}, {point_in_view_game, 0}, 1u},
    {"edge 11", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, -147456, 5234688}, {point_in_view_game, 0}, 0u},
    {"edge 12", {point_in_view_point, 0}, 20, 30, 40, 50, {1441792, -147456, 5226496}, {point_in_view_game, 0}, 1u},
    {"wrap 0", {point_in_view_point, 0}, -8, -9, 4, 10, {-458752, -327680, -458752}, {point_in_view_game, 0}, 1u},
    {"wrap 1", {point_in_view_point, 0}, 0, 0, 0, 0, {0, 0, 0}, {point_in_view_game, 0}, 1u},
    {"wrap 2", {point_in_view_point, 0}, 0, 0, -1, 1, {0, 0, 0}, {point_in_view_game, 0}, 0u},
    {"wrap 3", {point_in_view_point, 0}, 1, 1, 2147483647, 4, {327680, 0, 131072}, {point_in_view_game, 0}, 0u},
    {"wrap 4", {point_in_view_point, 0}, 1, 1, 5, 2147483647, {327680, 0, 131072}, {point_in_view_game, 0}, 0u},
    {"wrap 5", {point_in_view_point, 0}, 0, -16386, 2, 2, {0, (-2147483647 - 1), 2147418112}, {point_in_view_game, 0}, 1u},
    {"wrap 6", {point_in_view_point, 0}, -1, 16384, 2, 3, {0, 2147418112, (-2147483647 - 1)}, {point_in_view_game, 0}, 1u},
};
// End of reference cases whsmxwvxyw.
// clang-format on

void check_point_in_view() {
    KingdomsGame game{};
    for (const auto& row : point_in_view_cases) {
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        game.map_x = std::bit_cast<float>(row.game_width);
        game.map_y = std::bit_cast<float>(row.game_height);
        const auto& p = row.point_position;
        const bool visible = view::console_test_point_in_view(game, {p[0], p[1], p[2]});
        OA_CHECK(static_cast<uint32_t>(visible) == row.result);
    }
}
} // namespace

int main() {
    constexpr std::string_view expected[] = {
        "render_cycle_focus_unit",
        "render_begin_mouse_look",
        "render_drag_mouse_look",
        "render_edge_scroll_view",
        "render_store_camera_preset",
        "render_restore_saved_view",
        "render_screen_outcode",
        "render_draw_cursor_path",
        "render_draw_weapon_overlay",
        "render_draw_range_ring",
        "render_draw_target_ring",
    };
    OA_CHECK(std::ranges::equal(view::camera_not_implemented(), expected));
    OA_CHECK(OA_KINGDOMS_VIEW_LIMIT == 320);
    check_point_in_view();
    check_reset();
    check_load();
    check_save();
    check_screenshots();
    check_outlines();
    return oa::test::check_exit_status();
}

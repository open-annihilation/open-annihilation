// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check camera reset, saved views, screenshot requests and clipped order rectangles.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <vector>
#include <memory>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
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

// clang-format off
// Reference cases, generated: set mqjnzgqjyk, 9 cases. Do not edit by hand.
enum StartShakeBuffer : int8_t { start_shake_game, start_shake_settings, start_shake_console };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartShakeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StartShakeCase {
    const char* name{};
    int32_t magnitude{};
    int32_t duration{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    uint8_t game_enabled{};
    StartShakeRef settings_console{};
    uint8_t console_off{};
    StartShakeRef match{};
    StartShakeRef options{};
    /// Index into start_shake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StartShakeCase start_shake_cases[] = {
    {"fresh", 3, 30, 49, 7, 31, 0u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 0, 4},
    {"overlap", 5, 30, 31, 7, 4, 1u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 4, 3},
    {"off", 4, 30, 10, 7, 9, 1u, {start_shake_console, 0}, 1u, {start_shake_game, 0}, {start_shake_settings, 0}, 7, 0},
    {"disabled", 2, 10, 6, 7, 7, 0u, {start_shake_console, 0}, 2u, {start_shake_game, 0}, {start_shake_settings, 0}, 7, 0},
    {"zero", 4, 0, 13, 7, 0, 0u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 7, 3},
    {"negative", 5, -1, 9, 7, 11, 0u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 10, 9},
    {"one", 2, 1, 19, 7, 11, 0u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 19, 4},
    {"negative mean", -2, -8, 1, 7, 12, 1u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 23, 9},
    {"wrap", 5, 3, 2147483647, 7, 2147483647, 1u, {start_shake_console, 0}, 0u, {start_shake_game, 0}, {start_shake_settings, 0}, 32, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartShakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StartShakeChange start_shake_changes[] = {
    {start_shake_game, 85728, 0x1e},
    {start_shake_game, 85732, 0x1e},
    {start_shake_game, 85736, 0x03},
    {start_shake_game, 85754, 0x01},
    {start_shake_game, 85728, 0x1e},
    {start_shake_game, 85732, 0x1e},
    {start_shake_game, 85736, 0x09},
    {start_shake_game, 85728, 0x00},
    {start_shake_game, 85732, 0x00},
    {start_shake_game, 85736, 0x04},
    {start_shake_game, 85728, 0xff},
    {start_shake_game, 85729, 0xff},
    {start_shake_game, 85730, 0xff},
    {start_shake_game, 85731, 0xff},
    {start_shake_game, 85732, 0xff},
    {start_shake_game, 85733, 0xff},
    {start_shake_game, 85734, 0xff},
    {start_shake_game, 85735, 0xff},
    {start_shake_game, 85736, 0x05},
    {start_shake_game, 85728, 0x01},
    {start_shake_game, 85732, 0x01},
    {start_shake_game, 85736, 0x02},
    {start_shake_game, 85754, 0x01},
    {start_shake_game, 85728, 0xfd},
    {start_shake_game, 85729, 0xff},
    {start_shake_game, 85730, 0xff},
    {start_shake_game, 85731, 0xff},
    {start_shake_game, 85732, 0xfd},
    {start_shake_game, 85733, 0xff},
    {start_shake_game, 85734, 0xff},
    {start_shake_game, 85735, 0xff},
    {start_shake_game, 85736, 0x0a},
    {start_shake_game, 85728, 0x01},
    {start_shake_game, 85729, 0x00},
    {start_shake_game, 85730, 0x00},
    {start_shake_game, 85731, 0xc0},
    {start_shake_game, 85732, 0x01},
    {start_shake_game, 85735, 0xc0},
    {start_shake_game, 85736, 0x04},
    {start_shake_game, 85737, 0x00},
    {start_shake_game, 85738, 0x00},
    {start_shake_game, 85739, 0x80},
};
// End of reference cases mqjnzgqjyk.
// clang-format on

/// Replay fresh, overlapping and suppressed shakes against the entire camera record.
void check_start_shake() {
    for (const auto& sample : start_shake_cases) {
        KingdomsGame game{};
        game.shake_duration = sample.game_duration;
        game.shake_remaining = sample.game_remaining;
        game.shake_amplitude = sample.game_amplitude;
        game.shake_enabled = sample.game_enabled;
        const auto before = game;
        view::console_blend_saved_point(
            game, sample.console_off, sample.magnitude, sample.duration
        );
        check_changes(game, before, sample, start_shake_changes, start_shake_game);
    }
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
        slots.camera_slot_x[i] = sample.game_px[i];
        slots.camera_slot_y[i] = sample.game_pz[i];
        slots.camera_slot_valid[i] = sample.game_used[i];
    }
    std::memcpy(game.block_after_focus_object, &slots, sizeof(slots));
}

// clang-format off
// Reference cases, generated: set mkznjmrmnw, 7 cases. Do not edit by hand.
enum KeepViewBuffer : int8_t { keep_view_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeepViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeepViewCase {
    int32_t slot{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    KeepViewRef world{};
    /// Index into keep_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr KeepViewCase keep_view_cases[] = {
    {0, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 523, 983, {keep_view_game, 0}, 0, 4},
    {1, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 524, 982, {keep_view_game, 0}, 4, 5},
    {2, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 525, 981, {keep_view_game, 0}, 9, 6},
    {3, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 526, 980, {keep_view_game, 0}, 15, 5},
    {0, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, {keep_view_game, 0}, 20, 7},
    {2, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, {keep_view_game, 0}, 27, 9},
    {3, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, {keep_view_game, 0}, 36, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeepViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KeepViewChange keep_view_changes[] = {
    {keep_view_game, 85676, 0x0b},
    {keep_view_game, 85677, 0x02},
    {keep_view_game, 85692, 0xd7},
    {keep_view_game, 85693, 0x03},
    {keep_view_game, 85680, 0x0c},
    {keep_view_game, 85681, 0x02},
    {keep_view_game, 85696, 0xd6},
    {keep_view_game, 85697, 0x03},
    {keep_view_game, 85709, 0x01},
    {keep_view_game, 85684, 0x0d},
    {keep_view_game, 85685, 0x02},
    {keep_view_game, 85686, 0x00},
    {keep_view_game, 85687, 0x00},
    {keep_view_game, 85700, 0xd5},
    {keep_view_game, 85710, 0x01},
    {keep_view_game, 85688, 0x0e},
    {keep_view_game, 85689, 0x02},
    {keep_view_game, 85704, 0xd4},
    {keep_view_game, 85705, 0x03},
    {keep_view_game, 85711, 0x01},
    {keep_view_game, 85676, 0x00},
    {keep_view_game, 85679, 0x80},
    {keep_view_game, 85692, 0xff},
    {keep_view_game, 85693, 0xff},
    {keep_view_game, 85694, 0xff},
    {keep_view_game, 85695, 0x7f},
    {keep_view_game, 85708, 0x01},
    {keep_view_game, 85684, 0x00},
    {keep_view_game, 85685, 0x00},
    {keep_view_game, 85686, 0x00},
    {keep_view_game, 85687, 0x80},
    {keep_view_game, 85700, 0xff},
    {keep_view_game, 85701, 0xff},
    {keep_view_game, 85702, 0xff},
    {keep_view_game, 85703, 0x7f},
    {keep_view_game, 85710, 0x01},
    {keep_view_game, 85688, 0x00},
    {keep_view_game, 85689, 0x00},
    {keep_view_game, 85691, 0x80},
    {keep_view_game, 85704, 0xff},
    {keep_view_game, 85705, 0xff},
    {keep_view_game, 85706, 0xff},
    {keep_view_game, 85707, 0x7f},
    {keep_view_game, 85711, 0x01},
};
// End of reference cases mkznjmrmnw.

// Reference cases, generated: set rjqxzyxzwk, 7 cases. Do not edit by hand.
enum GoViewBuffer : int8_t { go_view_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GoViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GoViewCase {
    int32_t slot{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    uint32_t game_unit{};
    uint32_t game_object{};
    int16_t game_hold{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_area_x{};
    int32_t game_area_y{};
    GoViewRef world{};
    /// Index into go_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into go_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GoViewCase go_view_cases[] = {
    {0, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 523, 983, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 0, 13, 0, 2},
    {1, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 524, 982, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 13, 0, 2, 0},
    {2, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 525, 981, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 13, 12, 2, 2},
    {3, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 526, 980, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 25, 13, 4, 2},
    {0, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 38, 0, 6, 0},
    {2, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 38, 0, 6, 0},
    {3, {101, 202, -9, 4000}, {97, 245, 778, 100}, {0u, 0u, 0u, 0u}, (-2147483647 - 1), 2147483647, 99332u, 4456u, -2, 512, 432, 2304, 1792, {go_view_game, 0}, 38, 0, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GoViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GoViewChange go_view_changes[] = {
    {go_view_game, 85668, 0x00},
    {go_view_game, 85669, 0x00},
    {go_view_game, 85670, 0x00},
    {go_view_game, 85672, 0x00},
    {go_view_game, 85673, 0x00},
    {go_view_game, 85712, 0x65},
    {go_view_game, 85713, 0x00},
    {go_view_game, 85716, 0x61},
    {go_view_game, 85717, 0x00},
    {go_view_game, 85720, 0x65},
    {go_view_game, 85724, 0x61},
    {go_view_game, 85752, 0x00},
    {go_view_game, 85753, 0x00},
    {go_view_game, 85668, 0x00},
    {go_view_game, 85669, 0x00},
    {go_view_game, 85670, 0x00},
    {go_view_game, 85672, 0x00},
    {go_view_game, 85673, 0x00},
    {go_view_game, 85712, 0x00},
    {go_view_game, 85713, 0x00},
    {go_view_game, 85716, 0x0a},
    {go_view_game, 85724, 0x0a},
    {go_view_game, 85725, 0x03},
    {go_view_game, 85752, 0x00},
    {go_view_game, 85753, 0x00},
    {go_view_game, 85668, 0x00},
    {go_view_game, 85669, 0x00},
    {go_view_game, 85670, 0x00},
    {go_view_game, 85672, 0x00},
    {go_view_game, 85673, 0x00},
    {go_view_game, 85712, 0x00},
    {go_view_game, 85713, 0x07},
    {go_view_game, 85716, 0x64},
    {go_view_game, 85717, 0x00},
    {go_view_game, 85721, 0x07},
    {go_view_game, 85724, 0x64},
    {go_view_game, 85752, 0x00},
    {go_view_game, 85753, 0x00},
};
enum GoViewCalled : uint8_t { go_view_calls_radar, go_view_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GoViewCall {
    GoViewCalled called{};
    uint8_t argument_count{};
    GoViewRef arguments[1]{};
    GoViewRef result{};
};
inline constexpr GoViewCall go_view_calls[] = {
    {go_view_calls_radar, 0, {}, {-1, 0}},
    {go_view_calls_refresh, 0, {}, {-1, 0}},
    {go_view_calls_radar, 0, {}, {-1, 0}},
    {go_view_calls_refresh, 0, {}, {-1, 0}},
    {go_view_calls_radar, 0, {}, {-1, 0}},
    {go_view_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases rjqxzyxzwk.

// clang-format on

/// Include the previous focus and the dimensions that bound a recalled view.
template <class Case>
void set_recall(KingdomsGame& game, const Case& sample) {
    set_camera(game, sample);
    game.focus_unit = sample.game_unit;
    game.focus_object = sample.game_object;
    game.view_hold = sample.game_hold;
    game.map_x = std::bit_cast<float>(sample.game_width);
    game.map_y = std::bit_cast<float>(sample.game_height);
    game.screen_div_x = sample.game_area_x;
    game.screen_div_y = sample.game_area_y;
}

void check_bookmarks() {
    for (const auto& sample : keep_view_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        const auto before = game;
        view::render_store_camera_preset(game, sample.slot);
        check_changes(game, before, sample, keep_view_changes, keep_view_game);
    }
    for (const auto& sample : go_view_cases) {
        KingdomsGame game{};
        set_recall(game, sample);
        const auto before = game;
        std::ptrdiff_t refreshed{};
        const view::ViewRadarHooks hooks{
            &refreshed, [](void* owner, const KingdomsGame& active) {
                ++*static_cast<std::ptrdiff_t*>(owner);
                OA_CHECK(!active.focus_unit && !active.focus_object && !active.view_hold);
            }
        };
        view::render_restore_saved_view(game, sample.slot, hooks);
        const auto calls = std::span(go_view_calls).subspan(sample.first_call, sample.call_count);
        OA_CHECK(
            refreshed == std::ranges::count(calls, go_view_calls_refresh, &GoViewCall::called)
        );
        check_changes(game, before, sample, go_view_changes, go_view_game);
    }
}

// clang-format off
// Reference cases, generated: set trjhnrryrn, 9 cases. Do not edit by hand.
enum BindKeepViewBuffer : int8_t { bind_keep_view_game, bind_keep_view_command };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindKeepViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BindKeepViewCase {
    BindKeepViewRef console{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    BindKeepViewRef world{};
    /// Index into bind_keep_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_keep_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BindKeepViewCase bind_keep_view_cases[] = {
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 521, 985, {bind_keep_view_game, 0}, 0, 0, 0, 1},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 522, 984, {bind_keep_view_game, 0}, 0, 0, 1, 1},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 523, 983, {bind_keep_view_game, 0}, 0, 4, 2, 2},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 524, 982, {bind_keep_view_game, 0}, 4, 5, 4, 2},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 525, 981, {bind_keep_view_game, 0}, 9, 6, 6, 2},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 526, 980, {bind_keep_view_game, 0}, 15, 5, 8, 2},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 527, 979, {bind_keep_view_game, 0}, 20, 0, 10, 1},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 528, 978, {bind_keep_view_game, 0}, 20, 0, 11, 1},
    {{bind_keep_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 529, 977, {bind_keep_view_game, 0}, 20, 0, 12, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindKeepViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BindKeepViewChange bind_keep_view_changes[] = {
    {bind_keep_view_game, 85676, 0x0b},
    {bind_keep_view_game, 85677, 0x02},
    {bind_keep_view_game, 85692, 0xd7},
    {bind_keep_view_game, 85693, 0x03},
    {bind_keep_view_game, 85680, 0x0c},
    {bind_keep_view_game, 85681, 0x02},
    {bind_keep_view_game, 85696, 0xd6},
    {bind_keep_view_game, 85697, 0x03},
    {bind_keep_view_game, 85709, 0x01},
    {bind_keep_view_game, 85684, 0x0d},
    {bind_keep_view_game, 85685, 0x02},
    {bind_keep_view_game, 85686, 0x00},
    {bind_keep_view_game, 85687, 0x00},
    {bind_keep_view_game, 85700, 0xd5},
    {bind_keep_view_game, 85710, 0x01},
    {bind_keep_view_game, 85688, 0x0e},
    {bind_keep_view_game, 85689, 0x02},
    {bind_keep_view_game, 85704, 0xd4},
    {bind_keep_view_game, 85705, 0x03},
    {bind_keep_view_game, 85711, 0x01},
};
enum BindKeepViewCalled : uint8_t { bind_keep_view_calls_token_int, bind_keep_view_calls_play };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindKeepViewCall {
    BindKeepViewCalled called{};
    uint8_t argument_count{};
    BindKeepViewRef arguments[4]{};
    BindKeepViewRef result{};
};
inline constexpr BindKeepViewCall bind_keep_view_calls[] = {
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967295}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {bind_keep_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 2}},
    {bind_keep_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 3}},
    {bind_keep_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 4}},
    {bind_keep_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 5}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 6}},
    {bind_keep_view_calls_token_int, 3, {{bind_keep_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 7}},
};
// End of reference cases trjhnrryrn.

// Reference cases, generated: set gwvsnysyyq, 9 cases. Do not edit by hand.
enum BindGoViewBuffer : int8_t { bind_go_view_game, bind_go_view_command };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindGoViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BindGoViewCase {
    BindGoViewRef console{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    uint32_t game_unit{};
    uint32_t game_object{};
    int16_t game_hold{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_area_x{};
    int32_t game_area_y{};
    BindGoViewRef world{};
    /// Index into bind_go_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_go_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BindGoViewCase bind_go_view_cases[] = {
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 521, 985, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 0, 0, 0, 1},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 522, 984, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 0, 0, 1, 1},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 523, 983, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 0, 13, 2, 4},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 524, 982, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 13, 0, 6, 2},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 525, 981, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 13, 12, 8, 4},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 526, 980, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 25, 13, 12, 4},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 527, 979, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 38, 0, 16, 1},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 528, 978, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 38, 0, 17, 1},
    {{bind_go_view_command, 0}, {101, 202, -9, 4000}, {97, 245, 778, 100}, {1u, 0u, 255u, 2u}, 529, 977, 99332u, 4456u, -2, 512, 432, 2304, 1792, {bind_go_view_game, 0}, 38, 0, 18, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindGoViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BindGoViewChange bind_go_view_changes[] = {
    {bind_go_view_game, 85668, 0x00},
    {bind_go_view_game, 85669, 0x00},
    {bind_go_view_game, 85670, 0x00},
    {bind_go_view_game, 85672, 0x00},
    {bind_go_view_game, 85673, 0x00},
    {bind_go_view_game, 85712, 0x65},
    {bind_go_view_game, 85713, 0x00},
    {bind_go_view_game, 85716, 0x61},
    {bind_go_view_game, 85717, 0x00},
    {bind_go_view_game, 85720, 0x65},
    {bind_go_view_game, 85724, 0x61},
    {bind_go_view_game, 85752, 0x00},
    {bind_go_view_game, 85753, 0x00},
    {bind_go_view_game, 85668, 0x00},
    {bind_go_view_game, 85669, 0x00},
    {bind_go_view_game, 85670, 0x00},
    {bind_go_view_game, 85672, 0x00},
    {bind_go_view_game, 85673, 0x00},
    {bind_go_view_game, 85712, 0x00},
    {bind_go_view_game, 85713, 0x00},
    {bind_go_view_game, 85716, 0x0a},
    {bind_go_view_game, 85724, 0x0a},
    {bind_go_view_game, 85725, 0x03},
    {bind_go_view_game, 85752, 0x00},
    {bind_go_view_game, 85753, 0x00},
    {bind_go_view_game, 85668, 0x00},
    {bind_go_view_game, 85669, 0x00},
    {bind_go_view_game, 85670, 0x00},
    {bind_go_view_game, 85672, 0x00},
    {bind_go_view_game, 85673, 0x00},
    {bind_go_view_game, 85712, 0x00},
    {bind_go_view_game, 85713, 0x07},
    {bind_go_view_game, 85716, 0x64},
    {bind_go_view_game, 85717, 0x00},
    {bind_go_view_game, 85721, 0x07},
    {bind_go_view_game, 85724, 0x64},
    {bind_go_view_game, 85752, 0x00},
    {bind_go_view_game, 85753, 0x00},
};
enum BindGoViewCalled : uint8_t { bind_go_view_calls_token_int, bind_go_view_calls_play, bind_go_view_calls_radar, bind_go_view_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindGoViewCall {
    BindGoViewCalled called{};
    uint8_t argument_count{};
    BindGoViewRef arguments[4]{};
    BindGoViewRef result{};
};
inline constexpr BindGoViewCall bind_go_view_calls[] = {
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967295}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {bind_go_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_go_view_calls_radar, 0, {}, {-1, 0}},
    {bind_go_view_calls_refresh, 0, {}, {-1, 0}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 2}},
    {bind_go_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 3}},
    {bind_go_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_go_view_calls_radar, 0, {}, {-1, 0}},
    {bind_go_view_calls_refresh, 0, {}, {-1, 0}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 4}},
    {bind_go_view_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {bind_go_view_calls_radar, 0, {}, {-1, 0}},
    {bind_go_view_calls_refresh, 0, {}, {-1, 0}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 5}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 6}},
    {bind_go_view_calls_token_int, 3, {{bind_go_view_command, 0}, {-1, 1}, {-1, 0}}, {-1, 7}},
};
// End of reference cases gwvsnysyyq.

// clang-format on

/// Replay the token read, cue and radar services in order for each command.
template <class Case, class Call, size_t N>
void check_bookmark_command(const Case& sample, const Call (&calls)[N]) {
    KingdomsGame game{};
    constexpr bool recall = requires { sample.game_hold; };
    if constexpr (recall)
        set_recall(game, sample);
    else
        set_camera(game, sample);
    const auto before = game;

    struct Run {
        std::span<const Call> pending;

        const Call& next() {
            if (pending.empty())
                throw std::logic_error("Unexpected camera service call");
            const auto& current = pending.front();
            pending = pending.subspan(1);
            return current;
        }
    } run{std::span(calls).subspan(sample.first_call, sample.call_count)};

    Command tokens{};
    sim::ai::knowledge::SquadCommandHooks hooks{};
    hooks.context = &run;
    hooks.token_int = [](void* owner, void* line, int32_t index, int32_t fallback) {
        auto& state = *static_cast<Run*>(owner);
        const auto& read = state.next();
        OA_CHECK(line != nullptr);
        if constexpr (recall)
            OA_CHECK(read.called == bind_go_view_calls_token_int);
        else
            OA_CHECK(read.called == bind_keep_view_calls_token_int);
        OA_CHECK(index == read.arguments[1].offset);
        OA_CHECK(fallback == read.arguments[2].offset);
        return static_cast<int32_t>(read.result.offset);
    };
    hooks.play_named_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto& sound = static_cast<Run*>(owner)->next();
            if constexpr (recall)
                OA_CHECK(sound.called == bind_go_view_calls_play);
            else
                OA_CHECK(sound.called == bind_keep_view_calls_play);
            OA_CHECK(std::string_view(name) == "SelectSquad");
            OA_CHECK(priority == sound.arguments[1].offset);
            OA_CHECK(repeat == sound.arguments[2].offset);
            OA_CHECK(volume == sound.arguments[3].offset);
        };
    if constexpr (recall) {
        const view::ViewRadarHooks radar{
            &run, [](void* owner, const KingdomsGame&) {
                auto& state = *static_cast<Run*>(owner);
                OA_CHECK(state.next().called == bind_go_view_calls_radar);
                OA_CHECK(state.next().called == bind_go_view_calls_refresh);
            }
        };
        view::sim_command_add_group(&tokens, game, hooks, radar);
        check_changes(game, before, sample, bind_go_view_changes, bind_go_view_game);
    } else {
        view::sim_command_select_group(&tokens, game, hooks);
        check_changes(game, before, sample, bind_keep_view_changes, bind_keep_view_game);
    }
    OA_CHECK(run.pending.empty());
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
            // The four corner codes are now computed inside the drawing operation.
            for (int i = 0; i < 4; ++i) {
                const auto& corner = r.calls.take(outline_calls_code);
                const auto code = oa::present::drawing::clip_outcode(
                    0,
                    0,
                    int64_t{r.sample.game_width} + 1,
                    int64_t{r.sample.game_height} + 1,
                    static_cast<int32_t>(corner.arguments[0].offset),
                    static_cast<int32_t>(corner.arguments[1].offset)
                );
                OA_CHECK(code == corner.result.offset);
            }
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

// clang-format off
// Reference cases, generated: set nkmqyyztsw, 35 cases. Do not edit by hand.
enum ViewScrollBuffer : int8_t { view_scroll_game, view_scroll_settings, view_scroll_options, view_scroll_dimensions, view_scroll_display, view_scroll_host, view_scroll_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewScrollRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewScrollCase {
    const char* name{};
    uint32_t game_window{};
    uint32_t game_unit{};
    uint32_t game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int16_t game_hold{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    int32_t game_elapsed{};
    ViewScrollRef settings_options{};
    ViewScrollRef settings_dimensions{};
    int32_t options_speed{};
    int32_t dimensions_width{};
    int32_t dimensions_height{};
    int32_t display_x{};
    int32_t display_y{};
    int32_t host_x{};
    int32_t host_y{};
    ViewScrollRef match{};
    ViewScrollRef inputs{};
    ViewScrollRef position_service{};
    ViewScrollRef focus_service{};
    /// Index into view_scroll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into view_scroll_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ViewScrollCase view_scroll_cases[] = {
    {"still", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 0, 0, 0, 7},
    {"right catch", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 739, 30, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 0, 8, 7, 10},
    {"top left", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 8, 7, 17, 7},
    {"stationary clock", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 0, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 15, 0, 24, 0},
    {"disabled", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 0, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 15, 0, 24, 0},
    {"modal", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 15, 0, 24, 3},
    {"left", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 479, 50, 45, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 15, 7, 27, 8},
    {"right", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 639, 70, 639, 70, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 22, 8, 35, 9},
    {"top", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 43, 0, 43, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 30, 6, 44, 8},
    {"bottom", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 40, 479, 40, 479, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 36, 6, 52, 9},
    {"inner margin", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 1, 1, 1, 1, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 42, 0, 61, 7},
    {"last inner", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 638, 478, 638, 478, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 42, 0, 68, 7},
    {"right and bottom", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 639, 479, 639, 479, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 42, 9, 75, 9},
    {"right missed", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 740, 47, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 51, 0, 84, 7},
    {"bottom missed", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 26, 580, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 51, 0, 91, 7},
    {"bottom catch", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 48, 579, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 51, 6, 98, 10},
    {"both catch", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 640, 480, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 57, 9, 108, 10},
    {"focus elsewhere", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 640, 480, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 66, 0, 118, 8},
    {"left ignored", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 480, 1, 1, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 66, 0, 126, 7},
    {"up ignored", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 640, 0, 1, 1, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 66, 0, 133, 7},
    {"edge with negative other axis", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, -15, 0, -15, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 66, 6, 140, 8},
    {"right at overflow", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 639, 481, 1, 1, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 72, 8, 148, 9},
    {"bottom at overflow", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 648, 479, 1, 1, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 80, 6, 157, 9},
    {"key priority", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 639, 479, 639, 479, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 86, 7, 166, 7},
    {"key diagonals", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 93, 9, 173, 9},
    {"one key", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 102, 8, 182, 9},
    {"signed reversal", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, -21, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 110, 9, 191, 7},
    {"negative elapsed", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, -1, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 24, 42, 24, 42, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 119, 9, 198, 8},
    {"cap", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 3, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 43, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 128, 7, 206, 7},
    {"wrapped product", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 2147483647, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 135, 7, 213, 7},
    {"wrapped origin", 27u, 17u, 20u, 2147483647, 2147483647, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 639, 479, 639, 479, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 142, 15, 220, 9},
    {"clamped in place", 27u, 17u, 20u, 0, 0, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 157, 7, 229, 7},
    {"tiny display", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 1, 1, 0, 0, 0, 0, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 164, 7, 236, 7},
    {"nondefault display", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 800, 600, 799, 599, 799, 599, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 171, 9, 243, 9},
    {"focus over left", 27u, 17u, 20u, 500, 900, 432, 976, 19, 450, 313, 3000, 2000, 2, {view_scroll_options, 0}, {view_scroll_dimensions, 0}, 17, 640, 480, 0, 0, 640, 250, {view_scroll_game, 0}, {view_scroll_settings, 0}, {-1, 196864}, {-1, 196880}, 180, 8, 252, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewScrollChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewScrollChange view_scroll_changes[] = {
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xd2},
    {view_scroll_game, 85716, 0x62},
    {view_scroll_game, 85720, 0xd2},
    {view_scroll_game, 85724, 0x62},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xd2},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0xd2},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85716, 0x62},
    {view_scroll_game, 85720, 0xf4},
    {view_scroll_game, 85724, 0x62},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0xf4},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0xf4},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xd2},
    {view_scroll_game, 85720, 0xd2},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0xf4},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xd2},
    {view_scroll_game, 85716, 0x62},
    {view_scroll_game, 85720, 0xd2},
    {view_scroll_game, 85724, 0x62},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x1e},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0xae},
    {view_scroll_game, 85720, 0x1e},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0xae},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x05},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0x73},
    {view_scroll_game, 85720, 0x05},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x73},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x74},
    {view_scroll_game, 85716, 0x04},
    {view_scroll_game, 85720, 0x74},
    {view_scroll_game, 85724, 0x04},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xf6},
    {view_scroll_game, 85716, 0x86},
    {view_scroll_game, 85720, 0xf6},
    {view_scroll_game, 85724, 0x86},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x00},
    {view_scroll_game, 85713, 0x00},
    {view_scroll_game, 85714, 0x00},
    {view_scroll_game, 85715, 0x00},
    {view_scroll_game, 85716, 0x00},
    {view_scroll_game, 85717, 0x00},
    {view_scroll_game, 85718, 0x00},
    {view_scroll_game, 85719, 0x00},
    {view_scroll_game, 85720, 0x00},
    {view_scroll_game, 85721, 0x00},
    {view_scroll_game, 85724, 0x00},
    {view_scroll_game, 85725, 0x00},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85720, 0x00},
    {view_scroll_game, 85721, 0x00},
    {view_scroll_game, 85724, 0x00},
    {view_scroll_game, 85725, 0x00},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0xd2},
    {view_scroll_game, 85716, 0x62},
    {view_scroll_game, 85720, 0xd2},
    {view_scroll_game, 85724, 0x62},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85716, 0xa6},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0xa6},
    {view_scroll_game, 85752, 0x00},
    {view_scroll_game, 85668, 0x00},
    {view_scroll_game, 85672, 0x00},
    {view_scroll_game, 85712, 0x16},
    {view_scroll_game, 85713, 0x02},
    {view_scroll_game, 85720, 0x16},
    {view_scroll_game, 85721, 0x02},
    {view_scroll_game, 85724, 0x84},
    {view_scroll_game, 85752, 0x00},
};
enum ViewScrollCalled : uint8_t { view_scroll_calls_sample, view_scroll_calls_position, view_scroll_calls_focus, view_scroll_calls_allowed, view_scroll_calls_key, view_scroll_calls_radar, view_scroll_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ViewScrollCall {
    ViewScrollCalled called{};
    uint8_t argument_count{};
    ViewScrollRef arguments[1]{};
    ViewScrollRef result{};
};
inline constexpr ViewScrollCall view_scroll_calls[] = {
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_focus, 0, {}, {-1, 27}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 256}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_focus, 0, {}, {-1, 27}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_focus, 0, {}, {-1, 27}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_focus, 0, {}, {-1, 28}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 1}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 1}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 1}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
    {view_scroll_calls_sample, 0, {}, {view_scroll_display, 0}},
    {view_scroll_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {view_scroll_calls_focus, 0, {}, {-1, 27}},
    {view_scroll_calls_allowed, 0, {}, {-1, 1}},
    {view_scroll_calls_key, 1, {{-1, 403}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 405}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 404}}, {-1, 0}},
    {view_scroll_calls_key, 1, {{-1, 406}}, {-1, 0}},
    {view_scroll_calls_radar, 0, {}, {view_scroll_widget, 0}},
    {view_scroll_calls_refresh, 1, {{view_scroll_widget, 0}}, {-1, 0}},
};
// End of reference cases nkmqyyztsw.
// clang-format on

/// Replays the input services and checks their order, including skipped key queries.
struct ScrollRun {
    const ViewScrollCase& row;
    const KingdomsGame& expected;
    std::span<const ViewScrollCall> calls;
    present::core::CursorDisplay screen{};

    /// Checks the next operation without advancing past the end on failure.
    ViewScrollCall next(ViewScrollCalled kind, unsigned count = 0) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind && call.argument_count == count);
        return call;
    }

    /// Supplies the game's current cursor display.
    static const present::core::CursorDisplay& display(void* context) {
        auto& run = *static_cast<ScrollRun*>(context);
        const auto result = run.next(view_scroll_calls_sample).result;
        OA_CHECK(result.buffer == view_scroll_display && result.offset == 0);
        return run.screen;
    }

    /// Supplies the desktop position independently of the last game sample.
    static void position(void* context, int32_t& x, int32_t& y) {
        auto& run = *static_cast<ScrollRun*>(context);
        const auto call = run.next(view_scroll_calls_position, 1);
        OA_CHECK(call.arguments[0].buffer == -2);
        x = run.row.host_x;
        y = run.row.host_y;
    }

    /// Returns the focused window for a desktop edge catch.
    static oa_ref32 focus(void* context) {
        return static_cast<oa_ref32>(
            static_cast<ScrollRun*>(context)->next(view_scroll_calls_focus).result.offset
        );
    }

    /// The window test returns its decision in a byte.
    static bool allowed(void* context) {
        return static_cast<uint8_t>(
                   static_cast<ScrollRun*>(context)->next(view_scroll_calls_allowed).result.offset
               ) != 0;
    }

    /// Verifies the exact control code and returns its recorded state.
    static bool key(void* context, int32_t code) {
        const auto call = static_cast<ScrollRun*>(context)->next(view_scroll_calls_key, 1);
        OA_CHECK(call.arguments[0].buffer == -1 && call.arguments[0].offset == code);
        return call.result.offset != 0;
    }

    /// Checks the clamped origin, with the target and focus still intact.
    static void project(void* context, const KingdomsGame& game) {
        auto& run = *static_cast<ScrollRun*>(context);
        const auto widget = run.next(view_scroll_calls_radar).result;
        OA_CHECK(widget.buffer == view_scroll_widget && widget.offset == 0);
        const auto argument = run.next(view_scroll_calls_refresh, 1).arguments[0];
        OA_CHECK(argument.buffer == widget.buffer && argument.offset == widget.offset);
        OA_CHECK(game.view_x == run.expected.view_x && game.view_y == run.expected.view_y);
        OA_CHECK(
            game.view_target_x == run.row.game_target_x &&
            game.view_target_y == run.row.game_target_y
        );
        OA_CHECK(
            game.view_hold == run.row.game_hold && game.focus_unit == run.row.game_unit &&
            game.focus_object == run.row.game_object
        );
    }
};

/// Checks all camera writes and that every other byte of the match is unchanged.
void check_scroll() {
    for (const auto& row : view_scroll_cases) {
        KingdomsGame game{};
        game.window = row.game_window;
        game.focus_unit = row.game_unit;
        game.focus_object = row.game_object;
        game.view_x = row.game_x;
        game.view_y = row.game_y;
        game.view_target_x = row.game_target_x;
        game.view_target_y = row.game_target_y;
        game.view_hold = row.game_hold;
        game.map_x = std::bit_cast<float>(row.game_width);
        game.map_y = std::bit_cast<float>(row.game_height);
        game.screen_div_x = row.game_limit_x;
        game.screen_div_y = row.game_limit_y;
        game.clock_step = row.game_elapsed;
        auto expected = game;
        for (const auto& change :
             std::span{view_scroll_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == view_scroll_game);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        ScrollRun run{
            row, expected, std::span{view_scroll_calls}.subspan(row.first_call, row.call_count)
        };
        run.screen.sample.x = row.display_x;
        run.screen.sample.y = row.display_y;
        const view::ViewScrollHooks hooks{
            &run,
            ScrollRun::display,
            ScrollRun::position,
            ScrollRun::focus,
            ScrollRun::allowed,
            ScrollRun::key
        };
        view::render_edge_scroll_view(
            game,
            row.options_speed,
            row.dimensions_width,
            row.dimensions_height,
            hooks,
            {&run, ScrollRun::project}
        );
        OA_CHECK(run.calls.empty());
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    }
}
} // namespace

namespace {
namespace report_checks {
// clang-format off
// Reference cases, generated: set rgzmnkhggm, 9 cases. Do not edit by hand.
enum MessageUnitBuffer : int8_t { message_unit_game, message_unit_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MessageUnitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MessageUnitCase {
    const char* name{};
    uint16_t game_ring_write{};
    uint16_t game_ring_read{};
    MessageUnitRef game_unit_begin{};
    MessageUnitRef game_unit_end{};
    uint8_t game_tag0{};
    uint16_t game_code0{};
    uint8_t game_tag1{};
    uint16_t game_code1{};
    uint8_t game_tag2{};
    uint16_t game_code2{};
    uint8_t game_tag3{};
    uint16_t game_code3{};
    uint8_t game_tag4{};
    uint16_t game_code4{};
    uint8_t game_tag5{};
    uint16_t game_code5{};
    uint8_t game_tag6{};
    uint16_t game_code6{};
    uint8_t game_tag7{};
    uint16_t game_code7{};
    uint8_t game_tag8{};
    uint16_t game_code8{};
    uint8_t game_tag9{};
    uint16_t game_code9{};
    uint8_t game_tag10{};
    uint16_t game_code10{};
    uint8_t game_tag11{};
    uint16_t game_code11{};
    uint8_t game_tag12{};
    uint16_t game_code12{};
    uint8_t game_tag13{};
    uint16_t game_code13{};
    uint8_t game_tag14{};
    uint16_t game_code14{};
    uint8_t game_tag15{};
    uint16_t game_code15{};
    uint8_t game_tag16{};
    uint16_t game_code16{};
    uint8_t game_tag17{};
    uint16_t game_code17{};
    uint8_t game_tag18{};
    uint16_t game_code18{};
    uint8_t game_tag19{};
    uint16_t game_code19{};
    uint8_t game_tag20{};
    uint16_t game_code20{};
    uint8_t game_tag21{};
    uint16_t game_code21{};
    uint8_t game_tag22{};
    uint16_t game_code22{};
    uint8_t game_tag23{};
    uint16_t game_code23{};
    uint8_t game_tag24{};
    uint16_t game_code24{};
    uint8_t game_tag25{};
    uint16_t game_code25{};
    uint8_t game_tag26{};
    uint16_t game_code26{};
    uint8_t game_tag27{};
    uint16_t game_code27{};
    uint8_t game_tag28{};
    uint16_t game_code28{};
    uint8_t game_tag29{};
    uint16_t game_code29{};
    uint32_t units_flags0{};
    int16_t units_x0{};
    int16_t units_z0{};
    uint32_t units_flags1{};
    int16_t units_x1{};
    int16_t units_z1{};
    uint32_t units_flags2{};
    int16_t units_x2{};
    int16_t units_z2{};
    uint32_t units_flags3{};
    int16_t units_x3{};
    int16_t units_z3{};
    MessageUnitRef game_pointer{};
    uint32_t result{};
    /// Index into message_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MessageUnitCase message_unit_cases[] = {
    {"empty ring", 4u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 0u, 0, 0, 0, 0},
    {"first unit", 7u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 0, 1, 0, 1},
    {"skips seen", 7u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 1u, 33u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 1, 1, 1, 1},
    {"skips no unit", 7u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 2, 1, 2, 1},
    {"skips dead", 7u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 3, 1, 3, 1},
    {"past end", 7u, 4u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 4, 1, 4, 1},
    {"all seen restart", 2u, 28u, {message_unit_units, 0}, {message_unit_units, 936}, 20u, 3u, 49u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 48u, 1u, 16u, 2u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 0u, 5, 0, 5, 0},
    {"wraps", 3u, 29u, {message_unit_units, 0}, {message_unit_units, 936}, 0u, 0u, 0u, 2u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 1u, 5, 1, 5, 1},
    {"none live", 2u, 0u, {message_unit_units, 0}, {message_unit_units, 936}, 48u, 3u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {message_unit_game, 0}, 0u, 6, 0, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MessageUnitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MessageUnitChange message_unit_changes[] = {
    {message_unit_game, 1565, 0x30},
    {message_unit_game, 1871, 0x31},
    {message_unit_game, 1871, 0x30},
    {message_unit_game, 1871, 0x30},
    {message_unit_game, 1871, 0x30},
    {message_unit_game, 647, 0x30},
};
enum MessageUnitCalled : uint8_t { message_unit_calls_shift };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MessageUnitCall {
    MessageUnitCalled called{};
    uint8_t argument_count{};
    MessageUnitRef arguments[3]{};
    MessageUnitRef result{};
};
inline constexpr MessageUnitCall message_unit_calls[] = {
    {message_unit_calls_shift, 3, {{-1, 100}, {-1, 200}, {-1, 1}}, {-1, 0}},
    {message_unit_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {message_unit_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {message_unit_calls_shift, 3, {{-1, 100}, {-1, 200}, {-1, 1}}, {-1, 0}},
    {message_unit_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {message_unit_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
};
// End of reference cases rgzmnkhggm.
// clang-format on

// clang-format off
// Reference cases, generated: set nnjkskhghm, 9 cases. Do not edit by hand.
enum LastReportBuffer : int8_t { last_report_game, last_report_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LastReportRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LastReportCase {
    const char* name{};
    uint16_t game_ring_write{};
    uint16_t game_ring_read{};
    LastReportRef game_unit_begin{};
    LastReportRef game_unit_end{};
    uint8_t game_tag0{};
    uint16_t game_code0{};
    uint8_t game_tag1{};
    uint16_t game_code1{};
    uint8_t game_tag2{};
    uint16_t game_code2{};
    uint8_t game_tag3{};
    uint16_t game_code3{};
    uint8_t game_tag4{};
    uint16_t game_code4{};
    uint8_t game_tag5{};
    uint16_t game_code5{};
    uint8_t game_tag6{};
    uint16_t game_code6{};
    uint8_t game_tag7{};
    uint16_t game_code7{};
    uint8_t game_tag8{};
    uint16_t game_code8{};
    uint8_t game_tag9{};
    uint16_t game_code9{};
    uint8_t game_tag10{};
    uint16_t game_code10{};
    uint8_t game_tag11{};
    uint16_t game_code11{};
    uint8_t game_tag12{};
    uint16_t game_code12{};
    uint8_t game_tag13{};
    uint16_t game_code13{};
    uint8_t game_tag14{};
    uint16_t game_code14{};
    uint8_t game_tag15{};
    uint16_t game_code15{};
    uint8_t game_tag16{};
    uint16_t game_code16{};
    uint8_t game_tag17{};
    uint16_t game_code17{};
    uint8_t game_tag18{};
    uint16_t game_code18{};
    uint8_t game_tag19{};
    uint16_t game_code19{};
    uint8_t game_tag20{};
    uint16_t game_code20{};
    uint8_t game_tag21{};
    uint16_t game_code21{};
    uint8_t game_tag22{};
    uint16_t game_code22{};
    uint8_t game_tag23{};
    uint16_t game_code23{};
    uint8_t game_tag24{};
    uint16_t game_code24{};
    uint8_t game_tag25{};
    uint16_t game_code25{};
    uint8_t game_tag26{};
    uint16_t game_code26{};
    uint8_t game_tag27{};
    uint16_t game_code27{};
    uint8_t game_tag28{};
    uint16_t game_code28{};
    uint8_t game_tag29{};
    uint16_t game_code29{};
    uint32_t units_flags0{};
    int16_t units_x0{};
    int16_t units_z0{};
    uint32_t units_flags1{};
    int16_t units_x1{};
    int16_t units_z1{};
    uint32_t units_flags2{};
    int16_t units_x2{};
    int16_t units_z2{};
    uint32_t units_flags3{};
    int16_t units_x3{};
    int16_t units_z3{};
    LastReportRef game_pointer{};
    /// Index into last_report_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into last_report_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LastReportCase last_report_cases[] = {
    {"empty ring", 4u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 0, 0, 0, 0},
    {"first unit", 7u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 0, 1, 0, 1},
    {"skips seen", 7u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 1u, 33u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 1, 1, 1, 1},
    {"skips no unit", 7u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 2, 1, 2, 1},
    {"skips dead", 7u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 3, 1, 3, 1},
    {"past end", 7u, 4u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 4, 1, 4, 1},
    {"all seen restart", 2u, 28u, {last_report_units, 0}, {last_report_units, 936}, 20u, 3u, 49u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 48u, 1u, 16u, 2u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 5, 3, 5, 1},
    {"wraps", 3u, 29u, {last_report_units, 0}, {last_report_units, 936}, 0u, 0u, 0u, 2u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 8, 2, 6, 1},
    {"none live", 2u, 0u, {last_report_units, 0}, {last_report_units, 936}, 48u, 3u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 16777216u, 100, 200, 16777216u, -30, 40, 0u, 7, 8, {last_report_game, 0}, 10, 1, 7, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LastReportChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LastReportChange last_report_changes[] = {
    {last_report_game, 1565, 0x30},
    {last_report_game, 1871, 0x31},
    {last_report_game, 1871, 0x30},
    {last_report_game, 1871, 0x30},
    {last_report_game, 1871, 0x30},
    {last_report_game, 341, 0x04},
    {last_report_game, 647, 0x01},
    {last_report_game, 9215, 0x00},
    {last_report_game, 647, 0x30},
    {last_report_game, 953, 0x00},
    {last_report_game, 341, 0x00},
};
enum LastReportCalled : uint8_t { last_report_calls_shift };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LastReportCall {
    LastReportCalled called{};
    uint8_t argument_count{};
    LastReportRef arguments[3]{};
    LastReportRef result{};
};
inline constexpr LastReportCall last_report_calls[] = {
    {last_report_calls_shift, 3, {{-1, 100}, {-1, 200}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 100}, {-1, 200}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 100}, {-1, 200}, {-1, 1}}, {-1, 0}},
    {last_report_calls_shift, 3, {{-1, 4294967266}, {-1, 40}, {-1, 1}}, {-1, 0}},
};
// End of reference cases nnjkskhghm.
// clang-format on

/// The first unit's reference; a case's unit offsets are added to it.
constexpr uint32_t first_unit_ref = 0x10000;

/// The view moves the routine asked for: column, row and glide.
std::vector<std::array<int32_t, 3>> shifts;

/// Keeps the requested move instead of moving a view.
void record_shift(
    KingdomsGame&, int32_t x, int32_t y, int32_t aim, const sim::map::ViewShiftHooks&
) {
    shifts.push_back({x, y, aim});
}

/// Lays out one case's reports and units as the description did.
template <class Case>
void load(const Case& c, KingdomsGame& game, std::array<KingdomsUnit, 4>& units) {
    game.ring_write = c.game_ring_write;
    game.ring_read = c.game_ring_read;
    game.unit_array_begin = first_unit_ref + static_cast<uint32_t>(c.game_unit_begin.offset);
    game.unit_array_end = first_unit_ref + static_cast<uint32_t>(c.game_unit_end.offset);
    game.messages[0].tag = c.game_tag0;
    game.messages[0].code = c.game_code0;
    game.messages[1].tag = c.game_tag1;
    game.messages[1].code = c.game_code1;
    game.messages[2].tag = c.game_tag2;
    game.messages[2].code = c.game_code2;
    game.messages[3].tag = c.game_tag3;
    game.messages[3].code = c.game_code3;
    game.messages[4].tag = c.game_tag4;
    game.messages[4].code = c.game_code4;
    game.messages[5].tag = c.game_tag5;
    game.messages[5].code = c.game_code5;
    game.messages[6].tag = c.game_tag6;
    game.messages[6].code = c.game_code6;
    game.messages[7].tag = c.game_tag7;
    game.messages[7].code = c.game_code7;
    game.messages[8].tag = c.game_tag8;
    game.messages[8].code = c.game_code8;
    game.messages[9].tag = c.game_tag9;
    game.messages[9].code = c.game_code9;
    game.messages[10].tag = c.game_tag10;
    game.messages[10].code = c.game_code10;
    game.messages[11].tag = c.game_tag11;
    game.messages[11].code = c.game_code11;
    game.messages[12].tag = c.game_tag12;
    game.messages[12].code = c.game_code12;
    game.messages[13].tag = c.game_tag13;
    game.messages[13].code = c.game_code13;
    game.messages[14].tag = c.game_tag14;
    game.messages[14].code = c.game_code14;
    game.messages[15].tag = c.game_tag15;
    game.messages[15].code = c.game_code15;
    game.messages[16].tag = c.game_tag16;
    game.messages[16].code = c.game_code16;
    game.messages[17].tag = c.game_tag17;
    game.messages[17].code = c.game_code17;
    game.messages[18].tag = c.game_tag18;
    game.messages[18].code = c.game_code18;
    game.messages[19].tag = c.game_tag19;
    game.messages[19].code = c.game_code19;
    game.messages[20].tag = c.game_tag20;
    game.messages[20].code = c.game_code20;
    game.messages[21].tag = c.game_tag21;
    game.messages[21].code = c.game_code21;
    game.messages[22].tag = c.game_tag22;
    game.messages[22].code = c.game_code22;
    game.messages[23].tag = c.game_tag23;
    game.messages[23].code = c.game_code23;
    game.messages[24].tag = c.game_tag24;
    game.messages[24].code = c.game_code24;
    game.messages[25].tag = c.game_tag25;
    game.messages[25].code = c.game_code25;
    game.messages[26].tag = c.game_tag26;
    game.messages[26].code = c.game_code26;
    game.messages[27].tag = c.game_tag27;
    game.messages[27].code = c.game_code27;
    game.messages[28].tag = c.game_tag28;
    game.messages[28].code = c.game_code28;
    game.messages[29].tag = c.game_tag29;
    game.messages[29].code = c.game_code29;
    units[0].flags = c.units_flags0;
    units[0].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x0)) << 16);
    units[0].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z0)) << 16);
    units[1].flags = c.units_flags1;
    units[1].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x1)) << 16);
    units[1].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z1)) << 16);
    units[2].flags = c.units_flags2;
    units[2].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x2)) << 16);
    units[2].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z2)) << 16);
    units[3].flags = c.units_flags3;
    units[3].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x3)) << 16);
    units[3].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z3)) << 16);
}

/// Runs a report routine on each case and compares every byte of the match and each move.
template <class Cases, class Changes, class Calls, class Run>
void check(const Cases& cases, const Changes& all_changes, const Calls& all_calls, Run run) {
    const auto changes = std::span(all_changes);
    const auto calls = std::span(all_calls);
    for (const auto& c : cases) {
        auto game = std::make_unique<KingdomsGame>();
        std::array<KingdomsUnit, 4> units{};
        load(c, *game, units);
        auto expected = std::make_unique<KingdomsGame>(*game);
        auto* bytes = reinterpret_cast<uint8_t*>(expected.get());
        for (const auto& change : changes.subspan(c.first_change, c.change_count))
            bytes[change.offset] = change.value;
        shifts.clear();
        view::ReportViewHooks hooks{};
        hooks.shift = record_shift;
        run(c, *game, std::span<const KingdomsUnit>(units), hooks);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
        const auto made = calls.subspan(c.first_call, c.call_count);
        OA_CHECK(shifts.size() == made.size());
        for (std::size_t i = 0; i < std::min(shifts.size(), made.size()); ++i)
            for (std::size_t a = 0; a < 3; ++a)
                OA_CHECK(
                    static_cast<uint32_t>(shifts[i][a]) ==
                    static_cast<uint32_t>(made[i].arguments[a].offset)
                );
    }
}

/// The oldest unvisited live report's unit, and the second search after all are visited.
void check_reports() {
    check(
        message_unit_cases,
        message_unit_changes,
        message_unit_calls,
        [](const MessageUnitCase& c,
           KingdomsGame& game,
           std::span<const KingdomsUnit> units,
           const view::ReportViewHooks& hooks) {
            OA_CHECK(view::render_center_view_on_message_unit(game, units, hooks) == c.result);
        }
    );
    check(
        last_report_cases,
        last_report_changes,
        last_report_calls,
        [](const LastReportCase&,
           KingdomsGame& game,
           std::span<const KingdomsUnit> units,
           const view::ReportViewHooks& hooks) {
            view::render_center_view_on_last_report(game, units, hooks);
        }
    );
}
} // namespace report_checks
} // namespace

int main() {
    constexpr std::string_view expected[] = {
        "render_begin_mouse_look",
        "render_drag_mouse_look",
    };
    OA_CHECK(std::ranges::equal(view::camera_not_implemented(), expected));
    OA_CHECK(OA_KINGDOMS_VIEW_LIMIT == 320);
    check_start_shake();
    check_point_in_view();
    check_scroll();
    check_reset();
    check_bookmarks();
    for (const auto& sample : bind_keep_view_cases)
        check_bookmark_command(sample, bind_keep_view_calls);
    for (const auto& sample : bind_go_view_cases)
        check_bookmark_command(sample, bind_go_view_calls);
    check_load();
    check_save();
    check_screenshots();
    check_outlines();
    report_checks::check_reports();
    return oa::test::check_exit_status();
}

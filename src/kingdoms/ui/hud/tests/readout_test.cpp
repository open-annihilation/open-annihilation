// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the battle diagnostics, traffic labels, selection band and build preview.

#include "oa/kingdoms/ui/hud/readout.hpp"

#include "oa/present/drawing/lines.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms::ui::hud;

// Reference cases, generated: set phzksgrwky, 18 cases. Do not edit by hand.
enum ClipBuffer : int8_t { clip_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipCase {
    int32_t x{};
    int32_t y{};
    int32_t game_xmax{};
    int32_t game_ymax{};
    ClipRef match{};
    uint32_t result{};
};

inline constexpr ClipCase clip_cases[] = {
    {-1, -1, 17, 23, {clip_game, 0}, 5u},
    {-1, 0, 17, 23, {clip_game, 0}, 1u},
    {-1, 23, 17, 23, {clip_game, 0}, 1u},
    {-1, 24, 17, 23, {clip_game, 0}, 9u},
    {0, -1, 17, 23, {clip_game, 0}, 4u},
    {0, 0, 17, 23, {clip_game, 0}, 0u},
    {0, 23, 17, 23, {clip_game, 0}, 0u},
    {0, 24, 17, 23, {clip_game, 0}, 8u},
    {17, -1, 17, 23, {clip_game, 0}, 4u},
    {17, 0, 17, 23, {clip_game, 0}, 0u},
    {17, 23, 17, 23, {clip_game, 0}, 0u},
    {17, 24, 17, 23, {clip_game, 0}, 8u},
    {18, -1, 17, 23, {clip_game, 0}, 6u},
    {18, 0, 17, 23, {clip_game, 0}, 2u},
    {18, 23, 17, 23, {clip_game, 0}, 2u},
    {18, 24, 17, 23, {clip_game, 0}, 10u},
    {-1, -2, -3, -4, {clip_game, 0}, 5u},
    {2147483647, (-2147483647 - 1), 0, 0, {clip_game, 0}, 6u},
};
// End of reference cases phzksgrwky.

void check_clip() {
    for (const auto& c : clip_cases)
        OA_CHECK(
            oa::present::drawing::clip_outcode(
                0, 0, int64_t{c.game_xmax} + 1, int64_t{c.game_ymax} + 1, c.x, c.y
            ) == c.result
        );
}

// Reference cases, generated: set hgqvpgqymn, 11 cases. Do not edit by hand.
enum MeterBuffer : int8_t { meter_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeterCase {
    MeterRef rect{};
    int32_t percent{};
    int32_t box_edges[4]{};
    /// Index into meter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeterCase meter_cases[] = {
    {{meter_box, 0}, -1, {7, 5, 234, 11}, 0, 1},
    {{meter_box, 0}, 0, {7, 5, 234, 11}, 1, 1},
    {{meter_box, 0}, 1, {7, 5, 234, 11}, 2, 2},
    {{meter_box, 0}, 37, {7, 5, 234, 11}, 4, 2},
    {{meter_box, 0}, 99, {7, 5, 234, 11}, 6, 2},
    {{meter_box, 0}, 100, {7, 5, 234, 11}, 8, 2},
    {{meter_box, 0}, 101, {7, 5, 234, 11}, 10, 2},
    {{meter_box, 0}, 2147483647, {7, 5, 234, 11}, 12, 2},
    {{meter_box, 0}, 34, {25, 5, -12, 11}, 14, 2},
    {{meter_box, 0}, 11, {-2000000000, 5, 2000000000, 11}, 16, 2},
    {{meter_box, 0}, 100, {2147483647, 5, (-2147483647 - 1), 11}, 18, 2},
};

enum MeterCalled : uint8_t { meter_calls_outline, meter_calls_fill };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeterCall {
    MeterCalled called{};
    uint8_t argument_count{};
    MeterRef arguments[2]{};
    MeterRef result{};
};

inline constexpr MeterCall meter_calls[] = {
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_outline, 2, {{meter_box, 0}, {-1, 4294967295}}, {-1, 0}},
    {meter_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases hgqvpgqymn.

constexpr ReadoutRect meter_boxes[] = {
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 9, 11},
    {7, 5, 234, 11},
    {7, 5, 90, 11},
    {7, 5, 234, 11},
    {7, 5, 231, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {7, 5, 234, 11},
    {25, 5, -12, 11},
    {25, 5, 13, 11},
    {-2000000000, 5, 2000000000, 11},
    {-2000000000, 5, -1989496730, 11},
    {2147483647, 5, -2147483648, 11},
    {2147483647, 5, -2147483648, 11},
};

struct MeterDraw {
    MeterCalled action{};
    ReadoutRect rect{};
    uint32_t colour{};
};

void check_meter() {
    for (const auto& c : meter_cases) {
        std::vector<MeterDraw> draws;
        ReadoutHooks hooks{};
        hooks.context = &draws;
        hooks.outline = [](void* ctx, const ReadoutRect& box, uint32_t colour) {
            static_cast<std::vector<MeterDraw>*>(ctx)->push_back(
                {meter_calls_outline, box, colour}
            );
        };
        hooks.fill = [](void* ctx, const ReadoutRect& box, uint32_t colour) {
            static_cast<std::vector<MeterDraw>*>(ctx)->push_back({meter_calls_fill, box, colour});
        };
        const auto* p = c.box_edges;
        ui_hud_draw_percent_bar({p[0], p[1], p[2], p[3]}, c.percent, hooks);
        OA_CHECK(draws.size() == c.call_count);
        for (size_t i = 0; i < c.call_count && i < draws.size(); ++i) {
            const auto& expected = meter_calls[c.first_call + i];
            const auto& rect = meter_boxes[c.first_call + i];
            OA_CHECK(draws[i].action == expected.called);
            OA_CHECK(draws[i].colour == expected.arguments[1].offset);
            OA_CHECK(draws[i].rect.x1 == rect.x1 && draws[i].rect.x2 == rect.x2);
            OA_CHECK(draws[i].rect.y1 == rect.y1 && draws[i].rect.y2 == rect.y2);
        }
    }
}

// Reference cases, generated: set xhxvnjsrnw, 6 cases. Do not edit by hand.
enum PathsBuffer : int8_t {
    paths_game,
    paths_search,
    paths_unit,
    paths_definition,
    paths_handler,
    paths_methods,
    paths_fonts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathsCase {
    PathsRef game_path{};
    PathsRef search_unit{};
    int32_t search_stats[9]{};
    /// Bit pattern.
    uint64_t search_seconds{};
    /// Bit pattern.
    uint64_t search_times[8]{};
    int32_t search_steps[8]{};
    uint16_t unit_slot{};
    uint32_t unit_flags{};
    PathsRef unit_definition{};
    PathsRef match{};
    int32_t seat0{};
    int32_t seat1{};
    int32_t seat2{};
    int32_t seat3{};
    int32_t seat4{};
    int32_t seat5{};
    int32_t seat6{};
    int32_t seat7{};
    int32_t seat8{};
    int32_t seat9{};
    int32_t seat10{};
    PathsRef installed{};
    bool seat0_written{};
    int32_t seat0_after{};
    bool seat1_written{};
    int32_t seat1_after{};
    bool seat2_written{};
    int32_t seat2_after{};
    bool seat3_written{};
    int32_t seat3_after{};
    bool seat4_written{};
    int32_t seat4_after{};
    bool seat5_written{};
    int32_t seat5_after{};
    bool seat6_written{};
    int32_t seat6_after{};
    bool seat7_written{};
    int32_t seat7_after{};
    bool seat8_written{};
    int32_t seat8_after{};
    bool seat9_written{};
    int32_t seat9_after{};
    bool seat10_written{};
    int32_t seat10_after{};
    /// Index into paths_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathsCase paths_cases[] = {
    {{paths_search, 0},
     {-1, 0},
     {12, 2, 0, 2, 0, 2, 0, 0, 0},
     0x0000000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3fb47ae147ae147bull},
     {0, 0, 0, 0, 0, 0, 0, 0},
     60001u,
     0u,
     {paths_definition, 0},
     {paths_game, 0},
     0,
     -1,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     15,
     {paths_handler, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     8},
    {{paths_search, 0},
     {paths_unit, 0},
     {1, 2147483647, 2, (-2147483647 - 1), 2147483647, 1, 4, 0, 3},
     0xbff0000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3fb47ae147ae147bull},
     {0, 0, 0, 0, 0, 0, 0, 0},
     60001u,
     0u,
     {paths_definition, 0},
     {paths_game, 0},
     2147483647,
     1,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {paths_handler, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     8,
     13},
    {{paths_search, 0},
     {paths_unit, 0},
     {126, 18, 5, 10, 5, 2, 3, 0, 2},
     0x3ff0000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3feeb851eb851eb8ull},
     {3, 2, 7, 9, 16, 21, 2, 1},
     60001u,
     16777216u,
     {paths_definition, 0},
     {paths_game, 0},
     1,
     0,
     -3,
     7,
     0,
     0,
     0,
     0,
     0,
     4,
     0,
     {paths_handler, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     21,
     22},
    {{paths_search, 0},
     {paths_unit, 0},
     {-1, 0, -1, -1, 0, 0, 0, 0, 0},
     0x4000000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3fb47ae147ae147bull},
     {0, 0, 0, 0, 0, 0, 0, 0},
     60001u,
     16781312u,
     {paths_definition, 0},
     {paths_game, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {paths_handler, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     43,
     16},
    {{paths_search, 0},
     {paths_unit, 0},
     {0, 1, 1, 1, 1, 0, 0, 0, 0},
     0x4000000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3fb47ae147ae147bull},
     {0, 0, 0, 0, 0, 0, 0, 0},
     60001u,
     16781312u,
     {paths_definition, 0},
     {paths_game, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     {paths_handler, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     59,
     19},
    {{paths_search, 0},
     {-1, 0},
     {12, 2, 0, 2, 0, 2, 0, 0, 0},
     0x0000000000000000ull,
     {0x3fc0000000000000ull,
      0x3f847ae147ae147bull,
      0x3f9eb851eb851eb8ull,
      0x3fa47ae147ae147bull,
      0x3fa999999999999aull,
      0x3faeb851eb851eb8ull,
      0x3fb1eb851eb851ecull,
      0x3fb47ae147ae147bull},
     {0, 0, 0, 0, 0, 0, 0, 0},
     60001u,
     0u,
     {paths_definition, 0},
     {paths_game, 0},
     0,
     -1,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     15,
     {-1, 0},
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     78,
     7},
};

enum PathsCalled : uint8_t {
    paths_calls_manager,
    paths_calls_lock,
    paths_calls_measure,
    paths_calls_text,
    paths_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathsCall {
    PathsCalled called{};
    uint8_t argument_count{};
    PathsRef arguments[5]{};
    PathsRef result{};
};

inline constexpr PathsCall paths_calls[] = {
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_measure,
     5,
     {{paths_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 61}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 74}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_measure,
     5,
     {{paths_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 61}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 74}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 100}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 113}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 126}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 139}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_measure,
     5,
     {{paths_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 61}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 74}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 100}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 113}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 126}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 139}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 152}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 165}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 178}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 191}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 204}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 217}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 230}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 243}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 256}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_measure,
     5,
     {{paths_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 61}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 74}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 100}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 113}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 126}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 139}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 152}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 165}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 178}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_measure,
     5,
     {{paths_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 61}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 74}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 100}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 113}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 126}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 139}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 152}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 165}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 178}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 191}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 204}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 217}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_text, 5, {{-1, 5}, {-1, 48}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {paths_calls_manager, 0, {}, {-1, 65}},
    {paths_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
};
// End of reference cases xhxvnjsrnw.

constexpr std::string_view path_labels[] = {
    "0 total units wanting search",
    "12 nodes in current/last search",
    "no current search unit",
    "player 0: 2147483647 units wanting search",
    "player 1: 1 units wanting search",
    "-2147483648 total units wanting search",
    "1 nodes in current/last search",
    "no current search unit",
    "2147483647 non-idle updates, 2147483647 used (0%)",
    "2 search count (4 cancelled, 3 sad)",
    "-1073741824 avg. nodes",
    "player 0: 1 units wanting search",
    "player 3: 7 units wanting search",
    "player 9: 4 units wanting search",
    "12 total units wanting search",
    "126 nodes in current/last search",
    "Test #60001 in current search",
    "8 non-idle updates, 5 used (63%)",
    "5 search count (3 cancelled, 2 sad)",
    "4 avg. nodes",
    "STRAIGHT 13%, 3 steps, 41666667 nanosec./step (8)",
    "STR.END 1%, 2 steps, 5000000 nanosec./step (30)",
    "DROP 3%, 7 steps, 4285714 nanosec./step (7)",
    "WALL 4%, 9 steps, 4444444 nanosec./step (9)",
    "FIND 5%, 16 steps, 3125000 nanosec./step (7)",
    "START 6%, 21 steps, 2857143 nanosec./step (500)",
    "NODE 7%, 2 steps, 35000000 nanosec./step (10)",
    "END 96%, 1 steps, 960000000 nanosec./step (50)",
    "0 total units wanting search",
    "-1 nodes in current/last search",
    "Test #60001 in current search",
    "STRAIGHT 6%, 0 steps",
    "STR.END 1%, 0 steps",
    "DROP 2%, 0 steps",
    "WALL 2%, 0 steps",
    "FIND 3%, 0 steps",
    "START 3%, 0 steps",
    "NODE 4%, 0 steps",
    "END 4%, 0 steps",
    "0 total units wanting search",
    "0 nodes in current/last search",
    "Test #60001 in current search",
    "1 non-idle updates, 1 used (100%)",
    "1 search count (0 cancelled, 0 sad)",
    "1 avg. nodes",
    "STRAIGHT 6%, 0 steps",
    "STR.END 1%, 0 steps",
    "DROP 2%, 0 steps",
    "WALL 2%, 0 steps",
    "FIND 3%, 0 steps",
    "START 3%, 0 steps",
    "NODE 4%, 0 steps",
    "END 4%, 0 steps",
    "0 total units wanting search",
    "12 nodes in current/last search",
    "no current search unit",
};

using namespace oa::kingdoms;

/// Observes the text handler's font selection and the call to the selected font.
struct PanelFonts {
    KingdomsTextHandler texts{};
    KingdomsFontHandler fonts{};
    ui::gui::TextHooks hooks{};
    bool installed{};
    bool locked{};
    bool resolved{};

    template <class Panel>
    ReadoutText acquire(Panel& panel) {
        OA_CHECK(!locked);
        locked = true;
        hooks.context = &panel;
        hooks.font_handler = [](void* ctx,
                                const KingdomsTextHandler& handler) -> const KingdomsFontHandler* {
            auto& service = Panel::get(ctx).service;
            OA_CHECK(service.installed && service.locked && !service.resolved);
            OA_CHECK(&handler == &service.texts);
            service.resolved = true;
            return &service.fonts;
        };
        hooks.measure_text = [](void* ctx,
                                const KingdomsFontHandler* selected,
                                int32_t* width,
                                int32_t* height,
                                int32_t font,
                                const char* sample) {
            auto& owner = Panel::get(ctx);
            auto& service = owner.service;
            OA_CHECK(service.locked && service.resolved && selected == &service.fonts);
            OA_CHECK(font == -1 && std::string_view(sample) == "A");
            service.resolved = false;
            *width = 8;
            *height = owner.measure(font);
        };
        return {hooks, installed ? &texts : nullptr};
    }

    void release() {
        OA_CHECK(locked && !resolved);
        locked = false;
    }
};

struct PathPanel {
    PanelFonts service{};

    int32_t measure(int32_t font) {
        const auto& call = paths_calls[first + calls.size()];
        calls.push_back(paths_calls_measure);
        OA_CHECK(call.arguments[0].buffer == paths_fonts);
        OA_CHECK(call.arguments[3].offset == static_cast<uint32_t>(font));
        return 13;
    }

    std::vector<PathsCalled> calls{};
    std::vector<std::string> labels{};
    std::vector<int32_t> phases{};
    uint32_t first{};

    static PathPanel& get(void* ctx) { return *static_cast<PathPanel*>(ctx); }
};

void check_paths() {
    size_t label = 0;
    for (const auto& c : paths_cases) {
        oa::kingdoms::sim::map::PathSearch search{};
        search.unit_slot = c.search_unit.buffer == paths_unit ? 1 : 0;
        const auto* stats = c.search_stats;
        search.expand_count = stats[0];
        search.expand_total = stats[1];
        search.seed_count = stats[2];
        search.pass_count = stats[3];
        search.worked_count = stats[4];
        search.empty_count = stats[5];
        search.release_count = stats[6];
        search.retry = stats[7];
        search.retry_total = stats[8];
        search.before_band_a = static_cast<int32_t>(c.search_seconds);
        search.before_band_b = static_cast<int32_t>(c.search_seconds >> 32);
        for (size_t i = 0; i < 8; ++i) {
            search.band[2 * i] = static_cast<int32_t>(c.search_times[i]);
            search.band[2 * i + 1] = static_cast<int32_t>(c.search_times[i] >> 32);
            search.tail_pace[i] = c.search_steps[i];
        }
        oa::kingdoms::KingdomsUnit unit{};
        unit.slot_index = c.unit_slot;
        unit.flags = c.unit_flags;
        unit.def = 1;
        oa::kingdoms::KingdomsUnitDef def{};
        std::memcpy(def.unitname, "Test", 5);
        const int32_t waiting[] = {
            c.seat0,
            c.seat1,
            c.seat2,
            c.seat3,
            c.seat4,
            c.seat5,
            c.seat6,
            c.seat7,
            c.seat8,
            c.seat9,
            c.seat10
        };
        PathPanel panel{};
        panel.first = c.first_call;
        panel.service.installed = c.installed.buffer == paths_handler;
        ReadoutHooks hooks{};
        hooks.context = &panel;

        hooks.lock = [](void* ctx) {
            auto& owner = PathPanel::get(ctx);
            owner.calls.push_back(paths_calls_manager);
            owner.calls.push_back(paths_calls_lock);
            return owner.service.acquire(owner);
        };
        hooks.text = [](void* ctx,
                        int32_t x,
                        int32_t y,
                        const char* content,
                        uint32_t colour,
                        uint32_t flags) {
            auto& p = PathPanel::get(ctx);
            const size_t i = p.first + p.calls.size();
            if (i < std::size(paths_calls)) {
                const auto* args = paths_calls[i].arguments;
                OA_CHECK(p.service.locked && x == args[0].offset);
                if (p.service.installed)
                    OA_CHECK(y == args[1].offset);
                OA_CHECK(colour == args[3].offset && flags == args[4].offset);
            }
            p.labels.emplace_back(content);
            p.calls.push_back(paths_calls_text);
        };
        hooks.step_cost = [](void* ctx, int32_t index) {
            constexpr int32_t costs[] = {8, 30, 7, 9, 7, 500, 10, 50};
            PathPanel::get(ctx).phases.push_back(index);
            return index >= 0 && index < 8 ? costs[index] : 0;
        };
        hooks.unlock = [](void* ctx) {
            PathPanel::get(ctx).calls.push_back(paths_calls_manager);
            PathPanel::get(ctx).calls.push_back(paths_calls_unlock);
            PathPanel::get(ctx).service.release();
        };
        ui_hud_format_path_debug(search, std::span(waiting).first<10>(), &unit, &def, hooks);

        OA_CHECK(!panel.service.locked && panel.calls.size() == c.call_count);
        for (size_t i = 0; i < c.call_count && i < panel.calls.size(); ++i)
            OA_CHECK(panel.calls[i] == paths_calls[c.first_call + i].called);
        for (const auto& text : panel.labels) {
            OA_CHECK(label < std::size(path_labels) && text == path_labels[label]);
            ++label;
        }
        if (c.search_steps[0])
            OA_CHECK((panel.phases == std::vector<int32_t>{0, 1, 2, 3, 4, 5, 6, 7}));
        else
            OA_CHECK(panel.phases.empty());
    }
    OA_CHECK(label == std::size(path_labels));
}

// Reference cases, generated: set mrhwwgkyyz, 10 cases. Do not edit by hand.
enum TrafficBuffer : int8_t { traffic_view_data, traffic_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TrafficRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TrafficCase {
    TrafficRef view_data_ptr{};
    int32_t screen_height{};
    TrafficRef view{};
    uint32_t sent{};
    uint32_t received{};
    uint32_t sent_sample{};
    uint32_t received_sample{};
    uint32_t send_rate{};
    uint32_t receive_rate{};
    uint32_t last_tick{};
    bool sent_written{};
    uint32_t sent_after{};
    bool received_written{};
    uint32_t received_after{};
    bool sent_sample_written{};
    uint32_t sent_sample_after{};
    bool received_sample_written{};
    uint32_t received_sample_after{};
    bool send_rate_written{};
    uint32_t send_rate_after{};
    bool receive_rate_written{};
    uint32_t receive_rate_after{};
    bool last_tick_written{};
    uint32_t last_tick_after{};
    /// Index into traffic_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TrafficCase traffic_cases[] = {
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     999u,
     140u,
     23u,
     34u,
     50u,
     2800u,
     100u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     11},
    {{traffic_screen, 0},
     600,
     {traffic_view_data, 0},
     6360u,
     823u,
     23u,
     34u,
     50u,
     2800u,
     100u,
     false,
     0,
     false,
     0,
     true,
     6360u,
     true,
     823u,
     true,
     6132u,
     true,
     763u,
     true,
     131u,
     11,
     12},
    {{traffic_screen, 0},
     992,
     {traffic_view_data, 0},
     123u,
     20u,
     23u,
     34u,
     50u,
     2800u,
     100u,
     false,
     0,
     false,
     0,
     true,
     123u,
     true,
     20u,
     false,
     0,
     true,
     71582781u,
     true,
     160u,
     23,
     11},
    {{traffic_screen, 0},
     456,
     {traffic_view_data, 0},
     5623u,
     11234u,
     23u,
     34u,
     50u,
     2800u,
     100u,
     false,
     0,
     false,
     0,
     true,
     5623u,
     true,
     11234u,
     true,
     2800u,
     true,
     5600u,
     true,
     160u,
     34,
     12},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     523u,
     2534u,
     23u,
     34u,
     50u,
     2800u,
     100u,
     false,
     0,
     false,
     0,
     true,
     523u,
     true,
     2534u,
     true,
     250u,
     true,
     1250u,
     true,
     160u,
     46,
     12},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     23u,
     34u,
     23u,
     34u,
     500u,
     1234u,
     100u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     true,
     0u,
     true,
     0u,
     true,
     160u,
     58,
     10},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     521u,
     536u,
     23u,
     34u,
     0u,
     0u,
     100u,
     false,
     0,
     false,
     0,
     true,
     521u,
     true,
     536u,
     true,
     249u,
     true,
     251u,
     true,
     160u,
     68,
     12},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     2525u,
     2532u,
     23u,
     34u,
     0u,
     0u,
     100u,
     false,
     0,
     false,
     0,
     true,
     2525u,
     true,
     2532u,
     true,
     1251u,
     true,
     1249u,
     true,
     160u,
     80,
     12},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     5000u,
     8000u,
     23u,
     34u,
     4294967295u,
     4294967250u,
     100u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     92,
     12},
    {{traffic_screen, 0},
     480,
     {traffic_view_data, 0},
     1923u,
     3934u,
     23u,
     34u,
     0u,
     0u,
     100u,
     false,
     0,
     false,
     0,
     true,
     1923u,
     true,
     3934u,
     true,
     950u,
     true,
     1950u,
     true,
     160u,
     104,
     12},
};

enum TrafficCalled : uint8_t {
    traffic_calls_manager,
    traffic_calls_lock,
    traffic_calls_measure,
    traffic_calls_text,
    traffic_calls_unlock,
    traffic_calls_tick,
    traffic_calls_outline,
    traffic_calls_fill
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TrafficCall {
    TrafficCalled called{};
    uint8_t argument_count{};
    TrafficRef arguments[5]{};
    TrafficRef result{};
};

inline constexpr TrafficCall traffic_calls[] = {
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 130}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 131}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 505}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 527}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 897}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 919}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 361}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 383}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 100}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_lock, 1, {{-1, 65}}, {-1, 17}},
    {traffic_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {traffic_calls_tick, 0, {}, {-1, 160}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 385}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_text, 5, {{-1, 3}, {-1, 407}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {traffic_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {traffic_calls_manager, 0, {}, {-1, 65}},
    {traffic_calls_unlock, 1, {{-1, 65}}, {-1, 0}},
};
// End of reference cases mrhwwgkyyz.

constexpr std::string_view traffic_labels[] = {
    "Send - 0.1 K/s",       "Receive - 2.8 K/s",       "Send - 6.1 K/s", "Receive - 0.8 K/s",
    "Send - 0.1 K/s",       "Receive - 71582.8 K/s",   "Send - 2.8 K/s", "Receive - 5.6 K/s",
    "Send - 0.3 K/s",       "Receive - 1.3 K/s",       "Send - 0.0 K/s", "Receive - 0.0 K/s",
    "Send - 0.2 K/s",       "Receive - 0.3 K/s",       "Send - 1.3 K/s", "Receive - 1.2 K/s",
    "Send - 4294967.3 K/s", "Receive - 4294967.3 K/s", "Send - 1.0 K/s", "Receive - 2.0 K/s",
};
constexpr ReadoutRect traffic_boxes[] = {
    {3, 398, 67, 406}, {3, 420, 67, 428}, {3, 420, 35, 428}, {3, 518, 67, 526}, {3, 518, 67, 526},
    {3, 540, 67, 548}, {3, 540, 11, 548}, {3, 910, 67, 918}, {3, 932, 67, 940}, {3, 932, 67, 940},
    {3, 374, 67, 382}, {3, 374, 35, 382}, {3, 396, 67, 404}, {3, 396, 67, 404}, {3, 398, 67, 406},
    {3, 398, 5, 406},  {3, 420, 67, 428}, {3, 420, 17, 428}, {3, 398, 67, 406}, {3, 420, 67, 428},
    {3, 398, 67, 406}, {3, 398, 5, 406},  {3, 420, 67, 428}, {3, 420, 5, 428},  {3, 398, 67, 406},
    {3, 398, 17, 406}, {3, 420, 67, 428}, {3, 420, 17, 428}, {3, 398, 67, 406}, {3, 398, 67, 406},
    {3, 420, 67, 428}, {3, 420, 67, 428}, {3, 398, 67, 406}, {3, 398, 13, 406}, {3, 420, 67, 428},
    {3, 420, 24, 428},
};

struct TrafficCanvas {
    PanelFonts service{};
    std::vector<std::string> labels{};
    std::vector<std::pair<int, int>> points{};
    std::vector<size_t> boxes_before_label{};
    std::vector<ReadoutRect> boxes{};
    uint32_t tick{};
    size_t measurements{};
    size_t samples{};

    static TrafficCanvas& get(void* ctx) { return *static_cast<TrafficCanvas*>(ctx); }

    int32_t measure(int32_t) {
        OA_CHECK(samples == 0);
        ++measurements;
        return 13;
    }
};

void check_traffic() {
    size_t label = 0, box = 0;
    for (const auto& c : traffic_cases) {
        const auto calls = std::span{traffic_calls}.subspan(c.first_call, c.call_count);
        TrafficCanvas canvas{};
        canvas.service.installed = true;
        canvas.tick = static_cast<uint32_t>(calls[3].result.offset);
        media::video::DisplayTables display{};
        display.time_scale = 1000;
        media::video::ClockHooks clock{};
        clock.context = &canvas;
        clock.seconds = [](void* ctx) {
            auto& p = TrafficCanvas::get(ctx);
            OA_CHECK(p.service.locked && p.measurements == 1);
            ++p.samples;
            return static_cast<double>(p.tick) / 1000.0;
        };
        ReadoutHooks painter{};
        painter.context = &canvas;
        painter.lock = [](void* ctx) {
            auto& p = TrafficCanvas::get(ctx);
            return p.service.acquire(p);
        };
        painter.unlock = [](void* ctx) { TrafficCanvas::get(ctx).service.release(); };
        painter.text =
            [](void* ctx, int32_t x, int32_t y, const char* s, uint32_t colour, uint32_t flags) {
                auto& p = TrafficCanvas::get(ctx);
                OA_CHECK(p.service.locked && p.samples == 1);
                OA_CHECK(colour == 0xffffffff && flags == 512);
                p.labels.emplace_back(s);
                p.points.emplace_back(x, y);
                p.boxes_before_label.push_back(p.boxes.size());
            };
        painter.fill = [](void* ctx, const ReadoutRect& rect, uint32_t colour) {
            auto& p = TrafficCanvas::get(ctx);
            OA_CHECK(p.service.locked && colour == 0xffffffff);
            p.boxes.push_back(rect);
        };
        oa::netgame::TrafficStats stats{};
        stats.sent_bytes = c.sent;
        stats.received_bytes = c.received;
        stats.rates = {c.last_tick, c.sent_sample, c.received_sample, c.send_rate, c.receive_rate};
        ui_hud_format_bandwidth(stats, c.screen_height, display, clock, painter);
        OA_CHECK(!canvas.service.locked && canvas.measurements == 1 && canvas.samples == 1);
        const uint32_t sample[] = {
            stats.sent_bytes,
            stats.received_bytes,
            stats.rates.sampled_sent_bytes,
            stats.rates.sampled_received_bytes,
            stats.rates.send_rate,
            stats.rates.receive_rate,
            stats.rates.sample_time
        };
        const uint32_t expected[] = {
            c.sent,
            c.received,
            c.sent_sample_written ? c.sent_sample_after : c.sent_sample,
            c.received_sample_written ? c.received_sample_after : c.received_sample,
            c.send_rate_written ? c.send_rate_after : c.send_rate,
            c.receive_rate_written ? c.receive_rate_after : c.receive_rate,
            c.last_tick_written ? c.last_tick_after : c.last_tick
        };
        OA_CHECK(std::ranges::equal(sample, expected));
        size_t row = 0, rectangle = 0;
        for (const auto& call : calls) {
            if (call.called == traffic_calls_text) {
                OA_CHECK(row < canvas.labels.size());
                if (row < canvas.labels.size()) {
                    OA_CHECK(canvas.points[row].first == call.arguments[0].offset);
                    OA_CHECK(canvas.points[row].second == call.arguments[1].offset);
                    OA_CHECK(canvas.boxes_before_label[row] == rectangle);
                    OA_CHECK(canvas.labels[row] == traffic_labels[label]);
                }
                ++label;
                ++row;
            } else if (call.called == traffic_calls_outline || call.called == traffic_calls_fill) {
                const auto r = traffic_boxes[box++];
                const auto check = [&](int a, int b, int x, int y) {
                    OA_CHECK(rectangle < canvas.boxes.size());
                    if (rectangle < canvas.boxes.size()) {
                        const auto got = canvas.boxes[rectangle];
                        OA_CHECK(got.x1 == a && got.x2 == x && got.y1 == b && got.y2 == y);
                    }
                    ++rectangle;
                };
                if (call.called == traffic_calls_outline) {
                    check(r.x1, r.y1, r.x2, r.y1);
                    check(r.x2, r.y1, r.x2, r.y2);
                    check(r.x1, r.y2, r.x2, r.y2);
                    check(r.x1, r.y1, r.x1, r.y2);
                } else
                    check(r.x1, r.y1, r.x2, r.y2);
            }
        }
        OA_CHECK(row == canvas.labels.size() && rectangle == canvas.boxes.size());
    }
    OA_CHECK(label == std::size(traffic_labels) && box == std::size(traffic_boxes));
}

// Reference cases, generated: set sjrxktjvgn, 17 cases. Do not edit by hand.
enum UnitProbeBuffer : int8_t {
    unit_probe_game,
    unit_probe_units,
    unit_probe_defn,
    unit_probe_seat,
    unit_probe_pool,
    unit_probe_list,
    unit_probe_motion,
    unit_probe_nav,
    unit_probe_table,
    unit_probe_goal,
    unit_probe_order,
    unit_probe_scripts,
    unit_probe_handler,
    unit_probe_methods,
    unit_probe_fonts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitProbeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitProbeCase {
    const char* name{};
    uint32_t game_enabled{};
    uint16_t game_slot{};
    UnitProbeRef game_first{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_left{};
    UnitProbeRef units_motion{};
    uint8_t defn_mobile{};
    uint32_t defn_traits{};
    int32_t defn_count{};
    UnitProbeRef defn_list{};
    uint32_t seat_taken{};
    uint8_t seat_status{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    UnitProbeRef nav_goal{};
    UnitProbeRef match{};
    int32_t bottom{};
    UnitProbeRef kinds{};
    UnitProbeRef installed{};
    bool bottom_written{};
    int32_t bottom_after{};
    /// Index into unit_probe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_probe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnitProbeCase unit_probe_cases[] = {
    {"occupied",
     3u,
     1u,
     {unit_probe_units, 0},
     2164260866u,
     0x3d800000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     26976u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     303,
     0,
     0,
     0,
     30},
    {"remote",
     3u,
     1u,
     {unit_probe_units, 0},
     16777217u,
     0x3e802de0u,
     {-1, 0},
     0u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     3u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     217,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     135,
     0,
     0,
     30,
     14},
    {"disabled",
     0u,
     1u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     0,
     0,
     44,
     0},
    {"missing",
     3u,
     0u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     0,
     1,
     44,
     0},
    {"above",
     3u,
     2u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     1,
     2,
     44,
     0},
    {"large slot",
     352321537u,
     257u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     55,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     3,
     4,
     44,
     0},
    {"dead",
     3u,
     1u,
     {unit_probe_units, 0},
     1073741824u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     7,
     2,
     44,
     0},
    {"excluded",
     3u,
     1u,
     {unit_probe_units, 0},
     16781312u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     9,
     2,
     44,
     0},
    {"stopping",
     3u,
     1u,
     {unit_probe_units, 0},
     16777217u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     1u,
     0x3e000000u,
     95u,
     61347u,
     {-1, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     291,
     11,
     0,
     44,
     28},
    {"idle",
     3u,
     1u,
     {unit_probe_units, 0},
     1090519040u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     1u,
     0x3e000000u,
     0u,
     4672u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     303,
     11,
     0,
     72,
     30},
    {"no slot",
     3u,
     1u,
     {unit_probe_units, 0},
     3238002688u,
     0x3f200000u,
     {-1, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     147,
     11,
     0,
     102,
     15},
    {"absent",
     3u,
     1u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {-1, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     0u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     135,
     11,
     0,
     117,
     14},
    {"unarmed",
     3u,
     1u,
     {unit_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {-1, 0},
     1u,
     0u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     2147483647,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     147,
     11,
     0,
     131,
     15},
    {"no occupancy label",
     3u,
     1u,
     {unit_probe_units, 0},
     16777219u,
     0x3f200000u,
     {-1, 0},
     0u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     3u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     217,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     135,
     11,
     0,
     146,
     14},
    {"steering upper bits",
     3u,
     1u,
     {unit_probe_units, 0},
     16777217u,
     0x3f200000u,
     {unit_probe_motion, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     59360u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     true,
     303,
     11,
     0,
     160,
     30},
    {"slot wraps to zero",
     3u,
     1u,
     {-1, 4294966984},
     2164260866u,
     0x3f200000u,
     {-1, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     11,
     2,
     190,
     0},
    {"slot below first",
     3u,
     1u,
     {-1, 4294967040},
     2164260866u,
     0x3f200000u,
     {-1, 0},
     1u,
     65536u,
     2,
     {unit_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {unit_probe_goal, 0},
     {unit_probe_game, 0},
     0,
     {unit_probe_scripts, 0},
     {unit_probe_handler, 0},
     false,
     0,
     13,
     2,
     190,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitProbeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UnitProbeChange unit_probe_changes[] = {
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85772, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85767, 0x00},
    {unit_probe_game, 85772, 0x00},
    {unit_probe_game, 85773, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85772, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85772, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85772, 0x00},
    {unit_probe_game, 85764, 0x00},
    {unit_probe_game, 85772, 0x00},
};

enum UnitProbeCalled : uint8_t {
    unit_probe_calls_font,
    unit_probe_calls_lock,
    unit_probe_calls_height,
    unit_probe_calls_outline,
    unit_probe_calls_line,
    unit_probe_calls_unlock,
    unit_probe_calls_moving,
    unit_probe_calls_point
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitProbeCall {
    UnitProbeCalled called{};
    uint8_t argument_count{};
    UnitProbeRef arguments[5]{};
    UnitProbeRef result{};
};

inline constexpr UnitProbeCall unit_probe_calls[] = {
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_moving, 1, {{unit_probe_nav, 0}}, {-1, 256}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 147}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_point, 2, {{unit_probe_goal, 0}, {-2, 0}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 159}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 171}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 183}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 195}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 207}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 219}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 231}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 243}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 255}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 267}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 279}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 291}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_moving, 1, {{unit_probe_nav, 0}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 147}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 159}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 171}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 183}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 195}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 207}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 219}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 231}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 243}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 255}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 267}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 279}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_moving, 1, {{unit_probe_nav, 0}}, {-1, 256}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 147}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_point, 2, {{unit_probe_goal, 0}, {-2, 0}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 159}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 171}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 183}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 195}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 207}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 219}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 231}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 243}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 255}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 267}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 279}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 291}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {unit_probe_calls_height,
     5,
     {{unit_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {unit_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_moving, 1, {{unit_probe_nav, 0}}, {-1, 256}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 147}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_point, 2, {{unit_probe_goal, 0}, {-2, 0}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 159}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 171}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 183}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 195}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 207}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 219}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 231}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 243}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 255}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 267}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 279}, {-3, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_line, 5, {{-1, 8}, {-1, 291}, {-2, 0}, {-1, 4294967295}, {-1, 512}}, {-1, 0}},
    {unit_probe_calls_font, 0, {}, {-1, 22}},
    {unit_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
};
// End of reference cases sjrxktjvgn.

constexpr const char* unit_probe_captions[] = {
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 2",
    "buildtimeleft: 0.063",
    "damage: -32",
    "occupy: AIR",
    "position: -1,13",
    "steering: next -4, turn 3, speed 1",
    "goal position: 21,38",
    "contains:",
    "   Wolf #51",
    "autotarget w[pri:sec:spe]: w[Y:N:Y]",
    "Current Weapon: spe",
    "Mission Q:",
    " 'Build' state: 128 (-10,14,28)",
    "   tgt: Wolf (uid 051/0033)",
    "   tgt psn: 8,-9",
    " 'Rest' state: 0 (0,0,0)",
    "Background Mission Q:",
    " 'Rest' state: 0 (0,0,0)",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' REMOTE - BUILDING",
    "controller: 3",
    "buildtimeleft: 0.250",
    "damage: -32",
    "occupy: GROUND",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 1",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: GROUND (ROAD)",
    "position: -1,13",
    "steering: stopping",
    "contains:",
    "   Wolf #51",
    "autotarget w[pri:sec:spe]: w[Y:N:Y]",
    "Current Weapon: pri",
    "Mission Q:",
    " 'Build' state: 128 (-10,14,28)",
    "   tgt: Wolf (uid 051/0033)",
    "   tgt psn: 8,-9",
    " 'Rest' state: 0 (0,0,0)",
    "Background Mission Q:",
    " 'Rest' state: 0 (0,0,0)",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 1",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: NONE",
    "position: -1,13",
    "steering: next -1, turn 2, speed 2",
    "goal position: 21,38",
    "contains:",
    "   Wolf #51",
    "autotarget w[pri:sec:spe]: w[N:Y:N]",
    "Current Weapon: sec",
    "Mission Q:",
    " 'Build' state: 128 (-10,14,28)",
    "   tgt: Wolf (uid 051/0033)",
    "   tgt psn: 8,-9",
    " 'Rest' state: 0 (0,0,0)",
    "Background Mission Q:",
    " 'Rest' state: 0 (0,0,0)",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 2",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: NONE",
    "autotarget w[pri:sec:spe]: w[N:N:N]",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' REMOTE - MOBILE",
    "controller: 2",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: AIR",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 2",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: AIR",
    "autotarget w[pri:sec:spe]: w[N:N:N]",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' REMOTE - BUILDING",
    "controller: 3",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: (null)",
    "Unit State Probe",
    "================",
    "uid: 318/013e Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 2",
    "buildtimeleft: 0.625",
    "damage: -32",
    "occupy: GROUND (ROAD)",
    "position: -1,13",
    "steering: next -4, turn 7, speed 7",
    "goal position: 21,38",
    "contains:",
    "   Wolf #51",
    "autotarget w[pri:sec:spe]: w[Y:N:Y]",
    "Current Weapon: pri",
    "Mission Q:",
    " 'Build' state: 128 (-10,14,28)",
    "   tgt: Wolf (uid 051/0033)",
    "   tgt psn: 8,-9",
    " 'Rest' state: 0 (0,0,0)",
    "Background Mission Q:",
    " 'Rest' state: 0 (0,0,0)",
};
constexpr ReadoutRect unit_probe_boxes[] = {
    {5, 36, 356, 241},
    {5, 36, 356, 218},
    {5, 36, 356, 241},
    {5, 36, 356, 241},
    {5, 36, 356, 241},
    {5, 36, 356, 241},
    {5, 36, 356, -2147483648},
    {5, 36, 356, 218},
    {5, 36, 356, 241},
};

// Reference cases, generated: set kzgrzqzxvj, 10 cases. Do not edit by hand.
enum BuilderProbeBuffer : int8_t {
    builder_probe_game,
    builder_probe_units,
    builder_probe_defn,
    builder_probe_seat,
    builder_probe_pool,
    builder_probe_list,
    builder_probe_motion,
    builder_probe_nav,
    builder_probe_table,
    builder_probe_goal,
    builder_probe_order,
    builder_probe_scripts,
    builder_probe_handler,
    builder_probe_methods,
    builder_probe_fonts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuilderProbeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuilderProbeCase {
    const char* name{};
    uint32_t game_enabled{};
    uint16_t game_slot{};
    BuilderProbeRef game_first{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_left{};
    BuilderProbeRef units_motion{};
    uint8_t defn_mobile{};
    uint32_t defn_traits{};
    int32_t defn_count{};
    BuilderProbeRef defn_list{};
    uint32_t seat_taken{};
    uint8_t seat_status{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    uint32_t motion_due{};
    uint16_t motion_flags{};
    BuilderProbeRef nav_goal{};
    BuilderProbeRef match{};
    int32_t bottom{};
    BuilderProbeRef kinds{};
    BuilderProbeRef installed{};
    bool bottom_written{};
    int32_t bottom_after{};
    /// Index into builder_probe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into builder_probe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuilderProbeCase builder_probe_cases[] = {
    {"occupied",
     3u,
     1u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e80000cu,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     true,
     159,
     0,
     0,
     0,
     25},
    {"remote",
     3u,
     1u,
     {builder_probe_units, 0},
     16777217u,
     0x3f200000u,
     {-1, 0},
     0u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     3u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     217,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     true,
     99,
     0,
     0,
     25,
     11},
    {"disabled",
     0u,
     1u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     0,
     0,
     36,
     0},
    {"missing",
     3u,
     0u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     0,
     1,
     36,
     0},
    {"above",
     3u,
     2u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     1,
     2,
     36,
     0},
    {"large slot",
     352321537u,
     257u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     55,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     3,
     4,
     36,
     0},
    {"dead",
     3u,
     1u,
     {builder_probe_units, 0},
     1073741824u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     7,
     2,
     36,
     0},
    {"excluded",
     3u,
     1u,
     {builder_probe_units, 0},
     16781312u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {builder_probe_list, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     9,
     2,
     36,
     0},
    {"no build list",
     3u,
     1u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     1u,
     65536u,
     2,
     {-1, 0},
     1u,
     2u,
     0x3e000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     false,
     0,
     11,
     2,
     36,
     0},
    {"none listed",
     3u,
     1u,
     {builder_probe_units, 0},
     2164260866u,
     0x3f200000u,
     {builder_probe_motion, 0},
     0u,
     65536u,
     0,
     {builder_probe_list, 0},
     1u,
     1u,
     0x3c000000u,
     95u,
     61347u,
     {builder_probe_goal, 0},
     {builder_probe_game, 0},
     0,
     {builder_probe_scripts, 0},
     {builder_probe_handler, 0},
     true,
     135,
     13,
     0,
     36,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuilderProbeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuilderProbeChange builder_probe_changes[] = {
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85774, 0x00},
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85771, 0x00},
    {builder_probe_game, 85774, 0x00},
    {builder_probe_game, 85775, 0x00},
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85774, 0x00},
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85774, 0x00},
    {builder_probe_game, 85768, 0x00},
    {builder_probe_game, 85774, 0x00},
};

enum BuilderProbeCalled : uint8_t {
    builder_probe_calls_font,
    builder_probe_calls_lock,
    builder_probe_calls_height,
    builder_probe_calls_outline,
    builder_probe_calls_line,
    builder_probe_calls_unlock,
    builder_probe_calls_weight,
    builder_probe_calls_fill,
    builder_probe_calls_limit,
    builder_probe_calls_live
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuilderProbeCall {
    BuilderProbeCalled called{};
    uint8_t argument_count{};
    BuilderProbeRef arguments[5]{};
    BuilderProbeRef result{};
};

inline constexpr BuilderProbeCall builder_probe_calls[] = {
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {builder_probe_calls_height,
     5,
     {{builder_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {builder_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_weight, 2, {{-1, 5}, {-1, 2}}, {-1, 25}},
    {builder_probe_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {builder_probe_calls_fill, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {builder_probe_calls_limit, 2, {{-1, 4}, {-1, 2}}, {-1, 9}},
    {builder_probe_calls_live, 2, {{-1, 4}, {-1, 2}}, {-1, 3}},
    {builder_probe_calls_line,
     5,
     {{-1, 38}, {-1, 135}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_weight, 2, {{-1, 5}, {-1, 1}}, {-1, 0}},
    {builder_probe_calls_outline, 2, {{-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {builder_probe_calls_limit, 2, {{-1, 4}, {-1, 1}}, {-1, 17}},
    {builder_probe_calls_live, 2, {{-1, 4}, {-1, 1}}, {-1, 4294967293}},
    {builder_probe_calls_line,
     5,
     {{-1, 38}, {-1, 147}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {builder_probe_calls_height,
     5,
     {{builder_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {builder_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_lock, 1, {{-1, 22}}, {-1, 7}},
    {builder_probe_calls_height,
     5,
     {{builder_probe_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4294967295}, {-3, 0}},
     {-1, 0}},
    {builder_probe_calls_outline, 2, {{-2, 0}, {-1, 4286578816}}, {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 39}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 51}, {-3, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 63}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 75}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 87}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 99}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 111}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_line,
     5,
     {{-1, 8}, {-1, 123}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {builder_probe_calls_font, 0, {}, {-1, 22}},
    {builder_probe_calls_unlock, 1, {{-1, 22}}, {-1, 0}},
};
// End of reference cases kzgrzqzxvj.

constexpr const char* builder_probe_captions[] = {
    "Unit Builder Probe",
    "==================",
    "uid: 318 Archer",
    "playerno: 4 'Gold' LOCAL - MOBILE",
    "controller: 2",
    "My side's current mogrium: 10.500000/50.250000",
    "My side's current build efficiency: 0.250000",
    "Units I can build, and the probabilities:",
    "Horse - 25% (3/9)",
    "Wolf - 0% (-3/17)",
    "Unit Builder Probe",
    "==================",
    "uid: 318 Archer",
    "playerno: 4 'Gold' REMOTE - BUILDING",
    "controller: 3",
    "Unit Builder Probe",
    "==================",
    "uid: 318 Archer",
    "playerno: 4 'Gold' LOCAL - BUILDING",
    "controller: 1",
    "My side's current mogrium: 10.500000/50.250000",
    "My side's current build efficiency: 0.007813",
    "Units I can build, and the probabilities:",
};
constexpr ReadoutRect builder_probe_boxes[] = {
    {5, 36, 406, 241},
    {10, 136, 36, 142},
    {10, 136, 16, 142},
    {10, 148, 36, 154},
    {5, 36, 406, 218},
    {5, 36, 406, 241},
};
namespace probe_ai = oa::kingdoms::sim::ai::knowledge;

template <class Call>
struct ProbeFixture {
    PanelFonts service{};

    int32_t measure(int32_t font) {
        const auto call = next(unit_probe_calls_height, builder_probe_calls_height);
        if constexpr (std::is_same_v<Call, UnitProbeCall>)
            OA_CHECK(call.arguments[0].buffer == unit_probe_fonts);
        else
            OA_CHECK(call.arguments[0].buffer == builder_probe_fonts);
        OA_CHECK(call.arguments[3].offset == static_cast<uint32_t>(font));
        return 9;
    }

    std::span<const Call> calls{};
    std::span<const char* const> captions{};
    std::span<const ReadoutRect> boxes{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[3]{};
    KingdomsPlayer seat{};
    KingdomsPlayerPool pool{};
    sim::orders::KingdomsOrder orders[2]{};
    sim::movement::Motion move{};
    sim::map::SeatSearch search{};
    probe_ai::Knowledge data{search, seat};
    sim::orders::SeatPicture picture{};
    uint32_t limits[3]{0, 17, 9};
    int16_t live[3]{0, -3, 3};
    uint16_t types[2]{2, 1};
    int8_t priorities[3]{0, 20, 50};
    uint8_t weights[3]{0, 100, 50};
    bool goal_present{};

    static ProbeFixture& get(void* context) { return *static_cast<ProbeFixture*>(context); }

    Call next(int expected) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(static_cast<int>(call.called) == expected);
        return call;
    }

    Call next(UnitProbeCalled unit, BuilderProbeCalled builder) {
        return next(
            std::is_same_v<Call, UnitProbeCall> ? static_cast<int>(unit) : static_cast<int>(builder)
        );
    }

    void box(const Call& call, const ReadoutRect& rect, uint32_t colour) {
        OA_CHECK(colour == call.arguments[1].offset);
        OA_CHECK(!boxes.empty());
        if (boxes.empty())
            return;
        const auto expected = boxes.front();
        boxes = boxes.subspan(1);
        OA_CHECK(rect.x1 == expected.x1 && rect.x2 == expected.x2);
        OA_CHECK(rect.y1 == expected.y1 && rect.y2 == expected.y2);
    }

    ReadoutHooks drawing() {
        ReadoutHooks draw{};
        draw.context = this;
        draw.lock = [](void* c) {
            auto& f = get(c);
            const auto font = f.next(unit_probe_calls_font, builder_probe_calls_font);
            const auto lock = f.next(unit_probe_calls_lock, builder_probe_calls_lock);
            OA_CHECK(lock.arguments[0].offset == font.result.offset);
            return f.service.acquire(f);
        };
        draw.unlock = [](void* c) {
            auto& f = get(c);
            const auto font = f.next(unit_probe_calls_font, builder_probe_calls_font);
            const auto unlock = f.next(unit_probe_calls_unlock, builder_probe_calls_unlock);
            OA_CHECK(unlock.arguments[0].offset == font.result.offset);
            f.service.release();
        };
        draw.text =
            [](
                void* c, int32_t x, int32_t y, const char* caption, uint32_t colour, uint32_t flags
            ) {
                auto& f = get(c);
                const auto call = f.next(unit_probe_calls_line, builder_probe_calls_line);
                OA_CHECK(x == call.arguments[0].offset && y == call.arguments[1].offset);
                OA_CHECK(colour == call.arguments[3].offset && flags == call.arguments[4].offset);
                OA_CHECK(!f.captions.empty());
                if (f.captions.empty())
                    return;
                OA_CHECK(std::string(caption) == f.captions.front());
                f.captions = f.captions.subspan(1);
            };
        draw.outline = [](void* c, const ReadoutRect& rect, uint32_t colour) {
            auto& f = get(c);
            f.box(f.next(unit_probe_calls_outline, builder_probe_calls_outline), rect, colour);
        };
        draw.fill = [](void* c, const ReadoutRect& rect, uint32_t colour) {
            auto& f = get(c);
            f.box(f.next(builder_probe_calls_fill), rect, colour);
        };
        return draw;
    }

    ProbeHooks lookups() {
        ProbeHooks p{};
        p.context = this;
        p.unit = [](void* c, oa_ref32 ref) -> const KingdomsUnit& {
            auto& f = get(c);
            OA_CHECK(ref == 1312 || ref == 1624 || ref == 1936);
            return f.units[ref == 1312 ? 1 : ref == 1624 ? 2 : 3];
        };
        p.nearby.context = this;
        p.nearby.unit_definition = [](void* c, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
            OA_CHECK(unit.def == 1 || unit.def == 2);
            return &get(c).defs[unit.def == 2 ? 1 : 0];
        };
        p.nearby.unit_owner = [](void* c, const KingdomsUnit& unit) {
            OA_CHECK(unit.seat == 40);
            return &get(c).seat;
        };
        p.motion = [](void* c, oa_ref32 ref) -> const sim::movement::Motion& {
            OA_CHECK(ref == 55);
            return get(c).move;
        };
        p.steering = [](void* c, oa_ref32 nav) {
            OA_CHECK(nav == 60);
            const auto call = get(c).next(unit_probe_calls_moving);
            OA_CHECK(call.arguments[0].buffer == unit_probe_nav);
            return static_cast<int32_t>(call.result.offset);
        };
        p.goal = [](void* c, oa_ref32 nav) -> oa_ref32 {
            OA_CHECK(nav == 60);
            return get(c).goal_present ? 80u : 0u;
        };
        p.position = [](void* c, oa_ref32 goal) {
            OA_CHECK(goal == 80);
            const auto call = get(c).next(unit_probe_calls_point);
            OA_CHECK(call.arguments[0].buffer == unit_probe_goal);
            return sim::map::CellPoint{21 << 16, 0, 38 << 16};
        };
        p.order = [](void* c, oa_ref32 ref) -> const sim::orders::KingdomsOrder& {
            OA_CHECK(ref == 1 || ref == 2);
            return get(c).orders[ref == 1 ? 0 : 1];
        };
        p.script_name = [](void*, uint8_t kind) {
            OA_CHECK(kind <= 1);
            return kind == 0 ? "Rest" : "Build";
        };
        p.pool = [](void* c, oa_ref32 ref) -> const KingdomsPlayerPool& {
            OA_CHECK(ref == 90);
            return get(c).pool;
        };
        p.nearby.build_entries = [](void* c, const KingdomsUnitDef& def) -> const uint16_t* {
            OA_CHECK(def.build_list_b == 75);
            return get(c).types;
        };
        p.pictures[5] = &picture;
        p.nearby.type_limit = [](void* c, int32_t player, uint32_t type, int32_t count) {
            auto& f = get(c);
            const auto call = f.next(builder_probe_calls_weight);
            OA_CHECK(player == call.arguments[0].offset && type == call.arguments[1].offset);
            OA_CHECK(count == (type == 1 ? -3 : 3));
            return type == 2 ? 1 : 0;
        };
        p.knowledge = [](void* c, uint8_t player) -> const probe_ai::Knowledge& {
            auto& f = get(c);
            const auto call = f.next(builder_probe_calls_limit);
            OA_CHECK(player == call.arguments[0].offset);
            OA_CHECK(call.result.offset == f.limits[call.arguments[1].offset == 1 ? 1 : 2]);
            return f.data;
        };
        p.live_count = [](void* c, uint8_t player, uint16_t type) -> int32_t {
            auto& f = get(c);
            const auto call = f.next(builder_probe_calls_live);
            OA_CHECK(player == call.arguments[0].offset && type == call.arguments[1].offset);
            const int32_t count = f.live[type == 1 ? 1 : 2];
            OA_CHECK(static_cast<uint32_t>(count) == call.result.offset);
            return count;
        };
        return p;
    }

    void prepare(const auto& sample) {
        auto& u = units[1];
        u.slot_index = 318;
        u.flags = sample.units_flags;
        u.seat = 40;
        u.def = 1;
        u.seat_byte = 5;
        u.health = -32;
        u.build_remaining = std::bit_cast<float>(sample.units_left);
        u.pos_x = -63333;
        u.pos_z = 854321;
        u.motion = sample.units_motion.buffer >= 0 ? 55 : 0;
        u.chain = u.motion ? 1624 : 0;
        u.node_list = u.motion ? 1 : 0;
        u.flagged_node_list = u.motion ? 2 : 0;
        if (u.motion) {
            u.weapons[0].flags = sample.motion_due ? 4 : 0;
            u.weapons[1].flags = sample.motion_due ? 0 : 4;
            u.weapons[2].flags = sample.motion_due ? 4 : 0;
        }
        units[2].chain_next = 1936;
        units[3].carrier = 1312;
        units[3].slot_index = 51;
        units[3].def = 2;
        units[3].pos_x = 567890;
        units[3].pos_z = -567890;
        std::memcpy(defs[0].unitname, "Archer", 7);
        std::memcpy(defs[1].unitname, "Wolf", 5);
        std::memcpy(defs[2].unitname, "Horse", 6);
        defs[0].trait_flags = sample.defn_traits;
        defs[0].bmcode = sample.defn_mobile;
        defs[0].build_list_a = static_cast<uint32_t>(sample.defn_count);
        defs[0].build_list_b = sample.defn_list.buffer >= 0 ? 75 : 0;
        seat.occupied = sample.seat_taken;
        seat.status = sample.seat_status;
        seat.index = 4;
        seat.float_object = 90;
        std::memcpy(seat.name, "Gold", 5);
        pool.level = 10.5f;
        pool.cap = 50.25f;
        pool.ratio = std::bit_cast<float>(sample.pool_ratio);
        data.definitions = defs;
        data.limits = limits;
        picture.limits = live;
        picture.priorities = priorities;
        picture.limit_counts = weights;
        move.navigator = 60;
        move.due = sample.motion_due;
        move.flags = sample.motion_flags;
        goal_present = sample.nav_goal.buffer >= 0;
        orders[0].kind = 1;
        orders[0].state = 128;
        orders[0].count = -10;
        orders[0].extra = 14;
        orders[0].limit = 28;
        orders[0].target = 1936;
        orders[0].next = 2;
    }
};

template <class Call>
void check_probe_group(
    const auto& cases,
    std::span<const Call> calls,
    const auto& changes,
    std::span<const char* const> captions,
    std::span<const ReadoutRect> boxes
) {
    constexpr bool builder = std::is_same_v<Call, BuilderProbeCall>;
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 99;

    game->unit_array_end = 1312;
    game->unit_def_count = 3;
    for (const auto& sample : cases) {
        ProbeFixture<Call> f{};
        game->unit_array_begin =
            sample.game_first.buffer == -1 ? static_cast<uint32_t>(sample.game_first.offset) : 1000;
        f.prepare(sample);
        if constexpr (builder)
            f.service.installed = sample.installed.buffer == builder_probe_handler;
        else
            f.service.installed = sample.installed.buffer == unit_probe_handler;
        f.calls = calls.subspan(sample.first_call, sample.call_count);
        f.captions = captions;
        f.boxes = boxes;
        auto enabled = sample.game_enabled;
        auto slot = sample.game_slot;
        auto bottom = sample.bottom;
        const auto run = builder ? ui_hud_format_side_debug : ui_hud_format_unit_debug;
        run(*game, enabled, slot, bottom, f.lookups(), f.drawing());

        OA_CHECK(!f.service.locked && f.calls.empty());
        captions = f.captions;
        boxes = f.boxes;
        OA_CHECK(bottom == (sample.bottom_written ? sample.bottom_after : sample.bottom));
        constexpr uint32_t switch_offset = builder ? 85768 : 85764;
        constexpr uint32_t slot_offset = builder ? 85774 : 85772;
        auto expected_switch = sample.game_enabled;
        auto expected_slot = sample.game_slot;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = changes[sample.first_change + i];
            OA_CHECK(change.buffer == sample.match.buffer);
            if (change.offset >= switch_offset && change.offset < switch_offset + 4) {
                const uint32_t shift = (change.offset - switch_offset) * 8;
                expected_switch = (expected_switch & ~(255u << shift)) |
                                  (static_cast<uint32_t>(change.value) << shift);
            } else if (change.offset >= slot_offset && change.offset < slot_offset + 2) {
                const uint32_t shift = (change.offset - slot_offset) * 8;
                expected_slot = static_cast<uint16_t>(
                    (expected_slot & ~(255u << shift)) |
                    (static_cast<uint32_t>(change.value) << shift)
                );
            } else
                OA_CHECK(false);
        }
        OA_CHECK(enabled == expected_switch && slot == expected_slot);
    }
    OA_CHECK(captions.empty() && boxes.empty());
}

void check_probes() {
    check_probe_group<UnitProbeCall>(
        unit_probe_cases,
        unit_probe_calls,
        unit_probe_changes,
        unit_probe_captions,
        unit_probe_boxes
    );
    check_probe_group<BuilderProbeCall>(
        builder_probe_cases,
        builder_probe_calls,
        builder_probe_changes,
        builder_probe_captions,
        builder_probe_boxes
    );
}

// Reference cases, generated: set qgyrgtymxg, 8 cases. Do not edit by hand.
enum BandBuffer : int8_t {
    band_game,
    band_device,
    band_table,
    band_radar,
    band_defs,
    band_machine,
    band_name,
    band_selected
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BandCase {
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_x0{};
    int32_t game_z0{};
    int32_t game_y0{};
    int32_t game_x1{};
    int32_t game_z1{};
    int32_t game_y1{};
    int32_t game_mx{};
    int32_t game_my{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    int32_t game_px{};
    int32_t game_pz{};
    int32_t game_py{};
    BandRef game_defs{};
    uint16_t game_build{};
    BandRef game_picture{};
    uint32_t game_click{};
    uint8_t radar_mode{};
    uint16_t defs_face{};
    BandRef defs_side{};
    int32_t defs_extent{};
    uint32_t defs_cap{};
    uint32_t selected_state{};
    BandRef world{};
    uint16_t type{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint16_t angle{};
    uint32_t flags{};
    BandRef ghost_def{};
    BandRef ghost_machine{};
    bool type_written{};
    uint16_t type_after{};
    bool pos_x_written{};
    int32_t pos_x_after{};
    bool pos_y_written{};
    int32_t pos_y_after{};
    bool pos_z_written{};
    int32_t pos_z_after{};
    bool angle_written{};
    uint16_t angle_after{};
    bool flags_written{};
    uint32_t flags_after{};
    /// Index into band_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into band_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BandCase band_cases[] = {
    {3u,        8u,
     15,        31,
     5570560,   458752,
     5439488,   1179648,
     -327680,   2359296,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     0,         0,
     0,         8},
    {14u,       1u,
     15,        31,
     5570560,   458752,
     5439488,   1179648,
     -327680,   2359296,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     true,      1u,
     true,      4849764,
     true,      -196528,
     true,      6357022,
     true,      5038u,
     true,      33554432u,
     0,         5,
     8,         21},
    {3u,        8u,
     15,        31,
     6881280,   458752,
     5439488,   1179648,
     -327680,   2359296,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     5,         0,
     29,        8},
    {14u,       1u,
     15,        31,
     5570560,   458752,
     5439488,   1179648,
     -327680,   2359296,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -655360,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     true,      1u,
     true,      4849764,
     true,      -196528,
     true,      6357022,
     true,      5038u,
     true,      33554432u,
     5,         5,
     37,        21},
    {3u,        0u,
     15,        31,
     5570560,   458752,
     5439488,   1179648,
     -327680,   2359296,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     10,        0,
     58,        4},
    {3u,        8u,
     15,        31,
     5570560,   458752,
     5439488,   5570560,
     458752,    5439488,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     10,        0,
     62,        5},
    {3u,        8u,
     15,        31,
     5570560,   458752,
     5439488,   5570560,
     458752,    5439488,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     10,        0,
     67,        8},
    {3u,        8u,
     15,        31,
     5570560,   458752,
     5439488,   5570560,
     458752,    5439488,
     71,        65,
     100,       80,
     4849764,   -196528,
     6357022,   {band_defs, 0},
     1u,        {-1, 41},
     0u,        0u,
     37806u,    {-1, 701},
     -458752,   0u,
     16777232u, {band_game, 0},
     0u,        0,
     0,         0,
     0u,        0u,
     {-1, 0},   {-1, 0},
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     false,     0,
     10,        0,
     75,        5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BandChange band_changes[] = {
    {band_game, 95792, 0xba},
    {band_game, 95793, 0x01},
    {band_game, 95794, 0x38},
    {band_defs, 1006, 0x9d},
    {band_defs, 1348, 0xc1},
    {band_game, 95792, 0xba},
    {band_game, 95793, 0x01},
    {band_game, 95794, 0x38},
    {band_defs, 1006, 0x9d},
    {band_defs, 1348, 0xc1},
};

enum BandCalled : uint8_t {
    band_calls_manager,
    band_calls_acquire,
    band_calls_release,
    band_calls_clock,
    band_calls_radar,
    band_calls_bind,
    band_calls_draw,
    band_calls_inside,
    band_calls_clear,
    band_calls_load,
    band_calls_model,
    band_calls_height,
    band_calls_make,
    band_calls_state,
    band_calls_ghost,
    band_calls_frame,
    band_calls_picture,
    band_calls_project,
    band_calls_ensure
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BandCall {
    BandCalled called{};
    uint8_t argument_count{};
    BandRef arguments[6]{};
    BandRef result{};
};

inline constexpr BandCall band_calls[] = {
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_clock, 0, {}, {-1, 0}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_bind, 3, {{band_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {band_calls_draw, 4, {{band_device, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_inside, 3, {{band_game, 106052}, {-1, 71}, {-1, 65}}, {-1, 1}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_clear, 0, {}, {-1, 0}},
    {band_calls_load, 1, {{band_defs, 708}}, {-1, 193}},
    {band_calls_model, 1, {{band_defs, 676}}, {-1, 193}},
    {band_calls_height, 1, {{-1, 193}}, {-1, 157}},
    {band_calls_make, 2, {{-1, 193}, {-1, 869}}, {band_machine, 0}},
    {band_calls_inside, 3, {{band_game, 106052}, {-1, 59}, {-1, 68}}, {-1, 1}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_state, 2, {{band_device, 0}, {-1, 8}}, {-1, 0}},
    {band_calls_ghost, 1, {{-3, 0}}, {-1, 0}},
    {band_calls_frame, 2, {{-1, 41}, {-1, 0}}, {-1, 311}},
    {band_calls_picture, 6, {{-1, 311}, {-1, 59}, {-1, 69}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_clock, 0, {}, {-1, 0}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_bind, 3, {{band_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {band_calls_draw, 4, {{band_device, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_inside, 3, {{band_game, 106052}, {-1, 71}, {-1, 65}}, {-1, 1}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_clear, 0, {}, {-1, 0}},
    {band_calls_load, 1, {{band_defs, 708}}, {-1, 193}},
    {band_calls_model, 1, {{band_defs, 676}}, {-1, 193}},
    {band_calls_height, 1, {{-1, 193}}, {-1, 157}},
    {band_calls_make, 2, {{-1, 193}, {-1, 869}}, {band_machine, 0}},
    {band_calls_inside, 3, {{band_game, 106052}, {-1, 59}, {-1, 68}}, {-1, 1}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_state, 2, {{band_device, 0}, {-1, 8}}, {-1, 0}},
    {band_calls_ghost, 1, {{-3, 0}}, {-1, 0}},
    {band_calls_frame, 2, {{-1, 41}, {-1, 0}}, {-1, 311}},
    {band_calls_picture, 6, {{-1, 311}, {-1, 59}, {-1, 70}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_clock, 0, {}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_clock, 0, {}, {-1, 25}},
    {band_calls_radar, 0, {}, {band_radar, 0}},
    {band_calls_bind, 3, {{band_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {band_calls_draw, 4, {{band_device, 0}, {-1, 2}, {-2, 0}, {-1, 16}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_acquire, 1, {{-1, 9}}, {band_device, 0}},
    {band_calls_clock, 0, {}, {-1, 24}},
    {band_calls_manager, 0, {}, {-1, 9}},
    {band_calls_release, 1, {{-1, 9}}, {-1, 0}},
};
// End of reference cases qgyrgtymxg.

using BandVertex = oa::kingdoms::present::core::HandlerVertex;
using BandMachine = oa::kingdoms::KingdomsModelObject;

struct BandFixture {
    std::unique_ptr<oa::kingdoms::KingdomsGame> storage{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    oa::kingdoms::KingdomsGame& game{*storage};
    oa::kingdoms::KingdomsUnitDef def{};
    DragView view{};
    BandMachine machine{};
    std::vector<BandCalled> calls{};
    std::vector<BandVertex> vertices{};
    std::string loaded{};
    int depth{};
    int32_t marker_y{};
    int projections{};
    int tests{};
    int32_t accept{1};
    uint32_t ticks{};
    Radar map{};
    oa::kingdoms::KingdomsUnit selected{};
    oa::kingdoms::KingdomsUnitDef selected_def{};
    uint8_t radar{};
    uint32_t instance{};

    static BandFixture& get(void* ctx) { return *static_cast<BandFixture*>(ctx); }

    explicit BandFixture(const BandCase& c) {
        game.order_mode = c.game_mode;
        game.command_flags = c.game_flags;
        game.click_clock = c.game_click;
        for (size_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            if (band_calls[i].called == band_calls_clock)
                ticks = static_cast<uint32_t>(band_calls[i].result.offset);
        }
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.drag_x0 = c.game_x0;
        game.drag_z0 = c.game_z0;
        game.drag_y0 = c.game_y0;
        game.drag_x1 = c.game_x1;
        game.drag_z1 = c.game_z1;
        game.drag_y1 = c.game_y1;
        game.mouse_x = c.game_mx;
        game.mouse_y = c.game_my;
        game.point_x = c.game_px;
        game.point_z = c.game_pz;
        game.point_y = c.game_py;
        game.unit_defs = 500;
        game.order_def = c.game_build;
        game.fx_nobuild = static_cast<uint32_t>(c.game_picture.offset);
        def.orientation = c.defs_face;
        def.side = static_cast<uint32_t>(c.defs_side.offset);
        def.extent_width_y = c.defs_extent;
        std::memcpy(def.unitname, "Abc", 4);
        view.max_x = c.game_limit_x;
        view.max_y = c.game_limit_y;
        view.ghost_slot = 55;
        view.ghost.flags = 1;
        view.ghost.health = 55;
        radar = c.radar_mode;
        game.unit_array_begin = game.unit_array_end = 1000;
        game.players[0].units_begin = game.players[0].units_end = 1000;
        selected.flags = c.selected_state;
        selected_def.capability_flags = c.defs_cap;
        // Use the same model slot as the fixture so the changed bytes can be compared directly.
        for (const auto& change : band_changes) {
            if (change.buffer != band_game)
                continue;
            const auto byte = change.offset - band_changes[0].offset + 1;
            instance |= static_cast<uint32_t>(change.value) << (8 * byte);
        }
    }

    void run() {
        DragHooks h{};
        h.context = this;
        h.acquire = [](void* ctx) {
            auto& f = get(ctx);
            f.calls.push_back(band_calls_manager);
            f.calls.push_back(band_calls_acquire);
            ++f.depth;
            return 17u;
        };
        h.release = [](void* ctx) {
            auto& f = get(ctx);
            f.calls.push_back(band_calls_manager);
            f.calls.push_back(band_calls_release);
            --f.depth;
            OA_CHECK(f.depth >= 0);
        };
        h.inside = [](void* ctx,
                      const oa::kingdoms::present::core::PictureRect& box,
                      int32_t x,
                      int32_t y) {
            auto& f = get(ctx);
            f.calls.push_back(band_calls_inside);
            OA_CHECK(&box == &f.view.playfield);
            if (++f.tests == 1) {
                OA_CHECK(x == 71 && y == 65);
                return f.accept == 0 ? 0 : 1;
            }
            OA_CHECK(x == 59 && y == 68);
            return f.accept == 1 ? 1 : 0;
        };
        media::video::DisplayTables display{};
        display.time_scale = 1000;
        media::video::ClockHooks clock{};
        clock.context = this;
        clock.seconds = [](void* ctx) {
            auto& f = get(ctx);
            OA_CHECK(f.depth == 1);
            f.calls.push_back(band_calls_clock);
            return static_cast<double>(f.ticks) / 1000.0;
        };
        h.radar = [](void* ctx) {
            get(ctx).calls.push_back(band_calls_radar);
            return DragRadar{get(ctx).map, get(ctx).radar};
        };
        h.project = [](void* ctx,
                       const Radar& map,
                       const oa::kingdoms::sim::map::CellPoint& p,
                       int32_t& x,
                       int32_t& y) {
            auto& f = get(ctx);
            OA_CHECK(&map == &f.map);
            f.calls.push_back(band_calls_project);
            if (f.projections++ == 0)
                OA_CHECK(p.x == 5570560 && p.y == 458752 && p.z == 5439488);
            else
                OA_CHECK(p.x == 1179648 && p.y == -327680 && p.z == 2359296);
            x = 10;
            y = 12;
        };
        h.texture = [](void* ctx, uint32_t device, uint32_t stage, uint32_t image) {
            get(ctx).calls.push_back(band_calls_bind);
            OA_CHECK(device == 17 && stage == 1 && image == 0);
        };
        h.lines =
            [](void* ctx, uint32_t device, uint32_t primitive, std::span<const BandVertex> input) {
                auto& f = get(ctx);
                f.calls.push_back(band_calls_draw);
                OA_CHECK(device == 17 && primitive == 2 && f.depth == 1);
                f.vertices.assign(input.begin(), input.end());
            };
        h.definition = [](void* ctx, uint32_t ref) -> oa::kingdoms::KingdomsUnitDef& {
            OA_CHECK(ref == 1176);
            return get(ctx).def;
        };
        h.clear = [](void* ctx) { get(ctx).calls.push_back(band_calls_clear); };
        h.object_name = [](void* ctx, oa::kingdoms::KingdomsUnitDef& d) {
            get(ctx).calls.push_back(band_calls_ensure);
            OA_CHECK(&d == &get(ctx).def);
            return "XYZ";
        };
        h.load = [](void* ctx, const char* name) {
            auto& f = get(ctx);
            f.calls.push_back(band_calls_load);
            f.loaded = name;
            return 193u;
        };
        h.model = [](void* ctx, oa::kingdoms::KingdomsUnitDef& d) {
            get(ctx).calls.push_back(band_calls_model);
            OA_CHECK(&d == &get(ctx).def && d.model == 193);
            return d.model;
        };
        h.height = [](void* ctx, uint32_t model) {
            get(ctx).calls.push_back(band_calls_height);
            OA_CHECK(model == 193);
            return 157;
        };
        h.make = [](void* ctx, uint32_t model, uint32_t palette) {
            get(ctx).calls.push_back(band_calls_make);
            OA_CHECK(model == 193 && palette == 869);
            return get(ctx).instance;
        };
        h.machine = [](void* ctx, uint32_t ref) -> BandMachine& {
            OA_CHECK(ref == get(ctx).instance);
            return get(ctx).machine;
        };
        h.state = [](void* ctx, uint32_t device, uint32_t state) {
            get(ctx).calls.push_back(band_calls_state);
            OA_CHECK(device == 17 && state == 8);
        };
        h.draw_model = [](void* ctx, oa::kingdoms::KingdomsUnit& u) {
            auto& f = get(ctx);
            f.calls.push_back(band_calls_ghost);
            OA_CHECK(f.depth == 2 && &u == &f.view.ghost);
            OA_CHECK(u.def == 1176 && u.script_machine == f.instance && f.machine.unit == 55);
        };
        h.frame = [](void* ctx, uint32_t animation, int32_t index) {
            get(ctx).calls.push_back(band_calls_frame);
            OA_CHECK(animation == 41 && index == 0);
            return 311u;
        };
        h.picture =
            [](void* ctx, uint32_t frame, int32_t x, int32_t y, uint8_t a, int32_t b, uint32_t d) {
                get(ctx).calls.push_back(band_calls_picture);
                get(ctx).marker_y = y;
                OA_CHECK(frame == 311 && x == 59 && a == 0 && b == 0 && d == 0);
            };
        oa::kingdoms::sim::orders::OrderCommandWorld commands{};
        commands.tables.units = &selected;
        commands.tables.unit_count = 1;
        commands.tables.definitions = &selected_def;
        commands.tables.definition_count = 1;
        ui_hud_draw_selected_model(game, view, commands, display, clock, h);
        OA_CHECK(depth == 0);
        OA_CHECK(depth == 0);
    }

    void check_edges(
        std::initializer_list<int32_t> xy, uint32_t inner, uint32_t outer = 0xffffffff
    ) const {
        OA_CHECK(vertices.size() * 2 == xy.size());
        if (vertices.size() * 2 != xy.size())
            return;
        auto at = xy.begin();
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            const auto& v = vertices[i];
            const float x = static_cast<float>(*at++);
            const float y = static_cast<float>(*at++);
            OA_CHECK(v.x == x && v.y == y);
            OA_CHECK(v.specular == 0 && v.z == 0 && v.rhw == 1 && v.u == 0 && v.v == 0);
            OA_CHECK(v.colour == (i % 4 < 2 ? outer : inner));
        }
    }
};

/// Checks the clock, device lock, clipped edges and placement calls in drawing order.
void check_drag() {
    for (const auto& c : band_cases) {
        BandFixture f(c);
        f.run();
        bool drew = false;
        OA_CHECK(f.calls.size() == c.call_count);
        for (std::size_t i = 0; i < f.calls.size() && i < c.call_count; ++i) {
            const auto& call = band_calls[c.first_call + i];
            OA_CHECK(f.calls[i] == call.called);
            if (call.called == band_calls_picture)
                OA_CHECK(f.marker_y == call.arguments[2].offset);
            if (call.called == band_calls_draw) {
                drew = true;
                OA_CHECK(f.vertices.size() == static_cast<std::size_t>(call.arguments[3].offset));
            }
        }
        if (!c.type_written) {
            if (!drew) {
                OA_CHECK(f.vertices.empty() && f.projections == 0);
            } else if (c.game_x0 == c.game_x1 && c.game_y0 == c.game_y1) {
                f.check_edges(
                    {70, 49, 70, 49, 71, 50, 69, 50, 70, 49, 70, 49, 69, 50, 69, 48,
                     70, 49, 70, 49, 71, 48, 69, 48, 70, 49, 70, 49, 71, 50, 71, 48},
                    0xff000000
                );
            } else if (c.game_x0 == 6881280)
                f.check_edges(
                    {3, 8,  90, 8,  4, 9,  89, 9,  90, 8, 90, 49, 89, 9, 89, 48,
                     3, 49, 90, 49, 4, 48, 89, 48, 3,  8, 3,  49, 4,  9, 4,  48},
                    0xff000000
                );
            else
                f.check_edges(
                    {3, 8,  70, 8,  4, 9,  69, 9,  70, 8, 70, 49, 69, 9, 69, 48,
                     3, 49, 70, 49, 4, 48, 69, 48, 3,  8, 3,  49, 4,  9, 4,  48},
                    0xff000000
                );
            OA_CHECK(f.view.machine == 0 && f.view.ghost.health == 55 && f.def.model == 0);
            continue;
        }
        const auto& g = f.view.ghost;
        OA_CHECK(
            g.type_index == c.type_after && g.heading == c.angle_after && g.flags == c.flags_after
        );
        OA_CHECK(g.pos_x == c.pos_x_after && g.pos_y == c.pos_y_after && g.pos_z == c.pos_z_after);
        OA_CHECK(g.bank == 0 && g.pitch == 0 && g.health == 0);
        OA_CHECK(f.machine.no_shadow == 1 && f.machine.preview == 1);
        OA_CHECK(f.loaded == "Abc" && f.def.model == 193 && f.def.extent_or_model == 157);
        OA_CHECK(f.view.machine == f.instance && f.view.machine != 0);
        for (std::size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = band_changes[i];
            if (change.buffer == band_game) {
                const auto byte = change.offset - band_changes[0].offset + 1;
                OA_CHECK(static_cast<uint8_t>(f.view.machine >> (8 * byte)) == change.value);
            } else {
                OA_CHECK(change.buffer == band_defs);
                const auto bytes = std::as_bytes(std::span{&f.def, 1});
                OA_CHECK(
                    static_cast<uint8_t>(bytes[change.offset - sizeof(f.def)]) == change.value
                );
            }
        }
    }
    {
        BandFixture f(band_cases[0]);
        f.game.drag_x1 = 327680;
        f.selected_def.capability_flags = 32;
        f.run();
        f.check_edges(
            {0, 8, 70, 8, 1, 9, 69, 9, 70, 8, 70, 49, 69, 9, 69, 48, 0, 49, 70, 49, 1, 48, 69, 48},
            0xff800000
        );
    }
    {
        BandFixture f(band_cases[0]);
        f.game.drag_x0 = 9830400;
        f.game.drag_y0 = 9830400;
        f.run();
        f.check_edges({3, 8, 100, 8, 4, 9, 99, 9, 3, 8, 3, 80, 4, 9, 4, 79}, 0xff000000);
    }
    {
        BandFixture f(band_cases[0]);
        f.game.drag_x1 = -65536;
        f.game.drag_y1 = -131072;
        f.run();
        f.check_edges({70, 0, 70, 49, 69, 1, 69, 48, 0, 49, 70, 49, 1, 48, 69, 48}, 0xff000000);
    }
    {
        BandFixture f(band_cases[0]);
        f.game.drag_x0 = 10485760;
        f.game.drag_x1 = 9895936;
        f.run();
        OA_CHECK(f.vertices.empty() && f.calls.size() == 7 && f.calls[4] == band_calls_bind);
    }
    {
        BandFixture f(band_cases[1]);
        f.game.command_flags = 128;
        f.accept = 0;
        f.run();
        OA_CHECK(f.calls.size() == 5 && f.calls[2] == band_calls_inside);
    }
    {
        BandFixture f(band_cases[1]);
        f.game.command_flags = 128;
        f.game.order_def = 0;
        f.run();
        OA_CHECK(f.view.machine == 0 && f.calls.size() == 7);
    }
    {
        BandFixture f(band_cases[1]);
        f.game.command_flags = 128;
        f.view.machine = f.instance;
        f.run();
        OA_CHECK(f.machine.unit == 55 && f.machine.no_shadow == 0 && f.machine.preview == 0);
        OA_CHECK(f.calls.size() == 14 && f.calls[9] == band_calls_ghost);
    }
    {
        BandFixture f(band_cases[1]);
        f.game.command_flags = 128;
        f.def.model = 193;
        f.accept = 2;
        f.run();
        OA_CHECK(
            f.calls.size() == 9 && f.calls[5] == band_calls_make && f.calls[6] == band_calls_inside
        );
        OA_CHECK(f.view.ghost.heading == 5038 && f.machine.unit == 55);
    }
    {
        BandFixture f(band_cases[1]);
        f.game.command_flags = 128;
        f.def.object_name = 81;
        f.run();
        OA_CHECK(f.loaded == "XYZ" && f.calls.size() == 20 && f.calls[15] == band_calls_ghost);
    }
    for (uint32_t flag : {128u, 0u}) {
        BandFixture f(band_cases[1]);
        f.game.command_flags = flag;
        f.radar = 1;
        f.run();
        OA_CHECK(f.calls.size() == 13 && f.projections == 2);
        const auto colour = flag == 128 ? 0xff00ff00 : 0xff800000;
        f.check_edges(
            {10, 12, 10, 12, 11, 13, 9, 13, 10, 12, 10, 12, 9,  13, 9,  11,
             10, 12, 10, 12, 11, 11, 9, 11, 10, 12, 10, 12, 11, 13, 11, 11},
            colour,
            colour
        );
    }
}

} // namespace

int main() {
    check_clip();
    check_meter();
    check_paths();
    check_traffic();
    check_drag();
    check_probes();
    return oa::test::check_exit_status();
}

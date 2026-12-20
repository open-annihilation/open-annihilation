// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the map coordinate bit counts that match terrain loading computes for
// 16-pixel attribute-cell dimensions (240, 256, 128, odd 257 by 3, and 480 on
// each axis for a 240-tile map).

#include "match_terrain.hpp"

#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/netgame/records/map_tiles.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;

// clang-format off
// Reference cases, generated: set syqqxxmzwn, 6 cases. Do not edit by hand.
enum MapSizeBitsBuffer : int8_t { map_size_bits_game, map_size_bits_mission, map_size_bits_tnt, map_size_bits_tiles, map_size_bits_cells, map_size_bits_data, map_size_bits_atlas, map_size_bits_plots, map_size_bits_mapped };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapSizeBitsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapSizeBitsCase {
    const char* name{};
    MapSizeBitsRef game_scenario{};
    uint32_t game_resume{};
    uint8_t mission_path{};
    uint8_t mission_kingdom{};
    int32_t mission_minimum{};
    int32_t mission_maximum{};
    /// Bit pattern.
    uint32_t mission_tide{};
    uint32_t tnt_header[13]{};
    MapSizeBitsRef world{};
    uint32_t sites{};
    uint32_t end{};
    bool sites_written{};
    uint32_t sites_after{};
    bool end_written{};
    uint32_t end_after{};
    /// Index into map_size_bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_size_bits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MapSizeBitsCase map_size_bits_cases[] = {
    {"cells 240 by 2", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 240u, 2u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 0, 28, 0, 21},
    {"cells 256 by 2", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 256u, 2u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 28, 28, 21, 21},
    {"cells 128 by 2", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 128u, 2u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 56, 28, 42, 21},
    {"odd cells 257 by 3", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 257u, 3u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 84, 30, 63, 21},
    {"cells 480 by 2 (240 tiles wide)", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 480u, 2u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 114, 29, 84, 21},
    {"cells 2 by 480 (240 tiles high)", {map_size_bits_mission, 0}, 1u, 84u, 75u, 100, 2000, 0x3f000000u, {16384u, 2u, 480u, 84u, 64u, 1024u, 3072u, 0u, 3072u, 4096u, 4352u, 0u, 0u}, {map_size_bits_game, 0}, 12u, 16u, false, 0, true, 12u, 143, 29, 105, 21},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapSizeBitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapSizeBitsChange map_size_bits_changes[] = {
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106121, 0x0f},
    {map_size_bits_game, 106124, 0x20},
    {map_size_bits_game, 106136, 0xf0},
    {map_size_bits_game, 106140, 0x02},
    {map_size_bits_game, 106144, 0x09},
    {map_size_bits_game, 106148, 0x02},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106121, 0x10},
    {map_size_bits_game, 106124, 0x20},
    {map_size_bits_game, 106137, 0x01},
    {map_size_bits_game, 106140, 0x02},
    {map_size_bits_game, 106144, 0x09},
    {map_size_bits_game, 106148, 0x02},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106121, 0x08},
    {map_size_bits_game, 106124, 0x20},
    {map_size_bits_game, 106136, 0x80},
    {map_size_bits_game, 106140, 0x02},
    {map_size_bits_game, 106144, 0x08},
    {map_size_bits_game, 106148, 0x02},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106120, 0x10},
    {map_size_bits_game, 106121, 0x10},
    {map_size_bits_game, 106124, 0x30},
    {map_size_bits_game, 106136, 0x01},
    {map_size_bits_game, 106137, 0x01},
    {map_size_bits_game, 106140, 0x03},
    {map_size_bits_game, 106144, 0x0a},
    {map_size_bits_game, 106148, 0x03},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106121, 0x1e},
    {map_size_bits_game, 106124, 0x20},
    {map_size_bits_game, 106136, 0xe0},
    {map_size_bits_game, 106137, 0x01},
    {map_size_bits_game, 106140, 0x02},
    {map_size_bits_game, 106144, 0x0a},
    {map_size_bits_game, 106148, 0x02},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
    {map_size_bits_game, 95699, 0x64},
    {map_size_bits_game, 95700, 0x64},
    {map_size_bits_game, 95701, 0x64},
    {map_size_bits_game, 106120, 0x20},
    {map_size_bits_game, 106125, 0x1e},
    {map_size_bits_game, 106136, 0x02},
    {map_size_bits_game, 106140, 0xe0},
    {map_size_bits_game, 106141, 0x01},
    {map_size_bits_game, 106144, 0x02},
    {map_size_bits_game, 106148, 0x0a},
    {map_size_bits_game, 106180, 0x64},
    {map_size_bits_game, 106184, 0xd0},
    {map_size_bits_game, 106185, 0x07},
    {map_size_bits_game, 106188, 0xdb},
    {map_size_bits_game, 106189, 0x1f},
    {map_size_bits_game, 106195, 0x3f},
    {map_size_bits_game, 106229, 0x34},
    {map_size_bits_game, 106230, 0x02},
    {map_size_bits_game, 106231, 0x38},
    {map_size_bits_game, 106232, 0x54},
    {map_size_bits_game, 106237, 0xf2},
    {map_size_bits_game, 106238, 0x01},
    {map_size_bits_game, 106239, 0x38},
    {map_size_bits_game, 106241, 0xed},
    {map_size_bits_game, 106242, 0x01},
    {map_size_bits_game, 106243, 0x38},
    {map_size_bits_game, 106245, 0xf3},
    {map_size_bits_game, 106246, 0x01},
    {map_size_bits_game, 106247, 0x38},
};
enum MapSizeBitsCalled : uint8_t { map_size_bits_calls_read, map_size_bits_calls_allocate, map_size_bits_calls_reserve, map_size_bits_calls_palette, map_size_bits_calls_colour, map_size_bits_calls_terrain, map_size_bits_calls_definitions, map_size_bits_calls_release, map_size_bits_calls_extrema, map_size_bits_calls_grids, map_size_bits_calls_edges, map_size_bits_calls_clear_sights, map_size_bits_calls_sort_storage, map_size_bits_calls_shroud, map_size_bits_calls_waves, map_size_bits_calls_drop };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapSizeBitsCall {
    MapSizeBitsCalled called{};
    uint8_t argument_count{};
    MapSizeBitsRef arguments[2]{};
    MapSizeBitsRef result{};
};
inline constexpr MapSizeBitsCall map_size_bits_calls[] = {
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 960}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1920}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 480}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 6720}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 240}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1024}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 2048}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 7168}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 512}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1024}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 3584}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 128}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1024}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 3084}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 10794}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 385}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1920}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 3840}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 960}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 13440}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 480}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
    {map_size_bits_calls_read, 2, {{map_size_bits_mission, 516}, {-1, 0}}, {map_size_bits_tnt, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 1920}}, {map_size_bits_tiles, 0}},
    {map_size_bits_calls_allocate, 1, {{-1, 3840}}, {map_size_bits_cells, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 960}}, {map_size_bits_data, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 16}}, {map_size_bits_atlas, 0}},
    {map_size_bits_calls_palette, 1, {{map_size_bits_mission, 3244}}, {-1, 42}},
    {map_size_bits_calls_colour, 1, {{map_size_bits_mission, 3244}}, {-1, 43}},
    {map_size_bits_calls_terrain, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 13440}}, {map_size_bits_plots, 0}},
    {map_size_bits_calls_definitions, 1, {{-2, 0}}, {-1, 0}},
    {map_size_bits_calls_release, 1, {{map_size_bits_tnt, 0}}, {-1, 0}},
    {map_size_bits_calls_extrema, 0, {}, {-1, 0}},
    {map_size_bits_calls_grids, 0, {}, {-1, 0}},
    {map_size_bits_calls_edges, 0, {}, {-1, 0}},
    {map_size_bits_calls_reserve, 2, {{-3, 0}, {-1, 480}}, {map_size_bits_mapped, 0}},
    {map_size_bits_calls_clear_sights, 0, {}, {-1, 0}},
    {map_size_bits_calls_sort_storage, 0, {}, {-1, 0}},
    {map_size_bits_calls_shroud, 0, {}, {-1, 0}},
    {map_size_bits_calls_waves, 0, {}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_tiles, 0}}, {-1, 0}},
    {map_size_bits_calls_drop, 1, {{map_size_bits_cells, 0}}, {-1, 0}},
};
// End of reference cases syqqxxmzwn.
// clang-format on

constexpr std::size_t kTntBytes = 4608;
constexpr oa_ref32 kPaletteSlot = 42;
constexpr oa_ref32 kGreySlot = 43;

struct CaseHost {
    std::array<uint8_t, kTntBytes> tnt{};
    std::vector<MapSizeBitsCalled> observed{};
    std::size_t tile_count{};
    std::size_t cell_count{};

    static CaseHost& from(void* context) { return *static_cast<CaseHost*>(context); }

    static std::span<const uint8_t> read(void* context, const char*) {
        auto& host = from(context);
        host.observed.push_back(map_size_bits_calls_read);
        return host.tnt;
    }

    static void release(void* context, std::span<const uint8_t>) {
        from(context).observed.push_back(map_size_bits_calls_release);
    }

    static oa_ref32 palette(void* context, const char*) {
        from(context).observed.push_back(map_size_bits_calls_palette);
        return kPaletteSlot;
    }

    static oa_ref32 grey(void* context, const char*) {
        from(context).observed.push_back(map_size_bits_calls_colour);
        return kGreySlot;
    }

    static void sections(
        void* context,
        const KingdomsTerrainLoad&,
        std::span<const KingdomsGraphicCell> tiles,
        std::span<const oa::formats::tnt::TileAttr> cells,
        KingdomsTerrainTileSet&,
        std::span<KingdomsTerrainTexel>
    ) {
        auto& host = from(context);
        host.observed.push_back(map_size_bits_calls_terrain);
        host.tile_count = tiles.size();
        host.cell_count = cells.size();
    }

    static oa_ref32 feature_slot(void*, const char*) { return 1; }

    static void* manager(void* context) { return context; }

    static void* lock(void*, void* handle) { return handle; }

    static void unlock(void*, void*) {}

    static int query(void*, void*, int32_t) { return 0; }

    static uint8_t side_index(void*, oa_ref32) { return 0; }
};

void write_tnt_header(const uint32_t (&words)[13], std::array<uint8_t, kTntBytes>& out) {
    out.fill(0);
    for (std::size_t i = 0; i < 13; ++i) {
        const uint32_t value = words[i];
        out[i * 4] = static_cast<uint8_t>(value);
        out[i * 4 + 1] = static_cast<uint8_t>(value >> 8u);
        out[i * 4 + 2] = static_cast<uint8_t>(value >> 16u);
        out[i * 4 + 3] = static_cast<uint8_t>(value >> 24u);
    }
}

KingdomsGame expected_game(const MapSizeBitsCase& item) {
    KingdomsGame expected{};
    expected.mission_script = item.game_resume;
    auto* bytes = reinterpret_cast<uint8_t*>(&expected);
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const auto& change = map_size_bits_changes[item.first_change + i];
        if (change.buffer == map_size_bits_game && change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
    return expected;
}

void check_case(const MapSizeBitsCase& item) {
    CaseHost host{};
    write_tnt_header(item.tnt_header, host.tnt);

    KingdomsGame game{};
    game.mission_script = item.game_resume;
    sim::scenario::mission_state::Mission mission{};
    mission.strings[1][0] = static_cast<char>(item.mission_path);
    mission.kingdom[0] = static_cast<char>(item.mission_kingdom);
    mission.min_wind = item.mission_minimum;
    mission.max_wind = item.mission_maximum;
    mission.tidal_strength = std::bit_cast<float>(item.mission_tide);

    std::vector<sim::map::MapPlot> plots;
    std::vector<uint16_t> sight;
    app::MatchTerrain output{plots, sight};
    sim::visibility::SightQueue pending{};
    sim::features::FeatureTable table{game};
    sim::features::FeatureObjects objects{game};
    data::defs_features::FeatureFiles files{};
    data::defs_features::FeatureTable scenery{};
    app::MapFeatures features{files, scenery, {}, table, objects};
    uint32_t random_state = 7;

    app::TerrainLoadHooks hooks{};
    hooks.context = &host;
    hooks.read = CaseHost::read;
    hooks.release = CaseHost::release;
    hooks.palette = CaseHost::palette;
    hooks.grey = CaseHost::grey;
    hooks.sections = CaseHost::sections;
    hooks.feature_colours = {
        .context = &host,
        .palette = CaseHost::feature_slot,
        .shade = CaseHost::feature_slot,
        .blue = CaseHost::feature_slot,
        .alpha = CaseHost::feature_slot,
    };
    hooks.shroud_device = {
        .context = &host,
        .manager = CaseHost::manager,
        .lock = CaseHost::lock,
        .unlock = CaseHost::unlock,
        .query = CaseHost::query,
        .side_index = CaseHost::side_index,
    };

    OA_CHECK(app::load_match_terrain(mission, {}, features, pending, random_state, output, hooks));

    const KingdomsGame expected = expected_game(item);
    OA_CHECK(game.map_tiles_x == expected.map_tiles_x);
    OA_CHECK(game.map_tiles_y == expected.map_tiles_y);
    OA_CHECK(game.map_bits_x == expected.map_bits_x);
    OA_CHECK(game.map_bits_y == expected.map_bits_y);
    OA_CHECK(game.map_pixels_x == expected.map_pixels_x);
    OA_CHECK(game.map_pixels_y == expected.map_pixels_y);
    OA_CHECK(game.sea_level == expected.sea_level);
    OA_CHECK(game.min_wind == expected.min_wind);
    OA_CHECK(game.max_wind == expected.max_wind);
    OA_CHECK(game.gravity == expected.gravity);
    OA_CHECK(
        std::bit_cast<uint32_t>(game.tidal_strength) ==
        std::bit_cast<uint32_t>(expected.tidal_strength)
    );
    OA_CHECK(netgame::records::map_coordinate_bits(game.map_tiles_x) == expected.map_bits_x);
    OA_CHECK(netgame::records::map_coordinate_bits(game.map_tiles_y) == expected.map_bits_y);

    std::vector<MapSizeBitsCalled> recorded;
    int allocations = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const auto& call = map_size_bits_calls[item.first_call + i];
        switch (call.called) {
        case map_size_bits_calls_read:
        case map_size_bits_calls_palette:
        case map_size_bits_calls_colour:
        case map_size_bits_calls_terrain:
        case map_size_bits_calls_release:
            recorded.push_back(call.called);
            break;
        case map_size_bits_calls_allocate:
            if (allocations == 0)
                OA_CHECK(
                    static_cast<int64_t>(host.tile_count * sizeof(KingdomsGraphicCell)) ==
                    call.arguments[0].offset
                );
            else if (allocations == 1)
                OA_CHECK(
                    static_cast<int64_t>(host.cell_count * sizeof(oa::formats::tnt::TileAttr)) ==
                    call.arguments[0].offset
                );
            ++allocations;
            break;
        default:
            break;
        }
    }
    OA_CHECK(allocations == 2);
    OA_CHECK(host.observed == recorded);
}

} // namespace

int main() {
    for (const auto& item : map_size_bits_cases)
        check_case(item);
    return oa::test::check_exit_status();
}

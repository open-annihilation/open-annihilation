// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::KingdomsDrawHolder;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsTerrainTileSet;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set pktjnphyvj, 11 cases. Do not edit by hand.
enum RadarPicturesBuffer : int8_t { radar_pictures_radar, radar_pictures_match, radar_pictures_tiles, radar_pictures_mini, radar_pictures_large, radar_pictures_holder, radar_pictures_device, radar_pictures_table, radar_pictures_picture, radar_pictures_final, radar_pictures_mapped };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarPicturesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarPicturesCase {
    RadarPicturesRef self{};
    int32_t radar_width{};
    int32_t radar_height{};
    int32_t radar_tile_width{};
    int32_t radar_tile_height{};
    uint8_t radar_expanded{};
    uint32_t radar_mapped_texture{};
    uint32_t radar_final_texture{};
    uint32_t radar_final_surface{};
    uint32_t radar_mapped_surface{};
    uint32_t radar_picture_surface{};
    int32_t match_limit_x{};
    int32_t match_limit_y{};
    RadarPicturesRef match_large{};
    uint32_t match_effects{};
    uint32_t match_tile_pixels{};
    uint32_t tiles_palette{};
    uint16_t mini_width{};
    uint16_t mini_height{};
    uint16_t large_width{};
    uint16_t large_height{};
    uint32_t picture_pixels{};
    uint32_t final_pixels{};
    uint32_t mapped_pixels{};
    RadarPicturesRef game{};
    /// Index into radar_pictures_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_pictures_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarPicturesCase radar_pictures_cases[] = {
    {{radar_pictures_radar, 0}, 37, 16, 64, 32, 0u, 0u, 0u, 0u, 0u, 0u, 1024, 2048, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 0, 28, 0, 19},
    {{radar_pictures_radar, 0}, 37, 16, 64, 32, 1u, 41u, 42u, 2u, 3u, 1u, 1024, 2048, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 28, 31, 19, 24},
    {{radar_pictures_radar, 0}, 64, 64, 64, 64, 1u, 41u, 0u, 0u, 0u, 1u, 4096, 2048, {-1, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 59, 29, 43, 21},
    {{radar_pictures_radar, 0}, 41, 30, 36, 64, 0u, 0u, 42u, 0u, 0u, 0u, 1024, 1024, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 88, 28, 64, 20},
    {{radar_pictures_radar, 0}, 26, 19, 28, 11, 1u, 41u, 0u, 2u, 0u, 1u, 1024, 1024, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 116, 30, 84, 22},
    {{radar_pictures_radar, 0}, 16, 17, 17, 17, 1u, 0u, 0u, 0u, 0u, 0u, 1024, 1024, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 12u, 21u, 10u, 11u, 12u, {radar_pictures_match, 0}, 146, 28, 106, 19},
    {{radar_pictures_radar, 0}, 13, 17, 13, 17, 0u, 0u, 0u, 0u, 0u, 0u, 1024, 1024, {radar_pictures_large, 0}, 17u, 18u, 19u, 40u, 22u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 174, 28, 125, 19},
    {{radar_pictures_radar, 0}, 32, 40, 10, 10, 1u, 0u, 42u, 2u, 3u, 1u, 800, 1600, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 64u, 58u, 10u, 11u, 12u, {radar_pictures_match, 0}, 202, 31, 144, 23},
    {{radar_pictures_radar, 0}, 126, 126, 128, 128, 0u, 0u, 0u, 0u, 0u, 0u, 1280, 720, {radar_pictures_large, 0}, 17u, 18u, 19u, 128u, 128u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 233, 28, 167, 19},
    {{radar_pictures_radar, 0}, 41, 30, 32, 32, 1u, 0u, 0u, 0u, 0u, 0u, 800, 900, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 22u, 43u, 10u, 11u, 12u, {radar_pictures_match, 0}, 261, 28, 186, 19},
    {{radar_pictures_radar, 0}, 14, 14, 14, 14, 0u, 0u, 0u, 0u, 0u, 0u, 18, 18, {radar_pictures_large, 0}, 17u, 18u, 19u, 16u, 16u, 32u, 32u, 10u, 11u, 12u, {radar_pictures_match, 0}, 289, 28, 205, 19},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarPicturesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarPicturesChange radar_pictures_changes[] = {
    {radar_pictures_radar, 40, 0x0e},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x08},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x10},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x0e},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x08},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x10},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 87, 0x00},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 91, 0x00},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 95, 0x00},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x00},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x10},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x40},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x20},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 95, 0x00},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x05},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x1e},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x1e},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x03},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x13},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x13},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 87, 0x00},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 95, 0x00},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x03},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x09},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x11},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x00},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x05},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x0d},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x07},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x00},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x05},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x20},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x1d},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 87, 0x00},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 91, 0x00},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 95, 0x00},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x00},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x1c},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x7e},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x46},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x0d},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x0f},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x1e},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
    {radar_pictures_radar, 40, 0x00},
    {radar_pictures_radar, 41, 0x00},
    {radar_pictures_radar, 42, 0x00},
    {radar_pictures_radar, 43, 0x00},
    {radar_pictures_radar, 44, 0x00},
    {radar_pictures_radar, 45, 0x00},
    {radar_pictures_radar, 46, 0x00},
    {radar_pictures_radar, 47, 0x00},
    {radar_pictures_radar, 48, 0x0e},
    {radar_pictures_radar, 49, 0x00},
    {radar_pictures_radar, 50, 0x00},
    {radar_pictures_radar, 51, 0x00},
    {radar_pictures_radar, 52, 0x0e},
    {radar_pictures_radar, 53, 0x00},
    {radar_pictures_radar, 54, 0x00},
    {radar_pictures_radar, 55, 0x00},
    {radar_pictures_radar, 72, 0x01},
    {radar_pictures_radar, 79, 0x1b},
    {radar_pictures_radar, 83, 0x1d},
    {radar_pictures_radar, 88, 0xb8},
    {radar_pictures_radar, 89, 0x01},
    {radar_pictures_radar, 90, 0x38},
    {radar_pictures_radar, 92, 0xb9},
    {radar_pictures_radar, 93, 0x01},
    {radar_pictures_radar, 94, 0x38},
    {radar_pictures_radar, 96, 0xb7},
    {radar_pictures_radar, 97, 0x01},
    {radar_pictures_radar, 98, 0x38},
};
enum RadarPicturesCalled : uint8_t { radar_pictures_calls_holder, radar_pictures_calls_acquire, radar_pictures_calls_leave, radar_pictures_calls_mode, radar_pictures_calls_state, radar_pictures_calls_create, radar_pictures_calls_drop, radar_pictures_calls_allocate, radar_pictures_calls_free, radar_pictures_calls_fill, radar_pictures_calls_blit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarPicturesCall {
    RadarPicturesCalled called{};
    uint8_t argument_count{};
    RadarPicturesRef arguments[8]{};
    RadarPicturesRef result{};
};
inline constexpr RadarPicturesCall radar_pictures_calls[] = {
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 14}, {-1, 0}, {-1, 0}, {-1, 1072693248}, {-1, 0}, {-1, 1072693248}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 32}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 32}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 79}}, {-1, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 83}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 3}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 32}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_large, 0}, {-1, 14}, {-1, 0}, {-1, 0}, {-1, 1071644672}, {-1, 0}, {-1, 1071644672}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 32}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 32}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 79}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 64}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 64}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 64}, {-1, 64}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 0}, {-1, 16}, {-1, 0}, {-1, 1074790400}, {-1, 0}, {-1, 1074790400}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 64}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 64}, {-1, 64}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 83}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 1073610752}, {-1, 0}, {-1, 1073610752}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 36}, {-1, 64}, {-1, 18}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 36}, {-1, 64}, {-1, 18}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 79}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 26}, {-1, 19}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 26}, {-1, 19}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 26}, {-1, 19}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_large, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 1071841280}, {-1, 0}, {-1, 1071841280}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 28}, {-1, 11}, {-1, 18}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 28}, {-1, 11}, {-1, 18}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 17}, {-1, 17}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 17}, {-1, 17}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 17}, {-1, 17}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_large, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 1072168960}, {-1, 2045222522}, {-1, 1072293790}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 17}, {-1, 17}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 17}, {-1, 17}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 13}, {-1, 17}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 13}, {-1, 17}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 13}, {-1, 17}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 0}, {-1, 5}, {-1, 3435973837}, {-1, 1070910668}, {-1, 1171354717}, {-1, 1070882071}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 13}, {-1, 17}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 13}, {-1, 17}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_drop, 2, {{radar_pictures_device, 0}, {radar_pictures_radar, 83}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 3}}, {-1, 0}},
    {radar_pictures_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 32}, {-1, 40}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 32}, {-1, 40}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 32}, {-1, 40}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_large, 0}, {-1, 0}, {-1, 5}, {-1, 0}, {-1, 1071644672}, {-1, 0}, {-1, 1071644672}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 10}, {-1, 10}, {-1, 18}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 10}, {-1, 10}, {-1, 18}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 128}, {-1, 128}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 128}, {-1, 128}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 128}, {-1, 128}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 0}, {-1, 28}, {-1, 0}, {-1, 1072660480}, {-1, 3340530119}, {-1, 1072634993}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 128}, {-1, 128}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 128}, {-1, 128}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 41}, {-1, 30}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_large, 0}, {-1, 13}, {-1, 0}, {-1, 1561806289}, {-1, 1072025972}, {-1, 1298478485}, {-1, 1072059225}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 32}, {-1, 32}, {-1, 18}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 32}, {-1, 32}, {-1, 18}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 14}, {-1, 14}}, {radar_pictures_picture, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 14}, {-1, 14}}, {radar_pictures_final, 0}},
    {radar_pictures_calls_allocate, 3, {{-3, 0}, {-1, 14}, {-1, 14}}, {radar_pictures_mapped, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_picture, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_blit, 8, {{radar_pictures_picture, 0}, {radar_pictures_mini, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1072431104}, {-1, 0}, {-1, 1072431104}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_mapped, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_fill, 2, {{radar_pictures_final, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_acquire, 1, {{radar_pictures_holder, 0}}, {radar_pictures_device, 0}},
    {radar_pictures_calls_mode, 2, {{radar_pictures_device, 0}, {-1, 9}}, {-1, 0}},
    {radar_pictures_calls_state, 2, {{radar_pictures_device, 0}, {-1, 8}}, {-1, 0}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 14}, {-1, 14}, {-1, 12}, {-1, 19}}, {-1, 27}},
    {radar_pictures_calls_create, 6, {{radar_pictures_device, 0}, {-1, 6}, {-1, 14}, {-1, 14}, {-1, 11}, {-1, 17}}, {-1, 29}},
    {radar_pictures_calls_holder, 0, {}, {radar_pictures_holder, 0}},
    {radar_pictures_calls_leave, 1, {{radar_pictures_holder, 0}}, {-1, 0}},
};
// End of reference cases pktjnphyvj.
// clang-format on

/// A new surface and the two references naming its header and pixels.
struct Image {
    oa_ref32 header{};
    oa_ref32 pixels{};
    core::PictureSurface* block{};
    std::size_t bytes{};
    int colour{-1};

    /// Returns the start of the owned pixel plane.
    uint8_t* plane() const { return reinterpret_cast<uint8_t*>(block + 1); }

    /// Verifies the fill before the scaled draw or texture upload.
    void check_fill() const {
        OA_CHECK(colour >= 0);
        OA_CHECK(std::all_of(plane(), plane() + bytes, [&](uint8_t value) {
            return value == colour;
        }));
    }
};

/// The references naming the two map pictures' pixels, clear of the surfaces' own.
constexpr oa_ref32 mini_pixels_slot = 0xfffffff0u;
constexpr oa_ref32 large_pixels_slot = 0xfffffff1u;

/// Replays the renderer and picture store while the HUD builds its surfaces.
struct Store {
    std::span<const RadarPicturesCall> calls;
    KingdomsDrawHolder holder{};
    KingdomsTerrainTileSet tiles{};
    core::Picture mini{};
    core::Picture large{};
    std::vector<uint8_t> mini_pixels{};
    std::vector<uint8_t> large_pixels{};
    std::array<Image, 3> images{};
    std::size_t created{};
    hud::Radar* radar{};

    /// Takes the next recorded operation in order.
    RadarPicturesCall next(RadarPicturesCalled name) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == name);
        return call;
    }

    /// Checks the renderer instance on a device operation.
    RadarPicturesCall device(RadarPicturesCalled name, oa_ref32 backend) {
        auto call = next(name);
        OA_CHECK(
            backend == radar_pictures_device && call.arguments[0].buffer == radar_pictures_device
        );
        return call;
    }

    /// Supplies the named contiguous block, recording its header and plane separately.
    void* allocate(const char* label, std::size_t bytes) {
        const auto call = next(radar_pictures_calls_allocate);
        constexpr std::string_view labels[] = {"RADAR_PICTURE", "RADAR FINAL", "RADAR MAPPED"};
        OA_CHECK(call.arguments[0].buffer == -3 && label == labels[created]);
        OA_CHECK(call.result.buffer == radar_pictures_picture + static_cast<int>(created));
        const auto count =
            static_cast<std::size_t>(call.arguments[1].offset * call.arguments[2].offset);
        OA_CHECK(bytes == sizeof(core::PictureSurface) + count);
        OA_CHECK(radar->mapped_texture == 0 && radar->final_texture == 0);
        auto& item = images.at(created++);
        item.bytes = count;
        item.block = static_cast<core::PictureSurface*>(std::calloc(1, bytes));
        return item.block;
    }

    /// Resolves existing images for release and the live ones for drawing.
    core::PictureSurface& surface(oa_ref32 slot) {
        for (auto& item : images)
            if (slot == item.header)
                return *item.block;
        const auto call = next(radar_pictures_calls_free);
        OA_CHECK(call.arguments[0].offset == slot);
        auto* old =
            static_cast<core::PictureSurface*>(std::calloc(1, sizeof(core::PictureSurface)));
        old->flags = core::picture_surface_in_memory;
        return *old;
    }

    /// Provides the recorded texture bindings and holder calls.
    core::HandlerDrawHooks renderer() {
        core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.next(radar_pictures_calls_holder);
            OA_CHECK(call.result.buffer == radar_pictures_holder);
            return self.holder;
        };
        draw.acquire = [](void* context, KingdomsDrawHolder& object) -> oa_ref32 {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.next(radar_pictures_calls_acquire);
            OA_CHECK(&self.holder == &object && call.arguments[0].buffer == radar_pictures_holder);
            OA_CHECK(call.result.buffer == radar_pictures_device);
            return radar_pictures_device;
        };
        draw.leave = [](void* context, KingdomsDrawHolder& object) {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.next(radar_pictures_calls_leave);
            OA_CHECK(&self.holder == &object && call.arguments[0].buffer == radar_pictures_holder);
            if (self.created == 0) {
                OA_CHECK(
                    !self.radar->picture_surface && !self.radar->mapped_surface &&
                    !self.radar->final_surface
                );
            } else {
                OA_CHECK(self.radar->blink.mark == 1);
            }
        };
        draw.release_surface = [](void* context, oa_ref32 backend, oa_ref32& texture) {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.device(radar_pictures_calls_drop, backend);
            OA_CHECK(call.arguments[1].buffer == radar_pictures_radar);
            oa_ref32 expected{};
            std::memcpy(
                &expected,
                reinterpret_cast<uint8_t*>(self.radar) + call.arguments[1].offset,
                sizeof(expected)
            );
            OA_CHECK(texture == expected && texture != 0);
            texture = 0;
        };
        draw.set_state = [](void* context, oa_ref32 backend, int32_t state) {
            const auto call =
                static_cast<Store*>(context)->device(radar_pictures_calls_state, backend);
            OA_CHECK(call.arguments[1].offset == state);
        };
        return draw;
    }

    /// Supplies the image references, key, palette and scale checks.
    hud::RadarSetup setup() {
        hud::RadarSetup result{};
        result.draw = renderer();
        result.display.context = this;
        result.display.surface = [](void* context, oa_ref32 slot) -> core::PictureSurface& {
            return static_cast<Store*>(context)->surface(slot);
        };
        result.display.pixels.context = this;
        result.display.pixels.refer = [](void* context, const void* address) {
            auto& self = *static_cast<Store*>(context);
            if (address == self.mini_pixels.data())
                return self.mini.data;
            if (address == self.large_pixels.data())
                return self.large.data;
            auto& item = self.images.at(self.created - 1);
            OA_CHECK(address == item.block || address == item.plane());
            return address == item.block ? item.header : item.pixels;
        };
        result.display.pixels.resolve = [](void* context, oa_ref32 slot) {
            auto& self = *static_cast<Store*>(context);
            if (slot == self.mini.data)
                return self.mini_pixels.data();
            if (slot == self.large.data)
                return self.large_pixels.data();
            const auto call = self.next(radar_pictures_calls_fill);
            auto& item = self.images.at(
                static_cast<std::size_t>(call.arguments[0].buffer - radar_pictures_picture)
            );
            OA_CHECK(slot == item.pixels);
            item.colour = static_cast<int>(call.arguments[1].offset);
            return item.plane();
        };
        result.allocate = [](void* context, const char* label, std::size_t bytes) {
            return static_cast<Store*>(context)->allocate(label, bytes);
        };
        result.picture = [](void* context, oa_ref32 slot) -> const core::Picture& {
            auto& self = *static_cast<Store*>(context);
            OA_CHECK(slot == radar_pictures_mini || slot == radar_pictures_large);
            return slot == radar_pictures_mini ? self.mini : self.large;
        };
        result.tiles = [](void* context, oa_ref32 slot) -> const KingdomsTerrainTileSet& {
            OA_CHECK(slot == radar_pictures_tiles);
            return static_cast<Store*>(context)->tiles;
        };
        result.blit = [](void* context,
                         core::PictureSurface& target,
                         const core::Picture& source,
                         int32_t x,
                         int32_t y,
                         double sx,
                         double sy,
                         const core::PictureAccess& pixels) {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.next(radar_pictures_calls_blit);
            self.images[0].check_fill();
            OA_CHECK(&target == self.images[0].block && pixels.context == context);
            OA_CHECK(call.arguments[0].buffer == radar_pictures_picture);
            OA_CHECK(
                call.arguments[1].buffer ==
                (source.data == self.mini.data ? radar_pictures_mini : radar_pictures_large)
            );
            const auto& drawn = source.data == self.mini.data ? self.mini : self.large;
            OA_CHECK(std::memcmp(&source, &drawn, sizeof(source)) == 0);
            OA_CHECK(x == call.arguments[2].offset && y == call.arguments[3].offset);
            const auto bits = [&](int index) {
                return static_cast<uint64_t>(call.arguments[index].offset) |
                       (static_cast<uint64_t>(call.arguments[index + 1].offset) << 32);
            };
            OA_CHECK(std::bit_cast<uint64_t>(sx) == bits(4));
            OA_CHECK(std::bit_cast<uint64_t>(sy) == bits(6));
        };
        result.set_key = [](void* context, oa_ref32 backend, int32_t key) {
            const auto call =
                static_cast<Store*>(context)->device(radar_pictures_calls_mode, backend);
            OA_CHECK(call.arguments[1].offset == key);
        };
        result.texture = [](void* context,
                            oa_ref32 backend,
                            int32_t format,
                            int32_t width,
                            int32_t height,
                            oa_ref32 pixels,
                            oa_ref32 palette) {
            auto& self = *static_cast<Store*>(context);
            const auto call = self.device(radar_pictures_calls_create, backend);
            OA_CHECK(
                format == call.arguments[1].offset && width == call.arguments[2].offset &&
                height == call.arguments[3].offset && pixels == call.arguments[4].offset &&
                palette == call.arguments[5].offset
            );
            return static_cast<oa_ref32>(call.result.offset);
        };
        return result;
    }
};

/// Checks the surface and texture life cycle and the fitted map coordinates.
void run(const RadarPicturesCase& row) {
    KingdomsGame game{};
    game.screen_div_x = row.match_limit_x;
    game.screen_div_y = row.match_limit_y;
    game.minimap = radar_pictures_mini;
    game.full_screen_radar = row.match_large.buffer == radar_pictures_large
                                 ? static_cast<oa_ref32>(radar_pictures_large)
                                 : 0u;
    game.terrain_tile_set = radar_pictures_tiles;
    game.fx_pcx = row.match_effects;
    game.radar_tile_pixels = row.match_tile_pixels;
    hud::Radar radar{};
    std::fill_n(reinterpret_cast<uint8_t*>(&radar), sizeof(radar), 0x5a);
    radar.blink.panel.width = row.radar_width;
    radar.blink.panel.height = row.radar_height;
    radar.blink.panel.tile_width = row.radar_tile_width;
    radar.blink.panel.tile_height = row.radar_tile_height;
    radar.expanded = row.radar_expanded;
    radar.mapped_texture = row.radar_mapped_texture;
    radar.final_texture = row.radar_final_texture;
    radar.picture_surface = row.radar_picture_surface;
    radar.final_surface = row.radar_final_surface;
    radar.mapped_surface = row.radar_mapped_surface;
    auto expected = radar;
    for (auto change :
         std::span{radar_pictures_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == radar_pictures_radar && change.offset < sizeof(radar));
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    Store store{std::span{radar_pictures_calls}.subspan(row.first_call, row.call_count)};
    store.radar = &radar;
    store.tiles.palette = row.tiles_palette;
    store.mini.width = row.mini_width;
    store.mini.height = row.mini_height;
    store.large.width = row.large_width;
    store.large.height = row.large_height;
    const auto area = [](const core::Picture& picture) {
        return static_cast<std::size_t>(picture.width) * picture.height;
    };
    store.mini_pixels.resize(area(store.mini));
    store.large_pixels.resize(area(store.large));
    store.mini.data = mini_pixels_slot;
    store.large.data = large_pixels_slot;
    // The three returned buffers occupy consecutive aligned slots.
    OA_CHECK(expected.final_surface == expected.picture_surface + 256u);
    OA_CHECK(expected.mapped_surface == expected.final_surface + 256u);
    store.images[0] = {expected.picture_surface, row.picture_pixels};
    store.images[1] = {expected.final_surface, row.final_pixels};
    store.images[2] = {expected.mapped_surface, row.mapped_pixels};
    hud::render_size_radar_pictures(game, radar, store.setup());
    OA_CHECK(store.calls.empty() && store.created == 3);
    OA_CHECK(std::memcmp(&radar, &expected, sizeof(radar)) == 0);
    for (const auto& item : store.images) {
        item.check_fill();
        OA_CHECK(core::release_picture_surface(item.block));
    }
}
} // namespace

int main() {
    for (const auto& row : radar_pictures_cases)
        run(row);
    return oa::test::check_exit_status();
}

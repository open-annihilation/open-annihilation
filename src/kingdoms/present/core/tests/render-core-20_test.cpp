// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Picture masks, inclusive depth tests and clipped draws of raw pictures and their children.
#include "picture_cases.hpp"
#include "oa/kingdoms/present/core/render_core_20.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <iterator>

namespace {
using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
// Reference cases, generated: set mqwpqyrqnx, 4 cases. Do not edit by hand.
enum ClearPixelsBuffer : int8_t { clear_pixels_picture, clear_pixels_pixels, clear_pixels_mask };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearPixelsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearPixelsCase {
    const char* name{};
    ClearPixelsRef image{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    uint8_t picture_key{};
    ClearPixelsRef picture_data{};
    ClearPixelsRef picture_aux{};
    /// Index into clear_pixels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearPixelsCase clear_pixels_cases[] = {
    {"clear_pixels 1", {clear_pixels_picture, 0}, 4u, 3u, 7u, {clear_pixels_pixels, 0}, {clear_pixels_mask, 0}, 0, 8},
    {"clear_pixels 2", {clear_pixels_picture, 0}, 3u, 2u, 0u, {clear_pixels_pixels, 0}, {clear_pixels_mask, 0}, 8, 5},
    {"clear_pixels 3", {clear_pixels_picture, 0}, 0u, 3u, 7u, {clear_pixels_pixels, 0}, {clear_pixels_mask, 0}, 13, 0},
    {"clear_pixels 4", {clear_pixels_picture, 0}, 4u, 0u, 7u, {clear_pixels_pixels, 0}, {clear_pixels_mask, 0}, 13, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearPixelsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearPixelsChange clear_pixels_changes[] = {
    {clear_pixels_pixels, 2, 0x00},
    {clear_pixels_pixels, 3, 0x00},
    {clear_pixels_pixels, 4, 0x00},
    {clear_pixels_pixels, 6, 0x00},
    {clear_pixels_pixels, 7, 0x00},
    {clear_pixels_pixels, 8, 0x00},
    {clear_pixels_pixels, 9, 0x00},
    {clear_pixels_pixels, 11, 0x00},
    {clear_pixels_pixels, 0, 0x00},
    {clear_pixels_pixels, 2, 0x00},
    {clear_pixels_pixels, 3, 0x00},
    {clear_pixels_pixels, 4, 0x00},
    {clear_pixels_pixels, 5, 0x00},
};
// End of reference cases mqwpqyrqnx.
// Reference cases, generated: set rgwpvwrygt, 7 cases. Do not edit by hand.
enum BluePixelsBuffer : int8_t { blue_pixels_picture, blue_pixels_pixels, blue_pixels_mask, blue_pixels_display, blue_pixels_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BluePixelsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BluePixelsCase {
    const char* name{};
    BluePixelsRef image{};
    uint8_t limit{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    uint8_t picture_key{};
    BluePixelsRef picture_data{};
    BluePixelsRef picture_aux{};
    BluePixelsRef display_blue{};
    BluePixelsRef current{};
    /// Index into blue_pixels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BluePixelsCase blue_pixels_cases[] = {
    {"blue_pixels 1", {blue_pixels_picture, 0}, 3u, 4u, 3u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 0, 5},
    {"blue_pixels 2", {blue_pixels_picture, 0}, 0u, 4u, 3u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 5, 1},
    {"blue_pixels 3", {blue_pixels_picture, 0}, 255u, 4u, 3u, 0u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 6, 11},
    {"blue_pixels 4", {blue_pixels_picture, 0}, 254u, 3u, 2u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 17, 4},
    {"blue_pixels 5", {blue_pixels_picture, 0}, 3u, 0u, 3u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 21, 0},
    {"blue_pixels 6", {blue_pixels_picture, 0}, 3u, 4u, 0u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 21, 0},
    {"blue_pixels 7", {-1, 0}, 3u, 4u, 3u, 7u, {blue_pixels_pixels, 0}, {blue_pixels_mask, 0}, {blue_pixels_table, 0}, {blue_pixels_display, 0}, 21, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BluePixelsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BluePixelsChange blue_pixels_changes[] = {
    {blue_pixels_pixels, 1, 0xff},
    {blue_pixels_pixels, 2, 0x37},
    {blue_pixels_pixels, 4, 0x00},
    {blue_pixels_pixels, 6, 0xfc},
    {blue_pixels_pixels, 11, 0x9a},
    {blue_pixels_pixels, 6, 0xfc},
    {blue_pixels_pixels, 0, 0xf8},
    {blue_pixels_pixels, 2, 0x37},
    {blue_pixels_pixels, 3, 0xfe},
    {blue_pixels_pixels, 4, 0x00},
    {blue_pixels_pixels, 5, 0xf8},
    {blue_pixels_pixels, 6, 0xfc},
    {blue_pixels_pixels, 7, 0xf1},
    {blue_pixels_pixels, 8, 0xf4},
    {blue_pixels_pixels, 9, 0xf6},
    {blue_pixels_pixels, 10, 0xf8},
    {blue_pixels_pixels, 11, 0x9a},
    {blue_pixels_pixels, 1, 0xff},
    {blue_pixels_pixels, 2, 0x37},
    {blue_pixels_pixels, 3, 0xfe},
    {blue_pixels_pixels, 4, 0x00},
};
// End of reference cases rgwpvwrygt.
// Reference cases, generated: set whxmjtwzny, 30 cases. Do not edit by hand.
enum StretchBuffer : int8_t { stretch_surface, stretch_picture, stretch_out, stretch_pixels, stretch_children, stretch_first, stretch_second, stretch_display, stretch_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StretchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StretchCase {
    const char* name{};
    StretchRef target{};
    StretchRef image{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_lo{};
    uint32_t sx_hi{};
    uint32_t sy_lo{};
    uint32_t sy_hi{};
    int32_t surface_pitch{};
    StretchRef surface_data{};
    int32_t surface_clip[4]{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    int16_t picture_ox{};
    int16_t picture_oy{};
    uint8_t picture_key{};
    uint8_t picture_encoding{};
    uint8_t picture_count{};
    StretchRef picture_data{};
    StretchRef children_refs[2]{};
    StretchRef first_data{};
    StretchRef second_data{};
    StretchRef display_alpha{};
    StretchRef current{};
    /// Index into stretch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StretchCase stretch_cases[] = {
    {"raw indices", {stretch_surface, 0}, {stretch_picture, 0}, 0, 0, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 0, 9},
    {"signed hotspot", {stretch_surface, 0}, {stretch_picture, 0}, 0, 3, 0u, 1073217536u, 0u, 1072955392u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, -1, 2, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 9, 10},
    {"clipped start", {stretch_surface, 0}, {stretch_picture, 0}, -2, -3, 858993459u, 1073427251u, 0u, 1073872896u, 8, {stretch_out, 0}, {1, 1, 3, 2}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 19, 2},
    {"single pixel", {stretch_surface, 0}, {stretch_picture, 0}, 2, 2, 4123168604u, 1071602728u, 858993459u, 1071854387u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 1}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 21, 1},
    {"negative pitch", {stretch_surface, 0}, {stretch_picture, 0}, 3, 0, 0u, 1072168960u, 0u, 1073217536u, -8, {stretch_out, 40}, {0, 0, 5, 5}, 4u, 3u, 1, -1, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 22, 8},
    {"children", {stretch_surface, 0}, {stretch_picture, 0}, 2, 1, 0u, 1072955392u, 0u, 1073217536u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 2u, {stretch_children, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 30, 11},
    {"children unequal scales", {stretch_surface, 0}, {stretch_picture, 0}, 3, 2, 3435973837u, 1073532108u, 1717986918u, 1072064102u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 2u, {stretch_children, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 41, 4},
    {"single child", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 1u, {stretch_children, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 45, 4},
    {"key only", {stretch_surface, 0}, {stretch_picture, 0}, 0, 0, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 1u, 1u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 49, 0},
    {"cut both axes", {stretch_surface, 0}, {stretch_picture, 0}, -2, -1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 49, 2},
    {"last column", {stretch_surface, 0}, {stretch_picture, 0}, 5, 2, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 51, 2},
    {"last row", {stretch_surface, 0}, {stretch_picture, 0}, 1, 5, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 53, 3},
    {"off left", {stretch_surface, 0}, {stretch_picture, 0}, -4, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"off top", {stretch_surface, 0}, {stretch_picture, 0}, 1, -3, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"narrow", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 3951369912u, 1070512209u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"flat", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 1030792151u, 1070847754u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"negative width", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 3220176896u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"negative height", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 3220176896u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 0},
    {"wrapped origin", {stretch_surface, 0}, {stretch_picture, 0}, 2147483647, 1, 4194304u, 1104150528u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 2, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 56, 2},
    {"sign bit", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 32768u, 1u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 8}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 58, 4},
    {"clipped fractional start", {stretch_surface, 0}, {stretch_picture, 0}, -3, -2, 0u, 1073217536u, 0u, 1073479680u, 8, {stretch_out, 0}, {0, 0, 2, 1}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 62, 5},
    {"smaller than raw", {stretch_surface, 0}, {stretch_picture, 0}, 0, 0, 0u, 1072168960u, 2061584302u, 1072147988u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 67, 4},
    {"wrapped width", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 4194304u, 1104150528u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 71, 9},
    {"signed column step", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 65535u, 1u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 4}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 80, 5},
    {"signed row step", {stretch_surface, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 2u, 65535u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 4}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 85, 9},
    {"no target when narrow", {-1, 0}, {stretch_picture, 0}, 1, 1, 0u, 1069547520u, 0u, 1072693248u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 94, 0},
    {"no target when flat", {-1, 0}, {stretch_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1070596096u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 94, 0},
    {"no target when reversed", {-1, 0}, {stretch_picture, 0}, 1, 1, 0u, 3220176896u, 0u, 1073741824u, 8, {stretch_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {stretch_pixels, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 94, 0},
    {"no planes off right", {stretch_surface, 0}, {stretch_picture, 0}, 6, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {-1, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {-1, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 94, 0},
    {"no planes below", {stretch_surface, 0}, {stretch_picture, 0}, 1, 6, 0u, 1072693248u, 0u, 1072693248u, 8, {-1, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {-1, 0}, {{stretch_first, 0}, {stretch_second, 0}}, {stretch_pixels, 0}, {stretch_pixels, 6}, {stretch_table, 0}, {stretch_display, 0}, 94, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StretchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StretchChange stretch_changes[] = {
    {stretch_out, 1, 0x00},
    {stretch_out, 2, 0xc8},
    {stretch_out, 3, 0x01},
    {stretch_out, 8, 0xff},
    {stretch_out, 10, 0x03},
    {stretch_out, 11, 0x0e},
    {stretch_out, 16, 0x0b},
    {stretch_out, 17, 0x09},
    {stretch_out, 19, 0x65},
    {stretch_out, 11, 0x00},
    {stretch_out, 12, 0x00},
    {stretch_out, 13, 0xc8},
    {stretch_out, 17, 0xff},
    {stretch_out, 18, 0xff},
    {stretch_out, 21, 0x03},
    {stretch_out, 25, 0x0b},
    {stretch_out, 26, 0x0b},
    {stretch_out, 27, 0x09},
    {stretch_out, 28, 0x09},
    {stretch_out, 11, 0x03},
    {stretch_out, 19, 0x03},
    {stretch_out, 18, 0x00},
    {stretch_out, 11, 0x0b},
    {stretch_out, 12, 0x09},
    {stretch_out, 19, 0xff},
    {stretch_out, 21, 0x03},
    {stretch_out, 28, 0x00},
    {stretch_out, 29, 0xc8},
    {stretch_out, 36, 0x00},
    {stretch_out, 37, 0xc8},
    {stretch_out, 9, 0x0b},
    {stretch_out, 10, 0x9a},
    {stretch_out, 11, 0x90},
    {stretch_out, 12, 0xc8},
    {stretch_out, 17, 0x0b},
    {stretch_out, 18, 0x9a},
    {stretch_out, 19, 0x90},
    {stretch_out, 20, 0xc8},
    {stretch_out, 25, 0x59},
    {stretch_out, 26, 0x01},
    {stretch_out, 27, 0x1b},
    {stretch_out, 18, 0x0b},
    {stretch_out, 19, 0x0b},
    {stretch_out, 20, 0x9a},
    {stretch_out, 21, 0xb7},
    {stretch_out, 10, 0x00},
    {stretch_out, 11, 0xc8},
    {stretch_out, 17, 0x01},
    {stretch_out, 18, 0xff},
    {stretch_out, 1, 0x0e},
    {stretch_out, 9, 0x65},
    {stretch_out, 29, 0xff},
    {stretch_out, 37, 0x0b},
    {stretch_out, 42, 0x00},
    {stretch_out, 43, 0xc8},
    {stretch_out, 44, 0x01},
    {stretch_out, 16, 0xff},
    {stretch_out, 24, 0x0b},
    {stretch_out, 9, 0x0b},
    {stretch_out, 10, 0x0e},
    {stretch_out, 11, 0x03},
    {stretch_out, 13, 0xff},
    {stretch_out, 1, 0x03},
    {stretch_out, 2, 0x0e},
    {stretch_out, 8, 0x03},
    {stretch_out, 9, 0x03},
    {stretch_out, 10, 0x0e},
    {stretch_out, 1, 0x00},
    {stretch_out, 2, 0xc8},
    {stretch_out, 8, 0xff},
    {stretch_out, 10, 0x03},
    {stretch_out, 10, 0x00},
    {stretch_out, 11, 0xc8},
    {stretch_out, 12, 0x01},
    {stretch_out, 17, 0xff},
    {stretch_out, 19, 0x03},
    {stretch_out, 20, 0x0e},
    {stretch_out, 25, 0x0b},
    {stretch_out, 26, 0x09},
    {stretch_out, 28, 0x65},
    {stretch_out, 9, 0xff},
    {stretch_out, 10, 0x01},
    {stretch_out, 11, 0x01},
    {stretch_out, 12, 0x01},
    {stretch_out, 13, 0x01},
    {stretch_out, 9, 0xff},
    {stretch_out, 17, 0xc8},
    {stretch_out, 18, 0x01},
    {stretch_out, 25, 0xc8},
    {stretch_out, 26, 0x01},
    {stretch_out, 33, 0xc8},
    {stretch_out, 34, 0x01},
    {stretch_out, 41, 0xc8},
    {stretch_out, 42, 0x01},
};
// End of reference cases whxmjtwzny.
// Reference cases, generated: set rzzhhjpqhg, 30 cases. Do not edit by hand.
enum BlendBuffer : int8_t { blend_surface, blend_picture, blend_out, blend_pixels, blend_children, blend_first, blend_second, blend_display, blend_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlendRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BlendCase {
    const char* name{};
    BlendRef target{};
    BlendRef image{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_lo{};
    uint32_t sx_hi{};
    uint32_t sy_lo{};
    uint32_t sy_hi{};
    int32_t surface_pitch{};
    BlendRef surface_data{};
    int32_t surface_clip[4]{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    int16_t picture_ox{};
    int16_t picture_oy{};
    uint8_t picture_key{};
    uint8_t picture_encoding{};
    uint8_t picture_count{};
    BlendRef picture_data{};
    BlendRef children_refs[2]{};
    BlendRef first_data{};
    BlendRef second_data{};
    BlendRef display_alpha{};
    BlendRef current{};
    /// Index into blend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BlendCase blend_cases[] = {
    {"raw indices", {blend_surface, 0}, {blend_picture, 0}, 0, 0, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 0, 9},
    {"signed hotspot", {blend_surface, 0}, {blend_picture, 0}, 0, 3, 0u, 1073217536u, 0u, 1072955392u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, -1, 2, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 9, 10},
    {"clipped start", {blend_surface, 0}, {blend_picture, 0}, -2, -3, 858993459u, 1073427251u, 0u, 1073872896u, 8, {blend_out, 0}, {1, 1, 3, 2}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 19, 2},
    {"single pixel", {blend_surface, 0}, {blend_picture, 0}, 2, 2, 4123168604u, 1071602728u, 858993459u, 1071854387u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 1}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 21, 1},
    {"negative pitch", {blend_surface, 0}, {blend_picture, 0}, 3, 0, 0u, 1072168960u, 0u, 1073217536u, -8, {blend_out, 40}, {0, 0, 5, 5}, 4u, 3u, 1, -1, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 22, 8},
    {"children", {blend_surface, 0}, {blend_picture, 0}, 2, 1, 0u, 1072955392u, 0u, 1073217536u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 2u, {blend_children, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 30, 11},
    {"children unequal scales", {blend_surface, 0}, {blend_picture, 0}, 3, 2, 3435973837u, 1073532108u, 1717986918u, 1072064102u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 2u, {blend_children, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 41, 4},
    {"single child", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 1u, {blend_children, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 45, 4},
    {"key only", {blend_surface, 0}, {blend_picture, 0}, 0, 0, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 1u, 1u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 49, 0},
    {"cut both axes", {blend_surface, 0}, {blend_picture, 0}, -2, -1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 49, 3},
    {"last column", {blend_surface, 0}, {blend_picture, 0}, 5, 2, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 52, 2},
    {"last row", {blend_surface, 0}, {blend_picture, 0}, 1, 5, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 54, 3},
    {"off left", {blend_surface, 0}, {blend_picture, 0}, -4, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"off top", {blend_surface, 0}, {blend_picture, 0}, 1, -3, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"narrow", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 3951369912u, 1070512209u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"flat", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 1030792151u, 1070847754u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"negative width", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 3220176896u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"negative height", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 3220176896u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 0},
    {"wrapped origin", {blend_surface, 0}, {blend_picture, 0}, 2147483647, 1, 4194304u, 1104150528u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 2, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 57, 2},
    {"sign bit", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 32768u, 1u, 0, 0, 7u, 2u, 0u, {blend_pixels, 8}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 59, 4},
    {"clipped fractional start", {blend_surface, 0}, {blend_picture, 0}, -3, -2, 0u, 1073217536u, 0u, 1073479680u, 8, {blend_out, 0}, {0, 0, 2, 1}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 63, 6},
    {"smaller than raw", {blend_surface, 0}, {blend_picture, 0}, 0, 0, 0u, 1072168960u, 2061584302u, 1072147988u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 69, 4},
    {"wrapped width", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 4194304u, 1104150528u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 73, 9},
    {"signed column step", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 65535u, 1u, 0, 0, 7u, 2u, 0u, {blend_pixels, 4}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 82, 5},
    {"signed row step", {blend_surface, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 2u, 65535u, 0, 0, 7u, 2u, 0u, {blend_pixels, 4}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 87, 9},
    {"no target when narrow", {-1, 0}, {blend_picture, 0}, 1, 1, 0u, 1069547520u, 0u, 1072693248u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 96, 0},
    {"no target when flat", {-1, 0}, {blend_picture, 0}, 1, 1, 0u, 1072693248u, 0u, 1070596096u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 96, 0},
    {"no target when reversed", {-1, 0}, {blend_picture, 0}, 1, 1, 0u, 3220176896u, 0u, 1073741824u, 8, {blend_out, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {blend_pixels, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 96, 0},
    {"no planes off right", {blend_surface, 0}, {blend_picture, 0}, 6, 1, 0u, 1072693248u, 0u, 1072693248u, 8, {-1, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {-1, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 96, 0},
    {"no planes below", {blend_surface, 0}, {blend_picture, 0}, 1, 6, 0u, 1072693248u, 0u, 1072693248u, 8, {-1, 0}, {0, 0, 5, 5}, 4u, 3u, 0, 0, 7u, 2u, 0u, {-1, 0}, {{blend_first, 0}, {blend_second, 0}}, {blend_pixels, 0}, {blend_pixels, 6}, {blend_table, 0}, {blend_display, 0}, 96, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BlendChange blend_changes[] = {
    {blend_out, 1, 0x0f},
    {blend_out, 2, 0x30},
    {blend_out, 3, 0x3f},
    {blend_out, 8, 0xd7},
    {blend_out, 10, 0x0b},
    {blend_out, 11, 0x9a},
    {blend_out, 16, 0x73},
    {blend_out, 17, 0x59},
    {blend_out, 19, 0x05},
    {blend_out, 11, 0xe4},
    {blend_out, 12, 0xe4},
    {blend_out, 13, 0x0c},
    {blend_out, 17, 0xd7},
    {blend_out, 18, 0xd7},
    {blend_out, 21, 0x0b},
    {blend_out, 25, 0x73},
    {blend_out, 26, 0x73},
    {blend_out, 27, 0x59},
    {blend_out, 28, 0x59},
    {blend_out, 11, 0x0b},
    {blend_out, 19, 0x0b},
    {blend_out, 18, 0xe4},
    {blend_out, 11, 0x73},
    {blend_out, 12, 0x59},
    {blend_out, 19, 0xd7},
    {blend_out, 21, 0x0b},
    {blend_out, 28, 0xe4},
    {blend_out, 29, 0x0c},
    {blend_out, 36, 0xe4},
    {blend_out, 37, 0x0c},
    {blend_out, 9, 0x0b},
    {blend_out, 10, 0x9a},
    {blend_out, 11, 0xcc},
    {blend_out, 12, 0x0c},
    {blend_out, 17, 0x0b},
    {blend_out, 18, 0x9a},
    {blend_out, 19, 0xcc},
    {blend_out, 20, 0x0c},
    {blend_out, 25, 0x59},
    {blend_out, 26, 0xf1},
    {blend_out, 27, 0x03},
    {blend_out, 18, 0x0b},
    {blend_out, 19, 0x0b},
    {blend_out, 20, 0x9a},
    {blend_out, 21, 0xf3},
    {blend_out, 10, 0xe4},
    {blend_out, 11, 0x0c},
    {blend_out, 17, 0xf1},
    {blend_out, 18, 0xd7},
    {blend_out, 0, 0x3d},
    {blend_out, 1, 0xc5},
    {blend_out, 9, 0x05},
    {blend_out, 29, 0xd7},
    {blend_out, 37, 0x73},
    {blend_out, 42, 0xe4},
    {blend_out, 43, 0x0c},
    {blend_out, 44, 0xf1},
    {blend_out, 16, 0xd7},
    {blend_out, 24, 0x73},
    {blend_out, 9, 0x73},
    {blend_out, 10, 0x9a},
    {blend_out, 11, 0x0b},
    {blend_out, 13, 0xd7},
    {blend_out, 0, 0x3d},
    {blend_out, 1, 0x36},
    {blend_out, 2, 0xbe},
    {blend_out, 8, 0x0b},
    {blend_out, 9, 0x0b},
    {blend_out, 10, 0x9a},
    {blend_out, 1, 0x0f},
    {blend_out, 2, 0x30},
    {blend_out, 8, 0xd7},
    {blend_out, 10, 0x0b},
    {blend_out, 10, 0xe4},
    {blend_out, 11, 0x0c},
    {blend_out, 12, 0xf1},
    {blend_out, 17, 0xd7},
    {blend_out, 19, 0x0b},
    {blend_out, 20, 0x9a},
    {blend_out, 25, 0x73},
    {blend_out, 26, 0x59},
    {blend_out, 28, 0x05},
    {blend_out, 9, 0xd7},
    {blend_out, 10, 0xf1},
    {blend_out, 11, 0xf1},
    {blend_out, 12, 0xf1},
    {blend_out, 13, 0xf1},
    {blend_out, 9, 0xd7},
    {blend_out, 17, 0x0c},
    {blend_out, 18, 0xf1},
    {blend_out, 25, 0x0c},
    {blend_out, 26, 0xf1},
    {blend_out, 33, 0x0c},
    {blend_out, 34, 0xf1},
    {blend_out, 41, 0x0c},
    {blend_out, 42, 0xf1},
};
// End of reference cases rzzhhjpqhg.
// clang-format on

constexpr uint8_t ink[] = {7, 0, 200, 1, 255, 7, 3, 14, 11, 9, 7, 101};

/// Resolves a case's buffer number and displacement into a picture reference.
core::PictureReference reference(auto ref) {
    if (ref.buffer < 0)
        return static_cast<core::PictureReference>(ref.offset);
    return Buffers::reference(static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset));
}

/// Sets up the raw picture and the four guard bytes after its last row.
template <typename Case>
Buffers picture_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::Picture), 0);
    b.add(16, 0xcd);
    b.add(12, 0);
    auto& picture = b.record<core::Picture>(clear_pixels_picture);
    picture.width = c.picture_width;
    picture.height = c.picture_height;
    picture.key = c.picture_key;
    picture.data = reference(c.picture_data);
    picture.aux = reference(c.picture_aux);
    std::ranges::copy(ink, b.bytes[static_cast<size_t>(c.picture_data.buffer)].begin());
    return b;
}

/// Empty pictures have no planes to resolve.
core::PictureAccess pixel_access(Buffers& b, const auto& c) {
    return c.picture_width && c.picture_height ? access_for(b) : core::PictureAccess{};
}

/// Adds the depth plane and a blue table with distinct entries.
Buffers blue_buffers(const BluePixelsCase& c) {
    Buffers b = picture_buffers(c);
    b.bytes[blue_pixels_mask] = {2, 1, 3, 4, 2, 3, 0, 255, 254, 4, 3, 1};
    b.add(sizeof(core::CursorDisplay), 0);
    b.add(256, 0);
    b.record<core::CursorDisplay>(blue_pixels_display).blue = reference(c.display_blue);
    for (size_t i = 0; i < 256; ++i)
        b.bytes[blue_pixels_table][i] = static_cast<uint8_t>(255 - i);
    return b;
}

/// Builds the padded surface, picture, two overlapping children and asymmetric blend table.
template <typename Case>
Buffers draw_buffers(const Case& c) {
    Buffers b;
    b.add(sizeof(core::PictureSurface), 0);
    b.add(sizeof(core::Picture), 0);
    b.add(56, 0x45);
    b.add(24, 0);
    b.add(8, 0);
    b.add(sizeof(core::Picture), 0);
    b.add(sizeof(core::Picture), 0);
    b.add(sizeof(core::CursorDisplay), 0);
    b.add(65536, 0);

    auto& surface = b.record<core::PictureSurface>(stretch_surface);
    surface.pitch = c.surface_pitch;
    surface.pixels = reference(c.surface_data);
    const auto& clip = c.surface_clip;
    surface.clip = {clip[0], clip[1], clip[2], clip[3]};
    auto& picture = b.record<core::Picture>(static_cast<size_t>(c.image.buffer));
    picture.width = c.picture_width;
    picture.height = c.picture_height;
    picture.origin_x = c.picture_ox;
    picture.origin_y = c.picture_oy;
    picture.key = c.picture_key;
    picture.encoding = c.picture_encoding;
    picture.child_count = c.picture_count;
    picture.data = reference(c.picture_data);

    const uint8_t background[] = {3, 2, 1, 7, 5, 0, 200, 12};
    std::ranges::copy(background, b.bytes[stretch_out].begin());
    auto& pixels = b.bytes[static_cast<size_t>(c.first_data.buffer)];
    std::ranges::copy(ink, pixels.begin());
    const uint8_t tail[] = {4, 2, 6, 12, 13, 15, 8, 0, 11, 6, 200, 1};
    std::ranges::copy(tail, pixels.begin() + std::size(ink));
    b.put_ref(stretch_children, 0, c.children_refs[0]);
    b.put_ref(stretch_children, 4, c.children_refs[1]);
    auto& first = b.record<core::Picture>(static_cast<size_t>(c.children_refs[0].buffer));
    first = {3, 2, 0, 0, 7, 2, 0, 0, 0, reference(c.first_data), 0};
    auto& second = b.record<core::Picture>(static_cast<size_t>(c.children_refs[1].buffer));
    second = {3, 2, 1, 0, 7, 2, 0, 255, 0, reference(c.second_data), 0};
    auto& display = b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer));
    display.alpha = reference(c.display_alpha);
    fill_table(b, static_cast<size_t>(c.display_alpha.buffer), Table::alpha);
    return b;
}

/// Combines the two words of a scale factor without rounding it.
double scale(uint32_t lo, uint32_t hi) {
    return std::bit_cast<double>((uint64_t{hi} << 32) | lo);
}

/// Runs a picture draw, keeping both scale factors independent.
template <auto Draw, typename Case>
void draw(Buffers& b, const Case& c) {
    auto* target = c.target.buffer < 0
                       ? nullptr
                       : &b.record<core::PictureSurface>(static_cast<size_t>(c.target.buffer));
    const auto access = c.picture_data.buffer < 0 ? core::PictureAccess{} : access_for(b);
    Draw(
        target,
        b.record<core::Picture>(static_cast<size_t>(c.image.buffer)),
        c.x,
        c.y,
        scale(c.sx_lo, c.sx_hi),
        scale(c.sy_lo, c.sy_hi),
        access,
        b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer))
    );
}

// clang-format off
// Reference cases, generated: set rykjhhqgyv, 16 cases. Do not edit by hand.
enum ReduceColourBuffer : int8_t { reduce_colour_source, reduce_colour_target, reduce_colour_inplane, reduce_colour_outplane, reduce_colour_display, reduce_colour_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReduceColourRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReduceColourCase {
    const char* name{};
    ReduceColourRef source_ref{};
    ReduceColourRef target_ref{};
    uint16_t source_width{};
    uint16_t source_height{};
    uint8_t source_key{};
    ReduceColourRef source_data{};
    ReduceColourRef source_aux{};
    uint16_t target_width{};
    uint16_t target_height{};
    uint8_t target_key{};
    ReduceColourRef target_data{};
    ReduceColourRef target_aux{};
    uint8_t inplane_data[32]{};
    uint8_t outplane_data[8]{};
    ReduceColourRef display_alpha{};
    uint8_t table_rows[64]{};
    uint8_t table_pairs[4]{};
    ReduceColourRef active{};
    /// Index into reduce_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ReduceColourCase reduce_colour_cases[] = {
    {"key mask 0", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 0, 8},
    {"key mask 1", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 8, 8},
    {"key mask 2", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 16, 8},
    {"key mask 3", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 24, 8},
    {"key mask 4", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 32, 8},
    {"key mask 5", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 40, 8},
    {"key mask 6", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 48, 8},
    {"key mask 7", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 9u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 56, 8},
    {"key mask 8", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 64, 8},
    {"key mask 9", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 72, 8},
    {"key mask 10", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 80, 8},
    {"key mask 11", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 9u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 88, 8},
    {"key mask 12", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 96, 8},
    {"key mask 13", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 9u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 104, 8},
    {"key mask 14", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {9u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 112, 8},
    {"key mask 15", {reduce_colour_source, 0}, {reduce_colour_target, 0}, 8u, 4u, 9u, {reduce_colour_inplane, 0}, {reduce_colour_inplane, 0}, 4u, 2u, 7u, {reduce_colour_outplane, 0}, {reduce_colour_outplane, 0}, {1u, 2u, 2u, 9u, 9u, 9u, 9u, 9u, 3u, 4u, 1u, 2u, 3u, 4u, 9u, 9u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, {72u, 72u, 72u, 72u, 72u, 72u, 72u, 72u}, {reduce_colour_table, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u}, {8u, 9u, 10u, 11u}, {reduce_colour_display, 0}, 120, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReduceColourChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReduceColourChange reduce_colour_changes[] = {
    {reduce_colour_outplane, 0, 0x09},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x01},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x02},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x08},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x03},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x09},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x04},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x0a},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
    {reduce_colour_outplane, 0, 0x61},
    {reduce_colour_outplane, 1, 0x61},
    {reduce_colour_outplane, 2, 0x61},
    {reduce_colour_outplane, 3, 0x09},
    {reduce_colour_outplane, 4, 0x61},
    {reduce_colour_outplane, 5, 0x61},
    {reduce_colour_outplane, 6, 0x61},
    {reduce_colour_outplane, 7, 0x61},
};
// End of reference cases rykjhhqgyv.
// clang-format on

/// Compares the complete colour plane for all combinations of transparent samples.
void check_reduction() {
    for (auto c : reduce_colour_cases) {
        const core::PictureAccess pixels{&c, [](void* ptr, core::PictureReference ref) {
                                             auto& test = *static_cast<ReduceColourCase*>(ptr);
                                             return ref == reduce_colour_inplane
                                                        ? test.inplane_data
                                                        : test.outplane_data;
                                         }};
        core::Picture source{c.source_width, c.source_height};
        source.key = c.source_key;
        source.data = reduce_colour_inplane;
        core::Picture target{c.target_width, c.target_height};
        target.data = reduce_colour_outplane;
        auto expected = std::to_array(c.outplane_data);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = reduce_colour_changes[c.first_change + i];
            OA_CHECK(change.buffer == reduce_colour_outplane);
            expected.at(change.offset) = change.value;
        }
        std::array<uint8_t, 65536> alpha{};
        alpha.fill(0x61);
        std::copy_n(c.table_rows, 64, alpha.data());
        std::copy_n(c.table_pairs, 4, alpha.data() + 258);
        core::render_halve_picture(source, target, pixels, alpha);
        OA_CHECK(std::to_array(c.outplane_data) == expected);
    }
}
} // namespace

void check_render_core_20() {
    OA_CHECK(core::pending_render_core_20().empty());
    check_reduction();

    check_cases(
        "clear",
        clear_pixels_cases,
        clear_pixels_changes,
        picture_buffers<ClearPixelsCase>,
        [](Buffers& b, const ClearPixelsCase& c) {
            core::render_clear_nonkey_pixels(
                b.record<core::Picture>(static_cast<size_t>(c.image.buffer)), pixel_access(b, c)
            );
        }
    );
    check_cases(
        "blue",
        blue_pixels_cases,
        blue_pixels_changes,
        blue_buffers,
        [](Buffers& b, const BluePixelsCase& c) {
            auto* image = c.image.buffer < 0
                              ? nullptr
                              : &b.record<core::Picture>(static_cast<size_t>(c.image.buffer));
            core::render_remap_picture(
                image,
                c.limit,
                pixel_access(b, c),
                b.record<core::CursorDisplay>(static_cast<size_t>(c.current.buffer))
            );
        }
    );
    check_cases(
        "stretch",
        stretch_cases,
        stretch_changes,
        draw_buffers<StretchCase>,
        draw<core::render_stretch_keyed_sprite, StretchCase>
    );
    check_cases(
        "blend",
        blend_cases,
        blend_changes,
        draw_buffers<BlendCase>,
        draw<core::render_blit_picture_blended, BlendCase>
    );
}

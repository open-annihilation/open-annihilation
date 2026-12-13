// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's surfaces, clips, rectangle copies and display draw target
// through the shared drawing code (oa/present/drawing), against the game's
// own results.
#include "picture_cases.hpp"

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/display.hpp"
#include "oa/present/drawing/surface.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
// Reference cases, generated: set mpmpqmpzzq, 6 cases. Do not edit by hand.
enum TrimToClipBuffer : int8_t { trim_to_clip_src, trim_to_clip_dst, trim_to_clip_clip };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TrimToClipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TrimToClipCase {
    const char* name{};
    TrimToClipRef src_arg{};
    TrimToClipRef dst_arg{};
    TrimToClipRef clip_arg{};
    int32_t src_x1{};
    int32_t src_y1{};
    int32_t src_x2{};
    int32_t src_y2{};
    int32_t dst_x1{};
    int32_t dst_y1{};
    int32_t dst_x2{};
    int32_t dst_y2{};
    int32_t clip_x1{};
    int32_t clip_y1{};
    int32_t clip_x2{};
    int32_t clip_y2{};
    /// Index into trim_to_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr TrimToClipCase trim_to_clip_cases[] = {
    {"inside", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 0, 0, 9, 9, 5, 5, 14, 14, 0, 0, 639, 479, 0, 0},
    {"left and top out", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 0, 0, 9, 9, -3, -4, 6, 5, 0, 0, 639, 479, 0, 10},
    {"right and bottom out", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 0, 0, 9, 9, 635, 476, 644, 485, 0, 0, 639, 479, 10, 4},
    {"edges equal", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 2, 3, 11, 12, 10, 20, 19, 29, 10, 20, 19, 29, 14, 0},
    {"all four out", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 0, 0, 99, 99, -10, -20, 89, 79, 5, 6, 50, 60, 14, 14},
    {"wholly outside", {trim_to_clip_src, 0}, {trim_to_clip_dst, 0}, {trim_to_clip_clip, 0}, 0, 0, 9, 9, 700, 500, 709, 509, 0, 0, 639, 479, 28, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TrimToClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TrimToClipChange trim_to_clip_changes[] = {
    {trim_to_clip_src, 0, 0x03},
    {trim_to_clip_src, 4, 0x04},
    {trim_to_clip_dst, 0, 0x00},
    {trim_to_clip_dst, 1, 0x00},
    {trim_to_clip_dst, 2, 0x00},
    {trim_to_clip_dst, 3, 0x00},
    {trim_to_clip_dst, 4, 0x00},
    {trim_to_clip_dst, 5, 0x00},
    {trim_to_clip_dst, 6, 0x00},
    {trim_to_clip_dst, 7, 0x00},
    {trim_to_clip_src, 8, 0x04},
    {trim_to_clip_src, 12, 0x03},
    {trim_to_clip_dst, 8, 0x7f},
    {trim_to_clip_dst, 12, 0xdf},
    {trim_to_clip_src, 0, 0x0f},
    {trim_to_clip_src, 4, 0x1a},
    {trim_to_clip_src, 8, 0x3c},
    {trim_to_clip_src, 12, 0x50},
    {trim_to_clip_dst, 0, 0x05},
    {trim_to_clip_dst, 1, 0x00},
    {trim_to_clip_dst, 2, 0x00},
    {trim_to_clip_dst, 3, 0x00},
    {trim_to_clip_dst, 4, 0x06},
    {trim_to_clip_dst, 5, 0x00},
    {trim_to_clip_dst, 6, 0x00},
    {trim_to_clip_dst, 7, 0x00},
    {trim_to_clip_dst, 8, 0x32},
    {trim_to_clip_dst, 12, 0x3c},
    {trim_to_clip_src, 8, 0xc3},
    {trim_to_clip_src, 9, 0xff},
    {trim_to_clip_src, 10, 0xff},
    {trim_to_clip_src, 11, 0xff},
    {trim_to_clip_src, 12, 0xeb},
    {trim_to_clip_src, 13, 0xff},
    {trim_to_clip_src, 14, 0xff},
    {trim_to_clip_src, 15, 0xff},
    {trim_to_clip_dst, 8, 0x7f},
    {trim_to_clip_dst, 12, 0xdf},
};
// End of reference cases mpmpqmpzzq.
// clang-format on

// clang-format off
// Reference cases, generated: set vwjgrvhjyk, 10 cases. Do not edit by hand.
enum CopySurfaceClippedBuffer : int8_t { copy_surface_clipped_dst, copy_surface_clipped_src, copy_surface_clipped_dst_pixels, copy_surface_clipped_src_pixels };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopySurfaceClippedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CopySurfaceClippedCase {
    const char* name{};
    CopySurfaceClippedRef dst_arg{};
    CopySurfaceClippedRef src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    CopySurfaceClippedRef dst_pixels{};
    int32_t dst_after_pixels{};
    int32_t dst_before_origin{};
    int16_t dst_origin_x{};
    int16_t dst_origin_y{};
    int32_t dst_clip_x1{};
    int32_t dst_clip_y1{};
    int32_t dst_clip_x2{};
    int32_t dst_clip_y2{};
    uint32_t dst_flags{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    CopySurfaceClippedRef src_pixels{};
    int32_t src_after_pixels{};
    int32_t src_before_origin{};
    int16_t src_origin_x{};
    int16_t src_origin_y{};
    int32_t src_clip_x1{};
    int32_t src_clip_y1{};
    int32_t src_clip_x2{};
    int32_t src_clip_y2{};
    uint32_t src_flags{};
    /// Index into copy_surface_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CopySurfaceClippedCase copy_surface_clipped_cases[] = {
    {"inside", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 2, 1, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 0, 6},
    {"left out", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, -1, 0, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 6, 4},
    {"top out", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 1, -1, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 10, 3},
    {"right and bottom out", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 6, 5, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 13, 2},
    {"past right", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 8, 0, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 15, 0},
    {"past bottom", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 0, 6, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 15, 0},
    {"wholly left", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, -3, 0, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 15, 0},
    {"wholly above", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 0, -2, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 3, 2, 4, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 2, 1, 1u, 15, 0},
    {"dword rows", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 4, 1, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 4, 2, 5, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 3, 1, 1u, 15, 8},
    {"full width", {copy_surface_clipped_dst, 0}, {copy_surface_clipped_src, 0}, 0, 2, 8, 6, 8, {copy_surface_clipped_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 8, 3, 9, {copy_surface_clipped_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 2, 1u, 23, 24},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopySurfaceClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CopySurfaceClippedChange copy_surface_clipped_changes[] = {
    {copy_surface_clipped_dst_pixels, 10, 0x10},
    {copy_surface_clipped_dst_pixels, 11, 0x35},
    {copy_surface_clipped_dst_pixels, 12, 0x5a},
    {copy_surface_clipped_dst_pixels, 18, 0xa4},
    {copy_surface_clipped_dst_pixels, 19, 0xc9},
    {copy_surface_clipped_dst_pixels, 20, 0xee},
    {copy_surface_clipped_dst_pixels, 0, 0x35},
    {copy_surface_clipped_dst_pixels, 1, 0x5a},
    {copy_surface_clipped_dst_pixels, 8, 0xc9},
    {copy_surface_clipped_dst_pixels, 9, 0xee},
    {copy_surface_clipped_dst_pixels, 1, 0xa4},
    {copy_surface_clipped_dst_pixels, 2, 0xc9},
    {copy_surface_clipped_dst_pixels, 3, 0xee},
    {copy_surface_clipped_dst_pixels, 46, 0x10},
    {copy_surface_clipped_dst_pixels, 47, 0x35},
    {copy_surface_clipped_dst_pixels, 12, 0x10},
    {copy_surface_clipped_dst_pixels, 13, 0x35},
    {copy_surface_clipped_dst_pixels, 14, 0x5a},
    {copy_surface_clipped_dst_pixels, 15, 0x7f},
    {copy_surface_clipped_dst_pixels, 20, 0xc9},
    {copy_surface_clipped_dst_pixels, 21, 0xee},
    {copy_surface_clipped_dst_pixels, 22, 0x13},
    {copy_surface_clipped_dst_pixels, 23, 0x38},
    {copy_surface_clipped_dst_pixels, 16, 0x10},
    {copy_surface_clipped_dst_pixels, 17, 0x35},
    {copy_surface_clipped_dst_pixels, 18, 0x5a},
    {copy_surface_clipped_dst_pixels, 19, 0x7f},
    {copy_surface_clipped_dst_pixels, 20, 0xa4},
    {copy_surface_clipped_dst_pixels, 21, 0xc9},
    {copy_surface_clipped_dst_pixels, 22, 0xee},
    {copy_surface_clipped_dst_pixels, 23, 0x13},
    {copy_surface_clipped_dst_pixels, 24, 0x5d},
    {copy_surface_clipped_dst_pixels, 25, 0x82},
    {copy_surface_clipped_dst_pixels, 26, 0xa7},
    {copy_surface_clipped_dst_pixels, 27, 0xcc},
    {copy_surface_clipped_dst_pixels, 28, 0xf1},
    {copy_surface_clipped_dst_pixels, 29, 0x16},
    {copy_surface_clipped_dst_pixels, 30, 0x3b},
    {copy_surface_clipped_dst_pixels, 31, 0x60},
    {copy_surface_clipped_dst_pixels, 32, 0xaa},
    {copy_surface_clipped_dst_pixels, 33, 0xcf},
    {copy_surface_clipped_dst_pixels, 34, 0xf4},
    {copy_surface_clipped_dst_pixels, 35, 0x19},
    {copy_surface_clipped_dst_pixels, 36, 0x3e},
    {copy_surface_clipped_dst_pixels, 37, 0x63},
    {copy_surface_clipped_dst_pixels, 38, 0x88},
    {copy_surface_clipped_dst_pixels, 39, 0xad},
};
// End of reference cases vwjgrvhjyk.
// clang-format on

// clang-format off
// Reference cases, generated: set zgrwnnpsqv, 5 cases. Do not edit by hand.
enum BlitRectBuffer : int8_t { blit_rect_dst, blit_rect_src, blit_rect_src_rect, blit_rect_dst_pos, blit_rect_dst_pixels, blit_rect_src_pixels };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlitRectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BlitRectCase {
    const char* name{};
    BlitRectRef dst_arg{};
    BlitRectRef src_arg{};
    BlitRectRef src_rect_arg{};
    BlitRectRef dst_pos_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    BlitRectRef dst_pixels{};
    int32_t dst_after_pixels{};
    int32_t dst_before_origin{};
    int16_t dst_origin_x{};
    int16_t dst_origin_y{};
    int32_t dst_clip_x1{};
    int32_t dst_clip_y1{};
    int32_t dst_clip_x2{};
    int32_t dst_clip_y2{};
    uint32_t dst_flags{};
    int32_t src_width{};
    int32_t src_height{};
    int32_t src_pitch{};
    BlitRectRef src_pixels{};
    int32_t src_after_pixels{};
    int32_t src_before_origin{};
    int16_t src_origin_x{};
    int16_t src_origin_y{};
    int32_t src_clip_x1{};
    int32_t src_clip_y1{};
    int32_t src_clip_x2{};
    int32_t src_clip_y2{};
    uint32_t src_flags{};
    int32_t src_rect_x1{};
    int32_t src_rect_y1{};
    int32_t src_rect_x2{};
    int32_t src_rect_y2{};
    int32_t dst_pos_x1{};
    int32_t dst_pos_y1{};
    int32_t dst_pos_x2{};
    int32_t dst_pos_y2{};
    /// Index into blit_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BlitRectCase blit_rect_cases[] = {
    {"one pixel", {blit_rect_dst, 0}, {blit_rect_src, 0}, {blit_rect_src_rect, 0}, {blit_rect_dst_pos, 0}, 8, 6, 8, {blit_rect_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 5, 4, 6, {blit_rect_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 4, 3, 1u, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1},
    {"odd width", {blit_rect_dst, 0}, {blit_rect_src, 0}, {blit_rect_src_rect, 0}, {blit_rect_dst_pos, 0}, 8, 6, 8, {blit_rect_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 5, 4, 6, {blit_rect_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 4, 3, 1u, 0, 0, 2, 1, 4, 3, 0, 0, 1, 6},
    {"even width", {blit_rect_dst, 0}, {blit_rect_src, 0}, {blit_rect_src_rect, 0}, {blit_rect_dst_pos, 0}, 8, 6, 8, {blit_rect_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 5, 4, 6, {blit_rect_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 4, 3, 1u, 1, 0, 2, 2, 5, 1, 0, 0, 7, 6},
    {"dword width", {blit_rect_dst, 0}, {blit_rect_src, 0}, {blit_rect_src_rect, 0}, {blit_rect_dst_pos, 0}, 8, 6, 8, {blit_rect_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 5, 4, 6, {blit_rect_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 4, 3, 1u, 0, 1, 3, 2, 2, 4, 0, 0, 13, 8},
    {"whole source", {blit_rect_dst, 0}, {blit_rect_src, 0}, {blit_rect_src_rect, 0}, {blit_rect_dst_pos, 0}, 8, 6, 8, {blit_rect_dst_pixels, 0}, 10000, -1, 0, 0, 0, 0, 7, 5, 1u, 5, 4, 6, {blit_rect_src_pixels, 0}, 10000, -1, 0, 0, 0, 0, 4, 3, 1u, 0, 0, 4, 3, 3, 2, 0, 0, 21, 20},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlitRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BlitRectChange blit_rect_changes[] = {
    {blit_rect_dst_pixels, 0, 0x1e},
    {blit_rect_dst_pixels, 28, 0x1b},
    {blit_rect_dst_pixels, 29, 0x40},
    {blit_rect_dst_pixels, 30, 0x65},
    {blit_rect_dst_pixels, 36, 0xf9},
    {blit_rect_dst_pixels, 37, 0x1e},
    {blit_rect_dst_pixels, 38, 0x43},
    {blit_rect_dst_pixels, 13, 0x40},
    {blit_rect_dst_pixels, 14, 0x65},
    {blit_rect_dst_pixels, 21, 0x1e},
    {blit_rect_dst_pixels, 22, 0x43},
    {blit_rect_dst_pixels, 29, 0xfc},
    {blit_rect_dst_pixels, 30, 0x21},
    {blit_rect_dst_pixels, 34, 0xf9},
    {blit_rect_dst_pixels, 35, 0x1e},
    {blit_rect_dst_pixels, 36, 0x43},
    {blit_rect_dst_pixels, 37, 0x68},
    {blit_rect_dst_pixels, 42, 0xd7},
    {blit_rect_dst_pixels, 43, 0xfc},
    {blit_rect_dst_pixels, 44, 0x21},
    {blit_rect_dst_pixels, 45, 0x46},
    {blit_rect_dst_pixels, 19, 0x1b},
    {blit_rect_dst_pixels, 20, 0x40},
    {blit_rect_dst_pixels, 21, 0x65},
    {blit_rect_dst_pixels, 22, 0x8a},
    {blit_rect_dst_pixels, 23, 0xaf},
    {blit_rect_dst_pixels, 27, 0xf9},
    {blit_rect_dst_pixels, 28, 0x1e},
    {blit_rect_dst_pixels, 29, 0x43},
    {blit_rect_dst_pixels, 30, 0x68},
    {blit_rect_dst_pixels, 31, 0x8d},
    {blit_rect_dst_pixels, 35, 0xd7},
    {blit_rect_dst_pixels, 36, 0xfc},
    {blit_rect_dst_pixels, 37, 0x21},
    {blit_rect_dst_pixels, 38, 0x46},
    {blit_rect_dst_pixels, 39, 0x6b},
    {blit_rect_dst_pixels, 43, 0xb5},
    {blit_rect_dst_pixels, 44, 0xda},
    {blit_rect_dst_pixels, 45, 0xff},
    {blit_rect_dst_pixels, 46, 0x24},
    {blit_rect_dst_pixels, 47, 0x49},
};
// End of reference cases zgrwnnpsqv.
// clang-format on

// clang-format off
// Reference cases, generated: set pkknykphwr, 3 cases. Do not edit by hand.
enum InitSurfaceBuffer : int8_t { init_surface_surface, init_surface_plane };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitSurfaceCase {
    const char* name{};
    InitSurfaceRef surface_arg{};
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    InitSurfaceRef pixels{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    InitSurfaceRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    /// Index into init_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr InitSurfaceCase init_surface_cases[] = {
    {"small", {init_surface_surface, 0}, 6, 5, 8, {init_surface_plane, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 9, -4, 77, 1515870810, 1515870810, 1515870810, 0u, 0, 41},
    {"flags kept", {init_surface_surface, 0}, 3, 2, 4, {init_surface_plane, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 9, -4, 77, 1515870810, 1515870810, 1515870810, 4294967286u, 41, 41},
    {"flag bits cleared", {init_surface_surface, 0}, 320, 200, 320, {init_surface_plane, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 9, -4, 77, 1515870810, 1515870810, 1515870810, 3u, 82, 41},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr InitSurfaceChange init_surface_changes[] = {
    {init_surface_surface, 0, 0x06},
    {init_surface_surface, 1, 0x00},
    {init_surface_surface, 2, 0x00},
    {init_surface_surface, 3, 0x00},
    {init_surface_surface, 4, 0x05},
    {init_surface_surface, 5, 0x00},
    {init_surface_surface, 6, 0x00},
    {init_surface_surface, 7, 0x00},
    {init_surface_surface, 8, 0x08},
    {init_surface_surface, 9, 0x00},
    {init_surface_surface, 10, 0x00},
    {init_surface_surface, 11, 0x00},
    {init_surface_surface, 12, 0x00},
    {init_surface_surface, 13, 0x11},
    {init_surface_surface, 14, 0x00},
    {init_surface_surface, 15, 0x38},
    {init_surface_surface, 16, 0x10},
    {init_surface_surface, 17, 0x27},
    {init_surface_surface, 18, 0x00},
    {init_surface_surface, 19, 0x00},
    {init_surface_surface, 20, 0xff},
    {init_surface_surface, 21, 0xff},
    {init_surface_surface, 22, 0xff},
    {init_surface_surface, 23, 0xff},
    {init_surface_surface, 24, 0x00},
    {init_surface_surface, 26, 0x00},
    {init_surface_surface, 27, 0x00},
    {init_surface_surface, 28, 0x00},
    {init_surface_surface, 32, 0x00},
    {init_surface_surface, 33, 0x00},
    {init_surface_surface, 34, 0x00},
    {init_surface_surface, 35, 0x00},
    {init_surface_surface, 36, 0x05},
    {init_surface_surface, 37, 0x00},
    {init_surface_surface, 38, 0x00},
    {init_surface_surface, 39, 0x00},
    {init_surface_surface, 40, 0x04},
    {init_surface_surface, 41, 0x00},
    {init_surface_surface, 42, 0x00},
    {init_surface_surface, 43, 0x00},
    {init_surface_surface, 44, 0x01},
    {init_surface_surface, 0, 0x03},
    {init_surface_surface, 1, 0x00},
    {init_surface_surface, 2, 0x00},
    {init_surface_surface, 3, 0x00},
    {init_surface_surface, 4, 0x02},
    {init_surface_surface, 5, 0x00},
    {init_surface_surface, 6, 0x00},
    {init_surface_surface, 7, 0x00},
    {init_surface_surface, 8, 0x04},
    {init_surface_surface, 9, 0x00},
    {init_surface_surface, 10, 0x00},
    {init_surface_surface, 11, 0x00},
    {init_surface_surface, 12, 0x00},
    {init_surface_surface, 13, 0x11},
    {init_surface_surface, 14, 0x00},
    {init_surface_surface, 15, 0x38},
    {init_surface_surface, 16, 0x10},
    {init_surface_surface, 17, 0x27},
    {init_surface_surface, 18, 0x00},
    {init_surface_surface, 19, 0x00},
    {init_surface_surface, 20, 0xff},
    {init_surface_surface, 21, 0xff},
    {init_surface_surface, 22, 0xff},
    {init_surface_surface, 23, 0xff},
    {init_surface_surface, 24, 0x00},
    {init_surface_surface, 26, 0x00},
    {init_surface_surface, 27, 0x00},
    {init_surface_surface, 28, 0x00},
    {init_surface_surface, 32, 0x00},
    {init_surface_surface, 33, 0x00},
    {init_surface_surface, 34, 0x00},
    {init_surface_surface, 35, 0x00},
    {init_surface_surface, 36, 0x02},
    {init_surface_surface, 37, 0x00},
    {init_surface_surface, 38, 0x00},
    {init_surface_surface, 39, 0x00},
    {init_surface_surface, 40, 0x01},
    {init_surface_surface, 41, 0x00},
    {init_surface_surface, 42, 0x00},
    {init_surface_surface, 43, 0x00},
    {init_surface_surface, 44, 0xf5},
    {init_surface_surface, 0, 0x40},
    {init_surface_surface, 1, 0x01},
    {init_surface_surface, 2, 0x00},
    {init_surface_surface, 3, 0x00},
    {init_surface_surface, 4, 0xc8},
    {init_surface_surface, 5, 0x00},
    {init_surface_surface, 6, 0x00},
    {init_surface_surface, 7, 0x00},
    {init_surface_surface, 8, 0x40},
    {init_surface_surface, 9, 0x01},
    {init_surface_surface, 10, 0x00},
    {init_surface_surface, 11, 0x00},
    {init_surface_surface, 12, 0x00},
    {init_surface_surface, 13, 0x11},
    {init_surface_surface, 14, 0x00},
    {init_surface_surface, 15, 0x38},
    {init_surface_surface, 16, 0x10},
    {init_surface_surface, 17, 0x27},
    {init_surface_surface, 18, 0x00},
    {init_surface_surface, 19, 0x00},
    {init_surface_surface, 20, 0xff},
    {init_surface_surface, 21, 0xff},
    {init_surface_surface, 22, 0xff},
    {init_surface_surface, 23, 0xff},
    {init_surface_surface, 24, 0x00},
    {init_surface_surface, 26, 0x00},
    {init_surface_surface, 27, 0x00},
    {init_surface_surface, 28, 0x00},
    {init_surface_surface, 32, 0x00},
    {init_surface_surface, 33, 0x00},
    {init_surface_surface, 34, 0x00},
    {init_surface_surface, 35, 0x00},
    {init_surface_surface, 36, 0x3f},
    {init_surface_surface, 37, 0x01},
    {init_surface_surface, 38, 0x00},
    {init_surface_surface, 39, 0x00},
    {init_surface_surface, 40, 0xc7},
    {init_surface_surface, 41, 0x00},
    {init_surface_surface, 42, 0x00},
    {init_surface_surface, 43, 0x00},
    {init_surface_surface, 44, 0x01},
};
// End of reference cases pkknykphwr.
// clang-format on

// clang-format off
// Reference cases, generated: set xpgkxxkyjp, 3 cases. Do not edit by hand.
enum SurfaceFromSpriteBuffer : int8_t { surface_from_sprite_surface, surface_from_sprite_sprite, surface_from_sprite_pixels };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SurfaceFromSpriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SurfaceFromSpriteCase {
    const char* name{};
    SurfaceFromSpriteRef surface_arg{};
    SurfaceFromSpriteRef sprite_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    SurfaceFromSpriteRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    SurfaceFromSpriteRef sprite_data{};
    SurfaceFromSpriteRef sprite_aux{};
    /// Index into surface_from_sprite_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SurfaceFromSpriteCase surface_from_sprite_cases[] = {
    {"small", {surface_from_sprite_surface, 0}, {surface_from_sprite_sprite, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 0u, 7u, 3u, 2, -1, 9u, 0u, 0u, 0u, {surface_from_sprite_pixels, 0}, {-1, 0}, 0, 45},
    {"hotspot negative", {surface_from_sprite_surface, 0}, {surface_from_sprite_sprite, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 2u, 4u, 9u, -5, 6, 9u, 0u, 0u, 0u, {surface_from_sprite_pixels, 0}, {-1, 0}, 45, 45},
    {"flags kept", {surface_from_sprite_surface, 0}, {surface_from_sprite_sprite, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 4294967284u, 1u, 1u, 0, 0, 9u, 0u, 0u, 0u, {surface_from_sprite_pixels, 0}, {-1, 0}, 90, 45},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SurfaceFromSpriteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SurfaceFromSpriteChange surface_from_sprite_changes[] = {
    {surface_from_sprite_surface, 0, 0x07},
    {surface_from_sprite_surface, 1, 0x00},
    {surface_from_sprite_surface, 2, 0x00},
    {surface_from_sprite_surface, 3, 0x00},
    {surface_from_sprite_surface, 4, 0x03},
    {surface_from_sprite_surface, 5, 0x00},
    {surface_from_sprite_surface, 6, 0x00},
    {surface_from_sprite_surface, 7, 0x00},
    {surface_from_sprite_surface, 8, 0x07},
    {surface_from_sprite_surface, 9, 0x00},
    {surface_from_sprite_surface, 10, 0x00},
    {surface_from_sprite_surface, 11, 0x00},
    {surface_from_sprite_surface, 12, 0x00},
    {surface_from_sprite_surface, 13, 0x12},
    {surface_from_sprite_surface, 14, 0x00},
    {surface_from_sprite_surface, 15, 0x38},
    {surface_from_sprite_surface, 16, 0x10},
    {surface_from_sprite_surface, 17, 0x27},
    {surface_from_sprite_surface, 18, 0x00},
    {surface_from_sprite_surface, 19, 0x00},
    {surface_from_sprite_surface, 20, 0xff},
    {surface_from_sprite_surface, 21, 0xff},
    {surface_from_sprite_surface, 22, 0xff},
    {surface_from_sprite_surface, 23, 0xff},
    {surface_from_sprite_surface, 24, 0x02},
    {surface_from_sprite_surface, 25, 0x00},
    {surface_from_sprite_surface, 26, 0xff},
    {surface_from_sprite_surface, 27, 0xff},
    {surface_from_sprite_surface, 28, 0x00},
    {surface_from_sprite_surface, 29, 0x00},
    {surface_from_sprite_surface, 30, 0x00},
    {surface_from_sprite_surface, 31, 0x00},
    {surface_from_sprite_surface, 32, 0x00},
    {surface_from_sprite_surface, 33, 0x00},
    {surface_from_sprite_surface, 34, 0x00},
    {surface_from_sprite_surface, 35, 0x00},
    {surface_from_sprite_surface, 36, 0x06},
    {surface_from_sprite_surface, 37, 0x00},
    {surface_from_sprite_surface, 38, 0x00},
    {surface_from_sprite_surface, 39, 0x00},
    {surface_from_sprite_surface, 40, 0x02},
    {surface_from_sprite_surface, 41, 0x00},
    {surface_from_sprite_surface, 42, 0x00},
    {surface_from_sprite_surface, 43, 0x00},
    {surface_from_sprite_surface, 44, 0x01},
    {surface_from_sprite_surface, 0, 0x04},
    {surface_from_sprite_surface, 1, 0x00},
    {surface_from_sprite_surface, 2, 0x00},
    {surface_from_sprite_surface, 3, 0x00},
    {surface_from_sprite_surface, 4, 0x09},
    {surface_from_sprite_surface, 5, 0x00},
    {surface_from_sprite_surface, 6, 0x00},
    {surface_from_sprite_surface, 7, 0x00},
    {surface_from_sprite_surface, 8, 0x04},
    {surface_from_sprite_surface, 9, 0x00},
    {surface_from_sprite_surface, 10, 0x00},
    {surface_from_sprite_surface, 11, 0x00},
    {surface_from_sprite_surface, 12, 0x00},
    {surface_from_sprite_surface, 13, 0x12},
    {surface_from_sprite_surface, 14, 0x00},
    {surface_from_sprite_surface, 15, 0x38},
    {surface_from_sprite_surface, 16, 0x10},
    {surface_from_sprite_surface, 17, 0x27},
    {surface_from_sprite_surface, 18, 0x00},
    {surface_from_sprite_surface, 19, 0x00},
    {surface_from_sprite_surface, 20, 0xff},
    {surface_from_sprite_surface, 21, 0xff},
    {surface_from_sprite_surface, 22, 0xff},
    {surface_from_sprite_surface, 23, 0xff},
    {surface_from_sprite_surface, 24, 0xfb},
    {surface_from_sprite_surface, 25, 0xff},
    {surface_from_sprite_surface, 26, 0x06},
    {surface_from_sprite_surface, 27, 0x00},
    {surface_from_sprite_surface, 28, 0x00},
    {surface_from_sprite_surface, 29, 0x00},
    {surface_from_sprite_surface, 30, 0x00},
    {surface_from_sprite_surface, 31, 0x00},
    {surface_from_sprite_surface, 32, 0x00},
    {surface_from_sprite_surface, 33, 0x00},
    {surface_from_sprite_surface, 34, 0x00},
    {surface_from_sprite_surface, 35, 0x00},
    {surface_from_sprite_surface, 36, 0x03},
    {surface_from_sprite_surface, 37, 0x00},
    {surface_from_sprite_surface, 38, 0x00},
    {surface_from_sprite_surface, 39, 0x00},
    {surface_from_sprite_surface, 40, 0x08},
    {surface_from_sprite_surface, 41, 0x00},
    {surface_from_sprite_surface, 42, 0x00},
    {surface_from_sprite_surface, 43, 0x00},
    {surface_from_sprite_surface, 44, 0x01},
    {surface_from_sprite_surface, 0, 0x01},
    {surface_from_sprite_surface, 1, 0x00},
    {surface_from_sprite_surface, 2, 0x00},
    {surface_from_sprite_surface, 3, 0x00},
    {surface_from_sprite_surface, 4, 0x01},
    {surface_from_sprite_surface, 5, 0x00},
    {surface_from_sprite_surface, 6, 0x00},
    {surface_from_sprite_surface, 7, 0x00},
    {surface_from_sprite_surface, 8, 0x01},
    {surface_from_sprite_surface, 9, 0x00},
    {surface_from_sprite_surface, 10, 0x00},
    {surface_from_sprite_surface, 11, 0x00},
    {surface_from_sprite_surface, 12, 0x00},
    {surface_from_sprite_surface, 13, 0x12},
    {surface_from_sprite_surface, 14, 0x00},
    {surface_from_sprite_surface, 15, 0x38},
    {surface_from_sprite_surface, 16, 0x10},
    {surface_from_sprite_surface, 17, 0x27},
    {surface_from_sprite_surface, 18, 0x00},
    {surface_from_sprite_surface, 19, 0x00},
    {surface_from_sprite_surface, 20, 0xff},
    {surface_from_sprite_surface, 21, 0xff},
    {surface_from_sprite_surface, 22, 0xff},
    {surface_from_sprite_surface, 23, 0xff},
    {surface_from_sprite_surface, 24, 0x00},
    {surface_from_sprite_surface, 25, 0x00},
    {surface_from_sprite_surface, 26, 0x00},
    {surface_from_sprite_surface, 27, 0x00},
    {surface_from_sprite_surface, 28, 0x00},
    {surface_from_sprite_surface, 29, 0x00},
    {surface_from_sprite_surface, 30, 0x00},
    {surface_from_sprite_surface, 31, 0x00},
    {surface_from_sprite_surface, 32, 0x00},
    {surface_from_sprite_surface, 33, 0x00},
    {surface_from_sprite_surface, 34, 0x00},
    {surface_from_sprite_surface, 35, 0x00},
    {surface_from_sprite_surface, 36, 0x00},
    {surface_from_sprite_surface, 37, 0x00},
    {surface_from_sprite_surface, 38, 0x00},
    {surface_from_sprite_surface, 39, 0x00},
    {surface_from_sprite_surface, 40, 0x00},
    {surface_from_sprite_surface, 41, 0x00},
    {surface_from_sprite_surface, 42, 0x00},
    {surface_from_sprite_surface, 43, 0x00},
    {surface_from_sprite_surface, 44, 0xf5},
};
// End of reference cases xpgkxxkyjp.
// clang-format on

// clang-format off
// Reference cases, generated: set ktygtnqmhq, 3 cases. Do not edit by hand.
enum ResetClipBuffer : int8_t { reset_clip_surface };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetClipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResetClipCase {
    const char* name{};
    ResetClipRef surface_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ResetClipRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    /// Index into reset_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ResetClipCase reset_clip_cases[] = {
    {"small", {reset_clip_surface, 0}, 7, 3, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, 0, 16},
    {"one pixel", {reset_clip_surface, 0}, 1, 1, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, 16, 16},
    {"empty", {reset_clip_surface, 0}, 0, 0, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, 32, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ResetClipChange reset_clip_changes[] = {
    {reset_clip_surface, 28, 0x00},
    {reset_clip_surface, 29, 0x00},
    {reset_clip_surface, 30, 0x00},
    {reset_clip_surface, 31, 0x00},
    {reset_clip_surface, 32, 0x00},
    {reset_clip_surface, 33, 0x00},
    {reset_clip_surface, 34, 0x00},
    {reset_clip_surface, 35, 0x00},
    {reset_clip_surface, 36, 0x06},
    {reset_clip_surface, 37, 0x00},
    {reset_clip_surface, 38, 0x00},
    {reset_clip_surface, 39, 0x00},
    {reset_clip_surface, 40, 0x02},
    {reset_clip_surface, 41, 0x00},
    {reset_clip_surface, 42, 0x00},
    {reset_clip_surface, 43, 0x00},
    {reset_clip_surface, 28, 0x00},
    {reset_clip_surface, 29, 0x00},
    {reset_clip_surface, 30, 0x00},
    {reset_clip_surface, 31, 0x00},
    {reset_clip_surface, 32, 0x00},
    {reset_clip_surface, 33, 0x00},
    {reset_clip_surface, 34, 0x00},
    {reset_clip_surface, 35, 0x00},
    {reset_clip_surface, 36, 0x00},
    {reset_clip_surface, 37, 0x00},
    {reset_clip_surface, 38, 0x00},
    {reset_clip_surface, 39, 0x00},
    {reset_clip_surface, 40, 0x00},
    {reset_clip_surface, 41, 0x00},
    {reset_clip_surface, 42, 0x00},
    {reset_clip_surface, 43, 0x00},
    {reset_clip_surface, 28, 0x00},
    {reset_clip_surface, 29, 0x00},
    {reset_clip_surface, 30, 0x00},
    {reset_clip_surface, 31, 0x00},
    {reset_clip_surface, 32, 0x00},
    {reset_clip_surface, 33, 0x00},
    {reset_clip_surface, 34, 0x00},
    {reset_clip_surface, 35, 0x00},
    {reset_clip_surface, 36, 0xff},
    {reset_clip_surface, 37, 0xff},
    {reset_clip_surface, 38, 0xff},
    {reset_clip_surface, 39, 0xff},
    {reset_clip_surface, 40, 0xff},
    {reset_clip_surface, 41, 0xff},
    {reset_clip_surface, 42, 0xff},
    {reset_clip_surface, 43, 0xff},
};
// End of reference cases ktygtnqmhq.
// clang-format on

// clang-format off
// Reference cases, generated: set zjxsrmzxjp, 2 cases. Do not edit by hand.
enum SetSurfaceClipBuffer : int8_t { set_surface_clip_surface };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetSurfaceClipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SetSurfaceClipCase {
    const char* name{};
    SetSurfaceClipRef surface_arg{};
    int32_t x1{};
    int32_t y1{};
    int32_t x2{};
    int32_t y2{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    SetSurfaceClipRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    /// Index into set_surface_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SetSurfaceClipCase set_surface_clip_cases[] = {
    {"inside", {set_surface_clip_surface, 0}, 1, 2, 30, 40, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, 0, 16},
    {"not checked against the surface", {set_surface_clip_surface, 0}, -5, 9, -6, 100000, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, 16, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetSurfaceClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SetSurfaceClipChange set_surface_clip_changes[] = {
    {set_surface_clip_surface, 28, 0x01},
    {set_surface_clip_surface, 29, 0x00},
    {set_surface_clip_surface, 30, 0x00},
    {set_surface_clip_surface, 31, 0x00},
    {set_surface_clip_surface, 32, 0x02},
    {set_surface_clip_surface, 33, 0x00},
    {set_surface_clip_surface, 34, 0x00},
    {set_surface_clip_surface, 35, 0x00},
    {set_surface_clip_surface, 36, 0x1e},
    {set_surface_clip_surface, 37, 0x00},
    {set_surface_clip_surface, 38, 0x00},
    {set_surface_clip_surface, 39, 0x00},
    {set_surface_clip_surface, 40, 0x28},
    {set_surface_clip_surface, 41, 0x00},
    {set_surface_clip_surface, 42, 0x00},
    {set_surface_clip_surface, 43, 0x00},
    {set_surface_clip_surface, 28, 0xfb},
    {set_surface_clip_surface, 29, 0xff},
    {set_surface_clip_surface, 30, 0xff},
    {set_surface_clip_surface, 31, 0xff},
    {set_surface_clip_surface, 32, 0x09},
    {set_surface_clip_surface, 33, 0x00},
    {set_surface_clip_surface, 34, 0x00},
    {set_surface_clip_surface, 35, 0x00},
    {set_surface_clip_surface, 36, 0xfa},
    {set_surface_clip_surface, 37, 0xff},
    {set_surface_clip_surface, 38, 0xff},
    {set_surface_clip_surface, 39, 0xff},
    {set_surface_clip_surface, 40, 0xa0},
    {set_surface_clip_surface, 41, 0x86},
    {set_surface_clip_surface, 42, 0x01},
    {set_surface_clip_surface, 43, 0x00},
};
// End of reference cases zjxsrmzxjp.
// clang-format on

// clang-format off
// Reference cases, generated: set rhhkkphwks, 3 cases. Do not edit by hand.
enum ClearSurfaceBuffer : int8_t { clear_surface_surface, clear_surface_plane };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClearSurfaceCase {
    const char* name{};
    ClearSurfaceRef surface_arg{};
    uint32_t color{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ClearSurfaceRef surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    uint32_t result{};
    /// Index into clear_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClearSurfaceCase clear_surface_cases[] = {
    {"in memory", {clear_surface_surface, 0}, 171u, 5, 3, 6, {clear_surface_plane, 0}, 10000, -1, 0, 0, 0, 0, 4, 2, 1u, 1u, 0, 18},
    {"pitch times height, odd count", {clear_surface_surface, 0}, 127u, 3, 3, 5, {clear_surface_plane, 0}, 10000, -1, 0, 0, 0, 0, 2, 2, 3u, 1u, 18, 15},
    {"not in memory", {clear_surface_surface, 0}, 171u, 5, 3, 6, {clear_surface_plane, 0}, 10000, -1, 0, 0, 0, 0, 4, 2, 4294967294u, 0u, 33, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClearSurfaceChange clear_surface_changes[] = {
    {clear_surface_plane, 0, 0xab},
    {clear_surface_plane, 1, 0xab},
    {clear_surface_plane, 2, 0xab},
    {clear_surface_plane, 3, 0xab},
    {clear_surface_plane, 4, 0xab},
    {clear_surface_plane, 5, 0xab},
    {clear_surface_plane, 6, 0xab},
    {clear_surface_plane, 7, 0xab},
    {clear_surface_plane, 8, 0xab},
    {clear_surface_plane, 9, 0xab},
    {clear_surface_plane, 10, 0xab},
    {clear_surface_plane, 11, 0xab},
    {clear_surface_plane, 12, 0xab},
    {clear_surface_plane, 13, 0xab},
    {clear_surface_plane, 14, 0xab},
    {clear_surface_plane, 15, 0xab},
    {clear_surface_plane, 16, 0xab},
    {clear_surface_plane, 17, 0xab},
    {clear_surface_plane, 0, 0x7f},
    {clear_surface_plane, 1, 0x7f},
    {clear_surface_plane, 2, 0x7f},
    {clear_surface_plane, 3, 0x7f},
    {clear_surface_plane, 4, 0x7f},
    {clear_surface_plane, 5, 0x7f},
    {clear_surface_plane, 6, 0x7f},
    {clear_surface_plane, 7, 0x7f},
    {clear_surface_plane, 8, 0x7f},
    {clear_surface_plane, 9, 0x7f},
    {clear_surface_plane, 10, 0x7f},
    {clear_surface_plane, 11, 0x7f},
    {clear_surface_plane, 12, 0x7f},
    {clear_surface_plane, 13, 0x7f},
    {clear_surface_plane, 14, 0x7f},
};
// End of reference cases rhhkkphwks.
// clang-format on

// clang-format off
// Reference cases, generated: set vwmhsnthtt, 3 cases. Do not edit by hand.
enum LockDisplaySurfaceBuffer : int8_t { lock_display_surface_out, lock_display_surface_display, lock_display_surface_active, lock_display_surface_plane };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LockDisplaySurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LockDisplaySurfaceCase {
    const char* name{};
    LockDisplaySurfaceRef out_arg{};
    int32_t out_width{};
    int32_t out_height{};
    int32_t out_pitch{};
    LockDisplaySurfaceRef out_pixels{};
    int32_t out_after_pixels{};
    int32_t out_before_origin{};
    int16_t out_origin_x{};
    int16_t out_origin_y{};
    int32_t out_clip_x1{};
    int32_t out_clip_y1{};
    int32_t out_clip_x2{};
    int32_t out_clip_y2{};
    uint32_t out_flags{};
    LockDisplaySurfaceRef display_active{};
    int32_t display_use_active{};
    int32_t active_width{};
    int32_t active_height{};
    int32_t active_pitch{};
    LockDisplaySurfaceRef active_pixels{};
    int32_t active_after_pixels{};
    int32_t active_before_origin{};
    int16_t active_origin_x{};
    int16_t active_origin_y{};
    int32_t active_clip_x1{};
    int32_t active_clip_y1{};
    int32_t active_clip_x2{};
    int32_t active_clip_y2{};
    uint32_t active_flags{};
    uint32_t result{};
    /// Index into lock_display_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LockDisplaySurfaceCase lock_display_surface_cases[] = {
    {"not drawing on the active surface", {lock_display_surface_out, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, {lock_display_surface_active, 0}, 0, 4, 3, 4, {lock_display_surface_plane, 0}, 10000, -1, 1, 2, 0, 0, 3, 2, 1u, 1u, 0, 0},
    {"drawing on the active surface", {lock_display_surface_out, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, {lock_display_surface_active, 0}, 1, 4, 3, 4, {lock_display_surface_plane, 0}, 10000, -1, 1, 2, 0, 0, 3, 2, 1u, 1u, 0, 48},
    {"any non-zero word", {lock_display_surface_out, 0}, 1515870810, 1515870810, 1515870810, {-1, 1515870810}, 1515870810, 1515870810, 23130, 23130, 1515870810, 1515870810, 1515870810, 1515870810, 1515870810u, {lock_display_surface_active, 0}, -7, 9, 2, 12, {lock_display_surface_plane, 0}, 10000, -1, 0, 0, 1, 0, 5, 1, 6u, 1u, 48, 48},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LockDisplaySurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LockDisplaySurfaceChange lock_display_surface_changes[] = {
    {lock_display_surface_out, 0, 0x04},
    {lock_display_surface_out, 1, 0x00},
    {lock_display_surface_out, 2, 0x00},
    {lock_display_surface_out, 3, 0x00},
    {lock_display_surface_out, 4, 0x03},
    {lock_display_surface_out, 5, 0x00},
    {lock_display_surface_out, 6, 0x00},
    {lock_display_surface_out, 7, 0x00},
    {lock_display_surface_out, 8, 0x04},
    {lock_display_surface_out, 9, 0x00},
    {lock_display_surface_out, 10, 0x00},
    {lock_display_surface_out, 11, 0x00},
    {lock_display_surface_out, 12, 0x00},
    {lock_display_surface_out, 13, 0x13},
    {lock_display_surface_out, 14, 0x00},
    {lock_display_surface_out, 15, 0x38},
    {lock_display_surface_out, 16, 0x10},
    {lock_display_surface_out, 17, 0x27},
    {lock_display_surface_out, 18, 0x00},
    {lock_display_surface_out, 19, 0x00},
    {lock_display_surface_out, 20, 0xff},
    {lock_display_surface_out, 21, 0xff},
    {lock_display_surface_out, 22, 0xff},
    {lock_display_surface_out, 23, 0xff},
    {lock_display_surface_out, 24, 0x01},
    {lock_display_surface_out, 25, 0x00},
    {lock_display_surface_out, 26, 0x02},
    {lock_display_surface_out, 27, 0x00},
    {lock_display_surface_out, 28, 0x00},
    {lock_display_surface_out, 29, 0x00},
    {lock_display_surface_out, 30, 0x00},
    {lock_display_surface_out, 31, 0x00},
    {lock_display_surface_out, 32, 0x00},
    {lock_display_surface_out, 33, 0x00},
    {lock_display_surface_out, 34, 0x00},
    {lock_display_surface_out, 35, 0x00},
    {lock_display_surface_out, 36, 0x03},
    {lock_display_surface_out, 37, 0x00},
    {lock_display_surface_out, 38, 0x00},
    {lock_display_surface_out, 39, 0x00},
    {lock_display_surface_out, 40, 0x02},
    {lock_display_surface_out, 41, 0x00},
    {lock_display_surface_out, 42, 0x00},
    {lock_display_surface_out, 43, 0x00},
    {lock_display_surface_out, 44, 0x01},
    {lock_display_surface_out, 45, 0x00},
    {lock_display_surface_out, 46, 0x00},
    {lock_display_surface_out, 47, 0x00},
    {lock_display_surface_out, 0, 0x09},
    {lock_display_surface_out, 1, 0x00},
    {lock_display_surface_out, 2, 0x00},
    {lock_display_surface_out, 3, 0x00},
    {lock_display_surface_out, 4, 0x02},
    {lock_display_surface_out, 5, 0x00},
    {lock_display_surface_out, 6, 0x00},
    {lock_display_surface_out, 7, 0x00},
    {lock_display_surface_out, 8, 0x0c},
    {lock_display_surface_out, 9, 0x00},
    {lock_display_surface_out, 10, 0x00},
    {lock_display_surface_out, 11, 0x00},
    {lock_display_surface_out, 12, 0x00},
    {lock_display_surface_out, 13, 0x13},
    {lock_display_surface_out, 14, 0x00},
    {lock_display_surface_out, 15, 0x38},
    {lock_display_surface_out, 16, 0x10},
    {lock_display_surface_out, 17, 0x27},
    {lock_display_surface_out, 18, 0x00},
    {lock_display_surface_out, 19, 0x00},
    {lock_display_surface_out, 20, 0xff},
    {lock_display_surface_out, 21, 0xff},
    {lock_display_surface_out, 22, 0xff},
    {lock_display_surface_out, 23, 0xff},
    {lock_display_surface_out, 24, 0x00},
    {lock_display_surface_out, 25, 0x00},
    {lock_display_surface_out, 26, 0x00},
    {lock_display_surface_out, 27, 0x00},
    {lock_display_surface_out, 28, 0x01},
    {lock_display_surface_out, 29, 0x00},
    {lock_display_surface_out, 30, 0x00},
    {lock_display_surface_out, 31, 0x00},
    {lock_display_surface_out, 32, 0x00},
    {lock_display_surface_out, 33, 0x00},
    {lock_display_surface_out, 34, 0x00},
    {lock_display_surface_out, 35, 0x00},
    {lock_display_surface_out, 36, 0x05},
    {lock_display_surface_out, 37, 0x00},
    {lock_display_surface_out, 38, 0x00},
    {lock_display_surface_out, 39, 0x00},
    {lock_display_surface_out, 40, 0x01},
    {lock_display_surface_out, 41, 0x00},
    {lock_display_surface_out, 42, 0x00},
    {lock_display_surface_out, 43, 0x00},
    {lock_display_surface_out, 44, 0x06},
    {lock_display_surface_out, 45, 0x00},
    {lock_display_surface_out, 46, 0x00},
    {lock_display_surface_out, 47, 0x00},
};
// End of reference cases vwmhsnthtt.
// clang-format on

// clang-format off
// Reference cases, generated: set qpzmhshpxv, 2 cases. Do not edit by hand.
enum SetActiveSurfaceBuffer : int8_t { set_active_surface_display, set_active_surface_surface };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetActiveSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SetActiveSurfaceCase {
    const char* name{};
    SetActiveSurfaceRef surface_arg{};
    SetActiveSurfaceRef display_active{};
    int32_t display_use_active{};
    /// Index into set_active_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SetActiveSurfaceCase set_active_surface_cases[] = {
    {"from idle", {set_active_surface_surface, 0}, {-1, 0}, 0, 0, 3},
    {"replaces the active surface", {set_active_surface_surface, 0}, {set_active_surface_display, 0}, 5, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetActiveSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SetActiveSurfaceChange set_active_surface_changes[] = {
    {set_active_surface_display, 33, 0x11},
    {set_active_surface_display, 35, 0x38},
    {set_active_surface_display, 64, 0x01},
    {set_active_surface_display, 33, 0x11},
    {set_active_surface_display, 64, 0x01},
};
// End of reference cases qpzmhshpxv.
// clang-format on

/// Lays out the buffers of a trim_to_clip case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_trim_to_clip(const Case& c) {
    Buffers b;
    b.add(16, 0x00);
    b.add(16, 0x00);
    b.add(16, 0x00);
    b.put32(0, 0, c.src_x1);
    b.put32(0, 4, c.src_y1);
    b.put32(0, 8, c.src_x2);
    b.put32(0, 12, c.src_y2);
    b.put32(1, 0, c.dst_x1);
    b.put32(1, 4, c.dst_y1);
    b.put32(1, 8, c.dst_x2);
    b.put32(1, 12, c.dst_y2);
    b.put32(2, 0, c.clip_x1);
    b.put32(2, 4, c.clip_y1);
    b.put32(2, 8, c.clip_x2);
    b.put32(2, 12, c.clip_y2);
    return b;
}

/// Lays out the buffers of a copy_surface_clipped case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_copy_surface_clipped(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(48, 0x00);
    b.add(48, 0x11);
    b.add(32, 0x00);
    b.put_hex(3, 0, "10355a7fa4c9ee13385d82a7ccf1163b6085aacff4193e6388add2f71c41668b");
    b.put32(0, 0, c.dst_width);
    b.put32(0, 4, c.dst_height);
    b.put32(0, 8, c.dst_pitch);
    b.put_ref(0, 12, c.dst_pixels);
    b.put32(0, 16, c.dst_after_pixels);
    b.put32(0, 20, c.dst_before_origin);
    b.put16(0, 24, c.dst_origin_x);
    b.put16(0, 26, c.dst_origin_y);
    b.put32(0, 28, c.dst_clip_x1);
    b.put32(0, 32, c.dst_clip_y1);
    b.put32(0, 36, c.dst_clip_x2);
    b.put32(0, 40, c.dst_clip_y2);
    b.put32(0, 44, c.dst_flags);
    b.put32(1, 0, c.src_width);
    b.put32(1, 4, c.src_height);
    b.put32(1, 8, c.src_pitch);
    b.put_ref(1, 12, c.src_pixels);
    b.put32(1, 16, c.src_after_pixels);
    b.put32(1, 20, c.src_before_origin);
    b.put16(1, 24, c.src_origin_x);
    b.put16(1, 26, c.src_origin_y);
    b.put32(1, 28, c.src_clip_x1);
    b.put32(1, 32, c.src_clip_y1);
    b.put32(1, 36, c.src_clip_x2);
    b.put32(1, 40, c.src_clip_y2);
    b.put32(1, 44, c.src_flags);
    return b;
}

/// Lays out the buffers of a blit_rect case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_blit_rect(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(48, 0x00);
    b.add(16, 0x00);
    b.add(16, 0x00);
    b.add(48, 0x22);
    b.add(24, 0x00);
    b.put_hex(5, 0, "1b40658aafd4f91e43688db2d7fc21466b90b5daff24496e");
    b.put32(0, 0, c.dst_width);
    b.put32(0, 4, c.dst_height);
    b.put32(0, 8, c.dst_pitch);
    b.put_ref(0, 12, c.dst_pixels);
    b.put32(0, 16, c.dst_after_pixels);
    b.put32(0, 20, c.dst_before_origin);
    b.put16(0, 24, c.dst_origin_x);
    b.put16(0, 26, c.dst_origin_y);
    b.put32(0, 28, c.dst_clip_x1);
    b.put32(0, 32, c.dst_clip_y1);
    b.put32(0, 36, c.dst_clip_x2);
    b.put32(0, 40, c.dst_clip_y2);
    b.put32(0, 44, c.dst_flags);
    b.put32(1, 0, c.src_width);
    b.put32(1, 4, c.src_height);
    b.put32(1, 8, c.src_pitch);
    b.put_ref(1, 12, c.src_pixels);
    b.put32(1, 16, c.src_after_pixels);
    b.put32(1, 20, c.src_before_origin);
    b.put16(1, 24, c.src_origin_x);
    b.put16(1, 26, c.src_origin_y);
    b.put32(1, 28, c.src_clip_x1);
    b.put32(1, 32, c.src_clip_y1);
    b.put32(1, 36, c.src_clip_x2);
    b.put32(1, 40, c.src_clip_y2);
    b.put32(1, 44, c.src_flags);
    b.put32(2, 0, c.src_rect_x1);
    b.put32(2, 4, c.src_rect_y1);
    b.put32(2, 8, c.src_rect_x2);
    b.put32(2, 12, c.src_rect_y2);
    b.put32(3, 0, c.dst_pos_x1);
    b.put32(3, 4, c.dst_pos_y1);
    b.put32(3, 8, c.dst_pos_x2);
    b.put32(3, 12, c.dst_pos_y2);
    return b;
}

/// Lays out the buffers of a init_surface case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_init_surface(const Case& c) {
    Buffers b;
    b.add(48, 0x5a);
    b.add(16, 0x00);
    b.put32(0, 0, c.surface_width);
    b.put32(0, 4, c.surface_height);
    b.put32(0, 8, c.surface_pitch);
    b.put_ref(0, 12, c.surface_pixels);
    b.put32(0, 16, c.surface_after_pixels);
    b.put32(0, 20, c.surface_before_origin);
    b.put16(0, 24, c.surface_origin_x);
    b.put16(0, 26, c.surface_origin_y);
    b.put32(0, 28, c.surface_clip_x1);
    b.put32(0, 32, c.surface_clip_y1);
    b.put32(0, 36, c.surface_clip_x2);
    b.put32(0, 40, c.surface_clip_y2);
    b.put32(0, 44, c.surface_flags);
    return b;
}

/// Lays out the buffers of a surface_from_sprite case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_surface_from_sprite(const Case& c) {
    Buffers b;
    b.add(48, 0x5a);
    b.add(24, 0x00);
    b.add(16, 0x00);
    b.put32(0, 0, c.surface_width);
    b.put32(0, 4, c.surface_height);
    b.put32(0, 8, c.surface_pitch);
    b.put_ref(0, 12, c.surface_pixels);
    b.put32(0, 16, c.surface_after_pixels);
    b.put32(0, 20, c.surface_before_origin);
    b.put16(0, 24, c.surface_origin_x);
    b.put16(0, 26, c.surface_origin_y);
    b.put32(0, 28, c.surface_clip_x1);
    b.put32(0, 32, c.surface_clip_y1);
    b.put32(0, 36, c.surface_clip_x2);
    b.put32(0, 40, c.surface_clip_y2);
    b.put32(0, 44, c.surface_flags);
    b.put16(1, 0, c.sprite_width);
    b.put16(1, 2, c.sprite_height);
    b.put16(1, 4, c.sprite_origin_x);
    b.put16(1, 6, c.sprite_origin_y);
    b.put8(1, 8, c.sprite_key);
    b.put8(1, 9, c.sprite_encoding);
    b.put8(1, 10, c.sprite_child_count);
    b.put8(1, 11, c.sprite_child_draw_mode);
    b.put_ref(1, 16, c.sprite_data);
    b.put_ref(1, 20, c.sprite_aux);
    return b;
}

/// Lays out the buffers of a reset_clip case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_reset_clip(const Case& c) {
    Buffers b;
    b.add(48, 0x5a);
    b.put32(0, 0, c.surface_width);
    b.put32(0, 4, c.surface_height);
    b.put32(0, 8, c.surface_pitch);
    b.put_ref(0, 12, c.surface_pixels);
    b.put32(0, 16, c.surface_after_pixels);
    b.put32(0, 20, c.surface_before_origin);
    b.put16(0, 24, c.surface_origin_x);
    b.put16(0, 26, c.surface_origin_y);
    b.put32(0, 28, c.surface_clip_x1);
    b.put32(0, 32, c.surface_clip_y1);
    b.put32(0, 36, c.surface_clip_x2);
    b.put32(0, 40, c.surface_clip_y2);
    b.put32(0, 44, c.surface_flags);
    return b;
}

/// Lays out the buffers of a set_surface_clip case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_set_surface_clip(const Case& c) {
    Buffers b;
    b.add(48, 0x5a);
    b.put32(0, 0, c.surface_width);
    b.put32(0, 4, c.surface_height);
    b.put32(0, 8, c.surface_pitch);
    b.put_ref(0, 12, c.surface_pixels);
    b.put32(0, 16, c.surface_after_pixels);
    b.put32(0, 20, c.surface_before_origin);
    b.put16(0, 24, c.surface_origin_x);
    b.put16(0, 26, c.surface_origin_y);
    b.put32(0, 28, c.surface_clip_x1);
    b.put32(0, 32, c.surface_clip_y1);
    b.put32(0, 36, c.surface_clip_x2);
    b.put32(0, 40, c.surface_clip_y2);
    b.put32(0, 44, c.surface_flags);
    return b;
}

/// Lays out the buffers of a clear_surface case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_clear_surface(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(40, 0x11);
    b.put32(0, 0, c.surface_width);
    b.put32(0, 4, c.surface_height);
    b.put32(0, 8, c.surface_pitch);
    b.put_ref(0, 12, c.surface_pixels);
    b.put32(0, 16, c.surface_after_pixels);
    b.put32(0, 20, c.surface_before_origin);
    b.put16(0, 24, c.surface_origin_x);
    b.put16(0, 26, c.surface_origin_y);
    b.put32(0, 28, c.surface_clip_x1);
    b.put32(0, 32, c.surface_clip_y1);
    b.put32(0, 36, c.surface_clip_x2);
    b.put32(0, 40, c.surface_clip_y2);
    b.put32(0, 44, c.surface_flags);
    return b;
}

/// Lays out the buffers of a lock_display_surface case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_lock_display_surface(const Case& c) {
    Buffers b;
    b.add(48, 0x5a);
    b.add(96, 0x00);
    b.add(48, 0x00);
    b.add(16, 0x00);
    b.put32(0, 0, c.out_width);
    b.put32(0, 4, c.out_height);
    b.put32(0, 8, c.out_pitch);
    b.put_ref(0, 12, c.out_pixels);
    b.put32(0, 16, c.out_after_pixels);
    b.put32(0, 20, c.out_before_origin);
    b.put16(0, 24, c.out_origin_x);
    b.put16(0, 26, c.out_origin_y);
    b.put32(0, 28, c.out_clip_x1);
    b.put32(0, 32, c.out_clip_y1);
    b.put32(0, 36, c.out_clip_x2);
    b.put32(0, 40, c.out_clip_y2);
    b.put32(0, 44, c.out_flags);
    b.put_ref(1, 32, c.display_active);
    b.put32(1, 64, c.display_use_active);
    b.put32(2, 0, c.active_width);
    b.put32(2, 4, c.active_height);
    b.put32(2, 8, c.active_pitch);
    b.put_ref(2, 12, c.active_pixels);
    b.put32(2, 16, c.active_after_pixels);
    b.put32(2, 20, c.active_before_origin);
    b.put16(2, 24, c.active_origin_x);
    b.put16(2, 26, c.active_origin_y);
    b.put32(2, 28, c.active_clip_x1);
    b.put32(2, 32, c.active_clip_y1);
    b.put32(2, 36, c.active_clip_x2);
    b.put32(2, 40, c.active_clip_y2);
    b.put32(2, 44, c.active_flags);
    return b;
}

/// Lays out the buffers of a set_active_surface case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_set_active_surface(const Case& c) {
    Buffers b;
    b.add(96, 0x5a);
    b.add(48, 0x00);
    b.put_ref(0, 32, c.display_active);
    b.put32(0, 64, c.display_use_active);
    return b;
}

void check_rectangles_and_copies() {
    check_cases(
        "trim_to_clip",
        trim_to_clip_cases,
        trim_to_clip_changes,
        [](const auto& c) { return setup_trim_to_clip(c); },
        [](Buffers& b, const auto&) {
            auto src = read_record<core::PictureRect>(b, trim_to_clip_src);
            auto dst = read_record<core::PictureRect>(b, trim_to_clip_dst);
            const auto clip = read_record<core::PictureRect>(b, trim_to_clip_clip);
            drawing::trim_to_clip(src, dst, clip);
            write_record(b, trim_to_clip_src, src);
            write_record(b, trim_to_clip_dst, dst);
        }
    );
    check_cases(
        "copy_surface_clipped",
        copy_surface_clipped_cases,
        copy_surface_clipped_changes,
        [](const auto& c) { return setup_copy_surface_clipped(c); },
        [](Buffers& b, const auto& c) {
            drawing::copy_surface_clipped(
                access_for(b),
                b.record<core::PictureSurface>(copy_surface_clipped_dst),
                b.record<core::PictureSurface>(copy_surface_clipped_src),
                c.x,
                c.y
            );
        }
    );
    check_cases(
        "blit_rect",
        blit_rect_cases,
        blit_rect_changes,
        [](const auto& c) { return setup_blit_rect(c); },
        [](Buffers& b, const auto&) {
            drawing::blit_rect(
                access_for(b),
                b.record<core::PictureSurface>(blit_rect_dst),
                b.record<core::PictureSurface>(blit_rect_src),
                read_record<core::PictureRect>(b, blit_rect_src_rect),
                read_record<core::PictureRect>(b, blit_rect_dst_pos)
            );
        }
    );
}

void check_surface_records() {
    for (const auto& c : init_surface_cases) {
        Buffers b = setup_init_surface(c);
        const Buffers before = b;
        uint8_t* pixels = resolve_reference(&b, Buffers::reference(init_surface_plane, 0));
        drawing::init_surface(
            access_for(b),
            b.record<core::PictureSurface>(init_surface_surface),
            c.width,
            c.height,
            c.pitch,
            pixels
        );
        OA_CHECK(matches(
            before,
            b,
            init_surface_changes,
            c.first_change,
            c.change_count,
            {Skip{init_surface_surface, 12, 16}}
        ));
        OA_CHECK(b.get32(init_surface_surface, 12) == Buffers::reference(init_surface_plane, 0));
    }
    for (const auto& c : surface_from_sprite_cases) {
        Buffers b = setup_surface_from_sprite(c);
        const Buffers before = b;
        drawing::surface_from_sprite(
            access_for(b),
            b.record<core::PictureSurface>(surface_from_sprite_surface),
            b.record<core::Picture>(surface_from_sprite_sprite)
        );
        OA_CHECK(matches(
            before,
            b,
            surface_from_sprite_changes,
            c.first_change,
            c.change_count,
            {Skip{surface_from_sprite_surface, 12, 16}}
        ));
        OA_CHECK(
            b.get32(surface_from_sprite_surface, 12) == b.get32(surface_from_sprite_sprite, 16)
        );
    }
    check_cases(
        "reset_clip",
        reset_clip_cases,
        reset_clip_changes,
        [](const auto& c) { return setup_reset_clip(c); },
        [](Buffers& b, const auto&) {
            drawing::reset_clip(access_for(b), b.record<core::PictureSurface>(reset_clip_surface));
        }
    );
    check_cases(
        "set_surface_clip",
        set_surface_clip_cases,
        set_surface_clip_changes,
        [](const auto& c) { return setup_set_surface_clip(c); },
        [](Buffers& b, const auto& c) {
            drawing::set_surface_clip(
                access_for(b),
                b.record<core::PictureSurface>(set_surface_clip_surface),
                core::PictureRect{c.x1, c.y1, c.x2, c.y2}
            );
        }
    );
    for (const auto& c : clear_surface_cases) {
        Buffers b = setup_clear_surface(c);
        const Buffers before = b;
        const int32_t result = drawing::clear_surface(
            access_for(b),
            b.record<core::PictureSurface>(clear_surface_surface),
            static_cast<uint8_t>(c.color)
        );
        OA_CHECK(static_cast<uint32_t>(result) == c.result);
        OA_CHECK(matches(before, b, clear_surface_changes, c.first_change, c.change_count));
    }
}

void check_display_target() {
    for (const auto& c : lock_display_surface_cases) {
        Buffers b = setup_lock_display_surface(c);
        const Buffers before = b;
        DisplayAccess access{};
        static_cast<core::PictureAccess&>(access) = access_for(b);
        const int32_t result = drawing::lock_display_surface(
            access,
            b.record<DrawTargetDisplay>(lock_display_surface_display),
            b.record<core::PictureSurface>(lock_display_surface_out)
        );
        OA_CHECK(static_cast<uint32_t>(result) == c.result);
        OA_CHECK(matches(
            before,
            b,
            lock_display_surface_changes,
            c.first_change,
            c.change_count,
            {Skip{lock_display_surface_out, 12, 16}}
        ));
        // A copy stores the active surface's pixel reference; no copy leaves the slot.
        const uint32_t want = c.change_count != 0 ? b.get32(lock_display_surface_active, 12)
                                                  : before.get32(lock_display_surface_out, 12);
        OA_CHECK(b.get32(lock_display_surface_out, 12) == want);
    }
    for (const auto& c : set_active_surface_cases) {
        Buffers b = setup_set_active_surface(c);
        const Buffers before = b;
        DisplayAccess access{};
        static_cast<core::PictureAccess&>(access) = access_for(b);
        drawing::set_active_surface(
            access,
            b.record<DrawTargetDisplay>(set_active_surface_display),
            &b.record<core::PictureSurface>(set_active_surface_surface)
        );
        OA_CHECK(matches(
            before,
            b,
            set_active_surface_changes,
            c.first_change,
            c.change_count,
            {Skip{set_active_surface_display, 32, 36}}
        ));
        OA_CHECK(
            b.get32(set_active_surface_display, 32) ==
            Buffers::reference(set_active_surface_surface, 0)
        );
    }
}

} // namespace

int main() {
    check_rectangles_and_copies();
    check_surface_records();
    check_display_target();
    return oa::test::check_exit_status();
}

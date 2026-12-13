// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's 8-bit picture draws through the shared drawing code
// (oa/present/drawing), against the game's own results.
#include "picture_cases.hpp"

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/present/drawing/sprite.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
// Reference cases, generated: set hnmnqxgkvp, 12 cases. Do not edit by hand.
enum DrawSpriteBuffer : int8_t { draw_sprite_target, draw_sprite_target_pixels, draw_sprite_sprite, draw_sprite_sprite_pixels, draw_sprite_stream, draw_sprite_children, draw_sprite_child_a, draw_sprite_child_b, draw_sprite_blend_pixels, draw_sprite_display, draw_sprite_alpha, draw_sprite_light, draw_sprite_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteCase {
    const char* name{};
    DrawSpriteRef target_arg{};
    DrawSpriteRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    uint32_t as_leaf{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteRef sprite_data{};
    DrawSpriteRef sprite_aux{};
    DrawSpriteRef children_first{};
    DrawSpriteRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteRef child_a_data{};
    DrawSpriteRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteRef child_b_data{};
    DrawSpriteRef child_b_aux{};
    DrawSpriteRef display_alpha{};
    DrawSpriteRef display_light{};
    DrawSpriteRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawSpriteCase draw_sprite_cases[] = {
    {"raw inside", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 4, 3, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 0, 10, 0, 0},
    {"raw left and top clipped", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 0, 0, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 10, 2, 0, 0},
    {"raw right and bottom clipped", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 9, 7, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 12, 1, 0, 0},
    {"raw outside", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 30, 3, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 13, 0, 0, 0},
    {"rows inside", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 4, 3, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {draw_sprite_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 13, 11, 0, 0},
    {"rows left clipped inside a run", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 0, 2, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {draw_sprite_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 24, 6, 0, 0},
    {"rows top clipped", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 3, 2, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {draw_sprite_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 30, 7, 0, 0},
    {"encoding two", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 4, 3, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {draw_sprite_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 37, 0, 0, 1},
    {"composite", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 4, 3, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_children, 0}, {-1, 0}, {draw_sprite_child_a, 0}, {draw_sprite_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_blend_pixels, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 37, 11, 1, 0},
    {"leaf flag draws the composite itself", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 5, 4, 1u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 2u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 48, 10, 1, 0},
    {"leaf flag in the low byte only", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 5, 4, 256u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 1u, 0u, {draw_sprite_children, 0}, {-1, 0}, {draw_sprite_child_a, 0}, {draw_sprite_child_b, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 0u, {draw_sprite_blend_pixels, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 58, 2, 1, 0},
    {"raw key never seen", {draw_sprite_target, 0}, {draw_sprite_sprite, 0}, 0, 5, 0u, 10, 8, 10, {draw_sprite_target_pixels, 0}, 10000, -1, 0, 0, 0, 0, 9, 7, 1u, 4u, 3u, 0, 0, 0u, 0u, 0u, 0u, {draw_sprite_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_alpha, 0}, {draw_sprite_light, 0}, {draw_sprite_gray, 0}, 4u, 60, 12, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteChange draw_sprite_changes[] = {
    {draw_sprite_target_pixels, 24, 0xb2},
    {draw_sprite_target_pixels, 25, 0xc3},
    {draw_sprite_target_pixels, 26, 0xd4},
    {draw_sprite_target_pixels, 33, 0xe5},
    {draw_sprite_target_pixels, 34, 0xf6},
    {draw_sprite_target_pixels, 36, 0xb2},
    {draw_sprite_target_pixels, 43, 0xd4},
    {draw_sprite_target_pixels, 44, 0xe5},
    {draw_sprite_target_pixels, 45, 0xf6},
    {draw_sprite_target_pixels, 46, 0xc3},
    {draw_sprite_target_pixels, 11, 0xf6},
    {draw_sprite_target_pixels, 12, 0xc3},
    {draw_sprite_target_pixels, 68, 0xa1},
    {draw_sprite_target_pixels, 23, 0xa1},
    {draw_sprite_target_pixels, 24, 0xa2},
    {draw_sprite_target_pixels, 25, 0xa3},
    {draw_sprite_target_pixels, 26, 0xa4},
    {draw_sprite_target_pixels, 34, 0x44},
    {draw_sprite_target_pixels, 35, 0x44},
    {draw_sprite_target_pixels, 36, 0x55},
    {draw_sprite_target_pixels, 43, 0x66},
    {draw_sprite_target_pixels, 44, 0x66},
    {draw_sprite_target_pixels, 45, 0x66},
    {draw_sprite_target_pixels, 46, 0x66},
    {draw_sprite_target_pixels, 21, 0xa3},
    {draw_sprite_target_pixels, 22, 0xa4},
    {draw_sprite_target_pixels, 31, 0x44},
    {draw_sprite_target_pixels, 32, 0x55},
    {draw_sprite_target_pixels, 41, 0x66},
    {draw_sprite_target_pixels, 42, 0x66},
    {draw_sprite_target_pixels, 14, 0x44},
    {draw_sprite_target_pixels, 15, 0x44},
    {draw_sprite_target_pixels, 16, 0x55},
    {draw_sprite_target_pixels, 23, 0x66},
    {draw_sprite_target_pixels, 24, 0x66},
    {draw_sprite_target_pixels, 25, 0x66},
    {draw_sprite_target_pixels, 26, 0x66},
    {draw_sprite_target_pixels, 24, 0xb2},
    {draw_sprite_target_pixels, 25, 0xc3},
    {draw_sprite_target_pixels, 26, 0xd4},
    {draw_sprite_target_pixels, 33, 0xe5},
    {draw_sprite_target_pixels, 34, 0xc8},
    {draw_sprite_target_pixels, 35, 0x80},
    {draw_sprite_target_pixels, 36, 0xb2},
    {draw_sprite_target_pixels, 43, 0xd4},
    {draw_sprite_target_pixels, 44, 0xe5},
    {draw_sprite_target_pixels, 45, 0xf6},
    {draw_sprite_target_pixels, 46, 0xc3},
    {draw_sprite_target_pixels, 35, 0xb2},
    {draw_sprite_target_pixels, 36, 0xc3},
    {draw_sprite_target_pixels, 37, 0xd4},
    {draw_sprite_target_pixels, 44, 0xe5},
    {draw_sprite_target_pixels, 45, 0xf6},
    {draw_sprite_target_pixels, 47, 0xb2},
    {draw_sprite_target_pixels, 54, 0xd4},
    {draw_sprite_target_pixels, 55, 0xe5},
    {draw_sprite_target_pixels, 56, 0xf6},
    {draw_sprite_target_pixels, 57, 0xc3},
    {draw_sprite_target_pixels, 45, 0x01},
    {draw_sprite_target_pixels, 46, 0x02},
    {draw_sprite_target_pixels, 50, 0xa1},
    {draw_sprite_target_pixels, 51, 0xb2},
    {draw_sprite_target_pixels, 52, 0xc3},
    {draw_sprite_target_pixels, 53, 0xd4},
    {draw_sprite_target_pixels, 60, 0xe5},
    {draw_sprite_target_pixels, 61, 0xf6},
    {draw_sprite_target_pixels, 62, 0xa1},
    {draw_sprite_target_pixels, 63, 0xb2},
    {draw_sprite_target_pixels, 70, 0xd4},
    {draw_sprite_target_pixels, 71, 0xe5},
    {draw_sprite_target_pixels, 72, 0xf6},
    {draw_sprite_target_pixels, 73, 0xc3},
};
enum DrawSpriteCalled : uint8_t { draw_sprite_calls_draw_alternating };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawSpriteCall {
    DrawSpriteCalled called{};
    uint8_t argument_count{};
    DrawSpriteRef arguments[5]{};
    DrawSpriteRef result{};
};
inline constexpr DrawSpriteCall draw_sprite_calls[] = {
    {draw_sprite_calls_draw_alternating, 5, {{draw_sprite_target_pixels, 0}, {-1, 10}, {-2, 0}, {draw_sprite_stream, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases hnmnqxgkvp.
// clang-format on

// clang-format off
// Reference cases, generated: set pmxxvrgxjk, 9 cases. Do not edit by hand.
enum DrawSpriteOpaqueBuffer : int8_t { draw_sprite_opaque_target, draw_sprite_opaque_target_pixels, draw_sprite_opaque_sprite, draw_sprite_opaque_sprite_pixels, draw_sprite_opaque_stream, draw_sprite_opaque_children, draw_sprite_opaque_child_a, draw_sprite_opaque_child_b, draw_sprite_opaque_blend_pixels, draw_sprite_opaque_display, draw_sprite_opaque_alpha, draw_sprite_opaque_light, draw_sprite_opaque_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteOpaqueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteOpaqueCase {
    const char* name{};
    DrawSpriteOpaqueRef target_arg{};
    DrawSpriteOpaqueRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteOpaqueRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteOpaqueRef sprite_data{};
    DrawSpriteOpaqueRef sprite_aux{};
    DrawSpriteOpaqueRef children_first{};
    DrawSpriteOpaqueRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteOpaqueRef child_a_data{};
    DrawSpriteOpaqueRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteOpaqueRef child_b_data{};
    DrawSpriteOpaqueRef child_b_aux{};
    DrawSpriteOpaqueRef display_alpha{};
    DrawSpriteOpaqueRef display_light{};
    DrawSpriteOpaqueRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_opaque_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawSpriteOpaqueCase draw_sprite_opaque_cases[] = {
    {"raw inside", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_opaque_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 0, 12},
    {"raw left and top clipped", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 0, 0, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_opaque_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 12, 2},
    {"raw right and bottom clipped", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 9, 7, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {draw_sprite_opaque_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 14, 1},
    {"raw outside", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 30, 3, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_opaque_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 15, 0},
    {"rows inside", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {draw_sprite_opaque_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 15, 11},
    {"rows left clipped inside a run", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 0, 2, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {draw_sprite_opaque_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 26, 6},
    {"rows top clipped", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 3, 2, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {draw_sprite_opaque_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 32, 7},
    {"encoding two", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {draw_sprite_opaque_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 39, 11},
    {"composite", {draw_sprite_opaque_target, 0}, {draw_sprite_opaque_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_opaque_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_opaque_children, 0}, {-1, 0}, {draw_sprite_opaque_child_a, 0}, {draw_sprite_opaque_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_opaque_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_opaque_blend_pixels, 0}, {-1, 0}, {draw_sprite_opaque_alpha, 0}, {draw_sprite_opaque_light, 0}, {draw_sprite_opaque_gray, 0}, 4u, 50, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteOpaqueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteOpaqueChange draw_sprite_opaque_changes[] = {
    {draw_sprite_opaque_target_pixels, 23, 0xa1},
    {draw_sprite_opaque_target_pixels, 24, 0xb2},
    {draw_sprite_opaque_target_pixels, 25, 0xc3},
    {draw_sprite_opaque_target_pixels, 26, 0xd4},
    {draw_sprite_opaque_target_pixels, 33, 0xe5},
    {draw_sprite_opaque_target_pixels, 34, 0xf6},
    {draw_sprite_opaque_target_pixels, 35, 0xa1},
    {draw_sprite_opaque_target_pixels, 36, 0xb2},
    {draw_sprite_opaque_target_pixels, 43, 0xd4},
    {draw_sprite_opaque_target_pixels, 44, 0xe5},
    {draw_sprite_opaque_target_pixels, 45, 0xf6},
    {draw_sprite_opaque_target_pixels, 46, 0xc3},
    {draw_sprite_opaque_target_pixels, 11, 0xf6},
    {draw_sprite_opaque_target_pixels, 12, 0xc3},
    {draw_sprite_opaque_target_pixels, 68, 0xa1},
    {draw_sprite_opaque_target_pixels, 23, 0xa1},
    {draw_sprite_opaque_target_pixels, 24, 0xa2},
    {draw_sprite_opaque_target_pixels, 25, 0xa3},
    {draw_sprite_opaque_target_pixels, 26, 0xa4},
    {draw_sprite_opaque_target_pixels, 34, 0x44},
    {draw_sprite_opaque_target_pixels, 35, 0x44},
    {draw_sprite_opaque_target_pixels, 36, 0x55},
    {draw_sprite_opaque_target_pixels, 43, 0x66},
    {draw_sprite_opaque_target_pixels, 44, 0x66},
    {draw_sprite_opaque_target_pixels, 45, 0x66},
    {draw_sprite_opaque_target_pixels, 46, 0x66},
    {draw_sprite_opaque_target_pixels, 21, 0xa3},
    {draw_sprite_opaque_target_pixels, 22, 0xa4},
    {draw_sprite_opaque_target_pixels, 31, 0x44},
    {draw_sprite_opaque_target_pixels, 32, 0x55},
    {draw_sprite_opaque_target_pixels, 41, 0x66},
    {draw_sprite_opaque_target_pixels, 42, 0x66},
    {draw_sprite_opaque_target_pixels, 14, 0x44},
    {draw_sprite_opaque_target_pixels, 15, 0x44},
    {draw_sprite_opaque_target_pixels, 16, 0x55},
    {draw_sprite_opaque_target_pixels, 23, 0x66},
    {draw_sprite_opaque_target_pixels, 24, 0x66},
    {draw_sprite_opaque_target_pixels, 25, 0x66},
    {draw_sprite_opaque_target_pixels, 26, 0x66},
    {draw_sprite_opaque_target_pixels, 23, 0xa1},
    {draw_sprite_opaque_target_pixels, 24, 0xa2},
    {draw_sprite_opaque_target_pixels, 25, 0xa3},
    {draw_sprite_opaque_target_pixels, 26, 0xa4},
    {draw_sprite_opaque_target_pixels, 34, 0x44},
    {draw_sprite_opaque_target_pixels, 35, 0x44},
    {draw_sprite_opaque_target_pixels, 36, 0x55},
    {draw_sprite_opaque_target_pixels, 43, 0x66},
    {draw_sprite_opaque_target_pixels, 44, 0x66},
    {draw_sprite_opaque_target_pixels, 45, 0x66},
    {draw_sprite_opaque_target_pixels, 46, 0x66},
    {draw_sprite_opaque_target_pixels, 24, 0xb2},
    {draw_sprite_opaque_target_pixels, 25, 0xc3},
    {draw_sprite_opaque_target_pixels, 26, 0xd4},
    {draw_sprite_opaque_target_pixels, 33, 0xe5},
    {draw_sprite_opaque_target_pixels, 34, 0xc8},
    {draw_sprite_opaque_target_pixels, 35, 0x80},
    {draw_sprite_opaque_target_pixels, 36, 0xb2},
    {draw_sprite_opaque_target_pixels, 43, 0xd4},
    {draw_sprite_opaque_target_pixels, 44, 0xe5},
    {draw_sprite_opaque_target_pixels, 45, 0xf6},
    {draw_sprite_opaque_target_pixels, 46, 0xc3},
};
// End of reference cases pmxxvrgxjk.
// clang-format on

// clang-format off
// Reference cases, generated: set xznnppwkks, 9 cases. Do not edit by hand.
enum DrawSpriteBlendedBuffer : int8_t { draw_sprite_blended_target, draw_sprite_blended_target_pixels, draw_sprite_blended_sprite, draw_sprite_blended_sprite_pixels, draw_sprite_blended_stream, draw_sprite_blended_children, draw_sprite_blended_child_a, draw_sprite_blended_child_b, draw_sprite_blended_blend_pixels, draw_sprite_blended_display, draw_sprite_blended_alpha, draw_sprite_blended_light, draw_sprite_blended_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteBlendedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteBlendedCase {
    const char* name{};
    DrawSpriteBlendedRef target_arg{};
    DrawSpriteBlendedRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteBlendedRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteBlendedRef sprite_data{};
    DrawSpriteBlendedRef sprite_aux{};
    DrawSpriteBlendedRef children_first{};
    DrawSpriteBlendedRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteBlendedRef child_a_data{};
    DrawSpriteBlendedRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteBlendedRef child_b_data{};
    DrawSpriteBlendedRef child_b_aux{};
    DrawSpriteBlendedRef display_alpha{};
    DrawSpriteBlendedRef display_light{};
    DrawSpriteBlendedRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_blended_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawSpriteBlendedCase draw_sprite_blended_cases[] = {
    {"raw inside", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_blended_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 0, 10},
    {"raw left and top clipped", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 0, 0, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_blended_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 10, 2},
    {"raw right and bottom clipped", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 9, 7, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {draw_sprite_blended_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 12, 1},
    {"raw outside", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 30, 3, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_blended_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 13, 0},
    {"rows inside", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {draw_sprite_blended_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 13, 11},
    {"rows left clipped inside a run", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 0, 2, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {draw_sprite_blended_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 24, 6},
    {"rows top clipped", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 3, 2, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {draw_sprite_blended_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 30, 7},
    {"encoding two", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {draw_sprite_blended_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 37, 11},
    {"composite", {draw_sprite_blended_target, 0}, {draw_sprite_blended_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_blended_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_blended_children, 0}, {-1, 0}, {draw_sprite_blended_child_a, 0}, {draw_sprite_blended_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_blended_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_blended_blend_pixels, 0}, {-1, 0}, {draw_sprite_blended_alpha, 0}, {draw_sprite_blended_light, 0}, {draw_sprite_blended_gray, 0}, 4u, 48, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteBlendedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteBlendedChange draw_sprite_blended_changes[] = {
    {draw_sprite_blended_target_pixels, 24, 0x70},
    {draw_sprite_blended_target_pixels, 25, 0x4d},
    {draw_sprite_blended_target_pixels, 26, 0x2a},
    {draw_sprite_blended_target_pixels, 33, 0x07},
    {draw_sprite_blended_target_pixels, 34, 0xe4},
    {draw_sprite_blended_target_pixels, 36, 0x70},
    {draw_sprite_blended_target_pixels, 43, 0x2a},
    {draw_sprite_blended_target_pixels, 44, 0x07},
    {draw_sprite_blended_target_pixels, 45, 0xe4},
    {draw_sprite_blended_target_pixels, 46, 0x4d},
    {draw_sprite_blended_target_pixels, 11, 0xe4},
    {draw_sprite_blended_target_pixels, 12, 0x4d},
    {draw_sprite_blended_target_pixels, 68, 0x93},
    {draw_sprite_blended_target_pixels, 23, 0x93},
    {draw_sprite_blended_target_pixels, 24, 0xa0},
    {draw_sprite_blended_target_pixels, 25, 0xad},
    {draw_sprite_blended_target_pixels, 26, 0xba},
    {draw_sprite_blended_target_pixels, 34, 0xda},
    {draw_sprite_blended_target_pixels, 35, 0xda},
    {draw_sprite_blended_target_pixels, 36, 0xb7},
    {draw_sprite_blended_target_pixels, 43, 0x94},
    {draw_sprite_blended_target_pixels, 44, 0x94},
    {draw_sprite_blended_target_pixels, 45, 0x94},
    {draw_sprite_blended_target_pixels, 46, 0x94},
    {draw_sprite_blended_target_pixels, 21, 0xad},
    {draw_sprite_blended_target_pixels, 22, 0xba},
    {draw_sprite_blended_target_pixels, 31, 0xda},
    {draw_sprite_blended_target_pixels, 32, 0xb7},
    {draw_sprite_blended_target_pixels, 41, 0x94},
    {draw_sprite_blended_target_pixels, 42, 0x94},
    {draw_sprite_blended_target_pixels, 14, 0xda},
    {draw_sprite_blended_target_pixels, 15, 0xda},
    {draw_sprite_blended_target_pixels, 16, 0xb7},
    {draw_sprite_blended_target_pixels, 23, 0x94},
    {draw_sprite_blended_target_pixels, 24, 0x94},
    {draw_sprite_blended_target_pixels, 25, 0x94},
    {draw_sprite_blended_target_pixels, 26, 0x94},
    {draw_sprite_blended_target_pixels, 23, 0x93},
    {draw_sprite_blended_target_pixels, 24, 0xa0},
    {draw_sprite_blended_target_pixels, 25, 0xad},
    {draw_sprite_blended_target_pixels, 26, 0xba},
    {draw_sprite_blended_target_pixels, 34, 0xda},
    {draw_sprite_blended_target_pixels, 35, 0xda},
    {draw_sprite_blended_target_pixels, 36, 0xb7},
    {draw_sprite_blended_target_pixels, 43, 0x94},
    {draw_sprite_blended_target_pixels, 44, 0x94},
    {draw_sprite_blended_target_pixels, 45, 0x94},
    {draw_sprite_blended_target_pixels, 46, 0x94},
    {draw_sprite_blended_target_pixels, 24, 0x70},
    {draw_sprite_blended_target_pixels, 25, 0x4d},
    {draw_sprite_blended_target_pixels, 26, 0x2a},
    {draw_sprite_blended_target_pixels, 33, 0x07},
    {draw_sprite_blended_target_pixels, 34, 0x4a},
    {draw_sprite_blended_target_pixels, 35, 0x80},
    {draw_sprite_blended_target_pixels, 36, 0x70},
    {draw_sprite_blended_target_pixels, 43, 0x2a},
    {draw_sprite_blended_target_pixels, 44, 0x07},
    {draw_sprite_blended_target_pixels, 45, 0xe4},
    {draw_sprite_blended_target_pixels, 46, 0x4d},
};
// End of reference cases xznnppwkks.
// clang-format on

// clang-format off
// Reference cases, generated: set yqntxgpqtj, 9 cases. Do not edit by hand.
enum DrawSpriteLitBuffer : int8_t { draw_sprite_lit_target, draw_sprite_lit_target_pixels, draw_sprite_lit_sprite, draw_sprite_lit_sprite_pixels, draw_sprite_lit_stream, draw_sprite_lit_children, draw_sprite_lit_child_a, draw_sprite_lit_child_b, draw_sprite_lit_blend_pixels, draw_sprite_lit_display, draw_sprite_lit_alpha, draw_sprite_lit_light, draw_sprite_lit_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteLitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteLitCase {
    const char* name{};
    DrawSpriteLitRef target_arg{};
    DrawSpriteLitRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t level{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteLitRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteLitRef sprite_data{};
    DrawSpriteLitRef sprite_aux{};
    DrawSpriteLitRef children_first{};
    DrawSpriteLitRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteLitRef child_a_data{};
    DrawSpriteLitRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteLitRef child_b_data{};
    DrawSpriteLitRef child_b_aux{};
    DrawSpriteLitRef display_alpha{};
    DrawSpriteLitRef display_light{};
    DrawSpriteLitRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_lit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawSpriteLitCase draw_sprite_lit_cases[] = {
    {"raw inside", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 4, 3, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_lit_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 0, 12},
    {"raw left and top clipped", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 0, 0, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_lit_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 12, 2},
    {"raw right and bottom clipped", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 9, 7, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {draw_sprite_lit_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 14, 1},
    {"raw outside", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 30, 3, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_lit_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 15, 0},
    {"rows inside", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 4, 3, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {draw_sprite_lit_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 15, 11},
    {"rows left clipped inside a run", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 0, 2, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {draw_sprite_lit_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 26, 6},
    {"rows top clipped", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 3, 2, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {draw_sprite_lit_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 32, 7},
    {"encoding two", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 4, 3, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {draw_sprite_lit_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 39, 11},
    {"composite", {draw_sprite_lit_target, 0}, {draw_sprite_lit_sprite, 0}, 4, 3, 3, 10, 8, 10, {draw_sprite_lit_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_lit_children, 0}, {-1, 0}, {draw_sprite_lit_child_a, 0}, {draw_sprite_lit_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_lit_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_lit_blend_pixels, 0}, {-1, 0}, {draw_sprite_lit_alpha, 0}, {draw_sprite_lit_light, 0}, {draw_sprite_lit_gray, 0}, 4u, 50, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteLitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteLitChange draw_sprite_lit_changes[] = {
    {draw_sprite_lit_target_pixels, 23, 0x3f},
    {draw_sprite_lit_target_pixels, 24, 0x2c},
    {draw_sprite_lit_target_pixels, 25, 0x19},
    {draw_sprite_lit_target_pixels, 26, 0x06},
    {draw_sprite_lit_target_pixels, 33, 0xf3},
    {draw_sprite_lit_target_pixels, 34, 0xe0},
    {draw_sprite_lit_target_pixels, 35, 0x3f},
    {draw_sprite_lit_target_pixels, 36, 0x2c},
    {draw_sprite_lit_target_pixels, 43, 0x06},
    {draw_sprite_lit_target_pixels, 44, 0xf3},
    {draw_sprite_lit_target_pixels, 45, 0xe0},
    {draw_sprite_lit_target_pixels, 46, 0x19},
    {draw_sprite_lit_target_pixels, 11, 0xe0},
    {draw_sprite_lit_target_pixels, 12, 0x19},
    {draw_sprite_lit_target_pixels, 68, 0x3f},
    {draw_sprite_lit_target_pixels, 23, 0x7f},
    {draw_sprite_lit_target_pixels, 24, 0x84},
    {draw_sprite_lit_target_pixels, 25, 0x89},
    {draw_sprite_lit_target_pixels, 26, 0x8e},
    {draw_sprite_lit_target_pixels, 34, 0xae},
    {draw_sprite_lit_target_pixels, 35, 0xae},
    {draw_sprite_lit_target_pixels, 36, 0x03},
    {draw_sprite_lit_target_pixels, 43, 0x58},
    {draw_sprite_lit_target_pixels, 44, 0x58},
    {draw_sprite_lit_target_pixels, 45, 0x58},
    {draw_sprite_lit_target_pixels, 46, 0x58},
    {draw_sprite_lit_target_pixels, 21, 0x89},
    {draw_sprite_lit_target_pixels, 22, 0x8e},
    {draw_sprite_lit_target_pixels, 31, 0xae},
    {draw_sprite_lit_target_pixels, 32, 0x03},
    {draw_sprite_lit_target_pixels, 41, 0x58},
    {draw_sprite_lit_target_pixels, 42, 0x58},
    {draw_sprite_lit_target_pixels, 14, 0xae},
    {draw_sprite_lit_target_pixels, 15, 0xae},
    {draw_sprite_lit_target_pixels, 16, 0x03},
    {draw_sprite_lit_target_pixels, 23, 0x58},
    {draw_sprite_lit_target_pixels, 24, 0x58},
    {draw_sprite_lit_target_pixels, 25, 0x58},
    {draw_sprite_lit_target_pixels, 26, 0x58},
    {draw_sprite_lit_target_pixels, 23, 0x7f},
    {draw_sprite_lit_target_pixels, 24, 0x84},
    {draw_sprite_lit_target_pixels, 25, 0x89},
    {draw_sprite_lit_target_pixels, 26, 0x8e},
    {draw_sprite_lit_target_pixels, 34, 0xae},
    {draw_sprite_lit_target_pixels, 35, 0xae},
    {draw_sprite_lit_target_pixels, 36, 0x03},
    {draw_sprite_lit_target_pixels, 43, 0x58},
    {draw_sprite_lit_target_pixels, 44, 0x58},
    {draw_sprite_lit_target_pixels, 45, 0x58},
    {draw_sprite_lit_target_pixels, 46, 0x58},
    {draw_sprite_lit_target_pixels, 24, 0x70},
    {draw_sprite_lit_target_pixels, 25, 0x4d},
    {draw_sprite_lit_target_pixels, 26, 0x2a},
    {draw_sprite_lit_target_pixels, 33, 0x07},
    {draw_sprite_lit_target_pixels, 34, 0x4a},
    {draw_sprite_lit_target_pixels, 35, 0x80},
    {draw_sprite_lit_target_pixels, 36, 0x70},
    {draw_sprite_lit_target_pixels, 43, 0x2a},
    {draw_sprite_lit_target_pixels, 44, 0x07},
    {draw_sprite_lit_target_pixels, 45, 0xe4},
    {draw_sprite_lit_target_pixels, 46, 0x4d},
};
// End of reference cases yqntxgpqtj.
// clang-format on

// clang-format off
// Reference cases, generated: set ntggypnggs, 9 cases. Do not edit by hand.
enum DrawSpriteGrayBuffer : int8_t { draw_sprite_gray_target, draw_sprite_gray_target_pixels, draw_sprite_gray_sprite, draw_sprite_gray_sprite_pixels, draw_sprite_gray_stream, draw_sprite_gray_children, draw_sprite_gray_child_a, draw_sprite_gray_child_b, draw_sprite_gray_blend_pixels, draw_sprite_gray_display, draw_sprite_gray_alpha, draw_sprite_gray_light, draw_sprite_gray_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteGrayRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteGrayCase {
    const char* name{};
    DrawSpriteGrayRef target_arg{};
    DrawSpriteGrayRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteGrayRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteGrayRef sprite_data{};
    DrawSpriteGrayRef sprite_aux{};
    DrawSpriteGrayRef children_first{};
    DrawSpriteGrayRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteGrayRef child_a_data{};
    DrawSpriteGrayRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteGrayRef child_b_data{};
    DrawSpriteGrayRef child_b_aux{};
    DrawSpriteGrayRef display_alpha{};
    DrawSpriteGrayRef display_light{};
    DrawSpriteGrayRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_gray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawSpriteGrayCase draw_sprite_gray_cases[] = {
    {"raw inside", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_gray_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 0, 10},
    {"raw left and top clipped", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 0, 0, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_gray_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 10, 2},
    {"raw right and bottom clipped", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 9, 7, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {draw_sprite_gray_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 12, 1},
    {"raw outside", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 30, 3, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_gray_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 0},
    {"rows inside", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {draw_sprite_gray_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 0},
    {"rows left clipped inside a run", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 0, 2, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {draw_sprite_gray_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 0},
    {"rows top clipped", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 3, 2, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {draw_sprite_gray_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 0},
    {"encoding two", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {draw_sprite_gray_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 0},
    {"composite", {draw_sprite_gray_target, 0}, {draw_sprite_gray_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_gray_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_gray_children, 0}, {-1, 0}, {draw_sprite_gray_child_a, 0}, {draw_sprite_gray_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {draw_sprite_gray_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_gray_blend_pixels, 0}, {-1, 0}, {draw_sprite_gray_alpha, 0}, {draw_sprite_gray_light, 0}, {draw_sprite_gray_gray, 0}, 4u, 13, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteGrayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteGrayChange draw_sprite_gray_changes[] = {
    {draw_sprite_gray_target_pixels, 24, 0x66},
    {draw_sprite_gray_target_pixels, 25, 0x66},
    {draw_sprite_gray_target_pixels, 26, 0x66},
    {draw_sprite_gray_target_pixels, 33, 0x66},
    {draw_sprite_gray_target_pixels, 34, 0x66},
    {draw_sprite_gray_target_pixels, 36, 0x66},
    {draw_sprite_gray_target_pixels, 43, 0x66},
    {draw_sprite_gray_target_pixels, 44, 0x66},
    {draw_sprite_gray_target_pixels, 45, 0x66},
    {draw_sprite_gray_target_pixels, 46, 0x66},
    {draw_sprite_gray_target_pixels, 11, 0x66},
    {draw_sprite_gray_target_pixels, 12, 0x66},
    {draw_sprite_gray_target_pixels, 68, 0x66},
    {draw_sprite_gray_target_pixels, 24, 0x66},
    {draw_sprite_gray_target_pixels, 25, 0x66},
    {draw_sprite_gray_target_pixels, 26, 0x66},
    {draw_sprite_gray_target_pixels, 33, 0x66},
    {draw_sprite_gray_target_pixels, 34, 0xcd},
    {draw_sprite_gray_target_pixels, 35, 0x66},
    {draw_sprite_gray_target_pixels, 36, 0x66},
    {draw_sprite_gray_target_pixels, 43, 0x66},
    {draw_sprite_gray_target_pixels, 44, 0x66},
    {draw_sprite_gray_target_pixels, 45, 0x66},
    {draw_sprite_gray_target_pixels, 46, 0x66},
};
// End of reference cases ntggypnggs.
// clang-format on

// clang-format off
// Reference cases, generated: set xpvkpxqwqg, 9 cases. Do not edit by hand.
enum EraseSpriteDitheredBuffer : int8_t { erase_sprite_dithered_target, erase_sprite_dithered_target_pixels, erase_sprite_dithered_sprite, erase_sprite_dithered_sprite_pixels, erase_sprite_dithered_stream, erase_sprite_dithered_children, erase_sprite_dithered_child_a, erase_sprite_dithered_child_b, erase_sprite_dithered_blend_pixels, erase_sprite_dithered_display, erase_sprite_dithered_alpha, erase_sprite_dithered_light, erase_sprite_dithered_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EraseSpriteDitheredRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EraseSpriteDitheredCase {
    const char* name{};
    EraseSpriteDitheredRef target_arg{};
    EraseSpriteDitheredRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t phase{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    EraseSpriteDitheredRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    EraseSpriteDitheredRef sprite_data{};
    EraseSpriteDitheredRef sprite_aux{};
    EraseSpriteDitheredRef children_first{};
    EraseSpriteDitheredRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    EraseSpriteDitheredRef child_a_data{};
    EraseSpriteDitheredRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    EraseSpriteDitheredRef child_b_data{};
    EraseSpriteDitheredRef child_b_aux{};
    EraseSpriteDitheredRef display_alpha{};
    EraseSpriteDitheredRef display_light{};
    EraseSpriteDitheredRef display_gray{};
    uint8_t display_flags{};
    /// Index into erase_sprite_dithered_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr EraseSpriteDitheredCase erase_sprite_dithered_cases[] = {
    {"raw inside", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 4, 3, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {erase_sprite_dithered_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 0, 5},
    {"raw left and top clipped", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 0, 0, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {erase_sprite_dithered_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 5, 1},
    {"raw right and bottom clipped", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 9, 7, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 178u, 0u, 0u, 0u, {erase_sprite_dithered_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"raw outside", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 30, 3, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {erase_sprite_dithered_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"rows inside", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 4, 3, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 1u, 0u, 0u, {erase_sprite_dithered_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"rows left clipped inside a run", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 0, 2, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 0u, 1u, 0u, 0u, {erase_sprite_dithered_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"rows top clipped", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 3, 2, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 0u, 1u, 0u, 0u, {erase_sprite_dithered_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"encoding two", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 4, 3, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 0u, 2u, 0u, 0u, {erase_sprite_dithered_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 0},
    {"composite", {erase_sprite_dithered_target, 0}, {erase_sprite_dithered_sprite, 0}, 4, 3, 1, 10, 8, 10, {erase_sprite_dithered_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {erase_sprite_dithered_children, 0}, {-1, 0}, {erase_sprite_dithered_child_a, 0}, {erase_sprite_dithered_child_b, 0}, 4u, 3u, 1, 1, 161u, 0u, 0u, 0u, {erase_sprite_dithered_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {erase_sprite_dithered_blend_pixels, 0}, {-1, 0}, {erase_sprite_dithered_alpha, 0}, {erase_sprite_dithered_light, 0}, {erase_sprite_dithered_gray, 0}, 4u, 6, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EraseSpriteDitheredChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EraseSpriteDitheredChange erase_sprite_dithered_changes[] = {
    {erase_sprite_dithered_target_pixels, 25, 0x00},
    {erase_sprite_dithered_target_pixels, 34, 0x00},
    {erase_sprite_dithered_target_pixels, 36, 0x00},
    {erase_sprite_dithered_target_pixels, 43, 0x00},
    {erase_sprite_dithered_target_pixels, 45, 0x00},
    {erase_sprite_dithered_target_pixels, 12, 0x00},
    {erase_sprite_dithered_target_pixels, 25, 0x00},
    {erase_sprite_dithered_target_pixels, 34, 0x00},
    {erase_sprite_dithered_target_pixels, 36, 0x00},
    {erase_sprite_dithered_target_pixels, 43, 0x00},
    {erase_sprite_dithered_target_pixels, 45, 0x00},
};
// End of reference cases xpvkpxqwqg.
// clang-format on

// clang-format off
// Reference cases, generated: set zwvsvwzmqh, 9 cases. Do not edit by hand.
enum DrawSpriteShadowBuffer : int8_t { draw_sprite_shadow_target, draw_sprite_shadow_target_pixels, draw_sprite_shadow_sprite, draw_sprite_shadow_sprite_pixels, draw_sprite_shadow_stream, draw_sprite_shadow_children, draw_sprite_shadow_child_a, draw_sprite_shadow_child_b, draw_sprite_shadow_blend_pixels, draw_sprite_shadow_display, draw_sprite_shadow_alpha, draw_sprite_shadow_light, draw_sprite_shadow_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSpriteShadowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawSpriteShadowCase {
    const char* name{};
    DrawSpriteShadowRef target_arg{};
    DrawSpriteShadowRef sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    DrawSpriteShadowRef target_pixels{};
    int32_t target_after_pixels{};
    int32_t target_before_origin{};
    int16_t target_origin_x{};
    int16_t target_origin_y{};
    int32_t target_clip_x1{};
    int32_t target_clip_y1{};
    int32_t target_clip_x2{};
    int32_t target_clip_y2{};
    uint32_t target_flags{};
    uint16_t sprite_width{};
    uint16_t sprite_height{};
    int16_t sprite_origin_x{};
    int16_t sprite_origin_y{};
    uint8_t sprite_key{};
    uint8_t sprite_encoding{};
    uint8_t sprite_child_count{};
    uint8_t sprite_child_draw_mode{};
    DrawSpriteShadowRef sprite_data{};
    DrawSpriteShadowRef sprite_aux{};
    DrawSpriteShadowRef children_first{};
    DrawSpriteShadowRef children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    DrawSpriteShadowRef child_a_data{};
    DrawSpriteShadowRef child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    DrawSpriteShadowRef child_b_data{};
    DrawSpriteShadowRef child_b_aux{};
    DrawSpriteShadowRef display_alpha{};
    DrawSpriteShadowRef display_light{};
    DrawSpriteShadowRef display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_shadow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawSpriteShadowCase draw_sprite_shadow_cases[] = {
    {"raw inside", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 0u, 0u, 0u, {draw_sprite_shadow_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 0, 10},
    {"raw left and top clipped", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 0, 0, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 0u, 0u, 0u, {draw_sprite_shadow_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 10, 2},
    {"raw right and bottom clipped", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 9, 7, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 0u, 0u, 0u, {draw_sprite_shadow_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 12, 1},
    {"rows inside", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 1u, 0u, 0u, {draw_sprite_shadow_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 13, 11},
    {"rows left clipped inside a run", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 0, 2, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 0, 78u, 1u, 0u, 0u, {draw_sprite_shadow_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 24, 6},
    {"rows top clipped", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 3, 2, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 0, 2, 78u, 1u, 0u, 0u, {draw_sprite_shadow_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 30, 7},
    {"encoding two", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 2u, 0u, 0u, {draw_sprite_shadow_stream, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 37, 11},
    {"composite", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 0u, 0u, 0, 0, 0u, 0u, 2u, 0u, {draw_sprite_shadow_children, 0}, {-1, 0}, {draw_sprite_shadow_child_a, 0}, {draw_sprite_shadow_child_b, 0}, 4u, 3u, 1, 1, 78u, 0u, 0u, 0u, {draw_sprite_shadow_sprite_pixels, 0}, {-1, 0}, 2u, 1u, 0, 0, 9u, 0u, 0u, 1u, {draw_sprite_shadow_blend_pixels, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 4u, 48, 10},
    {"flag bit clear", {draw_sprite_shadow_target, 0}, {draw_sprite_shadow_sprite, 0}, 4, 3, 10, 8, 10, {draw_sprite_shadow_target_pixels, 0}, 10000, -1, 0, 0, 1, 1, 8, 6, 1u, 4u, 3u, 1, 1, 78u, 0u, 0u, 0u, {draw_sprite_shadow_sprite_pixels, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {draw_sprite_shadow_alpha, 0}, {draw_sprite_shadow_light, 0}, {draw_sprite_shadow_gray, 0}, 251u, 58, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawSpriteShadowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawSpriteShadowChange draw_sprite_shadow_changes[] = {
    {draw_sprite_shadow_target_pixels, 23, 0x1f},
    {draw_sprite_shadow_target_pixels, 24, 0xef},
    {draw_sprite_shadow_target_pixels, 25, 0xa2},
    {draw_sprite_shadow_target_pixels, 26, 0x55},
    {draw_sprite_shadow_target_pixels, 34, 0x41},
    {draw_sprite_shadow_target_pixels, 35, 0x2e},
    {draw_sprite_shadow_target_pixels, 36, 0x1b},
    {draw_sprite_shadow_target_pixels, 43, 0x38},
    {draw_sprite_shadow_target_pixels, 45, 0x3c},
    {draw_sprite_shadow_target_pixels, 46, 0x59},
    {draw_sprite_shadow_target_pixels, 11, 0x3c},
    {draw_sprite_shadow_target_pixels, 12, 0x59},
    {draw_sprite_shadow_target_pixels, 68, 0x1f},
    {draw_sprite_shadow_target_pixels, 23, 0x1f},
    {draw_sprite_shadow_target_pixels, 24, 0x3c},
    {draw_sprite_shadow_target_pixels, 25, 0x59},
    {draw_sprite_shadow_target_pixels, 26, 0x76},
    {draw_sprite_shadow_target_pixels, 34, 0xef},
    {draw_sprite_shadow_target_pixels, 35, 0xef},
    {draw_sprite_shadow_target_pixels, 36, 0x0c},
    {draw_sprite_shadow_target_pixels, 43, 0x29},
    {draw_sprite_shadow_target_pixels, 44, 0x29},
    {draw_sprite_shadow_target_pixels, 45, 0x29},
    {draw_sprite_shadow_target_pixels, 46, 0x29},
    {draw_sprite_shadow_target_pixels, 21, 0x59},
    {draw_sprite_shadow_target_pixels, 22, 0x76},
    {draw_sprite_shadow_target_pixels, 31, 0xef},
    {draw_sprite_shadow_target_pixels, 32, 0x0c},
    {draw_sprite_shadow_target_pixels, 41, 0x29},
    {draw_sprite_shadow_target_pixels, 42, 0x29},
    {draw_sprite_shadow_target_pixels, 14, 0xef},
    {draw_sprite_shadow_target_pixels, 15, 0xef},
    {draw_sprite_shadow_target_pixels, 16, 0x0c},
    {draw_sprite_shadow_target_pixels, 23, 0x29},
    {draw_sprite_shadow_target_pixels, 24, 0x29},
    {draw_sprite_shadow_target_pixels, 25, 0x29},
    {draw_sprite_shadow_target_pixels, 26, 0x29},
    {draw_sprite_shadow_target_pixels, 23, 0x1f},
    {draw_sprite_shadow_target_pixels, 24, 0x3c},
    {draw_sprite_shadow_target_pixels, 25, 0x59},
    {draw_sprite_shadow_target_pixels, 26, 0x76},
    {draw_sprite_shadow_target_pixels, 34, 0xef},
    {draw_sprite_shadow_target_pixels, 35, 0xef},
    {draw_sprite_shadow_target_pixels, 36, 0x0c},
    {draw_sprite_shadow_target_pixels, 43, 0x29},
    {draw_sprite_shadow_target_pixels, 44, 0x29},
    {draw_sprite_shadow_target_pixels, 45, 0x29},
    {draw_sprite_shadow_target_pixels, 46, 0x29},
    {draw_sprite_shadow_target_pixels, 23, 0x1f},
    {draw_sprite_shadow_target_pixels, 24, 0xef},
    {draw_sprite_shadow_target_pixels, 25, 0xa2},
    {draw_sprite_shadow_target_pixels, 26, 0x55},
    {draw_sprite_shadow_target_pixels, 34, 0xf6},
    {draw_sprite_shadow_target_pixels, 35, 0xb4},
    {draw_sprite_shadow_target_pixels, 36, 0x1b},
    {draw_sprite_shadow_target_pixels, 43, 0x38},
    {draw_sprite_shadow_target_pixels, 45, 0x3c},
    {draw_sprite_shadow_target_pixels, 46, 0x59},
};
// End of reference cases zwvsvwzmqh.
// clang-format on

/// Lays out the buffers of a draw_sprite case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a draw_sprite_opaque case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite_opaque(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a draw_sprite_blended case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite_blended(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a draw_sprite_lit case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite_lit(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a draw_sprite_gray case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite_gray(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a erase_sprite_dithered case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_erase_sprite_dithered(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "a1b2c3d4e5f6a1b2d4e5f6c3");
    b.put_hex(4, 0, "05000ca1a2a3a40500030644005502000e66");
    b.put_hex(8, 0, "0102");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

/// Lays out the buffers of a draw_sprite_shadow case: each buffer's fill, the bytes
/// the description gave it, then the case's fields.
template <typename Case>
Buffers setup_draw_sprite_shadow(const Case& c) {
    Buffers b;
    b.add(48, 0x00);
    b.add(80, 0x33);
    b.add(24, 0x00);
    b.add(12, 0x00);
    b.add(19, 0x00);
    b.add(8, 0x00);
    b.add(24, 0x00);
    b.add(24, 0x00);
    b.add(2, 0x00);
    b.add(96, 0x00);
    b.add(65536, 0x00);
    b.add(65536, 0x00);
    b.add(256, 0x00);
    b.put_hex(3, 0, "50606f7e4e5a6b7c7d4e5152");
    b.put_hex(4, 0, "05000c505152530500030660006102000e62");
    b.put_hex(8, 0, "5556");
    fill_table(b, 10, Table::alpha);
    fill_table(b, 11, Table::light);
    fill_table(b, 12, Table::gray);
    b.put32(0, 0, c.target_width);
    b.put32(0, 4, c.target_height);
    b.put32(0, 8, c.target_pitch);
    b.put_ref(0, 12, c.target_pixels);
    b.put32(0, 16, c.target_after_pixels);
    b.put32(0, 20, c.target_before_origin);
    b.put16(0, 24, c.target_origin_x);
    b.put16(0, 26, c.target_origin_y);
    b.put32(0, 28, c.target_clip_x1);
    b.put32(0, 32, c.target_clip_y1);
    b.put32(0, 36, c.target_clip_x2);
    b.put32(0, 40, c.target_clip_y2);
    b.put32(0, 44, c.target_flags);
    b.put16(2, 0, c.sprite_width);
    b.put16(2, 2, c.sprite_height);
    b.put16(2, 4, c.sprite_origin_x);
    b.put16(2, 6, c.sprite_origin_y);
    b.put8(2, 8, c.sprite_key);
    b.put8(2, 9, c.sprite_encoding);
    b.put8(2, 10, c.sprite_child_count);
    b.put8(2, 11, c.sprite_child_draw_mode);
    b.put_ref(2, 16, c.sprite_data);
    b.put_ref(2, 20, c.sprite_aux);
    b.put_ref(5, 0, c.children_first);
    b.put_ref(5, 4, c.children_second);
    b.put16(6, 0, c.child_a_width);
    b.put16(6, 2, c.child_a_height);
    b.put16(6, 4, c.child_a_origin_x);
    b.put16(6, 6, c.child_a_origin_y);
    b.put8(6, 8, c.child_a_key);
    b.put8(6, 9, c.child_a_encoding);
    b.put8(6, 10, c.child_a_child_count);
    b.put8(6, 11, c.child_a_child_draw_mode);
    b.put_ref(6, 16, c.child_a_data);
    b.put_ref(6, 20, c.child_a_aux);
    b.put16(7, 0, c.child_b_width);
    b.put16(7, 2, c.child_b_height);
    b.put16(7, 4, c.child_b_origin_x);
    b.put16(7, 6, c.child_b_origin_y);
    b.put8(7, 8, c.child_b_key);
    b.put8(7, 9, c.child_b_encoding);
    b.put8(7, 10, c.child_b_child_count);
    b.put8(7, 11, c.child_b_child_draw_mode);
    b.put_ref(7, 16, c.child_b_data);
    b.put_ref(7, 20, c.child_b_aux);
    b.put_ref(9, 36, c.display_alpha);
    b.put_ref(9, 44, c.display_light);
    b.put_ref(9, 48, c.display_gray);
    b.put8(9, 80, c.display_flags);
    return b;
}

// The draw cases share one layout: the target surface, its pixels, the
// picture, and the display holding the tables (alpha, light and gray
// references and the flag byte).
constexpr size_t draw_target = 0;
constexpr size_t draw_sprite_record = 2;
constexpr size_t draw_display = 9;
constexpr size_t display_alpha_slot = 36;
constexpr size_t display_light_slot = 44;
constexpr size_t display_gray_slot = 48;
constexpr size_t display_flag_byte = 80;
// The display flag that lets the shadow draw run.
constexpr uint8_t display_shadow_flag = 0x04;

const uint8_t* display_table(Buffers& b, size_t slot) {
    return resolve_reference(&b, b.get32(draw_display, slot));
}

// What the keyed draw passes to the routine that draws alternating runs.
struct AlternatingCall {
    const uint8_t* pixels{};
    int32_t pitch{};
    core::PictureRect dst{};
    const uint8_t* runs{};
    core::PictureRect src{};
};

void check_sprite_draws() {
    for (const auto& c : draw_sprite_cases) {
        Buffers b = setup_draw_sprite(c);
        const Buffers before = b;
        const core::PictureAccess access = access_for(b);
        std::vector<AlternatingCall> calls;
        auto alternating = [&](core::PictureSurface& target,
                               const core::Picture& picture,
                               const core::PictureRect& dst,
                               const core::PictureRect& src) {
            if (picture.encoding != core::picture_encoding_alternating_runs) {
                return false;
            }
            calls.push_back(
                {access.pixels(target), target.pitch, dst, access.row_commands(picture), src}
            );
            return true;
        };
        drawing::draw_sprite(
            access,
            b.record<core::PictureSurface>(draw_target),
            &b.record<core::Picture>(draw_sprite_record),
            c.x,
            c.y,
            display_table(b, display_alpha_slot),
            (c.as_leaf & 0xffu) != 0,
            alternating
        );
        OA_CHECK(matches(before, b, draw_sprite_changes, c.first_change, c.change_count));
        OA_CHECK(calls.size() == c.call_count);
        for (size_t i = 0; i < calls.size() && i < c.call_count; ++i) {
            const auto& want = draw_sprite_calls[c.first_call + i];
            OA_CHECK(want.called == draw_sprite_calls_draw_alternating);
            OA_CHECK(
                calls[i].pixels ==
                resolve_reference(
                    &b, Buffers::reference(static_cast<size_t>(want.arguments[0].buffer), 0)
                )
            );
            OA_CHECK(calls[i].pitch == want.arguments[1].offset);
            OA_CHECK(
                calls[i].runs ==
                resolve_reference(
                    &b, Buffers::reference(static_cast<size_t>(want.arguments[3].buffer), 0)
                )
            );
            // The two rectangles the program passed on its stack, from the
            // recorded call log: destination 3, 2, 6, 4 and source 0, 0, 3, 2.
            OA_CHECK(
                calls[i].dst.x1 == 3 && calls[i].dst.y1 == 2 && calls[i].dst.x2 == 6 &&
                calls[i].dst.y2 == 4
            );
            OA_CHECK(
                calls[i].src.x1 == 0 && calls[i].src.y1 == 0 && calls[i].src.x2 == 3 &&
                calls[i].src.y2 == 2
            );
        }
    }
    check_cases(
        "draw_sprite_opaque",
        draw_sprite_opaque_cases,
        draw_sprite_opaque_changes,
        [](const auto& c) { return setup_draw_sprite_opaque(c); },
        [](Buffers& b, const auto& c) {
            drawing::draw_sprite_opaque(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                display_table(b, display_alpha_slot)
            );
        }
    );
    check_cases(
        "draw_sprite_blended",
        draw_sprite_blended_cases,
        draw_sprite_blended_changes,
        [](const auto& c) { return setup_draw_sprite_blended(c); },
        [](Buffers& b, const auto& c) {
            drawing::draw_sprite_blended(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                display_table(b, display_alpha_slot)
            );
        }
    );
    check_cases(
        "draw_sprite_lit",
        draw_sprite_lit_cases,
        draw_sprite_lit_changes,
        [](const auto& c) { return setup_draw_sprite_lit(c); },
        [](Buffers& b, const auto& c) {
            drawing::draw_sprite_lit(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                c.level,
                display_table(b, display_light_slot),
                display_table(b, display_alpha_slot)
            );
        }
    );
    check_cases(
        "draw_sprite_gray",
        draw_sprite_gray_cases,
        draw_sprite_gray_changes,
        [](const auto& c) { return setup_draw_sprite_gray(c); },
        [](Buffers& b, const auto& c) {
            drawing::draw_sprite_gray(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                display_table(b, display_gray_slot)
            );
        }
    );
    check_cases(
        "erase_sprite_dithered",
        erase_sprite_dithered_cases,
        erase_sprite_dithered_changes,
        [](const auto& c) { return setup_erase_sprite_dithered(c); },
        [](Buffers& b, const auto& c) {
            drawing::erase_sprite_dithered(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                c.phase
            );
        }
    );
    check_cases(
        "draw_sprite_shadow",
        draw_sprite_shadow_cases,
        draw_sprite_shadow_changes,
        [](const auto& c) { return setup_draw_sprite_shadow(c); },
        [](Buffers& b, const auto& c) {
            // The display flag gates the draw; the caller tests it.
            if ((b.bytes[draw_display][display_flag_byte] & display_shadow_flag) == 0) {
                return;
            }
            drawing::draw_sprite_shadow(
                access_for(b),
                b.record<core::PictureSurface>(draw_target),
                &b.record<core::Picture>(draw_sprite_record),
                c.x,
                c.y,
                display_table(b, display_light_slot),
                core::picture_light_ramp_base
            );
        }
    );
}

} // namespace

int main() {
    check_sprite_draws();
    return oa::test::check_exit_status();
}

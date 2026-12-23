// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One frame of a ring, a bolt and a beam from recorded cases, and the pixels
// it must give. The software bands (world_draws_test.cpp) and the card
// (full_sprites_test.cpp) both draw it.
#pragma once

#include "world_draws.hpp"

#include "oa/present/effects_shared/effects.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace oa::app::effect_cases {

// clang-format off
// Reference cases, generated: set smrzttnvhz, 1 case. Do not edit by hand.
enum FxRingBuffer : int8_t { fx_ring_frame, fx_ring_centre, fx_ring_label, fx_ring_game, fx_ring_verts, fx_ring_holder, fx_ring_device, fx_ring_methods, fx_ring_fonts, fx_ring_ui };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FxRingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FxRingCase {
    const char* name{};
    FxRingRef frame_ref{};
    FxRingRef centre_ref{};
    int32_t radius{};
    uint32_t colour{};
    FxRingRef label_ref{};
    int32_t place{};
    int32_t frame_x{};
    int32_t frame_z{};
    int32_t centre_x{};
    int32_t centre_y{};
    int32_t centre_z{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_right{};
    int32_t game_bottom{};
    FxRingRef device_methods{};
    uint32_t methods_submit{};
    uint32_t methods_state{};
    FxRingRef match_slot{};
    /// Index into fx_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FxRingCase fx_ring_cases[] = {
    {"small ring", {fx_ring_frame, 0}, {fx_ring_centre, 0}, 8, 4293927008u, {-1, 0}, 0, 0, 0, 2097152, 0, 2097152, 0, 0, 63, 63, {fx_ring_methods, 0}, 12225808u, 10700560u, {fx_ring_game, 0}, 0, 116, 0, 33},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FxRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FxRingChange fx_ring_changes[] = {
    {fx_ring_verts, 3, 0x42},
    {fx_ring_verts, 6, 0x20},
    {fx_ring_verts, 7, 0x42},
    {fx_ring_verts, 14, 0x80},
    {fx_ring_verts, 15, 0x3f},
    {fx_ring_verts, 16, 0x60},
    {fx_ring_verts, 17, 0x20},
    {fx_ring_verts, 18, 0xf0},
    {fx_ring_verts, 19, 0xff},
    {fx_ring_verts, 34, 0x18},
    {fx_ring_verts, 35, 0x42},
    {fx_ring_verts, 38, 0x10},
    {fx_ring_verts, 39, 0x42},
    {fx_ring_verts, 46, 0x80},
    {fx_ring_verts, 47, 0x3f},
    {fx_ring_verts, 48, 0x60},
    {fx_ring_verts, 49, 0x20},
    {fx_ring_verts, 50, 0xf0},
    {fx_ring_verts, 51, 0xff},
    {fx_ring_verts, 66, 0x18},
    {fx_ring_verts, 67, 0x42},
    {fx_ring_verts, 70, 0x10},
    {fx_ring_verts, 71, 0x42},
    {fx_ring_verts, 78, 0x80},
    {fx_ring_verts, 79, 0x3f},
    {fx_ring_verts, 80, 0x60},
    {fx_ring_verts, 81, 0x20},
    {fx_ring_verts, 82, 0xf0},
    {fx_ring_verts, 83, 0xff},
    {fx_ring_verts, 98, 0x18},
    {fx_ring_verts, 99, 0x42},
    {fx_ring_verts, 102, 0xe0},
    {fx_ring_verts, 103, 0x41},
    {fx_ring_verts, 110, 0x80},
    {fx_ring_verts, 111, 0x3f},
    {fx_ring_verts, 112, 0x60},
    {fx_ring_verts, 113, 0x20},
    {fx_ring_verts, 114, 0xf0},
    {fx_ring_verts, 115, 0xff},
    {fx_ring_verts, 130, 0x18},
    {fx_ring_verts, 131, 0x42},
    {fx_ring_verts, 134, 0xe0},
    {fx_ring_verts, 135, 0x41},
    {fx_ring_verts, 142, 0x80},
    {fx_ring_verts, 143, 0x3f},
    {fx_ring_verts, 144, 0x60},
    {fx_ring_verts, 145, 0x20},
    {fx_ring_verts, 146, 0xf0},
    {fx_ring_verts, 147, 0xff},
    {fx_ring_verts, 163, 0x42},
    {fx_ring_verts, 166, 0xc0},
    {fx_ring_verts, 167, 0x41},
    {fx_ring_verts, 174, 0x80},
    {fx_ring_verts, 175, 0x3f},
    {fx_ring_verts, 176, 0x60},
    {fx_ring_verts, 177, 0x20},
    {fx_ring_verts, 178, 0xf0},
    {fx_ring_verts, 179, 0xff},
    {fx_ring_verts, 195, 0x42},
    {fx_ring_verts, 198, 0xc0},
    {fx_ring_verts, 199, 0x41},
    {fx_ring_verts, 206, 0x80},
    {fx_ring_verts, 207, 0x3f},
    {fx_ring_verts, 208, 0x60},
    {fx_ring_verts, 209, 0x20},
    {fx_ring_verts, 210, 0xf0},
    {fx_ring_verts, 211, 0xff},
    {fx_ring_verts, 226, 0xc8},
    {fx_ring_verts, 227, 0x41},
    {fx_ring_verts, 230, 0xd8},
    {fx_ring_verts, 231, 0x41},
    {fx_ring_verts, 238, 0x80},
    {fx_ring_verts, 239, 0x3f},
    {fx_ring_verts, 240, 0x60},
    {fx_ring_verts, 241, 0x20},
    {fx_ring_verts, 242, 0xf0},
    {fx_ring_verts, 243, 0xff},
    {fx_ring_verts, 258, 0xc8},
    {fx_ring_verts, 259, 0x41},
    {fx_ring_verts, 262, 0xd8},
    {fx_ring_verts, 263, 0x41},
    {fx_ring_verts, 270, 0x80},
    {fx_ring_verts, 271, 0x3f},
    {fx_ring_verts, 272, 0x60},
    {fx_ring_verts, 273, 0x20},
    {fx_ring_verts, 274, 0xf0},
    {fx_ring_verts, 275, 0xff},
    {fx_ring_verts, 290, 0xc8},
    {fx_ring_verts, 291, 0x41},
    {fx_ring_verts, 294, 0x0c},
    {fx_ring_verts, 295, 0x42},
    {fx_ring_verts, 302, 0x80},
    {fx_ring_verts, 303, 0x3f},
    {fx_ring_verts, 304, 0x60},
    {fx_ring_verts, 305, 0x20},
    {fx_ring_verts, 306, 0xf0},
    {fx_ring_verts, 307, 0xff},
    {fx_ring_verts, 322, 0xc8},
    {fx_ring_verts, 323, 0x41},
    {fx_ring_verts, 326, 0x0c},
    {fx_ring_verts, 327, 0x42},
    {fx_ring_verts, 334, 0x80},
    {fx_ring_verts, 335, 0x3f},
    {fx_ring_verts, 336, 0x60},
    {fx_ring_verts, 337, 0x20},
    {fx_ring_verts, 338, 0xf0},
    {fx_ring_verts, 339, 0xff},
    {fx_ring_verts, 355, 0x42},
    {fx_ring_verts, 358, 0x20},
    {fx_ring_verts, 359, 0x42},
    {fx_ring_verts, 366, 0x80},
    {fx_ring_verts, 367, 0x3f},
    {fx_ring_verts, 368, 0x60},
    {fx_ring_verts, 369, 0x20},
    {fx_ring_verts, 370, 0xf0},
    {fx_ring_verts, 371, 0xff},
};
enum FxRingCalled : uint8_t { fx_ring_calls_ground, fx_ring_calls_allocate, fx_ring_calls_construct, fx_ring_calls_release, fx_ring_calls_holder, fx_ring_calls_acquire, fx_ring_calls_leave, fx_ring_calls_state, fx_ring_calls_submit, fx_ring_calls_fonts, fx_ring_calls_lock, fx_ring_calls_text, fx_ring_calls_unlock };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FxRingCall {
    FxRingCalled called{};
    uint8_t argument_count{};
    FxRingRef arguments[4]{};
    FxRingRef result{};
};
inline constexpr FxRingCall fx_ring_calls[] = {
    {fx_ring_calls_allocate, 1, {{-1, 384}}, {fx_ring_verts, 0}},
    {fx_ring_calls_construct, 4, {{fx_ring_verts, 0}, {-1, 32}, {-1, 12}, {-3, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_ground, 1, {{-2, 0}}, {-1, 0}},
    {fx_ring_calls_holder, 0, {}, {fx_ring_holder, 0}},
    {fx_ring_calls_acquire, 1, {{fx_ring_holder, 0}}, {fx_ring_device, 0}},
    {fx_ring_calls_state, 3, {{fx_ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fx_ring_calls_submit, 4, {{fx_ring_device, 0}, {-1, 2}, {fx_ring_verts, 0}, {-1, 12}}, {-1, 0}},
    {fx_ring_calls_holder, 0, {}, {fx_ring_holder, 0}},
    {fx_ring_calls_leave, 1, {{fx_ring_holder, 0}}, {-1, 0}},
    {fx_ring_calls_release, 1, {{fx_ring_verts, 0}}, {-1, 0}},
};
// End of reference cases smrzttnvhz.

// Reference cases, generated: set rxxwsxmxxt, 1 case. Do not edit by hand.
enum FxBoltBuffer : int8_t { fx_bolt_start, fx_bolt_end, fx_bolt_style, fx_bolt_game, fx_bolt_points, fx_bolt_device, fx_bolt_holder };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FxBoltRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FxBoltCase {
    const char* name{};
    FxBoltRef arg_start{};
    FxBoltRef arg_end{};
    FxBoltRef arg_style{};
    int32_t start_pos[3]{};
    int32_t end_pos[3]{};
    int32_t style_passes{};
    int32_t style_amplitude{};
    uint32_t style_colours[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    FxBoltRef match_ref{};
    /// Index into fx_bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FxBoltCase fx_bolt_cases[] = {
    {"one horizontal segment", {fx_bolt_start, 0}, {fx_bolt_end, 0}, {fx_bolt_style, 0}, {655360, 0, 524288}, {1179648, 0, 524288}, 1, 0, {4293927008u, 4278255360u, 4278190335u}, 0, 0, {0, 0, 64, 64}, {fx_bolt_game, 0}, 0, 4, 0, 17},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FxBoltChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FxBoltChange fx_bolt_changes[] = {
    {fx_bolt_points, 0, 0x0a},
    {fx_bolt_points, 4, 0x08},
    {fx_bolt_points, 64, 0x12},
    {fx_bolt_points, 68, 0x08},
};
enum FxBoltCalled : uint8_t { fx_bolt_calls_alloc, fx_bolt_calls_holder, fx_bolt_calls_enter, fx_bolt_calls_state, fx_bolt_calls_draw, fx_bolt_calls_leave, fx_bolt_calls_blend, fx_bolt_calls_split, fx_bolt_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FxBoltCall {
    FxBoltCalled called{};
    uint8_t argument_count{};
    FxBoltRef arguments[4]{};
    FxBoltRef result{};
};
inline constexpr FxBoltCall fx_bolt_calls[] = {
    {fx_bolt_calls_alloc, 1, {{-1, 72}}, {fx_bolt_points, 0}},
    {fx_bolt_calls_holder, 0, {}, {fx_bolt_holder, 0}},
    {fx_bolt_calls_enter, 1, {{fx_bolt_holder, 0}}, {fx_bolt_device, 0}},
    {fx_bolt_calls_state, 3, {{fx_bolt_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fx_bolt_calls_blend, 2, {{fx_bolt_device, 0}, {-1, 4}}, {-1, 0}},
    {fx_bolt_calls_split, 4, {{fx_bolt_points, 0}, {-1, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_draw, 4, {{fx_bolt_device, 0}, {-1, 2}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {fx_bolt_calls_holder, 0, {}, {fx_bolt_holder, 0}},
    {fx_bolt_calls_leave, 1, {{fx_bolt_holder, 0}}, {-1, 0}},
    {fx_bolt_calls_free, 1, {{fx_bolt_points, 0}}, {-1, 0}},
};
// End of reference cases rxxwsxmxxt.

// Reference cases, generated: set gjqtkpxjgv, 1 case. Do not edit by hand.
enum FxBeamBuffer : int8_t { fx_beam_kind, fx_beam_shot, fx_beam_weapon, fx_beam_owner, fx_beam_game, fx_beam_texture, fx_beam_points, fx_beam_device, fx_beam_holder };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FxBeamRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FxBeamCase {
    const char* name{};
    FxBeamRef arg_kind{};
    FxBeamRef arg_shot{};
    int32_t kind_passes{};
    int32_t kind_amplitude{};
    uint32_t kind_colours[3]{};
    FxBeamRef shot_weapon{};
    FxBeamRef shot_owner{};
    uint32_t shot_flags{};
    int32_t shot_live[3]{};
    FxBeamRef shot_effect{};
    uint32_t shot_ready{};
    uint16_t shot_frame{};
    uint32_t shot_sequence{};
    int32_t weapon_art{};
    int32_t owner_pos[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    uint8_t game_seat{};
    uint32_t game_tick{};
    int32_t game_size[2]{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_stride{};
    int32_t texture_rows{};
    int32_t texture_handle{};
    FxBeamRef match_ref{};
    /// Index into fx_beam_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fx_beam_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FxBeamCase fx_beam_cases[] = {
    {"horizontal", {fx_beam_kind, 0}, {fx_beam_shot, 0}, 1, 7, {4278264645u, 3995288935u, 2151961958u}, {fx_beam_weapon, 0}, {fx_beam_owner, 0}, 2774204411u, {67764241, 89, 70385686}, {fx_beam_texture, 0}, 7u, 1u, 39u, 0, {73990161, 89, 70385686}, 1029, 1027, {-5, -5, 100, 100}, 2u, 7u, {120, 84}, 13, 9, 32, 16, 8765, {fx_beam_game, 0}, 0, 7, 0, 19},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FxBeamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FxBeamChange fx_beam_changes[] = {
    {fx_beam_shot, 16, 0x11},
    {fx_beam_shot, 18, 0x69},
    {fx_beam_shot, 19, 0x04},
    {fx_beam_shot, 20, 0x59},
    {fx_beam_shot, 24, 0x16},
    {fx_beam_shot, 26, 0x32},
    {fx_beam_shot, 27, 0x04},
};
enum FxBeamCalled : uint8_t { fx_beam_calls_query, fx_beam_calls_inside, fx_beam_calls_seen, fx_beam_calls_frame, fx_beam_calls_sprite, fx_beam_calls_expand, fx_beam_calls_holder, fx_beam_calls_enter, fx_beam_calls_state, fx_beam_calls_draw, fx_beam_calls_leave, fx_beam_calls_alloc, fx_beam_calls_blend, fx_beam_calls_split, fx_beam_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FxBeamCall {
    FxBeamCalled called{};
    uint8_t argument_count{};
    FxBeamRef arguments[4]{};
    FxBeamRef result{};
};
inline constexpr FxBeamCall fx_beam_calls[] = {
    {fx_beam_calls_query, 4, {{fx_beam_owner, 0}, {fx_beam_shot, 16}, {-1, 693550850}, {-1, 4294967295}}, {-1, 0}},
    {fx_beam_calls_inside, 1, {{fx_beam_shot, 16}}, {-1, 1}},
    {fx_beam_calls_seen, 2, {{fx_beam_game, 9764}, {fx_beam_shot, 16}}, {-1, 1}},
    {fx_beam_calls_expand, 1, {{fx_beam_texture, 0}}, {-1, 0}},
    {fx_beam_calls_holder, 0, {}, {fx_beam_holder, 0}},
    {fx_beam_calls_enter, 1, {{fx_beam_holder, 0}}, {fx_beam_device, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 17}, {-1, 2}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 18}, {-1, 2}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 1}, {-1, 8765}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 21}, {-1, 1}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {fx_beam_calls_draw, 4, {{fx_beam_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 17}, {-1, 1}}, {-1, 0}},
    {fx_beam_calls_state, 3, {{fx_beam_device, 0}, {-1, 18}, {-1, 1}}, {-1, 0}},
    {fx_beam_calls_holder, 0, {}, {fx_beam_holder, 0}},
    {fx_beam_calls_leave, 1, {{fx_beam_holder, 0}}, {-1, 0}},
};
// End of reference cases gjqtkpxjgv.
// clang-format on

/// Returns the red, green and blue of a recorded vertex colour.
///
/// @param packed the colour, alpha in the highest byte, then red, green, blue
/// @return the three channels
inline std::array<uint8_t, 3> recorded_rgb(uint32_t packed) {
    return {
        static_cast<uint8_t>((packed >> 16) & 0xffU),
        static_cast<uint8_t>((packed >> 8) & 0xffU),
        static_cast<uint8_t>(packed & 0xffU)
    };
}

/// Returns the bytes a recorded case left in one buffer, 0 where it wrote none.
///
/// @param changes the case's changed bytes
/// @param buffer the buffer
/// @return the bytes, to three past the last one changed
inline std::vector<uint8_t> recorded_bytes(auto const& changes, int8_t buffer) {
    uint32_t last = 0;
    bool any = false;
    for (const auto& change : changes) {
        if (change.buffer != buffer)
            continue;
        last = std::max(last, change.offset);
        any = true;
    }
    OA_CHECK(any);
    std::vector<uint8_t> bytes(any ? static_cast<std::size_t>(last) + 4U : 0U);
    for (const auto& change : changes)
        if (change.buffer == buffer)
            bytes[change.offset] = change.value;
    return bytes;
}

/// The recorded ring, bolt and beam. The ring's points are the positions read
/// from the ring block. The bolt's centre is the two positions read from the
/// bolt block, and its three colours are that case's colours. The beam's quad
/// corners are written below: the block does not carry them.
class RecordedPrimitives {
  public:

    /// Appends the three draws to an empty list, which points at this object's
    /// picture.
    ///
    /// @param list the list
    void append_to(WorldDrawList& list) {
        const std::vector<uint8_t> verts = recorded_bytes(fx_ring_changes, fx_ring_verts);
        // A vertex is 32 bytes. The last one ends at its colour, so the buffer
        // stops there rather than at the next vertex.
        for (std::size_t index = 0; index + 20U <= verts.size(); index += 32U) {
            Placed placed;
            std::memcpy(&placed.x, verts.data() + index, sizeof(placed.x));
            std::memcpy(&placed.y, verts.data() + index + 4U, sizeof(placed.y));
            std::memcpy(&placed.color, verts.data() + index + 16U, sizeof(placed.color));
            if (placed.x == 0.F && placed.y == 0.F && placed.color == 0)
                continue;
            ring_points_.push_back(placed);
        }
        OA_CHECK(ring_points_.size() >= 2 && ring_points_.size() % 2U == 0);
        ring_colour_ = recorded_rgb(ring_points_.front().color);
        OA_CHECK(ring_colour_ == recorded_rgb(fx_ring_cases[0].colour));
        for (const Placed& placed : ring_points_)
            OA_CHECK(recorded_rgb(placed.color) == ring_colour_);

        const std::vector<uint8_t> point_bytes = recorded_bytes(fx_bolt_changes, fx_bolt_points);
        for (std::size_t offset = 0; offset + 8U <= point_bytes.size(); offset += 8U) {
            ScreenPoint point;
            std::memcpy(&point.x, point_bytes.data() + offset, sizeof(point.x));
            std::memcpy(&point.y, point_bytes.data() + offset + 4U, sizeof(point.y));
            if (point.x != 0 || point.y != 0)
                bolt_points_.push_back(point);
        }
        OA_CHECK(bolt_points_.size() == 2);
        bolt_inner_ = recorded_rgb(fx_bolt_cases[0].style_colours[0]);
        bolt_middle_ = recorded_rgb(fx_bolt_cases[0].style_colours[1]);
        bolt_outer_ = recorded_rgb(fx_bolt_cases[0].style_colours[2]);

        // The generated block does not carry the quad's corners. These four are
        // the horizontal quad, in the order the draw submitted them.
        constexpr float recorded_beam_x[]{5.F, 100.F, 100.F, 5.F};
        constexpr float recorded_beam_y[]{43.F, 43.F, 51.F, 51.F};
        const int32_t recorded_height = fx_beam_cases[0].texture_height;
        const int32_t recorded_half = recorded_height / 2;
        const auto recorded_corners = present::effects::beam_corners(
            {static_cast<int32_t>(recorded_beam_x[0]),
             static_cast<int32_t>(recorded_beam_y[0]) + recorded_half},
            {static_cast<int32_t>(recorded_beam_x[1]),
             static_cast<int32_t>(recorded_beam_y[1]) + recorded_half},
            recorded_height
        );
        for (std::size_t index = 0; index < 4; ++index) {
            OA_CHECK(recorded_corners[index].x == recorded_beam_x[index]);
            OA_CHECK(recorded_corners[index].y == recorded_beam_y[index]);
        }

        beam_picture_.pixels = beam_words.data();
        beam_picture_.width = 1;
        beam_picture_.height = 2;
        for (const Placed& placed : ring_points_) {
            PathPoint path;
            OA_CHECK(placed.x == static_cast<float>(static_cast<int32_t>(placed.x)));
            OA_CHECK(placed.y == static_cast<float>(static_cast<int32_t>(placed.y)));
            path.place = {static_cast<int32_t>(placed.x), static_cast<int32_t>(placed.y)};
            list.path_points.push_back(path);
        }
        RingDraw ring;
        ring.count = static_cast<uint32_t>(list.path_points.size());
        ring.color = ring_colour_;
        list.rings.push_back(ring);
        add_world_draw(list, WorldDrawKind::ring, 0);
        const uint32_t bolt_first = static_cast<uint32_t>(list.path_points.size());
        for (const ScreenPoint& point : bolt_points_) {
            PathPoint path;
            path.place = {point.x, point.y};
            list.path_points.push_back(path);
        }
        BoltDraw bolt;
        bolt.first = bolt_first;
        bolt.count = static_cast<uint32_t>(bolt_points_.size());
        bolt.inner = bolt_inner_;
        bolt.middle = bolt_middle_;
        bolt.outer = bolt_outer_;
        list.bolts.push_back(bolt);
        add_world_draw(list, WorldDrawKind::bolt, 0);
        BeamDraw beam;
        beam.from = {8, 20};
        beam.to = {24, 20};
        beam.picture = &beam_picture_;
        list.beams.push_back(beam);
        add_world_draw(list, WorldDrawKind::beam, 0);
    }

    /// Checks the pixels the three draws must give on black.
    ///
    /// @param at returns the RGB pixel at a column and a row of the frame
    template <class At>
    void check(const At& at) const {
        // Every colour nibble is the high nibble of its channel, and full
        // alpha hides what is under it.
        constexpr std::array<uint8_t, 3> beam_colour{240, 240, 0};
        constexpr std::array<uint8_t, 3> black{0, 0, 0};
        for (const Placed& placed : ring_points_) {
            const auto column = static_cast<int32_t>(placed.x);
            const auto row = static_cast<int32_t>(placed.y);
            OA_CHECK(at(column, row) == ring_colour_);
        }
        const int32_t x0 = bolt_points_[0].x;
        const int32_t x1 = bolt_points_[1].x;
        const int32_t y = bolt_points_[0].y;
        for (int32_t x = std::min(x0, x1); x <= std::max(x0, x1); ++x) {
            OA_CHECK(at(x, y) == bolt_inner_);
            OA_CHECK(at(x, y - 1) == bolt_middle_);
            OA_CHECK(at(x, y + 1) == bolt_middle_);
            OA_CHECK(at(x, y - 2) == bolt_outer_);
            OA_CHECK(at(x, y + 2) == bolt_outer_);
        }
        OA_CHECK(at(x0 - 1, y) == black);
        OA_CHECK(at(x0, y - 3) == black);
        OA_CHECK(at(16, 20) == beam_colour);
        OA_CHECK(at(16, 19) == beam_colour);
        OA_CHECK(at(16, 18) == black);
        OA_CHECK(at(4, 20) == black);
    }

  private:

    struct Placed {
        float x{};
        float y{};
        uint32_t color{};
    };

    struct ScreenPoint {
        int32_t x{};
        int32_t y{};
    };

    static constexpr std::array<uint16_t, 2> beam_words{0xFFF0, 0xFFF0};
    std::vector<Placed> ring_points_;
    std::vector<ScreenPoint> bolt_points_;
    std::array<uint8_t, 3> ring_colour_{};
    std::array<uint8_t, 3> bolt_inner_{};
    std::array<uint8_t, 3> bolt_middle_{};
    std::array<uint8_t, 3> bolt_outer_{};
    PackedPicture beam_picture_{};
};

} // namespace oa::app::effect_cases

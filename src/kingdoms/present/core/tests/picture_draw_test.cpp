// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's 8-bit picture draws through the shared drawing code
// (oa/present/drawing), against the game's own results.
#include "picture_cases.hpp"

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/present/drawing/sprite.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/picture_draw_test.txt"};

enum DrawSpriteBuffer : int8_t { draw_sprite_target, draw_sprite_target_pixels, draw_sprite_sprite, draw_sprite_sprite_pixels, draw_sprite_stream, draw_sprite_children, draw_sprite_child_a, draw_sprite_child_b, draw_sprite_blend_pixels, draw_sprite_display, draw_sprite_alpha, draw_sprite_light, draw_sprite_gray };

struct DrawSpriteCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    uint32_t as_leaf{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawSpriteCalled : uint8_t { draw_sprite_calls_draw_alternating };

inline const auto& draw_sprite_cases = reference_file.cases<DrawSpriteCase, 12>("draw_sprite");
inline const auto& draw_sprite_changes = reference_file.changes<72>("draw_sprite");
inline const auto& draw_sprite_calls = reference_file.calls<DrawSpriteCalled, 5, 1>("draw_sprite");

// clang-format on

// clang-format off
enum DrawSpriteOpaqueBuffer : int8_t { draw_sprite_opaque_target, draw_sprite_opaque_target_pixels, draw_sprite_opaque_sprite, draw_sprite_opaque_sprite_pixels, draw_sprite_opaque_stream, draw_sprite_opaque_children, draw_sprite_opaque_child_a, draw_sprite_opaque_child_b, draw_sprite_opaque_blend_pixels, draw_sprite_opaque_display, draw_sprite_opaque_alpha, draw_sprite_opaque_light, draw_sprite_opaque_gray };

struct DrawSpriteOpaqueCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_opaque_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& draw_sprite_opaque_cases = reference_file.cases<DrawSpriteOpaqueCase, 9>("draw_sprite_opaque");
inline const auto& draw_sprite_opaque_changes = reference_file.changes<61>("draw_sprite_opaque");

// clang-format on

// clang-format off
enum DrawSpriteBlendedBuffer : int8_t { draw_sprite_blended_target, draw_sprite_blended_target_pixels, draw_sprite_blended_sprite, draw_sprite_blended_sprite_pixels, draw_sprite_blended_stream, draw_sprite_blended_children, draw_sprite_blended_child_a, draw_sprite_blended_child_b, draw_sprite_blended_blend_pixels, draw_sprite_blended_display, draw_sprite_blended_alpha, draw_sprite_blended_light, draw_sprite_blended_gray };

struct DrawSpriteBlendedCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_blended_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& draw_sprite_blended_cases = reference_file.cases<DrawSpriteBlendedCase, 9>("draw_sprite_blended");
inline const auto& draw_sprite_blended_changes = reference_file.changes<59>("draw_sprite_blended");

// clang-format on

// clang-format off
enum DrawSpriteLitBuffer : int8_t { draw_sprite_lit_target, draw_sprite_lit_target_pixels, draw_sprite_lit_sprite, draw_sprite_lit_sprite_pixels, draw_sprite_lit_stream, draw_sprite_lit_children, draw_sprite_lit_child_a, draw_sprite_lit_child_b, draw_sprite_lit_blend_pixels, draw_sprite_lit_display, draw_sprite_lit_alpha, draw_sprite_lit_light, draw_sprite_lit_gray };

struct DrawSpriteLitCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t level{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_lit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& draw_sprite_lit_cases = reference_file.cases<DrawSpriteLitCase, 9>("draw_sprite_lit");
inline const auto& draw_sprite_lit_changes = reference_file.changes<61>("draw_sprite_lit");

// clang-format on

// clang-format off
enum DrawSpriteGrayBuffer : int8_t { draw_sprite_gray_target, draw_sprite_gray_target_pixels, draw_sprite_gray_sprite, draw_sprite_gray_sprite_pixels, draw_sprite_gray_stream, draw_sprite_gray_children, draw_sprite_gray_child_a, draw_sprite_gray_child_b, draw_sprite_gray_blend_pixels, draw_sprite_gray_display, draw_sprite_gray_alpha, draw_sprite_gray_light, draw_sprite_gray_gray };

struct DrawSpriteGrayCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_gray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& draw_sprite_gray_cases = reference_file.cases<DrawSpriteGrayCase, 9>("draw_sprite_gray");
inline const auto& draw_sprite_gray_changes = reference_file.changes<24>("draw_sprite_gray");

// clang-format on

// clang-format off
enum EraseSpriteDitheredBuffer : int8_t { erase_sprite_dithered_target, erase_sprite_dithered_target_pixels, erase_sprite_dithered_sprite, erase_sprite_dithered_sprite_pixels, erase_sprite_dithered_stream, erase_sprite_dithered_children, erase_sprite_dithered_child_a, erase_sprite_dithered_child_b, erase_sprite_dithered_blend_pixels, erase_sprite_dithered_display, erase_sprite_dithered_alpha, erase_sprite_dithered_light, erase_sprite_dithered_gray };

struct EraseSpriteDitheredCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t phase{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into erase_sprite_dithered_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& erase_sprite_dithered_cases = reference_file.cases<EraseSpriteDitheredCase, 9>("erase_sprite_dithered");
inline const auto& erase_sprite_dithered_changes = reference_file.changes<11>("erase_sprite_dithered");

// clang-format on

// clang-format off
enum DrawSpriteShadowBuffer : int8_t { draw_sprite_shadow_target, draw_sprite_shadow_target_pixels, draw_sprite_shadow_sprite, draw_sprite_shadow_sprite_pixels, draw_sprite_shadow_stream, draw_sprite_shadow_children, draw_sprite_shadow_child_a, draw_sprite_shadow_child_b, draw_sprite_shadow_blend_pixels, draw_sprite_shadow_display, draw_sprite_shadow_alpha, draw_sprite_shadow_light, draw_sprite_shadow_gray };

struct DrawSpriteShadowCase {
    const char* name{};
    oa::test::Ref target_arg{};
    oa::test::Ref sprite_arg{};
    int32_t x{};
    int32_t y{};
    int32_t target_width{};
    int32_t target_height{};
    int32_t target_pitch{};
    oa::test::Ref target_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    oa::test::Ref children_first{};
    oa::test::Ref children_second{};
    uint16_t child_a_width{};
    uint16_t child_a_height{};
    int16_t child_a_origin_x{};
    int16_t child_a_origin_y{};
    uint8_t child_a_key{};
    uint8_t child_a_encoding{};
    uint8_t child_a_child_count{};
    uint8_t child_a_child_draw_mode{};
    oa::test::Ref child_a_data{};
    oa::test::Ref child_a_aux{};
    uint16_t child_b_width{};
    uint16_t child_b_height{};
    int16_t child_b_origin_x{};
    int16_t child_b_origin_y{};
    uint8_t child_b_key{};
    uint8_t child_b_encoding{};
    uint8_t child_b_child_count{};
    uint8_t child_b_child_draw_mode{};
    oa::test::Ref child_b_data{};
    oa::test::Ref child_b_aux{};
    oa::test::Ref display_alpha{};
    oa::test::Ref display_light{};
    oa::test::Ref display_gray{};
    uint8_t display_flags{};
    /// Index into draw_sprite_shadow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& draw_sprite_shadow_cases = reference_file.cases<DrawSpriteShadowCase, 9>("draw_sprite_shadow");
inline const auto& draw_sprite_shadow_changes = reference_file.changes<58>("draw_sprite_shadow");

// clang-format on

/// What a picture of the draw cases holds at first, as hexadecimal digits.
struct SpriteData {
    const char* pixels{};       ///< the picture's own bytes
    const char* stream{};       ///< the same picture as row commands
    const char* blend_pixels{}; ///< the picture that is drawn through the alpha table
};

constexpr SpriteData sprite_data{
    "a1b2c3d4e5f6a1b2d4e5f6c3", "05000ca1a2a3a40500030644005502000e66", "0102"
};
/// The shadow cases hold other bytes: colours of the light ramp.
constexpr SpriteData shadow_data{
    "50606f7e4e5a6b7c7d4e5152", "05000c505152530500030660006102000e62", "5556"
};

/// Lays out one draw case.
template <typename Case>
Buffers setup_sprite(const Case& c, const SpriteData& data = sprite_data) {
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
    b.put_hex(3, 0, data.pixels);
    b.put_hex(4, 0, data.stream);
    b.put_hex(8, 0, data.blend_pixels);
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
// The first colour of the light ramp, which picks the row of the light table.
constexpr int32_t light_ramp_base = 0x4f;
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
        Buffers b = setup_sprite(c);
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
        [](const auto& c) { return setup_sprite(c); },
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
        [](const auto& c) { return setup_sprite(c); },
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
        [](const auto& c) { return setup_sprite(c); },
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
        [](const auto& c) { return setup_sprite(c); },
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
        [](const auto& c) { return setup_sprite(c); },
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
        [](const auto& c) { return setup_sprite(c, shadow_data); },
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
                light_ramp_base
            );
        }
    );
}

} // namespace

int main() {
    check_sprite_draws();
    return oa::test::check_exit_status();
}

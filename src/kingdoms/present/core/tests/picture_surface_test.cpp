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
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/picture_surface_test.txt"};

enum TrimToClipBuffer : int8_t { trim_to_clip_src, trim_to_clip_dst, trim_to_clip_clip };

struct TrimToClipCase {
    const char* name{};
    oa::test::Ref src_arg{};
    oa::test::Ref dst_arg{};
    oa::test::Ref clip_arg{};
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

inline const auto& trim_to_clip_cases = reference_file.cases<TrimToClipCase, 6>("trim_to_clip");
inline const auto& trim_to_clip_changes = reference_file.changes<38>("trim_to_clip");

// clang-format on

// clang-format off
enum CopySurfaceClippedBuffer : int8_t { copy_surface_clipped_dst, copy_surface_clipped_src, copy_surface_clipped_dst_pixels, copy_surface_clipped_src_pixels };

struct CopySurfaceClippedCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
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
    oa::test::Ref src_pixels{};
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

inline const auto& copy_surface_clipped_cases = reference_file.cases<CopySurfaceClippedCase, 10>("copy_surface_clipped");
inline const auto& copy_surface_clipped_changes = reference_file.changes<47>("copy_surface_clipped");

// clang-format on

// clang-format off
enum BlitRectBuffer : int8_t { blit_rect_dst, blit_rect_src, blit_rect_src_rect, blit_rect_dst_pos, blit_rect_dst_pixels, blit_rect_src_pixels };

struct BlitRectCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    oa::test::Ref src_rect_arg{};
    oa::test::Ref dst_pos_arg{};
    int32_t dst_width{};
    int32_t dst_height{};
    int32_t dst_pitch{};
    oa::test::Ref dst_pixels{};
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
    oa::test::Ref src_pixels{};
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

inline const auto& blit_rect_cases = reference_file.cases<BlitRectCase, 5>("blit_rect");
inline const auto& blit_rect_changes = reference_file.changes<41>("blit_rect");

// clang-format on

// clang-format off
enum InitSurfaceBuffer : int8_t { init_surface_surface, init_surface_plane };

struct InitSurfaceCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    oa::test::Ref pixels{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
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

inline const auto& init_surface_cases = reference_file.cases<InitSurfaceCase, 3>("init_surface");
inline const auto& init_surface_changes = reference_file.changes<123>("init_surface");

// clang-format on

// clang-format off
enum SurfaceFromSpriteBuffer : int8_t { surface_from_sprite_surface, surface_from_sprite_sprite, surface_from_sprite_pixels };

struct SurfaceFromSpriteCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    oa::test::Ref sprite_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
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
    oa::test::Ref sprite_data{};
    oa::test::Ref sprite_aux{};
    /// Index into surface_from_sprite_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& surface_from_sprite_cases = reference_file.cases<SurfaceFromSpriteCase, 3>("surface_from_sprite");
inline const auto& surface_from_sprite_changes = reference_file.changes<135>("surface_from_sprite");

// clang-format on

// clang-format off
enum ResetClipBuffer : int8_t { reset_clip_surface };

struct ResetClipCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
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

inline const auto& reset_clip_cases = reference_file.cases<ResetClipCase, 3>("reset_clip");
inline const auto& reset_clip_changes = reference_file.changes<48>("reset_clip");

// clang-format on

// clang-format off
enum SetSurfaceClipBuffer : int8_t { set_surface_clip_surface };

struct SetSurfaceClipCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    int32_t x1{};
    int32_t y1{};
    int32_t x2{};
    int32_t y2{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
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

inline const auto& set_surface_clip_cases = reference_file.cases<SetSurfaceClipCase, 2>("set_surface_clip");
inline const auto& set_surface_clip_changes = reference_file.changes<32>("set_surface_clip");

// clang-format on

// clang-format off
enum ClearSurfaceBuffer : int8_t { clear_surface_surface, clear_surface_plane };

struct ClearSurfaceCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    uint32_t color{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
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

inline const auto& clear_surface_cases = reference_file.cases<ClearSurfaceCase, 3>("clear_surface");
inline const auto& clear_surface_changes = reference_file.changes<33>("clear_surface");

// clang-format on

// clang-format off
enum LockDisplaySurfaceBuffer : int8_t { lock_display_surface_out, lock_display_surface_display, lock_display_surface_active, lock_display_surface_plane };

struct LockDisplaySurfaceCase {
    const char* name{};
    oa::test::Ref out_arg{};
    int32_t out_width{};
    int32_t out_height{};
    int32_t out_pitch{};
    oa::test::Ref out_pixels{};
    int32_t out_after_pixels{};
    int32_t out_before_origin{};
    int16_t out_origin_x{};
    int16_t out_origin_y{};
    int32_t out_clip_x1{};
    int32_t out_clip_y1{};
    int32_t out_clip_x2{};
    int32_t out_clip_y2{};
    uint32_t out_flags{};
    oa::test::Ref display_active{};
    int32_t display_use_active{};
    int32_t active_width{};
    int32_t active_height{};
    int32_t active_pitch{};
    oa::test::Ref active_pixels{};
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

inline const auto& lock_display_surface_cases = reference_file.cases<LockDisplaySurfaceCase, 3>("lock_display_surface");
inline const auto& lock_display_surface_changes = reference_file.changes<96>("lock_display_surface");

// clang-format on

// clang-format off
enum SetActiveSurfaceBuffer : int8_t { set_active_surface_display, set_active_surface_surface };

struct SetActiveSurfaceCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    oa::test::Ref display_active{};
    int32_t display_use_active{};
    /// Index into set_active_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_active_surface_cases = reference_file.cases<SetActiveSurfaceCase, 2>("set_active_surface");
inline const auto& set_active_surface_changes = reference_file.changes<5>("set_active_surface");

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

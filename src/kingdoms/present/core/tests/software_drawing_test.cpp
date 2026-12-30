// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clipped software drawing, texture storage, palettes and display setup.
#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <new>
#include <span>

namespace {
thread_local bool fail_next_block{};
}

/// Exercises the palette failure path in the image store.
void* operator new[](std::size_t bytes) {
    if (fail_next_block) {
        fail_next_block = false;
        throw std::bad_alloc{};
    }
    if (auto* block = std::malloc(bytes ? bytes : 1))
        return block;
    throw std::bad_alloc{};
}

void operator delete[](void* block) noexcept {
    std::free(block);
}

void operator delete[](void* block, std::size_t) noexcept {
    std::free(block);
}

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;
using oa::kingdoms::present::surface::Frame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/software_drawing_test.txt"
};

enum EdgeBuffer : int8_t { edge_self, edge_frame };

struct EdgeCase {
    oa::test::Ref backend{};
    int32_t x{};
    int32_t y{};
    int32_t u{};
    int32_t v{};
    uint32_t colour{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    /// Index into edge_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edge_cases = reference_file.cases<EdgeCase, 24>("edge");
inline const auto& edge_changes = reference_file.changes<196>("edge");

enum DotsBuffer : int8_t { dots_self, dots_frame, dots_vertices };

struct DotsCase {
    oa::test::Ref backend{};
    oa::test::Ref source{};
    int32_t count{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    /// Index into dots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& dots_cases = reference_file.cases<DotsCase, 8>("dots");
inline const auto& dots_changes = reference_file.changes<28>("dots");

enum PairsBuffer : int8_t { pairs_self, pairs_frame, pairs_vertices };

struct PairsCase {
    oa::test::Ref backend{};
    oa::test::Ref source{};
    int32_t count{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    /// Index into pairs_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pairs_cases = reference_file.cases<PairsCase, 8>("pairs");
inline const auto& pairs_changes = reference_file.changes<128>("pairs");

enum StripBuffer : int8_t { strip_self, strip_frame, strip_vertices };

struct StripCase {
    oa::test::Ref backend{};
    oa::test::Ref source{};
    int32_t count{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    /// Index into strip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& strip_cases = reference_file.cases<StripCase, 8>("strip");
inline const auto& strip_changes = reference_file.changes<140>("strip");

enum BatchBuffer : int8_t { batch_self, batch_frame, batch_vertices };

struct BatchCase {
    oa::test::Ref backend{};
    int32_t mode{};
    oa::test::Ref source{};
    int32_t count{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    /// Index into batch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& batch_cases = reference_file.cases<BatchCase, 6>("batch");
inline const auto& batch_changes = reference_file.changes<44>("batch");

enum FillBuffer : int8_t { fill_self, fill_frame, fill_quad };

struct FillCase {
    oa::test::Ref backend{};
    int32_t unused{};
    oa::test::Ref source{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    int32_t self_average{};
    int32_t self_shade{};
    /// Bit pattern.
    uint32_t quad_x{};
    /// Bit pattern.
    uint32_t quad_y{};
    /// Bit pattern.
    uint32_t quad_r{};
    /// Bit pattern.
    uint32_t quad_b{};
    uint32_t quad_c0{};
    uint32_t quad_c1{};
    uint32_t quad_c2{};
    uint32_t quad_c3{};
    uint8_t fast{};
    bool fast_written{};
    uint8_t fast_after{};
    /// Index into fill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fill_cases = reference_file.cases<FillCase, 50>("fill");
inline const auto& fill_changes = reference_file.changes<854>("fill");

enum SpriteBuffer : int8_t { sprite_self, sprite_frame, sprite_texture, sprite_quad };

struct SpriteCase {
    oa::test::Ref backend{};
    oa::test::Ref picture{};
    oa::test::Ref source{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    int32_t self_average{};
    int32_t self_shade{};
    uint8_t self_keyed{};
    uint8_t self_index{};
    uint16_t self_key{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    /// Bit pattern.
    uint32_t quad_x{};
    /// Bit pattern.
    uint32_t quad_y{};
    /// Bit pattern.
    uint32_t quad_r{};
    /// Bit pattern.
    uint32_t quad_b{};
    uint32_t quad_c0{};
    uint32_t quad_c1{};
    uint32_t quad_c2{};
    uint32_t quad_c3{};
    /// Bit pattern.
    uint32_t quad_u{};
    /// Bit pattern.
    uint32_t quad_v{};
    /// Bit pattern.
    uint32_t quad_u2{};
    /// Bit pattern.
    uint32_t quad_v2{};
    /// Index into sprite_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpriteCalled : uint8_t { sprite_calls_draw };

inline const auto& sprite_cases = reference_file.cases<SpriteCase, 68>("sprite");
inline const auto& sprite_changes = reference_file.changes<61>("sprite");
inline const auto& sprite_calls = reference_file.calls<SpriteCalled, 1, 61>("sprite");

enum PaintBuffer : int8_t {
    paint_self,
    paint_frame,
    paint_texture,
    paint_quad,
    paint_raw,
    paint_lut
};

struct PaintCase {
    oa::test::Ref backend{};
    oa::test::Ref picture{};
    oa::test::Ref source{};
    int32_t self_pitch{};
    oa::test::Ref self_pixels{};
    int32_t self_bounds[4]{};
    int32_t self_average{};
    int32_t self_shade{};
    uint8_t self_keyed{};
    uint8_t self_index{};
    uint16_t self_key{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    oa::test::Ref texture_colours{};
    oa::test::Ref texture_indices{};
    oa::test::Ref texture_palette{};
    /// Bit pattern.
    uint32_t quad_x{};
    /// Bit pattern.
    uint32_t quad_y{};
    /// Bit pattern.
    uint32_t quad_r{};
    /// Bit pattern.
    uint32_t quad_b{};
    uint32_t quad_c0{};
    uint32_t quad_c1{};
    uint32_t quad_c2{};
    uint32_t quad_c3{};
    /// Bit pattern.
    uint32_t quad_u{};
    /// Bit pattern.
    uint32_t quad_v{};
    /// Bit pattern.
    uint32_t quad_u2{};
    /// Bit pattern.
    uint32_t quad_v2{};
    uint8_t raw_values[16]{};
    uint16_t lut_values[8]{};
    /// Index into paint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& paint_cases = reference_file.cases<PaintCase, 48>("paint");
inline const auto& paint_changes = reference_file.changes<642>("paint");

enum CreateBuffer : int8_t { create_self, create_texture };

struct CreateCase {
    oa::test::Ref backend{};
    int32_t format{};
    int32_t width{};
    int32_t height{};
    uint32_t pixels{};
    int32_t unused{};
    uint32_t palette{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    int32_t live{};
    int32_t peak{};
    int32_t size{};
    int32_t maximum{};
    int32_t uses{};
    int32_t traffic{};
    oa::test::Ref result{};
    bool live_written{};
    int32_t live_after{};
    bool peak_written{};
    int32_t peak_after{};
    bool size_written{};
    int32_t size_after{};
    bool maximum_written{};
    int32_t maximum_after{};
    bool uses_written{};
    int32_t uses_after{};
    bool traffic_written{};
    int32_t traffic_after{};
    /// Index into create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CreateCalled : uint8_t { create_calls_reserve, create_calls_build };

inline const auto& create_cases = reference_file.cases<CreateCase, 4>("create");
inline const auto& create_calls = reference_file.calls<CreateCalled, 7, 8>("create");

enum BindBuffer : int8_t { bind_self, bind_texture };

struct BindCase {
    oa::test::Ref backend{};
    int32_t format{};
    int32_t width{};
    int32_t height{};
    uint32_t pixels{};
    uint32_t palette{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    int32_t live{};
    int32_t peak{};
    int32_t size{};
    int32_t maximum{};
    int32_t uses{};
    int32_t traffic{};
    oa::test::Ref result{};
    bool live_written{};
    int32_t live_after{};
    bool peak_written{};
    int32_t peak_after{};
    bool size_written{};
    int32_t size_after{};
    bool maximum_written{};
    int32_t maximum_after{};
    bool uses_written{};
    int32_t uses_after{};
    bool traffic_written{};
    int32_t traffic_after{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindCalled : uint8_t { bind_calls_reserve, bind_calls_build };

inline const auto& bind_cases = reference_file.cases<BindCase, 4>("bind");
inline const auto& bind_calls = reference_file.calls<BindCalled, 7, 8>("bind");

enum TrackBuffer : int8_t { track_self, track_texture };

struct TrackCase {
    oa::test::Ref backend{};
    oa::test::Ref image{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    int32_t live{};
    int32_t peak{};
    int32_t size{};
    int32_t maximum{};
    int32_t uses{};
    int32_t traffic{};
    bool live_written{};
    int32_t live_after{};
    bool peak_written{};
    int32_t peak_after{};
    bool size_written{};
    int32_t size_after{};
    bool maximum_written{};
    int32_t maximum_after{};
    bool uses_written{};
    int32_t uses_after{};
    bool traffic_written{};
    int32_t traffic_after{};
};

inline const auto& track_cases = reference_file.cases<TrackCase, 4>("track");

enum AttachBuffer : int8_t { attach_self, attach_texture };

struct AttachCase {
    oa::test::Ref backend{};
    oa::test::Ref image{};
    uint32_t palette{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    /// Index into attach_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& attach_cases = reference_file.cases<AttachCase, 4>("attach");
inline const auto& attach_changes = reference_file.changes<7>("attach");

enum ReleaseBuffer : int8_t { release_self, release_texture, release_slot };

struct ReleaseCase {
    oa::test::Ref backend{};
    oa::test::Ref address{};
    int32_t texture_width{};
    int32_t texture_height{};
    int32_t texture_format{};
    uint32_t texture_colours{};
    uint32_t texture_indices{};
    uint8_t texture_owned{};
    uint32_t texture_palette{};
    oa::test::Ref slot_block{};
    int32_t live{};
    int32_t peak{};
    int32_t size{};
    int32_t maximum{};
    int32_t uses{};
    int32_t traffic{};
    bool live_written{};
    int32_t live_after{};
    bool peak_written{};
    int32_t peak_after{};
    bool size_written{};
    int32_t size_after{};
    bool maximum_written{};
    int32_t maximum_after{};
    bool uses_written{};
    int32_t uses_after{};
    bool traffic_written{};
    int32_t traffic_after{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseCalled : uint8_t { release_calls_clean, release_calls_dispose };

inline const auto& release_cases = reference_file.cases<ReleaseCase, 5>("release");
inline const auto& release_changes = reference_file.changes<8>("release");
inline const auto& release_calls = reference_file.calls<ReleaseCalled, 1, 8>("release");

// The arguments of the span calls in sprite_cases, excluding references.
struct SpanValues {
    int32_t edges_and_steps[10]{};
    int32_t pitch{};
    uint32_t keyed{};
    uint16_t key{};
    uint32_t paired{};
    int32_t blend{};
    uint8_t shade[4]{};
};

constexpr SpanValues span_values[] = {
    {{2, 1, 8, 6, 1, 0, 7, 5, 65536, 65536}, 10, 1, 145, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 145, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 145, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 145, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 145, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 1, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 0, 0, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 145, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 145, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 6, 5, 65536, 65536}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 0, 0, 12, 8, 131072, 104857}, 10, 1, 61799, 1, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 3, 2, 9, 6, 65536, 52428}, 10, 1, 145, 1, 2, {29, 252, 67, 125}},
    {{2, 2, 7, 5, 4, 0, 10, 8, 78643, 174762}, 10, 1, 145, 0, 2, {29, 252, 67, 125}},
    {{2, 1, 7, 5, 1, 0, 10, 8, 117964, 131072}, 10, 1, 145, 0, 2, {29, 252, 67, 125}},
    {{3, 1, 7, 6, 1, 0, 10, 8, 147456, 104857}, 10, 1, 145, 0, 2, {29, 252, 67, 125}},
    {{2, 2, 5, 6, 1, 0, 10, 5, 196608, 81920}, 10, 1, 145, 0, 2, {29, 252, 67, 125}},
    {{2, 1, 8, 6, 1, 1, 6, 4, 54613, 39321}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 1, 0, 7, 5, 65536, 65536}, 10, 1, 61799, 0, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 1, 1, 10922, 13107}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 6, 11, 65536, 144179}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 0, 0, 12, 5, 131072, 65536}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 65536, 6, 0, 0, 0, -78643}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
    {{2, 1, 8, 6, 4, 0, 6, 3, 21845, 39321}, 10, 1, 61799, 1, 0, {0, 0, 0, 0}},
};

struct Fixture {
    Frame frame{10, 7};
    ImageBuffers buffers{};
    TextureCounts counts{};
    KingdomsSoftwareBackend record{};
    SoftwareBackend backend{record, frame, buffers, counts};

    Fixture() { std::fill_n(frame.pixels(), frame.pixel_count(), 0xefef); }

    void clip(const int32_t (&bounds)[4]) {
        frame.set_clip(bounds[0], bounds[1], bounds[2], bounds[3]);
    }
};

/// Applies only the listed writes, so every unchanged byte is checked too.
template <class Case, class Change>
void apply(const Case& c, const Change* changes, int buffer, std::span<uint8_t> bytes) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            bytes[change.offset] = change.value;
        }
    }
}

template <class Case, class Change>
void check_frame(const Frame& frame, const Case& c, const Change* changes, int buffer) {
    std::array<uint8_t, 140> expected;
    expected.fill(0xef);
    if constexpr (requires { c.fast; }) {
        for (size_t i = 0; i < expected.size(); ++i)
            expected[i] = uint8_t(i * 73 + 173);
    }
    apply(c, changes, buffer, expected);
    OA_CHECK(frame.stride() == c.self_pitch);
    OA_CHECK(std::memcmp(frame.pixels(), expected.data(), expected.size()) == 0);
}

void check_clipping() {
    for (const auto& c : edge_cases) {
        Fixture f;
        f.clip(c.self_bounds);
        f.backend.draw_line(c.x, c.y, c.u, c.v, uint16_t(c.colour));
        check_frame(f.frame, c, edge_changes, edge_frame);
    }
}

constexpr HandlerVertex vertices[] = {
    {2, 1, 0, 0, 0x8038e7bc, 0, 0, 0},
    {6.8f, 3.1f, 0, 0, 0x7ffffffb, 0, 0, 0},
    {3.7f, 5.8f, 0, 0, 0xff14aa29, 0, 0, 0},
    {7.9f, 1, 0, 0, 0x80996503, 0, 0, 0},
    {1.99f, 2, 0, 0, 0xffeeeeee, 0, 0, 0},
    {8, 2, 0, 0, 0xffee3344, 0, 0, 0},
    {4, .99f, 0, 0, 0xff77bbbb, 0, 0, 0},
    {3, 6, 0, 0, 0xff876543, 0, 0, 0},
    {2.9f, 1.8f, 0, 0, 0xffffffff, 0, 0, 0},
    {7, 5, 0, 0, 0x80000000, 0, 0, 0}
};

template <class Case, size_t N, class Change, class Draw>
void check_vertices(const Case (&cases)[N], const Change* changes, int buffer, Draw draw) {
    for (const auto& c : cases) {
        Fixture f;
        f.clip(c.self_bounds);
        draw(f.backend, c);
        check_frame(f.frame, c, changes, buffer);
    }
}

void check_batches() {
    check_vertices(dots_cases, dots_changes, dots_frame, [](auto& b, const auto& c) {
        b.plot_points(vertices, c.count);
    });
    check_vertices(pairs_cases, pairs_changes, pairs_frame, [](auto& b, const auto& c) {
        b.draw_lines(vertices, c.count);
    });
    check_vertices(strip_cases, strip_changes, strip_frame, [](auto& b, const auto& c) {
        b.draw_line_strip(vertices, c.count);
    });
    check_vertices(batch_cases, batch_changes, batch_frame, [](auto& b, const auto& c) {
        b.draw_batch(c.mode, vertices, c.count);
    });
}

template <class Case>
HandlerQuad corners(Fixture& f, const Case& c) {
    f.clip(c.self_bounds);
    f.record.blend_enabled = uint32_t(c.self_average);
    f.record.weighted_blend = uint32_t(c.self_shade);
    HandlerQuad q{};
    q[0].x = std::bit_cast<float>(c.quad_x);
    q[0].y = std::bit_cast<float>(c.quad_y);
    q[2].x = std::bit_cast<float>(c.quad_r);
    q[2].y = std::bit_cast<float>(c.quad_b);
    q[0].colour = c.quad_c0;
    q[1].colour = c.quad_c1;
    q[2].colour = c.quad_c2;
    q[3].colour = c.quad_c3;
    if constexpr (requires { c.quad_u; }) {
        q[0].u = std::bit_cast<float>(c.quad_u);
        q[0].v = std::bit_cast<float>(c.quad_v);
        q[2].u = std::bit_cast<float>(c.quad_u2);
        q[2].v = std::bit_cast<float>(c.quad_v2);
        f.record.key_enabled = c.self_keyed;
        f.backend.set_color8(c.self_index);
        f.record.sample_key = c.self_key;
    }
    return q;
}

template <class Case>
SoftwareTexture texture(const Case& c) {
    return {
        uint32_t(c.texture_width),
        uint32_t(c.texture_height),
        uint32_t(c.texture_format),
        c.texture_colours,
        c.texture_indices,
        c.texture_owned,
        c.texture_palette
    };
}

struct DrawCheck {
    Fixture& f;
    const SoftwareTexture& image;
    const SpriteCase& c;
    std::array<uint32_t, 48> expected;
    uint32_t calls{};

    static void draw(void* context, const PictureAccess& access, const SoftwareSpan& span) {
        auto& check = *static_cast<DrawCheck*>(context);
        OA_CHECK(check.f.backend.draws == check.expected);
        OA_CHECK(&access == &check.f.backend.hooks.pixels);
        OA_CHECK(&span.frame == &check.f.frame);
        OA_CHECK(&span.texture == &check.image);
        const auto index = check.c.first_call + check.calls++;
        OA_CHECK(index < std::size(span_values));
        if (index >= std::size(span_values))
            return;
        const auto& call = sprite_calls[index];
        OA_CHECK(
            call.called == sprite_calls_draw && call.argument_count == 1 &&
            call.arguments[0].buffer == -2
        );
        const auto& e = span_values[index];
        const auto& d = span.draw;
        const int32_t values[] = {
            d.dest_x,
            d.dest_y,
            d.dest_right,
            d.dest_bottom,
            d.source_x,
            d.source_y,
            d.source_right,
            d.source_bottom,
            d.x_step,
            d.y_step
        };
        OA_CHECK(std::equal(std::begin(values), std::end(values), e.edges_and_steps));
        OA_CHECK(span.frame.stride() == e.pitch);
        OA_CHECK(uint32_t(d.keyed) == e.keyed);
        if (d.keyed)
            OA_CHECK(d.key == e.key);
        OA_CHECK(uint32_t(span.paired) == e.paired);
        OA_CHECK(int32_t(d.blend) == e.blend);
        if (e.blend == 2) {
            OA_CHECK(d.shade.top_left == e.shade[0]);
            OA_CHECK(d.shade.top_right == e.shade[1]);
            OA_CHECK(d.shade.bottom_right == e.shade[2]);
            OA_CHECK(d.shade.bottom_left == e.shade[3]);
        }
    }
};

/// Checks the complete counter bank, including the time of the increment.
template <class Case, class Change>
std::array<uint32_t, 48> counters(const Case& c, const Change* changes, int buffer) {
    std::array<uint8_t, 572> bytes{};
    apply(c, changes, buffer, bytes);
    std::array<uint32_t, 48> result{};
    std::memcpy(result.data(), bytes.data() + 380, 192);
    return result;
}

void check_sprites() {
    for (const auto& c : fill_cases) {
        Fixture f;
        auto* bytes = reinterpret_cast<uint8_t*>(f.frame.pixels());
        for (size_t i = 0; i < 140; ++i)
            bytes[i] = uint8_t(i * 73 + 173);
        f.backend.fast_fill = c.fast != 0;
        f.backend.fill_span(corners(f, c));
        check_frame(f.frame, c, fill_changes, fill_frame);
    }
    for (const auto& c : sprite_cases) {
        Fixture f;
        const auto image = texture(c);
        const auto expected = counters(c, sprite_changes, sprite_self);
        DrawCheck check{f, image, c, expected};
        f.backend.spans.context = &check;
        for (size_t i = 0; i < 48; ++i)
            f.backend.spans.writers[i] = expected[i] ? DrawCheck::draw : nullptr;
        f.backend.blit_sprite(image, corners(f, c));
        OA_CHECK(check.calls == c.call_count);
        OA_CHECK(f.backend.draws == expected);
        check_frame(f.frame, c, sprite_changes, sprite_frame);
    }
    for (const auto& c : paint_cases) {
        Fixture f;
        f.backend.hooks.pixels.context = &f.buffers;
        f.backend.hooks.pixels.resolve = [](void* context, oa_ref32 block) {
            return static_cast<ImageBuffers*>(context)->bytes(block).data();
        };
        const auto raw = f.buffers.allocate(64);
        const auto ramp = f.buffers.allocate(512);
        std::memcpy(f.buffers.bytes(raw).data(), c.raw_values, sizeof(c.raw_values));
        std::memcpy(f.buffers.bytes(ramp).data(), c.lut_values, sizeof(c.lut_values));
        const SoftwareTexture image{
            uint32_t(c.texture_width),
            uint32_t(c.texture_height),
            uint32_t(c.texture_format),
            c.texture_colours.buffer == paint_raw ? raw : 0u,
            c.texture_indices.buffer == paint_raw ? raw : 0u,
            0,
            c.texture_palette.buffer == paint_lut ? ramp : 0u
        };
        f.backend.blit_sprite(image, corners(f, c));
        OA_CHECK(f.backend.draws == counters(c, paint_changes, paint_self));
        check_frame(f.frame, c, paint_changes, paint_frame);
    }
}

template <class Case>
void seed(TextureCounts& counts, const Case& c) {
    counts.textures = c.live;
    counts.most_textures = c.peak;
    counts.bytes = c.size;
    counts.most_bytes = c.maximum;
    counts.changed = c.uses;
    counts.changed_bytes = c.traffic;
}

template <class Case>
void check_counts(const TextureCounts& counts, const Case& c) {
    OA_CHECK(counts.textures == (c.live_written ? c.live_after : c.live));
    OA_CHECK(counts.most_textures == (c.peak_written ? c.peak_after : c.peak));
    OA_CHECK(counts.bytes == (c.size_written ? c.size_after : c.size));
    OA_CHECK(counts.most_bytes == (c.maximum_written ? c.maximum_after : c.maximum));
    OA_CHECK(counts.changed == (c.uses_written ? c.uses_after : c.uses));
    OA_CHECK(counts.changed_bytes == (c.traffic_written ? c.traffic_after : c.traffic));
}

template <class Case, class Call>
void check_registration(const Case& c, const Call* calls) {
    Fixture f;
    seed(f.counts, c);

    struct Construction {
        SoftwareTexture value;
        const Call& call;
        SoftwareTexture* object{};
    } construction{texture(c), calls[c.first_call + 1]};

    f.backend.hooks.pixels.context = &construction;
    f.backend.hooks.build = [](SoftwareTexture& dest,
                               const PictureAccess& access,
                               oa_ref32 pixels,
                               uint32_t format,
                               uint32_t width,
                               uint32_t height,
                               oa_ref32 palette,
                               uint8_t copy) -> SoftwareTexture& {
        auto& build = *static_cast<Construction*>(access.context);
        OA_CHECK(!build.object);
        build.object = &dest;
        const int64_t values[] = {
            pixels, int32_t(format), int32_t(width), int32_t(height), palette, copy
        };
        OA_CHECK(build.call.argument_count == 7);
        for (size_t i = 0; i < 6; ++i)
            OA_CHECK(build.call.arguments[i + 1].offset == values[i]);
        dest = build.value;
        return dest;
    };
    oa_ref32 handle;
    if constexpr (requires { c.unused; })
        handle = f.backend.track_create(c.format, c.width, c.height, c.pixels, c.unused, c.palette);
    else
        handle = f.backend.bind_surface(c.format, c.width, c.height, c.pixels, c.palette);
    const auto& reserve = calls[c.first_call];
    OA_CHECK(c.call_count == 2);
    OA_CHECK(reserve.result.buffer == construction.call.arguments[0].buffer);
    OA_CHECK(c.result.buffer == construction.call.result.buffer);
    const auto bytes = f.buffers.bytes(handle);
    OA_CHECK(int64_t(bytes.size()) == reserve.arguments[0].offset);
    OA_CHECK(bytes.data() == reinterpret_cast<uint8_t*>(construction.object));
    OA_CHECK(std::memcmp(bytes.data(), &construction.value, 25) == 0);
    check_counts(f.counts, c);
}

void check_release(const ReleaseCase& c) {
    Fixture f;
    seed(f.counts, c);
    oa_ref32 handle{};
    if (c.slot_block.buffer == release_texture) {
        handle = f.buffers.allocate(25);
        new (f.buffers.bytes(handle).data()) SoftwareTexture(texture(c));
    }
    const auto original = handle;

    struct Cleanup {
        Fixture& f;
        const ReleaseCase& c;
        oa_ref32& handle;
        uint32_t calls{};
    } cleanup{f, c, handle};

    f.backend.hooks.pixels.context = &cleanup;
    f.backend.hooks.release_pixels = [](const SoftwareTexture& dest, const PictureAccess& access) {
        auto& step = *static_cast<Cleanup*>(access.context);
        check_counts(step.f.counts, step.c);
        OA_CHECK(
            step.f.buffers.bytes(step.handle).data() == reinterpret_cast<const uint8_t*>(&dest)
        );
        const auto value = texture(step.c);
        OA_CHECK(std::memcmp(&dest, &value, 25) == 0);
        const auto& call = release_calls[step.c.first_call + step.calls++];
        OA_CHECK(call.called == release_calls_clean && call.arguments[0].buffer == release_texture);
    };
    f.backend.release_surface(handle);
    OA_CHECK(handle == 0);
    if (original) {
        const auto& call = release_calls[c.first_call + cleanup.calls++];
        OA_CHECK(
            call.called == release_calls_dispose && call.arguments[0].buffer == release_texture
        );
        OA_CHECK(f.buffers.bytes(original).empty());
    }
    OA_CHECK(cleanup.calls == c.call_count);
    check_counts(f.counts, c);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = release_changes[c.first_change + i];
        OA_CHECK(change.buffer == release_slot && change.offset < 4 && change.value == 0);
    }
}

void check_textures() {
    for (const auto& c : create_cases)
        check_registration(c, create_calls);
    for (const auto& c : bind_cases)
        check_registration(c, bind_calls);
    for (const auto& c : track_cases) {
        Fixture f;
        seed(f.counts, c);
        f.backend.track_bytes(texture(c));
        check_counts(f.counts, c);
    }
    for (const auto& c : attach_cases) {
        Fixture f;
        auto image = texture(c);
        auto expected = std::bit_cast<std::array<uint8_t, 25>>(image);
        apply(c, attach_changes, attach_texture, expected);
        f.backend.set_surface_palette(image, c.palette);
        OA_CHECK(std::memcmp(&image, expected.data(), 25) == 0);
    }
    for (const auto& c : release_cases)
        check_release(c);
}
} // namespace

void check_software_drawing() {
    check_clipping();
    check_batches();
    check_sprites();
    check_textures();
}

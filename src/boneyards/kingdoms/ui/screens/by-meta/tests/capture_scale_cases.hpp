// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The capture scale's frame and its flames, one recorded case after another.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace oa::test::capture_scale {

// clang-format off
inline constexpr oa::test::ReferenceCases capture_scale_cases_file{"src/boneyards/kingdoms/ui/screens/by-meta/tests/cases/capture_scale_cases.txt"};

enum ScaleFrameBuffer : int8_t { scale_frame_scale, scale_frame_window, scale_frame_pixels, scale_frame_device, scale_frame_kinds };

struct ScaleFrameCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref picture{};
    uint8_t scale_loaded{};
    uint32_t scale_mask_width{};
    oa::test::Ref scale_mask{};
    uint32_t scale_side{};
    uint8_t scale_count{};
    /// Bit pattern.
    uint32_t scale_part{};
    uint32_t window_width{};
    uint32_t window_height{};
    uint32_t window_tile_width{};
    uint32_t window_tile_height{};
    oa::test::Ref window_tile{};
    oa::test::Ref device_kinds{};
    uint32_t kinds_upload{};
    uint8_t result{};
    /// Index into scale_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scale_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScaleFrameCalled : uint8_t { scale_frame_calls_screen, scale_frame_calls_device, scale_frame_calls_done, scale_frame_calls_upload };

inline const auto& scale_frame_cases = capture_scale_cases_file.cases<ScaleFrameCase, 3>("scale_frame");
inline const auto& scale_frame_changes = capture_scale_cases_file.changes<864>("scale_frame");
inline const auto& scale_frame_calls = capture_scale_cases_file.calls<ScaleFrameCalled, 2, 60>("scale_frame");


enum ScaleFlameBuffer : int8_t { scale_flame_scale, scale_flame_window, scale_flame_pixels, scale_flame_device, scale_flame_kinds, scale_flame_mask };

struct ScaleFlameCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref picture{};
    uint8_t scale_loaded{};
    uint32_t scale_mask_width{};
    oa::test::Ref scale_mask{};
    uint32_t scale_side{};
    uint8_t scale_count{};
    /// Bit pattern.
    uint32_t scale_part{};
    uint32_t scale_colours[256]{};
    uint32_t window_width{};
    uint32_t window_height{};
    uint32_t window_tile_width{};
    uint32_t window_tile_height{};
    oa::test::Ref window_tile{};
    oa::test::Ref device_kinds{};
    uint32_t kinds_upload{};
    uint8_t result{};
    /// Index into scale_flame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scale_flame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScaleFlameCalled : uint8_t { scale_flame_calls_screen, scale_flame_calls_device, scale_flame_calls_done, scale_flame_calls_upload, scale_flame_calls_chance };
using ScaleFlameCall = oa::test::Call<ScaleFlameCalled, 2>;

inline const auto& scale_flame_cases = capture_scale_cases_file.cases<ScaleFlameCase, 3>("scale_flame");
inline const auto& scale_flame_changes = capture_scale_cases_file.changes<283>("scale_flame");
inline const auto& scale_flame_calls = capture_scale_cases_file.calls<ScaleFlameCalled, 2, 636>("scale_flame");

// clang-format on

} // namespace oa::test::capture_scale

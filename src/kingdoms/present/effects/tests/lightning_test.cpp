// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bolt vertices, beam clipping and drawing order, shot targets and match draws.
#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present;
using namespace oa::kingdoms::present::effects;
using core::HandlerVertex;
using core::PicturePoint;
using sim::map::CellPoint;
namespace script = sim::script::calls;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/lightning_test.txt"
};

enum BoltBuffer : int8_t {
    bolt_start,
    bolt_end,
    bolt_style,
    bolt_game,
    bolt_points,
    bolt_device,
    bolt_holder
};

struct BoltCase {
    const char* name{};
    oa::test::Ref arg_start{};
    oa::test::Ref arg_end{};
    oa::test::Ref arg_style{};
    int32_t start_pos[3]{};
    int32_t end_pos[3]{};
    int32_t style_passes{};
    int32_t style_amplitude{};
    uint32_t style_colours[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    oa::test::Ref match_ref{};
    /// Index into bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoltCalled : uint8_t {
    bolt_calls_alloc,
    bolt_calls_holder,
    bolt_calls_enter,
    bolt_calls_state,
    bolt_calls_draw,
    bolt_calls_leave,
    bolt_calls_blend,
    bolt_calls_split,
    bolt_calls_free
};

inline const auto& bolt_cases = reference_file.cases<BoltCase, 12>("bolt");
inline const auto& bolt_changes = reference_file.changes<71>("bolt");
inline const auto& bolt_calls = reference_file.calls<BoltCalled, 4, 117>("bolt");

enum BeamBuffer : int8_t {
    beam_kind,
    beam_shot,
    beam_weapon,
    beam_owner,
    beam_game,
    beam_texture,
    beam_points,
    beam_device,
    beam_holder
};

struct BeamCase {
    const char* name{};
    oa::test::Ref arg_kind{};
    oa::test::Ref arg_shot{};
    int32_t kind_passes{};
    int32_t kind_amplitude{};
    uint32_t kind_colours[3]{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    int32_t shot_live[3]{};
    oa::test::Ref shot_effect{};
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
    oa::test::Ref match_ref{};
    /// Index into beam_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into beam_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BeamCalled : uint8_t {
    beam_calls_query,
    beam_calls_inside,
    beam_calls_seen,
    beam_calls_frame,
    beam_calls_sprite,
    beam_calls_expand,
    beam_calls_holder,
    beam_calls_enter,
    beam_calls_state,
    beam_calls_draw,
    beam_calls_leave,
    beam_calls_alloc,
    beam_calls_blend,
    beam_calls_split,
    beam_calls_free
};

inline const auto& beam_cases = reference_file.cases<BeamCase, 28>("beam");
inline const auto& beam_changes = reference_file.changes<194>("beam");
inline const auto& beam_calls = reference_file.calls<BeamCalled, 6, 393>("beam");

enum ControlBuffer : int8_t {
    control_kind,
    control_shot,
    control_weapon,
    control_owner,
    control_game,
    control_stream,
    control_units,
    control_targets,
    control_points,
    control_device,
    control_holder
};

struct ControlCase {
    const char* name{};
    oa::test::Ref arg_kind{};
    oa::test::Ref arg_shot{};
    int32_t kind_passes{};
    int32_t kind_amplitude{};
    uint32_t kind_colours[3]{};
    uint8_t kind_enabled{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    int32_t shot_saved[3]{};
    uint32_t shot_index{};
    uint16_t weapon_area{};
    int32_t owner_pos[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    uint32_t stream_seed{};
    int32_t units_first[3]{};
    int32_t units_second[3]{};
    int32_t units_third[3]{};
    int32_t targets_count{};
    oa::test::Ref match_ref{};
    /// Index into control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ControlCalled : uint8_t {
    control_calls_visit,
    control_calls_query,
    control_calls_stream,
    control_calls_holder,
    control_calls_enter,
    control_calls_state,
    control_calls_draw,
    control_calls_leave,
    control_calls_alloc,
    control_calls_blend,
    control_calls_split,
    control_calls_free
};

inline const auto& control_cases = reference_file.cases<ControlCase, 13>("control");
inline const auto& control_changes = reference_file.changes<137>("control");
inline const auto& control_calls = reference_file.calls<ControlCalled, 4, 168>("control");

enum FreezeBuffer : int8_t {
    freeze_kind,
    freeze_shot,
    freeze_weapon,
    freeze_owner,
    freeze_game,
    freeze_stream,
    freeze_units,
    freeze_targets,
    freeze_points,
    freeze_device,
    freeze_holder
};

struct FreezeCase {
    const char* name{};
    oa::test::Ref arg_kind{};
    oa::test::Ref arg_shot{};
    int32_t kind_passes{};
    int32_t kind_amplitude{};
    uint32_t kind_colours[3]{};
    uint8_t kind_enabled{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    int32_t shot_saved[3]{};
    uint32_t shot_index{};
    uint16_t weapon_area{};
    int32_t owner_pos[3]{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_clip[4]{};
    uint32_t stream_seed{};
    int32_t units_first[3]{};
    int32_t units_second[3]{};
    int32_t units_third[3]{};
    int32_t targets_count{};
    oa::test::Ref match_ref{};
    /// Index into freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreezeCalled : uint8_t {
    freeze_calls_visit,
    freeze_calls_query,
    freeze_calls_stream,
    freeze_calls_holder,
    freeze_calls_enter,
    freeze_calls_state,
    freeze_calls_draw,
    freeze_calls_leave,
    freeze_calls_alloc,
    freeze_calls_blend,
    freeze_calls_split,
    freeze_calls_free
};

inline const auto& freeze_cases = reference_file.cases<FreezeCase, 13>("freeze");
inline const auto& freeze_changes = reference_file.changes<137>("freeze");
inline const auto& freeze_calls = reference_file.calls<FreezeCalled, 4, 168>("freeze");

// Vertex payloads of the draws above in submission order. Both area effects agree.
constexpr HandlerVertex bolt_vertices[] = {
    {-2.0f, 7.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 8.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 8.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 9.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 6.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 7.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 9.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 10.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 5.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 6.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 7.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 8.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 8.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 9.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 6.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 7.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 9.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 10.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 5.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 6.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {1.0f, -1.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {2.0f, -1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, -1.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, -1.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 4.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {3.0f, 4.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 4.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {4.0f, 4.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {0.0f, 4.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 5.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 5.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 5.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 5.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 5.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {16777216.0f, 16777216.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {16777218.0f, 16777216.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {16777216.0f, 16777218.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {16777218.0f, 16777216.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {16777216.0f, 16777216.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {16777218.0f, 16777215.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {16777216.0f, 16777220.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {16777218.0f, 16777218.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {16777216.0f, 16777215.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {16777218.0f, 16777214.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 7.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {3.0f, 6.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {2.0f, 8.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, 7.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 6.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, 5.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 9.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 8.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 5.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 4.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 1.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-3.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 2.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-3.0f, 1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-3.0f, -1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 3.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-3.0f, 2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, -1.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-3.0f, -2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, -1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, -1.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {0.0f, 2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {0.0f, -2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-1.0f, -2.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 6.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {3.0f, 6.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {2.0f, 7.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, 7.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 5.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {3.0f, 5.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {2.0f, 8.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 8.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 4.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {3.0f, 4.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
};
constexpr HandlerVertex beam_vertices[] = {
    {14.0f, 19.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {13.0f, 19.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 20.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 20.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {14.0f, 18.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 18.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {14.0f, 21.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 21.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {14.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {17.0f, 17.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {35.0f, 53.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {28.0f, 56.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {9.0f, 21.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {5.0f, 43.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {100.0f, 43.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {100.0f, 51.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {5.0f, 51.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {19.0f, 5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {19.0f, 50.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {11.0f, 50.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {11.0f, 5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {-500.0f, -3.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {46.0f, 14.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {46.0f, 22.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {-500.0f, 5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {20.0f, 38.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {620.0f, 81.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {619.0f, 89.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {20.0f, 46.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {34.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {4.0f, 26.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-4.0f, 26.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {26.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {19.0f, 52.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {4.0f, 584.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-4.0f, 584.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {11.0f, 52.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {-504.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {-504.0f, -572.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-496.0f, -572.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {-496.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {618.0f, 722.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {411.0f, 588.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {415.0f, 581.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {622.0f, 716.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {13.0f, 23.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {13.0f, 23.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {68.0f, 20.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {-497.0f, 586.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-503.0f, 581.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {62.0f, 14.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {623.0f, -497.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {16.0f, 12.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {11.0f, 6.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {617.0f, -503.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {-496.0f, 7.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {-496.0f, 17.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-504.0f, 17.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {-504.0f, 7.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {624.0f, 17.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {624.0f, 27.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {616.0f, 27.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {616.0f, 17.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {7.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {28.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {28.0f, -496.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {7.0f, -496.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {29.0f, 580.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {620.0f, 580.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {620.0f, 588.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {29.0f, 588.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {-482.0f, 0.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {-482.0f, 0.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-488.0f, 6.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {-488.0f, 6.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
    {-501.0f, 3.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5625f},
    {-496.0f, 22.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.5625f},
    {-504.0f, 24.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.40625f, 0.0f},
    {-509.0f, 5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
};
constexpr HandlerVertex area_vertices[] = {
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {12.0f, 14.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {13.0f, 16.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 14.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 13.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 16.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 13.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 12.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {13.0f, 16.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 16.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 14.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 14.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 13.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 13.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {12.0f, 14.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {13.0f, 16.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 14.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 13.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {13.0f, 17.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 16.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 13.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {12.0f, 12.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {13.0f, 15.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 1.0f, 0xff012345u, 0x0u, 0.0f, 0.0f},
    {14.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {12.0f, 15.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {-1.0f, 0.0f, 0.0f, 1.0f, 0xee234567u, 0x0u, 0.0f, 0.0f},
    {15.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {11.0f, 15.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
    {-2.0f, 0.0f, 0.0f, 1.0f, 0x80445566u, 0x0u, 0.0f, 0.0f},
};

enum class Action {
    allocate,
    holder,
    enter,
    state,
    draw,
    leave,
    blend,
    split,
    release,
    query,
    inside,
    seen,
    frame,
    sprite,
    expand,
    visit,
    stream
};
using enum Action;
constexpr Action bolt_actions[]{allocate, holder, enter, state, draw, leave, blend, split, release};
constexpr Action beam_actions[]{
    query,
    inside,
    seen,
    frame,
    sprite,
    expand,
    holder,
    enter,
    state,
    draw,
    leave,
    allocate,
    blend,
    split,
    release
};
constexpr Action area_actions[]{
    visit, query, stream, holder, enter, state, draw, leave, allocate, blend, split, release
};

struct Step {
    Action action{};
    int64_t arg[6]{};
    int64_t result{};
};

CellPoint point(const int32_t* v) {
    return {v[0], v[1], v[2]};
}

void set_position(KingdomsUnit& unit, const int32_t* v) {
    unit.pos_x = v[0];
    unit.pos_y = v[1];
    unit.pos_z = v[2];
}

struct Run {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    KingdomsWeapon weapons[2]{};
    KingdomsUnit owner{};
    KingdomsUnit targets[3]{};
    const KingdomsUnit* storage[3]{};
    int32_t count{};
    KingdomsShot shot{};
    uint32_t seed{};
    KingdomsDrawHolder lock{};
    KingdomsEffect effect{};
    std::array<uint8_t, 128 + 32 * 16 * 2> picture{};
    oa::formats::gaf::Sequence sequence{};
    script::ScriptPiece piece{};
    script::PieceModel model{};
    sim::combat::ShotEnv match{};
    LightningDraw scene{match};
    std::vector<PicturePoint> path;
    std::vector<uint16_t> grid;
    std::vector<Step> steps;
    size_t cursor{};
    std::span<const HandlerVertex> vertices{};
    bool midpoint{};

    Step take(Action action) {
        OA_CHECK(cursor < steps.size());
        if (cursor >= steps.size())
            return {};
        const auto step = steps[cursor++];
        OA_CHECK(step.action == action);
        return step;
    }

    static Run& get(void* context) { return *static_cast<Run*>(context); }

    Run() {
        match.game = &game;
        match.random_state = &seed;
        match.units = {&owner, &owner};
        match.weapons = {weapons, 2};
        shot.owner = 1;
        shot.weapon = 1;
        owner.script = 11;
        scene.settings = &settings;
        scene.scripts.context = this;
        scene.scripts.query_script = [](void* ctx,
                                        oa_ref32 id,
                                        const char* name,
                                        int32_t* answer,
                                        int32_t* slot,
                                        int32_t* third,
                                        int32_t* fourth) {
            const auto step = get(ctx).take(query);
            OA_CHECK(id == 11);
            OA_CHECK(std::string_view{name} == "QueryWeapon");
            OA_CHECK(slot && *slot == static_cast<uint8_t>(step.arg[2]));
            OA_CHECK(step.arg[3] == 4294967295);
            OA_CHECK(!third && !fourth);
            *answer = 0;
            return 1;
        };
        scene.area.context = this;
        scene.area.storage = storage;
        scene.area.visit = [](void* ctx,
                              const CellPoint& centre,
                              int32_t radius,
                              void (*accept)(void*, const KingdomsUnit&),
                              void* output) {
            auto& run = get(ctx);
            const auto step = run.take(visit);
            OA_CHECK(radius == step.arg[1]);
            OA_CHECK(
                centre.x == run.owner.pos_x && centre.y == run.owner.pos_y &&
                centre.z == run.owner.pos_z
            );
            accept(output, run.owner);
            for (int i = 0; i < run.count; ++i)
                accept(output, run.targets[i]);
        };
        scene.lines.context = this;
        scene.lines.visible = [](void* ctx, const CellPoint& position) {
            auto& run = get(ctx);
            const auto step = run.take(inside);
            const auto& s = run.shot;
            const CellPoint live{s.live_x, s.live_y, s.live_z};
            const void* expected =
                step.arg[0] == 4 ? static_cast<const void*>(&live) : s.block_after_live;
            OA_CHECK(std::memcmp(&position, expected, 12) == 0);
            return static_cast<int32_t>(step.result);
        };
        scene.sprites.context = this;
        scene.sprites.sequence = [](void* ctx, oa_ref32 ref) -> const oa::formats::gaf::Sequence& {
            auto& run = get(ctx);
            OA_CHECK(ref == 39);
            run.take(frame);
            return run.sequence;
        };
        scene.sprites.draw = [](void* ctx,
                                const oa::formats::gaf::Frame* image,
                                int32_t x,
                                int32_t y,
                                uint8_t mode,
                                int32_t tint,
                                uint32_t alpha) {
            auto& run = get(ctx);
            const auto step = run.take(sprite);
            OA_CHECK(image == &run.sequence.frames[1]);
            OA_CHECK(x == step.arg[1] && y == step.arg[2]);
            OA_CHECK(mode == step.arg[3] && tint == step.arg[4] && alpha == step.arg[5]);
        };
        scene.hooks.context = this;
        scene.hooks.effect = [](void* ctx, oa_ref32 ref) -> const KingdomsEffect& {
            OA_CHECK(ref == 9);
            auto& run = get(ctx);
            run.take(expand);
            return run.effect;
        };
        scene.hooks.subdivide = [](void* ctx,
                                   std::span<PicturePoint> points,
                                   int32_t low,
                                   int32_t high,
                                   int32_t amplitude,
                                   uint32_t& random) {
            auto& run = get(ctx);
            const auto step = run.take(split);
            OA_CHECK(&random == &run.seed);
            OA_CHECK(points.size() == run.path.size() && points.data() == run.path.data());
            OA_CHECK(low == step.arg[1] && high == step.arg[2] && amplitude == step.arg[3]);
            if (run.midpoint && points.size() == 3)
                points[1] = {1, 0};
        };
        auto& backend = scene.lines.draw;
        backend.context = this;
        backend.holder = [](void* ctx) -> KingdomsDrawHolder& {
            auto& run = get(ctx);
            run.take(holder);
            if (run.shot.effect) {
                // The first two pixels of the indexed picture are ready before locking.
                OA_CHECK(run.picture[128] == 0x90 && run.picture[129] == 0x17);
                OA_CHECK(run.picture[130] == 0xdc && run.picture[131] == 0xfe);
            }
            return run.lock;
        };
        backend.acquire = [](void* ctx, KingdomsDrawHolder& current) {
            auto& run = get(ctx);
            run.take(enter);
            OA_CHECK(&current == &run.lock && !current.use_count);
            current.flag = 1;
            current.use_count = 1;
            current.backend = 42;
            return current.backend;
        };
        backend.leave = [](void* ctx, KingdomsDrawHolder& current) {
            auto& run = get(ctx);
            run.take(leave);
            OA_CHECK(&current == &run.lock && current.use_count == 1);
            current.flag = 0;
            current.use_count = 0;
        };
        backend.set_state = [](void* ctx, oa_ref32 device, int32_t value) {
            const auto step = get(ctx).take(blend);
            OA_CHECK(device == 42 && value == step.arg[1]);
        };
        scene.lines.state = [](void* ctx, oa_ref32 device, uint32_t key, uint32_t value) {
            const auto step = get(ctx).take(state);
            OA_CHECK(device == 42 && key == step.arg[1] && value == step.arg[2]);
        };
        scene.lines.submit =
            [](void* ctx, oa_ref32 device, uint32_t kind, std::span<const HandlerVertex> data) {
                auto& run = get(ctx);
                const auto step = run.take(draw);
                OA_CHECK(device == 42 && kind == step.arg[1]);
                OA_CHECK(data.size() == static_cast<size_t>(step.arg[3]));
                OA_CHECK(data.size() <= run.vertices.size());
                if (data.size() <= run.vertices.size()) {
                    OA_CHECK(std::memcmp(data.data(), run.vertices.data(), data.size_bytes()) == 0);
                    run.vertices = run.vertices.subspan(data.size());
                }
            };
    }

    // The script selects the first piece. Its origin is one unit east of the centre.
    void place_muzzle() {
        owner.script_machine = 1;
        piece.model = 1;
        piece.offset.x = 65536;
        scene.pieces.pieces = {&piece, 1};
        scene.pieces.links.context = this;
        scene.pieces.links.model = [](void* ctx, oa_ref32) -> const script::PieceModel* {
            return &get(ctx).model;
        };
    }

    // Supply the cell identified by the recorded sight query to the periodic seat.
    void set_sight(const Step& step) {
        constexpr uint32_t pitch = 1024;
        auto& seat = game.players[game.periodic_seat];
        seat.los_pitch = pitch;
        seat.los_rows = 1536;
        if (grid.empty()) {
            grid.resize(pitch * 1536);
            scene.sight_grid = grid.data();
        }
        if (!step.result)
            return;
        const CellPoint live{shot.live_x, shot.live_y, shot.live_z};
        const CellPoint start{owner.pos_x, owner.pos_y, owner.pos_z};
        const auto where = step.arg[1] == 4 ? live : start;
        const auto x = where.x >> 21;
        const auto y = ((where.z >> 16) - (where.y >> 17)) >> 5;
        grid.at(static_cast<size_t>(y) * pitch + x) =
            static_cast<uint16_t>(1u << game.periodic_seat);
    }

    // Calls within the match are checked through their effects on the stores.
    template <class Row, class Call>
    void prepare(
        const Row& row,
        const Call* calls,
        const Action* actions,
        std::span<const HandlerVertex> expected
    ) {
        std::printf("%s\n", row.name);
        game.view_x = row.game_view_x;
        game.view_y = row.game_view_y;
        const auto* r = row.game_clip;
        scene.clip = {r[0], r[1], r[2], r[3]};
        vertices = expected;
        for (const auto& call : std::span{calls + row.first_call, row.call_count}) {
            Step step{actions[call.called]};
            step.result = call.result.offset;
            for (unsigned i = 0; i < call.argument_count; ++i)
                step.arg[i] = call.arguments[i].offset;
            switch (step.action) {
            case allocate:
                path.resize(static_cast<size_t>(step.arg[0]) / 8);
                scene.points = path;
                break;
            case seen:
                set_sight(step);
                break;
            case release:
            case stream:
                break;
            default:
                steps.push_back(step);
            }
        }
    }

    template <class Row, class Change, class Fn>
    void check(
        const Row& row,
        const Change* changes,
        int points_id,
        int shot_id,
        int stream_id,
        std::span<const HandlerVertex>& remaining,
        Fn run
    ) {
        auto expected_path = path;
        auto expected_shot = shot;
        auto expected_seed = seed;
        for (const auto& change : std::span{changes + row.first_change, row.change_count}) {
            if (change.buffer == points_id)
                reinterpret_cast<uint8_t*>(expected_path.data())[change.offset] = change.value;
            else if (change.buffer == shot_id)
                reinterpret_cast<uint8_t*>(&expected_shot)[change.offset] = change.value;
            else if (change.buffer == stream_id)
                reinterpret_cast<uint8_t*>(&expected_seed)[change.offset - 20] = change.value;
            else
                OA_CHECK(false);
        }
        run();
        OA_CHECK(cursor == steps.size());
        OA_CHECK(!lock.use_count);
        OA_CHECK(seed == expected_seed);
        OA_CHECK(std::memcmp(&shot, &expected_shot, sizeof shot) == 0);
        OA_CHECK(
            path.empty() || std::memcmp(path.data(), expected_path.data(), path.size() * 8) == 0
        );
        remaining = vertices;
    }
};

void check_bolts() {
    std::span<const HandlerVertex> remaining = bolt_vertices;
    for (const auto& row : bolt_cases) {
        Run run;
        run.prepare(row, bolt_calls, bolt_actions, remaining);
        run.midpoint = true;
        const auto& c = row.style_colours;
        const LightningStyle style{row.style_passes, row.style_amplitude, c[0], c[1], c[2]};
        run.check(row, bolt_changes, bolt_points, -1, -1, remaining, [&] {
            render_draw_lightning(point(row.start_pos), point(row.end_pos), style, run.scene);
        });
    }
    OA_CHECK(remaining.empty());
}

void set_style(auto& kind, const auto& row) {
    kind.bolt_count = row.kind_passes;
    kind.jagginess = row.kind_amplitude;
    kind.inner_color = row.kind_colours[0];
    kind.middle_color = row.kind_colours[1];
    kind.outer_color = row.kind_colours[2];
}

void check_beams() {
    std::span<const HandlerVertex> remaining = beam_vertices;
    for (const auto& row : beam_cases) {
        Run run;
        KingdomsLightningWeapon weapon{};
        set_style(weapon, row);
        set_position(run.owner, row.owner_pos);
        run.game.periodic_seat = row.game_seat;
        run.game.sim_tick = row.game_tick;
        run.scene.width = row.game_size[0];
        run.scene.height = row.game_size[1];
        run.weapons[1].weapon_art = static_cast<uint32_t>(row.weapon_art);
        run.sequence.frames.resize(2);
        KingdomsFeatureCursor cursor{};
        cursor.frame = row.shot_frame;
        cursor.sequence = row.shot_sequence;
        auto& shot = run.shot;
        std::memcpy(shot.weapon_art_state, &cursor, sizeof cursor);
        shot.flags = row.shot_flags;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.ready_tick = row.shot_ready;
        shot.effect = row.shot_effect.buffer == beam_texture ? 9 : 0;
        run.effect.width = row.texture_width;
        run.effect.height = row.texture_height;
        run.effect.surface = static_cast<uint32_t>(row.texture_stride);
        run.effect.pitch = static_cast<uint32_t>(row.texture_rows);
        run.effect.tail_a = static_cast<uint32_t>(row.texture_handle);
        run.effect.tail_b = 1;
        run.effect.tail_c = 128;
        run.effect.packed[0] = 6032;
        run.effect.packed[255] = 65244;
        run.picture[2] = 255;
        run.scene.picture_memory = run.picture;
        run.prepare(row, beam_calls, beam_actions, remaining);
        // Keep both records allocated, but exclude the selected slot from the table.
        // Without the bounds check the same draw below would still succeed.
        if (row.weapon_art && !shot.effect) {
            oa::test::expect_abort([&] {
                run.match.weapons.count = 1;
                render_draw_textured_beam(weapon, shot, run.scene);
            });
        }
        run.check(row, beam_changes, beam_points, beam_shot, -1, remaining, [&] {
            render_draw_textured_beam(weapon, shot, run.scene);
        });
    }
    OA_CHECK(remaining.empty());
}

template <class Rows, class Call, class Change, class Fn>
void check_area(
    const Rows& rows,
    const Call* calls,
    const Change* changes,
    int points_id,
    int shot_id,
    int stream_id,
    Fn draw_bolt
) {
    std::span<const HandlerVertex> remaining = area_vertices;
    for (const auto& row : rows) {
        Run run;
        KingdomsRemoteBolt weapon{};
        set_style(weapon, row);
        weapon.show_effect = row.kind_enabled;
        run.place_muzzle();
        run.seed = row.stream_seed;
        run.weapons[1].area_of_effect = row.weapon_area;
        run.shot.flags = row.shot_flags;
        std::memcpy(run.shot.block_after_live, row.shot_saved, 12);
        std::memcpy(run.shot.block_after_objects, &row.shot_index, 4);
        set_position(run.owner, row.owner_pos);
        run.owner.type_index = 4;
        run.count = row.targets_count;
        set_position(run.targets[0], row.units_first);
        set_position(run.targets[1], row.units_second);
        set_position(run.targets[2], row.units_third);
        for (auto& unit : run.targets) {
            unit.seat_byte = 1;
            unit.type_index = 2;
        }
        run.prepare(row, calls, area_actions, remaining);
        run.check(row, changes, points_id, shot_id, stream_id, remaining, [&] {
            draw_bolt(weapon, run.shot, run.scene);
        });
    }
    OA_CHECK(remaining.empty());
}
} // namespace

int main() {
    check_bolts();
    check_beams();
    check_area(
        control_cases,
        control_calls,
        control_changes,
        control_points,
        control_shot,
        control_stream,
        render_draw_mind_control_lightning
    );
    check_area(
        freeze_cases,
        freeze_calls,
        freeze_changes,
        freeze_points,
        freeze_shot,
        freeze_stream,
        render_draw_freeze_lightning
    );
    return oa::test::check_exit_status();
}

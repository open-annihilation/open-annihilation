// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture rate, the detail it allows and the monarchs' shadows, against
// the first pictures of five battles recorded in the original game.

#include "picture_pace.hpp"

#include "oa/kingdoms/present/model/overlay.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

namespace original {
// Reference cases, generated: set nppqnsxkkj, 11 cases. Do not edit by hand.
enum DetailWalkBuffer : int8_t {
    detail_walk_device,
    detail_walk_game,
    detail_walk_options,
    detail_walk_settings,
    detail_walk_cursor,
    detail_walk_panel,
    detail_walk_pool
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DetailWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DetailWalkCase {
    int32_t draw{};
    int32_t settings_width{};
    int32_t settings_height{};
    DetailWalkRef match{};
    DetailWalkRef prefs{};
    uint8_t automatic{};
    int32_t speed{};
    int32_t margin{};
    uint16_t rate{};
    bool automatic_written{};
    uint8_t automatic_after{};
    bool speed_written{};
    int32_t speed_after{};
    bool margin_written{};
    int32_t margin_after{};
    bool rate_written{};
    uint16_t rate_after{};
    /// Index into detail_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DetailWalkCase detail_walk_cases[] = {
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     15,
     2,
     5u,
     false,
     0,
     true,
     14,
     false,
     0,
     false,
     0,
     0,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     14,
     2,
     5u,
     false,
     0,
     true,
     13,
     false,
     0,
     false,
     0,
     20,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     8,
     2,
     5u,
     false,
     0,
     true,
     7,
     false,
     0,
     false,
     0,
     40,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     7,
     2,
     5u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     60,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     7,
     2,
     16u,
     false,
     0,
     true,
     8,
     false,
     0,
     false,
     0,
     80,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     14,
     2,
     16u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     100,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     15,
     2,
     16u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     120,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     133,
     2,
     131u,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     140,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     15,
     2,
     131u,
     false,
     0,
     true,
     16,
     false,
     0,
     false,
     0,
     160,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     1u,
     133,
     2,
     83u,
     false,
     0,
     true,
     132,
     false,
     0,
     false,
     0,
     180,
     20},
    {0,
     640,
     480,
     {detail_walk_game, 0},
     {detail_walk_options, 0},
     0u,
     15,
     2,
     60u,
     false,
     0,
     true,
     30,
     false,
     0,
     false,
     0,
     200,
     20},
};

enum DetailWalkCalled : uint8_t {
    detail_walk_calls_holder,
    detail_walk_calls_acquire,
    detail_walk_calls_release,
    detail_walk_calls_state,
    detail_walk_calls_clip,
    detail_walk_calls_pass,
    detail_walk_calls_bind,
    detail_walk_calls_quad,
    detail_walk_calls_terrain,
    detail_walk_calls_footprints,
    detail_walk_calls_motion,
    detail_walk_calls_los,
    detail_walk_calls_fog,
    detail_walk_calls_cursor,
    detail_walk_calls_frame,
    detail_walk_calls_reset,
    detail_walk_calls_ghost,
    detail_walk_calls_stats,
    detail_walk_calls_builder,
    detail_walk_calls_traffic,
    detail_walk_calls_messages,
    detail_walk_calls_path,
    detail_walk_calls_measure,
    detail_walk_calls_panel,
    detail_walk_calls_effects,
    detail_walk_calls_markers,
    detail_walk_calls_key,
    detail_walk_calls_input,
    detail_walk_calls_lock,
    detail_walk_calls_enter,
    detail_walk_calls_leave,
    detail_walk_calls_text,
    detail_walk_calls_phase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DetailWalkCall {
    DetailWalkCalled called{};
    uint8_t argument_count{};
    DetailWalkRef arguments[2]{};
    DetailWalkRef result{};
};

inline constexpr DetailWalkCall detail_walk_calls[] = {
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_clip, 2, {{detail_walk_device, 0}, {-2, 0}}, {-1, 0}},
    {detail_walk_calls_terrain, 0, {}, {-1, 0}},
    {detail_walk_calls_footprints, 0, {}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_acquire, 1, {{-1, 42}}, {detail_walk_device, 0}},
    {detail_walk_calls_pass, 2, {{detail_walk_device, 0}, {-1, 9}}, {-1, 0}},
    {detail_walk_calls_state, 2, {{detail_walk_device, 0}, {-1, 8}}, {-1, 0}},
    {detail_walk_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {detail_walk_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_cursor, 0, {}, {detail_walk_cursor, 0}},
    {detail_walk_calls_frame, 1, {{detail_walk_cursor, 0}}, {-1, 0}},
    {detail_walk_calls_reset, 1, {{detail_walk_device, 0}}, {-1, 0}},
    {detail_walk_calls_holder, 0, {}, {-1, 42}},
    {detail_walk_calls_release, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases nppqnsxkkj.
} // namespace original

namespace {
using namespace oa::kingdoms;
namespace model = present::model;

// clang-format off
/// One picture of a recorded battle, the monarch's only model in view.
struct Picture {
    uint16_t counted{};       ///< pictures in the last second
    int32_t measured{};       ///< pictures a second from the last two, times 100
    int32_t roll{};           ///< the model's redraw roll
    uint32_t since{};         ///< pictures since the pose last changed
    bool forced{};            ///< redrawn whatever the roll
    int32_t limit{};          ///< detail limit after the picture
    int32_t rate{};           ///< redraw rate after the picture
    uint8_t shadow{};         ///< divisor of the shadow's resolution
};
constexpr Picture pictures[] = {
    {4, 10723, 6868, 0, false, 14, 16, 1},
    {6, 209, 25547, 0, true, 13, 15, 1},
    {6, 2840, 27644, 1, false, 12, 16, 1},
    {6, 3830, 32662, 2, false, 11, 17, 1},
    {6, 3689, 32757, 3, false, 10, 18, 1},
    {6, 958, 20037, 4, false, 9, 17, 1},
    {6, 3957, 12859, 5, false, 8, 18, 1},
    {6, 4507, 8723, 6, false, 8, 19, 1},
    {6, 5711, 9741, 7, false, 8, 20, 1},
    {6, 5532, 27529, 8, false, 8, 21, 1},
    {6, 2224, 778, 9, false, 8, 22, 1},
    {6, 5805, 12316, 10, false, 8, 23, 1},
    {6, 5513, 3035, 11, false, 8, 24, 1},
    {6, 5523, 22190, 12, false, 8, 25, 1},
    {6, 5785, 1842, 13, false, 8, 26, 1},
    {6, 1342, 288, 14, false, 8, 25, 1},
    {4, 10834, 6868, 0, false, 14, 16, 1},
    {6, 1227, 25547, 0, true, 13, 15, 1},
    {6, 3968, 27644, 1, false, 12, 16, 1},
    {6, 4181, 32662, 2, false, 11, 17, 1},
    {6, 4043, 32757, 3, false, 10, 18, 1},
    {6, 3085, 20037, 4, false, 9, 19, 1},
    {6, 4263, 12859, 5, false, 8, 20, 1},
    {6, 4256, 8723, 6, false, 8, 21, 1},
    {6, 4222, 9741, 7, false, 8, 22, 1},
    {6, 4475, 27529, 8, false, 8, 23, 1},
    {6, 4209, 778, 9, false, 8, 24, 1},
    {6, 5724, 12316, 10, false, 8, 25, 1},
    {6, 5863, 3035, 11, false, 8, 26, 1},
    {6, 5926, 22190, 12, false, 8, 27, 1},
    {6, 5792, 1842, 13, false, 8, 28, 1},
    {6, 4010, 288, 14, false, 8, 29, 1},
    {4, 10947, 6868, 0, false, 14, 16, 1},
    {4, 1265, 25547, 0, true, 13, 15, 1},
    {4, 3774, 27644, 0, false, 12, 16, 1},
    {4, 4008, 32662, 0, false, 11, 17, 1},
    {4, 3872, 32757, 0, false, 10, 18, 1},
    {4, 3180, 20037, 0, false, 9, 19, 2},
    {4, 3869, 12859, 1, false, 8, 20, 2},
    {4, 4192, 8723, 2, false, 7, 21, 2},
    {4, 3936, 9741, 3, false, 6, 22, 2},
    {4, 4137, 27529, 4, false, 6, 23, 2},
    {4, 3199, 778, 5, false, 6, 24, 2},
    {4, 4138, 12316, 6, false, 6, 25, 2},
    {4, 4076, 3035, 7, false, 6, 26, 2},
    {4, 4119, 22190, 8, false, 6, 27, 2},
    {4, 4107, 1842, 9, false, 6, 28, 2},
    {4, 2937, 288, 10, false, 6, 29, 2},
    {5, 9934, 6868, 0, false, 14, 16, 1},
    {5, 930, 25547, 0, true, 13, 15, 1},
    {5, 2841, 27644, 0, false, 12, 16, 1},
    {5, 3239, 32662, 0, false, 11, 17, 1},
    {5, 3292, 32757, 0, false, 10, 18, 1},
    {5, 2520, 20037, 0, false, 9, 19, 1},
    {5, 3194, 12859, 1, false, 8, 20, 1},
    {5, 3410, 8723, 2, false, 7, 21, 1},
    {5, 3344, 9741, 3, false, 7, 22, 1},
    {5, 3493, 27529, 4, false, 7, 23, 1},
    {5, 2593, 778, 5, false, 7, 24, 1},
    {5, 3170, 12316, 6, false, 7, 25, 1},
    {5, 3446, 3035, 7, false, 7, 26, 1},
    {5, 3337, 22190, 8, false, 7, 27, 1},
    {5, 3410, 1842, 9, false, 7, 28, 1},
    {5, 2336, 288, 10, false, 7, 27, 1},
    {5, 10469, 6868, 0, false, 14, 16, 1},
    {5, 686, 25547, 0, true, 13, 15, 2},
    {5, 3161, 27644, 0, false, 12, 16, 2},
    {5, 3691, 32662, 0, false, 11, 17, 2},
    {5, 2921, 32757, 0, false, 10, 18, 2},
    {5, 929, 20037, 0, false, 9, 17, 2},
    {5, 3175, 12859, 1, false, 8, 18, 2},
    {5, 3327, 8723, 2, false, 7, 19, 2},
    {5, 3231, 9741, 3, false, 7, 20, 2},
    {5, 3807, 27529, 4, false, 7, 21, 2},
    {5, 2643, 778, 5, false, 7, 22, 2},
    {5, 3539, 12316, 6, false, 7, 23, 2},
    {5, 3963, 3035, 7, false, 7, 24, 2},
    {5, 3961, 22190, 8, false, 7, 25, 2},
    {5, 2621, 1842, 9, false, 7, 26, 2},
    {5, 2334, 288, 10, false, 7, 25, 2},
};
/// A seed 1 skirmish on each side's own world, two ticks a picture.
struct Battle {
    const char* side{};
    uint16_t monarch{};       ///< the monarch's unit slot
    std::size_t first{}, count{};
};
constexpr Battle battles[] = {
    {"aramon", 135, 0, 16},
    {"veruna", 135, 16, 16},
    {"taros", 135, 32, 16},
    {"zhon", 53, 48, 16},
    {"creon", 129, 64, 16},
};
// clang-format on

/// Paints nothing and answers with the recorded roll.
struct Painter {
    int32_t roll{};
    uint32_t painted{};

    [[nodiscard]] int32_t random() const { return roll; }

    [[nodiscard]] static int32_t height(const KingdomsUnit&) { return 0; }

    static void alternate(present::core::PicturePoint) {}

    [[nodiscard]] static bool query(oa_ref32, uint32_t) { return false; }

    void shadow() { ++painted; }

    static void state(oa_ref32, uint32_t) {}

    static void quad(const auto&, present::core::PicturePoint, uint8_t) {}
};

/// The monarch of a recorded battle and the display it is drawn with.
struct Scene {
    KingdomsUnit unit{};
    KingdomsModelObject object{};
    ui::hud::BattleFrameDisplay display{};
    Painter painter{};

    explicit Scene(uint16_t slot) {
        unit.slot_index = slot;
        unit.type_index = 1;
        display.automatic = true;
        display.margin = 2;
    }

    /// Draws one picture: the model under the limit the last one left, then the limit.
    /// @return true when the shadow was painted again
    bool draw(model::ModelRefresh& budget, const Picture& picture, uint16_t counted) {
        const auto before = painter.painted;
        painter.roll = picture.roll;
        object.draw_count = picture.since;
        object.refresh_layers = picture.forced;
        model::ModelOverlay view{{object, unit}};
        view.shadows = true;
        view.redraw_percent = 101;
        const bool update = model::overlay::redraw(budget, view.redraw_percent, painter);
        model::overlay::shadow(painter, view, budget, update, 0);
        object.shadow.picture = 1;
        display.rate = counted;
        display.speed = budget.detail_limit;
        ui::hud::ui_hud_follow_rate(display);
        budget.detail_limit = display.speed;
        return painter.painted != before;
    }
};

std::span<const Picture> recorded(const Battle& battle) {
    return std::span(pictures).subspan(battle.first, battle.count);
}

/// With the recorded rates, every picture leaves the recorded limit, redraw
/// rate and shadow.
void check_recorded_battles() {
    for (const auto& battle : battles) {
        Scene scene{battle.monarch};
        model::ModelRefresh budget{};
        for (const auto& picture : recorded(battle)) {
            budget.measured_rate = picture.measured / 100.0;
            scene.draw(budget, picture, picture.counted);
            OA_CHECK(budget.detail_limit == picture.limit);
            OA_CHECK(budget.rate == picture.rate);
            OA_CHECK(scene.object.shadow.detail_divisor == picture.shadow);
        }
    }
}

/// Creon's monarch, in slot 129, is painted again with the second picture,
/// under a limit of 14, and Taros's, in slot 135, with the sixth, under 10.
/// Both limits select the reduced shadow. Aramon's keeps its full one.
void check_reduced_shadows() {
    constexpr struct {
        std::size_t battle;
        std::size_t picture; ///< the first with a reduced shadow, or the count
        int32_t limit;       ///< what the picture before it left
    } reduced[] = {{4, 1, 14}, {2, 5, 10}, {0, 16, 8}};

    for (const auto& expected : reduced) {
        const auto& battle = battles[expected.battle];
        Scene scene{battle.monarch};
        model::ModelRefresh budget{};
        std::size_t drawn = 0;
        int32_t limit = 0;
        for (const auto& picture : recorded(battle)) {
            limit = budget.detail_limit;
            budget.measured_rate = picture.measured / 100.0;
            scene.draw(budget, picture, picture.counted);
            if (scene.object.shadow.detail_divisor == 2)
                break;
            ++drawn;
        }
        OA_CHECK(drawn == expected.picture);
        OA_CHECK(limit == expected.limit);
    }
}

/// The counted-out pace of a fixed run ends on the recorded shadows too.
void check_fixed_pace() {
    for (const auto& battle : battles) {
        app::FixedPace fixed{};
        Scene scene{battle.monarch};
        for (const auto& picture : recorded(battle)) {
            fixed.step();
            scene.draw(fixed.pace.refresh, picture, fixed.pace.counted);
        }
        OA_CHECK(scene.object.shadow.detail_divisor == recorded(battle).back().shadow);
    }
}

/// One picture moves the limit at most one step: down from the 15 a match starts
/// with, up when its first second is counted, and not at all inside the margin.
void check_limit_steps() {
    for (const auto& c : original::detail_walk_cases) {
        ui::hud::BattleFrameDisplay display{};
        display.automatic = c.automatic;
        display.speed = c.speed;
        display.margin = c.margin;
        display.rate = c.rate;
        ui::hud::ui_hud_follow_rate(display);
        OA_CHECK(display.speed == (c.speed_written ? c.speed_after : c.speed));
        OA_CHECK(display.margin == c.margin && display.rate == c.rate);
    }
}

/// Half of the recorded skirmishes go no lower than 7 before their first
/// second is counted, and a fixed run follows them down.
void check_fixed_low_point() {
    app::FixedPace fixed{};
    Scene scene{135};
    auto lowest = fixed.pace.refresh.detail_limit;
    for (int tick = 0; tick < 300; tick += 2) {
        fixed.step();
        scene.draw(fixed.pace.refresh, {.since = 1}, fixed.pace.counted);
        lowest = std::min(lowest, fixed.pace.refresh.detail_limit);
    }
    OA_CHECK(lowest == 7);
}

/// The first chapter of the Book of Darien shows twelve models, each lowering the
/// redraw rate by one. These are its first seven recorded pictures.
void check_fixed_chapter() {
    constexpr uint16_t counted = 131;
    constexpr int32_t limit = 133;
    constexpr int32_t rates[] = {113, 101, 89, 77, 65, 53, 41};
    app::FixedPace fixed{};
    fixed.follow_briefing();
    Scene scene{1};
    for (const auto rate : rates) {
        fixed.step();
        for (int i = 0; i < 12; ++i)
            scene.draw(fixed.pace.refresh, {.since = 1}, fixed.pace.counted);
        OA_CHECK(fixed.pace.counted == counted);
        OA_CHECK(fixed.pace.refresh.detail_limit == limit);
        OA_CHECK(fixed.pace.refresh.rate == rate);
    }
    // The next count those recordings read is 83.
    while (fixed.pace.counted == counted && fixed.pictures < 100)
        fixed.step();
    OA_CHECK(fixed.pace.counted == 83);
}

/// At a steady sixty pictures a second the menus' count carries into the
/// battle, so the limit climbs from its start and never falls.
void check_steady_rate() {
    app::PicturePace pace{};
    double now = 100;
    const auto next = [&] { pace.sample(now += 1.0 / 60.0); };
    next();
    OA_CHECK(pace.refresh.measured_rate == 0.0);
    for (int i = 0; i < 180; ++i)
        next();
    OA_CHECK(pace.refresh.detail_limit == 15 && pace.counted == 60);
    OA_CHECK(std::abs(pace.refresh.measured_rate - 60.0) < 0.001);
    Scene scene{135};
    for (int i = 0; i < 120; ++i) {
        const auto before = pace.refresh.detail_limit;
        next();
        scene.draw(pace.refresh, {.since = 1}, pace.counted);
        OA_CHECK(pace.refresh.detail_limit >= before);
    }
    OA_CHECK(pace.refresh.detail_limit > 50);
}

/// The machine's clock feeds the same count: no second is over yet.
void check_machine_clock() {
    app::PicturePace pace{};
    pace.sample();
    pace.sample();
    OA_CHECK(pace.display.frames == 2 && pace.counted == 0);
    OA_CHECK(pace.last > 0.0);
}

/// Pictures closer than a tenth of a millisecond measure 10,000 a second, the
/// highest rate any recorded picture has. Before the first there is no rate.
void check_time_step() {
    model::ModelRefresh budget{};
    model::overlay::measure(budget, 5.0, 5.0);
    OA_CHECK(budget.measured_rate == 10000.0);
    model::overlay::measure(budget, 5.0, 5.00005);
    OA_CHECK(budget.measured_rate == 10000.0);
    model::overlay::measure(budget, 5.0, 5.5);
    OA_CHECK(budget.measured_rate == 2.0);
    model::overlay::measure(budget, 0.0, 5.5);
    OA_CHECK(budget.measured_rate == 0.0);
}
} // namespace

int main() {
    check_recorded_battles();
    check_reduced_shadows();
    check_fixed_pace();
    check_limit_steps();
    check_fixed_low_point();
    check_fixed_chapter();
    check_steady_rate();
    check_machine_clock();
    check_time_step();
    return oa::test::check_exit_status();
}

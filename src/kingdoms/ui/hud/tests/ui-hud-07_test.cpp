// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle frame calls, texture coordinates, rotating dashes and depth order.
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/test/check.hpp"
#include "oa/base/geometry/camera.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
namespace vis = sim::visibility;
using sim::map::TerrainVertex;
using sim::core::battle::AxisVector;

// Reference cases, generated: set znjphzsgqh, 6 cases. Do not edit by hand.
enum PlateBuffer : int8_t { plate_device, plate_game, plate_unit, plate_def };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlateCase {
    PlateRef subject{};
    int32_t x{};
    int32_t y{};
    /// Bit pattern.
    uint32_t game_scale{};
    uint32_t game_texture{};
    int16_t unit_health{};
    uint32_t def_maximum{};
    PlateRef match{};
    /// Index into plate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlateCase plate_cases[] = {
    {{plate_unit, 0}, 71, 14, 0x00000000u, 65u, -1, 0u, {plate_game, 0}, 0, 6},
    {{plate_unit, 0}, 0, 2, 0x00000000u, 65u, 0, 0u, {plate_game, 0}, 6, 6},
    {{plate_unit, 0}, 2, -3, 0x3dcccccdu, 65u, 1, 99u, {plate_game, 0}, 12, 7},
    {{plate_unit, 0}, 130, 88, 0x3d000000u, 65u, 49, 100u, {plate_game, 0}, 19, 7},
    {{plate_unit, 0},
     2147483647,
     (-2147483647 - 1),
     0x3ca3d70au,
     65u,
     100,
     100u,
     {plate_game, 0},
     26,
     7},
    {{plate_unit, 0}, 0, 0, 0x3e800000u, 65u, 32767, 2147483649u, {plate_game, 0}, 33, 7},
};

enum PlateCalled : uint8_t {
    plate_calls_holder,
    plate_calls_acquire,
    plate_calls_release,
    plate_calls_state,
    plate_calls_quad
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlateCall {
    PlateCalled called{};
    uint8_t argument_count{};
    PlateRef arguments[3]{};
    PlateRef result{};
};

inline constexpr PlateCall plate_calls[] = {
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_quad, 3, {{plate_device, 0}, {-1, 65}, {-2, 0}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_quad, 3, {{plate_device, 0}, {-1, 65}, {-2, 0}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_quad, 3, {{plate_device, 0}, {-1, 65}, {-2, 0}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_acquire, 1, {{-1, 42}}, {plate_device, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 4}}, {-1, 0}},
    {plate_calls_state, 2, {{plate_device, 0}, {-1, 7}}, {-1, 0}},
    {plate_calls_quad, 3, {{plate_device, 0}, {-1, 65}, {-2, 0}}, {-1, 0}},
    {plate_calls_holder, 0, {}, {-1, 42}},
    {plate_calls_release, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases znjphzsgqh.

// Reference cases, generated: set jkzqhgshnq, 10 cases. Do not edit by hand.
enum RingBuffer : int8_t { ring_device, ring_game, ring_unit, ring_def, ring_custom };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RingCase {
    const char* name{};
    RingRef subject{};
    uint32_t game_hide{};
    uint32_t game_clock{};
    int32_t game_vx{};
    int32_t game_vy{};
    int16_t unit_health{};
    uint16_t unit_slot{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_heading{};
    uint32_t def_maximum{};
    uint32_t def_model{};
    RingRef def_object{};
    RingRef match{};
    /// Index into ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RingCase ring_cases[] = {
    {"case 0", {ring_unit, 0}, 1u, 0u, 7, -6, 5, 17u, 2147430418, -12345, 123456, 0, 10u, 1u,
     {-1, 0},  {ring_game, 0}, 0,  0,  0, 0},
    {"case 1", {ring_unit, 0}, 0u, 15u, 7, -6, 24, 17u, 2147430418, -12345, 123456, 0, 100u, 1u,
     {-1, 0},  {ring_game, 0}, 0,  0,   0, 7},
    {"case 2", {ring_unit, 0}, 0u, 131070u, 7, -6, 50, 17u, 2147430418, -12345, 123456, 0, 101u, 0u,
     {-1, 0},  {ring_game, 0}, 0,  3,       7, 10},
    {"case 3", {ring_unit, 0}, 0u,     4294967295u, 7,     -6,   91,
     17u,      2147430418,     -12345, 123456,      16384, 100u, 1u,
     {-1, 0},  {ring_game, 0}, 3,      0,           17,    7},
    {"case 4", {ring_unit, 0}, 0u, 555u, 7,  -6, 100, 17u, 2147430418, -12345, 123456, 0, 100u, 1u,
     {-1, 0},  {ring_game, 0}, 3,  0,    24, 7},
    {"case 5", {ring_unit, 0}, 0u, 987u, 7,  -6, -3, 17u, 2147430418, -12345, 123456, 0, 111u, 1u,
     {-1, 0},  {ring_game, 0}, 3,  0,    31, 7},
    {"case 6", {ring_unit, 0}, 0u, 41u, 7,  -6, 37, 17u, 2147430418, -12345, 123456, 0, 100u, 1u,
     {-1, 0},  {ring_game, 0}, 3,  0,   38, 7},
    {"case 7", {ring_unit, 0}, 0u, 514u, 7,  -6, 1, 17u, 2147430418, -12345, 123456, 0, 101u, 1u,
     {-1, 0},  {ring_game, 0}, 3,  0,    45, 7},
    {"case 8", {ring_unit, 0}, 0u, 10u, 7,  -6, 31, 17u, 2147430418, 20000, 123456, 0, 64u, 42u,
     {-1, 0},  {ring_game, 0}, 3,  0,   52, 7},
    {"custom model",
     {ring_unit, 0},
     0u,
     106u,
     7,
     -6,
     43,
     17u,
     2147430418,
     -12345,
     123456,
     0,
     100u,
     0u,
     {ring_custom, 1},
     {ring_game, 0},
     3,
     4,
     59,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RingChange ring_changes[] = {
    {ring_def, 330, 0x39},
    {ring_def, 331, 0x30},
    {ring_def, 672, 0x63},
    {ring_def, 330, 0x39},
    {ring_def, 331, 0x30},
    {ring_def, 672, 0x63},
    {ring_custom, 0, 0xff},
};

enum RingCalled : uint8_t {
    ring_calls_holder,
    ring_calls_acquire,
    ring_calls_release,
    ring_calls_state,
    ring_calls_bind,
    ring_calls_lines,
    ring_calls_bounds,
    ring_calls_cache,
    ring_calls_load,
    ring_calls_extent
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RingCall {
    RingCalled called{};
    uint8_t argument_count{};
    RingRef arguments[4]{};
    RingRef result{};
};

inline constexpr RingCall ring_calls[] = {
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_cache, 0, {}, {-1, 0}},
    {ring_calls_load, 1, {{ring_def, 32}}, {-1, 99}},
    {ring_calls_extent, 1, {{-1, 99}}, {-1, 12345}},
    {ring_calls_bounds, 4, {{-1, 99}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_bounds, 4, {{-1, 42}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {ring_calls_cache, 0, {}, {-1, 0}},
    {ring_calls_load, 1, {{ring_custom, 1}}, {-1, 99}},
    {ring_calls_extent, 1, {{-1, 99}}, {-1, 12345}},
    {ring_calls_bounds, 4, {{-1, 99}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_acquire, 1, {{-1, 42}}, {ring_device, 0}},
    {ring_calls_bind, 3, {{ring_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ring_calls_lines, 4, {{ring_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 42}},
    {ring_calls_release, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases jkzqhgshnq.

// Reference cases, generated: set pxktthhqnp, 7 cases. Do not edit by hand.
enum SceneBuffer : int8_t {
    scene_device,
    scene_game,
    scene_options,
    scene_settings,
    scene_units,
    scene_ids,
    scene_def,
    scene_machine,
    scene_squads,
    scene_plots,
    scene_features,
    scene_rows,
    scene_heads,
    scene_counts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SceneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SceneCase {
    const char* name{};
    int32_t draw{};
    int32_t game_vx{};
    int32_t game_vy{};
    uint32_t game_cols{};
    uint32_t game_rows{};
    uint32_t game_mapx{};
    uint32_t game_mapy{};
    uint32_t game_count{};
    /// Bit pattern.
    uint32_t game_scale{};
    uint32_t game_texture{};
    uint32_t game_input{};
    uint32_t game_marks{};
    uint8_t settings_fog{};
    uint8_t settings_cheat{};
    uint8_t settings_show{};
    uint8_t settings_motion{};
    uint8_t settings_details{};
    uint8_t settings_time{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_bars{};
    uint8_t settings_sky{};
    uint32_t units_group{};
    uint32_t def_maximum{};
    uint32_t def_model{};
    SceneRef match{};
    SceneRef prefs{};
    uint8_t sky_enabled{};
    SceneRef sky_node{};
    SceneRef overlay{};
    int32_t shot_count{};
    bool sky_enabled_written{};
    uint8_t sky_enabled_after{};
    bool shot_count_written{};
    int32_t shot_count_after{};
    /// Index into scene_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scene_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SceneCase scene_cases[] = {
    {"case 0",
     0,
     320,
     512,
     3u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     0u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     0,
     30,
     0,
     15},
    {"case 1",
     1,
     320,
     512,
     3u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     1u,
     1u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     30,
     30,
     15,
     81},
    {"case 2",
     1,
     319,
     511,
     3u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     0u,
     0u,
     1u,
     1u,
     0u,
     0u,
     0u,
     0,
     0,
     1u,
     0u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     60,
     21,
     96,
     73},
    {"case 3",
     1,
     336,
     528,
     3u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     0u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     81,
     14,
     169,
     21},
    {"case 4",
     1,
     320,
     512,
     3u,
     2u,
     3u,
     2u,
     8u,
     0x3d000000u,
     72u,
     17u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0,
     0,
     1u,
     0u,
     7u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     95,
     27,
     190,
     63},
    {"full row continues",
     0,
     320,
     512,
     2u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     0u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     122,
     24,
     253,
     12},
    {"full row continues drawn",
     1,
     320,
     512,
     2u,
     2u,
     4u,
     3u,
     8u,
     0x3d000000u,
     72u,
     17u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     1u,
     1u,
     10u,
     100u,
     1u,
     {scene_game, 0},
     {scene_options, 0},
     1u,
     {scene_device, 0},
     {scene_device, 0},
     0,
     false,
     0,
     false,
     0,
     146,
     24,
     265,
     86},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SceneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SceneChange scene_changes[] = {
    {scene_plots, 13, 0x00}, {scene_plots, 41, 0x00}, {scene_plots, 69, 0x00},
    {scene_plots, 97, 0x00}, {scene_rows, 0, 0x38},   {scene_rows, 1, 0xb5},
    {scene_rows, 2, 0x01},   {scene_rows, 3, 0x38},   {scene_rows, 4, 0xa8},
    {scene_rows, 5, 0xb7},   {scene_rows, 6, 0x01},   {scene_rows, 7, 0x38},
    {scene_rows, 8, 0x70},   {scene_rows, 9, 0xb6},   {scene_rows, 10, 0x01},
    {scene_rows, 11, 0x38},  {scene_rows, 12, 0xe0},  {scene_rows, 13, 0xb8},
    {scene_rows, 14, 0x01},  {scene_rows, 15, 0x38},  {scene_heads, 0, 0x0c},
    {scene_heads, 1, 0x14},  {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},
    {scene_heads, 4, 0x10},  {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},
    {scene_heads, 7, 0x38},  {scene_counts, 0, 0x03}, {scene_counts, 2, 0x01},
    {scene_plots, 13, 0x00}, {scene_plots, 41, 0x00}, {scene_plots, 69, 0x00},
    {scene_plots, 97, 0x00}, {scene_rows, 0, 0x38},   {scene_rows, 1, 0xb5},
    {scene_rows, 2, 0x01},   {scene_rows, 3, 0x38},   {scene_rows, 4, 0xa8},
    {scene_rows, 5, 0xb7},   {scene_rows, 6, 0x01},   {scene_rows, 7, 0x38},
    {scene_rows, 8, 0x70},   {scene_rows, 9, 0xb6},   {scene_rows, 10, 0x01},
    {scene_rows, 11, 0x38},  {scene_rows, 12, 0xe0},  {scene_rows, 13, 0xb8},
    {scene_rows, 14, 0x01},  {scene_rows, 15, 0x38},  {scene_heads, 0, 0x0c},
    {scene_heads, 1, 0x14},  {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},
    {scene_heads, 4, 0x10},  {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},
    {scene_heads, 7, 0x38},  {scene_counts, 0, 0x03}, {scene_counts, 2, 0x01},
    {scene_plots, 13, 0x00}, {scene_rows, 12, 0x38},  {scene_rows, 13, 0xb5},
    {scene_rows, 14, 0x01},  {scene_rows, 15, 0x38},  {scene_rows, 16, 0xa8},
    {scene_rows, 17, 0xb7},  {scene_rows, 18, 0x01},  {scene_rows, 19, 0x38},
    {scene_rows, 20, 0x70},  {scene_rows, 21, 0xb6},  {scene_rows, 22, 0x01},
    {scene_rows, 23, 0x38},  {scene_heads, 1, 0x14},  {scene_heads, 2, 0x02},
    {scene_heads, 3, 0x38},  {scene_heads, 4, 0x18},  {scene_heads, 5, 0x14},
    {scene_heads, 6, 0x02},  {scene_heads, 7, 0x38},  {scene_counts, 2, 0x03},
    {scene_plots, 97, 0x00}, {scene_rows, 0, 0xe0},   {scene_rows, 1, 0xb8},
    {scene_rows, 2, 0x01},   {scene_rows, 3, 0x38},   {scene_heads, 0, 0x04},
    {scene_heads, 1, 0x14},  {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},
    {scene_heads, 4, 0x0c},  {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},
    {scene_heads, 7, 0x38},  {scene_counts, 0, 0x01}, {scene_plots, 13, 0x00},
    {scene_rows, 0, 0x38},   {scene_rows, 1, 0xb5},   {scene_rows, 2, 0x01},
    {scene_rows, 3, 0x38},   {scene_rows, 4, 0xa8},   {scene_rows, 5, 0xb7},
    {scene_rows, 6, 0x01},   {scene_rows, 7, 0x38},   {scene_rows, 8, 0x70},
    {scene_rows, 9, 0xb6},   {scene_rows, 10, 0x01},  {scene_rows, 11, 0x38},
    {scene_rows, 12, 0xe0},  {scene_rows, 13, 0xb8},  {scene_rows, 14, 0x01},
    {scene_rows, 15, 0x38},  {scene_heads, 0, 0x0c},  {scene_heads, 1, 0x14},
    {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},  {scene_heads, 4, 0x10},
    {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},  {scene_heads, 7, 0x38},
    {scene_counts, 0, 0x03}, {scene_counts, 2, 0x01}, {scene_plots, 13, 0x00},
    {scene_plots, 69, 0x00}, {scene_rows, 0, 0x38},   {scene_rows, 1, 0xb5},
    {scene_rows, 2, 0x01},   {scene_rows, 3, 0x38},   {scene_rows, 4, 0xa8},
    {scene_rows, 5, 0xb7},   {scene_rows, 6, 0x01},   {scene_rows, 7, 0x38},
    {scene_rows, 8, 0x70},   {scene_rows, 9, 0xb6},   {scene_rows, 10, 0x01},
    {scene_rows, 11, 0x38},  {scene_heads, 0, 0x0c},  {scene_heads, 1, 0x14},
    {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},  {scene_heads, 4, 0x0c},
    {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},  {scene_heads, 7, 0x38},
    {scene_counts, 0, 0x03}, {scene_counts, 2, 0x01}, {scene_plots, 13, 0x00},
    {scene_plots, 69, 0x00}, {scene_rows, 0, 0x38},   {scene_rows, 1, 0xb5},
    {scene_rows, 2, 0x01},   {scene_rows, 3, 0x38},   {scene_rows, 4, 0xa8},
    {scene_rows, 5, 0xb7},   {scene_rows, 6, 0x01},   {scene_rows, 7, 0x38},
    {scene_rows, 8, 0x70},   {scene_rows, 9, 0xb6},   {scene_rows, 10, 0x01},
    {scene_rows, 11, 0x38},  {scene_heads, 0, 0x0c},  {scene_heads, 1, 0x14},
    {scene_heads, 2, 0x02},  {scene_heads, 3, 0x38},  {scene_heads, 4, 0x0c},
    {scene_heads, 5, 0x14},  {scene_heads, 6, 0x02},  {scene_heads, 7, 0x38},
    {scene_counts, 0, 0x03}, {scene_counts, 2, 0x01},
};

enum SceneCalled : uint8_t {
    scene_calls_holder,
    scene_calls_acquire,
    scene_calls_release,
    scene_calls_state,
    scene_calls_node,
    scene_calls_pass,
    scene_calls_bind,
    scene_calls_quad,
    scene_calls_lines,
    scene_calls_feature,
    scene_calls_visible,
    scene_calls_model,
    scene_calls_effects,
    scene_calls_markers,
    scene_calls_key,
    scene_calls_battle,
    scene_calls_hover,
    scene_calls_input,
    scene_calls_bounds,
    scene_calls_lock,
    scene_calls_enter,
    scene_calls_leave,
    scene_calls_text,
    scene_calls_phase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SceneCall {
    SceneCalled called{};
    uint8_t argument_count{};
    SceneRef arguments[6]{};
    SceneRef result{};
};

inline constexpr SceneCall scene_calls[] = {
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 2}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 4}},
     {-1, 1}},
    {scene_calls_feature, 3, {{scene_plots, 28}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 84}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 1}},
    {scene_calls_feature, 3, {{scene_plots, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 70}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 5}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 6}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 7}}, {-1, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 8}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 2}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 4}},
     {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 84}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 9}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 312}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 12}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 70}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 12}}, {-1, 0}},
    {scene_calls_effects, 0, {}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 14}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 15}}, {-1, 0}},
    {scene_calls_markers, 0, {}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 16}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 624}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 1248}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 13}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966971}, {-1, 4294966797}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966968}, {-1, 4294966798}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 17}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 312}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 1}},
    {scene_calls_feature, 3, {{scene_plots, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_effects, 0, {}, {-1, 0}},
    {scene_calls_markers, 0, {}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 624}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966972}, {-1, 4294966798}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966975}, {-1, 4294966814}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966969}, {-1, 4294966799}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 84}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 70}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {scene_calls_effects, 0, {}, {-1, 0}},
    {scene_calls_markers, 0, {}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 1248}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 1}},
    {scene_calls_battle, 0, {}, {-1, 0}},
    {scene_calls_hover, 0, {}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 312}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 1}},
    {scene_calls_feature, 3, {{scene_plots, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_effects, 0, {}, {-1, 0}},
    {scene_calls_markers, 0, {}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 624}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 1248}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966971}, {-1, 4294966797}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966976}, {-1, 4294966798}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 1}},
    {scene_calls_feature, 3, {{scene_plots, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 70}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 5}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 6}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 7}}, {-1, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 8}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 9}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 312}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_visible,
     6,
     {{scene_game, 9220}, {-1, 1}, {-1, 0}, {-1, 2}, {-1, 3}, {-1, 3}},
     {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 12}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_feature, 3, {{scene_plots, 70}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 12}}, {-1, 0}},
    {scene_calls_effects, 0, {}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 14}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 15}}, {-1, 0}},
    {scene_calls_markers, 0, {}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 16}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 624}}, {-1, 0}},
    {scene_calls_bounds, 4, {{-1, 1}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_bind, 3, {{scene_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {scene_calls_lines, 4, {{scene_device, 0}, {-1, 2}, {-2, 0}, {-1, 24}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_model, 1, {{scene_units, 624}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 10}}, {-1, 0}},
    {scene_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 13}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966971}, {-1, 4294966797}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_acquire, 1, {{-1, 42}}, {scene_device, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 4}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 7}}, {-1, 0}},
    {scene_calls_quad, 3, {{scene_device, 0}, {-1, 72}, {-2, 0}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {scene_calls_text,
     6,
     {{-1, 49}, {-1, 4294966968}, {-1, 4294966798}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {scene_calls_lock, 0, {}, {-1, 48}},
    {scene_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {scene_calls_phase, 2, {{scene_game, 97824}, {-1, 17}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 5}}, {-1, 0}},
    {scene_calls_pass, 2, {{scene_device, 0}, {-1, 9}}, {-1, 0}},
    {scene_calls_state, 2, {{scene_device, 0}, {-1, 8}}, {-1, 0}},
    {scene_calls_node, 1, {{scene_device, 0}}, {-1, 0}},
    {scene_calls_input, 1, {{-1, 17}}, {-1, 0}},
    {scene_calls_holder, 0, {}, {-1, 42}},
    {scene_calls_release, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases pxktthhqnp.

// Reference cases, generated: set smtmnmzyhj, 7 cases. Do not edit by hand.
enum DesktopBuffer : int8_t {
    desktop_device,
    desktop_game,
    desktop_options,
    desktop_settings,
    desktop_cursor,
    desktop_panel,
    desktop_unit,
    desktop_def,
    desktop_weapon,
    desktop_pool
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopCase {
    int32_t draw{};
    uint32_t game_tick{};
    uint8_t game_slow{};
    uint16_t game_first{};
    uint16_t game_last{};
    uint32_t game_stats{};
    uint32_t game_probe{};
    uint32_t game_traffic{};
    uint32_t game_path{};
    uint32_t game_texture{};
    uint32_t game_marks{};
    uint8_t settings_fog{};
    uint8_t settings_cheat{};
    uint8_t settings_show{};
    uint8_t settings_motion{};
    uint8_t settings_details{};
    uint8_t settings_time{};
    int32_t settings_width{};
    int32_t settings_height{};
    uint8_t settings_bars{};
    uint8_t settings_sky{};
    uint8_t cursor_mode{};
    uint32_t panel_bar_w{};
    uint32_t panel_bar_h{};
    uint32_t panel_menu_w{};
    /// Bit pattern.
    uint32_t unit_level{};
    uint32_t unit_active{};
    uint32_t def_maximum{};
    /// Bit pattern.
    uint32_t def_time{};
    /// Bit pattern.
    uint32_t def_worker{};
    /// Bit pattern.
    uint32_t def_mana{};
    /// Bit pattern.
    uint32_t def_recharge{};
    int32_t def_speed{};
    int32_t def_road{};
    int32_t def_water{};
    uint16_t def_leash{};
    DesktopRef def_second{};
    uint16_t weapon_damage{};
    uint16_t weapon_area{};
    int32_t weapon_range{};
    uint16_t weapon_reload{};
    uint32_t weapon_step{};
    int32_t weapon_divisor{};
    /// Bit pattern.
    uint32_t weapon_cost{};
    DesktopRef match{};
    DesktopRef prefs{};
    uint8_t automatic{};
    int32_t speed{};
    int32_t margin{};
    uint16_t rate{};
    int32_t shot_count{};
    bool automatic_written{};
    uint8_t automatic_after{};
    bool speed_written{};
    int32_t speed_after{};
    bool margin_written{};
    int32_t margin_after{};
    bool rate_written{};
    uint16_t rate_after{};
    bool shot_count_written{};
    int32_t shot_count_after{};
    /// Index into desktop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopCase desktop_cases[] = {
    {0,
     0u,
     0u,
     1u,
     1u,
     0u,
     0u,
     0u,
     1u,
     77u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     640,
     480,
     0u,
     0u,
     0u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     0u,
     20,
     2,
     0u,
     0,
     false,
     0,
     true,
     30,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     20},
    {1,
     111689u,
     4u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     77u,
     1u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     641,
     480,
     0u,
     0u,
     1u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     22u,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     20,
     88},
    {1,
     4294967295u,
     1u,
     1u,
     1u,
     0u,
     0u,
     0u,
     1u,
     77u,
     0u,
     1u,
     1u,
     1u,
     0u,
     0u,
     1u,
     640,
     481,
     0u,
     0u,
     0u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     23u,
     0,
     false,
     0,
     true,
     21,
     false,
     0,
     false,
     0,
     false,
     0,
     108,
     52},
    {1,
     0u,
     4u,
     1u,
     1u,
     0u,
     0u,
     0u,
     1u,
     77u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     800,
     600,
     0u,
     0u,
     1u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     18u,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     160,
     48},
    {0,
     1799u,
     0u,
     1u,
     1u,
     0u,
     0u,
     0u,
     1u,
     77u,
     0u,
     0u,
     1u,
     1u,
     1u,
     0u,
     1u,
     320,
     200,
     0u,
     0u,
     0u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     17u,
     0,
     false,
     0,
     true,
     19,
     false,
     0,
     false,
     0,
     false,
     0,
     208,
     26},
    {1,
     108000u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     77u,
     0u,
     0u,
     1u,
     1u,
     0u,
     1u,
     1u,
     640,
     480,
     0u,
     0u,
     1u,
     490u,
     51u,
     122u,
     0x40000000u,
     0u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {desktop_weapon, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     15u,
     0,
     false,
     0,
     true,
     19,
     false,
     0,
     false,
     0,
     false,
     0,
     234,
     55},
    {1,
     1800u,
     0u,
     1u,
     1u,
     0u,
     0u,
     0u,
     1u,
     77u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     1u,
     639,
     479,
     0u,
     0u,
     0u,
     490u,
     51u,
     122u,
     0x40000000u,
     1u,
     499u,
     0x41bc0000u,
     0xc0b80000u,
     0x42010000u,
     0x40700000u,
     131072,
     65536,
     -32768,
     50000u,
     {-1, 0},
     40000u,
     105u,
     805,
     75u,
     2147483649u,
     3,
     0x41bc0000u,
     {desktop_game, 0},
     {desktop_options, 0},
     1u,
     20,
     2,
     19u,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     289,
     37},
};

enum DesktopCalled : uint8_t {
    desktop_calls_holder,
    desktop_calls_acquire,
    desktop_calls_release,
    desktop_calls_state,
    desktop_calls_clip,
    desktop_calls_pass,
    desktop_calls_bind,
    desktop_calls_quad,
    desktop_calls_terrain,
    desktop_calls_footprints,
    desktop_calls_motion,
    desktop_calls_los,
    desktop_calls_fog,
    desktop_calls_cursor,
    desktop_calls_frame,
    desktop_calls_reset,
    desktop_calls_ghost,
    desktop_calls_stats,
    desktop_calls_builder,
    desktop_calls_traffic,
    desktop_calls_messages,
    desktop_calls_path,
    desktop_calls_measure,
    desktop_calls_panel,
    desktop_calls_hover,
    desktop_calls_effects,
    desktop_calls_markers,
    desktop_calls_key,
    desktop_calls_input,
    desktop_calls_lock,
    desktop_calls_enter,
    desktop_calls_leave,
    desktop_calls_text,
    desktop_calls_phase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopCall {
    DesktopCalled called{};
    uint8_t argument_count{};
    DesktopRef arguments[6]{};
    DesktopRef result{};
};

inline constexpr DesktopCall desktop_calls[] = {
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 21}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 3}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 5}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 6}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 7}}, {-1, 0}},
    {desktop_calls_bind, 3, {{desktop_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 8}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 9}}, {-1, 0}},
    {desktop_calls_effects, 0, {}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 14}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 15}}, {-1, 0}},
    {desktop_calls_markers, 0, {}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 16}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 10}}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 13}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 17}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 5}}, {-1, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_motion, 1, {{desktop_pool, 312}}, {-1, 0}},
    {desktop_calls_los, 0, {}, {-1, 54}},
    {desktop_calls_fog, 1, {{-1, 54}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 4}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_ghost, 0, {}, {-1, 0}},
    {desktop_calls_stats, 0, {}, {-1, 0}},
    {desktop_calls_builder, 0, {}, {-1, 0}},
    {desktop_calls_traffic, 0, {}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_hover, 0, {}, {desktop_unit, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 409}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 395}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 381}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 358}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 344}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 307}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 293}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 279}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 5}}, {-1, 0}},
    {desktop_calls_messages, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 435}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 5}, {-1, 418}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 4}}, {-1, 0}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_quad, 3, {{desktop_device, 0}, {-1, 77}, {-2, 0}}, {-1, 0}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 128}},
    {desktop_calls_quad, 3, {{desktop_device, 0}, {-1, 77}, {-2, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_path, 0, {}, {-1, 0}},
    {desktop_calls_phase, 2, {{desktop_game, 97824}, {-1, 5}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_bind, 3, {{desktop_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {desktop_calls_effects, 0, {}, {-1, 0}},
    {desktop_calls_markers, 0, {}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 5}}, {-1, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_ghost, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_hover, 0, {}, {desktop_unit, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 410}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_messages, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 434}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 4}}, {-1, 0}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 0}},
    {desktop_calls_quad, 3, {{desktop_device, 0}, {-1, 77}, {-2, 0}}, {-1, 0}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {desktop_panel, 128}},
    {desktop_calls_quad, 3, {{desktop_device, 0}, {-1, 77}, {-2, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_path, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_bind, 3, {{desktop_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {desktop_calls_effects, 0, {}, {-1, 0}},
    {desktop_calls_markers, 0, {}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 5}}, {-1, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_los, 0, {}, {-1, 54}},
    {desktop_calls_fog, 1, {{-1, 54}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_ghost, 0, {}, {-1, 0}},
    {desktop_calls_messages, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 594}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 5}, {-1, 538}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_panel, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_path, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 114}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_bind, 3, {{desktop_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {desktop_calls_effects, 0, {}, {-1, 0}},
    {desktop_calls_markers, 0, {}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 5}}, {-1, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_los, 0, {}, {-1, 54}},
    {desktop_calls_fog, 1, {{-1, 54}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_ghost, 0, {}, {-1, 0}},
    {desktop_calls_stats, 0, {}, {-1, 0}},
    {desktop_calls_builder, 0, {}, {-1, 0}},
    {desktop_calls_traffic, 0, {}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {desktop_calls_hover, 0, {}, {desktop_unit, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 409}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 395}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 381}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 358}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 344}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 330}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 307}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 293}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 68}, {-1, 279}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_messages, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 434}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_path, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_clip, 2, {{desktop_device, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_terrain, 0, {}, {-1, 0}},
    {desktop_calls_footprints, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_acquire, 1, {{-1, 42}}, {desktop_device, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_bind, 3, {{desktop_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {desktop_calls_effects, 0, {}, {-1, 0}},
    {desktop_calls_markers, 0, {}, {-1, 0}},
    {desktop_calls_key, 1, {{-1, 408}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 5}}, {-1, 0}},
    {desktop_calls_pass, 2, {{desktop_device, 0}, {-1, 9}}, {-1, 0}},
    {desktop_calls_state, 2, {{desktop_device, 0}, {-1, 8}}, {-1, 0}},
    {desktop_calls_input, 1, {{-1, 0}}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {desktop_calls_los, 0, {}, {-1, 54}},
    {desktop_calls_fog, 1, {{-1, 54}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_ghost, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_cursor, 0, {}, {desktop_cursor, 0}},
    {desktop_calls_frame, 1, {{desktop_cursor, 0}}, {-1, 0}},
    {desktop_calls_messages, 0, {}, {-1, 0}},
    {desktop_calls_reset, 1, {{desktop_device, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_enter, 1, {{-1, 48}}, {-1, 49}},
    {desktop_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {desktop_calls_text,
     6,
     {{-1, 49}, {-1, 433}, {-1, 10}, {-2, 0}, {-1, 4294967295}, {-1, 512}},
     {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 48}},
    {desktop_calls_leave, 1, {{-1, 48}}, {-1, 0}},
    {desktop_calls_path, 0, {}, {-1, 0}},
    {desktop_calls_holder, 0, {}, {-1, 42}},
    {desktop_calls_release, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases smtmnmzyhj.

// Contents of the stack arguments passed to the drawing services.
struct Drawing {
    std::vector<TerrainVertex> vertices{};
    std::vector<std::string_view> labels{};
    std::vector<std::string_view> measurements{};
    sim::orders::CommandRect clip{};
};

constexpr std::string_view plate_names[] = {"holder", "acquire", "release", "state", "quad"};
const Drawing plate_drawings[] = {
    {{}, {}, {}, {}},
    {{}, {}, {}, {}},
    {{{-14.0f, -5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {18.0f, -5.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {18.0f, 0.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.10000000149011612f},
      {-14.0f, 0.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.10000000149011612f}},
     {},
     {},
     {}},
    {{{114.0f, 86.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.4375f},
      {146.0f, 86.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.4375f},
      {146.0f, 91.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.46875f},
      {114.0f, 91.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.46875f}},
     {},
     {},
     {}},
    {{{2147483648.0f, 2147483648.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.5999999642372131f},
      {-2147483648.0f, 2147483648.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.5999999642372131f},
      {-2147483648.0f, -2147483648.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.6200000047683716f},
      {2147483648.0f, -2147483648.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.6200000047683716f}},
     {},
     {},
     {}},
    {{{-16.0f, -2.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {16.0f, -2.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {16.0f, 3.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.25f},
      {-16.0f, 3.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.25f}},
     {},
     {},
     {}},
};
constexpr std::string_view ring_names[] = {
    "holder", "acquire", "release", "state", "bind", "lines", "bounds", "cache", "load", "extent"
};
const Drawing ring_drawings[] = {
    {{}, {}, {}, {}},
    {{{-32753.0f, 8.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 3.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32765.0f, 20.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32760.0f, 18.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32749.0f, 19.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32755.0f, 21.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32740.0f, 5.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 10.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32753.0f, -7.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32747.0f, -5.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32761.0f, -6.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32768.0f, -8.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 8.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 3.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32754.0f, 20.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32748.0f, 18.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32760.0f, 19.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32766.0f, 21.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 5.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 10.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32764.0f, -7.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {-32759.0f, -5.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32750.0f, -6.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f},
      {32756.0f, -8.0f, 0.0f, 1.0f, 0xffff7a00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{32745.0f, -3.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 1.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, -8.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32758.0f, -8.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 1.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, -3.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, 16.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 12.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32758.0f, 21.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, 21.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 12.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, 16.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, -3.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 1.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, -8.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32766.0f, -8.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 1.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, -3.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, 16.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 12.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32766.0f, 21.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, 21.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 12.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, 16.0f, 0.0f, 1.0f, 0xff04ff00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{32749.0f, -11.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, -5.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32763.0f, -15.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, -16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32762.0f, 1.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32764.0f, -6.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32767.0f, 21.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32764.0f, 16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32754.0f, 26.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, 27.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32744.0f, 10.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, 16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32750.0f, 22.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32747.0f, 16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, 26.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32760.0f, 27.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32761.0f, 10.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32763.0f, 16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32766.0f, -11.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {-32763.0f, -6.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32755.0f, -15.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32760.0f, -16.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, 1.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f},
      {32747.0f, -5.0f, 0.0f, 1.0f, 0xff2dff00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{32740.0f, 5.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 10.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32753.0f, -7.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32747.0f, -5.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32761.0f, -6.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32768.0f, -8.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 8.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 3.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32765.0f, 20.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32760.0f, 18.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32749.0f, 19.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32755.0f, 21.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 5.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 10.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32764.0f, -7.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32759.0f, -5.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32750.0f, -6.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32756.0f, -8.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 8.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 3.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32754.0f, 20.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {32748.0f, 18.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32760.0f, 19.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f},
      {-32766.0f, 21.0f, 0.0f, 1.0f, 0xff00ff00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{-32758.0f, 17.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 13.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32757.0f, 21.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32764.0f, 22.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 11.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32744.0f, 15.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, -3.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 0.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32766.0f, -8.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, -8.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 2.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, -2.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32747.0f, 17.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32743.0f, 13.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32767.0f, 21.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32761.0f, 22.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 11.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, 15.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, -4.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 0.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32758.0f, -8.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, -8.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 2.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, -2.0f, 0.0f, 1.0f, 0xff10ff00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{32764.0f, 22.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32765.0f, 20.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32744.0f, 15.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32749.0f, 19.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 0.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32740.0f, 5.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, -8.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32753.0f, -7.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, -2.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32761.0f, -6.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 13.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 8.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32761.0f, 22.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32754.0f, 20.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, 15.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32760.0f, 19.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 0.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 5.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, -8.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {-32764.0f, -7.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, -2.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32750.0f, -6.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32743.0f, 13.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 8.0f, 0.0f, 1.0f, 0xffffbc00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{-32764.0f, 20.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32759.0f, 17.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32750.0f, 19.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32756.0f, 21.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32740.0f, 6.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 11.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32752.0f, -7.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32746.0f, -4.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32762.0f, -6.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32767.0f, -8.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 7.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 3.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32753.0f, 20.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32747.0f, 17.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32761.0f, 19.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32767.0f, 21.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 6.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32752.0f, 10.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32763.0f, -7.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {-32758.0f, -4.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32751.0f, -6.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32757.0f, -8.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 7.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 3.0f, 0.0f, 1.0f, 0xffff0500u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{-30893.0f, -249.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31066.0f, -613.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31507.0f, 876.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31152.0f, 601.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {32301.0f, 1069.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-32695.0f, 1149.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31210.0f, 134.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31383.0f, 499.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31824.0f, -991.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31469.0f, -716.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31984.0f, -1184.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-32524.0f, -1263.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31211.0f, -249.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31375.0f, -600.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31841.0f, 886.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {31470.0f, 601.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31983.0f, 1069.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-32502.0f, 1148.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-30892.0f, 134.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31056.0f, 486.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31522.0f, -1000.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-31151.0f, -716.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {32302.0f, -1184.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f},
      {-32694.0f, -1263.0f, 0.0f, 1.0f, 0xfffff700u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
    {{{32765.0f, -8.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32758.0f, -8.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 1.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, -3.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32757.0f, 16.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32754.0f, 12.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32758.0f, 21.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32765.0f, 21.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 12.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, 16.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32745.0f, -3.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32741.0f, 1.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, -8.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32766.0f, -8.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 1.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, -3.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32746.0f, 16.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32742.0f, 12.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32766.0f, 21.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {32759.0f, 21.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 12.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, 16.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32756.0f, -3.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f},
      {-32753.0f, 1.0f, 0.0f, 1.0f, 0xffffdb00u, 0x0u, 0.0f, 0.0f}},
     {},
     {},
     {}},
};
constexpr std::string_view scene_names[] = {"holder",  "acquire", "release", "state",   "node",
                                            "pass",    "bind",    "quad",    "lines",   "feature",
                                            "visible", "model",   "effects", "markers", "key",
                                            "battle",  "hover",   "input",   "bounds",  "lock",
                                            "enter",   "leave",   "text",    "phase"};
const Drawing scene_drawings[] = {
    {{}, {}, {}, {}},
    {{{-317.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-324.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-303.0f, -527.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-296.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-317.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-311.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-332.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-339.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-303.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-303.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-335.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f},
      {-334.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-302.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-334.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f}},
     {"9F", "10F"},
     {},
     {}},
    {{{-316.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -528.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -528.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -521.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -506.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -510.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -498.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -506.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -502.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -521.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -516.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-314.0f, -528.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-308.0f, -528.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-333.0f, -521.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-329.0f, -524.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-333.0f, -506.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -510.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-314.0f, -498.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-321.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-296.0f, -506.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-300.0f, -502.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-296.0f, -521.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-293.0f, -516.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-302.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-334.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec30000u, 0.0f, 0.5f},
      {-331.0f, -488.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-299.0f, -488.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-299.0f, -483.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-331.0f, -483.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec30000u, 0.0f, 0.5f},
      {-333.0f, -503.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-301.0f, -498.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-333.0f, -498.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec30000u, 0.0f, 0.5f}},
     {"9F", "11", "10F"},
     {},
     {}},
    {{}, {}, {}, {}},
    {{{-317.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-324.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-303.0f, -527.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-296.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-317.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-311.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-332.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-339.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-303.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-303.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-335.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f},
      {-334.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-302.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-334.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f}},
     {"9F", "7"},
     {},
     {}},
    {{}, {}, {}, {}},
    {{{-317.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-324.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-303.0f, -527.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-299.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-296.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-317.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-311.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-332.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-336.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-339.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -530.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -512.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -501.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -508.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -523.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -518.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-323.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-302.0f, -526.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-298.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-295.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-316.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-310.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-331.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-338.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-309.0f, -529.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-330.0f, -525.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-334.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-337.0f, -511.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-315.0f, -499.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-322.0f, -500.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -507.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-301.0f, -503.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-297.0f, -522.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-294.0f, -517.0f, 0.0f, 1.0f, 0xffffff00u, 0x0u, 0.0f, 0.0f},
      {-335.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-303.0f, -505.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-303.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-335.0f, -500.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f},
      {-334.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0x3ec45u, 0.0f, 0.46875f},
      {-302.0f, -504.0f, 0.0f, 1.0f, 0xffffffffu, 0xe222d556u, 1.0f, 0.46875f},
      {-302.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0x1431c0u, 1.0f, 0.5f},
      {-334.0f, -499.0f, 0.0f, 1.0f, 0xffffffffu, 0xfec20000u, 0.0f, 0.5f}},
     {"9F", "10F"},
     {},
     {}},
};
constexpr std::string_view desktop_names[] = {
    "holder",     "acquire", "release",  "state", "clip",    "pass",  "bind",  "quad",    "terrain",
    "footprints", "motion",  "los",      "fog",   "cursor",  "frame", "reset", "ghost",   "stats",
    "builder",    "traffic", "messages", "path",  "measure", "panel", "hover", "effects", "markers",
    "key",        "input",   "lock",     "enter", "leave",   "text",  "phase"
};
const Drawing desktop_drawings[] = {
    {{}, {}, {}, {0, 0, 512, 432}},
    {{{490.0f, 429.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {641.0f, 429.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {641.0f, 480.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 1.0f},
      {490.0f, 480.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 1.0f},
      {519.0f, 128.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {641.0f, 128.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {641.0f, 480.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 1.0f},
      {519.0f, 480.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 1.0f}},
     {"Knight:  hp=499, buildtime=23, buildrate=-5",
      "MaxMana = 32.250000  ManaRecharge = 3.750000",
      "MaxVel. = 2.000000 (water:-0.500000, road:1.000000)  ManeuverLeash = 50000",
      "Range = 805, Velocity = 983040.001373, AreaOfEffect = 52",
      "Damage = 40000, Reload Time = 2.500000, ManaPerShot = 11.750000",
      "Weapon 0:  Spark",
      "Range = 805, Velocity = 983040.001373, AreaOfEffect = 52",
      "Damage = 40000, Reload Time = 2.500000, ManaPerShot = 11.750000",
      "Weapon 2:  Spark",
      "Game Time : 01:02:02",
      "SLOWING DOWN Blue"},
     {"A", "Game Time : 01:02:02", "SLOWING DOWN Blue"},
     {0, 0, 513, 432}},
    {{{490.0f, 430.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {640.0f, 430.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {640.0f, 481.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 1.0f},
      {490.0f, 481.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 1.0f},
      {518.0f, 128.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 0.0f},
      {640.0f, 128.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 0.0f},
      {640.0f, 481.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 1.0f, 1.0f},
      {518.0f, 481.0f, 0.0f, 1.0f, 0xffffffffu, 0x0u, 0.0f, 1.0f}},
     {"Knight:  hp=499, buildtime=23, buildrate=-5", "Game Time : 39768:12:56"},
     {"A", "Game Time : 39768:12:56"},
     {0, 0, 512, 433}},
    {{},
     {"Game Time : 00:00:00", "SLOWING DOWN Blue"},
     {"Game Time : 00:00:00", "SLOWING DOWN Blue"},
     {0, 0, 672, 552}},
    {{}, {"Game Time : 00:00:59"}, {"Game Time : 00:00:59"}, {0, 0, 192, 152}},
    {{},
     {"Knight:  hp=499, buildtime=23, buildrate=-5",
      "MaxMana = 32.250000  ManaRecharge = 3.750000",
      "MaxVel. = 2.000000 (water:-0.500000, road:1.000000)  ManeuverLeash = 50000",
      "Range = 805, Velocity = 983040.001373, AreaOfEffect = 52",
      "Damage = 40000, Reload Time = 2.500000, ManaPerShot = 11.750000",
      "Weapon 1:  Spark",
      "Range = 805, Velocity = 983040.001373, AreaOfEffect = 52",
      "Damage = 40000, Reload Time = 2.500000, ManaPerShot = 11.750000",
      "Weapon 2:  Spark",
      "Game Time : 01:00:00"},
     {"A", "Game Time : 01:00:00"},
     {0, 0, 512, 432}},
    {{}, {"Game Time : 00:01:00"}, {"Game Time : 00:01:00"}, {0, 0, 511, 431}},
};

struct Argument {
    int buffer{};
    int64_t value{};
    bool operator==(const Argument&) const = default;
};

constexpr Argument stack{-2, 0};
constexpr Argument literal{-3, 0};
constexpr Argument device{0, 0};

Argument word(uint32_t n) {
    return {-1, n};
}

struct Call {
    std::string_view name{};
    std::vector<Argument> args{};
    Argument result{};
};

struct Fixture {
    KingdomsGame game{};
    BattleView view{game};
    const KingdomsUnit* plate_unit{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    std::array<char, 16> custom{0, 'O', 'a', 'k'};
    KingdomsWeapon weapon{};
    KingdomsUi ui{};
    KingdomsWindow bar{}, menu{};
    sim::orders::CursorObject cursor{};
    KingdomsModelObject object{};
    sim::ai::squads::SquadTable squads{};
    sim::combat::ShotPool pool{};
    std::array<sim::map::TerrainTexel, 32> texels{};
    KingdomsTextHandler handler{};
    KingdomsFontHandler fonts{};
    ui::text::fonts::FontHostStore font_store{};
    bool reading_messages{};
    std::vector<std::string> messages{};
    KingdomsMatchSettings rules{};
    vis::EffectOwner owner{};
    vis::EffectNode node{};
    vis::ShroudPicture picture{};
    std::array<uint16_t, 32> words{};
    std::array<uint8_t, 88> coverage{};
    int screens{}, frames{}, strokes{}, locks{}, queries{}, textures{}, quads{};
    sim::map::TerrainTile tile{};
    std::array<KingdomsUnit, 6> units{};
    std::array<sim::map::MapPlot, 12> plots{};
    std::array<KingdomsFeature, 3> features{};
    std::array<oa_ref32, 6> rows{};
    std::array<oa_ref32, 2> heads{};
    std::array<uint16_t, 2> counts{};
    std::vector<Call> calls{};
    std::vector<sim::map::CellPoint> placed{}; ///< the next lines' places
    size_t next{};
    const Drawing& drawing;
    size_t vertex{};
    std::vector<std::string> labels{}, measurements{};
    size_t panels{};
    std::array<uint32_t, OA_KINGDOMS_PHASE_SLOT_COUNT> phases{};
    uint32_t sample{};
    uint64_t cycles{};

    static Fixture& self(void* p) { return *static_cast<Fixture*>(p); }

    template <class Case, class Recorded>
    Fixture(
        const Case& row, const Recorded* log, const std::string_view* names, const Drawing& expected
    )
        : drawing(expected) {
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& entry = log[row.first_call + i];
            Call call{names[entry.called], {}, {entry.result.buffer, entry.result.offset}};
            for (size_t a = 0; a < entry.argument_count; ++a) {
                const auto& arg = entry.arguments[a];
                call.args.push_back({arg.buffer, arg.offset});
            }
            calls.push_back(call);
        }
        view.tables.units = units.data();
        view.tables.unit_count = 6;
        view.shots.pool = &pool;
        view.phases.context = this;
        view.phases.read_cycles = [](void* p) { return self(p).mark(); };
        view.orders.context = this;
        view.orders.battle_slot = [](void* p) { return uint32_t(self(p).take("battle").value); };
        view.orders.hover_unit = [](void* p, KingdomsGame&) -> KingdomsUnit* {
            self(p).take("hover");
            return nullptr;
        };
        draw_hooks();
        frame_hooks();
    }

    Argument take(std::string_view name, std::vector<Argument> args = {}) {
        OA_CHECK(next < calls.size());
        if (next >= calls.size())
            return {};
        const auto& c = calls[next++];
        if (c.name != name || c.args != args)
            std::fprintf(
                stderr,
                "call %zu: expected %.*s, got %.*s\n",
                next,
                int(c.name.size()),
                c.name.data(),
                int(name.size()),
                name.data()
            );
        OA_CHECK(c.name == name);
        OA_CHECK(c.args == args);
        return c.result;
    }

    // A different interval at each stage exposes misplaced samples.
    uint64_t mark() {
        OA_CHECK(next < calls.size());
        if (next >= calls.size() || calls[next].args.size() != 2) {
            OA_CHECK(false);
            return cycles;
        }
        const auto slot = calls[next].args[1];
        take("phase", {{1, 97824}, slot});
        const uint32_t delta = 1u << sample++;
        if (size_t(slot.value) < phases.size())
            phases[slot.value] += delta;
        cycles += delta;
        return cycles;
    }

    void check_vertices(std::span<const TerrainVertex> vertices) {
        for (const auto& a : vertices) {
            OA_CHECK(vertex < drawing.vertices.size());
            if (vertex >= drawing.vertices.size())
                return;
            const auto& b = drawing.vertices[vertex++];
            OA_CHECK(a.x == b.x && a.y == b.y);
            OA_CHECK(a.z == b.z && a.rhw == b.rhw && a.colour == b.colour);
            OA_CHECK(a.u == b.u && a.v == b.v);
        }
    }

    // Each vertex is drawn where its place shows, the inner half a pixel aside.
    void check_places(std::span<const TerrainVertex> vertices) {
        OA_CHECK(placed.size() == vertices.size());
        for (size_t i = 0; i < std::min(placed.size(), vertices.size()); ++i) {
            const auto& at = placed[i];
            const auto x = int16_t((at.x >> 16) - game.view_x + (i * 2 >= vertices.size()));
            const auto y = oa::base::geometry::whole_view_row(at.y, at.z - (game.view_y << 16));
            OA_CHECK(vertices[i].x == float(x) && vertices[i].y == float(y));
        }
        placed.clear();
    }

    void finish() {
        OA_CHECK(next == calls.size());
        OA_CHECK(vertex == drawing.vertices.size());
        OA_CHECK(std::ranges::equal(labels, drawing.labels));
        OA_CHECK(std::ranges::equal(measurements, drawing.measurements));
        for (size_t i = 0; i < phases.size(); ++i)
            OA_CHECK(game.phase_timer.accum[i].low == phases[i]);
    }

    void draw_hooks() {
        auto& h = view.hooks;
        h.context = this;
        h.holder = [](void* p) { return oa_ref32(self(p).take("holder").value); };
        h.acquire = [](void* p, oa_ref32 holder) {
            OA_CHECK(self(p).take("acquire", {word(holder)}) == device);
            return oa_ref32(33);
        };
        h.release = [](void* p, oa_ref32 holder) { self(p).take("release", {word(holder)}); };
        h.state = [](void* p, oa_ref32 d, int32_t state) {
            OA_CHECK(d == 33);
            self(p).take("state", {device, word(state)});
        };
        h.pass = [](void* p, oa_ref32 d, int32_t pass) {
            OA_CHECK(d == 33);
            self(p).take("pass", {device, word(pass)});
        };
        h.bind = [](void* p, oa_ref32 d, int32_t stage, oa_ref32 texture) {
            OA_CHECK(d == 33);
            self(p).take("bind", {device, word(stage), word(texture)});
        };
        h.quad = [](void* p,
                    oa_ref32 d,
                    oa_ref32 texture,
                    std::span<const TerrainVertex, 4> vertices,
                    const KingdomsUnit* anchor) {
            OA_CHECK(d == 33);
            self(p).take("quad", {device, word(texture), stack});
            self(p).check_vertices(vertices);
            self(p).plate_unit = anchor;
        };
        h.lines = [](void* p, oa_ref32 d, int32_t kind, std::span<const TerrainVertex> vertices) {
            OA_CHECK(d == 33);
            self(p).take("lines", {device, word(kind), stack, word(uint32_t(vertices.size()))});
            for (const auto& vertex : vertices)
                OA_CHECK(vertex.specular == 0);
            self(p).check_places(vertices);
            self(p).check_vertices(vertices);
        };
        h.places = [](void* p, std::span<const sim::map::CellPoint> points) {
            self(p).placed.assign(points.begin(), points.end());
        };
        h.definition = [](void* p, oa_ref32 id) -> KingdomsUnitDef& {
            OA_CHECK(id == 8);
            return self(p).def;
        };
        h.open_models = [](void* p) { self(p).take("cache"); };
        h.object_name = [](void* p, KingdomsUnitDef& def) -> const char* {
            auto& f = self(p);
            OA_CHECK(&def == &f.def && def.object_name == 9);
            f.custom[0] = '\xff';
            return f.custom.data() + 1;
        };
        h.load_model = [](void* p, std::string_view name) {
            auto& f = self(p);
            if (f.def.object_name) {
                OA_CHECK(name == "Oak" && name.data() == f.custom.data() + 1);
                return oa_ref32(f.take("load", {{ring_custom, 1}}).value);
            }
            OA_CHECK(name.data() == f.def.unitname);
            return oa_ref32(f.take("load", {{ring_def, 32}}).value);
        };
        h.extent = [](void* p, oa_ref32 model) {
            return int32_t(self(p).take("extent", {word(model)}).value);
        };
        h.bounds = [](void* p, oa_ref32 model, AxisVector& low, AxisVector& high, int32_t root) {
            self(p).take("bounds", {word(model), stack, stack, word(root)});
            low = {-1050101, -66001, -772211};
            high = {1323456, 321000, 876543};
            if (model == 42) {
                low.x *= 80;
                low.z *= 80;
                high.x *= 80;
                high.z *= 80;
            }
        };
        h.model_object = [](void* p, oa_ref32 id) -> const KingdomsModelObject& {
            OA_CHECK(id == 27);
            return self(p).object;
        };
        h.node = [](void* p, oa_ref32 id) {
            OA_CHECK(id == 33);
            self(p).take("node", {device});
        };
        h.visible = [](void* p,
                       const KingdomsPlayer& player,
                       int16_t x,
                       int16_t z,
                       int16_t w,
                       int16_t depth,
                       int16_t y) {
            OA_CHECK(&player == &self(p).game.players[0]);
            return int32_t(
                self(p)
                    .take(
                        "visible",
                        {{scene_game, 9220}, word(x), word(z), word(w), word(depth), word(y)}
                    )
                    .value
            );
        };
        h.feature = [](void* p, sim::map::MapPlot& plot, int32_t x, int32_t z) {
            auto& f = self(p);
            f.take("feature", {{scene_plots, (&plot - f.plots.data()) * 14}, word(x), word(z)});
        };
        h.model = [](void* p, KingdomsUnit& u) {
            auto& f = self(p);
            f.take("model", {{scene_units, (&u - f.units.data()) * 312}});
        };
        h.effects = [](void* p) { self(p).take("effects"); };
        auto& sight = view.sight;
        sight.settings = &rules;
        sight.words = words;
        sight.bytes = coverage;
        sight.effects = &owner;
        auto& effects = sight.effect_hooks;
        effects.context = this;
        effects.prepare = [](void* p, vis::EffectOwner& list) {
            auto& f = self(p);
            OA_CHECK(&list == &f.owner);
            f.take("markers");
        };
        effects.resolve = [](void* p, oa_ref32 id) -> const vis::EffectNode* {
            OA_CHECK(id == 1);
            return &self(p).node;
        };
        effects.on_screen = [](void* p, const vis::MapPoint& point) {
            auto& f = self(p);
            OA_CHECK(point.x == 2621440 && point.y == 524288 && point.z == 3276800);
            OA_CHECK(f.screens == f.frames);
            ++f.screens;
            return 2;
        };
        effects.draw_frame = [](void* p,
                                int32_t x,
                                int32_t y,
                                int32_t value,
                                int32_t scaled,
                                int32_t kind,
                                int32_t elevation) {
            auto& f = self(p);
            OA_CHECK(f.screens == 1 && f.frames == 0 && elevation == 8);
            OA_CHECK(x == 37 && y == 40 && value == -190 && scaled == -142 && kind == 196);
            ++f.frames;
        };
        h.key = [](void* p, int32_t key) {
            return int32_t(self(p).take("key", {word(key)}).value);
        };
        h.input = [](void* p, oa_ref32 id) { self(p).take("input", {word(id)}); };
        h.player = [](void* p, oa_ref32 seat) -> const KingdomsPlayer& {
            OA_CHECK(seat == 1 || seat == 2);
            return self(p).game.players[seat == 2];
        };
        h.squads = [](void* p, const KingdomsPlayer&) -> const sim::ai::squads::SquadTable& {
            return self(p).squads;
        };
        h.text_lock = [](void* p) { return oa_ref32(self(p).take("lock").value); };
        h.enter = [](void* p, oa_ref32 lock) -> const KingdomsUi& {
            auto& f = self(p);
            f.ui.font_handler = oa_ref32(f.take("enter", {word(lock)}).value);
            return f.ui;
        };
        h.leave = [](void* p, oa_ref32 lock) { self(p).take("leave", {word(lock)}); };
        view.text.context = this;
        view.text.draw_glyphs = [](void* p,
                                   uint32_t font,
                                   int32_t x,
                                   int32_t y,
                                   int32_t slot,
                                   const char* label,
                                   int32_t limit) {
            auto& f = self(p);
            if (f.reading_messages) {
                OA_CHECK(font == 49 && slot == 2 && x == 10 && y == 23 && limit == 512);
                f.messages.emplace_back(label);
                return;
            }
            f.take("text", {word(font), word(x), word(y), stack, word(slot), word(limit)});
            f.labels.emplace_back(label);
        };
    }

    void frame_hooks() {
        auto& h = view.hooks;
        h.clip = [](void* p, oa_ref32 d, const sim::orders::CommandRect& rect) {
            auto& f = self(p);
            OA_CHECK(d == 33);
            f.take("clip", {device, stack});
            OA_CHECK(std::memcmp(&rect, &f.drawing.clip, sizeof rect) == 0);
        };
        h.reset = [](void* p, oa_ref32 d) {
            OA_CHECK(d == 33);
            self(p).take("reset", {device});
        };
        view.texels = texels;
        tile.u_period = tile.v_period = 32;
        view.tiles = {&tile, 1};
        auto& t = view.terrain;
        t.context = this;
        t.begin_scene = [](void*) {};
        t.device = [](void* p) { return p; };
        t.begin_pass = [](void* p, int32_t) { self(p).take("terrain"); };
        t.draw_textured = [](void*, int32_t, const TerrainVertex*) {};
        t.end_scene = [](void*) {};
        view.cells.draw.context = this;
        view.cells.draw.line = [](void* p, ScreenPoint a, ScreenPoint b, uint32_t ink) {
            auto& f = self(p);
            OA_CHECK(a.x == -3 && a.y == -38 && ink == 0xffffffffu);
            if (f.strokes++ == 0) {
                f.take("footprints");
                OA_CHECK(b.x == 13 && b.y == -41);
            } else {
                OA_CHECK(b.x == -3 && b.y == -29);
            }
        };
        h.motion = [](void* p, KingdomsUnit* u) {
            OA_CHECK(u == &self(p).units[1]);
            self(p).take("motion", {{desktop_pool, 312}});
        };
        h.shroud_picture = [](void* p) -> vis::ShroudPicture& {
            auto& f = self(p);
            OA_CHECK(f.take("los") == word(54));
            return f.picture;
        };
        auto& d = view.sight.device;
        d.context = this;
        d.manager = [](void* p) -> void* { return &self(p).locks; };
        d.lock = [](void* p, void* token) -> void* {
            auto& f = self(p);
            OA_CHECK(token == &f.locks);
            ++f.locks;
            return &f.queries;
        };
        d.query = [](void* p, void* dev, int32_t arg) {
            auto& f = self(p);
            OA_CHECK(dev == &f.queries && f.locks == 1 && arg == 4);
            f.take("fog", {word(54)});
            ++f.queries;
            return 1;
        };
        d.unlock = [](void* p, void* token) {
            auto& f = self(p);
            OA_CHECK(token == &f.locks && f.locks > 0 && f.quads == 36);
            --f.locks;
        };
        auto& m = view.sight.minimap;
        m.context = this;
        m.enter = d.manager;
        m.open = d.lock;
        m.leave = d.unlock;
        m.set_pass = [](void* p, void* dev, int32_t pass) {
            auto& f = self(p);
            OA_CHECK(dev == &f.queries && f.locks == 2 && pass == (f.quads ? 4 : 7));
        };
        m.set_state = [](void* p, void* dev, int32_t state, int32_t value) {
            OA_CHECK(dev == &self(p).queries);
            if (state == 1)
                OA_CHECK(value == 99);
        };
        m.bind_texture = [](void* p, void* dev, uint32_t texture) {
            auto& f = self(p);
            OA_CHECK(dev == &f.queries && f.locks == 2 && f.queries == 1);
            OA_CHECK(texture == 99 && f.picture.pixels[257] == 0x6f);
            ++f.textures;
        };
        m.time = [](void*) { return 1.0; };
        m.draw = [](void* p, void* dev, int32_t kind, const vis::ShroudCorner*, int32_t count) {
            auto& f = self(p);
            OA_CHECK(dev == &f.queries && f.textures == 1 && f.locks == 2);
            OA_CHECK(kind == 6 && count == 4);
            ++f.quads;
        };
        h.cursor = [](void* p) -> const sim::orders::CursorObject& {
            self(p).take("cursor");
            return self(p).cursor;
        };
        h.frame = [](void* p, const sim::orders::CursorObject& c) {
            OA_CHECK(&c == &self(p).cursor);
            self(p).take("frame", {{desktop_cursor, 0}});
        };
        h.ghost = [](void* p) { self(p).take("ghost"); };
        h.stats = [](void* p) { self(p).take("stats"); };
        h.builder = [](void* p) { self(p).take("builder"); };
        h.traffic = [](void* p) { self(p).take("traffic"); };
        h.weapon = [](void* p, oa_ref32 id) -> const KingdomsWeapon& {
            OA_CHECK(id == 31);
            return self(p).weapon;
        };
        h.mana_per_shot = [](void* p, const KingdomsWeapon& w, const KingdomsUnit& u) {
            OA_CHECK(&u == &self(p).units[2] && &w == &self(p).weapon);
            return double(w.mana_per_shot) / u.level_override;
        };
        view.text_handler = &handler;
        view.text_hooks.context = this;
        view.text_hooks.font_handler =
            [](void* p, const KingdomsTextHandler& text) -> const KingdomsFontHandler* {
            OA_CHECK(&text == &self(p).handler);
            return &self(p).fonts;
        };
        view.text_hooks.measure_text = [](void* p,
                                          const KingdomsFontHandler* font,
                                          int32_t* width,
                                          int32_t* height,
                                          int32_t slot,
                                          const char* s) {
            auto& f = self(p);
            OA_CHECK(font == &f.fonts && width && height && width != height);
            if (f.reading_messages) {
                OA_CHECK(slot == -1 && std::string_view(s) == "Ig");
                *width = 11;
                *height = 15;
                return;
            }
            f.measurements.emplace_back(s);
            f.take(
                "measure", {word(slot), stack, stack, std::string_view(s) == "A" ? literal : stack}
            );
            *width = 68;
            *height = 9;
        };
        h.label = [](void*, const char* key) { return key; };
        h.panel = [](void* p, const char* name, const char* type) -> const KingdomsWindow* {
            auto& f = self(p);
            constexpr std::string_view names[] = {"InGameDesktop", "BottomBar", "UnitMenu"};
            OA_CHECK(f.panels < 3 && name == names[f.panels]);
            ++f.panels;
            OA_CHECK(std::string_view(type) == "Panel");
            auto result = f.take("panel", {literal, literal});
            if (result.buffer < 0)
                return nullptr;
            return result.value ? &f.menu : &f.bar;
        };
        view.messages.context = this;
        view.messages.text_lock = [](void*) { return oa_ref32(48); };
        view.messages.acquire = [](void* p, oa_ref32 lock) -> MessageDisplay {
            auto& f = self(p);
            OA_CHECK(lock == 48 && !f.reading_messages);
            f.take("messages");
            f.reading_messages = true;
            f.ui.font_handler = 49;
            return {
                f.ui, f.fonts, f.font_store, f.view.text, f.view.text_hooks, f.view.text_handler
            };
        };
        view.messages.release = [](void* p, oa_ref32 lock) {
            auto& f = self(p);
            OA_CHECK(lock == 48 && f.reading_messages && f.messages.size() == 1);
            f.reading_messages = false;
        };
        view.messages.font_slot = [](void*) { return 2; };
        h.path = [](void* p) { self(p).take("path"); };
    }
};

void test_bars() {
    size_t index = 0;
    for (const auto& c : plate_cases) {
        auto data = std::make_unique<Fixture>(c, plate_calls, plate_names, plate_drawings[index++]);
        auto& f = *data;
        f.view.display.bar_scale = std::bit_cast<float>(c.game_scale);
        f.view.display.bar_texture = c.game_texture;
        f.unit.health = c.unit_health;
        f.unit.def = 8;
        f.def.max_damage = c.def_maximum;
        ui_hud_draw_selection_plate(f.view, f.unit, c.x, c.y);
        OA_CHECK(f.plate_unit == (c.unit_health > 0 ? &f.unit : nullptr));
        f.finish();
    }
}

template <class T, class Changes, class Case>
void check_changes(
    const T& before, const T& after, const Changes& changes, const Case& c, int buffer
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, sizeof(T)) == 0);
}

void test_rings() {
    size_t index = 0;
    for (const auto& c : ring_cases) {
        auto data = std::make_unique<Fixture>(c, ring_calls, ring_names, ring_drawings[index++]);
        auto& f = *data;
        f.view.display.hide_ring = c.game_hide;
        f.game.last_clock = c.game_clock;
        f.game.view_x = c.game_vx;
        f.game.view_y = c.game_vy;
        f.unit.health = c.unit_health;
        f.unit.slot_index = c.unit_slot;
        f.unit.pos_x = c.unit_x;
        f.unit.pos_y = c.unit_y;
        f.unit.pos_z = c.unit_z;
        f.unit.heading = uint16_t(c.unit_heading);
        f.unit.def = 8;
        f.def.model = c.def_model;
        f.def.max_damage = c.def_maximum;
        f.def.object_name = c.def_object.buffer == ring_custom ? 9 : 0;
        const auto name_before = f.custom;
        const auto before = f.def;
        ui_hud_pose_unit_model(f.view, f.unit);
        check_changes(before, f.def, ring_changes, c, ring_def);
        check_changes(name_before, f.custom, ring_changes, c, ring_custom);
        f.finish();
    }
}

template <class Case>
void settings(Fixture& f, const Case& c) {
    auto& d = f.view.display;
    d.width = c.settings_width;
    d.height = c.settings_height;
    d.motion = c.settings_motion;
    d.cheats = c.settings_cheat;
    d.debug = c.settings_show;
    d.details = c.settings_details;
    d.hide_sight = c.settings_fog;
    d.bars = c.settings_bars;
    d.blood = c.settings_sky;
    d.time = c.settings_time;
    f.game.phase_timer.phase_marks = c.game_marks;
    f.game.phase_timer.sampling = 1;
    f.game.players[0].units_begin = 1;
    f.game.players[1].index = 1;
    f.pool.count = c.shot_count;
    f.def.max_damage = c.def_maximum;
    f.game.unit_array_begin = 0x3801b400;
    f.game.unit_array_end = f.game.unit_array_begin + 1560;
}

#ifndef _WIN32
// Capture the missing resource's name without leaving a core file on the test host.
template <class Run>
void expect_abort(const char* expected, Run run) {
    int ends[2]{};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) == -1)
            _exit(1);
        close(ends[1]);
        std::signal(SIGABRT, [](int) { _exit(77); });
        run();
        _exit(1);
    }
    close(ends[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char buffer[256]{};
        const auto length = read(ends[0], buffer, sizeof buffer - 1);
        OA_CHECK(length > 0 && std::strcmp(buffer, expected) == 0);
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
    }
    close(ends[0]);
}
#endif

void test_depth_order() {
    constexpr uint16_t ids[] = {0, 1, 7, 3, 4, 5, 6, 2};
    constexpr uint16_t types[] = {0, 1, 2, 0, 0xfffa, 1, 0, 0, 0, 0, 0, 0};
    constexpr uint32_t flags[] = {0, 0x1000011, 0x1000012, 0x1008001, 0x1000000, 0};
    constexpr int32_t depths[] = {0, 0, 1, 0, 16, 0};
    for (size_t i = 0; i < std::size(scene_cases); ++i) {
        const auto& c = scene_cases[i];
        auto data = std::make_unique<Fixture>(c, scene_calls, scene_names, scene_drawings[i]);
        auto& f = *data;
        settings(f, c);
        auto& g = f.game;
        auto& v = f.view;
        g.view_x = c.game_vx;
        g.view_y = c.game_vy;
        g.map_tiles_x = int32_t(c.game_mapx);
        g.map_tiles_y = int32_t(c.game_mapy);
        g.hot_index = int32_t(c.game_count);
        g.input_block = c.game_input;
        g.players[0].squads = 7;
        f.squads[9].formation = 5;
        f.squads[10].formation = 5;
        v.display.bar_scale = std::bit_cast<float>(c.game_scale);
        v.display.bar_texture = c.game_texture;
        v.display.blood_spots = c.sky_enabled;
        v.display.spots_node = 33;
        v.display.overlay = 33;
        v.hot_ids = ids;
        v.plots = f.plots;
        v.features = f.features;
        v.rows = {
            int32_t(c.game_cols), int32_t(c.game_rows), 0x38021400, f.rows, f.heads, f.counts
        };
        f.def.model = c.def_model;
        f.object.wake_emitter = 33;
        const uint32_t squads[] = {0, 9, c.units_group, 4, 11, 5};
        for (uint32_t j = 1; j <= 5; ++j) {
            auto& u = f.units[j];
            u.script_machine = 27;
            u.flags = flags[j];
            u.def = 8;
            u.seat = j == 4 ? 2 : 1;
            u.health = 50;
            u.squad_index = squads[j];
            u.script = j != 3;
            u.pos_x = int32_t(j << 16);
            u.pos_y = 3 << 16;
            u.pos_z = depths[j] << 16;
        }
        for (size_t j = 0; j < f.plots.size(); ++j) {
            f.plots[j].feature = types[j];
            f.plots[j].marks = 0x4002;
            f.plots[j].metal = j != 5;
            f.plots[j].height = uint8_t(j + 2);
        }
        for (auto& type : f.features) {
            type.footprint_x = 2;
            type.footprint_z = 3;
            type.flags = 0x400;
        }
        f.features[0].flags = 1;
        f.features[0].height = 9;
        f.features[1].height = 10;
        f.features[2].height = 2;
        const auto plots = f.plots;
        const auto rows = f.rows;
        const auto heads = f.heads;
        const auto counts = f.counts;
#ifndef _WIN32
        if (i == 0) {
            expect_abort("not implemented: row heads\n", [&] {
                v.rows.heads = v.rows.heads.first(1);
                ui_hud_refresh_selection(v, c.draw);
            });
            expect_abort("not implemented: selection pass\n", [&] {
                v.hooks.pass = nullptr;
                ui_hud_refresh_selection(v, c.draw);
            });
        }
#endif
        ui_hud_refresh_selection(v, c.draw);
        check_changes(plots, f.plots, scene_changes, c, scene_plots);
        check_changes(rows, f.rows, scene_changes, c, scene_rows);
        check_changes(heads, f.heads, scene_changes, c, scene_heads);
        check_changes(counts, f.counts, scene_changes, c, scene_counts);
        f.finish();
    }
}

/// A turned view draws the features of every cell it shows, once each and the
/// tall ones after, and leaves no mark of its walk outside the window.
void test_reached_features() {
    constexpr int32_t tiles = 40, cell = 16;
    constexpr uint16_t walked = 0x4000, own = 0x3;

    struct Walk {
        std::vector<std::pair<int32_t, int32_t>> drawn{};
        sim::orders::CursorObject cursor{};
    };

    const auto walk = [&](std::optional<present::core::PictureRect> reach,
                          std::vector<sim::map::MapPlot>& plots) {
        KingdomsGame game{};
        BattleView v{game};
        Walk log;
        game.map_tiles_x = game.map_tiles_y = tiles;
        game.view_x = 26 * cell;
        game.view_y = 40 * cell;
        std::array<KingdomsFeature, 2> types{};
        types[1].height = 10;
        constexpr int32_t columns = 4, rows = 5, extended = 17;
        game.sort_columns = columns;
        game.sort_rows = rows;
        std::array<oa_ref32, columns * extended> units{};
        std::array<oa_ref32, extended> heads{};
        std::array<uint16_t, extended> counts{};
        v.plots = plots;
        v.features = types;
        v.rows = {columns, reach ? extended : rows, 0x1000, units, heads, counts};
        v.feature_reach = reach;
        // The classic rows start at 8. The wider picture starts at 4:
        // units in rows 5 and 6 must keep separate rows, and 16 must fit.
        std::array<KingdomsUnit, 4> army{};
        constexpr std::array<uint16_t, 3> ids{1, 2, 3};
        if (reach) {
            v.turned_rows = 4;
            v.tables.units = army.data();
            v.tables.unit_count = army.size();
            game.unit_array_begin = 1;
            game.unit_array_end = 1 + 3 * sizeof(KingdomsUnit);
            v.hot_ids = ids;
            game.hot_index = ids.size();
            for (const auto id : ids)
                army[id].flags = OA_KINGDOMS_UNIT_ALIVE;
            army[1].pos_z = 5 * cell << 16;
            army[2].pos_z = 6 * cell << 16;
            army[3].pos_z = 16 * cell << 16;
        }
        auto& h = v.hooks;
        h.context = &log;
        h.holder = [](void*) { return oa_ref32{1}; };
        h.acquire = [](void*, oa_ref32) { return oa_ref32{1}; };
        h.release = [](void*, oa_ref32) {};
        h.state = [](void*, oa_ref32, int32_t) {};
        h.pass = [](void*, oa_ref32, int32_t) {};
        h.feature = [](void* p, sim::map::MapPlot&, int32_t x, int32_t z) {
            static_cast<Walk*>(p)->drawn.emplace_back(x, z);
        };
        h.key = [](void*, int32_t) { return int32_t{0}; };
        h.input = [](void*, oa_ref32) {};
        v.phases.read_cycles = [](void*) { return uint64_t{0}; };
        ui_hud_refresh_selection(v, 0);
        if (reach)
            OA_CHECK(counts[1] == 1 && counts[2] == 1 && counts[12] == 1);
        return log.drawn;
    };
    const auto plots_of = [&] {
        std::vector<sim::map::MapPlot> plots(tiles * tiles);
        for (size_t i = 0; i < plots.size(); ++i) {
            plots[i].feature = i % 3 == 0 ? 1 : 0;
            plots[i].marks = own;
        }
        return plots;
    };
    auto window = plots_of();
    // The window's own cells: columns 6 to 9 and rows 8 to 12.
    const auto classic = walk({}, window);
    OA_CHECK(classic.size() == 20);
    auto turned = plots_of();
    const auto drawn =
        walk(present::core::PictureRect{10 * cell, 12 * cell, 14 * cell, 20 * cell}, turned);
    // Two cells more on every side of what shows, and the window's with them.
    const int32_t left = 6, right = 16, top = 8, bottom = 22;
    OA_CHECK(drawn.size() == size_t((right - left + 1) * (bottom - top + 1)));
    auto each = drawn;
    std::ranges::sort(each);
    OA_CHECK(std::ranges::adjacent_find(each) == each.end());
    OA_CHECK((each.front() == std::pair{left, top} && each.back() == std::pair{right, bottom}));
    const auto tall = [&](const auto& at) { return (at.second * tiles + at.first) % 3 == 0; };
    OA_CHECK(std::ranges::is_partitioned(drawn, [&](const auto& at) { return !tall(at); }));
    for (int32_t z = 0; z < tiles; ++z)
        for (int32_t x = 0; x < tiles; ++x) {
            const auto at = size_t(z) * tiles + x;
            const bool inside = x >= 6 && x < 10 && z >= 8 && z < 13;
            OA_CHECK(turned[at].marks == (inside ? window[at].marks : own));
            OA_CHECK(inside || (window[at].marks & walked) == 0);
        }
}

void check_pixels(const vis::ShroudPicture& picture, bool shown) {
    constexpr uint8_t rows[][14] = {
        {0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x7f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x7f, 0xff, 0x7f, 0xff, 0x7f, 0xff, 0x7f},
        {0xff, 0x4f, 0xff, 0x4f, 0xff, 0x4f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f},
        {0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x3f, 0xff, 0x3f, 0xff, 0x3f, 0xff, 0x3f},
        {0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f},
        {0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f, 0xff, 0x0f},
        {0xff, 0x3f, 0xff, 0x3f, 0xff, 0x3f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f, 0xff, 0x1f},
        {0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x4f, 0xff, 0x4f, 0xff, 0x4f, 0xff, 0x4f},
        {0xff, 0x7f, 0xff, 0x7f, 0xff, 0x7f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f, 0xff, 0x6f},
    };
    std::array<uint8_t, 32768> expected{};
    if (shown) {
        size_t offset = 256;
        for (const auto& row : rows) {
            std::memcpy(expected.data() + offset, row, sizeof row);
            offset += 256;
        }
    }
    OA_CHECK(std::ranges::equal(picture.pixels, expected));
}

void test_frame() {
    for (size_t i = 0; i < std::size(desktop_cases); ++i) {
        const auto& c = desktop_cases[i];
        auto data = std::make_unique<Fixture>(c, desktop_calls, desktop_names, desktop_drawings[i]);
        auto& f = *data;
        settings(f, c);
        auto& d = f.view.display;
        d.message_limit = 1;
        f.game.ring_read = 29;
        f.game.ring_write = 1;
        f.game.messages[29].seat = 1;
        f.game.messages[29].tag = 8;
        f.game.messages[0].seat = 10;
        f.game.messages[0].tag = 8;
        std::memcpy(f.game.messages[29].text, "B", 2);
        std::memcpy(f.game.messages[0].text, "B", 2);
        auto& slot = ui::text::fonts::font_words(f.fonts).slots[2];
        slot.references = 1;
        slot.glyphs['A'].width = 10;
        d.stats = c.game_stats;
        d.builder = c.game_probe;
        d.traffic = c.game_traffic;
        d.filler_texture = c.game_texture;
        d.automatic = c.automatic;
        d.speed = c.speed;
        d.margin = c.margin;
        d.rate = c.rate;
        f.view.first_slot = c.game_first;
        f.view.last_slot = c.game_last;
        f.game.sim_tick = c.game_tick;
        f.game.pause_bit = c.game_slow;
        f.game.phase_timer.gap = c.game_path;
        f.game.behind_seat = 1;
        std::memcpy(f.game.players[0].name, "Blue", 5);
        f.cursor.expanded = c.cursor_mode;
        f.bar.width = int32_t(c.panel_bar_w);
        f.bar.height = int32_t(c.panel_bar_h);
        f.menu.width = int32_t(c.panel_menu_w);
        f.units[1].flags = 0x1000010;
        f.game.hover_unit = 2;
        auto& hovered = f.units[2];
        hovered.flags = 0x1000000;
        hovered.def = 8;
        hovered.level_override = std::bit_cast<float>(c.unit_level);
        hovered.weapons[0].weapon = c.unit_active;
        hovered.weapons[1].weapon = 1;
        hovered.weapons[2].weapon = 1;
        f.view.hooks.definition = [](void* p, oa_ref32 id) -> KingdomsUnitDef& {
            auto& fixture = Fixture::self(p);
            const Argument expected{desktop_unit, 0};
            OA_CHECK(id == 8 && fixture.take("hover") == expected);
            return fixture.def;
        };
        auto& def = f.def;
        std::memcpy(def.unitname, "Knight", 7);
        def.build_time = std::bit_cast<float>(c.def_time);
        def.worker_time = std::bit_cast<float>(c.def_worker);
        def.max_mana = std::bit_cast<float>(c.def_mana);
        def.mana_recharge = std::bit_cast<float>(c.def_recharge);
        def.max_velocity = c.def_speed;
        def.road_multiplier = c.def_road;
        def.water_multiplier = c.def_water;
        def.maneuver_leash = c.def_leash;
        def.weapon_1 = 31;
        def.weapon_2 = c.def_second.buffer == desktop_weapon ? 31 : 0;
        def.weapon_3 = 31;
        auto& w = f.weapon;
        std::memcpy(w.name, "Spark", 6);
        w.damage_default = c.weapon_damage;
        w.area_of_effect = c.weapon_area;
        w.range = c.weapon_range;
        w.reload_time = c.weapon_reload;
        w.velocity_step = c.weapon_step;
        w.velocity_divisor = c.weapon_divisor;
        w.mana_per_shot = std::bit_cast<float>(c.weapon_cost);
        f.game.view_x = 3;
        f.game.view_y = 6;
        f.game.map_tiles_x = 8;
        f.game.map_tiles_y = 16;
        f.game.map_x = std::bit_cast<float>(160u);
        f.game.map_y = std::bit_cast<float>(80u);
        f.game.sea_level = 64;
        f.plots[0].height = 65;
        f.plots[1].height = 71;
        f.plots[8].height = 78;
        f.plots[9].height = 70;
        f.plots[0].feature = 65535;
        f.view.overlay.plots = f.plots;
        f.view.overlay.mode = 2;
        f.view.overlay.screen_height = -38;
        f.picture.shroud.texture = 99;
        vis::set_shroud_tint(f.picture.shroud, 255, 128, 64);
        if (c.settings_fog) {
            f.game.players[0].los_pitch = 4;
            f.game.players[0].los_rows = 4;
            f.words.fill(0xffff);
            f.owner.active = 1;
            f.node.position = {2621440, 524288, 3276800};
            f.node.start = 4294967195u;
            f.node.light = 1;
            f.node.timed = 1;
        } else {
            f.game.periodic_seat = 3;
            f.game.players[3].los_pitch = 11;
            f.rules.los_on = 2;
            f.words.fill(8);
            for (size_t j = 0; j < f.coverage.size(); j += 4)
                f.coverage[j + 1] = f.coverage[j + 2] = 2;
        }
        ui_hud_refresh_ingame_desktop(f.view, c.draw);
        OA_CHECK(!f.reading_messages && f.game.ring_read == 29 && f.game.ring_write == 1);
        if (c.draw)
            OA_CHECK(f.messages == std::vector<std::string>{"B"});
        else
            OA_CHECK(f.messages.empty());
        OA_CHECK(f.strokes == 2);
        OA_CHECK(f.screens == (c.settings_fog ? 2 : 0));
        OA_CHECK(f.frames == (c.settings_fog ? 1 : 0));
        const bool shroud = c.draw && !c.settings_fog;
        OA_CHECK(f.queries == int(shroud) && f.locks == 0);
        OA_CHECK(f.textures == int(shroud) && f.quads == (shroud ? 36 : 0));
        check_pixels(f.picture, shroud);
        OA_CHECK(d.speed == (c.speed_written ? c.speed_after : c.speed));
        f.finish();
    }
}

// A disabled overlay emits no strokes. Without a text handler the clock still
// reaches the font, but the measurement supplies no horizontal position.
void test_without_measurement() {
    const auto& c = desktop_cases[4];
    auto drawing = desktop_drawings[4];
    drawing.measurements.clear();
    auto data = std::make_unique<Fixture>(c, desktop_calls, desktop_names, drawing);
    auto& f = *data;
    settings(f, c);
    f.game.sim_tick = c.game_tick;
    f.view.text_handler = nullptr;
    f.view.text_hooks = {};
    f.game.map_tiles_x = 2;
    f.game.map_tiles_y = 2;
    f.view.overlay.plots = f.plots;
    f.view.overlay.screen_height = 200;
    std::erase_if(f.calls, [](const Call& call) {
        return call.name == "measure" || call.name == "footprints";
    });
    f.view.text.draw_glyphs = [](void* p,
                                 uint32_t font,
                                 int32_t,
                                 int32_t y,
                                 int32_t slot,
                                 const char* label,
                                 int32_t limit) {
        auto& fixture = Fixture::self(p);
        OA_CHECK(fixture.next < fixture.calls.size());
        if (fixture.next < fixture.calls.size())
            OA_CHECK(fixture.calls[fixture.next++].name == "text");
        OA_CHECK(font == 49 && y == 10 && slot == -1 && limit == 512);
        fixture.labels.emplace_back(label);
    };
    ui_hud_refresh_ingame_desktop(f.view, c.draw);
    OA_CHECK(f.strokes == 0 && f.queries == 0);
    f.finish();
}
} // namespace

/// The units a picture draws: listed, alive, scripted and within the drawn rows.
static void test_drawn_units() {
    constexpr int32_t cell = 16;
    KingdomsGame game{};
    game.view_y = 40 * cell;
    game.sort_rows = 50;
    std::array<KingdomsUnit, 9> units{};
    const auto place = [&](size_t slot, int32_t row) {
        units[slot].slot_index = uint16_t(slot);
        units[slot].flags = OA_KINGDOMS_UNIT_ALIVE;
        units[slot].script = 1;
        units[slot].pos_z = row * cell << 16;
    };
    // The rows start 32 above the view: 8 is the first and 57 the last.
    place(1, 57);
    place(2, 58);
    place(3, 8);
    place(4, 7);
    place(5, 40);
    units[5].script = 0;
    place(6, 40);
    units[6].flags = 0;
    place(7, 40);
    place(8, 40);
    const std::array<uint16_t, 9> listed{7, 1, 2, 0, 3, 4, 5, 6, 8};
    game.hot_index = 8;
    std::vector<uint16_t> visited;
    visit_drawn_units(game, units, listed, &visited, [](void* context, const KingdomsUnit& unit) {
        static_cast<std::vector<uint16_t>*>(context)->push_back(unit.slot_index);
    });
    OA_CHECK((visited == std::vector<uint16_t>{7, 1, 3}));
}

/// The count over a self-destructing unit: none without the hook, and with it over the
/// viewer's units alone, whether the bars show or not.
static void test_countdown() {
    struct Shown {
        std::vector<std::pair<std::string, int32_t>> labels{}; ///< each count and its column
        int entered{};
        KingdomsUi ui{};
    };

    const auto draw = [](bool asked, uint8_t viewer) {
        constexpr int32_t cell = 16;
        KingdomsGame game{};
        BattleView v{game};
        Shown log;
        game.map_tiles_x = game.map_tiles_y = 40;
        game.periodic_seat = viewer;
        std::array<KingdomsUnit, 4> units{};
        constexpr std::array<uint16_t, 3> ids{1, 2, 3};
        game.unit_array_begin = 1;
        game.unit_array_end = 1 + 3 * sizeof(KingdomsUnit);
        game.hot_index = ids.size();
        for (const auto id : ids) {
            units[id].flags = OA_KINGDOMS_UNIT_ALIVE;
            units[id].slot_index = id;
            units[id].seat = 1;
            units[id].pos_x = (100 * id) << 16;
            units[id].pos_z = 5 * cell << 16;
        }
        std::array<oa_ref32, 4 * 5> rows{};
        std::array<oa_ref32, 5> heads{};
        std::array<uint16_t, 5> counts{};
        std::vector<sim::map::MapPlot> plots(40 * 40);
        vis::EffectOwner effects{};
        KingdomsMatchSettings rules{};
        sim::combat::ShotPool shots{};
        v.plots = plots;
        v.rows = {4, 5, 0x1000, rows, heads, counts};
        v.tables.units = units.data();
        v.tables.unit_count = units.size();
        v.hot_ids = ids;
        v.display.bars = false;
        v.sight.effects = &effects;
        v.sight.settings = &rules;
        v.sight.effect_hooks.prepare = [](void*, vis::EffectOwner&) {};
        v.shots.pool = &shots;
        auto& h = v.hooks;
        h.bind = [](void*, oa_ref32, int32_t, oa_ref32) {};
        h.effects = [](void*) {};
        h.context = &log;
        h.holder = [](void*) { return oa_ref32{1}; };
        h.acquire = [](void*, oa_ref32) { return oa_ref32{1}; };
        h.release = [](void*, oa_ref32) {};
        h.state = [](void*, oa_ref32, int32_t) {};
        h.pass = [](void*, oa_ref32, int32_t) {};
        h.key = [](void*, int32_t) { return int32_t{0}; };
        h.input = [](void*, oa_ref32) {};
        h.player = [](void*, oa_ref32) -> const KingdomsPlayer& {
            static const KingdomsPlayer owner{};
            return owner;
        };
        h.text_lock = [](void*) { return oa_ref32{1}; };
        h.enter = [](void* p, oa_ref32) -> const KingdomsUi& {
            ++static_cast<Shown*>(p)->entered;
            return static_cast<Shown*>(p)->ui;
        };
        h.leave = [](void* p, oa_ref32) { --static_cast<Shown*>(p)->entered; };
        if (asked)
            h.countdown = [](void*, const KingdomsUnit& unit) {
                return unit.slot_index == 1 ? 7 : unit.slot_index == 2 ? 12 : 0;
            };
        log.ui.font_handler = 1;
        v.text.context = &log;
        v.text.draw_glyphs =
            [](void* p, uint32_t, int32_t x, int32_t, int32_t, const char* label, int32_t) {
                static_cast<Shown*>(p)->labels.emplace_back(label, x);
            };
        v.phases.read_cycles = [](void*) { return uint64_t{0}; };
        ui_hud_refresh_selection(v, 1);
        OA_CHECK(log.entered == 0);
        return log.labels;
    };
    OA_CHECK(draw(false, 0).empty());
    OA_CHECK(draw(true, 1).empty());
    const std::vector<std::pair<std::string, int32_t>> both{{"7", 98}, {"12", 194}};
    OA_CHECK(draw(true, 0) == both);
}

int main() {
    OA_CHECK(not_implemented_selection().empty());
    test_countdown();
    test_bars();
    test_rings();
    test_depth_order();
    test_reached_features();
    test_drawn_units();
    test_frame();
    test_without_measurement();
    return oa::test::check_exit_status();
}

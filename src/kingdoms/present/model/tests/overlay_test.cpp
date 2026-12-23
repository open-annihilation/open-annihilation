// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/overlay.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present;
using namespace oa::kingdoms::present::model;

// clang-format off
// Reference cases, generated: set yqwmqngkvr, 1 case. Do not edit by hand.
struct DetailRangeCase {
    const char* name{};
    int32_t upper{};
    int32_t lower{};
    uint32_t steps{};
    bool upper_written{};
    int32_t upper_after{};
    bool lower_written{};
    int32_t lower_after{};
    bool steps_written{};
    uint32_t steps_after{};
};
inline constexpr DetailRangeCase detail_range_cases[] = {
    {"automatic detail at startup", 15, 5, 0u, false, 0, false, 0, true, 10u},
};
// End of reference cases yqwmqngkvr.

// Reference cases, generated: set pkzhrvyhjv, 27 cases. Do not edit by hand.
enum UnitSceneBuffer : int8_t { unit_scene_cache, unit_scene_holder, unit_scene_device, unit_scene_table, unit_scene_side, unit_scene_picture, unit_scene_pixels, unit_scene_game, unit_scene_settings, unit_scene_options, unit_scene_unit, unit_scene_kind, unit_scene_model };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitSceneRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitSceneCase {
    const char* name{};
    UnitSceneRef cache_ref{};
    UnitSceneRef model_ref{};
    UnitSceneRef device_methods{};
    uint32_t table_query{};
    uint32_t table_state{};
    uint32_t side_palette{};
    uint32_t side_extra{};
    UnitSceneRef picture_pixels{};
    uint8_t pixels_data[16]{};
    uint8_t game_sea{};
    uint8_t game_mode{};
    int32_t game_view[2]{};
    uint32_t game_tick{};
    UnitSceneRef settings_options{};
    uint8_t options_shadow{};
    uint8_t options_lighting{};
    int32_t options_body_detail{};
    int32_t options_shadow_detail{};
    int32_t options_refresh{};
    uint16_t unit_slot{};
    int32_t unit_xyz[3]{};
    UnitSceneRef unit_type{};
    uint8_t unit_seat{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    uint32_t kind_special{};
    uint32_t model_draws{};
    UnitSceneRef model_unit{};
    uint8_t model_preview{};
    uint8_t model_no_shadow{};
    uint8_t model_use_alpha{};
    uint8_t model_mask{};
    uint8_t model_dirty{};
    /// Bit pattern.
    uint32_t model_alpha{};
    UnitSceneRef model_first{};
    int32_t model_wait{};
    uint8_t model_scale{};
    uint8_t model_covered{};
    int32_t model_water{};
    UnitSceneRef model_second{};
    int32_t model_wait2{};
    uint8_t model_scale2{};
    UnitSceneRef model_shadow{};
    int32_t model_wait3{};
    uint8_t model_scale3{};
    UnitSceneRef model_shimmer{};
    UnitSceneRef model_side{};
    UnitSceneRef model_effect{};
    UnitSceneRef world{};
    UnitSceneRef environment{};
    uint32_t updates{};
    uint8_t animated{};
    uint8_t filtered{};
    uint32_t detail_steps{};
    int32_t detail_limit{};
    bool updates_written{};
    uint32_t updates_after{};
    bool animated_written{};
    uint8_t animated_after{};
    bool filtered_written{};
    uint8_t filtered_after{};
    bool detail_steps_written{};
    uint32_t detail_steps_after{};
    bool detail_limit_written{};
    int32_t detail_limit_after{};
    /// Index into unit_scene_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_scene_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitSceneCase unit_scene_cases[] = {
    {"visible", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 5, 0, 17},
    {"redraw", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 5, 5, 17, 19},
    {"no shadow", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 1u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 10, 5, 36, 13},
    {"shadow disabled", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 0u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 15, 5, 49, 13},
    {"scale2", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 2, 2, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 20, 9, 62, 19},
    {"quarter", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 3, 3, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 29, 9, 81, 19},
    {"countdown", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 1, 1u, 0u, 0, {unit_scene_picture, 0}, 1, 1u, {unit_scene_picture, 0}, 1, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 38, 3, 100, 18},
    {"dirty", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 1u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 41, 6, 118, 19},
    {"opacity", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 1u, 0u, 0u, 0x3f400000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 47, 5, 137, 17},
    {"preview", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 1u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 52, 5, 154, 17},
    {"mask", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 1u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 57, 5, 171, 18},
    {"sea", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 20u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 62, 5, 189, 15},
    {"raised", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 1073741824u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 67, 5, 204, 18},
    {"ordinary", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 0u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 72, 5, 222, 17},
    {"no caster", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 33554432u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 77, 5, 239, 13},
    {"low refresh", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 0, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 82, 9, 252, 15},
    {"wait for refresh", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 0, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 91, 13, 267, 15},
    {"build early", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x3f400000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {unit_scene_picture, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 104, 5, 282, 17},
    {"build late", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x3e800000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {unit_scene_picture, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 109, 5, 299, 20},
    {"half built", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x3f000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {unit_scene_picture, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 114, 5, 319, 17},
    {"effects", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {unit_scene_pixels, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, false, 0, false, 0, false, 0, false, 0, false, 0, 119, 5, 336, 19},
    {"no pictures", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 1, 1, 100, 9u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 0u, 2u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {-1, 0}, 8, 1u, 0u, 0, {-1, 0}, -1, 1u, {-1, 0}, 0, 1u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 124, 5, 355, 16},
    {"automatic local", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 0, 0, 100, 54u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 32u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 0u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 129, 6, 371, 19},
    {"automatic boundary", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 0, 0, 100, 59u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 32u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 0u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 14, true, 1u, false, 0, false, 0, false, 0, false, 0, 135, 9, 390, 19},
    {"automatic wrap", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 0, 0, 100, 60u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 32u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 0u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 6, true, 1u, false, 0, false, 0, false, 0, false, 0, 144, 6, 409, 19},
    {"automatic start", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 0, 0, 100, 61u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 32u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 0u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 6, true, 1u, false, 0, false, 0, false, 0, false, 0, 150, 9, 428, 19},
    {"automatic last", {unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_table, 0}, 14852368u, 13620752u, 37u, 29u, {unit_scene_pixels, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u}, 5u, 0u, {100, 40}, 987u, {unit_scene_options, 0}, 1u, 1u, 0, 0, 100, 149u, {11141120, 786432, 5570560}, {unit_scene_kind, 0}, 3u, 0x00000000u, 0u, 33554432u, 0u, 32u, 0u, {unit_scene_unit, 0}, 0u, 0u, 0u, 0u, 0u, 0x00000000u, {unit_scene_picture, 0}, 8, 1u, 0u, 0, {unit_scene_picture, 0}, -1, 1u, {unit_scene_picture, 0}, 0, 0u, {-1, 0}, {unit_scene_side, 0}, {-1, 0}, {unit_scene_game, 0}, {unit_scene_settings, 0}, 0u, 1u, 0u, 10u, 15, true, 1u, false, 0, false, 0, false, 0, false, 0, 159, 6, 447, 19},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitSceneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnitSceneChange unit_scene_changes[] = {
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 60, 0x02},
    {unit_scene_model, 144, 0x02},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x02},
    {unit_scene_model, 312, 0x02},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 60, 0x04},
    {unit_scene_model, 144, 0x04},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x04},
    {unit_scene_model, 312, 0x04},
    {unit_scene_model, 56, 0x00},
    {unit_scene_model, 140, 0x00},
    {unit_scene_model, 224, 0x00},
    {unit_scene_model, 21, 0x00},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 140, 0x0f},
    {unit_scene_model, 141, 0x00},
    {unit_scene_model, 142, 0x00},
    {unit_scene_model, 143, 0x00},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 4, 0xff},
    {unit_scene_model, 5, 0xff},
    {unit_scene_model, 6, 0xff},
    {unit_scene_model, 7, 0xff},
    {unit_scene_model, 56, 0x0f},
    {unit_scene_model, 140, 0x0f},
    {unit_scene_model, 141, 0x00},
    {unit_scene_model, 142, 0x00},
    {unit_scene_model, 143, 0x00},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x01},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 60, 0x02},
    {unit_scene_model, 144, 0x02},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x02},
    {unit_scene_model, 312, 0x02},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x01},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 60, 0x02},
    {unit_scene_model, 144, 0x02},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x02},
    {unit_scene_model, 312, 0x02},
    {unit_scene_model, 56, 0x07},
    {unit_scene_model, 224, 0xff},
    {unit_scene_model, 225, 0xff},
    {unit_scene_model, 226, 0xff},
    {unit_scene_model, 227, 0xff},
    {unit_scene_model, 228, 0x01},
};
enum UnitSceneCalled : uint8_t { unit_scene_calls_holder, unit_scene_calls_acquire, unit_scene_calls_leave, unit_scene_calls_query, unit_scene_calls_bind, unit_scene_calls_random, unit_scene_calls_height, unit_scene_calls_state, unit_scene_calls_shadow, unit_scene_calls_quad, unit_scene_calls_measure, unit_scene_calls_layer, unit_scene_calls_shimmer, unit_scene_calls_behind, unit_scene_calls_front };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitSceneCall {
    UnitSceneCalled called{};
    uint8_t argument_count{};
    UnitSceneRef arguments[6]{};
    UnitSceneRef result{};
};
inline constexpr UnitSceneCall unit_scene_calls[] = {
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 191}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 191}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_shimmer, 3, {{unit_scene_cache, 0}, {unit_scene_picture, 0}, {-1, 987}}, {-1, 0}},
    {unit_scene_calls_bind, 3, {{unit_scene_model, 288}, {-1, 29}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 288}, {-1, 70}, {-1, 39}, {-1, 127}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 63}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_shimmer, 3, {{unit_scene_cache, 0}, {unit_scene_picture, 0}, {-1, 987}}, {-1, 0}},
    {unit_scene_calls_bind, 3, {{unit_scene_model, 288}, {-1, 29}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 288}, {-1, 70}, {-1, 39}, {-1, 127}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_shimmer, 3, {{unit_scene_cache, 0}, {unit_scene_picture, 0}, {-1, 987}}, {-1, 0}},
    {unit_scene_calls_bind, 3, {{unit_scene_model, 288}, {-1, 29}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 288}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_behind, 1, {{unit_scene_pixels, 0}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_front, 1, {{unit_scene_pixels, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_acquire, 1, {{unit_scene_holder, 0}}, {unit_scene_device, 0}},
    {unit_scene_calls_random, 0, {}, {-1, 200}},
    {unit_scene_calls_height, 1, {{unit_scene_unit, 104}}, {-1, 8}},
    {unit_scene_calls_shadow, 2, {{unit_scene_cache, 0}, {unit_scene_model, 0}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 204}, {-1, 75}, {-1, 41}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_measure, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 104}, {unit_scene_model, 188}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 36}, {unit_scene_model, 104}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_layer, 6, {{unit_scene_cache, 0}, {unit_scene_model, 0}, {unit_scene_model, 120}, {unit_scene_model, 188}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 36}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_quad, 4, {{unit_scene_model, 120}, {-1, 70}, {-1, 39}, {-1, 255}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {unit_scene_calls_state, 2, {{unit_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {unit_scene_calls_holder, 0, {}, {unit_scene_holder, 0}},
    {unit_scene_calls_leave, 1, {{unit_scene_holder, 0}}, {-1, 0}},
};
// End of reference cases pkzhrvyhjv.
// clang-format on

/// Tracks the layer and drawing calls, including state changes without a picture.
struct ScenePainter {
    const UnitSceneCase& input;
    KingdomsModelObject& object;
    uint32_t cursor{};

    /// Checks the ordered operation and returns the captured register and stack arguments.
    const UnitSceneCall& next(UnitSceneCalled name) {
        if (cursor >= input.call_count ||
            unit_scene_calls[input.first_call + cursor].called != name) {
            std::fprintf(stderr, "%s, operation %u, got %u\n", input.name, cursor, unsigned(name));
            std::abort();
        }
        return unit_scene_calls[input.first_call + cursor++];
    }

    /// Enters the device holder.
    oa_ref32 acquire() {
        next(unit_scene_calls_holder);
        return static_cast<oa_ref32>(next(unit_scene_calls_acquire).result.buffer);
    }

    /// Exits the device holder.
    void leave() {
        next(unit_scene_calls_holder);
        next(unit_scene_calls_leave);
    }

    /// Supplies the animation draw.
    int32_t random() { return static_cast<int32_t>(next(unit_scene_calls_random).result.offset); }

    /// Supplies terrain elevation.
    int32_t height(const KingdomsUnit&) {
        return static_cast<int32_t>(next(unit_scene_calls_height).result.offset);
    }

    /// Supplies device capability.
    int32_t query(oa_ref32, int32_t selector) {
        const auto& c = next(unit_scene_calls_query);
        OA_CHECK(c.arguments[1].offset == selector);
        return static_cast<int32_t>(c.result.offset);
    }

    /// Checks blend and filter modes.
    void state(oa_ref32 device, int32_t mode) {
        const auto& c = next(unit_scene_calls_state);
        OA_CHECK(c.arguments[0].buffer == static_cast<int>(device));
        OA_CHECK(c.arguments[1].offset == mode);
    }

    /// Checks the layer, hotspot and opacity of each submitted texture.
    void quad(KingdomsModelLayer& target, core::PicturePoint at, uint8_t opacity) {
        const auto& c = next(unit_scene_calls_quad);
        OA_CHECK(
            c.arguments[0].offset ==
            reinterpret_cast<const uint8_t*>(&target) - reinterpret_cast<const uint8_t*>(&object)
        );
        OA_CHECK(c.arguments[1].offset == at.x && c.arguments[2].offset == at.y);
        OA_CHECK(static_cast<uint8_t>(c.arguments[3].offset) == opacity);
    }

    /// Marks a new shadow projection.
    void shadow() { next(unit_scene_calls_shadow); }

    /// Checks model resolution.
    void bounds(uint8_t detail) {
        const auto& c = next(unit_scene_calls_measure);
        OA_CHECK(c.arguments[4].offset == detail && c.arguments[5].offset == 0);
    }

    /// Checks the requested cache layer.
    void layer(bool cached, uint8_t detail) {
        const auto& c = next(unit_scene_calls_layer);
        OA_CHECK(c.arguments[4].offset == int(cached) && c.arguments[5].offset == detail);
    }

    /// Checks build palette uploads.
    void bind(KingdomsModelLayer& layer, oa_ref32 palette, bool packed) {
        const auto& c = next(unit_scene_calls_bind);
        OA_CHECK(&layer == &object.build_shimmer);
        OA_CHECK(c.arguments[1].offset == palette && c.arguments[2].offset == int(packed));
    }

    /// Checks particle order.
    void energy(oa_ref32, bool front) {
        next(front ? unit_scene_calls_front : unit_scene_calls_behind);
    }

    /// Checks the construction tick.
    void shimmer(KingdomsModelLayer&, uint32_t tick) {
        OA_CHECK(next(unit_scene_calls_shimmer).arguments[2].offset == tick);
    }

    /// This set has no carried units.
    void carried(oa_ref32, bool) { OA_CHECK(false); }

    /// This set has no alternate animation.
    void alternate(core::PicturePoint) { OA_CHECK(false); }

    /// This set has no foreground or background animation.
    void animation(KingdomsFeatureCursor&, core::PicturePoint) { OA_CHECK(false); }

    /// This set has no particle emitter callbacks.
    void emitter(oa_ref32) { OA_CHECK(false); }
};

/// Draws one case and compares the complete object and redraw count.
void check_scene(const UnitSceneCase& c) {
    KingdomsUnit unit{};
    unit.flags = c.unit_flags;
    unit.slot_index = c.unit_slot;
    unit.pos_x = c.unit_xyz[0];
    unit.pos_y = c.unit_xyz[1];
    unit.pos_z = c.unit_xyz[2];
    unit.build_remaining = std::bit_cast<float>(c.unit_build);
    unit.activity = c.unit_activity;
    KingdomsModelObject object{};
    object.draw_count = c.model_draws;
    object.no_shadow = c.model_no_shadow;
    object.preview = c.model_preview;
    object.use_opacity = c.model_use_alpha;
    object.opacity = std::bit_cast<float>(c.model_alpha);
    object.silhouette = c.model_mask;
    object.refresh_layers = c.model_dirty;
    object.first_surface.picture = c.model_first.buffer == unit_scene_picture;
    object.first_surface.detail_divisor = c.model_scale;
    object.first_surface.silhouette = c.model_covered;
    object.first_surface.refresh_countdown = c.model_wait;
    object.first_surface.water_tint = c.model_water;
    object.second_surface.picture = c.model_second.buffer == unit_scene_picture;
    object.second_surface.detail_divisor = c.model_scale2;
    object.second_surface.refresh_countdown = c.model_wait2;
    object.shadow.picture = c.model_shadow.buffer == unit_scene_picture;
    object.shadow.detail_divisor = c.model_scale3;
    object.shadow.refresh_countdown = c.model_wait3;
    object.build_shimmer.picture = c.model_shimmer.buffer == unit_scene_picture;
    object.build_emitter = c.model_effect.buffer == unit_scene_pixels;
    ModelOverlay scene{
        {object, unit, c.kind_flags, c.side_palette, c.game_sea, c.options_lighting != 0},
        {(unit.pos_x >> 16) - c.game_view[0],
         (unit.pos_z >> 16) - (unit.pos_y >> 17) - c.game_view[1]},
        c.game_view[1],
        c.kind_special,
        c.side_extra,
        c.game_tick,
        c.options_body_detail,
        c.options_shadow_detail,
        c.options_refresh,
        c.options_shadow != 0,
        false,
        false,
        c.game_mode != 0,
        c.filtered != 0,
        c.animated != 0
    };
    ModelRefresh budget{c.updates};
    OA_CHECK(c.detail_steps == ModelRefresh::detail_steps);
    budget.detail_limit = c.detail_limit;
    ScenePainter painter{c, object};
    using Bytes = std::array<uint8_t, sizeof(object)>;
    auto expected = std::bit_cast<Bytes>(object);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = unit_scene_changes[c.first_change + i];
        OA_CHECK(change.buffer == unit_scene_model);
        expected.at(change.offset) = change.value;
    }
    ui_hud_draw_overlay_scene(painter, scene, budget);
    OA_CHECK(painter.cursor == c.call_count);
    OA_CHECK(std::bit_cast<Bytes>(object) == expected);
    OA_CHECK(budget.updates == (c.updates_written ? c.updates_after : c.updates));
}
} // namespace

int main() {
    for (const auto& c : detail_range_cases) {
        OA_CHECK(ModelRefresh::detail_start == c.lower);
        OA_CHECK(ModelRefresh{}.detail_limit == c.upper);
        OA_CHECK(c.steps_written && ModelRefresh::detail_steps == c.steps_after);
    }
    for (const auto& c : unit_scene_cases)
        check_scene(c);
    return oa::test::check_exit_status();
}

// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded landings. The shared landing test and Kingdoms' caller of it both
// run these cases.
#pragma once

#include <cstdint>

// clang-format off
// Reference cases, generated: set phmjvpmgmx, 30 cases. Do not edit by hand.
enum LandingBuffer : int8_t { landing_game, landing_terrain, landing_units, landing_features, landing_kind, landing_point, landing_sight };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LandingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LandingCase {
    const char* name{};
    LandingRef self{};
    LandingRef target{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    LandingRef game_plots{};
    int32_t game_count{};
    LandingRef game_features{};
    LandingRef game_first{};
    LandingRef game_last{};
    LandingRef game_sight{};
    uint16_t terrain_ground0{};
    uint16_t terrain_air0{};
    uint8_t terrain_high0{};
    uint8_t terrain_low0{};
    uint16_t terrain_feature0{};
    uint8_t terrain_backz0{};
    uint8_t terrain_backx0{};
    uint16_t terrain_marks0{};
    uint16_t terrain_ground1{};
    uint16_t terrain_air1{};
    uint8_t terrain_high1{};
    uint8_t terrain_low1{};
    uint16_t terrain_feature1{};
    uint8_t terrain_backz1{};
    uint8_t terrain_backx1{};
    uint16_t terrain_marks1{};
    uint16_t units_slot1{};
    uint32_t units_motion1{};
    uint32_t units_flags1{};
    uint16_t units_slot2{};
    uint32_t units_motion2{};
    uint32_t units_flags2{};
    uint16_t units_slot3{};
    uint32_t units_motion3{};
    uint32_t units_flags3{};
    int16_t units_columns{};
    int16_t units_rows{};
    LandingRef units_type{};
    uint8_t units_seat{};
    int16_t features_wide0{};
    int16_t features_tall0{};
    /// Bit pattern.
    uint32_t features_sacred0{};
    uint32_t features_bits0{};
    int16_t features_wide1{};
    int16_t features_tall1{};
    /// Bit pattern.
    uint32_t features_sacred1{};
    uint32_t features_bits1{};
    int16_t kind_columns{};
    int16_t kind_rows{};
    int16_t kind_deep{};
    int16_t kind_shallow{};
    uint8_t kind_slope{};
    uint8_t kind_wet_slope{};
    uint8_t kind_line{};
    uint8_t kind_mobile{};
    uint32_t kind_traits{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t sight_word[6]{};
    LandingRef game_ptr{};
    int32_t result{};
};
inline constexpr LandingCase landing_cases[] = {
    {"open ground", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"unseen ground", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {65531u, 65531u, 65531u, 65531u, 65531u, 65531u}, {landing_game, 0}, 1},
    {"off the west edge", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, 30, -10, 4u, 2u, 3u, 0u, 0u, -1, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"off the north edge", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, 30, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, -1, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"at the east border", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, 30, -10, 4u, 2u, 3u, 0u, 0u, 5242880, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"at the south border", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 0u, 2, 1, 0x3f800000u, 0u, 2, 1, 30, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 4718592, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"blocking feature", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 0u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"open feature", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 1u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"claimed plot", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 4096u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"gate mark only", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 8192u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"own ground slot", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 1u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"another live unit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 2u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"a dead unit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 3u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"own air slot", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 1u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"another live flyer", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 2u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"a dead flyer", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 3u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"no flyer mark", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 65535u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"ground slot past the units", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 4u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"depth at the limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 18u, 17u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"depth past the limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 18u, 16u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"flyer over water", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 20u, 19u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 2048u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"flyer on the shoreline", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 2048u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"amphibious flyer over water", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 20u, 19u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 2099200u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"flyer that needs ground above the sea", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 22u, 21u, 65535u, 0u, 0u, 0u, 0u, 0u, 22u, 22u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, -2, -10, 4u, 2u, 3u, 0u, 2048u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"flyer on ground high enough", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 22u, 22u, 65535u, 0u, 0u, 0u, 0u, 0u, 22u, 22u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, -2, -10, 4u, 2u, 3u, 0u, 2048u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"too shallow", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, 0, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"dry slope at the limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 24u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"dry slope past the limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 25u, 20u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
    {"wet slope keeps the one limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 22u, 18u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 1},
    {"wet slope past the limit", {landing_units, 312}, {landing_point, 0}, 6, 5, 20u, {landing_terrain, 0}, 2, {landing_features, 0}, {landing_units, 0}, {landing_units, 936}, {landing_sight, 0}, 0u, 0u, 23u, 18u, 65535u, 0u, 0u, 0u, 0u, 0u, 21u, 20u, 65535u, 0u, 0u, 0u, 1u, 0u, 16777216u, 2u, 1u, 16777216u, 3u, 0u, 0u, 2, 1, {landing_kind, 0}, 2u, 1, 1, 0x00000000u, 32u, 2, 1, 0x3f800000u, 0u, 2, 1, 3, -10, 4u, 2u, 3u, 0u, 0u, 2097152, 0, 1572864, {4u, 4u, 4u, 4u, 4u, 4u}, {landing_game, 0}, 0},
};
// End of reference cases phmjvpmgmx.
// clang-format on

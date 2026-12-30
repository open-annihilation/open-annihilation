// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded landings. The shared landing test and Kingdoms' caller of it both
// run these cases.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

// clang-format off
inline constexpr oa::test::ReferenceCases landing_cases_file{"src/sim/occupancy-shared/tests/cases/landing_cases.txt"};

enum LandingBuffer : int8_t { landing_game, landing_terrain, landing_units, landing_features, landing_kind, landing_point, landing_sight };

struct LandingCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref target{};
    int32_t game_width{};
    int32_t game_depth{};
    uint8_t game_sea{};
    oa::test::Ref game_plots{};
    int32_t game_count{};
    oa::test::Ref game_features{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_sight{};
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
    oa::test::Ref units_type{};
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
    oa::test::Ref game_ptr{};
    int32_t result{};
};

inline const auto& landing_cases = landing_cases_file.cases<LandingCase, 30>("landing");

// clang-format on

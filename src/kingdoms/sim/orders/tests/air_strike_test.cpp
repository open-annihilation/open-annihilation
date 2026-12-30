// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.
//
// Each reference case holds the inputs, the result, the bytes the routine
// changes and every call it makes, with its arguments and what it gets back.
// The engine's routine runs on the same inputs with fakes that check each call
// against the case and answer with the case's result.

#include "oa/kingdoms/sim/orders/air_strike.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <unistd.h>
#endif

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/air_strike_test.txt"
};

enum HoverRetargetBuffer : int8_t {
    hover_retarget_game,
    hover_retarget_unit,
    hover_retarget_target,
    hover_retarget_other,
    hover_retarget_order,
    hover_retarget_next,
    hover_retarget_fresh,
    hover_retarget_def,
    hover_retarget_w0,
    hover_retarget_w1,
    hover_retarget_w2,
    hover_retarget_dw0,
    hover_retarget_dw1,
    hover_retarget_dw2,
    hover_retarget_unit_motion,
    hover_retarget_target_motion,
    hover_retarget_answers
};

struct HoverRetargetCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t flags{};
    int32_t game_div_x{};
    int32_t game_div_y{};
    int32_t game_altitude{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    int16_t unit_footprint{};
    int8_t unit_stage{};
    int32_t unit_speed{};
    oa::test::Ref unit_motion{};
    int32_t unit_cruise{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_weapon_0{};
    oa::test::Ref unit_weapon_1{};
    oa::test::Ref unit_weapon_2{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    uint16_t target_heading{};
    int16_t target_footprint{};
    oa::test::Ref target_motion{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint32_t next_marks{};
    uint32_t def_trait{};
    int32_t def_road{};
    int32_t def_water{};
    uint16_t def_hover_distance{};
    int16_t def_hover_altitude{};
    uint16_t def_air_distance{};
    oa::test::Ref def_weapon_0{};
    oa::test::Ref def_weapon_1{};
    oa::test::Ref def_weapon_2{};
    uint16_t w0_hover_distance{};
    uint16_t w0_hover_altitude{};
    uint16_t w0_air_distance{};
    uint32_t w0_flags{};
    uint16_t w1_hover_distance{};
    uint16_t w1_hover_altitude{};
    uint16_t w1_air_distance{};
    uint32_t w1_flags{};
    uint16_t w2_hover_distance{};
    uint16_t w2_hover_altitude{};
    uint16_t w2_air_distance{};
    uint32_t w2_flags{};
    uint16_t dw0_hover_distance{};
    uint16_t dw0_hover_altitude{};
    uint16_t dw0_air_distance{};
    uint32_t dw0_flags{};
    uint16_t dw1_hover_distance{};
    uint16_t dw1_hover_altitude{};
    uint16_t dw1_air_distance{};
    uint32_t dw1_flags{};
    uint16_t dw2_hover_distance{};
    uint16_t dw2_hover_altitude{};
    uint16_t dw2_air_distance{};
    uint32_t dw2_flags{};
    int32_t unit_motion_surge{};
    uint16_t unit_motion_surface{};
    int32_t target_motion_pace_x{};
    int32_t target_motion_pace_y{};
    int32_t target_motion_pace_z{};
    uint8_t answers_kind{};
    uint32_t answers_seed{};
    oa::test::Ref game_pointer{};
    uint8_t seed_0{};
    uint8_t seed_1{};
    uint8_t seed_2{};
    uint8_t seed_3{};
    int32_t result{};
    bool seed_0_written{};
    uint8_t seed_0_after{};
    bool seed_1_written{};
    uint8_t seed_1_after{};
    bool seed_2_written{};
    uint8_t seed_2_after{};
    bool seed_3_written{};
    uint8_t seed_3_after{};
    /// Index into hover_retarget_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hover_retarget_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HoverRetargetCalled : uint8_t {
    hover_retarget_calls_alloc,
    hover_retarget_calls_free,
    hover_retarget_calls_name,
    hover_retarget_calls_ctor,
    hover_retarget_calls_destroy,
    hover_retarget_calls_queue_head,
    hover_retarget_calls_queue_tail,
    hover_retarget_calls_sleep,
    hover_retarget_calls_bind,
    hover_retarget_calls_span,
    hover_retarget_calls_squad,
    hover_retarget_calls_pick,
    hover_retarget_calls_chosen,
    hover_retarget_calls_flight,
    hover_retarget_calls_weapon,
    hover_retarget_calls_set_busy,
    hover_retarget_calls_clear_busy,
    hover_retarget_calls_store_aim,
    hover_retarget_calls_write_aim,
    hover_retarget_calls_aim_ground,
    hover_retarget_calls_move_at,
    hover_retarget_calls_move_bound,
    hover_retarget_calls_attack,
    hover_retarget_calls_radius,
    hover_retarget_calls_heading,
    hover_retarget_calls_height,
    hover_retarget_calls_face
};

inline const auto& hover_retarget_cases =
    reference_file.cases<HoverRetargetCase, 2>("hover_retarget");
inline const auto& hover_retarget_changes = reference_file.changes<25>("hover_retarget");
inline const auto& hover_retarget_calls =
    reference_file.calls<HoverRetargetCalled, 4, 24>("hover_retarget");

/// One row for each row of hover_retarget_calls: the words of the points the call was given, and the script
/// name a lookup asked for (1 seek, 2 formation, 3 step-out, 4 evade).
struct HoverRetargetCallExtra {
    int32_t words[6]{};
    uint8_t name{};
};

inline constexpr HoverRetargetCallExtra hover_retarget_call_extras[] = {
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{5811565, 146024685, 93777728, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{5884344, 4194304, 17600624, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-6290583, 448647601, 73711521, 0, 0, 0}, 0},
};

enum StrikeRetargetBuffer : int8_t {
    strike_retarget_game,
    strike_retarget_unit,
    strike_retarget_target,
    strike_retarget_other,
    strike_retarget_order,
    strike_retarget_next,
    strike_retarget_fresh,
    strike_retarget_def,
    strike_retarget_w0,
    strike_retarget_w1,
    strike_retarget_w2,
    strike_retarget_dw0,
    strike_retarget_dw1,
    strike_retarget_dw2,
    strike_retarget_unit_motion,
    strike_retarget_target_motion,
    strike_retarget_answers
};

struct StrikeRetargetCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t flags{};
    int32_t game_div_x{};
    int32_t game_div_y{};
    int32_t game_altitude{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    int16_t unit_footprint{};
    int8_t unit_stage{};
    int32_t unit_speed{};
    oa::test::Ref unit_motion{};
    int32_t unit_cruise{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_weapon_0{};
    oa::test::Ref unit_weapon_1{};
    oa::test::Ref unit_weapon_2{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    uint16_t target_heading{};
    int16_t target_footprint{};
    oa::test::Ref target_motion{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint32_t next_marks{};
    uint32_t def_trait{};
    int32_t def_road{};
    int32_t def_water{};
    uint16_t def_hover_distance{};
    int16_t def_hover_altitude{};
    uint16_t def_air_distance{};
    oa::test::Ref def_weapon_0{};
    oa::test::Ref def_weapon_1{};
    oa::test::Ref def_weapon_2{};
    uint16_t w0_hover_distance{};
    uint16_t w0_hover_altitude{};
    uint16_t w0_air_distance{};
    uint32_t w0_flags{};
    uint16_t w1_hover_distance{};
    uint16_t w1_hover_altitude{};
    uint16_t w1_air_distance{};
    uint32_t w1_flags{};
    uint16_t w2_hover_distance{};
    uint16_t w2_hover_altitude{};
    uint16_t w2_air_distance{};
    uint32_t w2_flags{};
    uint16_t dw0_hover_distance{};
    uint16_t dw0_hover_altitude{};
    uint16_t dw0_air_distance{};
    uint32_t dw0_flags{};
    uint16_t dw1_hover_distance{};
    uint16_t dw1_hover_altitude{};
    uint16_t dw1_air_distance{};
    uint32_t dw1_flags{};
    uint16_t dw2_hover_distance{};
    uint16_t dw2_hover_altitude{};
    uint16_t dw2_air_distance{};
    uint32_t dw2_flags{};
    int32_t unit_motion_surge{};
    uint16_t unit_motion_surface{};
    int32_t target_motion_pace_x{};
    int32_t target_motion_pace_y{};
    int32_t target_motion_pace_z{};
    uint8_t answers_kind{};
    uint32_t answers_seed{};
    oa::test::Ref game_pointer{};
    uint8_t seed_0{};
    uint8_t seed_1{};
    uint8_t seed_2{};
    uint8_t seed_3{};
    int32_t result{};
    bool seed_0_written{};
    uint8_t seed_0_after{};
    bool seed_1_written{};
    uint8_t seed_1_after{};
    bool seed_2_written{};
    uint8_t seed_2_after{};
    bool seed_3_written{};
    uint8_t seed_3_after{};
    /// Index into strike_retarget_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into strike_retarget_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StrikeRetargetCalled : uint8_t {
    strike_retarget_calls_alloc,
    strike_retarget_calls_free,
    strike_retarget_calls_name,
    strike_retarget_calls_ctor,
    strike_retarget_calls_destroy,
    strike_retarget_calls_queue_head,
    strike_retarget_calls_queue_tail,
    strike_retarget_calls_sleep,
    strike_retarget_calls_bind,
    strike_retarget_calls_span,
    strike_retarget_calls_squad,
    strike_retarget_calls_pick,
    strike_retarget_calls_chosen,
    strike_retarget_calls_flight,
    strike_retarget_calls_weapon,
    strike_retarget_calls_set_busy,
    strike_retarget_calls_clear_busy,
    strike_retarget_calls_store_aim,
    strike_retarget_calls_write_aim,
    strike_retarget_calls_aim_ground,
    strike_retarget_calls_move_at,
    strike_retarget_calls_move_bound,
    strike_retarget_calls_attack,
    strike_retarget_calls_radius,
    strike_retarget_calls_heading,
    strike_retarget_calls_height,
    strike_retarget_calls_face
};

inline const auto& strike_retarget_cases =
    reference_file.cases<StrikeRetargetCase, 2>("strike_retarget");
inline const auto& strike_retarget_changes = reference_file.changes<23>("strike_retarget");
inline const auto& strike_retarget_calls =
    reference_file.calls<StrikeRetargetCalled, 4, 18>("strike_retarget");

/// One row for each row of strike_retarget_calls: the words of the points the call was given, and the script
/// name a lookup asked for (1 seek, 2 formation, 3 step-out, 4 evade).
struct StrikeRetargetCallExtra {
    int32_t words[6]{};
    uint8_t name{};
};

inline constexpr StrikeRetargetCallExtra strike_retarget_call_extras[] = {
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{250287976, 232130137, 1957994, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{6679920, 4194304, 9865360, 1182440734, -196142716, -1341933894}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{7520910, 119488175, 180988003, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
};

enum VtolBearingBuffer : int8_t { vtol_bearing_unit, vtol_bearing_target };

struct VtolBearingCase {
    const char* name{};
    oa::test::Ref first{};
    oa::test::Ref second{};
    int32_t offset{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    int16_t unit_footprint{};
    int8_t unit_stage{};
    int32_t unit_speed{};
    oa::test::Ref unit_motion{};
    int32_t unit_cruise{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_weapon_0{};
    oa::test::Ref unit_weapon_1{};
    oa::test::Ref unit_weapon_2{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    uint16_t target_heading{};
    int16_t target_footprint{};
    oa::test::Ref target_motion{};
    int32_t result{};
};

inline const auto& vtol_bearing_cases = reference_file.cases<VtolBearingCase, 16>("vtol_bearing");

enum AirStrikeBuffer : int8_t {
    air_strike_game,
    air_strike_unit,
    air_strike_target,
    air_strike_other,
    air_strike_order,
    air_strike_next,
    air_strike_fresh,
    air_strike_def,
    air_strike_w0,
    air_strike_w1,
    air_strike_w2,
    air_strike_dw0,
    air_strike_dw1,
    air_strike_dw2,
    air_strike_unit_motion,
    air_strike_target_motion,
    air_strike_answers
};

struct AirStrikeCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t flags{};
    int32_t game_div_x{};
    int32_t game_div_y{};
    int32_t game_altitude{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    int16_t unit_footprint{};
    int8_t unit_stage{};
    int32_t unit_speed{};
    oa::test::Ref unit_motion{};
    int32_t unit_cruise{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_weapon_0{};
    oa::test::Ref unit_weapon_1{};
    oa::test::Ref unit_weapon_2{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    uint16_t target_heading{};
    int16_t target_footprint{};
    oa::test::Ref target_motion{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint32_t next_marks{};
    uint32_t def_trait{};
    int32_t def_road{};
    int32_t def_water{};
    uint16_t def_hover_distance{};
    int16_t def_hover_altitude{};
    uint16_t def_air_distance{};
    oa::test::Ref def_weapon_0{};
    oa::test::Ref def_weapon_1{};
    oa::test::Ref def_weapon_2{};
    uint16_t w0_hover_distance{};
    uint16_t w0_hover_altitude{};
    uint16_t w0_air_distance{};
    uint32_t w0_flags{};
    uint16_t w1_hover_distance{};
    uint16_t w1_hover_altitude{};
    uint16_t w1_air_distance{};
    uint32_t w1_flags{};
    uint16_t w2_hover_distance{};
    uint16_t w2_hover_altitude{};
    uint16_t w2_air_distance{};
    uint32_t w2_flags{};
    uint16_t dw0_hover_distance{};
    uint16_t dw0_hover_altitude{};
    uint16_t dw0_air_distance{};
    uint32_t dw0_flags{};
    uint16_t dw1_hover_distance{};
    uint16_t dw1_hover_altitude{};
    uint16_t dw1_air_distance{};
    uint32_t dw1_flags{};
    uint16_t dw2_hover_distance{};
    uint16_t dw2_hover_altitude{};
    uint16_t dw2_air_distance{};
    uint32_t dw2_flags{};
    int32_t unit_motion_surge{};
    uint16_t unit_motion_surface{};
    int32_t target_motion_pace_x{};
    int32_t target_motion_pace_y{};
    int32_t target_motion_pace_z{};
    uint8_t answers_kind{};
    uint32_t answers_seed{};
    oa::test::Ref game_pointer{};
    uint8_t seed_0{};
    uint8_t seed_1{};
    uint8_t seed_2{};
    uint8_t seed_3{};
    int32_t result{};
    bool seed_0_written{};
    uint8_t seed_0_after{};
    bool seed_1_written{};
    uint8_t seed_1_after{};
    bool seed_2_written{};
    uint8_t seed_2_after{};
    bool seed_3_written{};
    uint8_t seed_3_after{};
    /// Index into air_strike_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_strike_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirStrikeCalled : uint8_t {
    air_strike_calls_alloc,
    air_strike_calls_free,
    air_strike_calls_name,
    air_strike_calls_ctor,
    air_strike_calls_destroy,
    air_strike_calls_queue_head,
    air_strike_calls_queue_tail,
    air_strike_calls_sleep,
    air_strike_calls_bind,
    air_strike_calls_span,
    air_strike_calls_squad,
    air_strike_calls_pick,
    air_strike_calls_chosen,
    air_strike_calls_flight,
    air_strike_calls_weapon,
    air_strike_calls_set_busy,
    air_strike_calls_clear_busy,
    air_strike_calls_store_aim,
    air_strike_calls_write_aim,
    air_strike_calls_aim_ground,
    air_strike_calls_move_at,
    air_strike_calls_move_bound,
    air_strike_calls_attack,
    air_strike_calls_radius,
    air_strike_calls_heading,
    air_strike_calls_height,
    air_strike_calls_face
};

inline const auto& air_strike_cases = reference_file.cases<AirStrikeCase, 61>("air_strike");
inline const auto& air_strike_changes = reference_file.changes<72>("air_strike");
inline const auto& air_strike_calls = reference_file.calls<AirStrikeCalled, 13, 404>("air_strike");

/// One row for each row of air_strike_calls: the words of the points the call was given, and the script
/// name a lookup asked for (1 seek, 2 formation, 3 step-out, 4 evade).
struct AirStrikeCallExtra {
    int32_t words[6]{};
    uint8_t name{};
};

inline constexpr AirStrikeCallExtra air_strike_call_extras[] = {
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{250287976, 232130137, 1957994, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{250157000, 232130137, 1962826, 1182440734, -196142716, -1341933894}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-2658375, 16210128, 118797130, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-3085575, 16210128, 119372042, 29087186, 482396202, 81897608}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12690918, 184083990, 250171994, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{113271586, -1587036, 126870232, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-25092476, 1132386026, 25117096, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{1548247796, 1132386026, -1436291104, -510163588, -464423891, -1918303258}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{194401266, 24002312, 226816751, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{194116146, 24002312, 226655231, 1431901513, -918762421, -1567373181}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12351177, 2657112, 964549437, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{163479059, 204022514, 68204857, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{165363731, 204022514, 69124665, -986119888, 1049321596, -191878621}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-15243231, 204703342, 283905322, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-16731535, 204703342, 284594130, 1062459502, -101439778, 668512828}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-116087923, 256381726, 126185181, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-1899863, 10756882, 271535215, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{102081542, 176636970, -37248107, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{101855582, 176636970, -37485427, -1967874276, 1482145234, -671799993}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{248571742, 69590044, 2407061, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{244701854, 69590044, 5085333, 358542503, -1173909901, 1334061074}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{234086091, -3107183, 541484937, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{32716289, 0, -6739200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-32768000, 0, 12582911, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-25638400, 0, -13817088, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 4},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 2},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 2},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 2},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13107200, 0, -39321600, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14429967, 0, 19735512, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 4},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14429967, 0, 19735512, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 4},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{19655153, 0, 7024698, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{20215553, 0, 3796298, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14805118, 0, 19996321, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{17426558, 0, 19996321, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{7450397, 0, 18560814, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{10071837, 0, 18560814, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{5397945, 0, 9946594, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{6006137, 0, 10204834, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{20055181, 0, 8638059, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{22676621, 0, 8638059, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14405610, 0, 23859301, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{17027050, 0, 23859301, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{149028802, 0, 6686517, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-420872254, 0, 6686517, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{2621440, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-131072, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{15300847, 0, 18358627, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12615839, 0, 18457683, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{18877429, 0, 3230218, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{19238629, 0, 6487018, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{9249667, 0, 16714579, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{10734939, 0, 19854299, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{8447829, 0, 24531536, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{8963485, 0, 21760960, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{6847656, 0, 16973415, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{9004536, 0, 17132607, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13327134, 0, 23091459, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14637854, 0, 23091459, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13654814, 0, 23091459, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14298062, 0, 22102611, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{7018238, 0, 25359709, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{9705214, 0, 25359709, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{11700985, 0, 7244912, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{14387961, 0, 7244912, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
};

enum AirGroundBuffer : int8_t {
    air_ground_game,
    air_ground_unit,
    air_ground_target,
    air_ground_other,
    air_ground_order,
    air_ground_next,
    air_ground_fresh,
    air_ground_def,
    air_ground_w0,
    air_ground_w1,
    air_ground_w2,
    air_ground_dw0,
    air_ground_dw1,
    air_ground_dw2,
    air_ground_unit_motion,
    air_ground_target_motion,
    air_ground_answers
};

struct AirGroundCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t flags{};
    int32_t game_div_x{};
    int32_t game_div_y{};
    int32_t game_altitude{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    int16_t unit_footprint{};
    int8_t unit_stage{};
    int32_t unit_speed{};
    oa::test::Ref unit_motion{};
    int32_t unit_cruise{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_weapon_0{};
    oa::test::Ref unit_weapon_1{};
    oa::test::Ref unit_weapon_2{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    uint16_t target_heading{};
    int16_t target_footprint{};
    oa::test::Ref target_motion{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint32_t next_marks{};
    uint32_t def_trait{};
    int32_t def_road{};
    int32_t def_water{};
    uint16_t def_hover_distance{};
    int16_t def_hover_altitude{};
    uint16_t def_air_distance{};
    oa::test::Ref def_weapon_0{};
    oa::test::Ref def_weapon_1{};
    oa::test::Ref def_weapon_2{};
    uint16_t w0_hover_distance{};
    uint16_t w0_hover_altitude{};
    uint16_t w0_air_distance{};
    uint32_t w0_flags{};
    uint16_t w1_hover_distance{};
    uint16_t w1_hover_altitude{};
    uint16_t w1_air_distance{};
    uint32_t w1_flags{};
    uint16_t w2_hover_distance{};
    uint16_t w2_hover_altitude{};
    uint16_t w2_air_distance{};
    uint32_t w2_flags{};
    uint16_t dw0_hover_distance{};
    uint16_t dw0_hover_altitude{};
    uint16_t dw0_air_distance{};
    uint32_t dw0_flags{};
    uint16_t dw1_hover_distance{};
    uint16_t dw1_hover_altitude{};
    uint16_t dw1_air_distance{};
    uint32_t dw1_flags{};
    uint16_t dw2_hover_distance{};
    uint16_t dw2_hover_altitude{};
    uint16_t dw2_air_distance{};
    uint32_t dw2_flags{};
    int32_t unit_motion_surge{};
    uint16_t unit_motion_surface{};
    int32_t target_motion_pace_x{};
    int32_t target_motion_pace_y{};
    int32_t target_motion_pace_z{};
    uint8_t answers_kind{};
    uint32_t answers_seed{};
    oa::test::Ref game_pointer{};
    uint8_t seed_0{};
    uint8_t seed_1{};
    uint8_t seed_2{};
    uint8_t seed_3{};
    int32_t result{};
    bool seed_0_written{};
    uint8_t seed_0_after{};
    bool seed_1_written{};
    uint8_t seed_1_after{};
    bool seed_2_written{};
    uint8_t seed_2_after{};
    bool seed_3_written{};
    uint8_t seed_3_after{};
    /// Index into air_ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirGroundCalled : uint8_t {
    air_ground_calls_alloc,
    air_ground_calls_free,
    air_ground_calls_name,
    air_ground_calls_ctor,
    air_ground_calls_destroy,
    air_ground_calls_queue_head,
    air_ground_calls_queue_tail,
    air_ground_calls_sleep,
    air_ground_calls_bind,
    air_ground_calls_span,
    air_ground_calls_squad,
    air_ground_calls_pick,
    air_ground_calls_chosen,
    air_ground_calls_flight,
    air_ground_calls_weapon,
    air_ground_calls_set_busy,
    air_ground_calls_clear_busy,
    air_ground_calls_store_aim,
    air_ground_calls_write_aim,
    air_ground_calls_aim_ground,
    air_ground_calls_move_at,
    air_ground_calls_move_bound,
    air_ground_calls_attack,
    air_ground_calls_radius,
    air_ground_calls_heading,
    air_ground_calls_height,
    air_ground_calls_face
};

inline const auto& air_ground_cases = reference_file.cases<AirGroundCase, 45>("air_ground");
inline const auto& air_ground_changes = reference_file.changes<78>("air_ground");
inline const auto& air_ground_calls = reference_file.calls<AirGroundCalled, 13, 319>("air_ground");

/// One row for each row of air_ground_calls: the words of the points the call was given, and the script
/// name a lookup asked for (1 seek, 2 formation, 3 step-out, 4 evade).
struct AirGroundCallExtra {
    int32_t words[6]{};
    uint8_t name{};
};

inline constexpr AirGroundCallExtra air_ground_call_extras[] = {
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{33039087, 11599158, 54255261, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{1888947159, -770986, 15079532, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 2},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{-3319258, 110373321, 23377235, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{2281494, 110373321, 18044579, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{69595420, 134958333, 39262255, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 1},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 2},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{231070583, 1448864, 1827753254, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{33688065, 0, -20454400, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13107200, 0, -39321600, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{31522816, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13762560, 0, 13434880, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13052084, 0, 13124480, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12124180, 0, 12929000, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13104288, 0, 13104560, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12255232, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13105640, 0, 13054992, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{12451840, 0, 13107200, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{13104800, 0, 13163440, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 3},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0, 0}, 0},
};

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using orders::AirHooks;
using orders::AirMotion;
using orders::GoalStore;
using orders::KingdomsOrder;
using orders::OrderQueueEnv;
using orders::OrderStore;
using orders::ScriptKind;
using orders::StrikePoint;

// Buffers of a recorded case, in the order the recording declares them.
enum Buf : int8_t {
    b_game,
    b_unit,
    b_target,
    b_other,
    b_order,
    b_next,
    b_fresh,
    b_def,
    b_w0,
    b_w1,
    b_w2,
    b_dw0,
    b_dw1,
    b_dw2,
    b_unit_motion,
    b_target_motion,
    b_answers,
};

static_assert(int(b_unit) == int(air_strike_unit) && int(b_fresh) == int(air_strike_fresh));
static_assert(int(b_order) == int(air_strike_order) && int(b_dw2) == int(air_strike_dw2));
static_assert(int(b_unit) == int(air_ground_unit) && int(b_fresh) == int(air_ground_fresh));
static_assert(int(b_order) == int(air_ground_order) && int(b_dw2) == int(air_ground_dw2));

// The calls a case makes, in the order the recording declares them.
enum Kind : uint8_t {
    k_alloc,
    k_free,
    k_name,
    k_ctor,
    k_destroy,
    k_queue_head,
    k_queue_tail,
    k_sleep,
    k_bind,
    k_span,
    k_squad,
    k_pick,
    k_chosen,
    k_flight,
    k_weapon,
    k_set_busy,
    k_clear_busy,
    k_store_aim,
    k_write_aim,
    k_aim_ground,
    k_move_at,
    k_move_bound,
    k_attack,
    k_radius,
    k_heading,
    k_height,
    k_face,
};

static_assert(
    int(k_face) == int(air_strike_calls_face) && int(k_ctor) == int(air_strike_calls_ctor)
);
static_assert(
    int(k_face) == int(air_ground_calls_face) && int(k_pick) == int(air_ground_calls_pick)
);
static_assert(
    int(k_attack) == int(air_strike_calls_attack) &&
    int(k_queue_tail) == int(air_ground_calls_queue_tail)
);

constexpr int8_t buffer_number = -1;

struct Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct Row {
    int kind{};
    int argc{};
    Ref a[16]{};
    Ref result{};
    int32_t words[6]{};
    int name{};
};

constexpr int max_rows = 96;
constexpr uint32_t unit_token_base = 0x1000u;
constexpr uint32_t unit_stride = 0x138u;
constexpr uint32_t flag_alive = OA_KINGDOMS_UNIT_ALIVE;
constexpr uint32_t flag_held = 0x1000u;

// Slots of the order store a case uses.
constexpr uint32_t slot_order = 1;
constexpr uint32_t slot_next = 2;
constexpr uint32_t slot_queued = 3;
constexpr uint32_t slot_first_new = 4;

enum Name : int { name_seek = 1, name_formation, name_step, name_evade };

uint32_t unit_token(int index) {
    return unit_token_base + static_cast<uint32_t>(index) * unit_stride;
}

template <typename R>
Ref make_ref(const R& r) {
    return Ref{static_cast<int8_t>(r.buffer), static_cast<int64_t>(r.offset)};
}

constexpr Ref number(int64_t value) {
    return Ref{buffer_number, value};
}

struct World {
    const StrikePoint* weapon_point{};
    KingdomsGame game{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef def{};
    KingdomsWeapon weapons[3]{};
    KingdomsWeapon def_weapons[3]{};
    KingdomsOrder orders[16]{};
    OrderStore store{};
    uint8_t order_in_use[16]{};
    uint8_t goal_bytes[16 * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[16]{};
    GoalStore goals{};
    ScriptKind script{};
    KingdomsPlayer player{};
    OrderQueueEnv env{};
    AirHooks hooks{};
    uint32_t random_state{};
    uint32_t case_flags{};
    uint32_t goal_limit{};
    uint32_t order_limit{};
    uint32_t order_cursor{};

    // What the recording says.
    Row rows[max_rows]{};
    int row_count{};
    int stream[max_rows]{};
    int stream_count{};
    int next_stream{};
    int row_cursor{};
    uint8_t answer_kind{};
    int32_t unit_surge{};
    uint16_t unit_surface{};
    StrikePoint target_pace{};
    int32_t unit_cruise{};
    bool failed{};
    const char* case_name{};
};

World g_world;

Ref ref_of(const World& w, const void* p) {
    if (p == nullptr) {
        return number(0);
    }
    const auto* bytes = static_cast<const uint8_t*>(p);

    struct Range {
        const void* begin;
        size_t size;
        int8_t buffer;
    };

    const Range ranges[] = {
        {&w.units[1], sizeof(KingdomsUnit), b_unit},
        {&w.units[2], sizeof(KingdomsUnit), b_target},
        {&w.units[3], sizeof(KingdomsUnit), b_other},
        {&w.orders[slot_order], sizeof(KingdomsOrder), b_order},
        {&w.orders[slot_next], sizeof(KingdomsOrder), b_next},
    };
    for (const Range& r : ranges) {
        const auto* begin = static_cast<const uint8_t*>(r.begin);
        if (bytes >= begin && bytes < begin + r.size) {
            return Ref{r.buffer, static_cast<int64_t>(bytes - begin)};
        }
    }
    return Ref{-9, 0};
}

Ref unit_ref(const World& w, const KingdomsUnit* unit) {
    return ref_of(w, unit);
}

Ref goal_ref(uint32_t token) {
    return token == 0 ? number(0) : Ref{b_fresh, 0};
}

void complain(World& w, const char* what, int cursor) {
    w.failed = true;
    std::printf("  %s: %s (row %d)\n", w.case_name, what, cursor);
}

/// The next row the routine is expected to make, which must be of `kind`.
const Row* expect(World& w, int kind) {
    static const Row none{};
    if (w.next_stream >= w.stream_count) {
        complain(w, "a call the recording does not have", kind);
        return &none;
    }
    const Row& row = w.rows[w.stream[w.next_stream]];
    if (row.kind != kind) {
        complain(w, "a different call from the recording's", kind);
        return &none;
    }
    ++w.next_stream;
    return &row;
}

bool same(const Ref& want, const Ref& got) {
    if (want.buffer != got.buffer) {
        return false;
    }
    if (want.buffer == buffer_number) {
        return static_cast<uint32_t>(want.offset) == static_cast<uint32_t>(got.offset);
    }
    return want.offset == got.offset;
}

void check_arg(World& w, const Row& row, int index, const Ref& got) {
    if (!same(row.a[index], got)) {
        std::printf(
            "  %s: argument %d of call %d is {%d, %lld}, the recording has {%d, %lld}\n",
            w.case_name,
            index,
            row.kind,
            got.buffer,
            static_cast<long long>(got.offset),
            row.a[index].buffer,
            static_cast<long long>(row.a[index].offset)
        );
        w.failed = true;
    }
}

void check_point(World& w, const Row& row, int first_word, const StrikePoint& p) {
    if (row.words[first_word] != p.x || row.words[first_word + 1] != p.y ||
        row.words[first_word + 2] != p.z) {
        std::printf(
            "  %s: the point of call %d is (%d, %d, %d), the recording has (%d, %d, %d)\n",
            w.case_name,
            row.kind,
            p.x,
            p.y,
            p.z,
            row.words[first_word],
            row.words[first_word + 1],
            row.words[first_word + 2]
        );
        w.failed = true;
    }
}

World& world_of(void* context) {
    return *static_cast<World*>(context);
}

int name_of(const char* text) {
    if (std::strcmp(text, "VTOL_SEEKATTACK") == 0) {
        return name_seek;
    }
    if (std::strcmp(text, "VTOL_Move_Formation") == 0) {
        return name_formation;
    }
    if (std::strcmp(text, "VTOL_StepOut") == 0) {
        return name_step;
    }
    if (std::strcmp(text, "VTOL_EVADE") == 0) {
        return name_evade;
    }
    return 99;
}

// Hooks of the queue.

KingdomsPlayer* on_player(void* context, oa::kingdoms::oa_ref32) {
    return &world_of(context).player;
}

const KingdomsUnitDef* on_unit_definition(void* context, oa::kingdoms::oa_ref32) {
    return &world_of(context).def;
}

const ScriptKind* on_script_at(void* context, uint8_t) {
    return &world_of(context).script;
}

uint8_t on_kind_for_name(void* context, const char* text) {
    World& w = world_of(context);
    const Row* row = expect(w, k_name);
    if (row->name != name_of(text)) {
        std::printf(
            "  %s: the lookup asks for script %d, the recording for %d\n",
            w.case_name,
            name_of(text),
            row->name
        );
        w.failed = true;
    }
    return w.answer_kind;
}

void on_signal(void*, KingdomsUnit&, int32_t) {
}

// Hooks of the air orders.

KingdomsUnit* on_pick_nearby(void* context, KingdomsUnit& unit) {
    World& w = world_of(context);
    const Row* row = expect(w, k_pick);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    switch (row->result.buffer) {
    case b_target:
        return &w.units[2];
    case b_other:
        return &w.units[3];
    default:
        return nullptr;
    }
}

int32_t on_queue_chosen(
    void* context,
    KingdomsUnit& unit,
    KingdomsUnit& other,
    int32_t engage,
    const int32_t* position,
    int32_t counted,
    int32_t force
) {
    World& w = world_of(context);
    const Row* row = expect(w, k_chosen);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, unit_ref(w, &other));
    check_arg(w, *row, 2, number(engage));
    check_arg(w, *row, 3, position == nullptr ? number(0) : Ref{-9, 0});
    check_arg(w, *row, 4, number(counted));
    check_arg(w, *row, 5, number(force));
    return static_cast<int32_t>(row->result.offset);
}

void on_sleep(void* context, KingdomsOrder& order, int32_t ticks) {
    World& w = world_of(context);
    const Row* row = expect(w, k_sleep);
    check_arg(w, *row, 0, ref_of(w, &order));
    check_arg(w, *row, 1, number(ticks));
}

void on_bind(void* context, KingdomsOrder& order, uint32_t goal) {
    World& w = world_of(context);
    const Row* row = expect(w, k_bind);
    check_arg(w, *row, 0, ref_of(w, &order));
    check_arg(w, *row, 1, goal_ref(goal));
}

int32_t on_span(void* context, KingdomsUnit& unit, int32_t mode, int32_t span) {
    World& w = world_of(context);
    const Row* row = expect(w, k_span);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, number(mode));
    check_arg(w, *row, 2, number(span));
    return static_cast<int32_t>(row->result.offset);
}

void on_squad(void* context, KingdomsUnit& unit) {
    World& w = world_of(context);
    const Row* row = expect(w, k_squad);
    check_arg(w, *row, 0, unit_ref(w, &unit));
}

void on_flight(
    void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
) {
    World& w = world_of(context);
    const Row* row = expect(w, k_flight);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, ref_of(w, &order));
    check_arg(w, *row, 2, number(third));
    check_arg(w, *row, 3, number(fourth));
}

uint32_t on_selected_weapon(void* context, KingdomsUnit& unit) {
    World& w = world_of(context);
    const Row* row = expect(w, k_weapon);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    return static_cast<uint32_t>(row->result.offset);
}

void on_set_busy(void* context, KingdomsUnit& unit, uint32_t which) {
    World& w = world_of(context);
    const Row* row = expect(w, k_set_busy);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, number(static_cast<int32_t>(which)));
}

void on_clear_busy(void* context, KingdomsUnit& unit, uint32_t which) {
    World& w = world_of(context);
    const Row* row = expect(w, k_clear_busy);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, number(static_cast<int32_t>(which)));
}

void on_store_aim(void* context, KingdomsUnit& unit, KingdomsUnit* subject, uint32_t slot) {
    World& w = world_of(context);
    const Row* row = expect(w, k_store_aim);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_arg(w, *row, 1, unit_ref(w, subject));
    check_arg(w, *row, 2, number(static_cast<int32_t>(slot)));
}

void on_write_aim(void* context, KingdomsUnit& unit, StrikePoint& point, uint32_t slot) {
    World& w = world_of(context);
    const Row* row = expect(w, k_write_aim);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_point(w, *row, 0, point);
    check_arg(w, *row, 2, number(static_cast<int32_t>(slot)));
    if (w.weapon_point != nullptr) {
        point = *w.weapon_point;
    }
}

void on_aim_ground(void* context, KingdomsUnit& unit, const StrikePoint& point, uint32_t slot) {
    World& w = world_of(context);
    const Row* row = expect(w, k_aim_ground);
    check_arg(w, *row, 0, unit_ref(w, &unit));
    check_point(w, *row, 0, point);
    check_arg(w, *row, 2, number(static_cast<int32_t>(slot)));
}

void on_move_at(void* context, uint8_t* goal, KingdomsOrder& order, const StrikePoint& point) {
    World& w = world_of(context);
    const Row* row = expect(w, k_move_at);
    OA_CHECK(goal >= w.goal_bytes && goal < w.goal_bytes + sizeof w.goal_bytes);
    check_arg(w, *row, 1, ref_of(w, &order));
    check_point(w, *row, 0, point);
}

void on_move_bound(
    void* context, uint8_t*, KingdomsOrder& order, KingdomsUnit* subject, const StrikePoint& point
) {
    World& w = world_of(context);
    const Row* row = expect(w, k_move_bound);
    check_arg(w, *row, 1, ref_of(w, &order));
    check_arg(w, *row, 2, unit_ref(w, subject));
    check_point(w, *row, 0, point);
}

void on_attack(
    void* context, uint8_t*, KingdomsOrder& order, const StrikePoint& point, const StrikePoint& pace
) {
    World& w = world_of(context);
    const Row* row = expect(w, k_attack);
    check_arg(w, *row, 1, ref_of(w, &order));
    check_point(w, *row, 0, point);
    check_point(w, *row, 3, pace);
}

void on_radius(void* context, uint8_t*, int32_t word) {
    World& w = world_of(context);
    const Row* row = expect(w, k_radius);
    check_arg(w, *row, 1, number(word));
}

void on_heading(void* context, uint8_t*, int32_t word) {
    World& w = world_of(context);
    const Row* row = expect(w, k_heading);
    check_arg(w, *row, 1, number(word));
}

void on_height(void* context, uint8_t*, int32_t word) {
    World& w = world_of(context);
    const Row* row = expect(w, k_height);
    check_arg(w, *row, 1, number(word));
}

void on_face(void* context, uint8_t*, int32_t word) {
    World& w = world_of(context);
    Row masked = *expect(w, k_face);
    masked.a[1].offset = static_cast<int64_t>(static_cast<uint16_t>(masked.a[1].offset));
    const Row* row = &masked;
    // The program passes the word sign-extended; the called routine keeps its low half.
    check_arg(w, *row, 1, number(static_cast<int64_t>(static_cast<uint16_t>(word))));
    OA_CHECK(row->kind == k_face);
}

KingdomsUnit* on_unit_from_ref(void* context, uint32_t token) {
    World& w = world_of(context);
    for (int i = 1; i < 4; ++i) {
        if (token == unit_token(i)) {
            return &w.units[i];
        }
    }
    return nullptr;
}

KingdomsOrder* on_order_from_ref(void* context, uint32_t token) {
    World& w = world_of(context);
    return token == slot_next ? &w.orders[slot_next] : nullptr;
}

const KingdomsUnitDef* on_definition_of(void* context, const KingdomsUnit&) {
    return &world_of(context).def;
}

const KingdomsWeapon* on_weapon_from_ref(void* context, uint32_t token) {
    World& w = world_of(context);
    if (token >= 0x10u && token <= 0x12u) {
        return &w.weapons[token - 0x10u];
    }
    if (token >= 0x20u && token <= 0x22u) {
        return &w.def_weapons[token - 0x20u];
    }
    return nullptr;
}

int32_t on_cruise_level(void* context, const KingdomsUnit&) {
    return world_of(context).unit_cruise;
}

AirMotion on_motion_of(void* context, const KingdomsUnit& unit) {
    World& w = world_of(context);
    AirMotion motion{};
    if (&unit == &w.units[1]) {
        motion.surge = w.unit_surge;
        motion.surface = w.unit_surface;
        motion.pace = StrikePoint{0x11111111, 0x22222222, 0x33333333};
    } else {
        motion.surge = 0x44444444;
        motion.surface = 0xffff;
        motion.pace = w.target_pace;
    }
    return motion;
}

void bind_hooks(World& w) {
    w.env = OrderQueueEnv{};
    w.env.game = &w.game;
    w.env.units = w.units;
    w.env.unit_count = 4;
    w.env.unit_defs = &w.def;
    w.env.orders = &w.store;
    w.env.goals = &w.goals;
    w.env.hooks.context = &w;
    w.env.hooks.player_from_ref = on_player;
    w.env.hooks.unit_definition = on_unit_definition;
    w.env.hooks.script_at = on_script_at;
    w.env.hooks.kind_for_name = on_kind_for_name;
    w.env.hooks.signal_effect = on_signal;
    w.hooks = AirHooks{};
    w.hooks.context = &w;
    w.hooks.pick_nearby = on_pick_nearby;
    w.hooks.queue_chosen = on_queue_chosen;
    w.hooks.sleep_order = on_sleep;
    w.hooks.replace_bound = on_bind;
    w.hooks.beyond_span = on_span;
    w.hooks.rewrite_squad = on_squad;
    w.hooks.begin_flight = on_flight;
    w.hooks.selected_weapon = on_selected_weapon;
    w.hooks.set_busy = on_set_busy;
    w.hooks.clear_busy = on_clear_busy;
    w.hooks.store_aim = on_store_aim;
    w.hooks.write_aim = on_write_aim;
    w.hooks.aim_ground = on_aim_ground;
    w.hooks.make_move_at = on_move_at;
    w.hooks.make_move_bound = on_move_bound;
    w.hooks.make_attack_move = on_attack;
    w.hooks.move_radius = on_radius;
    w.hooks.move_heading = on_heading;
    w.hooks.move_height = on_height;
    w.hooks.move_face = on_face;
    w.hooks.unit_from_ref = on_unit_from_ref;
    w.hooks.order_from_ref = on_order_from_ref;
    w.hooks.definition_of = on_definition_of;
    w.hooks.weapon_from_ref = on_weapon_from_ref;
    w.hooks.cruise_level = on_cruise_level;
    w.hooks.motion_of = on_motion_of;
}

uint32_t token_for(const Ref& r) {
    switch (r.buffer) {
    case b_unit:
        return unit_token(1);
    case b_target:
        return unit_token(2);
    case b_other:
        return unit_token(3);
    default:
        return 0;
    }
}

uint32_t weapon_token(const Ref& r) {
    switch (r.buffer) {
    case b_w0:
        return 0x10;
    case b_w1:
        return 0x11;
    case b_w2:
        return 0x12;
    case b_dw0:
        return 0x20;
    case b_dw1:
        return 0x21;
    case b_dw2:
        return 0x22;
    default:
        return 0;
    }
}

template <typename Case>
void load_case(World& w, const Case& c) {
    w.game = KingdomsGame{};
    w.game.unit_array_begin = unit_token_base;
    w.game.unit_array_end = unit_token_base + 4 * unit_stride;
    w.game.unit_def_count = 1;
    w.game.sim_tick = 42;
    w.game.altitude_limit = c.game_altitude;
    w.game.screen_div_x = c.game_div_x;
    w.game.screen_div_y = c.game_div_y;
    std::memset(static_cast<void*>(w.units), 0, sizeof w.units);
    for (int i = 1; i < 4; ++i) {
        w.units[i].seat = 1;
    }
    KingdomsUnit& u = w.units[1];
    u.flags = c.unit_flags;
    u.pos_x = c.unit_pos_x;
    u.pos_y = c.unit_pos_y;
    u.pos_z = c.unit_pos_z;
    u.heading = c.unit_heading;
    u.footprint_x = c.unit_footprint;
    u.stage = c.unit_stage;
    u.speed_limit = c.unit_speed;
    u.motion = c.unit_motion.buffer == b_unit_motion ? 1 : 0;
    u.def = c.unit_def.buffer == b_def ? 1 : 0;
    u.weapons[0].weapon = weapon_token(make_ref(c.unit_weapon_0));
    u.weapons[1].weapon = weapon_token(make_ref(c.unit_weapon_1));
    u.weapons[2].weapon = weapon_token(make_ref(c.unit_weapon_2));
    u.node_list = slot_queued;
    KingdomsUnit& t = w.units[2];
    t.flags = c.target_flags;
    t.activity = c.target_activity;
    t.pos_x = c.target_pos_x;
    t.pos_y = c.target_pos_y;
    t.pos_z = c.target_pos_z;
    t.heading = c.target_heading;
    t.footprint_x = c.target_footprint;
    t.motion = c.target_motion.buffer == b_target_motion ? 1 : 0;
    t.def = 1;
    w.units[3].flags = flag_alive;
    w.def = KingdomsUnitDef{};
    w.def.trait_flags = c.def_trait;
    w.def.road_multiplier = c.def_road;
    w.def.water_multiplier = c.def_water;
    w.def.hover_attack_distance = c.def_hover_distance;
    w.def.hover_attack_altitude = c.def_hover_altitude;
    w.def.air_to_air_distance = c.def_air_distance;
    w.def.weapon_1 = weapon_token(make_ref(c.def_weapon_0));
    w.def.weapon_2 = weapon_token(make_ref(c.def_weapon_1));
    w.def.weapon_3 = weapon_token(make_ref(c.def_weapon_2));
    w.weapons[0] = KingdomsWeapon{};
    w.weapons[0].hover_attack_distance = c.w0_hover_distance;
    w.weapons[0].hover_attack_altitude = c.w0_hover_altitude;
    w.weapons[0].air_to_air_distance = c.w0_air_distance;
    w.weapons[0].flags = c.w0_flags;
    w.weapons[1] = KingdomsWeapon{};
    w.weapons[1].hover_attack_distance = c.w1_hover_distance;
    w.weapons[1].hover_attack_altitude = c.w1_hover_altitude;
    w.weapons[1].air_to_air_distance = c.w1_air_distance;
    w.weapons[1].flags = c.w1_flags;
    w.weapons[2] = KingdomsWeapon{};
    w.weapons[2].hover_attack_distance = c.w2_hover_distance;
    w.weapons[2].hover_attack_altitude = c.w2_hover_altitude;
    w.weapons[2].air_to_air_distance = c.w2_air_distance;
    w.weapons[2].flags = c.w2_flags;
    w.def_weapons[0] = KingdomsWeapon{};
    w.def_weapons[0].hover_attack_distance = c.dw0_hover_distance;
    w.def_weapons[0].hover_attack_altitude = c.dw0_hover_altitude;
    w.def_weapons[0].air_to_air_distance = c.dw0_air_distance;
    w.def_weapons[0].flags = c.dw0_flags;
    w.def_weapons[1] = KingdomsWeapon{};
    w.def_weapons[1].hover_attack_distance = c.dw1_hover_distance;
    w.def_weapons[1].hover_attack_altitude = c.dw1_hover_altitude;
    w.def_weapons[1].air_to_air_distance = c.dw1_air_distance;
    w.def_weapons[1].flags = c.dw1_flags;
    w.def_weapons[2] = KingdomsWeapon{};
    w.def_weapons[2].hover_attack_distance = c.dw2_hover_distance;
    w.def_weapons[2].hover_attack_altitude = c.dw2_hover_altitude;
    w.def_weapons[2].air_to_air_distance = c.dw2_air_distance;
    w.def_weapons[2].flags = c.dw2_flags;
    for (KingdomsOrder& o : w.orders) {
        o = KingdomsOrder{};
    }
    KingdomsOrder& order = w.orders[slot_order];
    order.state = c.order_state;
    order.pieces = c.order_pieces;
    order.target = token_for(make_ref(c.order_target));
    order.pos_x = c.order_pos_x;
    order.pos_y = c.order_pos_y;
    order.pos_z = c.order_pos_z;
    order.mark_x = c.order_mark_x;
    order.mark_z = c.order_mark_z;
    order.count = c.order_count;
    order.extra = c.order_extra;
    order.limit = c.order_limit;
    order.marks = c.order_marks;
    order.next = c.order_next.buffer == b_next ? slot_next : 0;
    w.orders[slot_next].marks = c.next_marks;
    w.orders[slot_queued].kind = 9;
    std::memset(w.order_in_use, 0, sizeof w.order_in_use);
    w.order_in_use[slot_order] = 1;
    w.order_in_use[slot_next] = 1;
    w.order_in_use[slot_queued] = 1;
    w.store = OrderStore{};
    w.store.orders = w.orders;
    w.store.in_use = w.order_in_use;
    w.store.capacity = w.order_limit != 0 ? w.order_limit : 16;
    w.store.cursor = w.order_cursor != 0 ? w.order_cursor : slot_queued;
    std::memset(w.goal_bytes, 0, sizeof w.goal_bytes);
    std::memset(w.goal_in_use, 0, sizeof w.goal_in_use);
    w.goals = GoalStore{};
    w.goals.bytes = w.goal_bytes;
    w.goals.in_use = w.goal_in_use;
    w.goals.slot_count = w.goal_limit != 0 ? w.goal_limit : 16;
    w.script = ScriptKind{};
    w.script.marks = 0x200u;
    w.player = KingdomsPlayer{};
    w.player.occupied = 1;
    w.player.status = 1;
    w.answer_kind = c.answers_kind;
    w.unit_surge = c.unit_motion_surge;
    w.unit_surface = c.unit_motion_surface;
    w.target_pace =
        StrikePoint{c.target_motion_pace_x, c.target_motion_pace_y, c.target_motion_pace_z};
    w.unit_cruise = c.unit_cruise;
    w.random_state = c.answers_seed;
    bind_hooks(w);
}

struct Queue {
    uint32_t slots[16]{};
    int count{};

    void head(uint32_t slot) {
        for (int i = count; i > 0; --i) {
            slots[i] = slots[i - 1];
        }
        slots[0] = slot;
        ++count;
    }

    void tail(uint32_t slot) { slots[count++] = slot; }
};

struct NewSlot {
    uint32_t slot{};
    uint8_t kind{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    Ref position{};
    Ref link{};
    int32_t spans[6]{};
    bool chosen{};
};

/// The recording's calls to the order queue, followed on the order store: which slots were built and in what state,
/// and the unit's queue afterwards.
/// A check of the queue and the stores, named in the case's failure.
void queue_check(World& w, bool ok, const char* what) {
    if (!ok) {
        std::printf("  %s: %s\n", w.case_name, what);
        w.failed = true;
    }
}

void check_queue(World& w, const KingdomsUnit& before_unit) {
    Queue expected;
    expected.tail(slot_queued);
    NewSlot made[8];
    int made_count = 0;
    uint32_t next_slot = slot_first_new;
    uint32_t last = 0;
    uint32_t goals_made = 0;
    for (int i = 0; i < w.row_count; ++i) {
        const Row& row = w.rows[i];
        switch (row.kind) {
        case k_ctor: {
            NewSlot& s = made[made_count++];
            s = NewSlot{};
            s.slot = next_slot++;
            last = s.slot;
            s.kind = w.answer_kind;
            s.link = row.a[2];
            s.position = row.a[3];
            s.count = static_cast<int32_t>(row.a[4].offset);
            s.extra = static_cast<int32_t>(row.a[5].offset);
            s.limit = static_cast<int32_t>(row.a[6].offset);
            for (int k = 0; k < 6; ++k) {
                s.spans[k] = static_cast<int32_t>(row.a[7 + k].offset);
            }
            break;
        }
        case k_destroy:
            for (int k = 0; k < made_count; ++k) {
                if (made[k].slot == last) {
                    made[k].kind = 0;
                }
            }
            break;
        case k_queue_head:
            expected.head(last);
            break;
        case k_queue_tail:
            expected.tail(last);
            break;
        case k_move_at:
        case k_move_bound:
        case k_attack:
            ++goals_made;
            break;
        default:
            break;
        }
    }
    queue_check(w, w.store.cursor == next_slot - 1, "w.store.cursor == next_slot - 1");
    uint32_t goals_held = 0;
    for (uint32_t i = 0; i < w.goals.slot_count; ++i) {
        goals_held += w.goal_in_use[i] != 0 ? 1u : 0u;
    }
    queue_check(w, goals_held == goals_made, "goals_held == goals_made");
    for (int k = 0; k < made_count; ++k) {
        const NewSlot& s = made[k];
        const KingdomsOrder& o = w.orders[s.slot];
        queue_check(
            w,
            w.order_in_use[s.slot] == (s.kind != 0 ? 1 : 0),
            "the slot is held while the order lives"
        );
        queue_check(w, o.kind == s.kind, "o.kind == s.kind");
        if (o.kind != s.kind) {
            std::printf(
                "    slot %u kind %u, expected %u (chosen %d)\n",
                s.slot,
                o.kind,
                s.kind,
                s.chosen ? 1 : 0
            );
        }
        queue_check(w, o.count == s.count, "o.count == s.count");
        queue_check(w, o.extra == s.extra, "o.extra == s.extra");
        queue_check(w, o.limit == s.limit, "o.limit == s.limit");
        queue_check(
            w,
            o.span_a == s.spans[0] && o.span_b == s.spans[1] && o.span_c == s.spans[2] &&
                o.span_d == s.spans[3] && o.span_e == s.spans[4] && o.span_f == s.spans[5],
            "the six span words are the recording's"
        );
        int32_t at[3] = {0, 0, 0};
        if (s.position.buffer == b_unit) {
            at[0] = w.units[1].pos_x;
            at[1] = w.units[1].pos_y;
            at[2] = w.units[1].pos_z;
        } else if (s.position.buffer == b_order) {
            at[0] = w.orders[slot_order].pos_x;
            at[1] = w.orders[slot_order].pos_y;
            at[2] = w.orders[slot_order].pos_z;
        }
        queue_check(
            w,
            o.pos_x == at[0] && o.pos_y == at[1] && o.pos_z == at[2],
            "o.pos_x == at[0] && o.pos_y == at[1] && o.pos_z == at[2]"
        );
        const uint32_t link = token_for(s.link);
        const int link_index = s.link.buffer == b_target ? 2 : 3;
        const uint32_t link_flags = w.units[link_index].flags;
        const bool linked =
            link != 0 && (link_flags & flag_alive) != 0 && (link_flags & flag_held) == 0;
        queue_check(
            w, o.target == (linked && s.kind != 0 ? link : 0u), "o.target == (linked ? link : 0u)"
        );
        if (s.kind != 0) {
            queue_check(w, o.bound == unit_token(1), "o.bound == unit_token(1)");
        }
    }
    uint32_t cursor = w.units[1].node_list;
    for (int i = 0; i < expected.count; ++i) {
        queue_check(w, cursor == expected.slots[i], "cursor == expected.slots[i]");
        cursor = w.orders[cursor].next;
    }
    queue_check(w, cursor == 0, "cursor == 0");
    queue_check(
        w,
        w.units[1].flagged_node_list == before_unit.flagged_node_list,
        "w.units[1].flagged_node_list == before_unit.flagged_node_list"
    );
}

enum Routine { strike, ground };

template <typename Case, typename Call, typename Change, typename Extra>
bool run_case(
    World& w,
    int routine,
    const Case& c,
    const Call* calls,
    const Change* changes,
    const Extra* extras,
    const StrikePoint* weapon_point = nullptr
) {
    load_case(w, c);
    w.weapon_point = weapon_point;
    w.case_name = c.name;
    w.case_flags = c.flags;
    w.failed = false;
    w.row_count = static_cast<int>(c.call_count);
    w.stream_count = 0;
    w.next_stream = 0;
    OA_CHECK(w.row_count <= max_rows);
    for (int i = 0; i < w.row_count; ++i) {
        const Call& call = calls[c.first_call + static_cast<uint32_t>(i)];
        const Extra& extra = extras[c.first_call + static_cast<uint32_t>(i)];
        Row& row = w.rows[i];
        row = Row{};
        row.kind = static_cast<int>(call.called);
        row.argc = call.argument_count;
        for (int k = 0; k < call.argument_count && k < 16; ++k) {
            row.a[k] = make_ref(call.arguments[k]);
        }
        row.result = make_ref(call.result);
        for (int k = 0; k < 6; ++k) {
            row.words[k] = extra.words[k];
        }
        row.name = extra.name;
        switch (row.kind) {
        case k_alloc:
        case k_free:
        case k_ctor:
        case k_destroy:
        case k_queue_head:
        case k_queue_tail:
            break;
        default:
            w.stream[w.stream_count++] = i;
            break;
        }
    }
    uint8_t order_before[sizeof(KingdomsOrder)];
    std::memcpy(order_before, &w.orders[slot_order], sizeof order_before);
    const KingdomsUnit unit_before = w.units[1];
    const KingdomsUnit target_before = w.units[2];
    const KingdomsUnit other_before = w.units[3];
    const int32_t got =
        routine == strike
            ? orders::sim_order_air_strike(
                  w.units[1], w.orders[slot_order], c.flags, w.random_state, w.env, w.hooks
              )
            : orders::sim_order_air_to_ground(
                  w.units[1], w.orders[slot_order], c.flags, w.random_state, w.env, w.hooks
              );
    if (got != c.result) {
        std::printf("  %s: returns %d, the recording %d\n", c.name, got, c.result);
        w.failed = true;
    }
    const uint32_t seed_before = c.answers_seed;
    const uint32_t seed_after =
        (c.seed_0_written ? c.seed_0_after : (seed_before & 0xffu)) |
        ((c.seed_1_written ? c.seed_1_after : ((seed_before >> 8) & 0xffu)) << 8) |
        ((c.seed_2_written ? c.seed_2_after : ((seed_before >> 16) & 0xffu)) << 16) |
        ((c.seed_3_written ? c.seed_3_after : ((seed_before >> 24) & 0xffu)) << 24);
    if (w.random_state != seed_after) {
        std::printf(
            "  %s: generator state %u, the recording %u\n", c.name, w.random_state, seed_after
        );
        w.failed = true;
    }
    for (uint32_t k = 0; k < c.change_count; ++k) {
        const Change& change = changes[c.first_change + k];
        if (change.buffer == b_order) {
            order_before[change.offset] = change.value;
        } else if (change.buffer != b_fresh) {
            std::printf("  %s: the recording changes buffer %d\n", c.name, change.buffer);
            w.failed = true;
        }
    }
    if (std::memcmp(order_before, &w.orders[slot_order], sizeof order_before) != 0) {
        std::printf("  %s: the order's bytes differ from the recording's\n", c.name);
        w.failed = true;
    }
    if (w.next_stream != w.stream_count) {
        std::printf(
            "  %s: %d of the recording's %d calls were not made\n",
            c.name,
            w.stream_count - w.next_stream,
            w.stream_count
        );
        w.failed = true;
    }
    KingdomsUnit unit_after = w.units[1];
    unit_after.node_list = unit_before.node_list;
    KingdomsUnit target_after = w.units[2];
    target_after.callback_list = target_before.callback_list;
    KingdomsUnit other_after = w.units[3];
    other_after.callback_list = other_before.callback_list;
    if (std::memcmp(&unit_after, &unit_before, sizeof unit_before) != 0 ||
        std::memcmp(&target_after, &target_before, sizeof target_before) != 0 ||
        std::memcmp(&other_after, &other_before, sizeof other_before) != 0) {
        std::printf("  %s: a unit was written\n", c.name);
        w.failed = true;
    }
    check_queue(w, unit_before);
    if (w.failed) {
        OA_CHECK(!"a recorded case differs");
    }
    return !w.failed;
}

const char* g_current_case = "";

#ifndef _WIN32
void on_abort(int) {
    const char text[] = "the program ended in case ";
    (void)!write(STDERR_FILENO, text, sizeof text - 1);
    (void)!write(STDERR_FILENO, g_current_case, std::strlen(g_current_case));
    (void)!write(STDERR_FILENO, "\n", 1);
    std::signal(SIGABRT, SIG_DFL);
    std::raise(SIGABRT);
}
#endif

template <typename Case, typename Call, typename Change, typename Extra>
void run_all(
    const char* label,
    int routine,
    const Case* cases,
    size_t count,
    const Call* calls,
    const Change* changes,
    const Extra* extras,
    const StrikePoint* weapon_point = nullptr
) {
    std::printf("%s: %zu recorded cases\n", label, count);
    size_t bad = 0;
    for (size_t i = 0; i < count; ++i) {
        g_current_case = cases[i].name;
        if (!run_case(g_world, routine, cases[i], calls, changes, extras, weapon_point)) {
            ++bad;
        }
    }
    OA_CHECK(bad == 0);
}

void test_bearing() {
    std::printf("bearing cases: %zu\n", sizeof vtol_bearing_cases / sizeof vtol_bearing_cases[0]);
    for (const VtolBearingCase& c : vtol_bearing_cases) {
        KingdomsUnit first{};
        KingdomsUnit second{};
        first.pos_x = c.unit_pos_x;
        first.pos_z = c.unit_pos_z;
        second.pos_x = c.target_pos_x;
        second.pos_z = c.target_pos_z;
        second.heading = c.target_heading;
        first.heading = static_cast<uint16_t>(~c.target_heading);
        OA_CHECK(orders::sim_vtol_bearing_ahead(first, second, c.offset) == c.result);
    }
}

template <typename Case>
const Case& named(const Case* cases, size_t count, const char* name) {
    for (size_t i = 0; i < count; ++i) {
        if (std::strcmp(cases[i].name, name) == 0) {
            return cases[i];
        }
    }
    std::printf("  no recorded case named %s\n", name);
    OA_CHECK(!"a named case exists");
    return cases[0];
}

constexpr size_t strike_count = sizeof air_strike_cases / sizeof air_strike_cases[0];
constexpr size_t ground_count = sizeof air_ground_cases / sizeof air_ground_cases[0];

int run_strike() {
    return orders::sim_order_air_strike(
        g_world.units[1],
        g_world.orders[slot_order],
        g_world.case_flags,
        g_world.random_state,
        g_world.env,
        g_world.hooks
    );
}

int run_ground() {
    return orders::sim_order_air_to_ground(
        g_world.units[1],
        g_world.orders[slot_order],
        g_world.case_flags,
        g_world.random_state,
        g_world.env,
        g_world.hooks
    );
}

void call_unset_sleep() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends state0"));
    g_world.case_flags = 0;
    g_world.hooks.sleep_order = nullptr;
    (void)run_strike();
}

void call_unset_flight() {
    load_case(g_world, named(air_ground_cases, ground_count, "ground ends state0"));
    g_world.case_flags = 0;
    g_world.hooks.begin_flight = nullptr;
    (void)run_ground();
}

void call_full_orders() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends seek"));
    g_world.case_flags = 0;
    g_world.store.capacity = slot_first_new;
    (void)run_strike();
}

void call_full_goals() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends cruise"));
    g_world.case_flags = 0;
    g_world.goals.slot_count = 0;
    (void)run_strike();
}

void call_full_goals_ground() {
    load_case(g_world, named(air_ground_cases, ground_count, "ground ends cruise"));
    g_world.case_flags = 0;
    g_world.goals.slot_count = 0;
    (void)run_ground();
}

void call_missing_target() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends state2"));
    g_world.case_flags = 0;
    g_world.orders[slot_order].target = 0;
    g_world.orders[slot_order].marks = 0;
    (void)run_strike();
}

void call_missing_script() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends seek"));
    g_world.case_flags = 0;
    g_world.env.hooks.kind_for_name = nullptr;
    (void)run_strike();
}

/// The stores are exactly large enough for one goal and for one order: the call succeeds.
void test_exact_stores() {
    g_world.goal_limit = 1;
    OA_CHECK(run_case(
        g_world,
        strike,
        named(air_strike_cases, strike_count, "strike ends cruise"),
        air_strike_calls,
        air_strike_changes,
        air_strike_call_extras
    ));
    OA_CHECK(run_case(
        g_world,
        ground,
        named(air_ground_cases, ground_count, "ground ends cruise"),
        air_ground_calls,
        air_ground_changes,
        air_ground_call_extras
    ));
    g_world.goal_limit = 0;
    g_world.order_limit = slot_first_new + 1;
    OA_CHECK(run_case(
        g_world,
        strike,
        named(air_strike_cases, strike_count, "strike ends seek"),
        air_strike_calls,
        air_strike_changes,
        air_strike_call_extras
    ));
    // the only free slot is the one handed out last: the search ends on it
    g_world.order_cursor = slot_first_new;
    OA_CHECK(run_case(
        g_world,
        strike,
        named(air_strike_cases, strike_count, "strike ends seek"),
        air_strike_calls,
        air_strike_changes,
        air_strike_call_extras
    ));
    g_world.order_cursor = 0;
    g_world.order_limit = 0;
}

void call_no_game() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends cruise"));
    g_world.case_flags = 0;
    g_world.env.game = nullptr;
    (void)run_strike();
}

void call_no_order_store() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends seek"));
    g_world.case_flags = 0;
    g_world.env.orders = nullptr;
    (void)run_strike();
}

void call_no_goal_bytes() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends cruise"));
    g_world.case_flags = 0;
    g_world.goals.bytes = nullptr;
    (void)run_strike();
}

void call_no_goal_marks() {
    load_case(g_world, named(air_strike_cases, strike_count, "strike ends cruise"));
    g_world.case_flags = 0;
    g_world.goals.in_use = nullptr;
    (void)run_strike();
}

void test_ends() {
    oa::test::expect_not_implemented("sleep_order", call_unset_sleep);
    oa::test::expect_not_implemented("begin_flight", call_unset_flight);
    oa::test::expect_abort("list full: order\n", call_full_orders);
    oa::test::expect_abort("list full: goal\n", call_full_goals);
    oa::test::expect_abort("list full: goal\n", call_full_goals_ground);
    oa::test::expect_not_implemented("unit", call_missing_target);
    oa::test::expect_not_implemented("kind_for_name", call_missing_script);
    oa::test::expect_not_implemented("game", call_no_game);
    oa::test::expect_abort("list full: order\n", call_no_order_store);
    oa::test::expect_abort("list full: goal\n", call_no_goal_bytes);
    oa::test::expect_abort("list full: goal\n", call_no_goal_marks);
}

} // namespace

int main() {
    std::printf("air strike orders\n");
#ifndef _WIN32
    std::signal(SIGABRT, on_abort);
#endif
    test_bearing();
    run_all(
        "air strike",
        strike,
        air_strike_cases,
        sizeof air_strike_cases / sizeof air_strike_cases[0],
        air_strike_calls,
        air_strike_changes,
        air_strike_call_extras
    );
    run_all(
        "air to ground",
        ground,
        air_ground_cases,
        sizeof air_ground_cases / sizeof air_ground_cases[0],
        air_ground_calls,
        air_ground_changes,
        air_ground_call_extras
    );

    // The same weapon point output supplied to both reference routines during recording.
    constexpr StrikePoint retarget{100 << 16, 64 << 16, 150 << 16};
    run_all(
        "hover with updated aim",
        ground,
        hover_retarget_cases,
        sizeof hover_retarget_cases / sizeof hover_retarget_cases[0],
        hover_retarget_calls,
        hover_retarget_changes,
        hover_retarget_call_extras,
        &retarget
    );
    run_all(
        "strike with updated aim",
        strike,
        strike_retarget_cases,
        sizeof strike_retarget_cases / sizeof strike_retarget_cases[0],
        strike_retarget_calls,
        strike_retarget_changes,
        strike_retarget_call_extras,
        &retarget
    );
    test_exact_stores();
    test_ends();
    return oa::test::check_exit_status();
}

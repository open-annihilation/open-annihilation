// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.
//
// Two blocks of cases come first. Each case holds the memory a routine of the
// game was given, what it answered and every call it made to another routine,
// as the game computed them. The tests below build the engine's records from
// a case, run the engine's routine, and compare the result and the calls.
//
// The plain-unit searches, plot, feature and build checks run directly.
// The repair and load hooks replay the recorded answers and check both units.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::feature_flight_mark;
using oa::kingdoms::sim::orders::feature_low_byte_mark;
using oa::kingdoms::sim::orders::feature_wide_mark;
using oa::kingdoms::sim::orders::IssueTables;
using oa::kingdoms::sim::orders::OrderCommandHooks;
using oa::kingdoms::sim::orders::OrderCommandWorld;
using oa::kingdoms::sim::orders::OrderPoint;
using oa::kingdoms::sim::orders::order_command_allowed_without_target;
using oa::kingdoms::sim::orders::order_commands_not_implemented;
using oa::kingdoms::sim::orders::selection_has_reclaim_or_animate;
using oa::kingdoms::sim::orders::selection_has_weapon;
using oa::kingdoms::sim::orders::selection_is_single_transport;
using oa::kingdoms::sim::orders::sim_resolve_order_command;

namespace {

// clang-format off
// Reference cases, generated: set gkwwsnrpjj, 5 cases. Do not edit by hand.
enum AllowedBuffer : int8_t { allowed_game, allowed_command_object, allowed_command_inner, allowed_units, allowed_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllowedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AllowedCase {
    const char* name{};
    uint32_t command{};
    uint8_t game_local_seat{};
    uint8_t game_periodic_seat{};
    AllowedRef game_unit_array_begin{};
    AllowedRef game_unit_array_end{};
    uint32_t game_command_flags{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    AllowedRef game_feature_defs{};
    AllowedRef game_sight_grid{};
    uint8_t game_sea_level{};
    AllowedRef game_seat0_units_begin{};
    AllowedRef game_seat0_units_end{};
    AllowedRef game_seat3_units_begin{};
    AllowedRef game_seat3_units_end{};
    AllowedRef command_object_inner{};
    uint8_t command_inner_plain{};
    uint32_t units_u1_motion{};
    AllowedRef units_u1_weapon0{};
    AllowedRef units_u1_weapon1{};
    AllowedRef units_u1_weapon2{};
    AllowedRef units_u1_def{};
    AllowedRef units_u1_seat{};
    /// Bit pattern.
    uint32_t units_u1_mana_current{};
    /// Bit pattern.
    uint32_t units_u1_build_remaining{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type_index{};
    uint32_t units_u2_motion{};
    int32_t units_u2_pos_y{};
    AllowedRef units_u2_carrier{};
    AllowedRef units_u2_def{};
    AllowedRef units_u2_seat{};
    uint8_t units_u2_seat_byte{};
    uint32_t units_u2_occupy_follow{};
    /// Bit pattern.
    uint32_t units_u2_build_remaining{};
    int16_t units_u2_health{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    AllowedRef units_u3_def{};
    uint32_t units_u3_flags{};
    AllowedRef units_u4_def{};
    uint32_t units_u4_flags{};
    AllowedRef units_u5_def{};
    uint32_t units_u5_flags{};
    AllowedRef units_u6_def{};
    uint32_t units_u6_flags{};
    AllowedRef defs_d1_no_target{};
    uint32_t defs_d1_build_list_a{};
    uint32_t defs_d1_build_list_b{};
    int32_t defs_d1_extent{};
    int16_t defs_d1_max_water_depth{};
    int16_t defs_d1_min_water_depth{};
    uint32_t defs_d1_max_damage{};
    uint16_t defs_d1_transport_size{};
    uint16_t defs_d1_transport_capacity{};
    uint16_t defs_d1_transport_size_capacity{};
    uint16_t defs_d1_transported_size{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_special{};
    AllowedRef defs_d2_no_target{};
    uint32_t defs_d2_build_list_a{};
    uint32_t defs_d2_build_list_b{};
    int32_t defs_d2_extent{};
    int16_t defs_d2_max_water_depth{};
    int16_t defs_d2_min_water_depth{};
    uint32_t defs_d2_max_damage{};
    uint16_t defs_d2_transport_size{};
    uint16_t defs_d2_transport_capacity{};
    uint16_t defs_d2_transport_size_capacity{};
    uint16_t defs_d2_transported_size{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_special{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d4_cap{};
    uint32_t defs_d5_cap{};
    AllowedRef game_pointer{};
    AllowedRef object_pointer{};
    int32_t result{};
    /// Index into allowed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AllowedCase allowed_cases[] = {
    {"command 1: reclaim search", 1u, 0u, 0u, {allowed_units, 0}, {allowed_units, 2184}, 24u, 4, 2, 8, {-1, 0}, {-1, 0}, 0u, {allowed_units, 1248}, {allowed_units, 1872}, {allowed_units, 1248}, {allowed_units, 936}, {allowed_command_inner, 0}, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {allowed_defs, 676}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {allowed_defs, 1352}, {-1, 0}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {allowed_defs, 2028}, 0u, {allowed_defs, 2704}, 16777232u, {allowed_defs, 3380}, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 2048u, 512u, {allowed_game, 0}, {allowed_command_object, 0}, 1, 0, 2},
    {"command 1: nothing found", 1u, 0u, 0u, {allowed_units, 0}, {allowed_units, 2184}, 24u, 4, 2, 8, {-1, 0}, {-1, 0}, 0u, {allowed_units, 1248}, {allowed_units, 1872}, {allowed_units, 1248}, {allowed_units, 936}, {allowed_command_inner, 0}, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {allowed_defs, 676}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {allowed_defs, 1352}, {-1, 0}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {allowed_defs, 2028}, 0u, {allowed_defs, 2704}, 0u, {allowed_defs, 3380}, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 2048u, 512u, {allowed_game, 0}, {allowed_command_object, 0}, 0, 2, 3},
    {"command 1: bit 1 and the second flag", 1u, 0u, 0u, {allowed_units, 0}, {allowed_units, 2184}, 17u, 4, 2, 8, {-1, 0}, {-1, 0}, 0u, {allowed_units, 1248}, {allowed_units, 1872}, {allowed_units, 1248}, {allowed_units, 936}, {allowed_command_inner, 0}, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {allowed_defs, 676}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {allowed_defs, 1352}, {-1, 0}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {allowed_defs, 2028}, 16777232u, {allowed_defs, 2704}, 16777232u, {allowed_defs, 3380}, 16777232u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 2048u, 512u, {allowed_game, 0}, {allowed_command_object, 0}, 0, 5, 0},
    {"command 1: first flag and bit 1", 1u, 0u, 0u, {allowed_units, 0}, {allowed_units, 2184}, 9u, 4, 2, 8, {-1, 0}, {-1, 0}, 0u, {allowed_units, 1248}, {allowed_units, 1872}, {allowed_units, 1248}, {allowed_units, 936}, {allowed_command_inner, 0}, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {allowed_defs, 676}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {allowed_defs, 1352}, {-1, 0}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {allowed_defs, 2028}, 16777232u, {allowed_defs, 2704}, 16777232u, {allowed_defs, 3380}, 16777232u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 2048u, 512u, {allowed_game, 0}, {allowed_command_object, 0}, 0, 5, 0},
    {"command 12: reclaim search", 12u, 0u, 0u, {allowed_units, 0}, {allowed_units, 2184}, 0u, 4, 2, 8, {-1, 0}, {-1, 0}, 0u, {allowed_units, 1248}, {allowed_units, 1872}, {allowed_units, 1248}, {allowed_units, 936}, {allowed_command_inner, 0}, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {allowed_defs, 676}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {allowed_defs, 1352}, {-1, 0}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {allowed_defs, 2028}, 0u, {allowed_defs, 2704}, 16777232u, {allowed_defs, 3380}, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 2048u, 512u, {allowed_game, 0}, {allowed_command_object, 0}, 1, 5, 1},
};
enum AllowedCalled : uint8_t { allowed_calls_plain_attack, allowed_calls_plain_reclaim, allowed_calls_plain_load };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllowedCall {
    AllowedCalled called{};
    uint8_t argument_count{};
    AllowedRef arguments[1]{};
    AllowedRef result{};
};
inline constexpr AllowedCall allowed_calls[] = {
    {allowed_calls_plain_attack, 0, {}, {-1, 0}},
    {allowed_calls_plain_reclaim, 0, {}, {-1, 1}},
    {allowed_calls_plain_attack, 0, {}, {-1, 0}},
    {allowed_calls_plain_reclaim, 0, {}, {-1, 0}},
    {allowed_calls_plain_load, 1, {{-1, 1}}, {-1, 0}},
    {allowed_calls_plain_reclaim, 0, {}, {-1, 1}},
};
// End of reference cases gkwwsnrpjj.
// clang-format on

// clang-format off
// Reference cases, generated: set qytsmjwxms, 57 cases. Do not edit by hand.
enum ResolveBuffer : int8_t { resolve_game, resolve_command_object, resolve_command_inner, resolve_units, resolve_defs, resolve_players, resolve_weapons, resolve_behaviors, resolve_behavior_table, resolve_point, resolve_sight, resolve_type_bits, resolve_plots, resolve_feature_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResolveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResolveCase {
    const char* name{};
    uint32_t command{};
    ResolveRef unit{};
    ResolveRef target{};
    ResolveRef point_arg{};
    uint8_t game_local_seat{};
    uint8_t game_periodic_seat{};
    ResolveRef game_unit_array_begin{};
    ResolveRef game_unit_array_end{};
    uint32_t game_command_flags{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    ResolveRef game_feature_defs{};
    ResolveRef game_sight_grid{};
    uint8_t game_sea_level{};
    ResolveRef game_seat0_units_begin{};
    ResolveRef game_seat0_units_end{};
    ResolveRef game_seat3_units_begin{};
    ResolveRef game_seat3_units_end{};
    ResolveRef command_object_inner{};
    uint8_t command_inner_plain{};
    uint32_t units_u1_motion{};
    ResolveRef units_u1_weapon0{};
    ResolveRef units_u1_weapon1{};
    ResolveRef units_u1_weapon2{};
    ResolveRef units_u1_def{};
    ResolveRef units_u1_seat{};
    /// Bit pattern.
    uint32_t units_u1_mana_current{};
    /// Bit pattern.
    uint32_t units_u1_build_remaining{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type_index{};
    uint32_t units_u2_motion{};
    int32_t units_u2_pos_y{};
    ResolveRef units_u2_carrier{};
    ResolveRef units_u2_def{};
    ResolveRef units_u2_seat{};
    uint8_t units_u2_seat_byte{};
    uint32_t units_u2_occupy_follow{};
    /// Bit pattern.
    uint32_t units_u2_build_remaining{};
    int16_t units_u2_health{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    ResolveRef units_u3_def{};
    uint32_t units_u3_flags{};
    ResolveRef units_u4_def{};
    uint32_t units_u4_flags{};
    ResolveRef units_u5_def{};
    uint32_t units_u5_flags{};
    ResolveRef units_u6_def{};
    uint32_t units_u6_flags{};
    ResolveRef defs_d1_no_target{};
    uint32_t defs_d1_build_list_a{};
    uint32_t defs_d1_build_list_b{};
    int32_t defs_d1_extent{};
    int16_t defs_d1_max_water_depth{};
    int16_t defs_d1_min_water_depth{};
    uint32_t defs_d1_max_damage{};
    uint16_t defs_d1_transport_size{};
    uint16_t defs_d1_transport_capacity{};
    uint16_t defs_d1_transport_size_capacity{};
    uint16_t defs_d1_transported_size{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_special{};
    ResolveRef defs_d2_no_target{};
    uint32_t defs_d2_build_list_a{};
    uint32_t defs_d2_build_list_b{};
    int32_t defs_d2_extent{};
    int16_t defs_d2_max_water_depth{};
    int16_t defs_d2_min_water_depth{};
    uint32_t defs_d2_max_damage{};
    uint16_t defs_d2_transport_size{};
    uint16_t defs_d2_transport_capacity{};
    uint16_t defs_d2_transport_size_capacity{};
    uint16_t defs_d2_transported_size{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_special{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d4_cap{};
    uint32_t defs_d5_cap{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_los_pitch{};
    uint32_t players_p1_los_rows{};
    uint8_t players_p1_units_live{};
    uint8_t players_p1_status{};
    uint8_t players_p1_index{};
    uint32_t players_p2_occupied{};
    uint32_t players_p2_los_pitch{};
    uint32_t players_p2_los_rows{};
    uint8_t players_p2_units_live{};
    uint8_t players_p2_status{};
    uint8_t players_p2_index{};
    uint8_t players_p1_allied[11]{};
    uint8_t players_p2_allied[11]{};
    ResolveRef weapons_w1_behavior{};
    uint32_t weapons_w1_flags{};
    /// Bit pattern.
    uint32_t weapons_w1_mana_per_shot{};
    ResolveRef weapons_w2_behavior{};
    uint32_t weapons_w2_flags{};
    /// Bit pattern.
    uint32_t weapons_w2_mana_per_shot{};
    ResolveRef weapons_w3_behavior{};
    uint32_t weapons_w3_flags{};
    /// Bit pattern.
    uint32_t weapons_w3_mana_per_shot{};
    ResolveRef behaviors_b0_table{};
    ResolveRef behaviors_b1_table{};
    ResolveRef behaviors_b2_table{};
    ResolveRef behaviors_b3_table{};
    uint32_t behavior_table_ground{};
    uint32_t behavior_table_stone{};
    uint32_t behavior_table_freeze{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t sight_words[64]{};
    uint32_t type_bits_words[16]{};
    uint16_t plots_c0_feature{};
    uint8_t plots_c0_back_z{};
    uint8_t plots_c0_back_x{};
    uint16_t plots_c0_marks{};
    uint16_t plots_c1_feature{};
    uint8_t plots_c1_back_z{};
    uint8_t plots_c1_back_x{};
    uint16_t plots_c1_marks{};
    uint16_t plots_c2_feature{};
    uint8_t plots_c2_back_z{};
    uint8_t plots_c2_back_x{};
    uint16_t plots_c2_marks{};
    uint16_t plots_c3_feature{};
    uint8_t plots_c3_back_z{};
    uint8_t plots_c3_back_x{};
    uint16_t plots_c3_marks{};
    uint16_t plots_c4_feature{};
    uint8_t plots_c4_back_z{};
    uint8_t plots_c4_back_x{};
    uint16_t plots_c4_marks{};
    uint16_t plots_c5_feature{};
    uint8_t plots_c5_back_z{};
    uint8_t plots_c5_back_x{};
    uint16_t plots_c5_marks{};
    uint16_t plots_c6_feature{};
    uint8_t plots_c6_back_z{};
    uint8_t plots_c6_back_x{};
    uint16_t plots_c6_marks{};
    uint16_t plots_c7_feature{};
    uint8_t plots_c7_back_z{};
    uint8_t plots_c7_back_x{};
    uint16_t plots_c7_marks{};
    uint32_t feature_defs_f0_flags{};
    uint32_t feature_defs_f1_flags{};
    uint32_t feature_defs_f2_flags{};
    uint32_t feature_defs_f3_flags{};
    uint32_t feature_defs_f4_flags{};
    uint32_t feature_defs_f5_flags{};
    uint32_t feature_defs_f6_flags{};
    uint32_t feature_defs_f7_flags{};
    ResolveRef game_pointer{};
    ResolveRef object_pointer{};
    uint16_t mana_load{};
    uint32_t mana_offset{};
    uint16_t mana_return{};
    uint8_t mana_return_tail{};
    int32_t result{};
    /// Index into resolve_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ResolveCase resolve_cases[] = {
    {"actor dead", 1u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 0u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 0, 0},
    {"command 10 with a point", 10u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 256u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 0, 0},
    {"move needs the capability", 2u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 0, 0},
    {"move", 2u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 256u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 14, 0, 0},
    {"move repairs an ally", 2u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 50, 0u, 16777217u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1280u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 6, 0, 1},
    {"move loads", 2u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 1248}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 1u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {resolve_defs, 2028}, 16777232u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 4u, 2u, 8u, 0u, 2048u, 768u, 0u, {-1, 0}, 0u, 0u, 1048576, 0, -1, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 512u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 12, 1, 2},
    {"move guards an ally", 2u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 320u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 5, 3, 3},
    {"move on a marked cell keeps move", 2u, {resolve_units, 312}, {resolve_units, 624}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 320u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 14, 6, 1},
    {"move resurrects", 2u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 4352u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 10, 7, 2},
    {"patrol", 9u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 128u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 7, 9, 0},
    {"transport", 5u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 512u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 13, 9, 0},
    {"build", 14u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 1u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 16, 9, 0},
    {"guard an ally", 7u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 5, 9, 0},
    {"guard a flyer from the ground", 7u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 9, 0},
    {"carry on building a unit", 8u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x3f800000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 256u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 6, 9, 2},
    {"load", 6u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 1248}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 1u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {resolve_defs, 2028}, 16777232u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 4u, 2u, 8u, 0u, 2048u, 512u, 0u, {-1, 0}, 0u, 0u, 1048576, 0, -1, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 512u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 12, 11, 2},
    {"load: nobody selected", 6u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 1u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 4u, 2u, 8u, 0u, 2048u, 512u, 0u, {-1, 0}, 0u, 0u, 1048576, 0, -1, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 13, 2},
    {"reclaim a feature", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 11, 15, 2},
    {"plain: own unfinished unit is hostile", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 3u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 3u, 0u, 0x3f800000u, 0, 0u, 16777248u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 17, 17, 0},
    {"plain: carried unit is not own", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 3u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {resolve_units, 936}, {resolve_defs, 1352}, {resolve_players, 272}, 3u, 0u, 0x00000000u, 0, 0u, 16777248u, {-1, 0}, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 17, 17, 0},
    {"plain: unit on an airbase is own", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 3u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {resolve_units, 936}, {resolve_defs, 1352}, {resolve_players, 272}, 3u, 0u, 0x00000000u, 0, 0u, 16777248u, {-1, 0}, 67108864u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 15, 17, 0},
    {"plain: held target is dropped", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16781312u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 17, 0},
    {"plain: hostile", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 17, 17, 0},
    {"plain: feature resurrect", 1u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 4096u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 18, 17, 2},
    {"plain byte, hostile: again as an attack", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 1u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 19, 2},
    {"plain byte: repair beats own finished", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 3u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 1u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 3u, 0u, 0x00000000u, 50, 0u, 16777248u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1024u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 15, 21, 2},
    {"plain byte: own finished unit", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 3u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 1u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 3u, 0u, 0x00000000u, 0, 0u, 16777248u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 15, 23, 0},
    {"plain byte: carry on building", 1u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 1u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x3f800000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 256u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 6, 23, 2},
    {"plain byte: move", 1u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 1u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 256u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 14, 25, 0},
    {"special weapon: third weapon costs too much", 4u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x41200000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 16384u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x42c60000u, {resolve_behaviors, 32}, 0u, 0x3f800000u, {resolve_behaviors, 48}, 0u, 0x41300000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 25, 0},
    {"special weapon: costs exactly the mana", 4u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x41200000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 16384u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x42c60000u, {resolve_behaviors, 32}, 0u, 0x42c60000u, {resolve_behaviors, 48}, 0u, 0x41200000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 25, 0},
    {"attack with nothing", 3u, {resolve_units, 312}, {-1, 0}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 25, 1},
    {"attack: dropped first weapon", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 32u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 2, 26, 1},
    {"attack: dropped third weapon", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 32u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 2, 27, 1},
    {"point: allowed", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 28, 5},
    {"target: reached, attack allowed", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 33, 7},
    {"target: each reach gets its own choice", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 40, 7},
    {"target: stone refused", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 47, 2},
    {"target: type table refuses", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 49, 3},
    {"target: type table bit is clear", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 0u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 33u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {4294967293u, 4294967293u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 52, 7},
    {"moving: occupy 3, weapon to air only", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777219u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 16384u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 59, 4},
    {"moving: air target, weapon no air", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777218u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 32768u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 63, 4},
    {"moving: type table refuses before behavior", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 67, 2},
    {"moving: stone", 3u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 69, 3},
    {"ground: nothing under the point", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 4194304, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 72, 3},
    {"ground: feature index at the count", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 4, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131104u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 75, 3},
    {"ground: index below the count", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131104u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 78, 3},
    {"ground: continued", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 1048576, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 65534u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131104u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 81, 3},
    {"ground: continued from a feature that is not one", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 1048576, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 65530u, 0u, 0u, 0u, 65534u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 3, 84, 3},
    {"ground: continued past the count is not tested", 3u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 2, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 1048576, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 6u, 0u, 0u, 0u, 65534u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131104u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 1, 87, 3},
    {"sight: row at the row count", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 4194304, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 90, 0},
    {"sight: column at the pitch", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 4194304, 0, 0, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 90, 0},
    {"sight: last column", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 2097152, 0, 0, {0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 11, 90, 2},
    {"sight: height lifts the row", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 4194304, 4194304, {0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 11, 92, 2},
    {"sight: seat 1", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 1u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 11, 94, 2},
    {"sight: seat 31", 12u, {resolve_units, 312}, {-1, 0}, {resolve_point, 0}, 0u, 31u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 8, 8, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 272}, 0u, 0u, 0x00000000u, 0, 0u, 16777216u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 2048u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 1u, 1u, 0u, 1u, 77u, 77u, 1u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {65535u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 19, 96, 0},
    {"seats: target seat with no units is hostile", 2u, {resolve_units, 312}, {resolve_units, 624}, {-1, 0}, 0u, 0u, {resolve_units, 0}, {resolve_units, 2184}, 0u, 4, 2, 8, {resolve_feature_defs, 0}, {resolve_sight, 0}, 0u, {resolve_units, 1248}, {resolve_units, 936}, {resolve_units, 1248}, {resolve_units, 936}, {resolve_command_inner, 0}, 0u, 1u, {resolve_weapons, 216}, {resolve_weapons, 432}, {resolve_weapons, 648}, {resolve_defs, 676}, {resolve_players, 272}, 0x00000000u, 0x00000000u, 0u, 16777216u, 0u, 0u, 0, {-1, 0}, {resolve_defs, 1352}, {resolve_players, 544}, 0u, 0u, 0x00000000u, 50, 0u, 16777217u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {resolve_type_bits, 0}, 0u, 0u, 0, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u, 1280u, 0u, {-1, 0}, 0u, 0u, 0, 0, 0, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8u, 8u, 1u, 1u, 0u, 1u, 77u, 77u, 0u, 1u, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {resolve_behaviors, 16}, 0u, 0x00000000u, {resolve_behaviors, 32}, 0u, 0x00000000u, {resolve_behaviors, 48}, 0u, 0x00000000u, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, {resolve_behavior_table, 0}, 5447369u, 5447370u, 5447371u, 0, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {resolve_game, 0}, {resolve_command_object, 0}, 33241u, 212u, 1218u, 0u, 14, 96, 1},
};
enum ResolveCalled : uint8_t { resolve_calls_plain_attack, resolve_calls_plain_reclaim, resolve_calls_plain_load, resolve_calls_feature_under, resolve_calls_feature_resurrect, resolve_calls_feature_animate, resolve_calls_feature_reclaim, resolve_calls_weapon_choice, resolve_calls_behavior_ground, resolve_calls_behavior_stone, resolve_calls_behavior_freeze, resolve_calls_weapon_accepts, resolve_calls_reach_point, resolve_calls_reach_point_again, resolve_calls_reach_target, resolve_calls_reach_target_last, resolve_calls_can_repair, resolve_calls_can_continue_build, resolve_calls_can_load };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ResolveCall {
    ResolveCalled called{};
    uint8_t argument_count{};
    ResolveRef arguments[3]{};
    ResolveRef result{};
};
inline constexpr ResolveCall resolve_calls[] = {
    {resolve_calls_can_repair, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_can_load, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_plain_load, 1, {{-1, 1}}, {-1, 1}},
    {resolve_calls_can_repair, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_continue_build, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_load, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_feature_resurrect, 1, {{resolve_plots, 0}}, {-1, 1}},
    {resolve_calls_can_repair, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_continue_build, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_can_load, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_plain_load, 1, {{-1, 0}}, {-1, 1}},
    {resolve_calls_can_load, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_plain_load, 1, {{-1, 0}}, {-1, 0}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_feature_reclaim, 1, {{resolve_plots, 0}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_feature_resurrect, 1, {{resolve_plots, 0}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_accepts, 2, {{resolve_weapons, 216}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_repair, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_continue_build, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_repair, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
    {resolve_calls_can_continue_build, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_plain_attack, 0, {}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 258}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_point, 3, {{resolve_units, 312}, {resolve_point, 0}, {-1, 0}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_point_again, 3, {{resolve_units, 312}, {resolve_point, 0}, {-1, 0}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_target, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 0}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_target_last, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 0}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 257}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 32}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 32}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 258}},
    {resolve_calls_reach_target, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 258}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_target_last, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 0}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_target, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 0}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_reach_target_last, 3, {{resolve_units, 312}, {resolve_units, 624}, {-1, 0}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_accepts, 2, {{resolve_weapons, 216}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_accepts, 2, {{resolve_weapons, 216}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_behavior_freeze, 1, {{resolve_behaviors, 16}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_accepts, 2, {{resolve_weapons, 216}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_weapon_accepts, 2, {{resolve_weapons, 216}, {resolve_units, 624}}, {-1, 1}},
    {resolve_calls_behavior_stone, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {-1, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 14}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 14}},
    {resolve_calls_weapon_choice, 1, {{resolve_units, 312}}, {-1, 0}},
    {resolve_calls_behavior_ground, 1, {{resolve_behaviors, 16}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 14}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 28}},
    {resolve_calls_feature_reclaim, 1, {{resolve_plots, 28}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 448}},
    {resolve_calls_feature_reclaim, 1, {{resolve_plots, 448}}, {-1, 1}},
    {resolve_calls_feature_under, 1, {{resolve_point, 0}}, {resolve_plots, 0}},
    {resolve_calls_feature_reclaim, 1, {{resolve_plots, 0}}, {-1, 1}},
    {resolve_calls_can_load, 2, {{resolve_units, 312}, {resolve_units, 624}}, {-1, 0}},
};
// End of reference cases qytsmjwxms.
// clang-format on

// Where unit 0 of a case sits in the game's unit space. Any value does: the
// unit ranges of the seats are offsets from it.
constexpr uint32_t unit_base = 4096u;
constexpr uint32_t unit_count = 8u;
constexpr uint32_t definition_count = 6u;
constexpr uint32_t player_count = 3u;
constexpr uint32_t weapon_count = 4u;
constexpr uint32_t feature_count = 8u;
constexpr uint32_t plot_count = 64u;
constexpr uint32_t sight_count = 64u;
constexpr uint32_t type_word_count = 16u;
constexpr int64_t plot_bytes = sizeof(MapPlot);

float as_float(uint32_t bits) {
    float value = 0.f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

template <typename Ref>
uint32_t index_of(const Ref& ref, uint32_t stride) {
    return ref.buffer < 0 ? 0u : static_cast<uint32_t>(ref.offset / stride);
}

template <typename Ref>
uint32_t address_of(const Ref& ref) {
    return ref.buffer < 0 ? 0u : unit_base + static_cast<uint32_t>(ref.offset);
}

/// The engine's records for one case.
struct Sandbox {
    KingdomsGame game{};
    KingdomsUnit units[unit_count]{};
    KingdomsUnitDef defs[definition_count]{};
    KingdomsPlayer players[player_count]{};
    KingdomsWeapon weapons[weapon_count]{};
    KingdomsFeature feature_defs[feature_count]{};
    MapPlot plots[plot_count]{};
    uint16_t sight[sight_count]{};
    uint32_t type_bits[type_word_count]{};
    OrderPoint point{};
    OrderCommandWorld world{};
    OrderCommandHooks hooks{};
};

template <typename Case>
void fill_unit_one(KingdomsUnit& unit, const Case& c) {
    unit.motion = c.units_u1_motion;
    unit.weapons[0].weapon = index_of(c.units_u1_weapon0, sizeof(KingdomsWeapon));
    unit.weapons[1].weapon = index_of(c.units_u1_weapon1, sizeof(KingdomsWeapon));
    unit.weapons[2].weapon = index_of(c.units_u1_weapon2, sizeof(KingdomsWeapon));
    unit.def = index_of(c.units_u1_def, sizeof(KingdomsUnitDef));
    unit.seat = index_of(c.units_u1_seat, sizeof(KingdomsPlayer));
    unit.mana_current = as_float(c.units_u1_mana_current);
    unit.build_remaining = as_float(c.units_u1_build_remaining);
    unit.activity = c.units_u1_activity;
    unit.flags = c.units_u1_flags;
}

template <typename Case>
void fill_unit_two(KingdomsUnit& unit, const Case& c) {
    unit.type_index = c.units_u2_type_index;
    unit.motion = c.units_u2_motion;
    unit.pos_y = c.units_u2_pos_y;
    unit.carrier = address_of(c.units_u2_carrier);
    unit.def = index_of(c.units_u2_def, sizeof(KingdomsUnitDef));
    unit.seat = index_of(c.units_u2_seat, sizeof(KingdomsPlayer));
    unit.seat_byte = c.units_u2_seat_byte;
    unit.occupy_follow = c.units_u2_occupy_follow;
    unit.build_remaining = as_float(c.units_u2_build_remaining);
    unit.health = c.units_u2_health;
    unit.activity = c.units_u2_activity;
    unit.flags = c.units_u2_flags;
}

template <typename Case>
void fill_definition(KingdomsUnitDef& def, const Case& c, int which) {
    const bool one = which == 1;
    def.no_target = (one ? c.defs_d1_no_target.buffer : c.defs_d2_no_target.buffer) < 0 ? 0u : 1u;
    def.build_list_a = one ? c.defs_d1_build_list_a : c.defs_d2_build_list_a;
    def.build_list_b = one ? c.defs_d1_build_list_b : c.defs_d2_build_list_b;
    def.extent_or_model = one ? c.defs_d1_extent : c.defs_d2_extent;
    def.max_water_depth = one ? c.defs_d1_max_water_depth : c.defs_d2_max_water_depth;
    def.min_water_depth = one ? c.defs_d1_min_water_depth : c.defs_d2_min_water_depth;
    def.max_damage = one ? c.defs_d1_max_damage : c.defs_d2_max_damage;
    def.transport_size = one ? c.defs_d1_transport_size : c.defs_d2_transport_size;
    def.transport_capacity = one ? c.defs_d1_transport_capacity : c.defs_d2_transport_capacity;
    def.transport_size_capacity =
        one ? c.defs_d1_transport_size_capacity : c.defs_d2_transport_size_capacity;
    def.transported_size = one ? c.defs_d1_transported_size : c.defs_d2_transported_size;
    def.trait_flags = one ? c.defs_d1_trait : c.defs_d2_trait;
    def.capability_flags = one ? c.defs_d1_cap : c.defs_d2_cap;
    def.special_flags = one ? c.defs_d1_special : c.defs_d2_special;
}

/// What both routines read: the match, the units, the definitions, the plain byte.
template <typename Case>
void fill_common(Sandbox& s, const Case& c) {
    s.game.local_seat = c.game_local_seat;
    s.game.periodic_seat = c.game_periodic_seat;
    s.game.unit_array_begin = address_of(c.game_unit_array_begin);
    s.game.unit_array_end = address_of(c.game_unit_array_end);
    s.game.command_flags = c.game_command_flags;
    s.game.map_tiles_x = c.game_map_tiles_x;
    s.game.map_tiles_y = c.game_map_tiles_y;
    s.game.feature_def_count = c.game_feature_def_count;
    s.game.sea_level = c.game_sea_level;
    s.game.players[0].units_begin = address_of(c.game_seat0_units_begin);
    s.game.players[0].units_end = address_of(c.game_seat0_units_end);
    s.game.players[3].units_begin = address_of(c.game_seat3_units_begin);
    s.game.players[3].units_end = address_of(c.game_seat3_units_end);
    fill_unit_one(s.units[1], c);
    fill_unit_two(s.units[2], c);
    s.units[3].flags = c.units_u3_flags;
    s.units[4].def = index_of(c.units_u4_def, sizeof(KingdomsUnitDef));
    s.units[4].flags = c.units_u4_flags;
    s.units[5].def = index_of(c.units_u5_def, sizeof(KingdomsUnitDef));
    s.units[5].flags = c.units_u5_flags;
    s.units[6].def = index_of(c.units_u6_def, sizeof(KingdomsUnitDef));
    s.units[6].flags = c.units_u6_flags;
    fill_definition(s.defs[1], c, 1);
    fill_definition(s.defs[2], c, 2);
    s.defs[3].capability_flags = c.defs_d3_cap;
    s.defs[4].capability_flags = c.defs_d4_cap;
    s.defs[5].capability_flags = c.defs_d5_cap;
    s.world.plain_command_byte = c.command_inner_plain;
    s.world.tables.units = s.units;
    s.world.tables.unit_count = unit_count;
    s.world.tables.definitions = s.defs;
    s.world.tables.definition_count = definition_count;
}

void set_plot(MapPlot& plot, uint16_t feature, uint8_t back_z, uint8_t back_x, uint16_t marks) {
    plot.feature = feature;
    plot.back_z = back_z;
    plot.back_x = back_x;
    plot.marks = marks;
}

void set_weapon(KingdomsWeapon& weapon, uint32_t flags, uint32_t mana_bits) {
    weapon.behavior = 1;
    weapon.flags = flags;
    weapon.mana_per_shot = as_float(mana_bits);
}

void set_player(
    KingdomsPlayer& player,
    uint32_t occupied,
    uint32_t pitch,
    uint32_t rows,
    uint8_t live,
    uint8_t status,
    uint8_t index,
    const uint8_t (&allied)[11]
) {
    player.occupied = occupied;
    player.los_pitch = pitch;
    player.los_rows = rows;
    player.units_live = live;
    player.status = status;
    player.index = index;
    std::memcpy(player.allied, allied, sizeof allied);
}

void fill_resolve(Sandbox& s, const ResolveCase& c) {
    fill_common(s, c);
    set_player(
        s.players[1],
        c.players_p1_occupied,
        c.players_p1_los_pitch,
        c.players_p1_los_rows,
        c.players_p1_units_live,
        c.players_p1_status,
        c.players_p1_index,
        c.players_p1_allied
    );
    set_player(
        s.players[2],
        c.players_p2_occupied,
        c.players_p2_los_pitch,
        c.players_p2_los_rows,
        c.players_p2_units_live,
        c.players_p2_status,
        c.players_p2_index,
        c.players_p2_allied
    );
    set_weapon(s.weapons[1], c.weapons_w1_flags, c.weapons_w1_mana_per_shot);
    set_weapon(s.weapons[2], c.weapons_w2_flags, c.weapons_w2_mana_per_shot);
    set_weapon(s.weapons[3], c.weapons_w3_flags, c.weapons_w3_mana_per_shot);
    set_plot(
        s.plots[0], c.plots_c0_feature, c.plots_c0_back_z, c.plots_c0_back_x, c.plots_c0_marks
    );
    set_plot(
        s.plots[1], c.plots_c1_feature, c.plots_c1_back_z, c.plots_c1_back_x, c.plots_c1_marks
    );
    set_plot(
        s.plots[2], c.plots_c2_feature, c.plots_c2_back_z, c.plots_c2_back_x, c.plots_c2_marks
    );
    set_plot(
        s.plots[3], c.plots_c3_feature, c.plots_c3_back_z, c.plots_c3_back_x, c.plots_c3_marks
    );
    set_plot(
        s.plots[4], c.plots_c4_feature, c.plots_c4_back_z, c.plots_c4_back_x, c.plots_c4_marks
    );
    set_plot(
        s.plots[5], c.plots_c5_feature, c.plots_c5_back_z, c.plots_c5_back_x, c.plots_c5_marks
    );
    set_plot(
        s.plots[6], c.plots_c6_feature, c.plots_c6_back_z, c.plots_c6_back_x, c.plots_c6_marks
    );
    set_plot(
        s.plots[7], c.plots_c7_feature, c.plots_c7_back_z, c.plots_c7_back_x, c.plots_c7_marks
    );
    s.feature_defs[0].flags = c.feature_defs_f0_flags;
    s.feature_defs[1].flags = c.feature_defs_f1_flags;
    s.feature_defs[2].flags = c.feature_defs_f2_flags;
    s.feature_defs[3].flags = c.feature_defs_f3_flags;
    s.feature_defs[4].flags = c.feature_defs_f4_flags;
    s.feature_defs[5].flags = c.feature_defs_f5_flags;
    s.feature_defs[6].flags = c.feature_defs_f6_flags;
    s.feature_defs[7].flags = c.feature_defs_f7_flags;
    for (uint32_t i = 0; i < sight_count; ++i)
        s.sight[i] = c.sight_words[i];
    for (uint32_t i = 0; i < type_word_count; ++i)
        s.type_bits[i] = c.type_bits_words[i];
    s.point.x = c.point_x;
    s.point.y = c.point_y;
    s.point.z = c.point_z;
    s.world.sight_words = s.sight;
    s.world.sight_word_count = sight_count;
    s.world.feature_defs = s.feature_defs;
    s.world.feature_def_limit = feature_count;
    s.world.plots = std::span<const MapPlot>(s.plots, plot_count);
    s.world.players = s.players;
    s.world.player_count = player_count;
    s.world.weapons = s.weapons;
    s.world.weapon_count = weapon_count;
}

// ---- the combat calls and table lookups the engine leaves to hooks ----------------------------------

/// A call the engine made to a hook, in the form a case lists it.
struct Seen {
    ResolveCalled called{};
    uint8_t argument_count{};
    ResolveRef arguments[3]{};
};

constexpr uint32_t seen_limit = 32;

struct Replay {
    Sandbox* sandbox = nullptr;
    const ResolveCase* current = nullptr;
    uint32_t cursor[resolve_calls_can_load + 1]{};
    Seen seen[seen_limit]{};
    uint32_t seen_count = 0;
    bool unexpected = false;
};

bool hooked(ResolveCalled called) {
    switch (called) {
    case resolve_calls_can_repair:
    case resolve_calls_can_load:
    case resolve_calls_weapon_choice:
    case resolve_calls_behavior_ground:
    case resolve_calls_behavior_stone:
    case resolve_calls_behavior_freeze:
    case resolve_calls_weapon_accepts:
    case resolve_calls_reach_point:
    case resolve_calls_reach_point_again:
    case resolve_calls_reach_target:
    case resolve_calls_reach_target_last:
        return true;
    default:
        return false;
    }
}

ResolveRef unit_ref(void* context, const KingdomsUnit& unit) {
    auto* replay = static_cast<Replay*>(context);
    return {resolve_units, (&unit - replay->sandbox->units) * static_cast<int64_t>(sizeof unit)};
}

ResolveRef number_ref(int64_t value) {
    return {-1, value};
}

/// The next listed call of this kind that the engine has not yet matched, which gives the answer.
const ResolveCall* answer_for(void* context, ResolveCalled called, Seen*& slot) {
    auto* replay = static_cast<Replay*>(context);
    if (replay->seen_count >= seen_limit) {
        replay->unexpected = true;
        return nullptr;
    }
    slot = &replay->seen[replay->seen_count++];
    slot->called = called;
    const ResolveCase& c = *replay->current;
    uint32_t& at = replay->cursor[called];
    while (at < c.call_count) {
        const ResolveCall& call = resolve_calls[c.first_call + at];
        ++at;
        if (call.called == called)
            return &call;
    }
    replay->unexpected = true;
    return nullptr;
}

uint32_t listed_value(const ResolveCall* call) {
    return call == nullptr ? 0u : static_cast<uint32_t>(call->result.offset);
}

uint32_t selected_weapon(void* context, const KingdomsUnit& unit) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, resolve_calls_weapon_choice, seen);
    if (seen != nullptr) {
        seen->argument_count = 1;
        seen->arguments[0] = unit_ref(context, unit);
    }
    return listed_value(call);
}

uint8_t behavior_answer(void* context, ResolveCalled called, const KingdomsWeapon& weapon) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        const uint32_t slot = static_cast<uint32_t>(&weapon - replay->sandbox->weapons);
        seen->argument_count = 1;
        seen->arguments[0] = {resolve_behaviors, static_cast<int64_t>(slot) * 16};
    }
    return static_cast<uint8_t>(listed_value(call));
}

uint8_t behavior_ground(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_ground, weapon);
}

uint8_t behavior_stone(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_stone, weapon);
}

uint8_t behavior_freeze(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_freeze, weapon);
}

int32_t weapon_accepts(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& target) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, resolve_calls_weapon_accepts, seen);
    if (seen != nullptr) {
        const int64_t slot = &weapon - replay->sandbox->weapons;
        seen->argument_count = 2;
        seen->arguments[0] = {resolve_weapons, slot * static_cast<int64_t>(sizeof weapon)};
        seen->arguments[1] = unit_ref(context, target);
    }
    return static_cast<int32_t>(listed_value(call));
}

/// The weapon's own mana cost, as the call the game's routine makes reads it.
double special_mana_cost(void*, const KingdomsWeapon& weapon, const KingdomsUnit&) {
    return weapon.mana_per_shot;
}

int32_t reach_point_call(
    void* context,
    ResolveCalled called,
    const KingdomsUnit& unit,
    const OrderPoint* point,
    uint32_t index
) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        seen->argument_count = 3;
        seen->arguments[0] = unit_ref(context, unit);
        seen->arguments[1] =
            point == &replay->sandbox->point ? ResolveRef{resolve_point, 0} : number_ref(-1);
        seen->arguments[2] = number_ref(index);
    }
    return static_cast<int32_t>(listed_value(call));
}

int32_t
reach_point(void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t index) {
    return reach_point_call(context, resolve_calls_reach_point, unit, point, index);
}

int32_t reach_point_again(
    void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t index
) {
    return reach_point_call(context, resolve_calls_reach_point_again, unit, point, index);
}

int32_t reach_target_call(
    void* context,
    ResolveCalled called,
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    uint32_t index
) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        seen->argument_count = 3;
        seen->arguments[0] = unit_ref(context, unit);
        seen->arguments[1] = unit_ref(context, target);
        seen->arguments[2] = number_ref(index);
    }
    return static_cast<int32_t>(listed_value(call));
}

int32_t
reach_target(void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t index) {
    return reach_target_call(context, resolve_calls_reach_target, unit, target, index);
}

int32_t reach_target_last(
    void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t index
) {
    return reach_target_call(context, resolve_calls_reach_target_last, unit, target, index);
}

std::span<const uint32_t> no_target_words(void* context, uint32_t stored) {
    auto* replay = static_cast<Replay*>(context);
    OA_CHECK(stored != 0);
    return std::span<const uint32_t>(replay->sandbox->type_bits, type_word_count);
}

std::span<const int16_t> build_ids(void*, uint32_t) {
    OA_CHECK(false); // no case gives the actor a limited build list
    return {};
}

template <ResolveCalled check_kind>
int32_t target_answer(void* context, const KingdomsUnit& actor, const KingdomsUnit& target) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, check_kind, seen);
    if (seen != nullptr) {
        seen->argument_count = 2;
        seen->arguments[0] = unit_ref(context, actor);
        seen->arguments[1] = unit_ref(context, target);
    }
    return static_cast<int32_t>(listed_value(call));
}

void bind(OrderCommandHooks& hooks) {
    hooks.selected_weapon = selected_weapon;
    hooks.behavior_ground = behavior_ground;
    hooks.behavior_stone = behavior_stone;
    hooks.behavior_freeze = behavior_freeze;
    hooks.weapon_accepts = weapon_accepts;
    hooks.special_mana_cost = special_mana_cost;
    hooks.reach_point = reach_point;
    hooks.reach_point_again = reach_point_again;
    hooks.reach_target = reach_target;
    hooks.reach_target_last = reach_target_last;
    hooks.no_target_words = no_target_words;
    hooks.build_ids = build_ids;
    hooks.can_repair = target_answer<resolve_calls_can_repair>;
    hooks.can_load = target_answer<resolve_calls_can_load>;
}

// ---- checking the answers the game's stubs gave against the engine's own routines ----------------------------

const MapPlot* plot_of(const Sandbox& s, const ResolveRef& ref) {
    if (ref.buffer < 0)
        return nullptr;
    return &s.plots[ref.offset / plot_bytes];
}

bool plot_is(const Sandbox& s, const MapPlot* plot, const ResolveRef& ref) {
    if (plot == nullptr)
        return ref.buffer < 0;
    return ref.buffer == resolve_plots && ref.offset == (plot - s.plots) * plot_bytes;
}

const KingdomsUnit& unit_in(const Sandbox& s, const ResolveRef& ref) {
    return s.units[ref.offset / sizeof(KingdomsUnit)];
}

const KingdomsUnitDef& definition_in(const Sandbox& s, const KingdomsUnit& unit) {
    return s.defs[unit.def];
}

const KingdomsPlayer& seat_in(const Sandbox& s, const KingdomsUnit& unit) {
    return s.players[unit.seat];
}

/// Whether the engine's routine for the called one gives the answer the case lists.
bool engine_agrees(const Sandbox& s, const ResolveCall& call) {
    const IssueTables& tables = s.world.tables;
    const int64_t listed = call.result.offset;
    switch (call.called) {
    case resolve_calls_plain_attack:
        return selection_has_weapon(s.game, tables) == listed;
    case resolve_calls_plain_reclaim:
        return selection_has_reclaim_or_animate(s.game, tables) == listed;
    case resolve_calls_plain_load:
        return selection_is_single_transport(
                   s.game, tables, static_cast<int32_t>(call.arguments[0].offset)
               ) == listed;
    case resolve_calls_feature_under:
        return plot_is(
            s,
            oa::kingdoms::sim::map::map_plot_cell_at_world(s.game, s.world.plots, s.point),
            call.result
        );
    case resolve_calls_feature_resurrect:
        return feature_flight_mark(
                   plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr
               ) == listed;
    case resolve_calls_feature_animate:
        return feature_wide_mark(plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr) ==
               listed;
    case resolve_calls_feature_reclaim:
        return feature_low_byte_mark(
                   plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr
               ) == listed;
    case resolve_calls_can_continue_build: {
        const KingdomsUnit& actor = unit_in(s, call.arguments[0]);
        const KingdomsUnit& target = unit_in(s, call.arguments[1]);
        return oa::kingdoms::sim::orders::unfinished_build_target(
                   actor,
                   definition_in(s, actor),
                   seat_in(s, actor),
                   &target,
                   &seat_in(s, target),
                   std::span<const int16_t>()
               ) == listed;
    }
    default:
        return true;
    }
}

bool same_ref(const ResolveRef& a, const ResolveRef& b) {
    return a.buffer == b.buffer && a.offset == b.offset;
}

void check(bool ok, const char* name, const char* what) {
    if (!ok)
        std::printf("case '%s': %s\n", name, what);
    OA_CHECK(ok);
}

/// Checks each command with byte ranges and with the live match's slot ranges.
void run_resolve_case(const ResolveCase& c, bool seat_slots) {
    auto sandbox = std::make_unique<Sandbox>();
    fill_resolve(*sandbox, c);
    if (seat_slots) {
        auto& player = sandbox->game.players[sandbox->game.local_seat];
        const auto base = sandbox->game.unit_array_begin;
        constexpr uint32_t stride = sizeof(KingdomsUnit);
        player.units_begin = (player.units_begin - base) / stride;
        player.units_end = (player.units_end - base) / stride;
        sandbox->world.tables.seat_slots = true;
        sandbox->world.players = sandbox->players + 1;
        sandbox->world.player_count = player_count - 1;
        sandbox->world.first_player_ref = 1;
    }
    bind(sandbox->hooks);
    auto state = std::make_unique<Replay>();
    state->sandbox = sandbox.get();
    state->current = &c;
    sandbox->hooks.context = state.get();

    for (uint32_t i = 0; i < c.call_count; ++i) {
        const ResolveCall& call = resolve_calls[c.first_call + i];
        if (!hooked(call.called))
            check(
                engine_agrees(*sandbox, call), c.name, "the engine's routine answers differently"
            );
    }
    const KingdomsUnit* target =
        c.target.buffer < 0 ? nullptr : &sandbox->units[c.target.offset / sizeof(KingdomsUnit)];
    const OrderPoint* point = c.point_arg.buffer < 0 ? nullptr : &sandbox->point;
    const int32_t got = sim_resolve_order_command(
        c.command,
        sandbox->units[c.unit.offset / sizeof(KingdomsUnit)],
        target,
        point,
        sandbox->game,
        sandbox->world,
        sandbox->hooks
    );
    check(got == c.result, c.name, "the result differs");

    uint32_t matched = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const ResolveCall& call = resolve_calls[c.first_call + i];
        if (!hooked(call.called))
            continue;
        if (matched >= state->seen_count) {
            check(false, c.name, "the engine made fewer calls");
            break;
        }
        const Seen& seen = state->seen[matched++];
        bool same = seen.called == call.called && seen.argument_count == call.argument_count;
        for (uint32_t k = 0; same && k < call.argument_count; ++k)
            same = same_ref(seen.arguments[k], call.arguments[k]);
        check(same, c.name, "a call differs from the game's");
    }
    check(matched == state->seen_count && !state->unexpected, c.name, "the engine made more calls");
}

void run_allowed_case(const AllowedCase& c) {
    auto sandbox = std::make_unique<Sandbox>();
    fill_common(*sandbox, c);
    const IssueTables& tables = sandbox->world.tables;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const AllowedCall& call = allowed_calls[c.first_call + i];
        const int64_t listed = call.result.offset;
        bool agrees = true;
        if (call.called == allowed_calls_plain_attack)
            agrees = selection_has_weapon(sandbox->game, tables) == listed;
        else if (call.called == allowed_calls_plain_reclaim)
            agrees = selection_has_reclaim_or_animate(sandbox->game, tables) == listed;
        else
            agrees = selection_is_single_transport(
                         sandbox->game, tables, static_cast<int32_t>(call.arguments[0].offset)
                     ) == listed;
        check(agrees, c.name, "the engine's search answers differently");
    }
    const int32_t got = order_command_allowed_without_target(
        c.command, sandbox->game, sandbox->world, sandbox->hooks
    );
    check(got == c.result, c.name, "the result differs");
}

#ifndef _WIN32
/// Runs `run` in a child process and checks that it ends the program, writing `message`.
template <typename Run>
void expect_abort(const char* message, Run run) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            run();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, message) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

#endif

const ResolveCase& case_named(const char* name) {
    for (const ResolveCase& c : resolve_cases) {
        if (std::strcmp(c.name, name) == 0)
            return c;
    }
    OA_CHECK(false);
    return resolve_cases[0];
}

/// Resolves the named case after `change` has altered what the engine was given.
template <typename Change>
int32_t resolve_changed(const char* name, bool give_target, bool give_point, Change change) {
    const ResolveCase& c = case_named(name);
    auto sandbox = std::make_unique<Sandbox>();
    fill_resolve(*sandbox, c);
    bind(sandbox->hooks);
    auto state = std::make_unique<Replay>();
    state->sandbox = sandbox.get();
    state->current = &c;
    sandbox->hooks.context = state.get();
    change(*sandbox);
    const KingdomsUnit* target = give_target ? &sandbox->units[2] : nullptr;
    const OrderPoint* point = give_point ? &sandbox->point : nullptr;
    return sim_resolve_order_command(
        c.command, sandbox->units[1], target, point, sandbox->game, sandbox->world, sandbox->hooks
    );
}

// An eligible cargo unit alone does not turn a move into a load.
void test_move_without_selection() {
    const int32_t result = resolve_changed("move loads", true, false, [](Sandbox& s) {
        s.game.players[0].units_end = unit_base + 936;
    });
    OA_CHECK(result == 14);
}

#ifndef _WIN32
uint32_t choice_past_the_third_weapon(void*, const KingdomsUnit&) {
    return 3;
}

void test_impossible_states() {
    expect_abort("impossible state: unit seat\n", [] {
        resolve_changed("move repairs an ally", true, false, [](Sandbox& s) {
            s.players[1].index = 11;
        });
    });
    expect_abort("impossible state: unit definition\n", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.units[1].def = definition_count;
        });
    });
    expect_abort("not implemented: unit pool\n", [] {
        resolve_changed("plain: carried unit is not own", true, false, [](Sandbox& s) {
            s.units[2].carrier = s.game.unit_array_end + sizeof(KingdomsUnit);
        });
    });
    expect_abort("impossible state: no-target table\n", [] {
        resolve_changed("target: type table refuses", true, false, [](Sandbox& s) {
            s.units[2].type_index = type_word_count * 32;
        });
    });
    expect_abort("not implemented: selected weapon\n", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.hooks.selected_weapon = nullptr;
        });
    });
    expect_abort("impossible state: weapon slot\n", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.hooks.selected_weapon = choice_past_the_third_weapon;
        });
    });
    expect_abort("impossible state: command point\n", [] {
        resolve_changed("reclaim a feature", true, false, [](Sandbox& s) {
            s.units[2].flags = 0x01000000u;
            s.units[2].def = 2;
            s.units[2].seat = 1;
        });
    });
    // The point at cell (1, 1) on an 8-wide grid is index 9: a grid that
    // ends at 9 words, or no grid at all, ends the program by name.
    expect_abort("impossible state: sight grid\n", [] {
        resolve_changed("reclaim a feature", false, true, [](Sandbox& s) {
            s.point.x = 32 << 16;
            s.point.y = 0;
            s.point.z = 32 << 16;
            s.world.sight_word_count = 9;
        });
    });
    expect_abort("impossible state: sight grid\n", [] {
        resolve_changed("reclaim a feature", false, true, [](Sandbox& s) {
            s.point.x = 32 << 16;
            s.point.y = 0;
            s.point.z = 32 << 16;
            s.world.sight_words = nullptr;
        });
    });
}
#endif

void test_names() {
    OA_CHECK(order_commands_not_implemented.size() == 0);
}

} // namespace

int main() {
    test_names();
    test_move_without_selection();
    for (const ResolveCase& c : resolve_cases) {
        run_resolve_case(c, false);
        run_resolve_case(c, true);
    }
    for (const AllowedCase& c : allowed_cases)
        run_allowed_case(c);
#ifndef _WIN32
    test_impossible_states();
#endif
    return oa::test::check_exit_status();
}
